// core\game\fontsource.cpp: the chain's order (the maintainer's, 4 Dec 2026), the pinned files' refusal, fail-closed with nothing
// found, the font file's family names, SHA-256, and gamefont's sourcing hook. Every PC read goes through a fake Env: no registry,
// no network, no font installed; the one real read is a known Windows font for the name reader (skipped when absent) and the
// test install's Agency FB for the pins (skipped without it). The PC's real paths run only in the probe at this file's end
// (fltest -fontprobe: never in the test run).
#include "test.h"

#include "game/fontsource.h"
#include "game/gamefont.h"
#include "log.h"

#include <cstdio>
#include <map>
#include <memory>

namespace
{
void Put16(std::vector<u8>& b, u32 v) { b.push_back(static_cast<u8>(v >> 8)), b.push_back(static_cast<u8>(v)); }
void Put32(std::vector<u8>& b, u32 v) { Put16(b, v >> 16), Put16(b, v & 0xFFFF); }

// A 'name' table with one Windows (UTF-16BE) record of id `id`, after a Mac Roman record of id 1 for id 1 (none for id 16: the
// name then comes from the id 16 record alone).
std::vector<u8> NameTable(const std::wstring& family, u32 id)
{
    std::vector<u8> t;
    const bool mac = id == 1;
    const u32 wlen = static_cast<u32>(family.size() * 2), mlen = mac ? static_cast<u32>(family.size()) : 0;
    Put16(t, 0), Put16(t, mac ? 2 : 1), Put16(t, mac ? 6 + 24 : 6 + 12);
    if (mac)
        Put16(t, 1), Put16(t, 0), Put16(t, 0), Put16(t, 1), Put16(t, mlen), Put16(t, 0); // Mac Roman, id 1
    Put16(t, 3), Put16(t, 1), Put16(t, 0x409), Put16(t, id), Put16(t, wlen), Put16(t, mlen); // Windows, id `id`
    if (mac)
        for (wchar_t c : family)
            t.push_back(static_cast<u8>(c));
    for (wchar_t c : family)
        Put16(t, static_cast<u32>(c));
    return t;
}

// One TrueType font with only a name table, starting at `base` in its file (a collection's member).
void AppendFont(std::vector<u8>& f, const std::wstring& family, u32 id = 1)
{
    const u32 base = static_cast<u32>(f.size());
    const std::vector<u8> name = NameTable(family, id);
    Put32(f, 0x00010000), Put16(f, 1), Put16(f, 0), Put16(f, 0), Put16(f, 0);
    Put32(f, 0x6E616D65), Put32(f, 0), Put32(f, base + 28), Put32(f, static_cast<u32>(name.size()));
    f.insert(f.end(), name.begin(), name.end());
}
std::vector<u8> Font(const std::wstring& family, u32 id = 1)
{
    std::vector<u8> f;
    AppendFont(f, family, id);
    return f;
}

std::wstring Lower(std::wstring s)
{
    for (wchar_t& c : s)
        c = static_cast<wchar_t>(c >= L'A' && c <= L'Z' ? c - L'A' + L'a' : c);
    return s;
}

struct FakeEnv : fontsrc::Env
{
    std::map<std::wstring, std::vector<u8>> files; // full path -> bytes
    std::vector<std::wstring> installs, pcDirs, installed, loaded;
    std::wstring store = L"S:\\EXE\\FLvibed\\fonts\\";
    int asked = 0, fetches = 0;
    std::vector<std::wstring> fetchedTo;

