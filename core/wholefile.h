// A file written whole or not at all: a new file beside it, which takes the old one's place only once every byte is in it. A
// crash, a full disk, a read-only folder or a file held open elsewhere leaves the old one as it was. For a file a player would
// miss: the one way to write it (checks: `flbench files`, tools\bench\files.cpp). The file is a new one each time: attributes,
// access rights of its own and other names (hard links) of the old one do not come along. Through a link (a symbolic link, a
// linked folder) the file it leads to is written and the link stays.
#pragma once
#include "common.h" // (windows.h, with the project's macros)
#include "str.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <io.h>
#include <share.h>
#include <string>
#include <vector>

namespace wholefile
{
enum Form { kBytes, kText }; // kText: '\n' written as "\r\n", as fopen "w" and the ini files have it
// What Place waits for. kForDisk: the new file is on the disk first, so a power cut too leaves one of the two whole; the caller
// waits for the disk (a worker, a dialog, the setup). kNoWait: for the game's thread; only a power cut or a crash of Windows in
// the seconds after can still cost the file.
enum Wait { kNoWait, kForDisk };

// A path as Windows' narrow calls and the game folder hold it (DllDir).
inline std::wstring Wide(const std::string& path)
{
    const int n = MultiByteToWideChar(CP_ACP, 0, path.c_str(), static_cast<int>(path.size()), nullptr, 0);
    std::wstring w(n > 0 ? n : 0, L'\0');
    if (n > 0)
        MultiByteToWideChar(CP_ACP, 0, path.c_str(), static_cast<int>(path.size()), &w[0], n);
    return w;
}

inline bool MakeFolder(const std::wstring& dir)
{
    if (CreateDirectoryW(dir.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS)
        return true;
    const size_t cut = dir.find_last_of(L"\\/");
    return GetLastError() == ERROR_PATH_NOT_FOUND && cut != std::wstring::npos && MakeFolder(dir.substr(0, cut)) && CreateDirectoryW(dir.c_str(), nullptr);
}

// The new file while it is written: print into `f` (null: it could not be made), then Place. Never placed, it goes.
class Draft
{
  public:
    FILE* f = nullptr;
    DWORD error = 0; // Windows' reason, once something failed

    Draft(const std::wstring& path, Form form) : Draft(path, form, str::Narrow(path)) {}
    Draft(const std::string& path, Form form) : Draft(Wide(path), form, path) {}
    Draft(const Draft&) = delete;
    Draft& operator=(const Draft&) = delete;
    ~Draft()
    {
        if (f)
            fclose(f), DeleteFileW(tmp_.c_str());
    }

    // The old file's place taken; false: the old file stands as it was, `why` says what failed.
    bool Place(Wait wait, std::string& why)
    {
        if (f)
        {
            // (the C runtime clears _doserrno at no success, and a short write sets none: cleared before each try, so a number
            // is that try's; a print that failed before has left its own)
            const bool failed = ferror(f) != 0;
            if (!failed)
                _doserrno = 0;
            if (failed || fflush(f))
                error = _doserrno ? _doserrno : ERROR_WRITE_FAULT;
            else if (wait == kForDisk && !FlushFileBuffers(reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(f)))))
                error = GetLastError();
            _doserrno = 0;
            if (fclose(f) && !error)
                error = _doserrno ? _doserrno : ERROR_WRITE_FAULT;
            f = nullptr;
            if (!error && !MoveFileExW(tmp_.c_str(), path_.c_str(), MOVEFILE_REPLACE_EXISTING | (wait == kForDisk ? MOVEFILE_WRITE_THROUGH : 0)))
            {
                error = GetLastError();
                if ((error == ERROR_ACCESS_DENIED || error == ERROR_SHARING_VIOLATION) && ReplaceOpen())
                    error = 0;
            }
            if (error)
                DeleteFileW(tmp_.c_str());
        }
        if (error)
            why = name_ + " not written (error " + std::to_string(error) + ")";
        return !error;
    }

