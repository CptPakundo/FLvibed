// FLvibed - the logs' path scrub (164_ idea 3, 17 Nov 2026): a log a player posts on a public issue must not carry his
// Windows user name. Every line a log file gets (core\log.cpp LogTo) has the game folder written as "<game>" and the user
// profile folder as "%USERPROFILE%", matched without case (Windows folder names are the same folder in any case).
// The game folder goes first: a game installed under the profile reads "<game>\EXE\...", not "%USERPROFILE%\...".
// Host-free: tests\unit\log_channel_test.cpp.
#pragma once
#include <cstddef>
#include <string>

namespace logscrub
{
inline char Lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }
// Lower case, and '/' read as '\' (a path printed with forward slashes is the same folder)
inline char Fold(char c) { return c == '/' ? '\\' : Lower(c); }

// Replaces every case-insensitive occurrence of `from` (a folder, no trailing slash; under 3 characters it is ignored, so
// an empty or root-only value never rewrites a line) by `to`. Only at a path boundary: the character after the match must
// be the end, a '\' or a '/', so "C:\Games\FL" never rewrites "C:\Games\FL2".
inline void Replace(std::string& line, const std::string& from, const char* to)
{
    const size_t n = from.size();
    if (n < 3 || line.size() < n)
        return;
    const std::string with(to);
    for (size_t i = 0; i + n <= line.size();)
    {
        size_t k = 0;
        while (k < n && Fold(line[i + k]) == Fold(from[k]))
            ++k;
        const bool boundary = i + n == line.size() || line[i + n] == '\\' || line[i + n] == '/';
        if (k == n && boundary)
        {
            line.replace(i, n, with);
            i += with.size();
        }
        else
            ++i;
    }
}

// `folder` without its trailing slashes
inline std::string Trimmed(std::string folder)
{
    while (!folder.empty() && (folder.back() == '\\' || folder.back() == '/'))
        folder.pop_back();
    return folder;
}

// The user name as a whole path part ("D:\<folder>\<name>\..." from a Documents folder moved to another drive), not inside a
// longer part: between two of '\' '/' (or the line's end after it). Names under 3 characters are left (too many false hits).
inline void ReplacePart(std::string& line, const std::string& part, const char* to)
{
    const size_t n = part.size();
    if (n < 3 || line.size() < n + 1 || part.find_first_of("\\/") != std::string::npos)
        return;
    const std::string with(to);
    for (size_t i = 1; i + n <= line.size();)
    {
        size_t k = 0;
        while (k < n && Lower(line[i + k]) == Lower(part[k]))
            ++k;
        const bool before = line[i - 1] == '\\' || line[i - 1] == '/';
        const bool after = i + n == line.size() || line[i + n] == '\\' || line[i + n] == '/';
        if (k == n && before && after)
        {
            line.replace(i, n, with);
            i += with.size();
        }
        else
            ++i;
    }
}

// `profileShort`: the profile's 8.3 form ("C:\<folder>\NAME~1") when it has one; `userName`: the Windows user name, kept out
// of any other path that names it as a folder.
inline void Scrub(std::string& line, const std::string& gameDir, const std::string& profileDir, const std::string& profileShort = "",
                  const std::string& userName = "")
{
    Replace(line, Trimmed(gameDir), "<game>");
    Replace(line, Trimmed(profileDir), "%USERPROFILE%");
    Replace(line, Trimmed(profileShort), "%USERPROFILE%");
    ReplacePart(line, userName, "%USERNAME%");
}
} // namespace logscrub
