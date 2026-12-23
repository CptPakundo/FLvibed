// Keys of a settings file changed, added or removed, and the file written once, whole or not at all (core\wholefile.h): the one way
// FLvibed writes single keys; module_lint refuses WritePrivateProfileString in core\ and modules\. Every other byte stays: comments,
// blank lines, order, unknown keys and sections, the encoding, the line ends, a byte order mark.
// It reads a file as Windows' own calls do and puts a key where WritePrivateProfileString puts it, so GetPrivateProfileString reads
// back what was set (`flbench files` holds the two against each other, tools\bench\files.cpp). Where it differs from that call:
//   - a key that already reads as the value asked is left as it stands (Windows takes the blanks before the value away);
//   - a new line ends as the line before it does (Windows: always "\r\n");
//   - a last line with no end stays so when its own value changes or another line does (Windows ends it), and so do blanks or a Ctrl-Z after it;
//   - a removed key's line goes whole (Windows leaves the blanks before it);
//   - a value ends at its first line break.
// The names of FLvibed's own sections and keys are ASCII: the case of other letters is not folded.
// No log and no state here: it compiles into every part of the DLL, also before a log is open (settings.h Commit says a failure).
#pragma once
#include "wholefile.h"

#pragma comment(lib, "advapi32.lib") // (IsTextUnicode)

namespace iniwrite
{
class Edit
{
  public:
    explicit Edit(const std::string& path) : path_(path), wide_(wholefile::Wide(path)) { Read(); }
    const std::string& Path() const { return path_; }

    // The value as GetPrivateProfileString reads it, what was set here included; false: no such key.
    bool Get(const std::string& section, const std::string& key, std::string& out) const
    {
        const size_t at = Find(section, key).key;
        if (at == kNone)
            return false;
        out = Narrow(Reads(ValueOf(lines_[at])));
        return true;
    }

    void Set(const std::string& section, const std::string& key, const std::string& value)
    {
        asked_ = true;
        const std::wstring v = Widen(value.substr(0, value.find_first_of(std::string("\r\n\0", 3))));
        const Place p = Find(section, key);
        if (p.key != kNone)
        {
            Line& line = lines_[p.key];
            const std::wstring now = ValueOf(line);
            if (Reads(now) == Reads(v))
                return;
            // (from the '=' to the value's last letter, as Windows does; the blanks after it stay)
            const size_t last = now.find_last_not_of(Blanks());
            line.text.replace(line.eq + 1, last == std::wstring::npos ? 0 : last + 1, v);
            return;
        }
        size_t at = p.add;
        if (p.add == kNone)
        {
            at = End();
            Insert(at++, L"[" + Widen(section) + L"]");
        }
        Insert(at, Widen(key) + L"=" + v);
    }

    void Remove(const std::string& section, const std::string& key)
    {
        asked_ = true;
        const size_t at = Find(section, key).key;
        if (at != kNone)
            lines_.erase(lines_.begin() + static_cast<ptrdiff_t>(at));
    }

    // The file written when a byte of it changed; true: it holds what was asked (also: nothing to write). False: the old file stands as
    // it was, `why` says what failed. A file that is there and cannot be read is never written over.
    bool Write(wholefile::Wait wait, std::string& why)
    {
        if (!asked_)
            return true;
        if (error_)
        {
            why = path_ + " not read (error " + std::to_string(error_) + ")";
            return false;
        }
        const std::string bytes = Bytes();
        if (bytes == old_)
            return true;
        if (!wholefile::Write(wide_, bytes, why, wait))
            return false;
        old_ = bytes;
        return true;
    }

  private:
    static constexpr size_t kNone = static_cast<size_t>(-1);
    enum Kind : char { Blank, Section, Key, Other };
    // Letters as Windows sees them: a byte each in an ANSI file (taken as they are, no code page), UTF-16 in a Unicode one.
    struct Line
    {
        std::wstring text, end; // the line, and what ends it ("": the file's last)
        std::wstring name;      // a section's or a key's
        size_t eq = 0;          // a key's '='
        Kind kind = Blank;
    };
    struct Place
    {
        size_t key = kNone; // the key's line
        size_t add = kNone; // where a new key of the section goes; kNone: no such section
    };

