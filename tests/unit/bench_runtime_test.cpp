// What of an install is in operation when its game runs (tools\bench\classic\runtime.*), on a small install made here in
// the run's scratch folder (tiny PE files, no game file): DACOM's path (a plugin found, one only in DLLS\BIN, one whose need is
// missing), the same DLL loaded through freelancer.ini [Initial SP DLLs] (HudShift's second route), the [Resources] slots, a
// DLL with a system DLL's name the exe imports and one Windows pins (KnownDLLs), FLPatch's patches.ini as FLPatch reads it and
// its exe rows in the bench's reading of the exe (ExeDword), DllPath's relative form, and a mod package found file for file.
// The sources compile in tests\unit\bench_rich_test.cpp's translation unit (classic_all.cpp); this file uses their headers.
#include "../../tools/bench/classic/install.h"
#include "../../tools/bench/classic/model.h"
#include "../../tools/bench/classic/runtime.h"

#include "test.h"

#include <cstring>
#include <filesystem>
#include <fstream>

using classic::u32;
using classic::u8;

namespace
{
void PutText(const std::string& path, const std::string& text)
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    std::ofstream(path, std::ios::binary) << text;
}
// a minimal 32-bit PE: headers in 0x200 bytes, one section (RVA 0x1000, file 0x200, 0x200 bytes) holding its import table
std::vector<u8> TinyPe(const std::vector<std::string>& imports)
{
    std::vector<u8> b(0x400, 0);
    auto u16at = [&](size_t at, u32 v) { b[at] = static_cast<u8>(v), b[at + 1] = static_cast<u8>(v >> 8); };
    auto u32at = [&](size_t at, u32 v) { for (int i = 0; i < 4; ++i) b[at + i] = static_cast<u8>(v >> (8 * i)); };
    b[0] = 'M', b[1] = 'Z';
    u32at(0x3C, 0x40);
    u32at(0x40, 0x00004550);
    u16at(0x44, 0x14C);          // i386
    u16at(0x46, 1);              // one section
    u16at(0x54, 0xE0);           // the optional header's size
    const size_t opt = 0x58;
    u16at(opt, 0x10B);           // PE32
    u32at(opt + 28, 0x400000);   // the image base
    u32at(opt + 60, 0x200);      // SizeOfHeaders
    u32at(opt + 92, 16);         // data directories
    const size_t sec = opt + 0xE0;
    memcpy(&b[sec], ".text", 5);
    u32at(sec + 8, 0x200), u32at(sec + 12, 0x1000), u32at(sec + 16, 0x200), u32at(sec + 20, 0x200);
    if (!imports.empty())
    {
        u32at(opt + 96 + 8, 0x1100); // directory 1: the imports at RVA 0x1100 (file 0x300)
        u32at(opt + 96 + 12, static_cast<u32>(20 * (imports.size() + 1)));
        u32 name = 0x1180;
        for (size_t i = 0; i < imports.size(); ++i)
        {
            u32at(0x300 + 20 * i + 12, name);
            memcpy(&b[0x200 + (name - 0x1000)], imports[i].c_str(), imports[i].size());
            name += static_cast<u32>(imports[i].size() + 1);
        }
    }
    return b;
}
void PutPe(const std::string& path, const std::vector<std::string>& imports)
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    const std::vector<u8> b = TinyPe(imports);
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}
const classic::RunDll* Find(const std::vector<classic::RunDll>& v, const char* name, const char* route)
{
    for (const classic::RunDll& d : v)
        if (_stricmp(d.name.c_str(), name) == 0 && d.route.find(route) != std::string::npos)
            return &d;
    return nullptr;
}
} // namespace