    std::vector<std::wstring> InstallFontDirs(const std::wstring&) override { return ++asked, installs; }
    std::vector<std::wstring> PcFontDirs() override { return ++asked, pcDirs; }
    std::vector<std::wstring> FontFiles(const std::wstring& dir) override
    {
        ++asked;
        std::vector<std::wstring> out;
        for (const auto& f : files)
            if (f.first.size() > dir.size() && f.first.compare(0, dir.size(), dir) == 0 && f.first.find(L'\\', dir.size()) == std::wstring::npos)
                out.push_back(f.first);
        return out;
    }
    bool Read(const std::wstring& file, u32 offset, u32 size, std::vector<u8>& out) override
    {
        ++asked;
        out.clear();
        const auto it = files.find(file);
        if (it == files.end() || offset > it->second.size())
            return false;
        const size_t n = std::min<size_t>(size, it->second.size() - offset);
        out.assign(it->second.begin() + offset, it->second.begin() + offset + n);
        return true;
    }
    bool Visible(const std::wstring& family) override
    {
        ++asked;
        for (const std::wstring& f : installed)
            if (Lower(f) == Lower(family))
                return true;
        for (const std::wstring& file : loaded)
            for (const std::wstring& n : fontsrc::FamilyNames(*this, file))
                if (Lower(n) == Lower(family))
                    return true;
        return false;
    }
    bool LoadPrivate(const std::wstring& file) override { return ++asked, loaded.push_back(file), true; }
    std::wstring StoreDir() override { return ++asked, store; }
    bool StartFetch(const fontsrc::Pin&, const std::wstring& dest) override { return ++asked, ++fetches, fetchedTo.push_back(dest), true; }
};

// A real file's bytes, for the name reader on a real font.
struct DiskEnv : FakeEnv
{
    bool Read(const std::wstring& file, u32 offset, u32 size, std::vector<u8>& out) override
    {
        out.clear();
        FILE* f = _wfopen(file.c_str(), L"rb");
        if (!f)
            return false;
        bool ok = fseek(f, static_cast<long>(offset), SEEK_SET) == 0;
        if (ok)
        {
            out.resize(size);
            out.resize(fread(out.data(), 1, size, f));
        }
        fclose(f);
        return ok;
    }
};

bool Has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

std::vector<u8> ReadFileBytes(const std::string& path)
{
    std::vector<u8> b;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f)
        return b;
    u8 buf[65536];
    for (size_t n; (n = fread(buf, 1, sizeof(buf), f)) > 0;)
        b.insert(b.end(), buf, buf + n);
    fclose(f);
    return b;
}

// The fake hook answers for one face (g_hookFace), "off" for every other (gamefont then answers as before the hook).
int g_hookAnswer = 0, g_hookCalls = 0;
std::wstring g_hookFace = L"FLvibed Test Missing Face";
int FakeHook(const std::wstring&, const std::wstring& face)
{
    if (face != g_hookFace)
        return gamefont::kSourcerOff;
    ++g_hookCalls;
    return g_hookAnswer;
}

// Windows' GDI has the family (as gamefont's own check).
int CALLBACK OnFamily(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM found) { return *reinterpret_cast<bool*>(found) = true, 0; }
bool Installed(const wchar_t* family)
{
    HDC dc = GetDC(nullptr);
    if (!dc)
        return false;
    LOGFONTW lf = {};
    lf.lfCharSet = DEFAULT_CHARSET;
    wcscpy_s(lf.lfFaceName, family);
    bool found = false;
    EnumFontFamiliesExW(dc, &lf, OnFamily, reinterpret_cast<LPARAM>(&found), 0);
    ReleaseDC(nullptr, dc);
    return found;
}
} // namespace

