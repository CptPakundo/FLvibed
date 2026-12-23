// core\iniwrite.h: single keys changed, added and removed in an ini file, every other byte as it was; a file that cannot be written or
// read stays. (Held against Windows' own calls over many more files: `flbench files`, tools\bench\files.cpp.)
#include <windows.h>

#include "test.h"

#include "iniwrite.h"
#include "settings_reset.h"

#include <fstream>
#include <iterator>

static std::string FileBytes(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}
static void PutBytes(const std::string& path, const std::string& bytes)
{
    std::ofstream(path, std::ios::binary | std::ios::trunc) << bytes;
}

void Test_iniwrite()
{
    const std::string ini = TempPath("iniwrite.ini", "iniwrite");
    const auto edited = [&](const std::string& was, const char* section, const char* key, const char* value) {
        PutBytes(ini, was);
        iniwrite::Edit e(ini);
        if (value)
            e.Set(section, key, value);
        else
            e.Remove(section, key);
        std::string why;
        CHECK(e.Write(wholefile::kNoWait, why) && why.empty());
        return FileBytes(ini);
    };
    const std::string file = "; c\r\n[S]\r\na=1\r\nK = 1\r\n\r\n; t\r\n[Other mod]\r\nkeep = me\r\n";
    CHECK(edited(file, "S", "k", "1") == file); // (reads so already)
    CHECK(edited(file, "s", "k", "2") == "; c\r\n[S]\r\na=1\r\nK =2\r\n\r\n; t\r\n[Other mod]\r\nkeep = me\r\n");
    CHECK(edited(file, "S", "n", "2") == "; c\r\n[S]\r\na=1\r\nK = 1\r\nn=2\r\n\r\n; t\r\n[Other mod]\r\nkeep = me\r\n");
    CHECK(edited(file, "S", "k", nullptr) == "; c\r\n[S]\r\na=1\r\n\r\n; t\r\n[Other mod]\r\nkeep = me\r\n");
    CHECK(edited(file, "U", "k", "2") == file + "[U]\r\nk=2\r\n");
    CHECK(edited("[S]\na=1\n", "S", "k", "2") == "[S]\na=1\nk=2\n");         // the file's own line end
    CHECK(edited("[S]\r\nk=1\r\na=1", "S", "k", "2") == "[S]\r\nk=2\r\na=1"); // no last line end: left so
    CHECK(edited("[S]\r\nk=1\r\nk=5\r\n", "S", "k", "2") == "[S]\r\nk=2\r\nk=5\r\n");
    CHECK(edited("\xef\xbb\xbf; c\r\n[S]\r\nk=1\r\n", "S", "k", "2") == "\xef\xbb\xbf; c\r\n[S]\r\nk=2\r\n");
    CHECK(edited("[S]\r\nk=1\r\n", "S", "k", "2\r\n[T]") == "[S]\r\nk=2\r\n"); // a value ends at its first line break
    {
        // UTF-16 stays UTF-16
        const wchar_t was[] = L"\xfeff[S]\r\nk=1\r\n", now[] = L"\xfeff[S]\r\nk=2\r\n";
        CHECK(edited(std::string(reinterpret_cast<const char*>(was), sizeof(was) - 2), "S", "k", "2") == std::string(reinterpret_cast<const char*>(now), sizeof(now) - 2));
    }
    // a read-only file: nothing to change says nothing, a change fails and leaves it
    PutBytes(ini, file);
    SetFileAttributesA(ini.c_str(), FILE_ATTRIBUTE_READONLY);
    std::string why;
    iniwrite::Edit same(ini), other(ini);
    same.Set("S", "k", "1"), other.Set("S", "k", "2");
    CHECK(same.Write(wholefile::kNoWait, why) && why.empty());
    CHECK(!other.Write(wholefile::kNoWait, why) && !why.empty() && FileBytes(ini) == file);
    SetFileAttributesA(ini.c_str(), FILE_ATTRIBUTE_NORMAL);
    // a file that is there and cannot be read is not taken for an empty one
    const HANDLE held = CreateFileA(ini.c_str(), GENERIC_READ, FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    iniwrite::Edit blind(ini);
    blind.Set("S", "k", "2");
    why.clear();
    CHECK(!blind.Write(wholefile::kNoWait, why) && !why.empty());
    CloseHandle(held);
    CHECK(FileBytes(ini) == file);
    DeleteFileA(ini.c_str());

    // a reset whose stamp cannot be written (settings_reset.h Run): the old files back in their place, tried again at the next start
    const std::string dir = TempPath("", "iniwrite"), pad = dir + "FLController.ini", own = dir + "FLvibed.ini";
    PutBytes(own, "[FLvibed]\r\nsettings_version = 2\r\n"), PutBytes(pad, "[Controller]\r\nrumble = 60\r\n");
    const std::string draft = own + "." + std::to_string(GetCurrentThreadId()) + ".tmp";
    CreateDirectoryA(draft.c_str(), nullptr); // (a folder where the stamp's draft goes)
    why.clear();
    CHECK(settings_reset::Run(dir.c_str(), why) == 0 && !why.empty());
    RemoveDirectoryA(draft.c_str());
    CHECK(FileBytes(own) == "[FLvibed]\r\nsettings_version = 2\r\n" && FileBytes(pad) == "[Controller]\r\nrumble = 60\r\n");
    CHECK(settings_reset::Run(dir.c_str()) == 2 && GetFileAttributesA(pad.c_str()) == INVALID_FILE_ATTRIBUTES);
    for (const std::string& f : {own, pad, own + settings_reset::kBackupSuffix, pad + settings_reset::kBackupSuffix})
        DeleteFileA(f.c_str());
}
