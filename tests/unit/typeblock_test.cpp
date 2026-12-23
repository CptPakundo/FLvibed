// core\ui\typeblock.h: the pad's typing block - the designer's numbers at 1280x800 (text 120 %, the deck's
// side margin) and 3840x2160, the 0.60 W rule on narrow screens, and the pills' rows.
#include "test.h"

#include "../../core/ui/typeblock.h"

void Test_typeblock()
{
    // 1280x800, text 120 %, side 16 px, the lane's foot 788 px: keyboard 775..1264, its cell as built (40.32 px)
    const typeblock::Block d = typeblock::Pad(1280, 800, 1.2f, 16.0f / 1280, 788.0f / 800);
    CHECK(d.cell > 40.3f && d.cell < 40.35f);
    CHECK(d.keys.x1 > 1263.9f && d.keys.x1 < 1264.1f);
    CHECK(d.keys.x0 > 774 && d.keys.x0 < 776);
    CHECK(d.pills.y1 > 787.9f && d.pills.y1 < 788.1f);
    CHECK(d.keys.y1 < d.pills.y0 && d.line.y1 < d.keys.y0 && d.line.x0 == d.keys.x0 && d.line.x1 == d.keys.x1);
    // 3840x2160, text 100 %, side 0.05 W: 2548..3648
    const typeblock::Block k = typeblock::Pad(3840, 2160, 1.0f, 0.05f, 0.985f);
    CHECK(k.keys.x0 > 2547 && k.keys.x0 < 2549 && k.keys.x1 > 3647.9f && k.keys.x1 < 3648.1f);
    // nothing left of 0.60 W, at any aspect and text size
    const float sizes[][2] = {{1024, 768}, {1280, 1024}, {1280, 800}, {2560, 1080}, {3840, 2160}, {800, 600}};
    for (const auto& s : sizes)
        for (float ts : {0.8f, 1.0f, 1.2f, 1.5f})
        {
            const typeblock::Block b = typeblock::Pad(s[0], s[1], ts, 0.05f, 0.985f);
            CHECK(b.keys.x0 >= 0.60f * s[0] - 0.01f && b.line.x0 >= 0.60f * s[0] - 0.01f);
            CHECK(b.line.y0 > 0 && b.line.y1 < b.keys.y0 && b.keys.y1 < b.pills.y0);
        }
    // beside the new flight HUD's panels, which never move (KeepOff): over the supplies where the strip under the target card is tall enough,
    // its right edge on the panels', inside the strip; a low strip: left of what stands in the corner, off the arch's rim; the HUD's word
    // gone: as ever
    {
        typeblock::HudAt hud;
        hud.cx = 960, hud.cy = 1760, hud.r = 800, hud.edge = 18, hud.top = 226, hud.foot = 657, hud.left = 1530; // (1920x1080, a fight's)
        typeblock::KeepOff(hud);
        const typeblock::Block o = typeblock::Pad(1920, 1080, 1.0f, 0.05f, 0.985f);
        CHECK(o.line.y0 >= 226 - 0.01f && o.pills.y1 <= 657 + 0.01f && fabsf(o.keys.x1 - (1920 - 18)) < 0.01f && o.cell > 1.2f * 0.0235f * 1080 - 0.01f);
        CHECK(o.cell <= typeblock::kCellH * 1080 + 0.01f);
        hud.foot = 420;
        typeblock::KeepOff(hud);
        const typeblock::Block l = typeblock::Pad(1920, 1080, 1.0f, 0.05f, 0.985f);
        CHECK(l.keys.x1 <= 1530 + 0.01f && l.line.y0 > 0);
        for (const typeblock::Rect& r : {l.line, l.keys, l.pills}) // (its corner nearest the arch)
            CHECK(hypotf(std::max(r.x0, 960.0f) - 960, r.y1 - 1760) >= 800 - 0.5f);
        typeblock::g_hud = {};
        const typeblock::Block b = typeblock::Pad(1920, 1080, 1.0f, 0.05f, 0.985f);
        CHECK(fabsf(b.keys.x1 - 0.95f * 1920) < 0.01f && fabsf(b.pills.y1 - 0.985f * 1080) < 0.01f);
    }
    // the pills: right-aligned rows, top row first in order, the last row's foot on the room's foot
    const typeblock::Rect room = {775, 717.6f, 1264, 788};
    const float w[5] = {110, 120, 160, 140, 110};
    float x0[5] = {}, cy[5] = {};
    const int rows = typeblock::Pills(room, 800, 5, w, 8, x0, cy);
    CHECK(rows == 2);
    CHECK(cy[0] == cy[1] && cy[1] == cy[2] && cy[3] == cy[4] && cy[0] < cy[3]);
    CHECK(x0[4] + w[4] > 1263.9f && x0[4] + w[4] < 1264.1f && x0[2] + w[2] > 1263.9f && x0[2] + w[2] < 1264.1f);
    CHECK(cy[4] + 0.020f * 800 > 787.9f && cy[4] + 0.020f * 800 < 788.1f);
    for (int i = 0; i < 5; ++i)
        CHECK(x0[i] >= room.x0);
    // one pill wider than the room: its own row, never a lost pill
    const float wide[2] = {600, 100};
    CHECK(typeblock::Pills(room, 800, 2, wide, 8, x0, cy) == 2);
}
