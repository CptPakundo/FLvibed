// The rules world's confinement test (tools\bench\world\confine.h): flworld.exe refuses every write of the game's DLLs outside
// its world folder, so the predicate must hold a sibling with a shared prefix, a ".." climb and any path it cannot read as outside;
// the world's ini leaves out the add-ons and the renderer; any change to the install between two snapshots fails the run.
#include "test.h"

#include "../../tools/bench/world/confine.h"

void Test_world_confine()
{
    using worldfs::Inside;
    using worldfs::Norm;
    const std::string w = "C:\\Work\\worlds\\w0";

    // inside: the folder itself, below it, any spelling of it
    CHECK(Inside(w, w));
    CHECK(Inside(w + "\\", w));
    CHECK(Inside(w + "\\home\\Documents\\My Games\\Freelancer\\Accts\\SinglePlayer\\SaveC701.fl", w));
    CHECK(Inside("c:/work/WORLDS/w0/home/x.txt", w));
    CHECK(Inside("\\\\?\\C:\\Work\\worlds\\w0\\a", w));
    CHECK(Inside(w + "\\a\\..\\b", w));
    CHECK(Inside(w + "\\.\\a", w));
    CHECK(Inside(w + "\\a.\\b ", w)); // Win32 drops a segment's trailing dots and spaces
    CHECK(Inside(w + "\\a", w + "\\"));

    // outside: a sibling sharing the prefix, a climb out, the parent, another drive, the real Documents folder
    CHECK(!Inside("C:\\Work\\worlds\\w01\\x", w));
    CHECK(!Inside("C:\\Work\\worlds\\w0x", w));
    CHECK(!Inside(w + "\\..\\w1\\x", w));
    CHECK(!Inside(w + "\\..", w));
    CHECK(!Inside("C:\\Work\\worlds", w));
    CHECK(!Inside("D:\\Work\\worlds\\w0\\x", w));
    CHECK(!Inside("C:\\Users\\someone\\Documents\\My Games\\Freelancer\\Accts", w));

    // not readable for certain: refused
    CHECK(!Inside("worlds\\w0\\x", w));         // relative
    CHECK(!Inside("\\Work\\worlds\\w0\\x", w)); // rooted, no drive
    CHECK(!Inside("C:\\..\\Work\\worlds\\w0", w));
    CHECK(!Inside("\\\\.\\pipe\\x", w)); // a device
    CHECK(!Inside("CONOUT$", w));
    CHECK(!Inside("", w));
    CHECK(!Inside(w + "\\x", ""));

    // the spelling
    CHECK(Norm("C:/A//b/./c/") == "c:\\a\\b\\c");
    CHECK(Norm("C:\\") == "c:\\");
    CHECK(Norm("C:\\a\\..") == "c:\\");
    CHECK(Norm("\\\\Server\\Share\\x") == "\\\\server\\share\\x");
    CHECK(Norm("x").empty());

    // a drive's root holds everything on that drive, nothing on another
    CHECK(Inside("C:\\anything\\at\\all", "C:\\"));
    CHECK(!Inside("D:\\x", "C:\\"));

    // the world's DACOM ini: the add-ons and the renderer out, by section and first word; everything else kept
    using worldfs::DropIniLine;
    CHECK(DropIniLine("libraries", "FLHook.dll\r\n"));
    CHECK(DropIniLine("libraries", "  flsharp.DLL ; the add-on\n"));
    CHECK(DropIniLine("libraries", "rp8.dll"));
    CHECK(DropIniLine("system", "DirectX8 ; implements IID_IRenderPipeline\r\n"));
    CHECK(DropIniLine("system", "\tdirectx8"));
    CHECK(DropIniLine("system", "TextureLibrary\r\n")); // both need the render pipeline (IID_IRenderPipeline)
    CHECK(DropIniLine("engine", "RenderManager"));
    CHECK(!DropIniLine("system", "MaterialLibrary\r\n"));
    CHECK(!DropIniLine("engine", "Hardpoint"));
    CHECK(!DropIniLine("rendermanager", "TriMesh"));
    CHECK(!DropIniLine("system", "RenderManager"));
    CHECK(!DropIniLine("libraries", "shading.dll"));
    CHECK(!DropIniLine("libraries", "rp8.dll.bak"));
    CHECK(!DropIniLine("libraries", "; rp8.dll"));
    CHECK(!DropIniLine("engine", "DirectX8"));       // only [System]'s
    CHECK(!DropIniLine("libraries", "DirectX8"));
    CHECK(!DropIniLine("system", "rp8.dll"));        // only [Libraries]'
    CHECK(!DropIniLine("", "FLHook.dll"));           // before any section
    CHECK(!DropIniLine("system", "DirectX8Extra"));  // the whole word
    CHECK(!DropIniLine("dacom", "DllPath = .\\"));

    // the install's snapshots: any added, removed or changed entry is a change, in any order; a snapshot not read whole
    // (or empty) never compares as unchanged
    using worldfs::Changes;
    using worldfs::Snapshot;
    Snapshot s0;
    s0.ok = true;
    s0.entries = {{"C:\\i\\EXE\\ReShade.ini", 100, 2166}, {"C:\\i\\EXE", 50, 0}, {"C:\\i\\SAVE\\a.fl", 70, 10}};
    Snapshot same = s0;
    std::reverse(same.entries.begin(), same.entries.end());
    same.entries[0].path = "c:/I/save/A.fl"; // another spelling of the same entry
    CHECK(Changes(s0, same).empty());
    CHECK(Changes(s0, s0).empty());

    Snapshot touched = s0;
    touched.entries[0].mtime = 101;
    auto c = Changes(s0, touched);
    CHECK(c.size() == 1 && c[0].find("changed C:\\i\\EXE\\ReShade.ini") == 0);
    touched = s0;
    touched.entries[2].size = 11;
    c = Changes(s0, touched);
    CHECK(c.size() == 1 && c[0].find("changed C:\\i\\SAVE\\a.fl (size 10 -> 11") == 0);

    Snapshot grown = s0;
    grown.entries.push_back({"C:\\i\\EXE\\ReShade.log", 120, 5});
    c = Changes(s0, grown);
    CHECK(c.size() == 1 && c[0] == "added C:\\i\\EXE\\ReShade.log");
    c = Changes(grown, s0);
    CHECK(c.size() == 1 && c[0] == "removed C:\\i\\EXE\\ReShade.log");

    Snapshot bad = s0;
    bad.ok = false;
    CHECK(Changes(bad, s0).size() == 1);
    CHECK(Changes(s0, bad).size() == 1);
    Snapshot empty;
    empty.ok = true;
    CHECK(Changes(empty, empty).size() == 1);
    CHECK(Changes(Snapshot{}, Snapshot{}).size() == 1);
}
