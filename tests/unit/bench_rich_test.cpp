// The native bench's rich text (tools\bench\classic\rich.*, audit 339_ C2b), with no game: the layout core against two
// frames the game laid out (tests\unit\bench\rich_layout_1280x800.txt: the job board's description, a 5-line wrap 110 px high, and
// the NeuroNet's INFO, 217 source nodes laid out into 319, 1387 px), node for node and height for height; the exe's built-in
// styles read from the install's Freelancer.exe (ChatRegisterTextStyles 0x468C20) and rich_fonts.ini's over them; rp8's
// device database rule (LimitTextureSize) over a synthetic database. The layout needs the test install (its rich fonts and
// font files) and the private fixture (game text, export-ignored): skipped without them.
// The classic drawer's sources compile in this translation unit as they do in bench.cpp (classic_all.cpp: first, for the full
// windows.h its Direct3D 9 headers need).
#include "../../tools/bench/classic/classic_all.cpp"

#include "test.h"

namespace
{
const classic::RichNode* FindTra(const classic::RichList& l)
{
    for (const classic::RichNode& n : l)
        if (n.kind == classic::RichKind::Tra)
            return &n;
    return nullptr;
}
} // namespace

void Test_bench_rich()
{
    using namespace classic;
    // rp8's device database (FLConfigDatabase.txt's grammar): a device's block up to `break`, devices sharing it, the vendor's
    // `unknown`, a flag under an `if` not decided
    {
        const std::string db = TempPath("mgsdb.txt");
        CHECK(WriteTextFile(db, "// comment LimitTextureSize\r\n"
                                "Vendor = 0x8086  \"Intel\"\r\n"
                                "0x7800 = \"740\"\r\n0x1240 = \"752\"\r\n\tBad8888\r\n\tLimitTextureSize\r\n\tbreak\r\n"
                                "0x1132 = \"815\"\r\n\tif os > win2k\r\n\t\tLimitTextureSize\r\n\tendif\r\n\tbreak\r\n"
                                "unknown = \"other\"\r\n\tNoFog\r\n\tbreak\r\n"
                                "Vendor = 0x10de  \"nVidia\"\r\n0x0020 = \"TNT\"\r\n\tLimitTextureSize\r\n\tbreak\r\n"
                                "unknown = \"Compatible GeForce\"\r\n\tif os > win2k\r\n\t\tif driver < 6.1\r\n\t\t\tNoFog\r\n\t\tendif\r\n\tendif\r\n\tbreak\r\n"
                                "Vendor = unknown\r\nunknown = \"**UNIDENTIFIED**\"\r\n\tUnknownHardware\r\n\tbreak\r\n"));
        std::string how;
        CHECK(MgsdbLimitsTextures(db, 0x8086, 0x1240, how) == 1);
        CHECK(MgsdbLimitsTextures(db, 0x8086, 0x7800, how) == 1);
        CHECK(MgsdbLimitsTextures(db, 0x8086, 0x1132, how) == -1);
        CHECK(MgsdbLimitsTextures(db, 0x8086, 0x9999, how) == 0 && how.find("device unknown") != std::string::npos);
        CHECK(MgsdbLimitsTextures(db, 0x10de, 0x0020, how) == 1);
        CHECK(MgsdbLimitsTextures(db, 0x10de, 0x2b85, how) == 0);
        CHECK(MgsdbLimitsTextures(db, 0x1234, 0x0001, how) == 0 && how.find("vendor unknown") != std::string::npos);
        CHECK(MgsdbLimitsTextures(db + ".none", 0x10de, 1, how) == -1);
    }
    if (!NeedInstall("the rich text's styles and layout"))
        return;
    const std::string& install = g_test.install;
    // the exe's styles (read 22 Nov 2026 in HDE 0.7.1's Freelancer.exe: docs\game\hud.md "The rich text")
    std::map<u16, RichList> exe;
    std::string how;
    CHECK(ExeRichStyles(install, exe, how));
    CHECK(exe.size() == 29);
    auto traOf = [&](const std::map<u16, RichList>& m, u16 id) -> u32 {
        auto it = m.find(id);
        const RichNode* t = it == m.end() ? nullptr : FindTra(it->second);
        return t && t->mask == 0xFFFFFFFFu && t->def == 0 ? t->attrs : 0;
    };
    CHECK(traOf(exe, 0x9CA4) == 0xE0C38700u); // STYLE_NN: the interface colour 0x679BB4 (87 C3 E0)
    CHECK(traOf(exe, 0x0F64) == 0xE0C38701u); // the same, bold
    CHECK(traOf(exe, 0x686C) == 0xE0C38728u); // the same, rich font slot 5
    CHECK(traOf(exe, 0x3D0A) == 0x52EAF500u); // the colour 0x679BA4 (F5 EA 52)
    CHECK(traOf(exe, 0x3EA8) == 0x1D1DBF01u); // the chat's red system lines (bold)
    CHECK(traOf(exe, 0xD5EC) == 0xFFFFFF10u); // white, slot 2
    if (exe.count(0x4433))
    {
        const RichList& l = exe.at(0x4433);
        CHECK(l.size() == 2 && l[0].kind == RichKind::Tra && l[0].attrs == 0xE0C38708u && l[1].kind == RichKind::Justify && l[1].mode == 1);
    }
    else
        CHECK(!"style 0x4433 made");
    // rich_fonts.ini's styles over the exe's (the startup's order): STYLE_CONSOLE is the exe's 0x73F7 too
    RichStyles rs;
    CHECK(OpenRichStyles(install, rs));
    CHECK(rs.styles.size() > exe.size());
    CHECK(rs.names.count(0x73F7) && rs.names.at(0x73F7) == "STYLE_CONSOLE");
    CHECK(rs.names.count(0x9CA4) && rs.names.at(0x9CA4) == "exe:9CA4");

    // the layout core against the game's laid-out lists
    const std::string fixture = g_test.fixtures + "\\..\\bench\\rich_layout_1280x800.txt";
    if (!NeedPrivateFixture(fixture, "the rich text's layout against the game's"))
        return;
    FontSet fs;
    CHECK(OpenFonts(install, fs));
    std::vector<RichLog> logs;
    std::map<int, FontLog> gameFonts;
    int shadow = -1;
    CHECK(ReadRichLog(fixture, logs, gameFonts, shadow));
    RichFonts fonts(rs.slots, 800);
    RichEngine engine(fonts, rs);
    int laidOut = 0;
    bool job = false, info = false;
    for (const RichLog& r : logs)
    {
        // a RichTextWin-laid control (these captures predate the `richtext source` line: its class's vtable 0x5E476C)
        if (!(r.source || RField(r.end, "vt") == "005E476C") || r.fault)
            continue;
        const RichBox box = BoxOf(r);
        const RichLayout lay = engine.Layout(r.content, box);
        const int gameH = atoi(RField(r.end, "layh").c_str());
        size_t equal = 0;
        const std::string d = ListDiff(lay.nodes, r.layout, equal);
        if (!d.empty() || lay.height != gameH)
            fprintf(stderr, "  rich text %dx%d: height %d (game %d); %s\n", box.pw, box.ph, lay.height, gameH, d.c_str());
        CHECK(d.empty());
        CHECK(lay.height == gameH);
        ++laidOut;
        job = job || (gameH == 110 && box.pw == 747);
        info = info || (gameH == 1387 && r.content.size() == 217 && r.layout.size() == 319);
    }
    CHECK(laidOut == 2);
    CHECK(job);  // the job board's description: the 5-line wrap, 110 px
    CHECK(info); // INFO: 217 source nodes into 319, 1387 px in a 366 px box
}