  private:
    Draft(const std::wstring& path, Form form, const std::string& name) : path_(path), name_(name)
    {
        if (!Follow())
            return;
        // (two threads writing one file: each its own draft)
        tmp_ = path_ + L"." + std::to_wstring(GetCurrentThreadId()) + L".tmp";
        if (!Open(form) && error == ERROR_PATH_NOT_FOUND && MakeFolder(path_.substr(0, path_.find_last_of(L"\\/"))))
            Open(form);
        if (f)
            Leftovers();
    }
    // The drafts of this file that a crash or a kill left beside it: nobody's since, each start's thread has another number. By this
    // name alone (the file's, a number, .tmp), and only an old one: another thread may be at its own.
    void Leftovers() const
    {
        const size_t cut = path_.find_last_of(L"\\/"), from = path_.size() - (cut == std::wstring::npos ? 0 : cut + 1) + 1; // (past "<name>.")
        WIN32_FILE_ATTRIBUTE_DATA mine{}; // (the time now, as the disk has it: this draft was just made)
        if (!GetFileAttributesExW(tmp_.c_str(), GetFileExInfoStandard, &mine))
            return;
        const auto minutes = [](const FILETIME& a) { return ((static_cast<unsigned long long>(a.dwHighDateTime) << 32) | a.dwLowDateTime) / 600000000ull; };
        WIN32_FIND_DATAW fd;
        const HANDLE h = FindFirstFileW((path_ + L".*.tmp").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE)
            return;
        do
        {
            const std::wstring name = fd.cFileName;
            if (name.size() > from + 4 && name.find_first_not_of(L"0123456789", from) == name.size() - 4 && minutes(fd.ftLastWriteTime) + 10 < minutes(mine.ftLastWriteTime))
                DeleteFileW((path_.substr(0, cut == std::wstring::npos ? 0 : cut + 1) + name).c_str());
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    // A file that is itself a link (a mod manager's): the file it leads to is the one written, the link stays. One that leads nowhere is
    // left as it is. (A linked folder on the way needs nothing: the draft goes through it too.)
    bool Follow()
    {
        const DWORD is = GetFileAttributesW(path_.c_str());
        if (is == INVALID_FILE_ATTRIBUTES || !(is & FILE_ATTRIBUTE_REPARSE_POINT))
            return true;
        const HANDLE h = CreateFileW(path_.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        std::wstring to(32768, L'\0');
        const DWORD n = h == INVALID_HANDLE_VALUE ? 0 : GetFinalPathNameByHandleW(h, &to[0], static_cast<DWORD>(to.size()), 0);
        if (!n || n >= to.size())
            error = n ? ERROR_FILENAME_EXCED_RANGE : GetLastError();
        else
            path_ = to.substr(0, n);
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        return !error;
    }
    bool Open(Form form)
    {
        _doserrno = 0; // (also the number of a first try, before its folder was made)
        f = _wfsopen(tmp_.c_str(), form == kText ? L"w" : L"wb", _SH_DENYRW);
        error = f ? 0 : _doserrno ? _doserrno : ERROR_OPEN_FAILED;
        return f != nullptr;
    }

    // The old file open elsewhere with leave to delete it, as a virus scanner or an indexer opens what was just written: Windows
    // 10 (1709) and later replace it under them, with no wait (they keep the old bytes); older ones refuse. Read-only: refused.
    bool ReplaceOpen() const
    {
        constexpr DWORD kReplacePosix = 0x1 | 0x2; // FILE_RENAME_FLAG_REPLACE_IF_EXISTS | _POSIX_SEMANTICS
        constexpr int kRenameInfoEx = 22;          // FileRenameInfoEx (both named only in a Windows 10 build's headers)
        const HANDLE h = CreateFileW(tmp_.c_str(), DELETE | SYNCHRONIZE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return false;
        std::vector<char> room(sizeof(FILE_RENAME_INFO) + path_.size() * sizeof(wchar_t)); // (its one letter: the end's 0)
        FILE_RENAME_INFO* const r = reinterpret_cast<FILE_RENAME_INFO*>(room.data());
        memcpy(r, &kReplacePosix, sizeof kReplacePosix); // (Flags, the first field)
        r->FileNameLength = static_cast<DWORD>(path_.size() * sizeof(wchar_t));
        memcpy(r->FileName, path_.c_str(), r->FileNameLength);
        const bool ok = SetFileInformationByHandle(h, static_cast<FILE_INFO_BY_HANDLE_CLASS>(kRenameInfoEx), r, static_cast<DWORD>(room.size())) != 0;
        CloseHandle(h);
        return ok;
    }

    std::wstring path_, tmp_;
    std::string name_; // (the path as the log has it)
};

inline bool Write(const std::wstring& path, const std::string& bytes, std::string& why, Wait wait = kForDisk)
{
    Draft d(path, kBytes);
    if (d.f)
        fwrite(bytes.data(), 1, bytes.size(), d.f);
    return d.Place(wait, why);
}

// A failure is worth one line in the log until a write works again: true when this one is it. `said`: the writer's own.
inline bool Tell(bool ok, bool& said)
{
    const bool first = !ok && !said;
    said = !ok;
    return first;
}
} // namespace wholefile
