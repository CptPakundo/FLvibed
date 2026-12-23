// The pad's two boxes in HUD 2's design (core\ui\padboxes.h, h2\h2_winkeys.h, h2\h2_groupedit.h, h2_letters.h): the keyboard never stands over
// the field it types into and never leaves the screen, its focus names the key that is typed, a box is drawn by one drawer at a time and never
// by none, the groups' drawer goes no deeper than the weapons box beside it, and its list never loses the gun in hand.
#include "test.h"

#include "../../modules/hud/src/h2/h2_groupedit.h"
#include "../../modules/hud/src/h2/h2_winkeys.h"
#include "../../modules/hud/src/h2_lbfill.h"
#include "../../modules/hud/src/h2_letters.h"

namespace
{
struct Pt
{
    float x, y;
};
float AreaOf(const std::vector<Pt>& p)
{
    float a = 0;
    for (size_t i = 0; i < p.size(); ++i)
        a += p[i].x * p[(i + 1) % p.size()].y - p[(i + 1) % p.size()].x * p[i].y;
    return a / 2;
}
// THE WEAPONS BOX'S DRAWER BESIDE THE ARCH (h2_drawer.h; OW 1984-1986 panels never overlap nor move): the four sizes of the brief, the arch as
// flbench core measures it there (its rim r 712 of 1080, the crown 124 under which the foot is), boxes of one row to seventeen, a
// LB prompt's drawer, the groups' and a wider one: clear of the rim, over nothing that stands on the box, the box where it was
void Drawers()
{
    const float screens[][2] = {{800, 600}, {1280, 1024}, {1920, 1080}, {3840, 2160}};
    for (const auto& s : screens)
    {
        const float W = s[0], H = s[1], k = std::min(H / 1080, W / 1920 * 1.2f), gap = 6 * k;
        const float r = std::min(712 * H / 1080, 0.527f * W), crown = H - 0.1148f * H;
        for (const int rows : {1, 2, 3, 4, 7, 10, 17})
            for (const h2::DrawerBox& at : {h2::DrawerBox{W - 370 * k, 0, W - 18 * k, H - 18 * k}})
                for (const auto& ask : {std::pair<float, float>{130 * k, 34 * k}, {250 * k, 116 * k}, {390 * k, 140 * k}})
                {
                    h2::DrawerBox b = at;
                    b.y0 = b.y1 - (14 + 25 * static_cast<float>(rows)) * k, b.rim = {W / 2, crown + r, r + gap}, b.perch = b.x1 - 174 * k;
                    const h2::DrawerSeat d = h2::SeatDrawer(b, ask.first, ask.second, h2::kDrawerJoint * k);
                    const float x0 = b.x0 - d.left, x1 = b.x0 + d.over, y0 = b.y0 - d.rise, y1 = b.y0 + d.foot;
                    CHECK(d.Open() && x1 - x0 >= ask.first - 1 && y1 - y0 >= ask.second - 1);
                    CHECK(y1 <= h2::DrawerFoot(b, x0, std::max(x1, b.x0)) + 0.25f * h2::kDrawerJoint * k); // (clear of the rim: no step of a few px)
                    CHECK(!(d.over > 0) || (x1 <= b.perch + 0.5f && d.foot <= 0));      // (and of what stands on the box)
                    CHECK(x1 >= b.x0 && (d.over > 0 || y1 > b.y0) && x0 > W / 2 && y0 > H / 2); // (joined to the box, in its corner of the screen)
                    // its outline: the two boxes' own and the neck between them where the drawer stands over the box's top, no more and no less
                    const h2::DrawerStep t = h2::StepOf(d, b.x0, b.y0, b.x1, b.y1);
                    const std::vector<Pt> o = h2::Stepped(std::vector<Pt>{{x0, y0}, {b.x1, y0}, {b.x1, b.y1}, {x0, b.y1}}, t, 0);
                    const float neck = d.over > 0 ? d.over * -d.foot : 0, box = (b.x1 - b.x0) * (b.y1 - b.y0), own = (x1 - x0) * (y1 - y0);
                    if (d.left > 0)
                        CHECK(fabsf(AreaOf(o) - box - own - neck) < 0.001f * box + 2);
                }
    }
    // a wide screen's tall box: the drawer as ever, as high as the box, no step
    const h2::DrawerSeat d = h2::SeatDrawer({1549, 879, 1902, 1062, {960, 1668, 718}, 1728}, 205, 116, 21);
    CHECK(d.left == 205 && d.rise == 0 && d.foot == 183 && !h2::StepOf(d, 1549, 879, 1902, 1062).Any());
}
} // namespace

