// How a part that takes damage looks (h2_damage.h). Cost: its picture is cut once into strips and columns, each a slot that only
// moves and dims; its lines are a few thin quads; a hit's colour copies are its letters twice, made when it is hit.
#include "h2_damage.h"

#include "h2_kinds.h"
#include "h2_lookfile.h"

#include <algorithm>
#include <cmath>

namespace h2
{
namespace lf = lookfile;
namespace
{
// (its own families' ends: lines, strips or columns more than these are no picture of one; how far a strip tears, u)
constexpr float kMany = 24, kFar = 200;
constexpr int kStrips = 5, kUpper = 1, kLower = 3; // (its strips from its top to its foot; the two thin ones)
constexpr lf::Field<DamageLook> kSets[] = {
    lf::Number<&DamageLook::hurt>("hurt", "", 0, 1),
    lf::Number<&DamageLook::failing>("failing", "", 0, 1),
    lf::Number<&DamageLook::dying>("dying", "", 0, 1),
    lf::Number<&DamageLook::lines1>("lines1", "", 0, kMany),
    lf::Number<&DamageLook::lines2>("lines2", "", 0, kMany),
    lf::Number<&DamageLook::missing>("missing", "", 0, 1),
    lf::Above<&DamageLook::every>("every", "u", 0, lf::kThick),
    lf::Number<&DamageLook::weak>("weak", "", 0, 1),
    lf::Number<&DamageLook::weaker>("weaker", "", 0, 1),
    lf::Number<&DamageLook::shift1>("shift1", "u", -kFar, kFar),
    lf::Number<&DamageLook::shift2>("shift2", "u", -kFar, kFar),
    lf::Number<&DamageLook::shift3>("shift3", "u", -kFar, kFar),
    lf::Number<&DamageLook::shift4>("shift4", "u", -kFar, kFar),
    lf::Number<&DamageLook::second>("second", "", 0, 1),
    lf::Number<&DamageLook::adrift>("adrift", "u", 0, kFar),
    lf::Number<&DamageLook::light1>("light1", "", 0.3f, 1),
    lf::Number<&DamageLook::light2>("light2", "", 0.3f, 1),
    lf::Number<&DamageLook::light3>("light3", "", 0.3f, 1),
    lf::Number<&DamageLook::light4>("light4", "", 0.3f, 1),
    lf::Number<&DamageLook::lettersFrom>("letters_from", "px", 0, lf::kSize),
    lf::Number<&DamageLook::lettersTo>("letters_to", "px", 0, lf::kSize),
    lf::Number<&DamageLook::least>("least", "", 0, 1),
    lf::Number<&DamageLook::thin>("thin", "", 0.05f, 0.3f),
    lf::Number<&DamageLook::inset>("inset", "", 0.05f, 0.33f),
    lf::Number<&DamageLook::columns>("columns", "", 2, kMany),
    lf::Number<&DamageLook::hitLeast>("hit_least", "", 0, 1),
    lf::Above<&DamageLook::hitS>("hit_s", "s", 0, lf::kEaseS),
    lf::Number<&DamageLook::tear>("tear", "u", 0, kFar),
    lf::Number<&DamageLook::rollHz>("roll_hz", "Hz", 1, 60), // (strips jump, nothing flashes: their light stays)
    lf::Number<&DamageLook::tornLight>("torn_light", "", 0, 1),
    lf::Number<&DamageLook::copiesTo>("copies_to", "", 0, 1),
    lf::Number<&DamageLook::copyOff>("copy_off", "u", 0, kFar),
    lf::Number<&DamageLook::copy>("copy", "", 0, 1),
    lf::Number<&DamageLook::scanFrom>("scan_from", "", 0, 0.95f),
    lf::Number<&DamageLook::bar>("bar", "u", 0, lf::kThick),
    lf::Number<&DamageLook::barLight>("bar_light", "", 0, 1),
    lf::Number<&DamageLook::strength>("strength", "", 0, 2),
    lf::Above<&DamageLook::burstS>("burst_s", "s", 0, lf::kEaseS),
    lf::Number<&DamageLook::calm>("calm", "", 0.01f, 1),
    lf::Above<&DamageLook::settleS>("settle_s", "s", 0, lf::kHoldS),
    lf::Above<&DamageLook::nowS>("now_s", "s", 0, lf::kHoldS),
    lf::Number<&DamageLook::nowFor>("now_for", "s", 0, lf::kEaseS),
    lf::Number<&DamageLook::now>("now", "u", 0, kFar),
    lf::Number<&DamageLook::jitter>("jitter", "u", 0, kFar),
    lf::Number<&DamageLook::jump>("jump", "u", 0, kFar),
    lf::Number<&DamageLook::jitterHz>("jitter_hz", "Hz", 1, 60),
    lf::Above<&DamageLook::tearS>("tear_s", "s", 0, lf::kEaseS),
    lf::Above<&DamageLook::squeezeS>("squeeze_s", "s", 0, lf::kEaseS),
    lf::Number<&DamageLook::whiteS>("white_s", "s", 0, lf::kEaseS),
    lf::Above<&DamageLook::coolS>("cool_s", "s", 0, lf::kEaseS),
    lf::Number<&DamageLook::lossTear>("loss_tear", "u", 0, kFar),
    lf::Above<&DamageLook::line>("line", "u", 0, lf::kThick),
    lf::Number<&DamageLook::over>("over", "u", 0, lf::kThick),
    lf::Number<&DamageLook::name>("name", "", 0.3f, 1),
    lf::Number<&DamageLook::picture>("picture", "", 0.3f, 1),
    lf::Number<&DamageLook::count>("count", "", 0.3f, 1),
    lf::Above<&DamageLook::fadeS>("fade_s", "s", 0, lf::kEaseS),
    lf::Number<&DamageLook::cells>("cells", "", 1, lf::kCells),
    lf::Word<&DamageLook::fam>("fam", kFamNames),
    lf::Word<&DamageLook::low>("low", kFamNames),
    lf::Above<&DamageLook::thick>("thick", "u", 0, lf::kThick),
    lf::Number<&DamageLook::off>("off", "u", 0, lf::kThick),
};
bool ReadSet(DamageLook& k, const lf::Cells& c, std::string& why) { return lf::Set(kSets, k, c, 2, why); }
constexpr lf::Row<DamageLook> kLookRows[] = {{"set", "set key name value", 4, 4, 3, ReadSet}};

constexpr uint32_t kHot = 0xFFEDF5, kScan = 0xFFD9EB;      // the white line; the bar
constexpr uint32_t kCopy[2] = {0xFF1F33, 0x1AD9FF};        // the colour copies: the one before it, the one after
constexpr int kCopyBands = 2;                             // (what the copies are cut into: coarser than the strips)

float Smooth(float v)
{
    v = v < 0 ? 0 : v > 1 ? 1 : v == v ? v : 0;
    return v * v * (3 - 2 * v);
}
// a part's own dice: the same numbers for the same part at the same moment, every time they are asked
struct Dice
{
    uint32_t s;
    uint32_t Next()
    {
        s += 0x9E3779B9u;
        uint32_t x = s;
        x = (x ^ x >> 16) * 0x85EBCA6Bu, x = (x ^ x >> 13) * 0xC2B2AE35u;
        return x ^ x >> 16;
    }
    float In(float a, float b) { return a + (b - a) * (static_cast<float>(Next() >> 8) / 16777216.0f); }
    float Bell() { return 2 * (In(0, 1) + In(0, 1) + In(0, 1) - 1.5f); } // (about a normal one, never past 3)
};
Dice DiceOf(uint32_t id, uint32_t what, uint32_t when) { return {id * 2654435761u + what * 40503u + when * 2246822519u}; }

// ---- cutting a picture (a triangle list) across at y0 and y1: its place in the atlas and its colour carried to the new corners
V Between(const V& a, const V& b, float t)
{
    V v = a;
    v.x += (b.x - a.x) * t, v.y += (b.y - a.y) * t, v.u += (b.u - a.u) * t, v.v += (b.v - a.v) * t;
    v.col = 0;
    for (int s = 0; s < 32; s += 8)
    {
        const float x = static_cast<float>((a.col >> s) & 0xFF), y = static_cast<float>((b.col >> s) & 0xFF);
        v.col |= static_cast<uint32_t>(x + (y - x) * t + 0.5f) << s;
    }
    return v;
}
// a glyph or a picture: Painter::Quad's six, its top and its foot level
bool Upright(const V* t)
{
    return t[0].x == t[3].x && t[0].y == t[3].y && t[2].x == t[4].x && t[2].y == t[4].y && t[0].y == t[1].y && t[2].y == t[5].y && t[2].y > t[0].y;
}
void CutQuad(const V* t, float y0, float y1, std::vector<V>& out)
{
    const float top = t[0].y, tall = t[2].y - top, a = std::max(0.0f, (y0 - top) / tall), b = std::min(1.0f, (y1 - top) / tall);
    if (!(b > a))
        return;
    const V q[4] = {Between(t[0], t[5], a), Between(t[1], t[2], a), Between(t[1], t[2], b), Between(t[0], t[5], b)};
    for (const int i : {0, 1, 2, 0, 2, 3})
        out.push_back(q[i]);
}
void CutTriangle(const V* t, float y0, float y1, std::vector<V>& out)
{
    V a[8], b[8];
    int n = 3;
    for (int i = 0; i < 3; ++i)
        a[i] = t[i];
    for (int side = 0; side < 2 && n > 2; ++side)
    {
        auto in = [&](const V& v) { return side ? y1 - v.y : v.y - y0; };
        int m = 0;
        for (int i = 0; i < n; ++i)
        {
            const V &v = a[i], &w = a[(i + 1) % n];
            const float dv = in(v), dw = in(w);
            if (dv >= 0)
                b[m++] = v;
            if ((dv > 0 && dw < 0) || (dv < 0 && dw > 0))
                b[m++] = Between(v, w, dv / (dv - dw));
        }
        n = m;
        std::copy(b, b + m, a);
    }
    for (int i = 1; i + 1 < n; ++i)
        out.push_back(a[0]), out.push_back(a[i]), out.push_back(a[i + 1]);
}
// the piece of `v` from `at` between y0 and y1; returns how many vertices it was (a quad's, or a triangle's)
size_t CutAt(const std::vector<V>& v, size_t at, float y0, float y1, std::vector<V>& out)
{
    const bool quad = at + 6 <= v.size() && Upright(&v[at]);
    quad ? CutQuad(&v[at], y0, y1, out) : CutTriangle(&v[at], y0, y1, out);
    return quad ? 6 : 3;
}
size_t StepAt(const std::vector<V>& v, size_t at) { return at + 6 <= v.size() && Upright(&v[at]) ? 6 : 3; }
float MiddleAt(const std::vector<V>& v, size_t at, size_t n)
{
    float lo = v[at].x, hi = lo;
    for (size_t i = at; i < at + n; ++i)
        lo = std::min(lo, v[i].x), hi = std::max(hi, v[i].x);
    return (lo + hi) / 2;
}

void Box(Painter& p, std::vector<V>& o, float x0, float y0, float x1, float y1, uint32_t argb)
{
    const float wu = p.AtlasOf().WhiteU(), wv = p.AtlasOf().WhiteV();
    const V q[4] = {{x0, y0, 0, 1, argb, wu, wv}, {x1, y0, 0, 1, argb, wu, wv}, {x1, y1, 0, 1, argb, wu, wv}, {x0, y1, 0, 1, argb, wu, wv}};
    for (const int i : {0, 1, 2, 0, 2, 3})
        o.push_back(q[i]);
}

// ---- its moment
constexpr int kStageLost = kDamageLost;
struct Now
{
    int stage = kDamageNone, was = kDamageNone; // its stage, and the one its new form comes from
    float unrest = 0, now = 0;                  // how restless it is after a hit; a tear now and then, how strong
    float hit = -1, loss = -1;                  // how far a hit is shown (0..1), s into its loss
    float fade = 1;                             // a reduced motion's: how far the new form has come up
    uint32_t tick = 0, roll = 0;                // the unrest's beat, the tear's
};
float Total(const DamageLook& k, int motion) { return motion > 0 ? k.fadeS : k.tearS + k.squeezeS + k.whiteS + k.coolS; }
// HOW STRONG its unrest is now, 0 (at rest) to DamageLook::strength right after a hit, below 0 a tear now and then (as strong):
// the ONE place strength enters (a scale of how lively the whole HUD is goes in here)
float Unrest(const DamageLook& k, const DamageLife& l, double t, int motion)
{
    const float age = static_cast<float>(t - l.hitAt) - k.hitS;
    if (motion > 0 || l.lost || !(age >= 0))
        return 0;
    const float left = expf(-age / k.burstS);
    if (left >= k.calm)
        return k.strength * left;
    // (now and then, in so many spans of nowS as its stage says, rarer towards settleS: one small tear at a moment of its own)
    const int span = static_cast<int>(age / k.nowS), stage = DamageStageOf(k, l.health);
    for (int i = 0; i < stage && i < 3 && age < k.settleS; ++i)
    {
        Dice d = DiceOf(l.id, 17 + static_cast<uint32_t>(i), static_cast<uint32_t>(span));
        const float from = (static_cast<float>(span) + d.In(0, 1)) * k.nowS;
        if (age >= from && age < from + k.nowFor && d.In(0, 1) > age / k.settleS)
            return -k.strength;
    }
    return 0;
}
Now NowOf(const DamageLook& k, const DamageLife* l, double t, int motion)
{
    Now n;
    if (!l)
        return n;
    n.stage = n.was = DamageStageOf(k, l->health);
    if (l->lost)
    {
        n.loss = LossAge(k, *l, t, motion), n.was = DamageStageOf(k, l->was > 0 ? l->was : 1.0f);
        n.fade = motion == 1 && n.loss >= 0 ? Smooth(n.loss / k.fadeS) : 1;
        n.roll = static_cast<uint32_t>(std::max(0.0f, n.loss) * 1.5f * k.rollHz);
        return n;
    }
    const float age = static_cast<float>(t - l->hitAt);
    if (motion == 0 && age >= 0 && age < k.hitS)
        n.hit = age / k.hitS, n.roll = static_cast<uint32_t>(age * k.rollHz) + 1;
    if (motion == 1 && age >= 0 && age < k.fadeS)
        n.fade = Smooth(age / k.fadeS), n.was = DamageStageOf(k, l->before);
    const float unrest = Unrest(k, *l, t, motion);
    n.unrest = std::max(0.0f, unrest), n.now = std::max(0.0f, -unrest);
    n.tick = unrest != 0 ? static_cast<uint32_t>(fmod(std::max(0.0, t), 1e5) * k.jitterHz) + 1 : 0;
    return n;
}
// how much of the standing damage letters this high bear
float Bears(const DamageLook& k, const DamagePart& part)
{
    const float far = k.lettersFrom - k.lettersTo;
    return k.least + (1 - k.least) * (far > 0 ? Smooth((part.letter - k.lettersTo) / far) : 1);
}
// the strips that stand shifted at rest: the two thin ones (a part's own dice say which is the first)
int Strip(const DamagePart& part, bool second) { return second != ((DiceOf(part.id, 3, 0).Next() & 1) != 0) ? kLower : kUpper; }
// px from u, whole ones, and never none of what is some
float Whole(float px) { return px == 0 ? 0 : fabsf(px) < 0.5f ? (px < 0 ? -1.0f : 1.0f) : roundf(px); }
float AtRest(const DamageLook& k, const DamagePart& part, int stage, int strip, float u)
{
    if (stage <= kDamageNone || stage >= kDamageLost)
        return 0;
    const float shift = stage == kDamageWorn ? k.shift1 : stage == kDamageHurt ? k.shift2 : stage == kDamageFailing ? k.shift3 : k.shift4;
    float px = strip == Strip(part, false) ? shift : strip == Strip(part, true) && stage > kDamageWorn ? -shift * k.second : 0;
    if (stage == kDamageDying && strip != kUpper && strip != kLower)
        px = strip == kStrips / 2 ? k.adrift : -k.adrift;
    return Whole(px * u * Bears(k, part));
}
float LightOf(const DamageLook& k, int stage)
{
    return stage == kDamageWorn ? k.light1 : stage == kDamageHurt ? k.light2 : stage == kDamageFailing ? k.light3 : stage == kDamageDying ? k.light4 : 1;
}
// how far it may go to either side before it meets its panel's edge or a number
struct Room
{
    float before, after;
    float Keep(float px) const { return roundf(std::min(after, std::max(-before, px))); }
    float Torn(Dice& d, float far) const // (somewhere in what there is: never piled up at its end)
    {
        const float at = d.In(-1, 1);
        return roundf(at * std::min(far, at < 0 ? before : after));
    }
};
Room RoomOf(const DamagePart& part, const DamagePicture& pic, float more = 0)
{
    return {std::max(0.0f, pic.x0 - part.free0 - more), std::max(0.0f, part.free1 - pic.x1 - more)};
}
// left of the screen's middle: its inner end, where the bar starts, is its right one
bool Mirrored(const Ctx& c, const DamagePart& part)
{
    const float side = part.x0 + part.x1 - c.W;
    return side < 0;
}
uint64_t KeyOf(const DamagePicture& pic, int what) { return Hash().I(static_cast<int64_t>(pic.key)).I(what).h | 1; }
// the loss's squeeze, 1 whole to a line's height; how far its tear has come and gone, 0..1
float Squeezed(const DamageLook& k, float loss) { return 1 - 0.96f * Smooth((loss - k.tearS) / k.squeezeS); }
// how far the white line has cooled, 0..1: it goes to the red line's place first, then that and the name come up
float Cooled(const DamageLook& k, float loss) { return std::min(1.0f, std::max(0.0f, (loss - k.tearS - k.squeezeS - k.whiteS) / k.coolS)); }
float Came(const DamageLook& k, float loss) { return Smooth((Cooled(k, loss) - 0.35f) / 0.65f); }
float Tearing(const DamageLook& k, float loss) { return loss < k.tearS ? 0.4f + 0.6f * loss / k.tearS : 1 - std::min(1.0f, (loss - k.tearS) / k.squeezeS); }
Pose Pressed(const DamagePicture& pic, float dx, float tall) { return {1, 0, 0, tall, dx, pic.mid * (1 - tall)}; }

// its missing or weak lines: the screen's, one slot (`stage` kStageLost: the tearing one's, every one in so many as good as gone)
void LinesOf(Ctx& c, const DamageLook& k, const DamagePart& part, const DamagePicture& pic, int stage, float light, float tall)
{
    if (stage <= kDamageNone || !(light > 0))
        return;
    Lists* l = c.Own(KeyOf(pic, 1000 + stage), light, Pressed(pic, 0, tall));
    if (!l)
        return;
    std::vector<std::pair<float, float>> at; // (each line's y and thickness, whole px)
    const float u = c.u, y0 = roundf(part.y0), y1 = roundf(part.y1);
    float dark = k.missing;
    if (stage >= kDamageFailing)
    {
        const float per = std::max(3.0f, roundf(k.every * u)), thick = std::max(1.0f, roundf(per / 3));
        for (float y = y0 + 1; y < y1; y += per)
            at.push_back({y, thick});
        dark = stage == kDamageFailing ? k.weak : stage == kDamageDying ? k.weaker : k.missing;
    }
    else
    {
        const int n = stage == kDamageWorn ? k.lines1 : k.lines2;
        Dice d = DiceOf(part.id, 5, 0);
        const float tallest = part.letter, top = (part.y0 + part.y1 - tallest) / 2;
        for (int i = 0; i < n; ++i)
            at.push_back({roundf(top + tallest * (static_cast<float>(i) + 0.5f + d.In(-0.35f, 0.35f)) / static_cast<float>(n)), std::max(1.0f, roundf(u))});
    }
    if (stage != kStageLost)
        dark *= Bears(k, part);
    std::vector<V>& o = l->v[kLWords];
    const uint32_t black = Argb(0, dark);
    if (!part.bare)
    {
        // (over its letters no higher and no lower than they reach: on its panel's light they would draw a dark box)
        const float top = (part.y0 + part.y1 - part.letter) / 2 - u, foot = (part.y0 + part.y1 + part.letter) / 2 + 4 * u;
        for (const auto& [y, thick] : at)
            for (const auto& [a, b] : pic.runs)
                if (a < part.name || (y >= top && y < foot))
                    Box(c.p, o, floorf(a), y, ceilf(b), y + thick, black);
        return;
    }
    std::vector<V> dim = pic.ink;
    for (V& v : dim)
        v.col = Argb(0, dark * static_cast<float>(v.col >> 24) / 255);
    for (const auto& [y, thick] : at)
        for (size_t i = 0; i + 3 <= dim.size();)
            i += CutAt(dim, i, y, y + thick, o);
}
} // namespace

bool ReadLook(const std::string& text, const std::string& key, DamageLook& out, std::string& why, Drafts drafts)
{
    return lf::Read(text, key, kLookRows, out, why, drafts);
}
uint64_t DamageLookKey(const DamageLook& k)
{
    Hash h;
    lf::Stamp(h, kSets, k);
    return h.h;
}

int DamageStageOf(const DamageLook& k, float health)
{
    return !(health < kDamageWhole) ? kDamageNone : health <= 0 ? kDamageLost : health < k.dying ? kDamageDying : health < k.failing ? kDamageFailing : health < k.hurt ? kDamageHurt : health < kWornUnder ? kDamageWorn : kDamageNone;
}

// ---- its life
const DamageLife* DamageSet::Find(uint32_t id) const
{
    for (const DamageLife& l : parts)
        if (l.id == id)
            return &l;
    return nullptr;
}
void DamageSet::Step(const DamageLook& k, uint32_t id, float health, double t)
{
    // (longer than this unseen and it is met anew: the game drops a destroyed part a second at most before it is called lost,
    // h2_gamefin.h kMatchS)
    constexpr double kMet = 1.5;
    if (!std::isfinite(health))
        return;
    DamageLife* l = const_cast<DamageLife*>(Find(id));
    if (!l)
        parts.push_back(DamageLife()), l = &parts.back(), l->id = id;
    const bool met = l->seen < -1e8 || t < l->seen;
    if (met)
        *l = DamageLife(), l->id = id, l->health = l->before = health, l->lost = health <= 0, l->seen = t;
    else if (health <= 0)
    {
        if (!l->lost && l->seen == t) // (seen alive in this very frame: two parts under one id, the living one's)
            return;
        if (!l->lost && t - l->seen <= kMet)
            l->lostAt = t;
        if (!l->lost)
            l->was = l->health;
        l->lost = true, l->health = 0;
    }
    else
    {
        if (!l->lost && t - l->seen <= kMet && l->health - health >= k.hitLeast)
            l->before = l->health, l->hitAt = t;
        else if (l->lost) // (one mounted again)
            l->hitAt = l->lostAt = -1e9;
        l->lost = false, l->health = health, l->seen = t;
    }
}
bool DamageSet::Losing(const DamageLook& k, double t, int motion) const
{
    for (const DamageLife& l : parts)
        if (LossAge(k, l, t, motion) >= 0)
            return true;
    return false;
}
uint64_t DamageSet::Key(const DamageLook& k, double t, int motion) const
{
    Hash h;
    for (const DamageLife& l : parts)
    {
        if (!l.lost && (l.health >= kDamageWhole || t - l.seen > 1)) // (whole, or off the ship)
            continue;
        const Now n = NowOf(k, &l, t, motion);
        h.I(l.id).I(n.stage);
        if (n.loss >= 0 || n.hit >= 0 || n.fade < 1)
            h.I(-1).F(static_cast<float>(t));
        else if (n.tick)
            h.I(n.tick);
    }
    return h.h;
}
const DamageLife* DamageSet::Last(const std::vector<uint32_t>& ids) const
{
    const DamageLife* last = nullptr;
    for (const uint32_t id : ids)
        if (const DamageLife* l = Find(id))
            if (!last || std::max(l->hitAt, l->lostAt) > std::max(last->hitAt, last->lostAt))
                last = l;
    return last;
}
float LossAge(const DamageLook& k, const DamageLife& l, double t, int motion)
{
    const double age = t - l.lostAt;
    return l.lost && motion < 2 && age >= 0 && age < Total(k, motion) ? static_cast<float>(age) : -1.0f;
}

// ---- its picture
DamageHold::DamageHold(const Painter& p)
{
    for (int L = 0; L < kLayers; ++L)
        from[L] = const_cast<Painter&>(p).Out().v[L].size();
}
namespace
{
// the painter's lists back to where they stood, the light map's runs with them
void Drop(Lists& o, const DamageHold& hold, int L)
{
    o.v[L].resize(hold.from[L]);
    for (size_t i = o.lit.size(); i-- > 0;)
        if (LitSpan& s = o.lit[i]; s.layer == L)
        {
            if (s.first >= hold.from[L])
                o.lit.erase(o.lit.begin() + static_cast<std::ptrdiff_t>(i));
            else
                s.count = std::min(s.count, hold.from[L] - s.first);
        }
}
} // namespace
void DamageTake(Painter& p, const DamageHold& hold, const DamageLook& k, const DamagePart& part, bool lost, DamagePicture& into)
{
    Lists& o = p.Out();
    into = DamagePicture();
    const float u = p.U();
    Hash h;
    h.I(part.id).F(part.x0).F(part.y0).F(part.x1).F(part.y1).F(part.name).F(part.letter).I(part.bare).F(u).I(static_cast<int64_t>(DamageLookKey(k))).I(p.AtlasOf().Height());
    // (its inks stand under its words' dark stroke, in that layer: the same drawing, and no draw of their own)
    constexpr int kTaken[] = {kLLight, kLInk, kLStroke, kLWords};
    for (const int L : kTaken)
        h.I(L).Bytes(o.v[L].data() + hold.from[L], (o.v[L].size() - hold.from[L]) * sizeof(V));
    into.key = h.h | 1;
    // where anything stands along it (a soft light's faint reach left out)
    for (const int L : kTaken)
        for (size_t i = hold.from[L]; i + 3 <= o.v[L].size(); i += 3)
        {
            float a = 1e9f, b = -1e9f;
            uint32_t most = 0;
            for (size_t j = i; j < i + 3; ++j)
                a = std::min(a, o.v[L][j].x), b = std::max(b, o.v[L][j].x), most = std::max(most, o.v[L][j].col >> 24);
            if (L == kLStroke || most < 128)
                continue;
            into.runs.push_back({std::max(a, part.x0), std::min(b, part.x1)});
        }
    std::sort(into.runs.begin(), into.runs.end());
    size_t n = 0;
    for (const auto& r : into.runs)
        if (n && r.first <= into.runs[n - 1].second + 6 * u)
            into.runs[n - 1].second = std::max(into.runs[n - 1].second, r.second);
        else
            into.runs[n++] = r;
    into.runs.resize(n);
    into.x0 = n ? into.runs[0].first : part.x0, into.x1 = n ? into.runs[n - 1].second : part.x1;
    into.mid = roundf((part.y0 + part.y1) / 2), into.a = {into.x0, into.mid}, into.b = {into.x1, into.mid};
    // its strips, whole px high: the two thin ones across its letters (they shift at rest), what is above, between and below
    // them; its columns: all before its name the first, its name in the others (a letter is never parted)
    const int strips = kStrips, columns = k.columns;
    std::vector<float> y(static_cast<size_t>(strips) + 1), x(static_cast<size_t>(columns) + 1);
    const float top = (part.y0 + part.y1 - part.letter) / 2, high = std::max(1.0f, roundf(k.thin * part.letter));
    y[kUpper] = roundf(top + k.inset * part.letter - high / 2), y[kUpper + 1] = y[kUpper] + high;
    y[kLower] = roundf(top + (1 - k.inset) * part.letter - high / 2), y[kLower + 1] = y[kLower] + high;
    y.front() = part.y0 - 1e4f, y.back() = part.y1 + 1e4f;
    const float from = std::max(part.name, into.x0);
    x[0] = into.x0;
    for (int i = 1; i <= columns; ++i)
        x[static_cast<size_t>(i)] = from + (into.x1 - from) * static_cast<float>(i - 1) / static_cast<float>(columns - 1);
    for (int i = 0; i < columns; ++i)
        into.column.push_back((x[static_cast<size_t>(i)] + x[static_cast<size_t>(i) + 1]) / 2);
    into.cells.resize(static_cast<size_t>(strips) * static_cast<size_t>(columns));
    for (const int L : kTaken)
    {
        const std::vector<V>& v = o.v[L];
        if (L == kLStroke && !part.bare) // (the dark round its letters, dark on its panel's dark: whole, it stays where it is)
        {
            into.under.assign(v.begin() + static_cast<std::ptrdiff_t>(hold.from[L]), v.end());
            continue;
        }
        const int to = L == kLInk ? static_cast<int>(kLStroke) : L;
        for (size_t i = hold.from[L]; i + 3 <= v.size();)
        {
            const size_t step = StepAt(v, i);
            const float mid = MiddleAt(v, i, step);
            int col = 0;
            while (col + 1 < columns && mid >= x[static_cast<size_t>(col) + 1])
                ++col;
            int sheet = -1, kind = kLightOwn;
            for (const LitSpan& s : o.lit)
                if (s.layer == L && i >= s.first && i < s.first + s.count)
                    sheet = s.sheet, kind = s.kind;
            // (a key's outline, many small soft pieces: in three, all between the two that shift at rest as one)
            for (int s = 0; s < strips; ++s)
            {
                const bool first = s == 0, last = s == strips - 1;
                if (L == kLLight && !first && !last && s != strips / 2)
                    continue;
                Lists& cell = into.cells[static_cast<size_t>(s * columns + col)];
                const bool all = L == kLLight && !first && !last;
                const size_t at = cell.v[to].size();
                CutAt(v, i, y[static_cast<size_t>(all ? 1 : s)], y[static_cast<size_t>(all ? strips - 1 : s + 1)], cell.v[to]);
                if (sheet >= 0)
                    cell.Wear(to, at, sheet, kind);
            }
            if (L == kLWords && mid >= part.name)
                into.ink.insert(into.ink.end(), v.begin() + static_cast<std::ptrdiff_t>(i), v.begin() + static_cast<std::ptrdiff_t>(i + step));
            i += step;
        }
    }
    for (int L = 0; L < kLayers; ++L)
        if (lost || std::find(std::begin(kTaken), std::end(kTaken), L) != std::end(kTaken))
            Drop(o, hold, L);
}
void DamageLeave(Painter& p, const DamageHold& hold, const DamageLook& k, bool picture, DamagePicture& into)
{
    Lists& o = p.Out();
    into.left.Clear();
    for (const int L : {static_cast<int>(kLInk), static_cast<int>(kLStroke), static_cast<int>(kLWords)})
    {
        std::vector<V>& to = into.left.v[L == kLInk ? static_cast<int>(kLStroke) : L];
        for (size_t i = hold.from[L]; i < o.v[L].size(); ++i)
        {
            V v = o.v[L][i];
            if (picture && L == kLWords)
                v.col = Argb(kAlarmRed, k.picture * static_cast<float>(v.col >> 24) / 255);
            else if (picture) // (its outline, a filled shape under it: darker than it, so its own drawing still shows)
                v.col = Argb(Mix(0, kAlarmRed, 0.45f), k.picture * static_cast<float>(v.col >> 24) / 255);
            to.push_back(v);
        }
    }
    for (int L = 0; L < kLayers; ++L)
        Drop(o, hold, L);
    Hash h;
    h.I(p.AtlasOf().Height());
    for (const std::vector<V>& v : into.left.v)
        h.I(static_cast<int64_t>(v.size())).Bytes(v.data(), v.size() * sizeof(V));
    into.leftKey = h.h | 1;
}
void StrikeOut(Painter& p, const DamageLook& k, P a, P b, DamagePicture& into)
{
    const float thick = std::max(1.0f, roundf(k.line * p.U())), far = hypotf(b.x - a.x, b.y - a.y);
    std::vector<V>& o = into.left.v[kLWords];
    if (a.y == b.y) // (on whole px, its middle where the white line's is)
        Box(p, o, roundf(a.x), a.y - floorf(thick / 2), roundf(b.x), a.y - floorf(thick / 2) + thick, Argb(kAlarmRed, 1));
    else if (far > 0)
    {
        // (a slanted one: its edges soft over a px)
        const P n{(a.y - b.y) / far, (b.x - a.x) / far};
        const float wu = p.AtlasOf().WhiteU(), wv = p.AtlasOf().WhiteV(), at[4] = {-thick / 2 - 0.5f, -thick / 2 + 0.5f, thick / 2 - 0.5f, thick / 2 + 0.5f};
        for (int i = 0; i < 3; ++i)
        {
            auto v = [&](const P& q, int e) { return V{q.x + n.x * at[e], q.y + n.y * at[e], 0, 1, Argb(kAlarmRed, e == 0 || e == 3 ? 0.0f : 1.0f), wu, wv}; };
            const V q[4] = {v(a, i), v(b, i), v(b, i + 1), v(a, i + 1)};
            for (const int j : {0, 1, 2, 0, 2, 3})
                o.push_back(q[j]);
        }
    }
    into.a = a, into.b = b;
    into.leftKey = Hash().I(static_cast<int64_t>(into.leftKey)).F(a.x).F(a.y).F(b.x).F(b.y).F(thick).h | 1;
}

// ---- its drawing
void DamageStand(Ctx& c, const DamageLook& k, const DamagePart& part, const DamageLife* life, const DamagePicture& pic)
{
    const int motion = c.m.given.motion;
    const Now n = NowOf(k, life, c.m.given.t, motion);
    const float u = c.u, read = Bears(k, part);
    const bool torn = n.loss >= 0 && motion == 0;
    // what stays of a lost one, under what it was
    if (!pic.left.v[kLWords].empty())
    {
        const float up = n.loss < 0 ? 1 : torn ? Came(k, n.loss) : n.fade;
        if (Lists* l = c.Own(pic.leftKey, up, Pose()))
            for (int L = 0; L < kLayers; ++L)
                l->v[L] = pic.left.v[L];
    }
    const bool stands = life ? !life->lost || (n.loss >= 0 && (!torn || n.loss < k.tearS + k.squeezeS)) : false;
    if (!stands || pic.cells.empty())
        return;
    const Room room = RoomOf(part, pic);
    const int strips = kStrips, columns = k.columns;
    const float tall = torn ? Squeezed(k, n.loss) : 1;
    // what moves on each strip now: the tear's, the unrest's
    std::vector<float> tear(static_cast<size_t>(strips)), jump(static_cast<size_t>(strips)), weak(static_cast<size_t>(strips), 1.0f);
    if (n.hit >= 0 || torn)
    {
        Dice d = DiceOf(part.id, 7, n.roll);
        const float far = u * (torn ? k.lossTear * Tearing(k, n.loss) : k.tear * powf(1 - n.hit, 1.5f));
        for (int s = 0; s < strips; ++s)
        {
            tear[static_cast<size_t>(s)] = room.Torn(d, far);
            if (torn && d.In(0, 1) < 0.35f * Tearing(k, n.loss) && tall == 1) // (some drop out as it goes)
                weak[static_cast<size_t>(s)] = 0.15f;
        }
    }
    if (n.unrest > 0)
    {
        Dice d = DiceOf(part.id, 11, n.tick);
        for (const bool second : {false, true})
            jump[static_cast<size_t>(Strip(part, second))] += d.Bell() * 0.5f * k.jitter * n.unrest * u * read;
        // (only the thin ones: the rest of its letters, its key and its group stand where they are read)
        if (d.In(0, 1) < n.unrest)
            jump[static_cast<size_t>(Strip(part, (d.Next() & 1) != 0))] += d.Bell() * 0.5f * k.jump * n.unrest * u * read;
    }
    if (n.now > 0)
    {
        Dice d = DiceOf(part.id, 19, n.tick);
        jump[static_cast<size_t>(Strip(part, (d.Next() & 1) != 0))] += (d.Next() & 1 ? 1 : -1) * d.In(0.5f, 1) * k.now * n.now * u * read;
    }
    const bool mirror = Mirrored(c, part);
    const float scan = n.hit < k.scanFrom ? -1 : (n.hit - k.scanFrom) / (1 - k.scanFrom);
    const float front = mirror ? part.x1 - (part.x1 - part.x0) * scan : part.x0 + (part.x1 - part.x0) * scan;
    const int stage = n.stage == kDamageLost ? n.was : n.stage;
    const float going = torn ? 1 - Smooth((0.3f - tall) / 0.26f) : 1; // (what is left of it as it becomes the line)
    if (!pic.under.empty())
        if (Lists* l = c.Own(KeyOf(pic, 900), going * (n.stage == kDamageLost ? 1 - (motion == 1 ? n.fade : 0.0f) : 1), Pressed(pic, 0, tall)))
            l->v[kLStroke] = pic.under;
    for (int s = 0; s < strips; ++s)
        for (int q = 0; q < columns; ++q)
        {
            const size_t at = static_cast<size_t>(s * columns + q), i = static_cast<size_t>(s);
            const Lists& cell = pic.cells[at];
            if (!cell.Count())
                continue;
            const float mid = pic.column[static_cast<size_t>(q)];
            const bool passed = n.hit < 0 || (scan >= 0 && (mirror ? mid > front : mid < front));
            float dx = room.Keep(AtRest(k, part, stage, s, u) + jump[i]), light = LightOf(k, stage);
            if (torn)
                dx = tear[i], light = 0.9f * weak[i] * going;
            else if (!passed)
                dx = tear[i], light = n.hit < k.copiesTo ? k.tornLight : 1;
            float from = dx;
            if (motion == 1 && n.fade < 1)
                n.stage == kDamageLost ? light *= 1 - n.fade : from = room.Keep(AtRest(k, part, n.was, s, u));
            auto put = [&](int what, float x, float a) {
                if (Lists* l = c.Own(KeyOf(pic, what), a, Pressed(pic, x, tall)))
                {
                    const int sheet = l->sheet;
                    *l = cell, l->sheet = sheet;
                }
            };
            put(static_cast<int>(at), dx, from == dx ? light : light * n.fade);
            if (from != dx) // (a strip that stood elsewhere before the hit: there still, going)
                put(2000 + static_cast<int>(at), from, LightOf(k, n.was) * (1 - n.fade));
        }
    if (torn)
        LinesOf(c, k, part, pic, kStageLost, 1, tall);
    else if (n.stage == kDamageLost)
        LinesOf(c, k, part, pic, stage, 1 - n.fade, 1);
    else
    {
        LinesOf(c, k, part, pic, stage, n.was == stage ? 1 : n.fade, 1);
        if (n.was != stage)
            LinesOf(c, k, part, pic, n.was, 1 - n.fade, 1);
    }
}
void DamageFlash(Ctx& c, const DamageLook& k, const DamagePart& part, const DamageLife* life, const DamagePicture& pic)
{
    // (the flashes' share, LifeNow::fx - the setting Hit effects: its copies at it, none with the flashes off)
    const float fx = c.e.life ? c.e.life->fx : 1.0f;
    if (!life || c.m.given.motion > 0 || pic.cells.empty() || !(fx > 0))
        return;
    const Now n = NowOf(k, life, c.m.given.t, 0);
    const float u = c.u, off = std::max(1.0f, roundf(k.copyOff * u));
    // the colour copies of its name or picture: a red one before it, a blue one after it, torn in their own strips
    const float copies = n.hit >= 0  ? n.hit < k.scanFrom || k.copiesTo <= k.scanFrom ? n.hit < k.copiesTo : 1 - Smooth((n.hit - k.scanFrom) / (k.copiesTo - k.scanFrom))
                         : n.loss >= 0 ? Tearing(k, n.loss) * (n.loss < k.tearS + k.squeezeS)
                                       : 0;
    if (copies > 0)
    {
        const Room room = RoomOf(part, pic, off);
        const float tall = n.loss >= 0 ? Squeezed(k, n.loss) : 1, far = u * (n.loss >= 0 ? k.lossTear * Tearing(k, n.loss) : k.tear * powf(1 - n.hit, 1.5f));
        Dice d = DiceOf(part.id, 13, n.roll);
        for (int s = 0; s < kCopyBands; ++s)
        {
            Lists* l = c.Own(KeyOf(pic, 3000 + s), k.copy * copies * fx, Pressed(pic, room.Torn(d, far), tall));
            if (!l)
                continue;
            const float y0 = s ? part.y0 + (part.y1 - part.y0) * static_cast<float>(s) / kCopyBands : -1e4f;
            const float y1 = s + 1 < kCopyBands ? part.y0 + (part.y1 - part.y0) * static_cast<float>(s + 1) / kCopyBands : 1e5f;
            for (int side = 0; side < 2; ++side)
            {
                std::vector<V>& to = l->v[kLCells];
                const size_t at = to.size();
                for (size_t i = 0; i + 3 <= pic.ink.size();)
                    i += CutAt(pic.ink, i, roundf(y0), roundf(y1), to);
                for (size_t i = at; i < to.size(); ++i)
                    to[i].x += side ? off : -off, to[i].col = (to[i].col & 0xFF000000u) | kCopy[side];
            }
        }
    }
    // the bar that scans it again, from its inner end to its outer one, a fainter light running before it
    if (n.hit >= k.scanFrom)
    {
        const bool mirror = Mirrored(c, part);
        const float way = (n.hit - k.scanFrom) / (1 - k.scanFrom), thick = std::max(1.0f, roundf(k.bar * u)), go = part.x1 - part.x0 - 3 * thick;
        Pose pose;
        pose.x0 = roundf(mirror ? part.x1 - 3 * thick - go * way : part.x0 + go * way);
        if (Lists* l = c.Own(KeyOf(pic, 3100 + mirror), k.barLight * fx, pose))
        {
            const float y0 = roundf(part.y0), y1 = roundf(part.y1), bar = mirror ? 2 * thick : 0;
            Box(c.p, l->v[kLCells], bar, y0, bar + thick, y1, Argb(kScan, 1));
            Box(c.p, l->v[kLCells], mirror ? 0 : thick, y0, mirror ? 2 * thick : 3 * thick, y1, Argb(kScan, 0.31f));
        }
    }
    // the white line it is squeezed to, going over into the red one
    const float cool = n.loss < 0 ? 1 : Smooth(Cooled(k, n.loss) / 0.4f);
    const float hot = n.loss < 0 ? 0 : Smooth((n.loss - k.tearS - 0.5f * k.squeezeS) / (0.4f * k.squeezeS)) * (1 - Came(k, n.loss));
    if (hot > 0)
    {
        const float mid = pic.mid, thick =std::max(1.0f, roundf(k.line * u)), half = floorf(thick / 2);
        const P a{pic.x0 + (pic.a.x - pic.x0) * cool, mid + (pic.a.y - mid) * cool}, b{pic.x1 + (pic.b.x - pic.x1) * cool, mid + (pic.b.y - mid) * cool};
        const float far = std::max(1.0f, hypotf(b.x - a.x, b.y - a.y));
        if (Lists* l = c.Own(KeyOf(pic, 3200), hot * fx, Pose{b.x - a.x, (a.y - b.y) / far, b.y - a.y, (b.x - a.x) / far, a.x, a.y}))
        {
            Box(c.p, l->v[kLCells], 0, -half, 1, thick - half, Argb(kHot, 1));
            Box(c.p, l->v[kLCells], 0, -half - thick, 1, -half, Argb(kHot, 0.22f));
            Box(c.p, l->v[kLCells], 0, thick - half, 1, 2 * thick - half, Argb(kHot, 0.22f));
        }
    }
}

// (its cells as the list's meters stand theirs, h2_panels_list.cpp RowMeters: a dark bed, each cell faint in its family, the lit
// ones a small cell each; the house's slant as on the target card's bars, 15 u tall)
void DamageGauge(Ctx& c, const DamageLook& k, const DamageGaugeAt& at, float health, uint32_t id)
{
    constexpr int kSteps = 4;
    const bool shows = health > 0 && health < kDamageWhole && at.x1 > at.x0 && at.bottom > at.top;
    const int n = std::max(1, k.cells), fam = health < k.failing ? k.low : k.fam;
    const int lit = shows ? static_cast<int>(ceilf(health * static_cast<float>(n * kSteps))) : 0; // (not none while any is left)
    Hash h;
    h.I(0x4447).I(id).I(lit).I(fam).F(at.x0).F(at.x1).F(at.foot).F(at.top).F(at.bottom);
    h.I(static_cast<int64_t>(DamageLookKey(k))).I(static_cast<int64_t>(c.lookKey));
    Lists* out = c.Own(shows ? h.h | 1 : 1);
    if (!out || !shows)
        return;
    Painter q = c.p.With(*out);
    q.Into({c.e.x0, c.e.y0, c.e.x1, c.e.y1});
    const float u = c.u, gap = std::max(1.0f, roundf(1.5f * u));
    // (under its name's lowest ink - never through a descender - and inside its row's ground: thinner where that is short, at
    // least 2 px; no row grows for it)
    const float y = roundf(at.foot + k.off * u), thick = std::max(2.0f, std::min(roundf(k.thick * u), roundf(at.bottom) - y));
    const float slant = c.p.LookOf().cellSlant * thick / 15;
    const std::vector<std::vector<P>> cells = BarCells(at.x0, y, at.x1 - slant, thick, n, gap, slant);
    q.CellBed({{at.x0 + slant, y}, {at.x1, y}, {at.x1 - slant, y + thick}, {at.x0, y + thick}});
    for (const std::vector<P>& cell : cells)
        q.Fill(cell, fam, 0, 0.2f, out->v[kLLight]);
    for (int j = 0; j < n && j * kSteps < lit; ++j) // (from its first cell on: the lit ones, the last by its share in quarters)
        q.SmallCell(cells[static_cast<size_t>(j)], fam, out->v[kLCells], static_cast<float>(std::min(kSteps, lit - j * kSteps)) / kSteps);
    if (!q.ok)
        c.p.ok = false, c.p.why = q.why;
}
} // namespace h2
