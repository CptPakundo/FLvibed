// modules\hud\src\h2\h2_house.* and the frame's look (plan_050 unit 3): the base house is the base look byte for byte; a house
// with no row draws the base and says so; a change of house or situation makes every element's block again and nothing else
// does (the look is in every key), and going back draws the same vertices; the arch's rim keeps the house's calm in every
// situation; a house's panels reach outside their box only by the reach their measure counts, at every screen none over
// another; a voice whose face the host cannot make falls back to the base face, said; a dress row's chevron is two convex
// parts round one outline, the meters' cell count unchanged. Beside them unit 3's other rows: the HUD size's factor is the
// game frame's (Large 1.20, Small Normal's at a handheld's height); the arch's plate shows under 25 % and hides only above
// 30 % (a value between makes no block again); the D-pad sub-panel's cross only when a D-pad direction's binding is read.
#include "../../modules/hud/src/h2/h2_frame.h"
#include "../../modules/hud/src/h2/h2_house.h"
#include "../../modules/hud/src/h2/h2_panels_kit.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/h2/h2_winkit.h"
#include "../../modules/hud/src/reticle_view.h"

#include "h2_layout_fixture.h"
#include "test.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <filesystem>
#include <vector>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r);
// the house files (tools\bench\houses\*.json), read once as flbench core reads them (in their names' order); a file
// that does not read fails the check
const h2::HouseSet& Houses()
{
    static h2::HouseSet set;
    static bool read = false;
    if (read)
        return set;
    read = true;
    std::vector<std::string> files;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(g_test.fixtures + "\\..\\..\\..\\tools\\bench\\houses", ec))
        if (e.is_regular_file() && e.path().extension() == ".json")
            files.push_back(e.path().string());
    CHECK(!ec && !files.empty());
    std::sort(files.begin(), files.end());
    for (const std::string& f : files)
    {
        FILE* fp = nullptr;
        std::string text, why;
        CHECK(!fopen_s(&fp, f.c_str(), "rb") && fp);
        if (!fp)
            continue;
        char buf[4096];
        for (size_t n; (n = fread(buf, 1, sizeof buf, fp)) > 0;)
            text.append(buf, n);
        fclose(fp);
        h2::HouseRow r;
        const bool ok = h2::HouseRead(text, r, why);
        if (!ok)
            printf("  %s: %s\n", f.c_str(), why.c_str());
        CHECK(ok);
        if (ok)
            r.file = f.substr(f.find_last_of('\\') + 1), set.rows.push_back(std::move(r));
    }
    return set;
}
} // namespace h2test

namespace
{
bool Solve(float W, float H, reticleview::Geometry& g)
{
    reticleview::Size s;
    s.W = W, s.H = H, s.fit = 1;
    return reticleview::Solve(s, false, g);
}

bool Fixture(const char* name, h2::Model& m)
{
    const std::string path = g_test.fixtures + "\\hud2core\\" + name + ".txt";
    FILE* f = nullptr;
    std::string text;
    if (fopen_s(&f, path.c_str(), "rb") || !f)
        return false;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        text.append(buf, n);
    fclose(f);
    std::string err;
    return h2text::Read(text, m, err);
}

bool AllFresh(const h2::Frame& fr)
{
    for (const h2::ElementOut& e : fr.els)
        if (e.shown && e.ok && (!e.fresh || (e.words.Count() && !e.freshWords))) // (both its blocks)
            return false;
    return true;
}
bool SameKept(const h2::Frame& a, const h2::Frame& b)
{
    if (a.els.size() != b.els.size())
        return false;
    for (size_t i = 0; i < a.els.size(); ++i)
        for (int L = 0; L < h2::kLayers; ++L)
        {
            // (places and colours: the atlas holds more after another house's type, so its coordinates may differ)
            for (int w = 0; w < 2; ++w) // (its kept block, then its words block)
            {
                const auto &x = (w ? a.els[i].words : a.els[i].kept).v[L], &y = (w ? b.els[i].words : b.els[i].kept).v[L];
                if (x.size() != y.size())
                    return false;
                for (size_t k = 0; k < x.size(); ++k)
                    if (x[k].x != y[k].x || x[k].y != y[k].y || x[k].col != y[k].col)
                        return false;
            }
        }
    return true;
}
} // namespace