void Test_fontsource()
{
    // ---- SHA-256: FIPS 180-4's examples, the two-block padding edge and a long input
    CHECK(fontsrc::Sha256Hex("", 0) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(fontsrc::Sha256Hex("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const char* m56 = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    CHECK(fontsrc::Sha256Hex(m56, strlen(m56)) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    const std::string million(1000000, 'a');
    CHECK(fontsrc::Sha256Hex(million.data(), million.size()) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");

    // ---- the pins: https hosts only, every one with a size and 64 hex digits; Agency FB's two from HD Edition's GitHub; no house face
    size_t pinCount = 0;
    const fontsrc::Pin* pins = fontsrc::Pins(pinCount);
    CHECK(pinCount == 2);
    for (size_t i = 0; i < pinCount; ++i)
    {
        CHECK(pins[i].size > 0 && strlen(pins[i].sha256) == 64);
        CHECK(pins[i].source == fontsrc::HdeGithub);
        CHECK(std::wstring(pins[i].family) == L"Agency FB");
    }
    {
        const fontsrc::Pin abc = {L"X", L"x.ttf", fontsrc::HdeGithub, L"h", L"/p", 3, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"};
        std::string why;
        CHECK(fontsrc::Matches(abc, {'a', 'b', 'c'}, why));
        CHECK(!fontsrc::Matches(abc, {'a', 'b', 'd'}, why) && Has(why, "SHA-256"));
        CHECK(!fontsrc::Matches(abc, {'a', 'b'}, why) && Has(why, "bytes"));
    }

    // ---- the name reader: ids 1 and 16, a collection's every member, refusals
    {
        FakeEnv e;
        e.files[L"A:\\one.ttf"] = Font(L"Agency FB");
        e.files[L"A:\\typo.ttf"] = Font(L"Big Shoulders", 16);
        std::vector<u8> ttc;
        Put32(ttc, 0x74746366), Put32(ttc, 0x00010000), Put32(ttc, 2), Put32(ttc, 20), Put32(ttc, 0);
        AppendFont(ttc, L"First Face");
        const u32 second = static_cast<u32>(ttc.size());
        ttc[16] = static_cast<u8>(second >> 24), ttc[17] = static_cast<u8>(second >> 16), ttc[18] = static_cast<u8>(second >> 8), ttc[19] = static_cast<u8>(second);
        AppendFont(ttc, L"Second Face");
        e.files[L"A:\\pair.ttc"] = ttc;
        std::vector<u8> cut = Font(L"Cut Face");
        cut.resize(cut.size() - 4); // the strings run past the table's end
        e.files[L"A:\\cut.ttf"] = cut;
        e.files[L"A:\\junk.ttf"] = std::vector<u8>(100, 0x41);
        const std::vector<std::wstring> one = fontsrc::FamilyNames(e, L"A:\\one.ttf");
        CHECK(one.size() == 1 && one[0] == L"Agency FB"); // (the Mac Roman and the Windows record agree: one name)
        const std::vector<std::wstring> typo = fontsrc::FamilyNames(e, L"A:\\typo.ttf");
        CHECK(typo.size() == 1 && typo[0] == L"Big Shoulders"); // (from the id 16 record: it has no other)
        const std::vector<std::wstring> pair = fontsrc::FamilyNames(e, L"A:\\pair.ttc");
        CHECK(pair.size() == 2 && pair[0] == L"First Face" && pair[1] == L"Second Face");
        CHECK(fontsrc::FamilyNames(e, L"A:\\junk.ttf").empty());
        CHECK(fontsrc::FamilyNames(e, L"A:\\missing.ttf").empty());
        const std::vector<std::wstring> cutNames = fontsrc::FamilyNames(e, L"A:\\cut.ttf");
        CHECK(cutNames.size() <= 1); // (the record past the end is dropped; the Mac one before it may stay)
        // a real font file: Windows' Arial (every Windows has it; skipped when not)
        DiskEnv d;
        wchar_t win[MAX_PATH];
        const UINT wn = GetWindowsDirectoryW(win, MAX_PATH);
        const std::wstring arial = std::wstring(win, wn) + L"\\Fonts\\arial.ttf";
        if (wn && GetFileAttributesW(arial.c_str()) != INVALID_FILE_ATTRIBUTES)
        {
            bool found = false;
            for (const std::wstring& n : fontsrc::FamilyNames(d, arial))
                found = found || n == L"Arial";
            CHECK(found);
        }
    }

    // ---- the chain's order: every source present, then each taken away in turn
    const std::wstring fam = L"Agency FB";
    FakeEnv e;
    e.installs = {L"R:\\DATA\\FONTS\\", L"O:\\DATA\\FONTS\\"};
    e.pcDirs = {L"P:\\Fonts\\"};
    e.files[L"R:\\DATA\\FONTS\\agencyr.ttf"] = Font(fam);
    e.files[L"R:\\DATA\\FONTS\\agencyb.ttf"] = Font(fam);
    e.files[L"R:\\DATA\\FONTS\\other.ttf"] = Font(L"Arial Unicode MS");
    e.files[L"O:\\DATA\\FONTS\\a.ttf"] = Font(L"AGENCY FB"); // (family names match whatever their case)
    e.files[L"P:\\Fonts\\cloud.ttf"] = Font(fam);
    e.installed = {fam};
    {
        // level 0: nothing is asked of the PC at all
        const fontsrc::Result r = fontsrc::Find(fam, L"R:\\DATA\\", 0, e);
        CHECK(r.source == fontsrc::None && e.asked == 0 && e.loaded.empty());
    }
    {
        const fontsrc::Result r = fontsrc::Find(fam, L"R:\\DATA\\", 1, e);
        CHECK(r.source == fontsrc::GameFiles);
        CHECK(r.files.size() == 2); // the regular and the bold, not the other family's file
    }
    e.files.erase(L"R:\\DATA\\FONTS\\agencyr.ttf"), e.files.erase(L"R:\\DATA\\FONTS\\agencyb.ttf"), e.loaded.clear();
    CHECK(fontsrc::Find(fam, L"R:\\DATA\\", 1, e).source == fontsrc::OtherInstall);
    e.files.erase(L"O:\\DATA\\FONTS\\a.ttf"), e.loaded.clear();
    {
        const fontsrc::Result r = fontsrc::Find(fam, L"R:\\DATA\\", 1, e);
        CHECK(r.source == fontsrc::Windows && r.files.empty() && e.loaded.empty());
    }
    e.installed.clear();
    CHECK(fontsrc::Find(fam, L"R:\\DATA\\", 1, e).source == fontsrc::PcFile);
    e.files.erase(L"P:\\Fonts\\cloud.ttf"), e.loaded.clear();
    {
        // nothing local; downloads off: fail closed, no fetch, the reason given
        const fontsrc::Result r = fontsrc::Find(fam, L"R:\\DATA\\", 1, e);
        CHECK(r.source == fontsrc::None && r.files.empty() && e.fetches == 0);
        CHECK(Has(r.why, "downloads off"));
    }
    {
        // level 2: nothing stored yet - both pinned files are asked of the worker, nothing used now
        const fontsrc::Result r = fontsrc::Find(fam, L"R:\\DATA\\", 2, e);
        CHECK(r.source == fontsrc::None && e.fetches == 2 && e.loaded.empty());
        CHECK(e.fetchedTo.size() == 2 && e.fetchedTo[0].compare(0, e.store.size(), e.store) == 0);
        CHECK(Has(r.why, "fetching 2"));
    }
    {
        // a stored file that is not the pinned one: refused, not loaded, fetched again; the log's reason names it
        e.fetches = 0;
        e.files[e.store + L"AGENCYR.TTF"] = Font(fam); // a real font of that family, but not the pinned bytes
        const fontsrc::Result r = fontsrc::Find(fam, L"R:\\DATA\\", 2, e);
        CHECK(r.source == fontsrc::None && e.loaded.empty());
        CHECK(Has(r.why, "refused") && Has(r.why, "pinned"));
        CHECK(e.fetches == 2);
    }
    {
        // no store folder: nothing fetched, said so
        FakeEnv n = e;
        n.store.clear(), n.fetches = 0;
        const fontsrc::Result r = fontsrc::Find(fam, L"R:\\DATA\\", 3, n);
        CHECK(r.source == fontsrc::None && n.fetches == 0 && Has(r.why, "no store folder"));
    }
    {
        // a house typeface: the same chain by its family name; no file pinned for it (not decided), so nothing fetched
        FakeEnv h;
        h.installs = {L"R:\\DATA\\FONTS\\"};
        const fontsrc::Result none = fontsrc::Find(L"Big Shoulders", L"R:\\DATA\\", 3, h);
        CHECK(none.source == fontsrc::None && h.fetches == 0 && Has(none.why, "no file pinned"));
        h.pcDirs = {L"U:\\Fonts\\"};
        h.files[L"U:\\Fonts\\BigShoulders.ttf"] = Font(L"Big Shoulders", 16);
        CHECK(fontsrc::Find(L"Big Shoulders", L"R:\\DATA\\", 1, h).source == fontsrc::PcFile);
    }
    // the pinned bytes themselves: the test install's Agency FB (HD Edition's own files) passes, one byte changed fails
    if (NeedInstall("the test install's DATA\\Fonts\\AGENCYR.TTF / AGENCYB.TTF (the pins)"))
    {
        FakeEnv g = e;
        g.fetches = 0, g.loaded.clear();
        const std::vector<u8> reg = ReadFileBytes(g_test.install + "\\DATA\\Fonts\\AGENCYR.TTF");
        const std::vector<u8> bold = ReadFileBytes(g_test.install + "\\DATA\\Fonts\\AGENCYB.TTF");
        CHECK(!reg.empty() && !bold.empty());
        g.files[g.store + L"AGENCYR.TTF"] = reg;
        g.files[g.store + L"AGENCYB.TTF"] = bold;
        const fontsrc::Result ok = fontsrc::Find(fam, L"R:\\DATA\\", 2, g);
        CHECK(ok.source == fontsrc::HdeGithub && ok.files.size() == 2 && g.fetches == 0);
        // tampered after a good fetch: refused on the next load, the other file alone still loads, the bad one is fetched again
        g.files[g.store + L"AGENCYR.TTF"][100] ^= 0x01;
        g.loaded.clear();
        const fontsrc::Result bad = fontsrc::Find(fam, L"R:\\DATA\\", 2, g);
        CHECK(Has(bad.why, "refused") && g.fetches == 1);
        bool tamperedLoaded = false;
        for (const std::wstring& f : g.loaded)
            tamperedLoaded = tamperedLoaded || f == g.store + L"AGENCYR.TTF";
        CHECK(!tamperedLoaded);
    }

    // ---- the level: read from the file at the first resolve, by the row's own parse and clamp, never written into the setting
    {
        const int was = fontsrc::g_hudFontSource;
        fontsrc::g_hudFontSource = 0; // (a known value before any settings load; the row's default is 3, the unit run sets 0: main.cpp)
        const std::string ini = TempPath("fontsrc_level.ini");
        auto level = [&](const char* text) { return WriteTextFile(ini, text) ? fontsrc::ReadLevel(ini) : -100; };
        CHECK(level("[Controller]\nhud_font_source = 2\n") == 2); // no settings load needed: the file's value
        CHECK(fontsrc::g_hudFontSource == 0);                    // (the setting itself untouched)
        CHECK(level("[Controller]\nhud_font_source = 9\n") == 3); // clamped to the row's 0..3
        CHECK(level("[Controller]\nhud_font_source = -4\n") == 0);
        CHECK(level("[Controller]\nhud_font_source = lots\n") == 0); // does not parse: the setting's value
        CHECK(level("[Controller]\nother = 1\n") == 0);              // no such line: the setting's value
        CHECK(level("[Autopilot]\nhud_font_source = 2\n") == 0);     // another section's
        fontsrc::g_hudFontSource = 1;
        CHECK(level("[Controller]\nother = 1\n") == 1); // (a value the settings' load already set stays the answer without a line)
        CHECK(fontsrc::ReadLevel("") == 1);             // no file: the setting's value
        // held for the logic's life: read once, a later change of the setting not seen (the next start)
        fontsrc::LatchLevel(-1);
        fontsrc::g_hudFontSource = 0;
        const int first = fontsrc::Level(); // (the unit run's DllDir has no FLController.ini: the setting's 0)
        fontsrc::g_hudFontSource = 3;
        CHECK(fontsrc::Level() == first);
        fontsrc::LatchLevel(2);
        CHECK(fontsrc::Level() == 2);
        fontsrc::LatchLevel(-1);
        fontsrc::g_hudFontSource = was;
    }

    // ---- gamefont's hook: asked for every face that did not appear with the game's own files; kSourcerOff = as before the hook
    {
        const std::string data = TempPath("", "fontsrc_data");
        CreateDirectoryA((data + "FONTS").c_str(), nullptr);
        CHECK(WriteTextFile(data + "FONTS\\fonts.ini", "[TrueType]\nnickname = HudSmall\nfont = FLvibed Test Missing Face\n"));
        const std::wstring wdata(data.begin(), data.end());
        const gamefont::Sourcer real = gamefont::SetSourcer(&FakeHook);
        CHECK(real != nullptr); // (fontsource.cpp set its own: linked here as in the game)
        g_hookFace = L"FLvibed Test Missing Face";
        g_hookAnswer = fontsrc::OtherInstall, g_hookCalls = 0;
        gamefont::LoadFrom(wdata);
        CHECK(g_hookCalls == 1 && gamefont::LabelSource() == fontsrc::OtherInstall);
        CHECK(std::wstring(gamefont::LabelFace()) == L"FLvibed Test Missing Face");
        g_hookAnswer = fontsrc::None, g_hookCalls = 0;
        CHECK(!gamefont::LoadFrom(wdata));
        CHECK(g_hookCalls == 1 && gamefont::LabelSource() == 0 && std::wstring(gamefont::LabelFace()) == L"Segoe UI");
        g_hookAnswer = gamefont::kSourcerOff, g_hookCalls = 0;
        CHECK(!gamefont::LoadFrom(wdata) && g_hookCalls == 1 && gamefont::LabelSource() == 0); // off: the fallback, as before
        // the order (the maintainer's, 4 Dec 2026): a face Windows has and the running install's files lack - with sourcing on
        // the hook decides (another install's file outranks Windows'); off, Windows' as before the hook
        if (Installed(L"Arial"))
        {
            const std::string win = TempPath("", "fontsrc_win");
            CreateDirectoryA((win + "FONTS").c_str(), nullptr);
            CHECK(WriteTextFile(win + "FONTS\\fonts.ini", "[TrueType]\nnickname = HudSmall\nfont = Arial\n"));
            const std::wstring wwin(win.begin(), win.end());
            g_hookFace = L"Arial";
            g_hookAnswer = fontsrc::OtherInstall, g_hookCalls = 0;
            CHECK(gamefont::LoadFrom(wwin) && g_hookCalls == 1 && gamefont::LabelSource() == fontsrc::OtherInstall);
            g_hookAnswer = fontsrc::Windows, g_hookCalls = 0;
            CHECK(gamefont::LoadFrom(wwin) && gamefont::LabelSource() == fontsrc::Windows);
            g_hookAnswer = gamefont::kSourcerOff, g_hookCalls = 0;
            CHECK(gamefont::LoadFrom(wwin) && g_hookCalls == 1 && gamefont::LabelSource() == 2); // off: Windows', as before
            // the game's own hook at level 0 (the default): Windows' as before, nothing of the PC asked
            gamefont::SetSourcer(real);
            fontsrc::LatchLevel(0);
            CHECK(gamefont::LoadFrom(wwin) && gamefont::LabelSource() == 2);
            gamefont::SetSourcer(&FakeHook);
        }
        // the game's own hook with its setting off (the default): nothing found elsewhere, the fallback as before
        gamefont::SetSourcer(real);
        fontsrc::LatchLevel(0);
        CHECK(fontsrc::g_hudFontSource == 0);
        CHECK(fontsrc::SourceFace(wdata, L"FLvibed Test Missing Face") == gamefont::kSourcerOff);
        CHECK(!gamefont::LoadFrom(wdata) && gamefont::LabelSource() == 0);
        fontsrc::LatchLevel(-1);
        g_hookFace = L"FLvibed Test Missing Face";
        gamefont::Forget();
    }
}

// fltest -fontprobe [install]: the service at level 1 on this PC's real paths (the registry's install entries, Steam's libraries,
// GOG's keys, GDI's enumeration), the running install being the given one (the test install by default). Prints what each step
// found; checks nothing (the answers are the PC's). Never fetches (level 1). Reads font files only in the given install's DATA\FONTS:
// the other installs found are listed, not opened, and the PC's unregistered font folders are not scanned (the 4 Dec 2026 brief:
// only the test install and Windows' fonts are read); -fontprobe-all lifts both limits.
namespace
{
struct ProbeEnv : fontsrc::Env
{
    fontsrc::Env& pc;
    std::wstring own; // the given install's DATA\FONTS\ (lower case)
    bool all;
    ProbeEnv(fontsrc::Env& p, const std::wstring& ownFonts, bool openAll) : pc(p), own(Lower(ownFonts)), all(openAll) {}
    std::vector<std::wstring> InstallFontDirs(const std::wstring& dataDir) override { return pc.InstallFontDirs(dataDir); }
    std::vector<std::wstring> PcFontDirs() override
    {
        if (all)
            return pc.PcFontDirs();
        printf("    (the PC's unregistered font folders: not scanned in this run)\n");
        return {};
    }
    std::vector<std::wstring> FontFiles(const std::wstring& dir) override
    {
        if (all || Lower(dir) == own)
            return pc.FontFiles(dir);
        printf("    (%ls: listed, not opened in this run)\n", dir.c_str());
        return {};
    }
    bool Read(const std::wstring& file, u32 offset, u32 size, std::vector<u8>& out) override { return pc.Read(file, offset, size, out); }
    bool Visible(const std::wstring& family) override { return pc.Visible(family); }
    bool LoadPrivate(const std::wstring& file) override { return pc.LoadPrivate(file); }
    std::wstring StoreDir() override { return pc.StoreDir(); }
    bool StartFetch(const fontsrc::Pin&, const std::wstring&) override { return false; } // (level 1 never asks; refused anyway)
};

// gamefont's hook for the probe: the game's SourceFace with the probe's limits (the chain at the held level over ProbeEnv).
ProbeEnv* g_probe = nullptr;
int ProbeHook(const std::wstring& dataDir, const std::wstring& face)
{
    const int level = fontsrc::Level();
    if (level <= 0 || !g_probe)
        return gamefont::kSourcerOff;
    const fontsrc::Result r = fontsrc::Find(face, dataDir, level, *g_probe);
    printf("  hook: \"%ls\" -> %s (%s)\n", face.c_str(), fontsrc::SourceName(r.source), r.why.c_str());
    return r.source;
}
} // namespace

int FontProbe(const std::string& install, bool all)
{
    if (install.empty())
    {
        printf("fontprobe: no install (give its folder, or set FLVIBED_INSTALL)\n");
        return 2;
    }
    const std::string data = install + "\\DATA\\";
    const std::wstring wdata(data.begin(), data.end()); // (the test install's path is ASCII)
    printf("fontprobe: hud_font_source 1, the running install %s\n", install.c_str());
    LogSetSink([](const char* line) { printf("  log: %s\n", line); }, "");
    const std::unique_ptr<fontsrc::Env> pc = fontsrc::PcEnv();
    ProbeEnv env(*pc, wdata + L"FONTS\\", all);
    const std::vector<std::wstring> dirs = env.InstallFontDirs(wdata);
    printf("Freelancer installs' FONTS folders (the registry's entries, Steam's libraries, GOG's keys): %u\n", static_cast<unsigned>(dirs.size()));
    for (size_t i = 0; i < dirs.size(); ++i)
        printf("  [%u] %ls%s\n", static_cast<unsigned>(i), dirs[i].c_str(), i == 0 ? "  (the running install)" : "");
    // gamefont as the game resolves its faces with the setting at 1 (its hook: SourceFace's chain, with the probe's limits)
    fontsrc::LatchLevel(1);
    g_probe = &env;
    const gamefont::Sourcer real = gamefont::SetSourcer(&ProbeHook);
    gamefont::LoadFrom(wdata);
    gamefont::SetSourcer(real);
    g_probe = nullptr;
    printf("gamefont: label \"%ls\" from %s; body \"%ls\" from %s\n", gamefont::LabelFace(), fontsrc::SourceName(gamefont::LabelSource()),
           gamefont::TextFace(), fontsrc::SourceName(gamefont::TextSource()));
    // the chain itself for the install's faces, a face only Windows has and one nobody has
    for (const wchar_t* family : {gamefont::LabelFace(), gamefont::TextFace(), L"Arial", L"FLvibed Probe No Such Face"})
    {
        const std::wstring fam = family; // (copied: LabelFace's buffer is gamefont's)
        printf("Find \"%ls\":\n", fam.c_str());
        const fontsrc::Result r = fontsrc::Find(fam, wdata, 1, env);
        printf("  -> %s; %u file(s) loaded", fontsrc::SourceName(r.source), static_cast<unsigned>(r.files.size()));
        for (const std::wstring& f : r.files)
            printf(" %ls", f.c_str());
        printf("\n  why: %s\n", r.why.c_str());
    }
    fontsrc::LatchLevel(-1);
    gamefont::Forget();
    return 0;
}
