// FL Mod Manager's state reader (tools\setup\flmm_state.*), on small game folders made here in the run's scratch folder (no
// game file, no registry: the registry is a stand-in): one mod clean; two mods stacked with the order read from the backups; a
// hard-linked file and the mod's own copy found through it; a read-only file; the broken states (a registry mod with no
// record, a record with no file list, a listed file gone, a record the registry does not list, a file put back by hand, a
// generated DLL not in [Resources], a [Resources] line whose DLL is gone, the registry managing another folder).
// The source is compiled in tests\unit\bench_rich_test.cpp's translation unit (classic_all.cpp includes it); this file uses its header.
#include "../../tools/setup/flmm_state.h"

#include "test.h"

#include <filesystem>
#include <fstream>
#include <windows.h>

namespace
{
void Put(const std::wstring& path, const std::string& text)
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    std::ofstream(path.c_str(), std::ios::binary) << text;
}
// a file's last-write time, `seconds` after a fixed day (2020-01-01)
void Stamp(const std::wstring& path, unsigned seconds)
{
    HANDLE h = CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return;
    const unsigned long long t = 132223104000000000ull + seconds * 10000000ull;
    FILETIME ft = {static_cast<DWORD>(t), static_cast<DWORD>(t >> 32)};
    SetFileTime(h, nullptr, nullptr, &ft);
    CloseHandle(h);
}
bool Has(const std::vector<std::wstring>& v, const wchar_t* part)
{
    for (const std::wstring& s : v)
        if (s.find(part) != std::wstring::npos)
            return true;
    return false;
}
const flmm::Mod* Find(const flmm::State& s, const wchar_t* name)
{
    for (const flmm::Mod& m : s.mods)
        if (m.name == name)
            return &m;
    return nullptr;
}
} // namespace

