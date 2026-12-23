// FLvibed Subtitles: the edition's one read (edition.h): the MD5 of EXE\OfferBribeResources.dll through the OS (CryptoAPI).
#include "edition.h"

#include "game/choices/choices.h"
#include "log.h"

#include <windows.h>
#include <wincrypt.h>

#include <vector>
#pragma comment(lib, "advapi32.lib") // (CryptAcquireContext / CryptCreateHash: the MD5 the HD Edition installer compares)

namespace edition
{
// the file's MD5 as lower-case hex; empty when it cannot be read or hashed
static std::string Md5Of(const std::string& path)
{
    std::string hex;
    HANDLE f = CreateFileA(choices::FileOr(path).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return hex;
    HCRYPTPROV prov = 0;
    HCRYPTHASH hash = 0;
    bool ok = CryptAcquireContextA(&prov, nullptr, nullptr, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT) &&
              CryptCreateHash(prov, CALG_MD5, 0, 0, &hash);
    std::vector<BYTE> buf(64 * 1024);
    DWORD got = 0;
    while (ok && ReadFile(f, buf.data(), static_cast<DWORD>(buf.size()), &got, nullptr) && got > 0)
        ok = CryptHashData(hash, buf.data(), got, 0) != 0;
    BYTE sum[16];
    DWORD len = sizeof(sum);
    if (ok && CryptGetHashParam(hash, HP_HASHVAL, sum, &len, 0) && len == sizeof(sum))
    {
        static const char* kHex = "0123456789abcdef";
        for (BYTE b : sum)
            hex += kHex[b >> 4], hex += kHex[b & 15];
    }
    if (hash)
        CryptDestroyHash(hash);
    if (prov)
        CryptReleaseContext(prov, 0);
    CloseHandle(f);
    return hex;
}

Found Detect(const std::string& exeDir)
{
    const std::string md5 = Md5Of(exeDir + "OfferBribeResources.dll");
    Found f = Classify(md5);
    Log("edition: OfferBribeResources.dll md5 %s -> %s%s", md5.empty() ? "(not read)" : md5.c_str(), f.language,
        f.dubbed ? ", dubbed voices" : "");
    return f;
}

static bool g_have = false;
static Found g_this;

const Found& This()
{
    if (!g_have)
    {
        char path[MAX_PATH] = {};
        GetModuleFileNameA(nullptr, path, MAX_PATH); // EXE\Freelancer.exe
        std::string dir = path;
        dir.resize(dir.find_last_of("\\/") + 1);
        g_this = Detect(dir);
        g_have = true;
    }
    return g_this;
}

void Force(const std::string& md5)
{
    if (md5 == "-")
    {
        g_have = false;
        This();
        return;
    }
    g_this = Classify(md5);
    g_have = true;
    Log("edition: TEST taken as %s (md5 %s)%s", g_this.language, md5.c_str(), g_this.dubbed ? ", dubbed voices" : "");
}
} // namespace edition
