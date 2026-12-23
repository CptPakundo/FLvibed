// The files of the install the game runs from (EXE\Freelancer.exe's folder's parent), by their path under its folder, read
// whole: what the pure readers (core\game\screens\reticle_look.h Files: the looks, the pictures, the model reader) are handed
// in the game, on a worker thread.
#pragma once
#include "common.h"
#include "game/choices/choices.h" // (a file a choice of the player's stands for: that one)
#include "game/ini.h"
#include "game/screens/reticle_look.h"

#include <string>
#include <vector>

struct InstallFiles : reticlelook::Files
{
    std::string root = ini::DataPath("") + "..\\"; // ending in a backslash
    bool Read(const std::string& installPath, std::vector<uint8_t>& out) const override
    {
        if (installPath.empty())
            return false;
        const HANDLE h = CreateFileA(choices::FileOr(root + installPath).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return false;
        LARGE_INTEGER size{};
        bool ok = GetFileSizeEx(h, &size) && size.QuadPart >= 0 && size.QuadPart < (1ll << 30);
        if (ok)
        {
            out.resize(static_cast<size_t>(size.QuadPart));
            DWORD got = 0;
            ok = out.empty() || (ReadFile(h, out.data(), static_cast<DWORD>(out.size()), &got, nullptr) && got == out.size());
        }
        CloseHandle(h);
        return ok;
    }
    // (one seek and one read: a texture of a library of some 80 MB)
    bool ReadPart(const std::string& installPath, uint64_t at, size_t n, std::vector<uint8_t>& out, uint64_t* size) const override
    {
        if (installPath.empty() || n > (1u << 30))
            return false;
        const HANDLE h = CreateFileA(choices::FileOr(root + installPath).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return false;
        LARGE_INTEGER whole{}, to{};
        bool ok = GetFileSizeEx(h, &whole) && whole.QuadPart >= 0;
        if (ok && size)
            *size = static_cast<uint64_t>(whole.QuadPart);
        const uint64_t left = ok && at < static_cast<uint64_t>(whole.QuadPart) ? static_cast<uint64_t>(whole.QuadPart) - at : 0;
        out.resize(static_cast<size_t>(std::min<uint64_t>(n, left)));
        to.QuadPart = static_cast<LONGLONG>(at);
        DWORD got = 0;
        ok = ok && (out.empty() || (SetFilePointerEx(h, to, nullptr, FILE_BEGIN) &&
                                    ReadFile(h, out.data(), static_cast<DWORD>(out.size()), &got, nullptr) && got == out.size()));
        CloseHandle(h);
        return ok;
    }
};