void Test_flmm_state()
{
    const std::wstring base = flmm::FromUtf8(TempPath("flmm"));
    // ---- one mod, clean, with FLMM's settings for this folder
    const std::wstring g1 = base + L"\\game1";
    Put(g1 + L"\\EXE\\Freelancer.exe", "MZ");
    Put(g1 + L"\\EXE\\a.ini", "mod's a\r\n");
    Put(g1 + L"\\DATA\\x.txt", "mod's x\r\n");
    Put(g1 + L"\\flmmbak\\ModA\\EXE\\a.ini", "original a\r\n");
    Put(g1 + L"\\flmmbak\\ModA\\File.lst", "EXE\\a.ini\r\nDATA\\x.txt\r\n*Accts\\SinglePlayer\\Restart.fl\r\n");
    flmm::Registry reg;
    reg.present = true;
    reg.flDir = g1 + L"\\";
    reg.order = {L"ModA"};
    reg.activated[L"ModA"] = L"1:0";
    reg.flags[L"EnableLinking"] = 0;
    reg.flags[L"MakeFilesReadOnly"] = 1;
    flmm::State s = flmm::Read(g1, &reg);
    CHECK(s.any && s.regThisFolder);
    CHECK(s.mods.size() == 1);
    if (s.mods.size() == 1)
    {
        const flmm::Mod& m = s.mods[0];
        CHECK(m.record && m.fileList && m.inRegistry && m.options == L"1:0");
        CHECK(m.files.size() == 3 && m.shown == 2 && m.missing == 0 && m.outside == 1 && m.backups == 1);
        CHECK(m.files.size() == 3 && m.files[0].backup && !m.files[1].backup && m.files[2].kind == L'*');
    }
    CHECK(s.problems.empty());
    CHECK(Has(s.notes, L"make modified files read-only\": on") && Has(s.notes, L"hard links instead of copies\": off"));
    CHECK(Has(s.notes, L"outside the game folder"));
    CHECK(flmm::ModsLine(s) == L"ModA");
    CHECK(s.orderHow.find(L"Activated\\Order") != std::wstring::npos);

    // ---- read-only and a hard link to the mod's own copy (FLMM's mods\<name>\, its script's title)
    SetFileAttributesW((g1 + L"\\EXE\\a.ini").c_str(), FILE_ATTRIBUTE_READONLY);
    const std::wstring own = base + L"\\FLMM\\mods\\ModA";
    Put(own + L"\\Script.xml", "<script>\r\n<header name=\"Mod A 1.0\">\r\n</header>\r\n</script>\r\n");
    std::error_code ec;
    std::filesystem::create_directories(own + L"\\DATA", ec);
    DeleteFileW((g1 + L"\\DATA\\x.txt").c_str());
    Put(own + L"\\DATA\\x.txt", "mod's x\r\n");
    const bool linked = CreateHardLinkW((g1 + L"\\DATA\\x.txt").c_str(), (own + L"\\DATA\\x.txt").c_str(), nullptr) != 0;
    CHECK(linked);
    s = flmm::Read(g1, &reg);
    if (s.mods.size() == 1 && linked)
    {
        const flmm::Mod& m = s.mods[0];
        CHECK(m.readOnly == 1 && m.hardLinked == 1);
        CHECK(m.files.size() == 3 && m.files[1].links == 2 && m.files[1].others.size() == 1);
        CHECK(_wcsicmp(m.modFolder.c_str(), own.c_str()) == 0);
        CHECK(m.title == L"Mod A 1.0");
        CHECK(flmm::ModsLine(s) == L"Mod A 1.0");
        CHECK(Has(s.notes, L"hard links") && Has(s.notes, L"read-only (FLMM"));
    }
    SetFileAttributesW((g1 + L"\\EXE\\a.ini").c_str(), FILE_ATTRIBUTE_NORMAL);

    // ---- two mods stacked, no settings on this PC: the order from the backups (ModB holds ModA's a.ini in its backup)
    const std::wstring g2 = base + L"\\game2";
    Put(g2 + L"\\EXE\\Freelancer.exe", "MZ");
    Put(g2 + L"\\EXE\\a.ini", "B's a\r\n");
    Put(g2 + L"\\EXE\\b.ini", "B's b\r\n");
    Put(g2 + L"\\flmmbak\\ZModA\\EXE\\a.ini", "original a\r\n");
    Put(g2 + L"\\flmmbak\\ZModA\\File.lst", "EXE\\a.ini\r\n");
    Put(g2 + L"\\flmmbak\\AModB\\EXE\\a.ini", "A's a\r\n");
    Put(g2 + L"\\flmmbak\\AModB\\File.lst", "EXE\\a.ini\r\nEXE\\b.ini\r\n");
    Stamp(g2 + L"\\flmmbak\\ZModA\\File.lst", 100);
    Stamp(g2 + L"\\flmmbak\\AModB\\File.lst", 200);
    flmm::Registry none;
    s = flmm::Read(g2, &none);
    CHECK(s.mods.size() == 2 && s.mods[0].name == L"ZModA" && s.mods[1].name == L"AModB"); // (not name order: the file lists' times)
    CHECK(s.orderHow.find(L"times FLMM wrote") != std::wstring::npos);
    if (s.mods.size() == 2)
    {
        CHECK(!s.mods[0].files[0].lastWriter && s.mods[1].files[0].lastWriter); // a.ini: the game shows ModB's
        CHECK(s.mods[0].shown == 0 && s.mods[1].shown == 2);
    }
    CHECK(Has(s.problems, L"settings are not on this PC"));
    CHECK(flmm::ModsLine(s) == L"ZModA, AModB");
    // the same times: not known; a problem only when two mods write one file (then the order decides what the game shows)
    Stamp(g2 + L"\\flmmbak\\AModB\\File.lst", 100);
    s = flmm::Read(g2, &none);
    CHECK(s.orderHow.rfind(L"NOT KNOWN", 0) == 0 && Has(s.problems, L"order the mods were switched on in is not known"));
    const std::wstring g3 = base + L"\\game3";
    Put(g3 + L"\\EXE\\c.ini", "c");
    Put(g3 + L"\\EXE\\d.ini", "d");
    Put(g3 + L"\\flmmbak\\M1\\File.lst", "EXE\\c.ini\r\n");
    Put(g3 + L"\\flmmbak\\M2\\File.lst", "EXE\\d.ini\r\n");
    Stamp(g3 + L"\\flmmbak\\M1\\File.lst", 100);
    Stamp(g3 + L"\\flmmbak\\M2\\File.lst", 100);
    s = flmm::Read(g3, &none);
    CHECK(s.orderHow.find(L"decides nothing") != std::wstring::npos && !Has(s.problems, L"order the mods"));

    // ---- broken states
    const std::wstring g4 = base + L"\\game4";
    Put(g4 + L"\\EXE\\Freelancer.exe", "MZ");
    Put(g4 + L"\\EXE\\e.ini", "original e\r\n");      // put back by hand: the same bytes as the backup
    Put(g4 + L"\\flmmbak\\Back\\EXE\\e.ini", "original e\r\n");
    Put(g4 + L"\\flmmbak\\Back\\File.lst", "EXE\\e.ini\r\nEXE\\gone.ini\r\n"); // gone.ini: removed by hand
    Put(g4 + L"\\flmmbak\\NoList\\EXE\\f.ini", "f");     // a record with no file list
    Put(g4 + L"\\flmmbak\\Unlisted\\File.lst", "");      // a record the registry does not list, empty
    Put(g4 + L"\\EXE\\flmm1.dll", "MZ");                 // generated, not in [Resources]
    Put(g4 + L"\\EXE\\freelancer.ini", "[Resources]\r\nDLL = resources.dll\r\nDLL = flmm2.dll ;added by FLMM. DO NOT EDIT\r\n");
    flmm::Registry r4;
    r4.present = true;
    r4.flDir = g4;
    r4.order = {L"Back", L"NoList", L"Ghost"};
    r4.activated[L"Back"] = L"";
    r4.activated[L"NoList"] = L"";
    r4.activated[L"Ghost"] = L"2:1";
    s = flmm::Read(g4, &r4);
    CHECK(s.mods.size() == 4 && s.mods[0].name == L"Back" && s.mods[1].name == L"NoList" && s.mods[2].name == L"Ghost");
    const flmm::Mod* ghost = Find(s, L"Ghost");
    CHECK(ghost && !ghost->record && ghost->inRegistry);
    CHECK(Has(s.problems, L"\"Ghost\" as active, but this folder has no record"));
    CHECK(Has(s.problems, L"\"NoList\" has no file list"));
    CHECK(Has(s.problems, L"\"Back\" wrote 1 file that is gone") && Has(s.problems, L"gone.ini"));
    CHECK(Has(s.problems, L"\"Back\": 1 of its files hold the original again"));
    CHECK(Has(s.problems, L"\"Unlisted\"'s record, but FLMM's settings do not list it"));
    CHECK(Has(s.problems, L"\"Unlisted\"'s record is empty"));
    CHECK(Has(s.problems, L"flmm1.dll (made by FLMM) is not in freelancer.ini"));
    CHECK(Has(s.problems, L"names flmm2.dll (added by FLMM), but EXE\\flmm2.dll is missing"));
    CHECK(s.generated.size() == 1 && s.resourceLines.size() == 1);
    CHECK(flmm::ModsLine(s) == L"Back, NoList, Unlisted"); // (Ghost has no record: not shown as in the game)
    // the registry managing another folder
    flmm::Registry r5 = r4;
    r5.flDir = L"C:\\Some other game";
    s = flmm::Read(g4, &r5);
    CHECK(!s.regThisFolder && Has(s.problems, L"manages another folder (C:\\Some other game)"));
    CHECK(!Find(s, L"Ghost")); // (the registry's list is another folder's: not this one's)
    // no FLMM at all
    const std::wstring g6 = base + L"\\game6";
    Put(g6 + L"\\EXE\\Freelancer.exe", "MZ");
    s = flmm::Read(g6, &none);
    CHECK(!s.any && !s.backupFolder && s.mods.empty() && s.problems.empty() && flmm::ModsLine(s).empty());
    // an empty flmmbak\ (every mod switched off, the folder left): a trace, no mods (the setup's "FLMM manages this game")
    CreateDirectoryW((g6 + L"\\flmmbak").c_str(), nullptr);
    s = flmm::Read(g6, &none);
    CHECK(s.any && s.backupFolder && s.mods.empty());
    // UTF-8 round trip
    CHECK(flmm::FromUtf8(flmm::Utf8(L"Fr\u00e9e")) == L"Fr\u00e9e");
}