void Test_bench_runtime()
{
    using namespace classic;
    const std::string root = TempPath("runtime_install");
    const std::string exe = root + "\\EXE";
    PutPe(exe + "\\Freelancer.exe", {"KERNEL32.dll", "DINPUT8.dll"});
    PutPe(exe + "\\plugA.dll", {"KERNEL32.dll"});
    PutPe(exe + "\\plugC.dll", {"no_such_need_flv.dll"});
    PutPe(exe + "\\FLPatch.dll", {"KERNEL32.dll"});
    PutPe(root + "\\DLLS\\BIN\\plugB.dll", {"KERNEL32.dll"});
    PutPe(exe + "\\dinput8.dll", {"KERNEL32.dll"});  // a system DLL's name, imported by the exe: in place of Windows' own
    PutPe(exe + "\\kernel32.dll", {});               // a KnownDLL: Windows always takes its own
    PutPe(exe + "\\resources.dll", {});
    PutPe(exe + "\\InfoCards.dll", {});
    PutText(exe + "\\dacom.ini", "[DACOM]\r\nIgnoreDACOMEnv = true\r\nDllPath = .\\\r\n\r\n[Libraries]\r\nplugA.dll\t; a comment\r\nplugB.dll\r\n"
                                 "plugC.dll\r\nFLPatch.dll\r\n");
    PutText(exe + "\\freelancer.ini", "[Initial SP DLLs]\r\npath = ..\\dlls\\bin\r\nDLL = Content.dll, GameSupport, HIGHEST\r\nDLL = plugB.dll\r\n"
                                      "[Resources]\r\nDLL = InfoCards.dll ; texts\r\nDLL = gone.dll\r\n");
    PutText(exe + "\\patches.ini", "[Options]\r\ndebug = false\r\n\r\n[Patch]; a hex row\r\nmodule = Freelancer.exe\r\noffset = 001010\r\ntype = h\r\nvalue = AA bb\r\n\r\n"
                                   "[Patch]\r\nmodule = freelancer.exe\r\noffset = 1020\r\ntype = float\r\nvalue = 1.5\r\n\r\n"
                                   "[Patch]\r\nmodule = common\r\noffset = 10\r\ntype = i\r\nvalue = 7\r\n\r\n"
                                   "[Patch]\r\nmodule = dalib.dll\r\noffset = 5\r\ntype = b\r\nvalue = -1\r\n\r\n"
                                   "[Patch]\r\noffset = 30\r\nvalue = 01\r\n");
    const Runtime& rt = ReadRuntime(root);
    CHECK(_stricmp(rt.dllPath.c_str(), exe.c_str()) == 0);
    const RunDll* a = Find(rt.plugins, "plugA.dll", "dacom.ini");
    CHECK(a && a->loads && a->when == "at start");
    const RunDll* bd = Find(rt.plugins, "plugB.dll", "dacom.ini");
    CHECK(bd && !bd->loads && bd->why.find("not found where DACOM looks") != std::string::npos && bd->why.find("DLLS\\BIN") != std::string::npos);
    const RunDll* bs = Find(rt.plugins, "plugB.dll", "[Initial SP DLLs]");
    CHECK(bs && bs->loads && bs->when.find("single-player game load") != std::string::npos);
    CHECK(!Find(rt.plugins, "Content.dll", "[Initial SP DLLs]")); // (the game's own)
    const RunDll* c = Find(rt.plugins, "plugC.dll", "dacom.ini");
    CHECK(c && !c->loads && c->why.find("needs no_such_need_flv.dll") != std::string::npos);
    std::string how;
    CHECK(PluginLoads(root, "plugb.dll", &how) && how.find("[Initial SP DLLs]") != std::string::npos);
    CHECK(PluginLoads(root, "plugc.dll") == false && PluginLoads(root, "nothere.dll") == false);
    // the resource slots: 0 resources.dll, then the [Resources] lines; a missing DLL keeps its slot
    CHECK(rt.resources.size() == 3 && rt.resources[0].slot == 0 && rt.resources[0].loads && rt.resources[1].name == "InfoCards.dll");
    CHECK(rt.resources.size() == 3 && rt.resources[2].slot == 2 && !rt.resources[2].loads && rt.resources[2].why.find("keeps the slot") != std::string::npos);
    // a system DLL's name beside the exe
    const RunDll* di = Find(rt.proxies, "dinput8.dll", "beside the exe");
    CHECK(di && di->loads && di->why.find("Freelancer.exe imports it") != std::string::npos);
    const RunDll* k32 = Find(rt.proxies, "kernel32.dll", "beside the exe");
    CHECK(k32 && !k32->loads && k32->why.find("KnownDLL") != std::string::npos);
    // FLPatch: its rows as it reads them
    CHECK(rt.flpatch);
    CHECK(rt.patches.size() == 4 && rt.patchExe == 2 && rt.patchOther == 2 && rt.patchProblems.size() == 1);
    if (rt.patches.size() == 4)
    {
        CHECK(rt.patches[0].offset == 0x1010 && rt.patches[0].bytes == std::vector<u8>({0xAA, 0xBB}));
        float f = 0;
        CHECK(rt.patches[1].bytes.size() == 4 && (memcpy(&f, rt.patches[1].bytes.data(), 4), f == 1.5f));
        CHECK(rt.patches[2].module == "common.dll" && rt.patches[2].bytes == std::vector<u8>({7, 0, 0, 0}));
        CHECK(rt.patches[3].offset == 0xC05 && rt.patches[3].bytes == std::vector<u8>({0xFF})); // (dalib: +0xC00)
    }
    // the exe rows in the bench's reading of the exe (VA 0x401010 = RVA 0x1010 = file 0x210)
    std::vector<u8> img = TinyPe({"KERNEL32.dll"});
    int skipped = -1;
    CHECK(ApplyExeRows(rt.patches, img, &skipped) == 2 && skipped == 0 && img[0x210] == 0xAA && img[0x211] == 0xBB);
    u32 v = 0;
    CHECK(ExeDword(root, 0x401010, v) && (v & 0xFFFF) == 0xBBAA);
    float f = 0;
    CHECK(ExeDword(root, 0x401020, v) && (memcpy(&f, &v, 4), f == 1.5f));
    std::vector<PatchRow> far = {{"freelancer.exe", "h", 0x5000, {1}, 1}};
    CHECK(ApplyExeRows(far, img, &skipped) == 0 && skipped == 1); // (outside the file's data)

    // DllPath relative with "..\" (from the exe's folder)
    const std::string r2 = TempPath("runtime_install2");
    PutPe(r2 + "\\EXE\\Freelancer.exe", {});
    PutPe(r2 + "\\plugins\\plugD.dll", {});
    PutText(r2 + "\\EXE\\dacom.ini", "[DACOM]\r\nDllPath = ..\\plugins\r\n[Libraries]\r\nplugD.dll\r\n");
    const Runtime& rt2 = ReadRuntime(r2);
    CHECK(_stricmp(rt2.dllPath.c_str(), (r2 + "\\plugins").c_str()) == 0 && PluginLoads(r2, "plugd.dll"));
    CHECK(!rt2.flpatch && rt2.patches.empty());

    // a mod package found file for file (its readme and script not copied by FLMM, so not compared)
    const std::string pkg = TempPath("runtime_pkg\\Mod One");
    PutText(pkg + "\\Script.xml", "<script>\r\n<header name=\"Mod One 2.0\">\r\n</header>\r\n</script>\r\n");
    PutText(pkg + "\\readme.txt", "not copied");
    PutText(pkg + "\\Extras\\x.txt", "not copied");
    PutText(pkg + "\\DATA\\a.ini", "aaaa");
    PutPe(pkg + "\\EXE\\plugA.dll", {"KERNEL32.dll"});
    const ModPackage mp = ReadPackage(pkg);
    CHECK(mp.title == "Mod One 2.0" && mp.files.size() == 2);
    PutText(root + "\\DATA\\a.ini", "aaaa");
    PackageMatch pm = MatchPackage(root, mp);
    CHECK(pm.holds && pm.same == 2 && pm.differ == 0 && pm.missing == 0);
    PutPe(pkg + "\\EXE\\plugA.dll", {"USER32.dll"}); // (the same size, other bytes: a program file is compared byte for byte)
    pm = MatchPackage(root, ReadPackage(pkg));
    CHECK(!pm.holds && pm.differ == 1 && pm.differs.size() == 1 && pm.differs[0] == "exe\\pluga.dll");
    PutText(pkg + "\\DATA\\b.ini", "b");
    pm = MatchPackage(root, ReadPackage(pkg));
    CHECK(!pm.holds && pm.missing == 1);
}