void Test_padboxes()
{
    using namespace padboxes;
    // the wide row: SPACE under columns 0-3, BACKSPACE 4-6, DONE 7-9 (osk.cpp Input's columns)
    CHECK(KeyAt(1, 0) == 10 && KeyAt(4, 9) == 49);
    for (int c = 0; c < kLetterCols; ++c)
        CHECK(KeyAt(kLetterRows, c) == kLetterKeys + (c < 4 ? 0 : c < 7 ? 1 : 2));
    // whose the box is: HUD 2's from its opening for as long as its first frame may take, and while it draws; the older one's else
    {
        Turn t;
        t.Open(1000);
        CHECK(t.Hud2(true, false, 1000 + kWaitMs - 1) && !t.Hud2(true, false, 1000 + kWaitMs) && !t.Hud2(false, false, 1001));
        CHECK(t.Hud2(true, true, 9000) && t.Hud2(true, false, 9100) && !t.Hud2(true, false, 9000 + kWaitMs));
    }
    // the description: every key of the view, the shift's word, nothing else
    LettersView v;
    const wchar_t* rows[kLetterRows] = {L"1234567890", L"qwertyuiop", L"asdfghjkl-", L"zxcvbnm,.'", L"!?:;()/&@_"};
    std::copy(rows, rows + kLetterRows, v.rows);
    v.done = L"SEND", v.focus = KeyAt(kLetterRows, 8), v.shift = v.lock = true;
    const h2::Window w = h2letters::Describe(v, {});
    CHECK(w.letters.size() == 1 && w.letters[0].keys.size() == static_cast<size_t>(kLetterKeys + kWideKeys) && w.frame == h2::kFrameWindow && w.top && w.live);
    CHECK(w.letters[0].keys[10].word == L"q" && w.letters[0].keys[static_cast<size_t>(w.letters[0].hand)].word == L"SEND" && w.letters[0].state.s == L"SHIFT LOCK");
    CHECK(h2::LetterRowsOf(w.letters[0]) == kLetterRows + 1 && h2::SeatOf(w.letters[0], kLetterKeys + 1).col == 4 && h2::SeatOf(w.letters[0], kLetterKeys + 2).col == 7);
    CHECK(h2letters::Describe(v, {10, 10, 90, 90}).frame == h2::kFramePanes);
    // its place, on every screen: clear of its field, whole on the screen
    const float screens[][2] = {{800, 600}, {1280, 1024}, {1920, 1080}, {3840, 2160}, {3440, 1440}};
    for (const auto& s : screens)
    {
        const float W = s[0], H = s[1], k = H / 1080, bw = 520 * k, bh = 380 * k, e = 18 * k, g = 8 * k;
        const h2::Box4 fields[] = {{0.15f * W, 0.1f * H, 0.5f * W, 0.17f * H}, {0.15f * W, 0.85f * H, 0.5f * W, 0.92f * H}, {0.35f * W, 0.36f * H, 0.65f * W, 0.64f * H}, {}};
        for (const h2::Box4& f : fields)
        {
            const h2::LettersPlace p = h2::PlaceLetters(W, H, e, g, bw, bh, f);
            CHECK(p.box.x0 >= e - 1 && p.box.y0 >= e - 1 && p.box.x1 <= W - e + 1 && p.box.y1 <= H - e + 1 && p.share > 0.5f);
            CHECK(!(p.box.x0 < f.x1 && p.box.x1 > f.x0 && p.box.y0 < f.y1 && p.box.y1 > f.y0));
        }
        CHECK(h2::PlaceLetters(W, H, e, g, bw, bh, fields[0]).box.y0 >= fields[0].y1 && h2::PlaceLetters(W, H, e, g, bw, bh, fields[1]).box.y1 <= fields[1].y0);
    }
    // the groups' buttons are those that do it: the two of the menus as the player has them (confirm_button), every other its own
    for (const int confirm : {0, 1})
    {
        GroupsView g;
        h2::GroupEdit e;
        h2lbfill::Fill(&g, glyphs::MenuFor(confirm, glyphs::A), glyphs::MenuFor(confirm, glyphs::B), e);
        CHECK(e.open.v && h2::GroupsButton(e, h2::buttons::kA) == (confirm ? glyphs::B : glyphs::A) && h2::GroupsButton(e, h2::buttons::kB) == (confirm ? glyphs::A : glyphs::B));
        CHECK(h2::GroupsButton(e, h2::buttons::kLB) == glyphs::LB && h2::GroupsButton(e, h2::buttons::kDD) == glyphs::DD);
    }
    CHECK(h2::GroupsButton(h2::GroupEdit(), h2::buttons::kA) == glyphs::A && h2::GroupsButton(h2::GroupEdit(), h2::buttons::kB) == glyphs::B);
    // the groups' list: the gun in hand is in its rows on every ship, no row of it is empty while a gun is hidden, its ends are reached
    for (const int rows : {3, 4, 7})
        for (int n = 0; n <= 17; ++n)
            for (int hand = 0; hand < std::max(1, n); ++hand)
            {
                const int from = h2::GunsFrom(n, rows, hand);
                CHECK(from >= 0 && from <= hand && hand < from + rows && from + std::min(n, rows) <= n);
                CHECK(n > rows || !from);
                CHECK(!(hand + 1 < n) || hand + 1 < from + rows); // (the next one down is in sight)
                CHECK(!(hand > 0) || hand - 1 >= from);           // (and the one before)
            }
    Drawers();
}
