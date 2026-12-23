// HUD 2's houses and situations (h2_house.h): the base row, LookFor, and a house's file read (HouseRead).
#include "h2_house.h"
#include "h2_elements.h" // (Hash)

#include "../hud2_state_io.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

namespace h2
{
namespace
{
// the situations' frame ends (holo_panel.cpp kStates); autopilot draws the calm frame
constexpr uint32_t kSitEnds[kSits][2] = {
    {0x1E78FF, 0x4E70FF}, // calm (30,120,255)-(78,112,255)
    {0, 0},               // autopilot: calm's
    {0x28D6FF, 0x2496FF}, // travel (40,214,255)-(36,150,255)
    {0x7860FF, 0xBE54FF}, // scanned (120,96,255)-(190,84,255)
    {0xFF841A, 0xFF5824}, // danger (255,132,26)-(255,88,36)
    {0xE25460, 0xD24A8C}, // combat (226,84,96)-(210,74,140)
    {0xFD3E22, 0xFC3828}, // damage (253,62,34)-(252,56,40)
    {0x46FF78, 0xB0FF54}, // good (70,255,120)-(176,255,84)
    {0, 0},               // news: calm's
};

constexpr LookNum kNums[] = {
    {"bodyDim", &Look::bodyDim},     {"gap", &Look::gap},           {"gapCells", &Look::gapCells},   {"second", &Look::second},
    {"cornerHot", &Look::cornerHot}, {"topLit", &Look::topLit},     {"emitter", &Look::emitter},     {"falloff", &Look::falloff},
    {"under", &Look::under},         {"wordGlow", &Look::wordGlow}, {"stroke", &Look::stroke},       {"strokeMin", &Look::strokeMin},
    {"strokeU", &Look::strokeU},     {"chipFill", &Look::chipFill}, {"chipDim", &Look::chipDim},     {"glyMix", &Look::glyMix},
    {"tabGap", &Look::tabGap},       {"cellBed", &Look::cellBed},   {"cellTop", &Look::cellTop},    {"markHot", &Look::markHot},     {"frameK", &Look::frameK},     {"cellSlant", &Look::cellSlant},
};

// LifeHabit's numbers by name, and what each may be (no width and no time of 0: the writer divides by them)
struct HabitNum
{
    const char* key;
    float LifeHabit::*m;
    float lo, hi;
};
constexpr HabitNum kHabits[] = {
    {"breath", &LifeHabit::breath, 0, 3}, {"swell", &LifeHabit::swell, 0, 3},   {"band", &LifeHabit::band, 0, 3},     {"glint", &LifeHabit::glint, 0, 3},
    {"slide", &LifeHabit::slide, 0, 1.5f}, {"line", &LifeHabit::line, 0, 2},    {"glass", &LifeHabit::glass, 0, 2},   {"wide", &LifeHabit::wide, 2, 400},
    {"every", &LifeHabit::every, 1, 60},  {"way", &LifeHabit::way, -180, 180},  {"steps", &LifeHabit::steps, 0, 60},  {"rest", &LifeHabit::rest, 0, 0.9f},
    {"apart", &LifeHabit::apart, 0, 1},   {"deep", &LifeHabit::deep, 0, 1},     {"deepS", &LifeHabit::deepS, 1, 60},  {"blink", &LifeHabit::blink, 0, 1},
    {"blinkS", &LifeHabit::blinkS, 1, 60},
};
static_assert(sizeof kHabits / sizeof kHabits[0] == sizeof(LifeHabit) / sizeof(float), "h2::LifeHabit: every member has its name here");

// ---- the file's reader (arch_dress_read.h's strict manner: hud2state's JSON)
using hud2state::Json;
bool Num(const Json& j, const std::string& k, float lo, float hi, float& out, std::string& why)
{
    if (j.kind != Json::Number)
        return why = "\"" + k + "\": not a number", false;
    char* end = nullptr;
    const double v = strtod(j.text.c_str(), &end);
    if (!end || *end || !std::isfinite(v) || v < lo || v > hi)
        return why = "\"" + k + "\": " + j.text + " not in " + std::to_string(lo) + " .. " + std::to_string(hi), false;
    out = static_cast<float>(v);
    return true;
}
bool Int(const Json& j, const std::string& k, int lo, int hi, int& out, std::string& why)
{
    float f = 0;
    if (!Num(j, k, static_cast<float>(lo), static_cast<float>(hi), f, why))
        return false;
    if (f != floorf(f))
        return why = "\"" + k + "\": not a whole number", false;
    out = static_cast<int>(f);
    return true;
}
bool Flag(const Json& j, const std::string& k, int& out, std::string& why)
{
    if (j.kind != Json::Bool)
        return why = "\"" + k + "\": not true / false", false;
    out = j.text == "true" ? 1 : 0;
    return true;
}
bool Str(const Json& j, const std::string& k, std::string& out, std::string& why)
{
    if (j.kind != Json::String)
        return why = "\"" + k + "\": not a string", false;
    out = j.text;
    return true;
}
bool Rgb(const Json& j, const std::string& k, uint32_t& out, std::string& why)
{
    if (j.kind != Json::Array || j.items.size() != 3)
        return why = "\"" + k + "\": not [r, g, b]", false;
    uint32_t c = 0;
    for (const Json& i : j.items)
    {
        int v = 0;
        if (!Int(i, k, 0, 255, v, why))
            return false;
        c = c << 8 | static_cast<uint32_t>(v);
    }
    if (!c)
        return why = "\"" + k + "\": black is the base's (0): not a colour here", false;
    out = c;
    return true;
}
bool Ends(const Json& j, const std::string& k, uint32_t& a, uint32_t& b, std::string& why)
{
    if (j.kind != Json::Array || j.items.size() != 2)
        return why = "\"" + k + "\": not [[r, g, b], [r, g, b]]", false;
    return Rgb(j.items[0], k, a, why) && Rgb(j.items[1], k, b, why);
}
int FamByName(const std::string& s)
{
    for (int f = 0; f < kFams; ++f)
        if (s == kFamNames[f])
            return f;
    return -1;
}
bool ReadCorner(const Json& j, const std::string& k, Corner& c, std::string& why)
{
    c = Corner();
    if (j.kind == Json::String && j.text == "square")
        return true;
    if (j.kind != Json::Array || j.items.empty() || j.items[0].kind != Json::String)
        return why = "\"" + k + "\": a corner is \"square\" or [\"cut\" | \"round\" | \"step\" | \"spur\", numbers..]", false;
    const std::string& t = j.items[0].text;
    const size_t want = t == "cut" ? 3 : t == "round" || t == "step" ? 2 : t == "spur" ? 5 : 0;
    if (!want)
        return why = "\"" + k + "\": no corner kind \"" + t + "\"", false;
    if (j.items.size() != want)
        return why = "\"" + k + "\": \"" + t + "\" takes " + std::to_string(want - 1) + " numbers", false;
    c.kind = t == "cut" ? kCornerCut : t == "round" ? kCornerRound : t == "step" ? kCornerStep : kCornerSpur;
    float* f[4] = {&c.dx, &c.dy, &c.ox, &c.oy};
    for (size_t i = 1; i < want; ++i)
        if (!Num(j.items[i], k, 0, 200, *f[i - 1], why))
            return false;
    return true;
}
bool ReadCorners(const Json& j, const std::string& k, Corner* c, std::string& why)
{
    if (j.kind != Json::Array || j.items.size() != 4)
        return why = "\"" + k + "\": four corners (top-left, top-right, bottom-right, bottom-left)", false;
    for (int i = 0; i < 4; ++i)
        if (!ReadCorner(j.items[i], k, c[i], why))
            return false;
    return true;
}
bool ReadCurve(const Json& j, const std::string& k, bool bottom, int& kind, float& amp, float& pw, int& n, std::string& why)
{
    if (j.kind != Json::Object)
        return why = "\"" + k + "\": not an object", false;
    for (const auto& e : j.members)
    {
        const std::string& m = e.first;
        bool ok = true;
        if (!m.empty() && m[0] == '_')
            continue;
        if (m == "curve")
        {
            const std::string& t = e.second.text;
            constexpr std::pair<const char*, int> kTop[] = {{"arch", kCurveArch}, {"rise", kCurveRise}, {"eaves", kCurveEaves}, {"crown", kCurveCrown}};
            kind = bottom && t == "belly" ? kCurveBelly : -1;
            for (const auto& c : kTop)
                kind = !bottom && t == c.first ? c.second : kind;
            if (kind < 0 || e.second.kind != Json::String)
                return why = "\"" + k + ".curve\": " + (bottom ? "\"belly\"" : "\"arch\", \"rise\", \"eaves\" or \"crown\""), false;
        }
        else if (m == "amp")
            ok = Num(e.second, k + ".amp", 0, 100, amp, why);
        else if (m == "pow")
            ok = Num(e.second, k + ".pow", 0.1f, 8, pw, why);
        else if (m == "n")
            ok = Int(e.second, k + ".n", 0, 64, n, why);
        else
            return why = "\"" + k + "\": no member \"" + m + "\"", false;
        if (!ok)
            return false;
    }
    return true;
}
bool ReadOutline(const Json& j, const std::string& k, OutlineForm& f, std::string& why)
{
    f = OutlineForm();
    if (j.kind != Json::Object)
        return why = "\"" + k + "\": not an object", false;
    bool corners = false;
    for (const auto& e : j.members)
    {
        const std::string& m = e.first;
        const Json& v = e.second;
        bool ok = true;
        if (!m.empty() && m[0] == '_')
            continue;
        if (m == "corners")
            ok = ReadCorners(v, k + ".corners", f.c, why), corners = true;
        else if (m == "small")
            ok = ReadCorners(v, k + ".small", f.smallC, why);
        else if (m == "smallH")
            ok = Num(v, k + ".smallH", 0, 400, f.smallH, why);
        else if (m == "top")
            ok = ReadCurve(v, k + ".top", false, f.topCurve, f.topAmp, f.topPow, f.topN, why);
        else if (m == "bottom")
            ok = ReadCurve(v, k + ".bottom", true, f.botCurve, f.botAmp, f.botPow, f.botN, why);
        else if (m == "tab")
            ok = v.kind == Json::Array && (v.items.size() == 2 || v.items.size() == 3)
                     ? Num(v.items[0], k + ".tab", 0, 0.5f, f.tabHalf, why) && Num(v.items[1], k + ".tab", 0, 50, f.tabRise, why) &&
                           (v.items.size() < 3 || Num(v.items[2], k + ".tab", 0, 1, f.tabAt, why))
                     : (why = "\"" + k + ".tab\": [half share, rise (, its middle's share of the width)]", false);
        else if (m == "side")
            ok = v.kind == Json::Array && v.items.size() == 2 ? Num(v.items[0], k + ".side", 0, 50, f.sideOut, why) && Num(v.items[1], k + ".side", 0, 200, f.sideHalf, why)
                                                                 : (why = "\"" + k + ".side\": [out, half]", false);
        else if (m == "roundN")
            ok = Int(v, k + ".roundN", 1, 16, f.roundN, why);
        else
            return why = "\"" + k + "\": no member \"" + m + "\"", false;
        if (!ok)
            return false;
    }
    if (!corners)
        return why = "\"" + k + "\": no \"corners\"", false;
    return true;
}
bool ReadAxis(const Json& j, const std::string& k, int& a, float& f, float& uu, float& p, std::string& why)
{
    if (j.kind != Json::Array || j.items.size() < 3 || j.items.size() > 4)
        return why = "\"" + k + "\": [anchor 0 | 1 | 2, share, u (, then u)]", false;
    p = 0;
    return Int(j.items[0], k, 0, 2, a, why) && Num(j.items[1], k, -4, 4, f, why) && Num(j.items[2], k, -400, 400, uu, why) &&
           (j.items.size() < 4 || Num(j.items[3], k, -400, 400, p, why));
}
bool ReadOrn(const Json& j, const std::string& k, Orn& o, std::string& why)
{
    o = Orn();
    o.fam = kFamTrim;
    if (j.kind != Json::Object)
        return why = "\"" + k + "\": not an object", false;
    for (const auto& e : j.members)
    {
        const std::string& m = e.first;
        const Json& v = e.second;
        const std::string km = k + "." + m;
        bool ok = true;
        if (!m.empty() && m[0] == '_')
            continue;
        if (m == "kind")
        {
            static constexpr const char* kinds[] = {"", "line", "ring", "fill", "circle", "disc", "rail", "lens"};
            o.kind = kOrnOff;
            for (int i = 1; i < 8 && v.kind == Json::String; ++i)
                if (v.text == kinds[i])
                    o.kind = i;
            if (o.kind == kOrnOff)
                return why = "\"" + km + "\": line, ring, fill, circle, disc, rail or lens", false;
        }
        else if (m == "fam")
        {
            o.fam = v.kind == Json::String ? FamByName(v.text) : -1;
            if (o.fam < 0)
                return why = "\"" + km + "\": not a family's name (frame, trim, calm, ...)", false;
        }
        else if (m == "w")
            ok = Num(v, km, 0.1f, 40, o.w, why);
        else if (m == "v")
            ok = Num(v, km, 0, 2, o.v, why);
        else if (m == "r")
            ok = Num(v, km, 0, 200, o.r, why);
        else if (m == "pow")
            ok = Num(v, km, 0.1f, 8, o.pow, why);
        else if (m == "seg")
            ok = Int(v, km, 1, 64, o.seg, why); // (a circle draws 3 at least, a lens 2, a rail's corners 1)
        else if (m == "minH")
            ok = Num(v, km, 0, 400, o.minH, why);
        else if (m == "minW")
            ok = Num(v, km, 0, 1000, o.minW, why);
        else if (m == "both")
            ok = Flag(v, km, o.both, why);
        else if (m == "sits")
        {
            if (v.kind != Json::Array)
                return why = "\"" + km + "\": a list of situations' names", false;
            for (const Json& s : v.items)
            {
                const int n = s.kind == Json::String ? SitByName(s.text) : -1;
                if (n < 0)
                    return why = "\"" + km + "\": no situation \"" + s.text + "\"", false;
                o.sits |= 1 << n;
            }
        }
        else if (m == "rep")
            ok = Int(v, km, 0, 64, o.rep, why);
        else if (m == "repEvery")
            ok = Num(v, km, 0, 1000, o.repEvery, why);
        else if (m == "repSub")
            ok = Num(v, km, -1000, 1000, o.repSub, why);
        else if (m == "repMin")
            ok = Int(v, km, 0, 64, o.repMin, why);
        else if (m == "repPlus")
            ok = Int(v, km, -8, 8, o.repPlus, why);
        else if (m == "repFloor")
        {
            int fl = 0;
            ok = Flag(v, km, fl, why);
            o.repRound = fl ? 0 : 1;
        }
        else if (m == "spread")
            ok = Flag(v, km, o.spread, why);
        else if (m == "repDx")
            ok = Num(v, km, -400, 400, o.repDx, why);
        else if (m == "repDy")
            ok = Num(v, km, -400, 400, o.repDy, why);
        else if (m == "repDf")
            ok = Num(v, km, -1, 1, o.repDf, why);
        else if (m == "repDfy")
            ok = Num(v, km, -1, 1, o.repDfy, why);
        else if (m == "repDv")
            ok = Num(v, km, -1, 1, o.repDv, why);
        else if (m == "pts")
        {
            if (v.kind != Json::Array || v.items.empty() || v.items.size() > static_cast<size_t>(Orn::kPts))
                return why = "\"" + km + "\": 1 to " + std::to_string(Orn::kPts) + " points", false;
            o.n = static_cast<int>(v.items.size());
            for (size_t i = 0; i < v.items.size(); ++i)
            {
                const Json& pj = v.items[i];
                OrnPt& q = o.p[i];
                if (pj.kind != Json::Object)
                    return why = "\"" + km + "\": a point is { \"x\": [..], \"y\": [..] }", false;
                bool hasX = false, hasY = false;
                for (const auto& pe : pj.members)
                {
                    if (pe.first == "x")
                        ok = ReadAxis(pe.second, km + ".x", q.ax, q.fx, q.ux, q.px, why), hasX = true;
                    else if (pe.first == "y")
                        ok = ReadAxis(pe.second, km + ".y", q.ay, q.fy, q.uy, q.py, why), hasY = true;
                    else if (pe.first == "curve")
                    {
                        q.curve = pe.second.kind == Json::String ? (pe.second.text == "top" ? 1 : pe.second.text == "bottom" ? 2 : -1) : -1;
                        if (q.curve < 0)
                            return why = "\"" + km + ".curve\": \"top\" or \"bottom\"", false;
                    }
                    else if (pe.first.empty() || pe.first[0] != '_')
                        return why = "\"" + km + "\": no member \"" + pe.first + "\"", false;
                    if (!ok)
                        return false;
                }
                if (!hasX || !hasY)
                    return why = "\"" + km + "\": a point needs \"x\" and \"y\"", false;
            }
        }
        else
            return why = "\"" + k + "\": no member \"" + m + "\"", false;
        if (!ok)
            return false;
    }
    if (o.kind == kOrnOff)
        return why = "\"" + k + "\": no \"kind\"", false;
    const int need = o.kind == kOrnLine || o.kind == kOrnLens ? 2 : o.kind == kOrnRing || o.kind == kOrnFill ? 3 : o.kind == kOrnRail ? 0 : 1;
    if (o.n < need)
        return why = "\"" + k + "\": " + std::to_string(need) + " points at least for its kind", false;
    return true;
}
// one member of a version of the panel (its "panel", its "ornaments", their "reach"); `at` what stands before its name
bool ReadForm(const Json& v, const std::string& k, const std::string& at, PanelForm& f, bool& panel, std::string& why)
{
    if (k == "panel")
        return panel = true, ReadOutline(v, at + k, f.panel, why);
    if (k == "reach")
    {
        if (v.kind != Json::Array || v.items.size() != 4)
            return why = "\"" + at + "reach\": [left, top, right, bottom]", false;
        bool ok = true;
        for (int i = 0; i < 4 && ok; ++i)
            ok = Num(v.items[i], at + k, 0, 200, f.reach[i], why);
        return ok;
    }
    if (k != "ornaments")
        return why = "no member \"" + at + k + "\"", false;
    if (v.kind != Json::Array || v.items.size() > static_cast<size_t>(PanelForm::kOrns))
        return why = "\"" + at + "ornaments\": a list of at most " + std::to_string(PanelForm::kOrns), false;
    f.orns = static_cast<int>(v.items.size());
    bool ok = true;
    for (size_t i = 0; i < v.items.size() && ok; ++i)
        ok = ReadOrn(v.items[i], at + "ornaments[" + std::to_string(i) + "]", f.orn[i], why);
    return ok;
}
} // namespace

const char* SitName(int s)
{
    static constexpr const char* k[kSits] = {"calm", "autopilot", "travel", "scanned", "danger", "combat", "damage", "good", "news"};
    return s >= 0 && s < kSits ? k[s] : "?";
}
const uint32_t* SitEnds(int s) { return kSitEnds[s >= 0 && s < kSits && kSitEnds[s][0] ? s : kSitCalm]; }

int SitByName(const std::string& name)
{
    for (int s = 0; s < kSits; ++s)
        if (name == SitName(s))
            return s;
    return -1;
}

const LookNum* LookNums(int& n)
{
    n = static_cast<int>(sizeof kNums / sizeof kNums[0]);
    return kNums;
}

const HouseRow& BaseRow()
{
    static const HouseRow k = [] {
        HouseRow r;
        r.name = "the base (PX4)", r.drawn = "look.base";
        return r;
    }();
    return k;
}

const HouseRow* HouseById(const HouseSet* set, const std::string& id)
{
    if (id.empty())
        return &BaseRow();
    if (set)
        for (const HouseRow& r : set->rows)
            if (id == r.id)
                return &r;
    return nullptr;
}

const LifeHabit& HabitFor(const HouseSet* set, const std::string& house)
{
    const HouseRow* r = HouseById(set, house);
    return (r ? *r : BaseRow()).life;
}

Look LookFor(const Look& base, const HouseSet* set, const std::string& house, int situation, std::string* said)
{
    Look k = base;
    const HouseRow* r = HouseById(set, house);
    if (!r)
    {
        if (said)
            *said = "house '" + house + "' has no row (" + (set ? "no such house file read" : "no houses handed in") + "): the base look drawn";
        r = &BaseRow();
    }
    for (const auto& n : r->nums)
        k.*(kNums[n.first].m) = n.second;
    for (const auto& f : r->fams)
        k.fam[f.first][0] = f.second.first, k.fam[f.first][1] = f.second.second;
    for (const auto& c : r->cols)
        (c.first == 0 ? k.white : c.first == 1 ? k.tint : c.first == 2 ? k.dark : k.sep) = c.second;
    if (!r->type.empty())
        strncpy_s(k.type, r->type.c_str(), _TRUNCATE);
    if (r->formSet)
        k.form = &r->form;
    const int s = situation >= 0 && situation < kSits ? situation : kSitCalm;
    k.sit = s;
    // the calm: the house's own, else the base's; the frame: the situation's (the house's own ends, else the base's),
    // autopilot and news the calm
    const uint32_t* calm = r->sit[kSitCalm][0] ? r->sit[kSitCalm] : base.fam[kFamFrame];
    k.fam[kFamCalm][0] = calm[0], k.fam[kFamCalm][1] = calm[1];
    const uint32_t* f = r->sit[s][0] ? r->sit[s] : kSitEnds[s][0] && s != kSitCalm ? kSitEnds[s] : calm;
    k.fam[kFamFrame][0] = f[0], k.fam[kFamFrame][1] = f[1];
    return k;
}

bool HouseRead(const std::string& text, HouseRow& out, std::string& why)
{
    out = HouseRow();
    Json root;
    hud2state::JsonParser p{text};
    const bool read = p.Value(root);
    while (p.at < text.size() && strchr(" \t\r\n", text[p.at]))
        ++p.at;
    if (!read || root.kind != Json::Object || p.at != text.size())
        return why = "not one JSON object" + (p.err.empty() ? std::string() : ": " + p.err), false;
    bool panel = false, chip = false, generic = false;
    for (const auto& e : root.members)
    {
        const std::string& k = e.first;
        const Json& v = e.second;
        bool ok = true;
        if (!k.empty() && k[0] == '_')
            continue;
        if (k == "id")
            ok = Str(v, k, out.id, why);
        else if (k == "name")
            ok = Str(v, k, out.name, why);
        else if (k == "game_name")
            ok = Str(v, k, out.gameName, why);
        else if (k == "dress")
            ok = Str(v, k, out.dress, why);
        else if (k == "drawn")
            ok = Str(v, k, out.drawn, why);
        else if (k == "type")
            ok = Str(v, k, out.type, why) && (out.type.size() < sizeof(Look::type) || (why = "\"type\": a key of at most 7 letters", false));
        else if (k == "look")
        {
            if (v.kind != Json::Object)
                return why = "\"look\": not an object", false;
            for (const auto& n : v.members)
            {
                if ((!n.first.empty() && n.first[0] == '_') || n.first == "cellFlare") // (gone: h2_paint.h kGlow)
                    continue;
                int i = 0;
                while (i < static_cast<int>(sizeof kNums / sizeof kNums[0]) && n.first != kNums[i].key)
                    ++i;
                if (i == static_cast<int>(sizeof kNums / sizeof kNums[0]))
                    return why = "\"look\": no number \"" + n.first + "\" (h2_house.cpp kNums)", false;
                float f = 0;
                if (!Num(n.second, "look." + n.first, -100, 100, f, why))
                    return false;
                out.nums.push_back({i, f});
            }
        }
        else if (k == "life")
        {
            if (v.kind != Json::Object)
                return why = "\"life\": not an object", false;
            for (const auto& n : v.members)
            {
                if (!n.first.empty() && n.first[0] == '_')
                    continue;
                const HabitNum* h = nullptr;
                for (const HabitNum& q : kHabits)
                    h = n.first == q.key ? &q : h;
                if (!h)
                    return why = "\"life\": no number \"" + n.first + "\" (h2_house.h LifeHabit)", false;
                if (!Num(n.second, "life." + n.first, h->lo, h->hi, out.life.*(h->m), why))
                    return false;
            }
        }
        else if (k == "fams")
        {
            if (v.kind != Json::Object)
                return why = "\"fams\": not an object", false;
            for (const auto& n : v.members)
            {
                if (!n.first.empty() && n.first[0] == '_')
                    continue;
                const int f = FamByName(n.first);
                uint32_t a = 0, b = 0;
                if (f < 0 || f == kFamFrame || f == kFamCalm)
                    return why = "\"fams\": \"" + n.first + "\" is not a family a house sets (the frame and calm: \"situations\")", false;
                if (!Ends(n.second, "fams." + n.first, a, b, why))
                    return false;
                out.fams.push_back({f, {a, b}});
            }
        }
        else if (k == "colours")
        {
            if (v.kind != Json::Object)
                return why = "\"colours\": not an object", false;
            for (const auto& n : v.members)
            {
                if (!n.first.empty() && n.first[0] == '_')
                    continue;
                const int c = n.first == "white" ? 0 : n.first == "tint" ? 1 : n.first == "dark" ? 2 : n.first == "sep" ? 3 : -1;
                uint32_t rgb = 0;
                if (c < 0)
                    return why = "\"colours\": no colour \"" + n.first + "\" (white, tint, dark, sep)", false;
                if (!Rgb(n.second, "colours." + n.first, rgb, why))
                    return false;
                out.cols.push_back({c, rgb});
            }
        }
        else if (k == "situations")
        {
            if (v.kind != Json::Object)
                return why = "\"situations\": not an object", false;
            for (const auto& n : v.members)
            {
                if (!n.first.empty() && n.first[0] == '_')
                    continue;
                const int s = SitByName(n.first);
                if (s < 0)
                    return why = "\"situations\": no situation \"" + n.first + "\"", false;
                if (!Ends(n.second, "situations." + n.first, out.sit[s][0], out.sit[s][1], why))
                    return false;
            }
        }
        else if (k == "chip")
            ok = ReadOutline(v, k, out.form.chip, why), chip = true;
        else if (k == "generic")
        {
            if (v.kind != Json::Object)
                return why = "\"generic\": not an object", false;
            for (const auto& n : v.members)
                if ((n.first.empty() || n.first[0] != '_') && !ReadForm(n.second, n.first, "generic.", out.form.generic, generic, why))
                    return false;
            if (!generic)
                return why = "\"generic\": no \"panel\"", false;
        }
        else
            ok = ReadForm(v, k, "", out.form.left, panel, why);
        if (!ok)
            return false;
    }
    if (out.id.empty())
        return why = "no \"id\" (the base is not a file)", false;
    if (panel != chip)
        return why = "\"panel\" and \"chip\" go together (a house's form is both outlines)", false;
    out.formSet = panel;
    if (!out.formSet)
        return !generic && !out.form.left.orns ? true : (why = "\"ornaments\" and \"generic\" need the house's \"panel\"", false);
    // (the version worn away from the screen's edges is the same on both sides, or the file is refused)
    std::string part;
    if (!generic)
        out.form.generic = out.form.left;
    if (!Symmetric(out.form.generic, part))
        return why = (generic ? "\"generic\": " + part + " is" : "no \"generic\", and " + part + " is") + std::string(" not the same on both sides"), false;
    out.form.key = Hash().Bytes(&out.form.left, sizeof out.form.left).Bytes(&out.form.generic, sizeof out.form.generic).h;
    return true;
}

bool HouseAdd(const std::string& name, const std::string& text, HouseSet& set, std::string& said)
{
    HouseRow r;
    std::string why;
    if (!HouseRead(text, r, why))
        return said += "houses: " + name + ": " + why + " (left out)\n", false;
    if (HouseById(&set, r.id))
        return said += "houses: " + name + ": a second file of house " + r.id + " (left out)\n", false;
    r.file = name;
    set.rows.push_back(std::move(r));
    return true;
}
} // namespace h2