    static std::wstring Blanks() { return std::wstring(L" \t\v\f\x1a\0", 6); }
    static std::wstring Trim(const std::wstring& s)
    {
        const std::wstring blanks = Blanks();
        const size_t a = s.find_first_not_of(blanks);
        return a == std::wstring::npos ? std::wstring() : s.substr(a, s.find_last_not_of(blanks) + 1 - a);
    }
    static std::wstring ValueOf(const Line& line) { return line.text.substr(line.eq + 1); }
    // a value as Windows hands it out: no blanks round it, one pair of quotes off
    static std::wstring Reads(const std::wstring& value)
    {
        const std::wstring v = Trim(value);
        const bool quoted = v.size() > 1 && v.front() == v.back() && (v.front() == L'"' || v.front() == L'\'');
        return quoted ? v.substr(1, v.size() - 2) : v;
    }
    static wchar_t Fold(wchar_t c) { return c >= L'A' && c <= L'Z' ? static_cast<wchar_t>(c + 32) : c; }
    static bool Same(const std::wstring& a, const std::wstring& b)
    {
        return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](wchar_t x, wchar_t y) { return Fold(x) == Fold(y); });
    }

    std::wstring Widen(const std::string& s) const
    {
        if (unicode_)
            return wholefile::Wide(s);
        std::wstring w;
        for (const char c : s)
            w += static_cast<unsigned char>(c);
        return w;
    }
    std::string Narrow(const std::wstring& w) const
    {
        std::string s;
        if (!unicode_)
            for (const wchar_t c : w)
                s += static_cast<char>(c);
        else if (const int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr); n > 0)
        {
            s.resize(static_cast<size_t>(n));
            WideCharToMultiByte(CP_ACP, 0, w.c_str(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
        }
        return s;
    }

    static Line Parsed(std::wstring text, std::wstring end)
    {
        Line line;
        line.text = std::move(text), line.end = std::move(end);
        const std::wstring& t = line.text;
        const size_t a = t.find_first_not_of(Blanks());
        if (a == std::wstring::npos)
            return line;
        line.kind = Other;
        if (t[a] == L'[') // (its name ends at the first ']', or with the line)
            line.kind = Section, line.name = Trim(t.substr(a + 1, t.find(L']', a) - a - 1)); // (npos: to the end)
        else if (const size_t eq = t.find(L'=', a); t[a] != L';' && eq != std::wstring::npos)
            line.kind = Key, line.eq = eq, line.name = Trim(t.substr(a, eq - a));
        return line;
    }

    void Read()
    {
        const HANDLE h = CreateFileW(wide_.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
        {
            error_ = GetLastError();
            if (error_ == ERROR_FILE_NOT_FOUND || error_ == ERROR_PATH_NOT_FOUND)
                error_ = 0; // (a new file)
            return;
        }
        LARGE_INTEGER size{};
        DWORD got = 0;
        if (!GetFileSizeEx(h, &size))
            error_ = GetLastError();
        else if (size.QuadPart > kMost)
            error_ = ERROR_FILE_TOO_LARGE;
        else
        {
            old_.resize(static_cast<size_t>(size.QuadPart));
            if (!old_.empty() && !ReadFile(h, &old_[0], static_cast<DWORD>(old_.size()), &got, nullptr))
                error_ = GetLastError();
            else if (got != old_.size())
                error_ = ERROR_HANDLE_EOF;
        }
        CloseHandle(h);
        if (error_)
            return;
        // Windows' own question, so both take one file for the same: the mark, or text that looks like UTF-16
        unicode_ = !old_.empty() && IsTextUnicode(old_.data(), static_cast<int>(old_.size()), nullptr);
        std::wstring all;
        if (unicode_)
        {
            mark_ = old_.compare(0, 2, "\xff\xfe") == 0;
            const size_t from = mark_ ? 2 : 0, n = (old_.size() - from) / sizeof(wchar_t);
            all.resize(n);
            if (n)
                memcpy(&all[0], old_.data() + from, n * sizeof(wchar_t));
            odd_ = old_.substr(from + n * sizeof(wchar_t));
        }
        else
            all = Widen(old_);
        for (size_t at = 0; at < all.size();)
        {
            const size_t found = all.find_first_of(L"\r\n", at), stop = found == std::wstring::npos ? all.size() : found;
            const size_t next = stop + (stop == all.size() ? 0 : all.compare(stop, 2, L"\r\n") == 0 ? 2 : 1);
            lines_.push_back(Parsed(all.substr(at, stop - at), all.substr(stop, next - stop)));
            at = next;
        }
    }

    std::string Bytes() const
    {
        std::wstring all;
        for (const Line& line : lines_)
            all += line.text, all += line.end;
        if (!unicode_)
            return Narrow(all);
        std::string s = mark_ ? "\xff\xfe" : "";
        s.append(reinterpret_cast<const char*>(all.data()), all.size() * sizeof(wchar_t));
        return s + odd_;
    }

    // Past the last line, but before blanks that end the file with no line end (a Ctrl-Z of old editors').
    size_t End() const { return lines_.size() - (!lines_.empty() && lines_.back().kind == Blank && lines_.back().end.empty()); }

    // The first section of that name, the first key in it; a later one of either is never read. A new key goes after the section's last
    // key; where the section ends the file with blank lines, after those.
    Place Find(const std::string& section, const std::string& key) const
    {
        const std::wstring s = Trim(Widen(section)), k = Trim(Widen(key));
        Place p;
        size_t at = 0;
        while (at < lines_.size() && !(lines_[at].kind == Section && Same(lines_[at].name, s)))
            ++at;
        if (at == lines_.size())
            return p;
        p.add = ++at;
        for (; at < lines_.size() && lines_[at].kind != Section; ++at)
            if (lines_[at].kind == Key)
            {
                if (Same(lines_[at].name, k))
                    return p.key = at, p;
                p.add = at + 1;
            }
        if (at == lines_.size() && End() > p.add && lines_[End() - 1].kind == Blank)
            p.add = End();
        return p;
    }

    void Insert(size_t at, const std::wstring& text)
    {
        // (as the line before it ends, or where that one has no end the file's first; none yet: Windows')
        std::wstring end = at ? lines_[at - 1].end : lines_.empty() ? std::wstring() : lines_[0].end;
        if (end.empty())
            end = lines_.empty() || lines_[0].end.empty() ? L"\r\n" : lines_[0].end;
        if (at && lines_[at - 1].end.empty())
            lines_[at - 1].end = end;
        lines_.insert(lines_.begin() + static_cast<ptrdiff_t>(at), Parsed(text, end));
    }

    static constexpr LONGLONG kMost = 64 << 20; // (no settings file: not read into the game's memory)
    std::string path_;
    std::wstring wide_;
    std::string old_; // the file's bytes as they are on the disk
    std::vector<Line> lines_;
    std::string odd_;                       // a Unicode file's half letter at its end
    DWORD error_ = 0;                       // the file is there and was not read: Windows' reason
    bool unicode_ = false, mark_ = false, asked_ = false;
};
} // namespace iniwrite