// THE ONE IN HAND (h2_winkit.h InHand; OW 2823) in every house and situation, at the player's glow Some and More, in Dark Mode and both colour-blind
// presets: on its neighbours' ground, its edge another colour than theirs as they are drawn there (a danger's frame is a yellow, a combat's an orange
// or a red), its name in the hand's yellow read at 4.5 : 1. HOSTILE, UNFRIENDLY and FRIENDLY stand in the inks and on the ground of any other row, so
// they are held to what every row's are: 3 : 1 against the plate (3.5 in the calm the pages stand in), which WCAG 2 allows large words alone - and at
// Small on 800x600 they are 14 px, no large words. What holds there is 4.5 : 1 against what touches a letter: its own dark edge (kGlow.wordDark), a
// whole px wide on the smallest screen too
void HandReads(const h2::HouseSet& hs)
{
    std::string text, why;
    FILE* fp = nullptr;
    CHECK(!fopen_s(&fp, (g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\looks\\windows.tsv").c_str(), "rb") && fp);
    if (!fp)
        return;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, fp)) > 0;)
        text.append(buf, n);
    fclose(fp);
    h2::WinLook win;
    CHECK(h2::ReadLook(text, "", win, why));
    h2::FontSource src;
    src.raster = h2test::BoxFace;
    std::vector<std::string> ids = {""};
    for (const h2::HouseRow& r : hs.rows)
        ids.push_back(r.id);
    float name = 1e9f, verdict = 1e9f, calm = 1e9f, apart = 1e9f, beside = 1e9f;
    const float edgePx = std::max(1.0f, roundf(h2::BaseLook().strokeU * 0.5f)); // (at u 0.5, 800x600)
    h2::Atlas at; // (its colours alone are asked)
    h2::Lists l;
    for (const std::string& id : ids)
        for (int sit = 0; sit < h2::kSits; ++sit)
            for (const float glow : {1.0f, 2.0f})
                for (int set = 0; set <= h2::kSightBlueYellow; ++set)
                    for (const bool dark : {false, true})
                    {
                        h2::Look k = h2::LookFor(h2::BaseLook(), &hs, id, sit, nullptr);
                        k.glowK = glow;
                        h2::Suit(k, dark ? 1 : 0, set);
                        h2::Painter p(l, at, src, k, 0.875f, 14);
                        p.Into({0, 0, 400, 40});
                        for (const float x : {0.0f, 200.0f, 400.0f})
                        {
                            const h2::WinPlate plain = h2::WinPlateOf(p, win, h2::kPlatePlain, x), hand = h2::WinPlateOf(p, win, h2::kPlateHand, x);
                            CHECK(hand.ground == plain.ground && !hand.bare);
                            const uint32_t ground = dark ? hand.ground : h2::Mix(hand.ground, plain.edge, h2::kGlow.groundLift * glow);
                            const uint32_t rim = dark ? plain.edge : h2::Mix(plain.edge, k.white, std::min(1.0f, h2::kGlow.edgeLift * glow));
                            apart = std::min(apart, h2::WinApart(hand.edge, rim));
                            for (const int tone : {h2::kToneFocus, h2::kToneGood, h2::kToneFair, h2::kToneBad})
                            {
                                const h2::WinInk ink = h2::InkOf(win, k, tone);
                                const uint32_t c = h2::Mix(ink.rgb ? ink.rgb : p.Col(h2::kFamGroup, x), k.white, k.glyMix);
                                float& least = tone == h2::kToneFocus ? name : verdict;
                                least = std::min(least, h2::WinContrast(c, ground));
                                beside = std::min(beside, h2::WinContrast(c, h2::Mix(ground, k.dark, k.stroke * k.strokeMin * h2::kGlow.wordDark)));
                                if (sit == h2::kSitCalm && tone != h2::kToneFocus)
                                    calm = std::min(calm, h2::WinContrast(c, ground));
                            }
                        }
                    }
    printf("  the one in hand: its name at least %.2f : 1, a verdict's word %.2f (calm %.2f), against its letters' dark edge %.2f, its edge %.2f from its neighbours'\n", name, verdict, calm, beside, apart);
    CHECK(name >= 4.5f && verdict >= 3 && calm >= 3.5f && beside >= 4.5f && edgePx >= 1 && apart >= 0.2f);
}
void Test_h2_house()
{
    HandReads(h2test::Houses());
    const h2::HouseSet& hs = h2test::Houses();
    // the base row is the base look; an unknown id the base, said
    {
        const h2::Look k = h2::LookFor(h2::BaseLook(), &hs, "", h2::kSitCalm, nullptr);
        CHECK(!memcmp(&k, &h2::BaseLook(), sizeof k));
        std::string said;
        const h2::Look u = h2::LookFor(h2::BaseLook(), &hs, "XX", h2::kSitCalm, &said);
        CHECK(!memcmp(&u, &h2::BaseLook(), sizeof u) && !said.empty());
        said.clear();
        const h2::Look none = h2::LookFor(h2::BaseLook(), nullptr, "LI", h2::kSitCalm, &said); // (no houses handed in: the game's)
        CHECK(!memcmp(&none, &h2::BaseLook(), sizeof none) && said.find("no houses handed in") != std::string::npos);
        // a house's calm stands in every situation (the arch's rim); the frame takes the situation's ends
        const h2::Look li = h2::LookFor(h2::BaseLook(), &hs, "LI", h2::kSitDanger, nullptr);
        CHECK(li.fam[h2::kFamCalm][0] == 0x4654FF && li.fam[h2::kFamFrame][0] == 0xFF841A && li.form && li.sit == h2::kSitDanger);
        const h2::Look orc = h2::LookFor(h2::BaseLook(), &hs, "OR", h2::kSitCombat, nullptr);
        CHECK(orc.fam[h2::kFamFrame][0] == 0xCC6870 && orc.form && orc.form->chip.c[0].kind == h2::kCornerCut); // (the Order's own combat ends)
        CHECK(h2::LookFor(h2::BaseLook(), &hs, "", h2::kSitAutopilot, nullptr).fam[h2::kFamFrame][0] == h2::BaseLook().fam[h2::kFamFrame][0]);
    }
    // LI and OR moved from code to files (the patterns plan slice 5): their looks are the compiled rows' (ea5360796's
    // h2_house.cpp Liberty / Order, written out here as they were), their outlines, chips and ornaments the same points to
    // the bit over boxes and units, so every picture stays byte-equal
    {
        h2::Look a = h2::BaseLook(); // (Liberty())
        a.fam[h2::kFamTrim][0] = 0x7078FF, a.fam[h2::kFamTrim][1] = 0x806EFF;
        a.second = 0.9f, a.cornerHot = 0.9f, a.emitter = 1.1f, a.cellSlant = 4;
        strncpy_s(a.type, "LI", _TRUNCATE);
        a.fam[h2::kFamCalm][0] = a.fam[h2::kFamFrame][0] = 0x4654FF, a.fam[h2::kFamCalm][1] = a.fam[h2::kFamFrame][1] = 0x6254FF;
        h2::Look b = h2::LookFor(h2::BaseLook(), &hs, "LI", h2::kSitCalm, nullptr);
        CHECK(b.form);
        b.form = nullptr;
        CHECK(!memcmp(&a, &b, sizeof a));
        h2::Look o = h2::BaseLook(); // (Order())
        o.fam[h2::kFamTrim][0] = o.fam[h2::kFamTrim][1] = 0xAAA8C8;
        o.second = 0.35f, o.cornerHot = 0.15f, o.emitter = 0.3f, o.topLit = 0.5f, o.gap = 0.40f, o.wordGlow = 0.12f, o.frameK = 0.85f;
        o.cellSlant = 0;
        strncpy_s(o.type, "OR", _TRUNCATE);
        o.fam[h2::kFamCalm][0] = 0x4862EC, o.fam[h2::kFamCalm][1] = 0x5E5AE6, o.fam[h2::kFamFrame][0] = 0xF4A03C, o.fam[h2::kFamFrame][1] = 0xF07C40;
        o.sit = h2::kSitDanger;
        h2::Look oc = h2::LookFor(h2::BaseLook(), &hs, "OR", h2::kSitDanger, nullptr);
        CHECK(oc.form);
        oc.form = nullptr;
        CHECK(!memcmp(&o, &oc, sizeof o));
        const h2::HouseForm &hl = h2::LookFor(h2::BaseLook(), &hs, "LI", 0, nullptr).form[0], &ho = h2::LookFor(h2::BaseLook(), &hs, "OR", 0, nullptr).form[0];
        const h2::PanelForm &fl = hl.left, &fo = ho.left;
        static constexpr float kReach[2][4] = {{10, 17, 10, 9}, {0, 6, 0, 0}};
        CHECK(!memcmp(fl.reach, kReach[0], sizeof fl.reach) && !memcmp(fo.reach, kReach[1], sizeof fo.reach));
        auto same = [](const std::vector<h2::P>& p, const std::vector<h2::P>& q) {
            if (p.size() != q.size())
                return false;
            for (size_t i = 0; i < p.size(); ++i)
                if (memcmp(&p[i].x, &q[i].x, sizeof(float)) || memcmp(&p[i].y, &q[i].y, sizeof(float)))
                    return false;
            return true;
        };
        int boxes = 0;
        static constexpr float kBoxes[3][4] = {{12.25f, 641.5f, 470.1f, 980.3f}, {1301, 86.4f, 1890.7f, 289}, {50, 50, 90, 70}};
        for (float u : {0.71f, 1.0f, 1.3333334f, 2.0f})
            for (const auto& bx : kBoxes)
            {
                const float x0 = bx[0], y0 = bx[1], x1 = bx[2], y1 = bx[3];
                {
                    const float d = 16 * u, ym = (y0 + y1) / 2, p = 9 * u, q = std::min(15 * u, (y1 - y0) / 2 - d);
                    CHECK(same(h2::OutlineOf(fl.panel, x0, y0, x1, y1, u), {{x0 + d, y0}, {x1, y0}, {x1, ym - q}, {x1 + p, ym}, {x1, ym + q}, {x1, y1 - d},
                                                                          {x1 - d, y1}, {x0, y1}, {x0, ym + q}, {x0 - p, ym}, {x0, ym - q}, {x0, y0 + d}}));
                }
                {
                    // (The Order's compiled outline stands away from the edges now, its generic form: at an edge the tab has
                    // moved over and a foot is cut long, OW 1702 "Give them edge versions")
                    const float c = 9 * u, xm = x0 + (x1 - x0) * 0.5f, w = (x1 - x0) * 0.18f, t = 5 * u;
                    CHECK(same(h2::OutlineOf(ho.generic.panel, x0, y0, x1, y1, u),
                               {{x0 + c, y0}, {xm - w - t, y0}, {xm - w, y0 - t}, {xm + w, y0 - t}, {xm + w + t, y0}, {x1 - c, y0},
                                {x1, y0 + c}, {x1, y1 - c}, {x1 - c, y1}, {x0 + c, y1}, {x0, y1 - c}, {x0, y0 + c}}));
                }
                {
                    const float w = x1 - x0, x = x0, y = y0, hh = y1 - y0, c = 4 * u; // (Chip: CutBox(.., 4); the trapezoid)
                    CHECK(same(h2::OutlineOf(hl.chip, x, y, x + w, y + hh, u), {{x + c, y}, {x + w, y}, {x + w, y + hh - c}, {x + w - c, y + hh}, {x, y + hh}, {x, y + c}}));
                    CHECK(same(h2::OutlineOf(ho.chip, x, y, x + w, y + hh, u), {{x + 5 * u, y}, {x + w - 5 * u, y}, {x + w, y + hh}, {x, y + hh}}));
                }
                // Liberty's ornaments (HousePanel's loop: three chevrons, then the stripes), points and strengths
                CHECK(fl.orns == 4 && h2::OrnCopies(fl.orn[0], x0, x1, u) == 3);
                for (int k = 0; k < 3; ++k)
                {
                    const float xa = x1 - 62 * u + k * 15 * u;
                    float v = 0;
                    CHECK(same(h2::OrnPoints(fl.orn[0], fl.panel, k, x0, y0, x1, y1, u, v), {{xa, y0 - 16 * u}, {xa + 7 * u, y0 - 9.5f * u}, {xa, y0 - 3 * u}}));
                    CHECK(v == 1.0f - 0.2f * k && fl.orn[0].w == 2.6f);
                }
                float v = 0;
                CHECK(same(h2::OrnPoints(fl.orn[1], fl.panel, 0, x0, y0, x1, y1, u, v), {{x0 + 20 * u, y0 - 7 * u}, {x1 - 76 * u, y0 - 7 * u}}) && v == 1.0f &&
                      fl.orn[1].w == 3.4f);
                CHECK(same(h2::OrnPoints(fl.orn[2], fl.panel, 0, x0, y0, x1, y1, u, v), {{x0 + 20 * u, y0 - 12.5f * u}, {x1 - 76 * u, y0 - 12.5f * u}}) &&
                      v == 0.8f && fl.orn[2].w == 1.2f);
                CHECK(same(h2::OrnPoints(fl.orn[3], fl.panel, 0, x0, y0, x1, y1, u, v), {{x0 + 4 * u, y1 + 7 * u}, {x1 - 22 * u, y1 + 7 * u}}) && v == 1.0f &&
                      fl.orn[3].w == 3.4f);
                CHECK(fo.orns == 0);
                ++boxes;
            }
        CHECK(boxes == 12);
    }
    // every house file, both its forms (the generic one its own reflection): its declared reach covers its outline and
    // ornaments outside a 300 x 120 u panel (u 1; the situation-only ornaments too; a line counted to 1 u past its middle, half
    // its width at most: Liberty's hand reach, "16 (+1)"; a filled shape to its points: it has no line), and a file that is not a house is refused with its reason
    for (int at = 0; at < 2 * static_cast<int>(hs.rows.size()); ++at)
    {
        const h2::HouseRow& r = hs.rows[static_cast<size_t>(at / 2)];
        const h2::PanelForm& f = at % 2 ? r.form.generic : r.form.left;
        std::string part;
        CHECK(r.formSet && !r.id.empty() && r.form.key && h2::Symmetric(r.form.generic, part));
        const float x0 = 100, y0 = 200, x1 = 400, y1 = 320;
        float reach[4] = {0, 0, 0, 0};
        auto grow = [&](const std::vector<h2::P>& pts, float pad) {
            for (const h2::P& p : pts)
                reach[0] = std::max(reach[0], x0 - p.x + pad), reach[1] = std::max(reach[1], y0 - p.y + pad), reach[2] = std::max(reach[2], p.x - x1 + pad),
                reach[3] = std::max(reach[3], p.y - y1 + pad);
        };
        grow(h2::OutlineOf(f.panel, x0, y0, x1, y1, 1), 0);
        for (int j = 0; j < f.orns; ++j)
            for (int sit = 0; sit < h2::kSits; ++sit)
                for (const h2::OrnShape& s : h2::OrnShapes(f.orn[j], f.panel, sit, x0, y0, x1, y1, 1))
                    grow(s.pts, f.orn[j].kind == h2::kOrnFill ? 0.0f : std::min(1.0f, f.orn[j].w / 2));
        bool covered = true;
        for (int s = 0; s < 4; ++s)
            covered &= f.reach[s] + 0.01f >= reach[s];
        if (!covered)
            printf("  house %s %s: reach %g %g %g %g under its parts' %g %g %g %g\n", r.id.c_str(), at % 2 ? "generic" : "left", f.reach[0], f.reach[1],
                   f.reach[2], f.reach[3], reach[0], reach[1], reach[2], reach[3]);
        CHECK(covered);
    }
    {
        h2::HouseRow r;
        std::string why;
        CHECK(!h2::HouseRead("{\"id\": \"XX\", \"colour\": 1}", r, why) && why.find("colour") != std::string::npos);
        CHECK(!h2::HouseRead("{\"id\": \"XX\", \"panel\": {\"corners\": [\"square\", \"square\", \"square\", \"square\"]}}", r, why) && why.find("together") != std::string::npos);
        const std::string chip = "{\"id\": \"XX\", \"chip\": {\"corners\": [\"square\", \"square\", \"square\", \"square\"]}, \"panel\": {\"corners\": [";
        CHECK(h2::HouseRead(chip + "\"square\", \"square\", \"square\", \"square\"]}}", r, why)); // (its left form alike on both sides: the generic one too)
        CHECK(!h2::HouseRead(chip + "[\"cut\", 9, 9], \"square\", \"square\", \"square\"]}}", r, why) && why.find("no \"generic\"") != std::string::npos);
        CHECK(!h2::HouseRead(chip + "\"square\", \"square\", \"square\", \"square\"]}, \"generic\": {\"panel\": {\"corners\": [[\"cut\", 9, 9], \"square\", \"square\", \"square\"]}}}", r, why) &&
              why.find("\"generic\": its outline") != std::string::npos);
        const std::string sq = "{\"id\": \"XX\", \"chip\": {\"corners\": [\"square\", \"square\", \"square\", \"square\"]}, \"panel\": {\"corners\": [\"square\", \"square\", "
                               "\"square\", \"square\"], ",
                          gen = "}, \"generic\": {\"panel\": {\"corners\": [\"square\", \"square\", \"square\", \"square\"]}}}";
        CHECK(h2::HouseRead(sq + "\"tab\": [0.1, 8, 0.3]" + gen, r, why) && r.form.left.panel.tabAt == 0.3f); // (a tab off the middle: the left form's alone)
        CHECK(!h2::HouseRead(sq + "\"tab\": [0.1, 8, 0.3]}}", r, why) && why.find("no \"generic\"") != std::string::npos);
        CHECK(!h2::HouseRead(sq + "\"tab\": [0.1, 8, 1.5]" + gen, r, why) && why.find("tab") != std::string::npos);
        CHECK(h2::HouseRead(sq + "\"top\": {\"curve\": \"crown\", \"amp\": 9, \"pow\": 2, \"n\": 5}" + gen, r, why) && r.form.left.panel.topCurve == h2::kCurveCrown);
        CHECK(!h2::HouseRead("{\"name\": \"no id\"}", r, why) && why.find("id") != std::string::npos);
        CHECK(!h2::HouseRead("{\"id\": \"XX\", \"look\": {\"glow\": 1}}", r, why) && why.find("glow") != std::string::npos);
    }
    { // HouseAdd: a broken file and a second file of one id are left out and said; the set keeps what read
        h2::HouseSet set;
        std::string said;
        CHECK(h2::HouseAdd("XX.json", "{\"id\": \"XX\", \"name\": \"x\"}", set, said) && said.empty() && set.rows.size() == 1 && set.rows[0].file == "XX.json");
        CHECK(!h2::HouseAdd("YY.json", "{\"id\": \"YY\", ", set, said) && set.rows.size() == 1 && said.find("YY.json") != std::string::npos &&
              said.find("left out") != std::string::npos);
        CHECK(!h2::HouseAdd("XX2.json", "{\"id\": \"XX\"}", set, said) && set.rows.size() == 1 && said.find("second file of house XX") != std::string::npos);
        CHECK(!h2::HouseAdd("ZZ.json", "", set, said) && set.rows.size() == 1);
        std::string looked;
        h2::LookFor(h2::BaseLook(), &set, "YY", h2::kSitCalm, &looked); // (the left-out house draws the base, said)
        CHECK(looked.find("no row") != std::string::npos && looked.find("base look") != std::string::npos);
    }
    h2::Model m;
    CHECK(Fixture("fight", m));
    h2::FontSource src;
    src.raster = h2test::BoxFace;
    h2::FrameIn in;
    in.fonts = &src, in.look = &h2::BaseLook(), in.archSolve = Solve, in.houses = &hs, in.layout = &ShippedLayout();
    std::string why;
    // a change of house makes every block again; back again, the same vertices; an unchanged frame makes none (in danger and in a
    // fight: in calm the contact list is hidden whole, OW 1900 - not drawn, its blocks of before kept, so no same vertices)
    {
        h2::Frame a, fr;
        m.given.situation = h2::kSitDanger;
        CHECK(a.Build(m, in, why) && fr.Build(m, in, why));
        m.given.house = "LI";
        auto kept = [&](const char* when) {
            for (const h2::ElementOut& e : fr.els)
                if (e.shown && e.ok && (!e.fresh || (e.words.Count() && !e.freshWords)))
                    printf("  house LI, %s: %s not made again (kept %d, words %d of %zu)\n", when, e.row ? e.row->id : "?", e.fresh, e.freshWords, e.words.Count());
        };
        const bool li = fr.Build(m, in, why);
        kept("in danger");
        CHECK(li && AllFresh(fr));
        CHECK(fr.Build(m, in, why) && fr.cost.blockBytes == 0);
        m.given.situation = h2::kSitCombat;
        CHECK(fr.Build(m, in, why));
        {
            // (a block is made again for the situation's colours only if it asked for them, once their wave has reached it -
            // e5353bbbc, h2_frame.cpp keyOf: so not every block at once - the contact list's stays -, but once the wave is past each is
            // as a fight's own frame has it)
            h2::Model w = m;
            h2::Frame wave, own;
            w.given.situation = h2::kSitDanger;
            CHECK(wave.Build(w, in, why));
            w.given.situation = h2::kSitCombat;
            bool all = true;
            for (int i = 0; i < 240; ++i)
                w.given.t += 1 / 60.0, all = all && wave.Build(w, in, why);
            CHECK(all && own.Build(w, in, why) && SameKept(own, wave));
        }
        CHECK(fr.LookNow().fam[h2::kFamCalm][0] == 0x4654FF);
        m.given.house.clear(), m.given.situation = h2::kSitDanger;
        CHECK(fr.Build(m, in, why) && AllFresh(fr) && SameKept(a, fr));
        m.given.situation = h2::kSitCalm;
    }
    // a voice with no face (this source has none): the base face draws it, said
    {
        h2::Frame fr;
        m.given.house = "OR";
        CHECK(fr.Build(m, in, why));
        CHECK(fr.Report().find("OR Body") != std::string::npos);
        m.given.house.clear();
    }
    // the overlap sweep: every house, HUD size, view and screen, the pad's cross and its row form, in a fight and in calm - none
    // over another (a box against a box, the arch's circle against a box: h2_frame.cpp Overlap), every box inside the screen, all
    // five shown at every size (the panels are fixtures), in calm the contact list hidden whole at every
    // size and the other four shown (OW 1900 "Hide it all"); the HUD sizes' units printed (which coincide); the same over a ship
    // with no weapons (noweapons.txt: the box not shown, the pad in its place: one fewer)
    h2::Model nw;
    CHECK(Fixture("noweapons", nw));
    auto overlap = [&hs](const h2::ElementOut& a, const h2::ElementOut& b, const char* house) {
        auto boxCircle = [&](const h2::ElementOut& e, const h2::ElementOut& c) {
            // (a bottom corner's panel beside the arch: by its drawn outline, whose cut corner clears the rim where its box's does not)
            const bool right = e.row->home == h2::Home::BottomRight;
            if (right || e.row->home == h2::Home::BottomLeft)
            {
                h2::HouseForm form = h2::BaseForm();
                for (const h2::HouseRow& r : hs.rows)
                    if (r.id == house && r.formSet)
                        form = r.form;
                std::vector<h2::P> q = h2::OutlineOf(form.left.panel, e.x0, e.y0, e.x1, e.y1, e.u);
                if (right)
                    q = h2::MirrorX(q, e.x0, e.x1);
                for (size_t k = 0; k < q.size(); ++k)
                    for (int s = 0; s < 32; ++s)
                    {
                        const h2::P &f = q[k], &t = q[(k + 1) % q.size()];
                        if (hypotf(f.x + (t.x - f.x) * s / 32 - c.cx, f.y + (t.y - f.y) * s / 32 - c.cy) < c.r)
                            return true;
                    }
                return false;
            }
            const float x = std::max(e.x0, std::min(c.cx, e.x1)), y = std::max(e.y0, std::min(c.cy, e.y1));
            return (x - c.cx) * (x - c.cx) + (y - c.cy) * (y - c.cy) < c.r * c.r;
        };
        if (a.circle && b.circle)
            return true;
        if (a.circle || b.circle)
            return a.circle ? boxCircle(b, a) : boxCircle(a, b);
        return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1;
    };
    int sweeps = 0, overs = 0;
    for (const auto& sz : {std::pair<int, int>{800, 600}, {1280, 800}, {1920, 1080}, {2560, 1080}, {3840, 2160}})
    {
        printf("  %dx%d: unit Small %.3f Normal %.3f Large %.3f\n", sz.first, sz.second, h2::LiftU(sz.first, sz.second, 0, 0, 2),
               h2::LiftU(sz.first, sz.second, 0, 1, 2), h2::LiftU(sz.first, sz.second, 0, 2, 2));
        for (const int sit : {h2::kSitCombat, h2::kSitCalm})
        for (int armed = 1; armed >= 0; --armed)
        for (const char* house : [&] {
                 std::vector<const char*> ids = {""}; // (the base and every house file)
                 for (const h2::HouseRow& r : hs.rows)
                     ids.push_back(r.id.c_str());
                 return ids;
             }())
            for (int size = 0; size < 3; ++size)
                for (int view = 0; view < 2; ++view)
                    for (int unread = 0; unread < 2; ++unread)
                    {
                        h2::Model ms = armed ? m : nw;
                        ms.given.house = house, ms.given.W = sz.first, ms.given.H = sz.second, ms.given.hudSize = size, ms.given.view = view;
                        ms.given.situation = sit;
                        const bool calm = sit == h2::kSitCalm;
                        const int want = (armed ? 5 : 4) - calm;
                        if (unread) // (no D-pad direction read: the row form)
                            for (h2::PadSlot& s : ms.input.dpad)
                                s.action.Clear(), s.word.Clear();
                        h2::Frame fr;
                        CHECK(fr.Build(ms, in, why));
                        ++sweeps;
                        int shown = 0;
                        for (size_t i = 0; i < fr.els.size(); ++i)
                        {
                            const h2::ElementOut& a = fr.els[i];
                            shown += a.shown && a.ok;
                            if (a.shown && !a.circle && !(a.x0 >= 0 && a.y0 >= 0 && a.x1 <= sz.first && a.y1 <= sz.second))
                            {
                                printf("  %s size %d view %d pad %s at %dx%d: %s outside the screen\n", *house ? house : "base", size, view,
                                       unread ? "rows" : "cross", sz.first, sz.second, a.row->id);
                                CHECK(false);
                            }
                            for (size_t j = i + 1; j < fr.els.size(); ++j)
                            {
                                const h2::ElementOut& b = fr.els[j];
                                if (!a.shown || !b.shown || !overlap(a, b, house))
                                    continue;
                                ++overs;
                                printf("  %s size %d view %d pad %s at %dx%d: %s (%.1f,%.1f-%.1f,%.1f) over %s (%.1f,%.1f-%.1f,%.1f)\n", *house ? house : "base", size, view,
                                       unread ? "rows" : "cross", sz.first, sz.second, a.row->id, a.x0, a.y0, a.x1, a.y1, b.row->id, b.x0, b.y0, b.x1, b.y1);
                            }
                        }
                        if (shown != want)
                            for (const h2::ElementOut& a : fr.els)
                                if (a.row && !(a.shown && a.ok))
                                    printf("  %s %s view %d pad %s at %dx%d: %s not shown (%s)\n", *house ? house : "base", h2::SitName(sit), view,
                                           unread ? "rows" : "cross", sz.first, sz.second, a.row->id, a.gave.c_str());
                        CHECK(shown == want);
                        CHECK(!calm || !fr.Find("list")->shown);
                        CHECK(armed || fr.Find("pad")->shown);
                    }
    }
    printf("  overlap sweep: %d frames, %d pairs over another\n", sweeps, overs);
    CHECK(overs == 0);
    // the weapons box's unit follows no state of a weapon (OW 2000: size never follows the fight): a turret whole, damaged, destroyed
    // and lost, a launcher with rounds, empty and lost - at Large on 5:4 (where the unit steps under the arch's room) and at 800x600 the box
    // keeps its rows' unit, whatever the length of the turret's name (the sweep goes past the edge of the room, where the unit steps)
    {
        for (const auto& sz : {std::pair<int, int>{1280, 1024}, {800, 600}})
            for (int letters = 6; letters <= 40; ++letters) // (one word each, of every length: a name that goes on a second line makes its row taller, whatever the unit)
            {
                const std::wstring name(static_cast<size_t>(letters), L'w');
                float first = -1;
                for (int turret = 0; turret < 4; ++turret)
                    for (int launcher = 0; launcher < 3; ++launcher)
                    {
                        h2::Model ms = m;
                        ms.given.W = sz.first, ms.given.H = sz.second, ms.given.hudSize = 2, ms.given.view = 0;
                        ms.weapons.gone.clear();
                        for (h2::Gun& o : ms.weapons.guns)
                            o.name.Set(L"Scrambler");
                        for (h2::Launcher& o : ms.weapons.launchers)
                            o.munition.Set(L"Slingshot");
                        h2::Gun& g = ms.weapons.guns[0];
                        g.name.Set(name), g.arcRight.Set(0xFFFF0000u), g.arcLeft.Set(0xFFFF0000u);
                        if (turret == 1)
                            g.health.Set(0.4f);
                        else if (turret == 2)
                            g.health.Set(0.0f);
                        else if (turret == 3) // (lost: off the ship, its row kept)
                        {
                            h2::LostWeapon x;
                            x.launcher.Set(false), x.at.Set(0), x.name.Set(name), x.group.Set(1), x.sub.Set(0);
                            ms.weapons.gone.push_back(x);
                            ms.weapons.guns.erase(ms.weapons.guns.begin());
                        }
                        h2::Launcher& l = ms.weapons.launchers[0];
                        if (launcher == 1)
                            l.rounds.Set(0);
                        else if (launcher == 2) // (lost: its rounds still aboard)
                        {
                            h2::LostWeapon x;
                            x.launcher.Set(true), x.at.Set(0), x.name = l.munition, x.kind = l.kind, x.rounds.Set(12), x.sub.Set(5);
                            ms.weapons.gone.push_back(x);
                            ms.weapons.launchers.erase(ms.weapons.launchers.begin());
                        }
                        h2::Frame fr;
                        CHECK(fr.Build(ms, in, why));
                        const h2::ElementOut* w = fr.Find("weapons");
                        CHECK(w && w->shown && w->ok);
                        if (!w)
                            continue;
                        // (the unit its rows stand in, kept with the size: the box's own height has a name's second line in it too, which a state
                        // may take or leave at the edge of its room - the unit is what must not move)
                        const h2::panelkit::Trim& tr = static_cast<const h2::panelkit::LiveEnds*>(w->kindState.get())->trim;
                        const float unit = tr.x[(tr.next + h2::panelkit::Trim::kKept - 1) % h2::panelkit::Trim::kKept];
                        if (first < 0)
                            first = unit;
                        if (unit != first)
                            printf("  weapons box %dx%d, a word of %d letters, turret %d launcher %d: unit %.4f, whole %.4f\n", sz.first, sz.second, letters, turret, launcher, unit, first);
                        CHECK(unit > 0 && unit == first);
                    }
            }
    }
    // a weapon's reload ring (h2_panels_kit.h ReloadOf): the share of the game's own times, of every weapon that has one; the middle's launcher
    // symbols refill by the same share; its light stands while the weapon keeps firing and goes by a panel's fade once it rests; its slot is there with
    // none to draw, and a shot makes nothing of the box's kept block again
    {
        using namespace h2::panelkit;
        const auto at = [](float refire, float since, int motion = 0) {
            h2::Fact<float> r, s;
            r.Set(refire), s.Set(since);
            return ReloadOf(r, s, motion);
        };
        CHECK(at(4, 1).share == 0.25f && at(4, 1).light == 1 && at(4, 4).share == 1 && at(0.12f, 0.06f).share == 0.5f && at(4, 0).share == 0);
        CHECK(at(0.12f, 0.13f).light == 1 && at(4, 4 + kRingRests + h2::kFadeOut / 2).light > 0.45f && at(4, 4 + kRingRests + h2::kFadeOut / 2).light < 0.55f);
        CHECK(at(4, 5).light == 0 && at(4, 4.2f, 2).light == 0 && at(0, 0).light == 0);
        CHECK(ReloadOf(h2::Fact<float>(), h2::Fact<float>(), 0).light == 0 && ReloadKey(h2::Fact<float>(), h2::Fact<float>(), 0) == 0);
        h2::Model ms = m;
        ms.given.view = 0;
        CHECK(!ms.weapons.guns.empty() && !ms.weapons.launchers.empty());
        for (h2::Gun& g : ms.weapons.guns)
            g.refire.Set(0.25f), g.since.Set(0.05f);
        h2::Frame fr;
        CHECK(fr.Build(ms, in, why));
        const h2::ElementOut* box = fr.Find("weapons");
        CHECK(box && box->shown && box->ok);
        const uint64_t kept = box ? box->keyKept : 0;
        const float w = box ? box->x1 - box->x0 : 0;
        const size_t slots = box ? box->slotsUsed : 0;
        for (const float since : {0.1f, 0.2f, 0.3f, 9.0f, 0.0f})
        {
            for (h2::Gun& g : ms.weapons.guns)
                g.since.Set(since);
            ms.given.t += 0.05;
            CHECK(fr.Build(ms, in, why));
            box = fr.Find("weapons");
            CHECK(box && box->keyKept == kept && box->x1 - box->x0 == w && box->slotsUsed == slots);
        }
    }
    // a dress row: a chevron (lean by the distance from its pivot) is two parts round one outline; the cell count stays
    {
        archdress::Dress d;
        d.name = "test chevrons", d.file = "test";
        archdress::Row r;
        r.meter = 0, r.shapes = {{-0.27f, -1, 0.27f, -1, 0.27f, 0, 0.27f, 1, -0.27f, 1, -0.27f, 0}}, r.lean = -0.95f, r.leanAbs = true, r.gapPx = 0;
        d.rows.push_back(r);
        h2::Frame plain, dressed;
        CHECK(plain.Build(m, in, why));
        h2::FrameIn din = in;
        din.dress = &d;
        CHECK(dressed.Build(m, din, why));
        const h2::ElementOut *p = plain.Find("arch"), *q = dressed.Find("arch");
        CHECK(p && q && p->ok && q->ok && p->meters.size() == q->meters.size());
        if (p && q && !p->meters.empty() && !q->meters.empty())
            CHECK(p->meters[0].n == q->meters[0].n && q->meters[0].n > 0 && p->kept.Count() != q->kept.Count());
        CHECK(dressed.Report().find("arch dress") == std::string::npos); // (no house: no look line)
    }
    // the plate's hysteresis (tests\unit\fixtures\hud2core\low.txt: the shield at 20 %). The plate is the arch's words block: one
    // coming or going sends itself, never the arch (h2_arch.cpp KeysArch). At one moment of the clock: no fall is seen as a hit,
    // which holds it three seconds more (OW 1232 "Keep, when low or hit")
    {
        h2::Model lm;
        CHECK(Fixture("low", lm));
        h2::Frame fr;
        size_t kept = 0;
        auto at = [&](float v, bool& fresh) {
            lm.own.shield.Set(v);
            const bool ok = fr.Build(lm, in, why);
            const h2::ElementOut* a = fr.Find("arch");
            fresh = a && a->freshWords;
            CHECK(ok && a && a->ok && (!kept || (!a->fresh && a->kept.Count() == kept))); // (the arch's own block: never made again)
            kept = a ? a->kept.Count() : 0;
            return a ? a->words.Count() : static_cast<size_t>(0);
        };
        bool fresh = false;
        const size_t on = at(0.20f, fresh);
        CHECK(on > 0 && at(0.27f, fresh) == on && !fresh); // (still low: shown, not made again)
        const size_t off = at(0.31f, fresh);
        CHECK(fresh && off < on);                 // (above 30 %: hidden)
        CHECK(at(0.27f, fresh) == off && !fresh); // (not low again until under 25 %)
        CHECK(at(0.24f, fresh) == on && fresh);
    }
    // the D-pad sub-panel (generalized, OW 4 Dec 18:55): with the pad, a cross of what the bindings put on the D-pad's four
    // directions (the fight fixture's: the supplies); a direction not read: its arm empty, named, the others drawn; none read:
    // the row form, never a guessed direction; a direction bound to another action: its word on that arm; the keys: the row,
    // each supply with its key chip (a key not read: no chip, named), the row's size unchanged
    {
        auto pad = [&](h2::Model& pm, h2::ElementOut& out) {
            h2::Frame fr;
            const h2::ElementOut* e = fr.Build(pm, in, why) ? fr.Find("pad") : nullptr;
            if (e)
                out = *e;
            return e != nullptr && e->shown;
        };
        auto named = [](const h2::ElementOut& e, const char* path) {
            for (const std::string& u : e.unknown)
                if (u == path)
                    return true;
            return false;
        };
        h2::Model pm = m;
        h2::ElementOut cross, one, rows, word, uncarried, keys, keyUnread;
        CHECK(pad(pm, cross));
        pm.input.dpad[2].action.Clear(), pm.input.dpad[2].word.Clear(); // (down not read)
        CHECK(pad(pm, one) && named(one, "input.dpad[2].action") && one.y1 - one.y0 == cross.y1 - cross.y0);
        for (h2::PadSlot& s : pm.input.dpad)
            s.action.Clear(), s.word.Clear();
        CHECK(pad(pm, rows) && rows.y1 - rows.y0 < cross.y1 - cross.y0);
        pm = m;
        pm.input.dpad[1].action.Set(4), pm.input.dpad[1].word.Set(L"Cruise"); // (right: an action with no supply)
        CHECK(pad(pm, word) && word.y1 - word.y0 == cross.y1 - cross.y0 && word.keyKept != cross.keyKept);
        // (the supply that lost its direction keeps its count in the spare row - OW 4 Dec 20:54 "Keep count elsewhere": as
        // many counts as the cross had; that supply not carried: one fewer)
        CHECK(word.slotsUsed == cross.slotsUsed);
        {
            h2::ElementOut lost;
            CHECK(m.input.dpad[1].action.Has() && m.input.dpad[1].action.v == h2::kActMine); // (the fixture's right: mines)
            pm.supplies.mines.SetNone();
            CHECK(pad(pm, lost) && lost.slotsUsed + 3 == word.slotsUsed); // (its count, and the two of its one dropper's reload ring)
        }
        pm = m;
        pm.supplies.cm.SetNone(); // (a supply not carried: its arm empty)
        CHECK(pad(pm, uncarried) && uncarried.y1 - uncarried.y0 == cross.y1 - cross.y0);
        pm = m;
        pm.input.device.Set(h2::kDeviceKeys);
        const wchar_t* const kKeys[4] = {L"F3", L"F4", L"F5", L"F6"};
        for (int i = 0; i < 4; ++i)
            pm.input.slots[i].glyph.SetNone(), pm.input.slots[i].key.Set(kKeys[i]);
        CHECK(pad(pm, keys) && keys.y1 - keys.y0 == rows.y1 - rows.y0 && keys.keyKept != rows.keyKept && keys.unknown.empty());
        h2::ElementOut longKeys;
        for (int i = 0; i < 4; ++i) // (long keys: the row grows - or gives the clear centre way in lines - rather than a chip
                                    // over its picture)
            pm.input.slots[i].key.Set(std::wstring(L"SHIFT+") + kKeys[i]);
        CHECK(pad(pm, longKeys) && (longKeys.x1 - longKeys.x0 > keys.x1 - keys.x0 || longKeys.y1 - longKeys.y0 > keys.y1 - keys.y0));
        pm.input.slots[2].key.Clear(), pm.input.slots[2].glyph.Clear(); // (a key fewer: no more lines than the long keys')
        CHECK(pad(pm, keyUnread) && named(keyUnread, "input.slots[2].glyph") && keyUnread.y1 - keyUnread.y0 <= longKeys.y1 - longKeys.y0 &&
              keyUnread.y1 - keyUnread.y0 >= keys.y1 - keys.y0);
    }
    // THE LAYOUT FILE (h2_elements.h Layout, modules\hud\data\looks\layout.tsv; WP2 step 4): every element placed once, in the
    // file's order, the docked windows after; the D-pad sub-panel on the weapons box (hud2_presets.md 3.2's Corners, OW 1148:
    // its right edge on the box's, PX4's keep between); a frame without a layout refuses; another layout places afresh
    {
        const h2::Layout& lay = ShippedLayout();
        int n = 0;
        const h2::ElementDef* els = h2::Elements(n);
        CHECK(lay.key == "standard" && lay.rows.size() == static_cast<size_t>(n));
        for (int i = 0; i < n; ++i) // (each element once: its id the code's own)
            CHECK(std::count_if(lay.rows.begin(), lay.rows.end(), [&](const h2::Row& r) { return r.id == els[i].id; }) == 1);
        h2::Model lm = m;
        lm.given.house.clear(), lm.given.situation = h2::kSitCalm;
        h2::Frame a, none;
        CHECK(a.Build(lm, in, why));
        h2::FrameIn bare = in;
        bare.layout = nullptr;
        CHECK(!none.Build(lm, bare, why) && why.find("no layout") != std::string::npos);
        const h2::ElementOut *pad = a.Find("pad"), *wpn = a.Find("weapons");
        CHECK(pad && wpn && pad->shown && wpn->shown);
        if (pad && wpn && pad->shown && wpn->shown)
        {
            // (on the box, at least kExtentGap off its outline - the anti-overlap rule, h2_frame.cpp Extent - and close by)
            const float gap = wpn->y0 - pad->y1, g = h2::kExtentGap * a.U();
            printf("  layout: the pad %.1f px over the weapons box (the gap %.1f px)\n", gap, g);
            CHECK(fabsf(pad->x1 - wpn->x1) < 0.01f && pad->y1 < wpn->y0 && gap >= g - 0.01f && gap < 0.02f * lm.given.H);
        }
        // a second look of the file: the pad 40 px higher - read by its key, the frame placed afresh (another stamp), the pad higher
        const float padWas = pad ? pad->y1 : 0; // (`pad` is the frame's own element: the next build moves it)
        const std::string text = ShippedLayoutText();
        h2::Layout up;
        CHECK(h2::ReadLook(text + "look\tup\tstandard\tthe pad higher\nel\tup\tpad\ty\t52.96\n", "up", up, why) && up.stamp != lay.stamp);
        h2::FrameIn upIn = in;
        upIn.layout = &up;
        CHECK(a.Build(lm, upIn, why));
        const h2::ElementOut* padUp = a.Find("pad");
        CHECK(padUp && padUp->shown && padUp->y1 < padWas - 30);
        // refused, each by its line (the file's first look the one changed: a line added at its end)
        const auto refused = [&](const std::string& extra, const char* said) {
            h2::Layout l;
            std::string no;
            const bool ok = !h2::ReadLook(text + extra, "", l, no) && no.find("line ") == 0 && no.find(said) != std::string::npos;
            if (!ok)
                printf("  layout refusal of [%s]: %s\n", extra.c_str(), no.c_str());
            return ok;
        };
        CHECK(refused("el\tstandard\tradar\thome\tscreen\n", "no element radar"));
        CHECK(refused("el\tstandard\tcard\tsize\t3\n", "no field size"));
        CHECK(refused("el\tstandard\tcard\tw\t444\n", "the same line as line"));
        CHECK(refused("el\tstandard\tcard\tx\t40\n", "reads none"));
        CHECK(refused("look\tsteps\tstandard\nel\tsteps\tnn\trows\t8\t2\t4\n", "a step never shows more"));
        CHECK(refused("el\tstandard\twindow0\thome\tscreen\n", "description"));
        CHECK(refused("look\tbig\tstandard\nel\tbig\tcard\tw\t9000\n", "4000"));
        // (the look's keep: one number, the room of every element on another with no y of its own and of the prompts' second place)
        CHECK(refused("set\tstandard\tgap\t3\n", "no setting gap"));
        CHECK(refused("look\tfar\tstandard\nset\tfar\tkeep\t300\n", "200"));
        // (the corners' one room from the edges: one number, in its range; a look without it is refused, never a default)
        CHECK(refused("look\tedgy\tstandard\nset\tedgy\tedge_gap\t-1\n", "edge_gap takes a number, 0 .. 200")); // (h2_lookfile.cpp Refuse)
        {
            std::string own = text;
            const size_t at = own.find("set\tstandard\tedge_gap\t"), end = own.find('\n', at); // (the line, its end of line too)
            CHECK(at != std::string::npos && end != std::string::npos);
            if (at != std::string::npos && end != std::string::npos)
                own.erase(at, end + 1 - at);
            h2::Layout bare;
            std::string why;
            CHECK(!h2::ReadLook(own, "", bare, why) && why.find("no edge_gap") != std::string::npos);
        }
        h2::Layout l;
        std::string no;
        CHECK(h2::ReadLook(text + "look\tnear\tstandard\nset\tnear\tkeep\t4\n", "near", l, no) && l.stamp != lay.stamp);
        CHECK(!h2::ReadLook(text + "look\tlate\tstandard\nel\tlate\tpad\thome\ton\tsense\n", "late", l, no) && no.find("after it") != std::string::npos);
        CHECK(!h2::ReadLook("look\tbare\t-\norder\tbare\tarch\nel\tbare\tarch\thome\tbottom_centre\n", "", l, no) && no.find("leaves out") != std::string::npos);
        CHECK(!h2::ReadLook("look\tbare\t-\nel\tbare\tarch\thome\tbottom_centre\n", "", l, no) && no.find("no order line") != std::string::npos);
    }
}
