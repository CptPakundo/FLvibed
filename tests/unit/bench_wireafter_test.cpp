// Where a classic 3D view's wire stands in the records alone (tools\bench\classic\capture.h WireAfterChild): after the drawn child
// whose control the panel's +0x494 names (0x4E7890), its vt+8 `mov eax, ecx; ret`; every record that does not say refused, named.
#include "test.h"

#include "../../tools/bench/classic/capture.h"

#include <map>
#include <string>

void Test_bench_wireafter()
{
    using namespace classic;
    const u32 panel = 0x31801A78, bg = 0x31802038, other = 0x31802400, vtBg = 0x5E4D7C, vtOther = 0x5E5000;
    // the exe: vt+8 of the background's class -> 0x43D950 `8B C1 C3`; the other class's vt+8 -> code that is not
    std::map<u32, u32> exe = {{vtBg + 8, 0x43D950}, {0x43D950, 0xCCC3C18B}, {vtOther + 8, 0x43E000}, {0x43E000, 0x0004C281}};
    auto read = [&](u32 va, u32& d) {
        auto it = exe.find(va);
        return it != exe.end() ? (d = it->second, true) : false;
    };
    auto make = [&](u32 at494, u8 at498, bool bgDrawn) {
        Capture c;
        Control p;
        p.ctl = panel, p.name = "HUD_Status", p.drawn = true;
        p.raw.assign(0x4C8, 0);
        memcpy(&p.raw[0x494], &at494, 4);
        p.raw[0x498] = at498;
        Control o;
        o.ctl = other, o.parent = panel, o.vt = vtOther, o.drawn = true, o.name = "Other";
        Control b;
        b.ctl = bg, b.parent = panel, b.vt = vtBg, b.drawn = bgDrawn, b.name = "StatusBackground";
        c.controls = {p, o, b}; // (the background not the first child: the record decides, not the order)
        return c;
    };
    std::string why;
    CHECK(WireAfterChild(make(bg, 1, true), panel, read, why) == bg && why == "StatusBackground");
    CHECK(WireAfterChild(make(bg, 0, true), panel, read, why) == 0 && why.find("+0x498 is 0") != std::string::npos);
    CHECK(WireAfterChild(make(bg, 1, false), panel, read, why) == 0 && why.find("not shown") != std::string::npos);
    CHECK(WireAfterChild(make(other, 1, true), panel, read, why) == 0 && why.find("mov eax, ecx") != std::string::npos);
    CHECK(WireAfterChild(make(0x12345678, 1, true), panel, read, why) == 0 && why.find("12345678") != std::string::npos);
    Capture shortRec = make(bg, 1, true);
    shortRec.controls[0].raw.resize(0x440); // (a record with no r3 line)
    CHECK(WireAfterChild(shortRec, panel, read, why) == 0 && why.find("no r3") != std::string::npos);
    CHECK(WireAfterChild(make(bg, 1, true), 0xDEAD0000, read, why) == 0 && why.find("no record") != std::string::npos);
    auto none = [](u32, u32&) { return false; }; // (an exe that cannot be read)
    CHECK(WireAfterChild(make(bg, 1, true), panel, none, why) == 0);
}
