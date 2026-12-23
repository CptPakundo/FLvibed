// HUD 2's drawing kit (hud2kit::): six vertex lists - shapes, icons, text - built with no device, and draw recording.
// The device, the fonts' textures and the icons are behind hud2_kit_backend.h (in the game: hud2_kit_d3d8.cpp).
#include "hud2_kit.h"

#include "clock.h"
#include "game/fontraster.h"
#include "game/glyphset.h"
#include "game/marquee.h"
#include "game/promptfit.h"
#include "game/textfit.h"
#include "hud2_kit_backend.h"
#include "hud2_kit_fldl.h"
#include "log.h"

#include <sstream>
#include <unordered_map>

// (ASCII only: the build reads the sources as cp1252, non-ASCII text goes in as \u escapes)
namespace hud2kit
{
static Layer g_layers[LAll]; // (LShip after the recorded six)
static std::vector<MarkAt> g_marks; // the pass's cut marks (Mark), cleared at Begin

static void* g_dev = nullptr; // the pass's device as a handle (the fonts' key; drawn on by the backend)
static int g_sw = 0, g_sh = 0;
static bool g_keepDestAlpha = false; // the next End writes colour only (SetKeepDestAlpha)
static render::Font g_small, g_big;
static int g_textPx = 0;
static void* g_fontDev = nullptr;
static bool g_fontsOk = false;
static float g_alpha = 1, g_ox = 0, g_oy = 0;
// the text clip (TextMarquee): glyph quads are cut to x in [g_clipX0, g_clipX1] (before the offset), their texture
// coordinates cut with them - no draw call of its own (D3D8 has no scissor rect; the viewport would split the batch)
static float g_clipX0 = -1e30f, g_clipX1 = 1e30f;
static float g_wu = 0, g_wv = 0; // the white texel (small font)
static u32 g_frames = 0, g_lastVerts = 0, g_lastCalls = 0, g_fontBuilds = 0;

// text widths per string at each font's own size (the HUD's strings change at 10 Hz at most)
struct Widths
{
    float smallW = -1, bigW = -1;
};
static std::unordered_map<std::wstring, Widths> g_widths;
// the fit rule's results (core\game\textfit.h) and its floor: the legibility floor (textfit::MinSize, 0.024 H and never
// under 14 px) whatever text_size says - text_size sets the preferred size, the rule steps down from it as far as needed
static textfit::Cache g_fit;
static float g_floor = 0;
static float g_minPx = 0; // the legibility floor every text is clamped to: max(0.024 H, textfit::kMinPx)
static u32 g_fitMisses = 0;

// The type scheme (hud2_kit.h SetTypeScheme): its voices' fonts share the small / the big atlas, Body being g_small / g_big
// themselves; off = every path below as it always was.
static TypeScheme g_scheme;
static bool g_schemeAsked = false; // SetTypeScheme gave one
static bool g_schemeOn = false;    // ... and its fonts stand (the last Fonts built them)
static bool g_schemeFailed = false; // ... and its faces were refused: the one face until the next SetTypeScheme
static render::Font g_vfont[2][kVoices];          // [big][part]: the parts after Body (part 0 = g_small / g_big)
static const render::Font* g_vf[2][kVoices] = {}; // [big][voice]: the font each voice draws with (voices may share one)
static float g_capH[2] = {0, 0};                  // Body's capital H, texels at its own em (small, big)
static std::unordered_map<std::wstring, Widths> g_vwidths[kVoices]; // widths per voice while a scheme stands (Body: g_widths)
static int g_voice = kBody;

// The characters a font is built with; it grows by itself by the others a text asks of it (fontraster.h Font::asks; Grow, below).
static const std::wstring& Chars() { return glyphset::Base(); }

// The glyph of `ch` (render::GlyphFor). A character of the set that the face could not show is left out of the atlas on purpose:
// it has its stand-in.
static unsigned long long g_glyphLookups = 0; // GlyphOf's calls (hud2_kit.h GlyphLookups)
static u32 g_lastLookups = 0, g_lastMapFinds = 0; // the last pass's (from the End before it to its End: Status)
static unsigned long long g_lookupsAtEnd = 0, g_mapFindsAtEnd = 0;
static const render::Glyph* GlyphOf(const render::Font& f, wchar_t ch)
{
    ++g_glyphLookups;
    return render::GlyphFor(f, ch);
}

// The last other font sets (fix-text): the kit's callers ask for different sizes in one frame (the strip's and the chat
// line's 0.026 H; the prompt bar's, the wheel's and the skin's, that x text_size) - one set rebuilt the atlas on every pass
// (1877 builds in 40 s, at the old setting hud_scale 130). The sets swap in O(1) with their width and fit caches, the least recently used given up first.
// kFontSets in all (the current one and its spares): four sizes in one frame were measured at 1280x800, hud_scale 130 too (20, 24, 21,
// 27 px), where two sets rebuilt an atlas on every switch (px4lean, 2 Dec 2026).
constexpr int kFontSets = 4;
struct FontSet
{
    render::Font smallFont, bigFont;
    int px = 0;
    void* dev = nullptr;
    bool ok = false;
    u32 id = 0;
    std::unordered_map<std::wstring, Widths> widths;
    textfit::Cache fit;
    // ... and under a type scheme (every set is then the scheme's, SetTypeScheme): its voices' fonts after Body and their widths,
    // Body's capitals, the least em and the multiplier they were built for
    render::Font vfont[2][kVoices];
    std::unordered_map<std::wstring, Widths> vwidths[kVoices];
    float capH[2] = {0, 0}, k = 0;
    int minEm = 0;
};
static FontSet g_spares[kFontSets - 1]; // [0] the most recently used .. the least
static u32 g_setId = 0;                  // the current set's id (the fit cache's font key)
static void SparesOff()
{
    for (FontSet& s : g_spares)
        s.ok = false;
}
static float g_schemeK = 1;   // the scheme's one multiplier at this Begin: its scale x the ladder's lift (Begin)
static int g_schemeMinEm = 0; // the small atlas' least em the scheme's fonts were built for (the floor at their Begin)
static float g_schemeBuiltK = 0; // ... and the multiplier they were built at
// The current set swapped with spare i, the old current set then the most recent spare (the others keep their order).
// (g_vf needs no swap: it points at the current set's own fonts, and one scheme gives its voices the same ones in every set)
static void SwapSpare(int i)
{
    FontSet& s = g_spares[i];
    std::swap(g_small, s.smallFont), std::swap(g_big, s.bigFont);
    std::swap(g_textPx, s.px), std::swap(g_fontDev, s.dev), std::swap(g_fontsOk, s.ok);
    std::swap(g_setId, s.id), std::swap(g_widths, s.widths), std::swap(g_fit, s.fit);
    std::swap(g_vfont, s.vfont), std::swap(g_vwidths, s.vwidths), std::swap(g_capH, s.capH);
    std::swap(g_schemeMinEm, s.minEm), std::swap(g_schemeBuiltK, s.k);
    for (; i > 0; --i)
        std::swap(g_spares[i], g_spares[i - 1]);
}

// The scheme's fonts at `px` (Fonts with a scheme asked): per size one atlas of its distinct voices, Body first (g_small /
// g_big), each em x the scheme's multiplier (its scale x the ladder's lift: the atlases grow with the text they draw). False
// when the back end refused (logged): the caller builds the one face.
static bool g_looked = false; // a look is worn (SetLook)
// ... then two floors hold (Look: SetLook): a word's capitals as high as the kit's own face has them at the legibility floor, whatever its em, and no
// em under the smallest a house's type may have (the maintainer, OW 1278 "Floor after house": 14 px after its scale)
constexpr float kLookFloorPx = textfit::kMinPx;
static int LeastEm() { return g_looked ? static_cast<int>(kLookFloorPx) : std::max(6, static_cast<int>(ceilf(g_minPx))); }
// the em of the small or the big atlas of a text size under a scheme (the small one never under the least em text is drawn at, LeastEm: a scale
// under 1 would leave text at the floor magnified)
static int AtlasEm(int px, bool big, float k, int least)
{
    return std::max(big ? 6 : least, static_cast<int>((big ? static_cast<int>(px * 1.25f + 0.5f) : px) * k + 0.5f));
}
static bool SchemeFonts(int px)
{
    const int minEm = LeastEm();
    if (g_fontsOk && g_schemeOn && g_textPx == px && g_schemeMinEm == minEm && g_schemeBuiltK == g_schemeK && g_fontDev == g_dev)
        return true;
    for (int i = 0; i < kFontSets - 1; ++i)
        if (const FontSet& s = g_spares[i]; s.ok && s.px == px && s.minEm == minEm && s.k == g_schemeK && s.dev == g_dev)
        {
            SwapSpare(i);
            return g_schemeOn = true;
        }
    if (g_fontsOk && g_schemeOn && g_fontDev == g_dev)
        SwapSpare(kFontSets - 2); // (kept, as Fonts keeps it)
    g_fontsOk = false, g_schemeOn = false;
    for (int b = 0; b < 2; ++b)
    {
        const int em = AtlasEm(px, b != 0, g_schemeK, minEm);
        render::FaceAsk asks[kVoices] = {};
        render::Font* fonts[kVoices] = {};
        const TypeVoice* used[kVoices] = {};
        int n = 0;
        for (int v = 0; v < kVoices; ++v)
        {
            const TypeVoice& tv = g_scheme.voice[v].face.empty() ? g_scheme.voice[kBody] : g_scheme.voice[v];
            int part = -1;
            for (int k = 0; k < n && part < 0; ++k)
                if (used[k]->face == tv.face && used[k]->weight == tv.weight && used[k]->italic == tv.italic)
                    part = k;
            if (part < 0)
            {
                part = n++;
                used[part] = &tv;
                asks[part] = {tv.face.c_str(), em, tv.weight, tv.italic};
                fonts[part] = part == 0 ? (b ? &g_big : &g_small) : &g_vfont[b][part];
            }
            g_vf[b][v] = fonts[part];
        }
        if (g_scheme.voice[kBody].face.empty() || !backend::BuildFaces(fonts, asks, n, Chars()))
        {
            Log("hud2kit: the type scheme's faces did not all answer (Body %ls): HUD 2's one face drawn", g_scheme.voice[kBody].face.c_str());
            return false;
        }
        const render::Font& body = b ? g_big : g_small;
        const auto h = body.glyphs.find(L'H');
        g_capH[b] = h != body.glyphs.end() ? static_cast<float>(h->second.h) : body.ascent * 0.7f;
    }
    g_textPx = px, g_schemeMinEm = minEm, g_schemeBuiltK = g_schemeK, g_fontDev = g_dev, g_fontsOk = true, g_schemeOn = true;
    g_widths.clear();
    for (auto& m : g_vwidths)
        m.clear();
    g_fit.Clear();
    ++g_fontBuilds;
    g_setId = g_fontBuilds;
    return true;
}

// every font the kit holds: the current set's, the spares', the caption's
static render::Font g_caption;
template <class F> static void EachFont(F&& f)
{
    f(g_small), f(g_big), f(g_caption);
    for (auto& row : g_vfont)
        for (render::Font& v : row)
            f(v);
    for (FontSet& s : g_spares)
    {
        f(s.smallFont), f(s.bigFont);
        for (auto& row : s.vfont)
            for (render::Font& v : row)
                f(v);
    }
}
// the letters its texts asked for since the last pass, where they have come: every width kept is void
static void Grow()
{
    std::vector<render::Font*> fonts;
    EachFont([&](render::Font& f) { fonts.push_back(&f); });
    if (!backend::Letters(fonts.data(), static_cast<int>(fonts.size())))
        return;
    g_widths.clear(), g_fit.Clear();
    for (auto& m : g_vwidths)
        m.clear();
    for (FontSet& s : g_spares)
    {
        s.widths.clear(), s.fit.Clear();
        for (auto& m : s.vwidths)
            m.clear();
    }
}

static bool Fonts(int px)
{
    if (g_schemeAsked && !g_schemeFailed)
    {
        if (SchemeFonts(px))
            return true;
        g_schemeFailed = true; // (until the next SetTypeScheme: no retry per pass)
        SparesOff();           // (they are the scheme's)
    }
    if (g_fontsOk && g_textPx == px && g_fontDev == g_dev)
        return true;
    for (int i = 0; i < kFontSets - 1; ++i)
        if (g_spares[i].ok && g_spares[i].px == px && g_spares[i].dev == g_dev)
        {
            SwapSpare(i);
            return true;
        }
    if (g_fontsOk && g_fontDev == g_dev)
        SwapSpare(kFontSets - 2); // keep the current set as the most recent spare; build into the least recent one's fonts
    g_fontsOk = false;
    const bool game = backend::GameFont();
    const float k = game ? 1.0f : 0.85f; // Segoe UI reads larger than Agency FB
    const int big = static_cast<int>(px * 1.25f + 0.5f);
    if (!backend::BuildFont(g_small, backend::LabelFace(), std::max(6, static_cast<int>(px * k)), 700, Chars()) ||
        !backend::BuildFont(g_big, backend::LabelFace(), std::max(6, static_cast<int>(big * k)), 700, Chars()))
        return false;
    g_textPx = px, g_fontDev = g_dev, g_fontsOk = true;
    g_widths.clear();
    g_fit.Clear();
    ++g_fontBuilds;
    g_setId = g_fontBuilds;
    return true;
}

void SetTypeScheme(const TypeScheme* scheme)
{
    if (!scheme && !g_schemeAsked)
        return; // (off and staying off: nothing rebuilt)
    g_schemeAsked = scheme != nullptr;
    g_scheme = scheme ? *scheme : TypeScheme();
    g_schemeFailed = false, g_schemeOn = false;
    g_fontsOk = false, SparesOff(); // (the next Begin builds the scheme's fonts, or the one face again)
}
bool SchemeOn() { return g_schemeOn; }

// ---- the look worn (hud2_kit.h SetLook)
static Look g_look;
void SetLook(const Look* look)
{
    const bool face = look && !look->face.face.empty(), had = g_looked && !g_look.face.face.empty();
    const bool same = face == had && (!face || (look->face.face == g_look.face.face && look->face.weight == g_look.face.weight &&
                                                look->face.italic == g_look.face.italic && look->scale == g_look.scale));
    g_looked = look != nullptr;
    g_look = look ? *look : Look();
    if (same)
        return;
    TypeScheme s;
    s.voice[kBody] = g_look.face, s.scale = g_look.scale;
    SetTypeScheme(face ? &s : nullptr);
}
LettersAsk LettersInUse()
{
    LettersAsk a;
    a.least = static_cast<int>(kLookFloorPx), a.chars = Chars(); // (LeastEm under a look)
    if (g_fontsOk)
        a.px.push_back(g_textPx);
    for (const FontSet& s : g_spares)
        if (s.ok && std::find(a.px.begin(), a.px.end(), s.px) == a.px.end())
            a.px.push_back(s.px);
    return a;
}
std::vector<int> EmsOf(const LettersAsk& ask, float scale)
{
    std::vector<int> ems;
    for (const int px : ask.px)
        for (const bool big : {false, true})
            if (const int em = AtlasEm(px, big, scale, ask.least); std::find(ems.begin(), ems.end(), em) == ems.end())
                ems.push_back(em);
    return ems;
}
// what a shape's colour is under the look: the frame's hue is darker than the kit's chrome, so its line has more of it
static bool g_keepColours = false;
KeepColours::KeepColours() : prev(g_keepColours) { g_keepColours = true; }
KeepColours::~KeepColours() { g_keepColours = prev; }
static u32 ShapeTone(u32 argb)
{
    if (!g_looked || g_keepColours)
        return argb;
    const float a = (argb >> 24) / 255.0f;
    switch (argb & 0xFFFFFF)
    {
    case kChrome: return Argb(g_look.frame, g_look.line * (1 - (1 - a) * (1 - a)));
    case kDim: return Argb(g_look.frame, 0.6f * a);
    case kInk: return Argb(g_look.ink, a);
    case kGlass: return Argb(g_look.ground, a);
    default: return argb;
    }
}
// a word's: a label quieter than what it stands beside, what cannot be had quieter still (HUD 2's own: h2_winlook.h quiet)
static u32 WordTone(u32 argb)
{
    if (!g_looked)
        return argb;
    const float a = (argb >> 24) / 255.0f;
    const u32 rgb = argb & 0xFFFFFF;
    return rgb == kInk ? Argb(g_look.ink, a) : rgb == kChrome ? Argb(g_look.ink, 0.72f * a) : rgb == kDim ? Argb(g_look.ink, 0.45f * a) : argb;
}
// a button's sign, its ring and its letter alike
static u32 KeyTone(u32 argb) { return g_looked && (argb & 0xFFFFFF) == kChrome ? (argb & 0xFF000000u) | g_look.ink : argb; }
// How far over a text's middle its face's line begins: half the line; under a look its capitals' middle is the text's
static float LineOver(const render::Font& f)
{
    const render::Glyph* h = g_looked ? render::GlyphFor(f, L'H') : nullptr;
    return h && h->h > 0 ? h->oy + h->h * 0.5f : f.lineHeight * 0.5f;
}
void SetVoice(int voice) { g_voice = voice >= 0 && voice < kVoices ? voice : kBody; }
int VoiceNow() { return g_voice; }
VoiceScope::VoiceScope(int voice) : prev(g_voice) { SetVoice(voice); }
VoiceScope::~VoiceScope() { g_voice = prev; }

float Lift(float minPx, float smallestEm) { return smallestEm > 0 && smallestEm < minPx ? minPx / smallestEm : 1.0f; }
float LayoutFloor(float minPx, float k) { return k > 0 ? minPx / k : minPx; }
float SchemeEm(float size, float minPx, float k) { return std::max(std::max(size, LayoutFloor(minPx, k)) * k, minPx); }
// The scheme's one multiplier at a Begin of `sh` lines: its scale x the ladder's lift (1 x 1 with no scheme asked)
static float SchemeK(float minPx, int sh)
{
    const float scale = g_scheme.scale > 0 ? g_scheme.scale : 1.0f;
    return scale * Lift(minPx, g_scheme.smallest * static_cast<float>(sh) * scale);
}
// The layout size every text is clamped up to: the legibility floor, after the scheme's scale and lift (hud2_kit.h LayoutFloor;
// with no scheme g_minPx itself, bit for bit; 0 inside Mark, which zeroes g_minPx)
// (under a look the capitals' floor and the em's, kLookFloorPx: a size is one size whatever is worn, but where the em's is the higher)
static float MinLayout()
{
    if (!g_schemeOn || !(g_minPx > 0))
        return g_minPx;
    return g_looked ? std::max(g_minPx, LayoutFloor(kLookFloorPx, g_schemeK)) : LayoutFloor(g_minPx, g_schemeK);
}
// The em a text of layout size `size` (already clamped by MinLayout) is drawn at: x the scheme's scale and lift while one
// stands, never under the floor (this guards the rounding), else `size` itself, bit for bit.
static float Scaled(float size)
{
    if (!g_schemeOn)
        return size;
    return g_looked ? std::max(size * g_schemeK, g_minPx > 0 ? kLookFloorPx : 0.0f) : SchemeEm(size, g_minPx, g_schemeK);
}
// The voice a text in the current voice draws in at em `em` from the small or the big set: the Quiet rule (a Quiet text whose
// Body capitals are under quietCapPx draws in Body, dimmed: `quietAsBody`); Body while no scheme stands.
static int VoiceFor(float em, bool big, bool* quietAsBody = nullptr)
{
    if (!g_schemeOn)
        return kBody;
    if (g_voice == kQuiet)
    {
        const render::Font& b = big ? g_big : g_small;
        if (b.px > 0 && g_capH[big ? 1 : 0] * em / b.px < g_scheme.quietCapPx)
        {
            if (quietAsBody)
                *quietAsBody = true;
            return kBody;
        }
    }
    return g_voice;
}
// The font a text at em `em` draws with: the scheme's voice, else the small / the big set as always.
static const render::Font& FontFor(bool big, float em)
{
    if (!g_schemeOn)
        return big ? g_big : g_small;
    return *g_vf[big ? 1 : 0][VoiceFor(em, big)];
}
// The fit caches' font key: the set (and, under a scheme, the voice drawn)
static u32 SetKeyFor(bool big, float em) { return g_schemeOn ? g_setId * kVoices + static_cast<u32>(VoiceFor(em, big)) : g_setId; }

// The marquees' clocks (TextMarquee): when each cut text first showed, by its string, size and room (a hash: no
// allocation per frame once a text is known); a text not drawn for 30 passes starts over the next time it shows (a new
// target, a panel that faded out and back). Pruned at a pass's start once the table grows. The table is its caller's
// (SetMarquees); the kit's own until one is set.
static Marquees g_ownMarquees;
static Marquees* g_marqueeTable = &g_ownMarquees;
void SetMarquees(Marquees* table)
{
    Marquees* next = table ? table : &g_ownMarquees;
    // the clocks running go to an empty table that takes over (HUD 2's at its first bind): a text another caller is
    // scrolling then (the options page, a page) goes on where it was, as on one table
    if (next != g_marqueeTable && next->clocks.empty())
        next->clocks.swap(g_marqueeTable->clocks);
    g_marqueeTable = next;
}
Marquees::~Marquees()
{
    // the bound table dying: the kit's own again, nothing else touched (at exit the kit's own may be gone already)
    if (g_marqueeTable == this)
        g_marqueeTable = &g_ownMarquees;
}
static unsigned long long MarqueeKey(const std::wstring& s, float size, float room)
{
    unsigned long long h = 1469598103934665603ull; // FNV-1a
    for (wchar_t c : s)
        h = (h ^ static_cast<unsigned long long>(c)) * 1099511628211ull;
    h = (h ^ static_cast<unsigned long long>(static_cast<long long>(room * 4))) * 1099511628211ull;
    h = (h ^ static_cast<unsigned long long>(static_cast<long long>(size * 8))) * 1099511628211ull;
    return h;
}
static double (*g_clock)() = flclock::WallSec; // SetClock
void SetClock(double (*seconds)()) { g_clock = seconds ? seconds : flclock::WallSec; }
static double MarqueeClockOf(const std::wstring& s, float size, float room)
{
    const double now = g_clock();
    MarqueeClock& c = g_marqueeTable->clocks[MarqueeKey(s, size, room)];
    if (c.seen == 0 || g_frames + 1 - c.seen > 30)
        c.t0 = now;
    c.seen = g_frames + 1;
    return now - c.t0;
}
static const char* g_recTag = ""; // (the lint's recorder's tag: RecordTag below)
PassState StateNow()
{
    PassState s;
    s.clock = g_clock, s.marquees = g_marqueeTable, s.passes = g_frames, s.ox = g_ox, s.oy = g_oy, s.tag = g_recTag;
    void* tex = nullptr;
    float uv[4];
    s.icons = backend::IconUv(static_cast<flicons::Icon>(0), 32, &tex, uv); // (the atlas stands: hud2_kit_backend.h IconUv)
    return s;
}
static void PruneMarquees()
{
    auto& clocks = g_marqueeTable->clocks;
    if (clocks.size() < 64)
        return;
    for (auto it = clocks.begin(); it != clocks.end();)
        it = g_frames + 1 - it->second.seen > 120 ? clocks.erase(it) : std::next(it);
}

bool Begin(void* device, int sw, int sh, int textPx)
{
    if (!device || sw <= 0 || sh <= 0)
        return false;
    if (device != g_dev)
        g_fontsOk = false;
    backend::Bind(device);
    g_dev = device;
    g_sw = sw, g_sh = sh;
    g_minPx = textfit::MinSize(static_cast<float>(sh));
    g_schemeK = SchemeK(g_minPx, sh); // (used only while a scheme stands: off, every path below as before)
    Grow();
    // the atlas never under the legibility floor (text clamped up to it would be drawn magnified - soft at 720p)
    if (!Fonts(std::max(textPx, static_cast<int>(ceilf(g_minPx)))))
        return false;
    g_floor = MinLayout(); // the fit rule steps down to the legibility floor itself (text_size 150 cut where 0.024 H fits;
                           // under a scheme the layout size drawn at the floor after its scale)
    g_fit.Bound(); // (no fit result is held across passes)
    for (Layer& l : g_layers)
        l.v.clear(), l.tex = nullptr;
    g_marks.clear();
    g_layers[LShape].tex = g_small.texture;
    g_layers[LTextSmall].tex = g_small.texture;
    g_layers[LTextBig].tex = g_big.texture;
    g_wu = g_small.whiteU, g_wv = g_small.whiteV;
    g_alpha = 1, g_ox = g_oy = 0;
    g_clipX0 = -1e30f, g_clipX1 = 1e30f;
    g_voice = kBody;
    PruneMarquees();
    return true;
}

int TextPx() { return g_fontsOk ? g_textPx : 0; }

bool MeasureAt(int textPx)
{
    // the same size as Begin's (its legibility floor), on the device the last pass bound (the fonts are managed textures)
    return g_dev && g_sh > 0 && Fonts(std::max(textPx, static_cast<int>(ceilf(g_minPx))));
}

void SetAlpha(float a) { g_alpha = Clampf(a, 0, 1); }
float Alpha() { return g_alpha; }
void SetOffset(float dx, float dy) { g_ox = dx, g_oy = dy; }

static u32 Faded(u32 argb)
{
    const u32 a = static_cast<u32>((argb >> 24) * g_alpha + 0.5f);
    return (a << 24) | (argb & 0xFFFFFF);
}
static u32 Mul(u32 argb) { return Faded(ShapeTone(argb)); }
static u32 MulWord(u32 argb) { return Faded(WordTone(argb)); } // (a word's; an icon's: it stands for one)

static void Push(Layer& l, float x, float y, u32 c, float u, float v)
{
    l.v.push_back({x + g_ox - 0.5f, y + g_oy - 0.5f, 0, 1, c, u, v});
}

// ---------------------------------------------------------------- the lint's recorder (hud2_kit.h Record)
static std::vector<Drawn>* g_rec = nullptr;
static int g_recDepth = 0; // kit calls inside kit calls: only the outermost records
static int g_recUnit = 0, g_recUnitNext = 0; // the current designed unit (RecUnit), the last id handed out
static const RecAllow* g_recAllow = nullptr;  // the innermost RecAllow scope begun while a list records
void Record(std::vector<Drawn>* out)
{
    g_rec = out, g_recTag = "", g_recDepth = 0, g_recUnit = 0, g_recUnitNext = 0, g_recAllow = nullptr;
}
std::vector<Drawn>* Recording() { return g_rec; }
RecAllow::RecAllow(int f, const char* o) : prev(g_recAllow)
{
    if (g_rec) // (the flags only while a pass records)
    {
        flags = f | (prev ? prev->flags : 0);
        owner = (f & kMayOverlap) && o ? o : (prev ? prev->owner : "");
        g_recAllow = this;
    }
}
RecAllow::~RecAllow() { g_recAllow = prev; }
static void (*g_tagSink)(const char*) = nullptr; // the design bench's part cuts (hud2_kit_backend.h SetTagSink)
static void (*g_lapSink)(const char*) = nullptr; // the HUD 2 profile's laps (hud2_kit_backend.h SetLapSink)
void SetTagSink(void (*sink)(const char* tag)) { g_tagSink = sink; }
void SetLapSink(void (*sink)(const char* tag)) { g_lapSink = sink; }
void RecordTag(const char* tag)
{
    g_recTag = tag ? tag : "";
    if (g_tagSink)
        g_tagSink(g_recTag);
    if (g_lapSink)
        g_lapSink(g_recTag);
}
RecUnit::RecUnit() : prev(g_recUnit)
{
    if (g_rec && !g_recUnit) // (ids only while a pass records: Record restarts them, nothing counts up between)
        g_recUnit = ++g_recUnitNext;
}
RecUnit::~RecUnit() { g_recUnit = prev; }
struct RecScope
{
    bool on, top;
    RecScope() : on(g_rec != nullptr), top(on && g_recDepth == 0)
    {
        if (on)
            ++g_recDepth;
    }
    ~RecScope()
    {
        if (on)
            --g_recDepth;
    }
};
static float AlphaOf(u32 argb) { return ((argb >> 24) / 255.0f) * g_alpha; }
static Drawn* Rec(char kind, float x0, float y0, float x1, float y1, float size, float alpha)
{
    if (!g_rec || alpha <= 0)
        return nullptr;
    Drawn d;
    d.kind = kind, d.x0 = x0 + g_ox, d.y0 = y0 + g_oy, d.x1 = x1 + g_ox, d.y1 = y1 + g_oy, d.size = size, d.alpha = alpha;
    d.tag = g_recTag, d.unit = g_recUnit;
    if (g_recAllow)
        d.allow = g_recAllow->flags, d.allowOwner = g_recAllow->owner;
    g_rec->push_back(std::move(d));
    return &g_rec->back();
}
static void RecArc(float cx, float cy, float r, float a0, float a1, float width, float alpha)
{
    if (a1 < a0)
        std::swap(a0, a1);
    // the box from the band (the centre line every <= 6 degrees, +- half the width)
    constexpr float kDeg = 3.14159265f / 180.0f;
    const int n = std::max(1, static_cast<int>(ceilf((a1 - a0) / 6.0f)));
    float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
    for (int i = 0; i <= n; ++i)
    {
        const float t = (a0 + (a1 - a0) * i / n) * kDeg, x = cx + r * cosf(t), y = cy + r * sinf(t);
        x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
    }
    const float h = width * 0.5f;
    if (Drawn* d = Rec('A', x0 - h, y0 - h, x1 + h, y1 + h, width, alpha))
        d->cx = cx + g_ox, d->cy = cy + g_oy, d->r = r, d->a0 = a0, d->a1 = a1, d->w = width;
}

// ---------------------------------------------------------------- shapes
void Tri(float x0, float y0, float x1, float y1, float x2, float y2, u32 argb)
{
    const u32 c = Mul(argb);
    if (!(c >> 24))
        return;
    Layer& l = g_layers[LShape];
    Push(l, x0, y0, c, g_wu, g_wv), Push(l, x1, y1, c, g_wu, g_wv), Push(l, x2, y2, c, g_wu, g_wv);
}

void Quad(const float xy[8], u32 argb)
{
    const u32 c = Mul(argb);
    if (!(c >> 24))
        return;
    Layer& l = g_layers[LShape];
    Push(l, xy[0], xy[1], c, g_wu, g_wv), Push(l, xy[2], xy[3], c, g_wu, g_wv), Push(l, xy[4], xy[5], c, g_wu, g_wv);
    Push(l, xy[0], xy[1], c, g_wu, g_wv), Push(l, xy[4], xy[5], c, g_wu, g_wv), Push(l, xy[6], xy[7], c, g_wu, g_wv);
}

void Rect(float x, float y, float w, float h, u32 argb)
{
    if (w <= 0 || h <= 0)
        return;
    const RecScope rs;
    if (rs.top)
        Rec('S', x, y, x + w, y + h, 0, AlphaOf(argb));
    const float q[8] = {x, y, x + w, y, x + w, y + h, x, y + h};
    Quad(q, argb);
}

void Grad(float x, float y, float w, float h, u32 tl, u32 tr, u32 br, u32 bl)
{
    tl = Mul(tl), tr = Mul(tr), br = Mul(br), bl = Mul(bl);
    if (!((tl | tr | br | bl) >> 24) || w <= 0 || h <= 0)
        return;
    Layer& l = g_layers[LShape];
    Push(l, x, y, tl, g_wu, g_wv), Push(l, x + w, y, tr, g_wu, g_wv), Push(l, x + w, y + h, br, g_wu, g_wv);
    Push(l, x, y, tl, g_wu, g_wv), Push(l, x + w, y + h, br, g_wu, g_wv), Push(l, x, y + h, bl, g_wu, g_wv);
}

void TriV(const float xy[6], const u32 argb[3])
{
    const u32 c[3] = {Mul(argb[0]), Mul(argb[1]), Mul(argb[2])};
    if (!((c[0] | c[1] | c[2]) >> 24))
        return;
    Layer& l = g_layers[LShape];
    for (int i = 0; i < 3; ++i)
        Push(l, xy[i * 2], xy[i * 2 + 1], c[i], g_wu, g_wv);
}

void Line(float x0, float y0, float x1, float y1, float width, u32 argb)
{
    const float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
    if (len < 0.01f)
        return;
    const RecScope rs;
    if (rs.top)
        Rec('S', std::min(x0, x1) - width * 0.5f, std::min(y0, y1) - width * 0.5f, std::max(x0, x1) + width * 0.5f,
            std::max(y0, y1) + width * 0.5f, 0, AlphaOf(argb));
    const float nx = -dy / len * width * 0.5f, ny = dx / len * width * 0.5f;
    const float q[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny};
    Quad(q, argb);
}

void Poly(const float* xy, int n, u32 argb)
{
    for (int i = 1; i + 1 < n; ++i)
        Tri(xy[0], xy[1], xy[i * 2], xy[i * 2 + 1], xy[i * 2 + 2], xy[i * 2 + 3], argb);
}

void Outline(const float* xy, int n, float width, u32 argb)
{
    const RecScope rs;
    if (rs.top && n > 0)
    {
        float x0 = xy[0], y0 = xy[1], x1 = xy[0], y1 = xy[1];
        for (int i = 1; i < n; ++i)
            x0 = std::min(x0, xy[i * 2]), x1 = std::max(x1, xy[i * 2]), y0 = std::min(y0, xy[i * 2 + 1]),
            y1 = std::max(y1, xy[i * 2 + 1]);
        Rec('S', x0 - width * 0.5f, y0 - width * 0.5f, x1 + width * 0.5f, y1 + width * 0.5f, 0, AlphaOf(argb));
    }
    for (int i = 0; i < n; ++i)
    {
        const int j = (i + 1) % n;
        // extend each edge by half the width so the corners close
        const float dx = xy[j * 2] - xy[i * 2], dy = xy[j * 2 + 1] - xy[i * 2 + 1];
        const float len = sqrtf(dx * dx + dy * dy);
        if (len < 0.01f)
            continue;
        const float ex = dx / len * width * 0.5f, ey = dy / len * width * 0.5f;
        Line(xy[i * 2] - ex, xy[i * 2 + 1] - ey, xy[j * 2] + ex, xy[j * 2 + 1] + ey, width, argb);
    }
}

void Arc(float cx, float cy, float r, float a0, float a1, float width, u32 argb)
{
    if (a1 < a0)
        std::swap(a0, a1);
    const RecScope rs;
    if (rs.top)
        RecArc(cx, cy, r, a0, a1, width, AlphaOf(argb));
    const int steps = std::max(1, static_cast<int>(ceilf((a1 - a0) / 6.0f)));
    const float ri = r - width * 0.5f, ro = r + width * 0.5f;
    constexpr float kDeg = 3.14159265f / 180.0f;
    float c0 = cosf(a0 * kDeg), s0 = sinf(a0 * kDeg);
    for (int i = 1; i <= steps; ++i)
    {
        const float a = (a0 + (a1 - a0) * i / steps) * kDeg, c1 = cosf(a), s1 = sinf(a);
        const float q[8] = {cx + c0 * ri, cy + s0 * ri, cx + c0 * ro, cy + s0 * ro,
                            cx + c1 * ro, cy + s1 * ro, cx + c1 * ri, cy + s1 * ri};
        Quad(q, argb);
        c0 = c1, s0 = s1;
    }
}

void Ring(float cx, float cy, float r, float width, u32 argb) { Arc(cx, cy, r, 0, 360, width, argb); }

void Disc(float cx, float cy, float r, u32 argb)
{
    const int steps = std::max(8, std::min(48, static_cast<int>(r * 0.8f)));
    constexpr float kTau = 6.2831853f;
    for (int i = 0; i < steps; ++i)
    {
        const float a0 = kTau * i / steps, a1 = kTau * (i + 1) / steps;
        Tri(cx, cy, cx + cosf(a0) * r, cy + sinf(a0) * r, cx + cosf(a1) * r, cy + sinf(a1) * r, argb);
    }
}

static u32 EmptyOf(u32 rgb)
{
    const u32 r = ((rgb >> 16) & 0xFF) / 5 + 14, g = ((rgb >> 8) & 0xFF) / 5 + 14, b = (rgb & 0xFF) / 5 + 22;
    return (r << 16) | (g << 8) | b;
}

void SegBar(float x, float y, float w, float h, float frac, u32 rgb, int n, float gap, bool right)
{
    if (n <= 0 || w <= 0)
        return;
    const RecScope rs;
    if (rs.top)
        Rec('S', x, y, x + w, y + h, 0, g_alpha);
    if (gap < 0)
        gap = std::max(2.0f, h * 0.28f);
    const float sw = (w - gap * (n - 1)) / n;
    const float lit = Clampf(frac, 0, 1) * n;
    const u32 empty = Argb(EmptyOf(rgb), 200 / 255.0f), full = Argb(rgb, 1);
    for (int i = 0; i < n; ++i)
    {
        const int k = right ? n - 1 - i : i;
        const float bx = x + k * (sw + gap);
        if (i < static_cast<int>(lit))
            Rect(bx, y, sw, h, full);
        else if (i < lit)
        {
            const float part = lit - static_cast<int>(lit);
            Rect(bx, y, sw, h, empty);
            if (right)
                Rect(bx + sw * (1 - part), y, sw * part, h, full);
            else
                Rect(bx, y, sw * part, h, full);
        }
        else
            Rect(bx, y, sw, h, empty);
    }
}

static float g_keyline = 0;
void SetArcKeyline(float px) { g_keyline = px; }

// The keyline under an arc's blocks: one dark arc, a little wider than they are.
static void Keyline(float cx, float cy, float r, float a0, float a1, float width)
{
    if (g_keyline > 0)
        Arc(cx, cy, r, a0, a1, width + 2 * g_keyline, Argb(kNavy, 0.6f));
}

void SegArcCentred(float cx, float cy, float r, float a0, float a1, float width, float frac, u32 rgb, int n, float gapDeg, u32 emptyRgb,
                   float emptyWidth)
{
    if (n <= 0)
        return;
    const float span = (a1 - a0) / n, ew = emptyWidth > 0 ? emptyWidth : width;
    const RecScope rs;
    if (rs.top)
        RecArc(cx, cy, r, a0 + gapDeg * 0.5f, a1 - gapDeg * 0.5f, std::max(width, ew), g_alpha);
    Keyline(cx, cy, r, a0 + gapDeg * 0.5f, a1 - gapDeg * 0.5f, std::max(width, ew));
    float lo = 0, hi = 0;
    promptfit::CentredLit(a0, a1, frac, lo, hi);
    for (int i = 0; i < n; ++i)
    {
        const float b0 = a0 + i * span + gapDeg * 0.5f, b1 = a0 + (i + 1) * span - gapDeg * 0.5f;
        const float l0 = std::max(b0, lo), l1 = std::min(b1, hi);
        if (l0 >= b1 || l1 <= b0 || l1 <= l0 || l0 > b0 || l1 < b1)
            Arc(cx, cy, r, b0, b1, ew, Argb(emptyRgb, 170 / 255.0f));
        if (l1 > l0)
            Arc(cx, cy, r, l0, l1, width, Argb(rgb, 1));
    }
}

void SegArc(float cx, float cy, float r, float a0, float a1, float width, float frac, u32 rgb, int n, float gapDeg,
            bool reverse, u32 emptyRgb, float emptyWidth)
{
    const float span = (a1 - a0) / n;
    const float ew = emptyWidth > 0 ? emptyWidth : width;
    const RecScope rs;
    Keyline(cx, cy, r, a0 + gapDeg * 0.5f, a1 - gapDeg * 0.5f, std::max(width, ew));
    // (the lint's record: the drawn extent - the first block starts half a gap after a0, the last ends half a gap before
    // a1; recording a0..a1 put two ring arcs 6 degrees apart where the drawn ones are 7.7 apart: UI_HUD2_PRESETS.md 6 item 3)
    if (rs.top && n > 0)
        RecArc(cx, cy, r, a0 + gapDeg * 0.5f, a1 - gapDeg * 0.5f, std::max(width, ew), g_alpha);
    for (int i = 0; i < n; ++i)
    {
        const int k = reverse ? n - 1 - i : i;
        const float b0 = a0 + k * span + gapDeg * 0.5f, b1 = a0 + (k + 1) * span - gapDeg * 0.5f;
        const bool lit = i < frac * n;
        Arc(cx, cy, r, b0, b1, lit ? width : ew, lit ? Argb(rgb, 1) : Argb(emptyRgb, 170 / 255.0f));
    }
}

// a plate's outline: the look's, its line inside the box, where the plate is cut at two opposite corners (one that hangs from an edge, or a
// plain field, keeps its own), else the cut box
static const std::vector<float>& PlateShape(float x0, float y0, float x1, float y1, float c, int corners)
{
    static std::vector<float> pts; // (kept for its room)
    if (g_looked && g_look.outline && (((corners & kTL) && (corners & kBR)) || ((corners & kTR) && (corners & kBL))) && x1 - x0 > 8 && y1 - y0 > 8)
    {
        const float u = g_sh / 1080.0f, in = 0.75f * u;
        pts = g_look.outline(x0 + in, y0 + in, x1 - in, y1 - in, u);
        if (pts.size() >= 6)
            return pts;
    }
    const float tl = (corners & kTL) ? c : 0, tr = (corners & kTR) ? c : 0, br = (corners & kBR) ? c : 0, bl = (corners & kBL) ? c : 0;
    pts = {x0 + tl, y0, x1 - tr, y0, x1, y0 + tr, x1, y1 - br, x1 - br, y1, x0 + bl, y1, x0, y1 - bl, x0, y0 + tl};
    return pts;
}
void PlateRim(float x0, float y0, float x1, float y1, float c, int corners, float width, u32 argb)
{
    const std::vector<float>& pts = PlateShape(x0, y0, x1, y1, c, corners);
    Outline(pts.data(), static_cast<int>(pts.size() / 2), g_looked ? std::max(1.0f, 1.5f * g_sh / 1080.0f) : width, argb);
}

void Plate(float x0, float y0, float x1, float y1, float c, int corners, float fill, u32 rim, float rimA, char accent,
           u32 accentRgb)
{
    const RecScope rs;
    if (rs.top)
        Rec('P', x0, y0, x1, y1, 0, g_alpha);
    const float tl = (corners & kTL) ? c : 0, tr = (corners & kTR) ? c : 0, br = (corners & kBR) ? c : 0,
                bl = (corners & kBL) ? c : 0;
    const std::vector<float>& pts = PlateShape(x0, y0, x1, y1, c, corners);
    Poly(pts.data(), static_cast<int>(pts.size() / 2), Argb(kGlass, fill));
    if (rimA > 0)
        PlateRim(x0, y0, x1, y1, c, corners, std::max(1.5f, g_sh * 0.0009f), Argb(rim, rimA));
    if (accent)
    {
        const float aw = g_sh * 0.003f;
        if (accent == 'l')
            Rect(x0, y0 + tl, aw, (y1 - bl) - (y0 + tl), Argb(accentRgb, 1));
        else if (accent == 'r')
            Rect(x1 - aw, y0 + tr, aw, (y1 - br) - (y0 + tr), Argb(accentRgb, 1));
        else if (accent == 't')
            Rect(x0 + tl, y0, (x1 - tr) - (x0 + tl), aw, Argb(accentRgb, 1));
        else if (accent == 'b')
            Rect(x0 + bl, y1 - aw, (x1 - br) - (x0 + bl), aw, Argb(accentRgb, 1));
    }
}

// ---------------------------------------------------------------- icons
bool Icon(flicons::Icon icon, float cx, float cy, float size, u32 argb, float angle)
{
    void* tex = nullptr;
    float uv[4];
    if (!backend::IconUv(icon, size, &tex, uv))
        return false;
    const u32 c = MulWord(argb);
    if (!(c >> 24))
        return true;
    if (g_rec && g_recDepth == 0)
        Rec('I', cx - size * 0.5f, cy - size * 0.5f, cx + size * 0.5f, cy + size * 0.5f, size, (c >> 24) / 255.0f);
    Layer& l = g_layers[size <= 64 * 1.1f ? LIconSmall : LIconBig];
    l.tex = tex;
    const float h = size * 0.5f, co = cosf(angle), si = sinf(angle);
    auto at = [&](float dx, float dy, float u, float v) { Push(l, cx + dx * co - dy * si, cy + dx * si + dy * co, c, u, v); };
    at(-h, -h, uv[0], uv[1]), at(h, -h, uv[2], uv[1]), at(h, h, uv[2], uv[3]);
    at(-h, -h, uv[0], uv[1]), at(h, h, uv[2], uv[3]), at(-h, h, uv[0], uv[3]);
    return true;
}

// ---- the NPC ships' outlines (GitHub 85): a source the HUD module sets (npcicons.*), none on the bench
static ShipUvFn g_shipUv = nullptr;
static ShipAskFn g_shipAsk = nullptr; // (the recorder's tape, while it records)
void SetShipSource(ShipUvFn fn) { g_shipUv = fn; }
void SetShipListener(ShipAskFn fn) { g_shipAsk = fn; }
static PassEndFn g_passEnd = nullptr; // (the pass recorder, while it records)
void SetPassListener(PassEndFn fn) { g_passEnd = fn; }

bool ShipIcon(u32 arch, float cx, float cy, float size, u32 argb)
{
    void* tex = nullptr;
    float uv[4];
    const int px = static_cast<int>(size + 0.5f);
    if (!arch || px < 4)
        return false;
    const bool answered = g_shipUv && g_shipUv(arch, px, &tex, uv) && tex;
    if (g_shipAsk)
        g_shipAsk(answered);
    if (!answered)
        return false;
    const u32 c = Mul(argb);
    if (!(c >> 24))
        return true;
    Layer& l = g_layers[LShip];
    if (l.tex && l.tex != tex)
        return false; // (one atlas per pass)
    l.tex = tex;
    // the cell at its own pixel size, its corner on a whole pixel: one texel per pixel, as it was baked
    const float x0 = std::floor(cx - px * 0.5f + 0.5f), y0 = std::floor(cy - px * 0.5f + 0.5f), x1 = x0 + px, y1 = y0 + px;
    Push(l, x0, y0, c, uv[0], uv[1]), Push(l, x1, y0, c, uv[2], uv[1]), Push(l, x1, y1, c, uv[2], uv[3]);
    Push(l, x0, y0, c, uv[0], uv[1]), Push(l, x1, y1, c, uv[2], uv[3]), Push(l, x0, y1, c, uv[0], uv[3]);
    return true;
}

bool ShipIconRows(u32 arch, float cx, float cy, float size, u32 argb, float ya, float yb)
{
    void* tex = nullptr;
    float uv[4];
    const int px = static_cast<int>(size + 0.5f);
    if (!arch || px < 4)
        return false;
    const bool answered = g_shipUv && g_shipUv(arch, px, &tex, uv) && tex;
    if (g_shipAsk)
        g_shipAsk(answered);
    if (!answered)
        return false;
    const u32 c = Mul(argb);
    // (as ShipIcon: the cell at its own pixel size, its corner on a whole pixel; then cut to the rows ya..yb)
    const float x0 = std::floor(cx - px * 0.5f + 0.5f), y0 = std::floor(cy - px * 0.5f + 0.5f), x1 = x0 + px, y1 = y0 + px;
    const float ta = std::max(y0, ya), tb = std::min(y1, yb);
    if (!(c >> 24) || tb <= ta)
        return true;
    Layer& l = g_layers[LShip];
    if (l.tex && l.tex != tex)
        return false; // (one atlas per pass)
    l.tex = tex;
    const float va = uv[1] + (uv[3] - uv[1]) * (ta - y0) / px, vb = uv[1] + (uv[3] - uv[1]) * (tb - y0) / px;
    Push(l, x0, ta, c, uv[0], va), Push(l, x1, ta, c, uv[2], va), Push(l, x1, tb, c, uv[2], vb);
    Push(l, x0, ta, c, uv[0], va), Push(l, x1, tb, c, uv[2], vb), Push(l, x0, tb, c, uv[0], vb);
    return true;
}

void RankMark(int tier, float cx, float cy, float size, u32 argb)
{
    if (tier < 1 || tier > 3)
        return;
    // open chevrons pointing up, stacked (146_ legend: tier 1 one, 2 two, 3 three), its proportions: 0.76 of the mark wide,
    // 0.30 high, stroke 0.13, a chevron every 0.25 (tier 3 spans 0.80 of the mark), the stack centred
    const float w = size * 0.38f, st = std::max(1.0f, size * 0.13f), h = size * 0.30f, gap = size * 0.25f;
    const float top = cy - (h + gap * (tier - 1)) * 0.5f;
    for (int i = 0; i < tier; ++i)
    {
        const float y = top + gap * i;
        Line(cx - w, y + h, cx, y, st, argb);
        Line(cx, y, cx + w, y + h, st, argb);
    }
}

// ---------------------------------------------------------------- text
static bool UseBig(float size) { return size > g_small.px * 1.1f; }

static float RawWidth(const render::Font& f, const std::wstring& s)
{
    float w = 0;
    for (wchar_t ch : s)
    {
        if (const render::Glyph* g = GlyphOf(f, ch))
            w += static_cast<float>(g->advance);
    }
    return w;
}
// kStyleTabular: the font's widest digit's advance (0: no digit in it)
static int DigitCell(const render::Font& f)
{
    int w = 0;
    for (wchar_t ch = L'0'; ch <= L'9'; ++ch)
        if (const render::Glyph* g = GlyphOf(f, ch))
            w = std::max(w, g->advance);
    return w;
}
static bool IsDigit(wchar_t ch) { return ch >= L'0' && ch <= L'9'; }
// RawWidth with every digit in its cell
static float TabWidth(const render::Font& f, const std::wstring& s)
{
    const int cell = DigitCell(f);
    float w = 0;
    for (wchar_t ch : s)
        if (const render::Glyph* g = GlyphOf(f, ch))
            w += static_cast<float>(cell > 0 && IsDigit(ch) ? cell : g->advance);
    return w;
}

// TextFrom's entries: the source it was composed from (compared, then copied into its kept capacity) and the tail.
struct Tail
{
    std::wstring src, out;
    int from = -1;
};
static Tail g_tails[kTailSlots + 1]; // (the last: the scratch for a slot out of range)

const std::wstring& TextFrom(int slot, const std::wstring& s, int from)
{
    Tail& t = g_tails[(slot >= 0 && slot < kTailSlots) ? slot : kTailSlots];
    if (from < 0)
        from = 0;
    if (static_cast<size_t>(from) > s.size())
        from = static_cast<int>(s.size());
    if (t.from != from || t.src != s)
    {
        t.src = s, t.from = from;
        t.out.assign(s, static_cast<size_t>(from), std::wstring::npos);
    }
    return t.out;
}

float TextWidth(const std::wstring& s, float size, float track, u32 style)
{
    if (!g_fontsOk || s.empty())
        return 0;
    size = Scaled(std::max(size, MinLayout())); // (the legibility floor: Text draws no smaller; a scheme's em)
    const bool big = UseBig(size);
    const render::Font& f = FontFor(big, size);
    if (style & kStyleTabular) // (not cached: a changing number would fill the cache; one pass over the string)
        return TabWidth(f, s) * size / f.px + track * size * (s.size() - 1);
    std::unordered_map<std::wstring, Widths>& widths = g_schemeOn ? g_vwidths[VoiceFor(size, big)] : g_widths;
    if (widths.size() > 2048)
        widths.clear();
    Widths& w = widths[s];
    float& raw = big ? w.bigW : w.smallW;
    if (raw < 0)
        raw = RawWidth(f, s);
    return raw * size / f.px + track * size * (s.size() - 1);
}

float TextFloor() { return g_floor; }

// The rule over one of the two fonts: each character's advance at the font's em, the ellipsis'.
static textfit::Result FitWith(const render::Font& f, const std::wstring& s, float size, float floor, float maxW,
                               float track)
{
    static std::vector<float> adv; // (grown once, reused)
    adv.resize(s.size());
    auto advance = [&](wchar_t ch)
    {
        const render::Glyph* g = GlyphOf(f, ch);
        return g ? static_cast<float>(g->advance) : 0.0f;
    };
    for (size_t i = 0; i < s.size(); ++i)
        adv[i] = advance(s[i]);
    // (a scheme's em is the layout size x its scale and lift: the font's px over that measures in layout sizes; 1 = as always)
    const float px = g_schemeOn ? static_cast<float>(f.px) / g_schemeK : static_cast<float>(f.px);
    return textfit::Fit(s, adv, advance(textfit::kEllipsis), px, size, floor, maxW, track);
}

const textfit::Result& FitText(const std::wstring& s, float size, float maxW, float track, float floor)
{
    if (floor < 0)
        floor = g_floor;
    size = std::max(size, MinLayout()), floor = std::max(floor, MinLayout()); // (never under the legibility floor)
    const bool big = UseBig(Scaled(size));
    const u32 key = SetKeyFor(big, Scaled(size));
    if (const textfit::Result* r = g_fit.Find(s, size, floor, maxW, track, (key << 1) | (big ? 1 : 0)))
        return *r;
    ++g_fitMisses;
    textfit::Result r;
    if (!g_fontsOk || s.empty())
        r.text = s, r.size = size;
    else
    {
        r = FitWith(FontFor(big, Scaled(size)), s, size, floor, maxW, track);
        if (UseBig(Scaled(r.size)) != big) // the size it lands on draws from the other font: measured in that one
            r = FitWith(FontFor(!big, Scaled(r.size)), s, size, floor, maxW, track);
    }
    // (Find again: FitWith may have queued a missing character, the key is the last Find's)
    g_fit.Find(s, size, floor, maxW, track, (key << 1) | (big ? 1 : 0));
    return g_fit.Put(std::move(r));
}

float TextFit(float x, float y, const std::wstring& s, float size, float maxW, u32 argb, Align align, float track,
              bool outline, float floor)
{
    const textfit::Result& r = FitText(s, size, maxW, track, floor);
    return Text(x, y, r.text, r.size, argb, align, track, outline);
}

// (the wrapped results per string / size / box / line count; cleared with the fit cache's bound)
struct Wrapped
{
    float size = 0;
    std::vector<std::wstring> lines;
};
static std::unordered_map<std::wstring, Wrapped> g_wrapped;

int FitLines(const std::wstring& s, float size, float maxW, float track, std::wstring* out, int maxLines, float& outSize)
{
    const textfit::Result& one = FitText(s, size, maxW, track);
    outSize = one.size;
    if (!one.cut || maxLines < 2)
    {
        out[0] = one.text;
        return 1;
    }
    const u32 setKey = SetKeyFor(UseBig(Scaled(std::max(size, MinLayout()))), Scaled(std::max(size, MinLayout()))); // (g_setId with no scheme)
    const wchar_t key[5] = {static_cast<wchar_t>(0x1F), static_cast<wchar_t>(setKey & 0xFFFF),
                            static_cast<wchar_t>(static_cast<int>(size * 4) & 0xFFFF),
                            static_cast<wchar_t>(static_cast<int>(maxW * 4) & 0xFFFF), static_cast<wchar_t>(maxLines)};
    if (g_wrapped.size() > 256)
        g_wrapped.clear();
    static std::wstring keyed; // (the text and its key, in one reused buffer: a frame's lookup allocates nothing)
    keyed.assign(s).append(key, 5);
    Wrapped& w = g_wrapped[keyed];
    if (w.lines.empty() || w.size != one.size)
    {
        // at the floor, word by word: each line takes the whole words that fit, the last line the rest by the rule
        const float z = one.size;
        w.size = z, w.lines.clear();
        size_t at = 0;
        while (static_cast<int>(w.lines.size()) < maxLines - 1)
        {
            size_t best = std::wstring::npos, sp = s.find(L' ', at);
            for (;;)
            {
                const size_t end = sp == std::wstring::npos ? s.size() : sp;
                if (TextWidth(s.substr(at, end - at), z, track) > maxW)
                    break;
                best = end;
                if (sp == std::wstring::npos)
                    break;
                sp = s.find(L' ', sp + 1);
            }
            if (best == std::wstring::npos) // not even the first word fits: the last line cuts it
                break;
            w.lines.push_back(s.substr(at, best - at));
            at = best;
            while (at < s.size() && s[at] == L' ')
                ++at;
            if (at >= s.size())
                break;
        }
        if (at < s.size())
            w.lines.push_back(FitText(s.substr(at), z, maxW, track, z).text);
    }
    const int n = std::min(maxLines, static_cast<int>(w.lines.size()));
    for (int i = 0; i < n; ++i)
        out[i] = w.lines[i];
    return n;
}

std::wstring Fit(const std::wstring& s, float size, float maxW, float track)
{
    return FitText(s, size, maxW, track, size).text; // (the floor = the size: cut only)
}

// A run's glyphs, each character looked up once (GlyphOf, in the string's order; nullptr where the font has none): the
// outline's four copies and the fill draw from the same array (Glyphs), so a run of n characters costs n lookups, not 5n.
// One array, reused: valid until the next RunGlyphs.
static const render::Glyph* const* RunGlyphs(const render::Font& f, const std::wstring& s)
{
    static std::vector<const render::Glyph*> run; // (grown once, reused)
    run.resize(s.size());
    for (size_t i = 0; i < s.size(); ++i)
        run[i] = GlyphOf(f, s[i]);
    return run.data();
}

// `slant` > 0: italic (hud2_kit.h kStyleItalic): each quad sheared about the baseline, a point h px above it moved
// slant x h px right; the advances unchanged. The clip cuts the upright box. `run`: the n glyphs RunGlyphs found.
// `cell` > 0 (kStyleTabular): each digit of `chars` (the run's characters) advances `cell` texels, its glyph centred in them.
static void Glyphs(Layer& l, const render::Font& f, float x, float yTop, const render::Glyph* const* run, size_t n, float k,
                   float track, u32 c, float slant = 0, const wchar_t* chars = nullptr, int cell = 0)
{
    const float base = yTop + f.ascent * k;
    float pen = x;
    for (size_t i = 0; i < n; ++i)
    {
        const render::Glyph* found = run[i];
        if (!found)
            continue;
        const render::Glyph& g = *found;
        const bool inCell = cell > 0 && chars && IsDigit(chars[i]);
        const float shift = inCell ? static_cast<float>((cell - g.advance) / 2) * k : 0.0f; // (whole texels: sharp at the font's size)
        if (g.w > 0)
        {
            // the quad is the glyph's inked box (fontraster.cpp) padded by one texel each side: the atlas holds 0 there
            // (2 texels between boxes, 1 before the first row and column), so the quad's border lies where the texture's
            // alpha is 0 and a pixel the border cuts gets the same value from every sample (multisampled; lane hddarken
            // scratch\determ route A: the unpadded border ran through ink)
            const float pu = f.texW > 0 ? 1.0f / f.texW : 0.0f, pv = f.texH > 0 ? 1.0f / f.texH : 0.0f, pk = f.texW > 0 ? k : 0.0f;
            const float gu0 = g.u0 - pu, gu1 = g.u1 + pu, v0 = g.v0 - pv, v1 = g.v1 + pv;
            float x0 = pen + shift + g.ox * k - pk, x1 = pen + shift + (g.ox + g.w) * k + pk, u0 = gu0, u1 = gu1;
            const float y0 = yTop + g.oy * k - pk, y1 = yTop + (g.oy + g.h) * k + pk;
            if (x1 > g_clipX0 && x0 < g_clipX1) // (the clip: TextMarquee's room; else unbounded)
            {
                const float qx0 = x0, qw = x1 - x0, du = gu1 - gu0;
                if (x0 < g_clipX0)
                    u0 = gu0 + du * (g_clipX0 - qx0) / qw, x0 = g_clipX0;
                if (x1 > g_clipX1)
                    u1 = gu0 + du * (g_clipX1 - qx0) / qw, x1 = g_clipX1;
                const float t = slant * (base - y0), b = slant * (base - y1); // (the top's and the foot's shift)
                if (u1 > g.u0 && u0 < g.u1) // (else the clip left only padding: nothing to draw)
                {
                    Push(l, x0 + t, y0, c, u0, v0), Push(l, x1 + t, y0, c, u1, v0), Push(l, x1 + b, y1, c, u1, v1);
                    Push(l, x0 + t, y0, c, u0, v0), Push(l, x1 + b, y1, c, u1, v1), Push(l, x0 + b, y1, c, u0, v1);
                }
            }
        }
        pen += (inCell ? cell : g.advance) * k + track * f.px * k;
    }
}

// The underline of a run drawn at pen x .. x + w on font `f` scaled by k (hud2_kit.h kStyleUnderline): the face's rule
// (its outline metrics; 1/8 em below the baseline and 1/16 em thick where it gives none), on the pixel grid, cut by the text
// clip, in the shapes layer (it lies under the glyphs, which it meets only at descenders, as GDI's does); with the text's
// navy outline when the text has one.
static void Underline(const render::Font& f, float x, float yTop, float w, float k, u32 c, bool outline)
{
    const float pos = f.underSize > 0 ? static_cast<float>(f.underPos) : -f.px / 8.0f;
    const float thick = f.underSize > 0 ? static_cast<float>(f.underSize) : f.px / 16.0f;
    const float y0 = floorf(yTop + (f.ascent - pos) * k + 0.5f), h = std::max(1.0f, floorf(thick * k + 0.5f));
    const float x0 = std::max(x, g_clipX0), x1 = std::min(x + w, g_clipX1);
    if (x1 <= x0)
        return;
    Layer& l = g_layers[LShape];
    auto box = [&](float a0, float b0, float a1, float b1, u32 col)
    {
        Push(l, a0, b0, col, g_wu, g_wv), Push(l, a1, b0, col, g_wu, g_wv), Push(l, a1, b1, col, g_wu, g_wv);
        Push(l, a0, b0, col, g_wu, g_wv), Push(l, a1, b1, col, g_wu, g_wv), Push(l, a0, b1, col, g_wu, g_wv);
    };
    if (outline)
    {
        const float o = std::max(1.0f, f.px * k * 0.06f);
        box(x0 - o, y0 - o, x1 + o, y0 + h + o, (static_cast<u32>((c >> 24) * 0.55f) << 24) | kNavy);
    }
    box(x0, y0, x1, y0 + h, c);
}

// Text without its record (Text records it; TextMarquee records its room instead); `snap` = onto the pixel grid at the
// font's own size (a scrolling text keeps its sub-pixel place: linear filtering draws it between pixels).
static float TextDraw(float x, float y, const std::wstring& s, float size, u32 argb, Align align, float track, bool outline,
                      bool snap, bool record, u32 style = 0)
{
    if (!g_fontsOk || s.empty())
        return 0;
    size = std::max(size, MinLayout()); // the legibility floor (text_size at its minimum, small screens)
    const float w = TextWidth(s, size, track, style);
    u32 c = MulWord(argb);
    if (!(c >> 24))
        return w;
    const float em = Scaled(size); // (= size with no scheme)
    const bool big = UseBig(em);
    const render::Font& f = g_schemeOn ? *g_vf[big ? 1 : 0][VoiceFor(em, big)] : big ? g_big : g_small;
    Layer& l = g_layers[big ? LTextBig : LTextSmall];
    const float k = em / f.px;
    if (align == Center)
        x -= w * 0.5f;
    else if (align == Right)
        x -= w;
    if (record && g_rec && g_recDepth == 0) // (a glyph's letter, a keycap's name: inside their call, not recorded)
        if (Drawn* d = Rec('T', x, y - size * 0.5f, x + w, y + size * 0.5f, size, (c >> 24) / 255.0f))
            d->text = s, d->cut = s.back() == textfit::kEllipsis ? 'E' : 0;
    float yTop = y - LineOver(f) * k;
    if (k > 0.98f && k < 1.02f) // at the font's own size: on the pixel grid (sharp as point sampling); a scrolling
    {                           // text only vertically
        if (snap)
            x = floorf(x + 0.5f);
        yTop = floorf(yTop + 0.5f);
    }
    const float slant = (style & kStyleItalic) && !f.italic ? kItalicSlant : 0.0f; // (an italic voice is slanted already)
    if (style & kStyleUnderline)
        Underline(f, x, yTop, w, k, c, outline);
    // the run's glyphs once; the outline's copies (all four, before the fill: their overlap stays as it was), the fill, bold
    const render::Glyph* const* run = RunGlyphs(f, s);
    const size_t n = s.size();
    const int cell = style & kStyleTabular ? DigitCell(f) : 0;
    if (outline)
    {
        const float o = std::max(1.0f, size * 0.06f);
        const u32 sc = (static_cast<u32>((c >> 24) * 0.55f) << 24) | kNavy;
        static const float kOff[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        for (const auto& d : kOff)
            Glyphs(l, f, x + d[0] * o, yTop + d[1] * o, run, n, k, track, sc, slant, s.c_str(), cell);
    }
    Glyphs(l, f, x, yTop, run, n, k, track, c, slant, s.c_str(), cell);
    if (style & kStyleBold) // (hud2_kit.h: the ink widened to the right, the left edge kept)
        Glyphs(l, f, x + std::max(1.0f, kBoldSmear * size), yTop, run, n, k, track, c, slant, s.c_str(), cell);
    return w;
}

float Text(float x, float y, const std::wstring& s, float size, u32 argb, Align align, float track, bool outline, u32 style)
{
    return TextDraw(x, y, s, size, argb, align, track, outline, true, true, style);
}

VoiceUsed VoiceAt(float size)
{
    VoiceUsed u;
    u.voice = g_voice;
    if (!g_schemeOn || !g_fontsOk)
        return u;
    u.em = Scaled(std::max(size, MinLayout()));
    const bool big = UseBig(u.em);
    u.voice = VoiceFor(u.em, big, &u.quietAsBody);
    const render::Font& f = *g_vf[big ? 1 : 0][u.voice];
    const render::Font& b = big ? g_big : g_small;
    u.set = fldl::SetName(f.face, f.px, f.weight, f.italic);
    u.capPx = b.px > 0 ? g_capH[big ? 1 : 0] * u.em / b.px : 0;
    return u;
}

bool TextInk(const std::wstring& s, float size, float& top, float& bottom, bool outline)
{
    top = bottom = 0;
    if (!g_fontsOk || s.empty())
        return false;
    size = std::max(size, MinLayout()); // (as TextDraw)
    const float em = Scaled(size);
    const render::Font& f = FontFor(UseBig(em), em);
    const float k = em / f.px, yTop = -LineOver(f) * k;
    bool any = false;
    for (wchar_t ch : s)
    {
        const render::Glyph* g = GlyphOf(f, ch);
        if (!g || g->w <= 0 || g->h <= 0)
            continue;
        const float y0 = yTop + g->oy * k, y1 = y0 + g->h * k;
        top = any ? std::min(top, y0) : y0, bottom = any ? std::max(bottom, y1) : y1, any = true;
    }
    if (any && outline)
    {
        const float o = std::max(1.0f, size * 0.06f);
        top -= o, bottom += o;
    }
    return any;
}

// Text along a circle (hud2_kit.h): each glyph's quad turned to stand upright on the circle at its own place, its advance
// measured along the circle at radius r (the text's middle line), the glyph's centre on its angle.
static void TextArcRun(float cx, float cy, float r, float angle, const std::wstring& s, float size, u32 c, Align align, float track,
                       const render::Glyph* const*& run);
float TextArc(float cx, float cy, float r, float angle, const std::wstring& s, float size, u32 argb, Align align, float track, bool outline)
{
    if (!g_fontsOk || s.empty() || r < 1)
        return 0;
    size = std::max(size, MinLayout());
    const u32 c = MulWord(argb);
    const render::Glyph* const* run = nullptr; // (the run's glyphs, looked up by the first copy that draws: RunGlyphs)
    if (outline && (c >> 24)) // (Text's navy outline: the run four times, a pixel or 6 % of the size off each corner)
    {
        const float o = std::max(1.0f, size * 0.06f);
        const u32 sc = (static_cast<u32>((c >> 24) * 0.55f) << 24) | kNavy;
        static const float kOff[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        for (const auto& d : kOff)
            TextArcRun(cx + d[0] * o, cy + d[1] * o, r, angle, s, size, sc, align, track, run);
    }
    TextArcRun(cx, cy, r, angle, s, size, c, align, track, run);
    return TextWidth(s, size, track);
}
static void TextArcRun(float cx, float cy, float r, float angle, const std::wstring& s, float size, u32 c, Align align, float track,
                       const render::Glyph* const*& run)
{
    const float w = TextWidth(s, size, track);
    if (!(c >> 24))
        return;
    const float em = Scaled(size); // (= size with no scheme)
    const bool big = UseBig(em);
    const render::Font& f = g_schemeOn ? *g_vf[big ? 1 : 0][VoiceFor(em, big)] : big ? g_big : g_small;
    Layer& l = g_layers[big ? LTextBig : LTextSmall];
    const float k = em / f.px;
    float pen = align == Center ? -w * 0.5f : align == Right ? -w : 0.0f; // (along the circle, from `angle`)
    const float yTop = -LineOver(f) * k;                                  // (across: from the middle line, down = inward)
    // (each quad padded by one texel each side as Glyphs pads it: its border where the atlas's alpha is 0)
    const float pu = f.texW > 0 ? 1.0f / f.texW : 0.0f, pv = f.texH > 0 ? 1.0f / f.texH : 0.0f, pk = f.texW > 0 ? k : 0.0f;
    if (!run) // (every copy draws on the same font: the size decides it)
        run = RunGlyphs(f, s);
    for (size_t i = 0; i < s.size(); ++i)
    {
        const render::Glyph* found = run[i];
        if (!found)
            continue;
        const render::Glyph& g = *found;
        if (g.w > 0)
        {
            const float x0 = pen + g.ox * k - pk, x1 = pen + (g.ox + g.w) * k + pk, y0 = yTop + g.oy * k - pk,
                        y1 = yTop + (g.oy + g.h) * k + pk, mid = (x0 + x1) / 2;
            const float u0 = g.u0 - pu, u1 = g.u1 + pu, v0 = g.v0 - pv, v1 = g.v1 + pv;
            const float a = angle + mid / r, ux = sinf(a), uy = -cosf(a), tx = cosf(a), ty = sinf(a); // (out, along)
            const float px = cx + r * ux, py = cy + r * uy;
            auto at = [&](float lx, float ly, float u, float v) { Push(l, px + (lx - mid) * tx - ly * ux, py + (lx - mid) * ty - ly * uy, c, u, v); };
            at(x0, y0, u0, v0), at(x1, y0, u1, v0), at(x1, y1, u1, v1);
            at(x0, y0, u0, v0), at(x1, y1, u1, v1), at(x0, y1, u0, v1);
        }
        pen += g.advance * k + track * f.px * k;
    }
}

// The game's captions, measured on the Options screen's siblings at 4K (the page button's caption, options_page.cpp): Agency FB Regular, 72 px em = 0.0333 H, its capitals centred on the
// button, a dark shadow down-right. Their own atlas (g_caption), built the first time one is drawn: only the main menu asks.
static void* g_captionDev = nullptr;
static bool CaptionFont()
{
    const int px = std::max(8, static_cast<int>(g_sh * 0.0333f + 1.5f)); // (+1.5: the game's rasteriser rounds up at small sizes)
    if (g_caption.px == px && g_caption.texture && g_captionDev == g_dev)
        return true;
    const bool game = backend::GameFont();
    if (!backend::BuildFont(g_caption, game ? backend::LabelFace() : L"Segoe UI", px, game ? 400 : 600, Chars()))
        return false;
    g_captionDev = g_dev;
    return true;
}

float GameCaption(float x, float y, const std::wstring& s, u32 argb, Align align, float size)
{
    if (!g_fontsOk || s.empty())
        return 0;
    if (!CaptionFont())
        return Text(x, y, s, size > 0 ? size : g_sh * 0.0333f, argb, align); // (fails closed: the HUD's face)
    const render::Font& f = g_caption;
    const float k = size > 0 ? size / f.px : 1.0f;
    const float w = RawWidth(f, s) * k;
    const u32 c = MulWord(argb);
    if (!(c >> 24))
        return w;
    g_layers[LTextCaption].tex = f.texture;
    if (align == Center)
        x -= w * 0.5f;
    else if (align == Right)
        x -= w;
    float capTop = f.ascent * 0.25f, capH = f.ascent * 0.75f;
    const auto it = f.glyphs.find(L'F');
    if (it != f.glyphs.end() && it->second.h > 0)
        capTop = static_cast<float>(it->second.oy), capH = static_cast<float>(it->second.h);
    const float yTop = y - (capTop + capH * 0.5f) * k;
    if (g_rec && g_recDepth == 0)
        if (Drawn* d = Rec('T', x, y - capH * k * 0.5f, x + w, y + capH * k * 0.5f, f.px * k, (c >> 24) / 255.0f))
            d->text = s, d->cut = s.back() == textfit::kEllipsis ? 'E' : 0;
    const float o = std::max(1.0f, g_sh * 0.0012f);
    const render::Glyph* const* run = RunGlyphs(f, s); // (once: the shadow and the face)
    Glyphs(g_layers[LTextCaption], f, x + o, yTop + o, run, s.size(), k, 0, (static_cast<u32>((c >> 24) * 0.75f) << 24));
    Glyphs(g_layers[LTextCaption], f, x, yTop, run, s.size(), k, 0, c);
    return w;
}

// The marquee (core\game\marquee.h; the maintainer, 31 Oct 2026, HUD 2 decision 1): the fit rule first; a text it would cut
// draws in full, clipped to its room [bx, bx + maxW], moved by the marquee's offset at this moment (its clock: since the
// text first showed, MarqueeClockOf), the ellipsis at the clip's edge with its alpha. Recorded for the lint as ONE text
// whose box is the room (never the full text: nothing is drawn outside it) - the lint sees the same box at every moment.
void TextClipped(float x, float y, const std::wstring& s, float size, float clipX0, float clipX1, u32 argb, u32 style)
{
    if (g_rec && g_recDepth == 0 && g_fontsOk && !s.empty()) // (the part inside the room; the drawing below is unchanged)
    {
        const float z = std::max(size, MinLayout()), w = TextWidth(s, z), a = std::max(x, clipX0), b = std::min(x + w, clipX1);
        if (b > a)
            if (Drawn* d = Rec('T', a, y - z * 0.5f, b, y + z * 0.5f, z, AlphaOf(argb)))
                d->text = s, d->cut = 'C';
    }
    const float cx0 = g_clipX0, cx1 = g_clipX1;
    g_clipX0 = clipX0, g_clipX1 = clipX1;
    TextDraw(x, y, s, std::max(size, MinLayout()), argb, Left, 0, false, false, false, style);
    g_clipX0 = cx0, g_clipX1 = cx1;
}

static const marquee::Timing kMarquee{};
float TextMarquee(float x, float y, const std::wstring& s, float size, float maxW, u32 argb, Align align, float track,
                  bool outline, float floor)
{
    const textfit::Result& r = FitText(s, size, maxW, track, floor);
    if (!r.cut || !g_fontsOk || maxW < 1.0f || s.empty())
        return Text(x, y, r.text, r.size, argb, align, track, outline);
    const float z = std::max(r.size, MinLayout());
    const float bx = align == Center ? x - maxW * 0.5f : align == Right ? x - maxW : x;
    static const std::wstring kEll(1, textfit::kEllipsis);
    const float textW = TextWidth(s, z, track), ellW = TextWidth(kEll, z, track);
    if (marquee::JustOver(textW, maxW, ellW))
        return Text(x, y, s, z, argb, align, track, outline);
    // the cut form's prefix (its whole characters before the ellipsis): its width without the ellipsis and the track
    // gap before it
    const float prefixW = r.text.size() > 1 ? std::max(0.0f, r.width - ellW - track * z) : 0.0f;
    const marquee::Frame f = marquee::At(kMarquee, textW, maxW, prefixW, ellW,
                                         marquee::Speed(kMarquee, static_cast<float>(g_sh), z, g_floor),
                                         MarqueeClockOf(s, z, maxW));
    const RecScope rs; // (the parts inside draw without records: the room is the record)
    if (rs.top)
        if (Drawn* d = Rec('T', bx, y - z * 0.5f, bx + maxW, y + z * 0.5f, z, AlphaOf(argb)))
            d->text = s, d->cut = 'M';
    auto fade = [&](float a)
    {
        const u32 al = static_cast<u32>((argb >> 24) * Clampf(a, 0, 1) + 0.5f);
        return (al << 24) | (argb & 0xFFFFFF);
    };
    const float cx0 = g_clipX0, cx1 = g_clipX1;
    g_clipX0 = bx, g_clipX1 = bx + f.clip;
    TextDraw(bx - f.offset, y, s, z, fade(f.alpha), Left, track, outline, false, false);
    if (f.ellipsis > 0.004f)
    {
        g_clipX1 = bx + maxW;
        TextDraw(bx + f.clip + track * z, y, kEll, z, fade(f.alpha * f.ellipsis), Left, track, outline, false, false);
    }
    g_clipX0 = cx0, g_clipX1 = cx1;
    return maxW;
}

// A glyph's mark (its letter inside the button's shape): sized by the shape, not text - exempt from the legibility floor
// (clamped up it would leave its ring).
static void Mark(float cx, float cy, const wchar_t* s, float size, u32 argb)
{
    const float keep = g_minPx;
    g_minPx = 0;
    Text(cx, cy, s, size, argb, Center, 0, false);
    g_minPx = keep;
}

// ---------------------------------------------------------------- glyphs and keycaps
static const wchar_t* PillLabel(glyphs::Family f, glyphs::Id id)
{
    const bool one = f == glyphs::Family::PlayStation || f == glyphs::Family::Steam; // (the L1 / R1 names)
    switch (id)
    {
    case glyphs::LB: return one ? L"L1" : f == glyphs::Family::Nintendo ? L"L" : L"LB";
    case glyphs::RB: return one ? L"R1" : f == glyphs::Family::Nintendo ? L"R" : L"RB";
    case glyphs::LT: return one ? L"L2" : f == glyphs::Family::Nintendo ? L"ZL" : L"LT";
    case glyphs::RT: return one ? L"R2" : f == glyphs::Family::Nintendo ? L"ZR" : L"RT";
    default: return nullptr;
    }
}

static float GlyphWidthOf(glyphs::Family f, glyphs::Id id, float h) { return PillLabel(f, id) ? h * 1.3f : h; }
float GlyphWidth(glyphs::Id id, float h) { return GlyphWidthOf(glyphs::Current(), id, h); }
float GlyphWidth(const GlyphStyle& style, glyphs::Id id, float h) { return GlyphWidthOf(style.family, id, h); }

static void Chamfered(float cx, float cy, float w, float h, float c, float width, u32 argb, u32 fill)
{
    const float x0 = cx - w * 0.5f, x1 = cx + w * 0.5f, y0 = cy - h * 0.5f, y1 = cy + h * 0.5f;
    const float pts[16] = {x0 + c, y0, x1 - c, y0, x1, y0 + c, x1, y1 - c, x1 - c, y1, x0 + c, y1, x0, y1 - c, x0, y0 + c};
    if (fill >> 24)
        Poly(pts, 8, fill);
    Outline(pts, 8, width, argb);
}

// `fam` the pad family, `coloured` glyph_look's coloured look on HUD 2's surface, `faceColours` the face marks in the
// family's colours (glyphs::LookOf, FaceColoursOf: the host's reads or a caller's GlyphStyle)
static void GlyphOf(glyphs::Family fam, bool coloured, bool faceColours, glyphs::Id id, float cx, float cy, float h, u32 argb,
                    bool hold)
{
    const RecScope rs;
    if (rs.top)
    {
        const float hw = std::max(GlyphWidthOf(fam, id, h) * 0.5f, hold ? h * 0.65f : 0.0f), hh = hold ? h * 0.65f : h * 0.5f;
        if (Drawn* d = Rec('G', cx - hw, cy - hh, cx + hw, cy + hh, h, AlphaOf(argb)))
            d->glyph = static_cast<int>(id);
    }
    argb = KeyTone(argb);
    const float a = (argb >> 24) / 255.0f;
    const u32 rgb = argb & 0xFFFFFF;
    const float r = h * 0.46f, lw = std::max(1.5f, h * 0.075f);
    const u32 body = Argb(0x0D0B1A, 0.75f * a);
    // glyph_look: the face marks take their family colour (faceColours), and the coloured look also gives the D-pad's
    // pressed arm the atlas's light; sizes, positions and the rest stay HUD 2's
    const u32 mark = faceColours && glyphs::FaceRgb(fam, id) ? Argb(glyphs::FaceRgb(fam, id), a) : argb;
    // the face button's ring shares its mark's colour where its family's buttons have one (glyphs::OutlineRgb), so it
    // dims with the mark; the hold ring outside stays in the caller's colour
    const u32 ring = faceColours && glyphs::OutlineRgb(fam, id) ? mark : argb;
    const u32 arm = coloured ? Argb(glyphs::kPressedArm, a) : argb;
    auto letter = [&](const wchar_t* s, float k) { Mark(cx, cy, s, h * k, argb); };
    if (const wchar_t* pill = PillLabel(fam, id))
    {
        Chamfered(cx, cy, h * 1.3f, h * 0.78f, h * 0.2f, lw, argb, body);
        letter(pill, 0.46f);
    }
    else if ((id >= glyphs::DU && id <= glyphs::DR) || id == glyphs::COUNT)
    {
        // the D-pad: a plus, the arm lit
        const float t = h * 0.17f, e = h * 0.46f;
        const float pts[24] = {cx - t, cy - e, cx + t, cy - e, cx + t, cy - t, cx + e, cy - t, cx + e, cy + t, cx + t, cy + t,
                               cx + t, cy + e, cx - t, cy + e, cx - t, cy + t, cx - e, cy + t, cx - e, cy - t, cx - t, cy - t};
        Poly(pts, 12, body);
        Outline(pts, 12, lw, argb);
        if (id != glyphs::COUNT)
        {
            const float dx = id == glyphs::DL ? -1.0f : id == glyphs::DR ? 1.0f : 0.0f;
            const float dy = id == glyphs::DU ? -1.0f : id == glyphs::DD ? 1.0f : 0.0f;
            const float ax = cx + dx * (e + t) * 0.5f, ay = cy + dy * (e + t) * 0.5f;
            const float hw = dx != 0 ? (e - t) * 0.5f - lw : t - lw, hh = dy != 0 ? (e - t) * 0.5f - lw : t - lw;
            Rect(ax - hw, ay - hh, hw * 2, hh * 2, arm);
        }
    }
    else
    {
        Disc(cx, cy, r, body);
        Ring(cx, cy, r - lw * 0.5f, lw, ring);
        switch (id)
        {
        case glyphs::A:
        case glyphs::B:
        case glyphs::X:
        case glyphs::Y:
            if (fam == glyphs::Family::PlayStation)
            {
                const float s = r * 0.42f, w2 = std::max(1.5f, h * 0.07f);
                if (id == glyphs::A)
                    Line(cx - s, cy - s, cx + s, cy + s, w2, mark), Line(cx - s, cy + s, cx + s, cy - s, w2, mark);
                else if (id == glyphs::B)
                    Ring(cx, cy, s, w2, mark);
                else if (id == glyphs::X)
                {
                    const float q[8] = {cx - s, cy - s, cx + s, cy - s, cx + s, cy + s, cx - s, cy + s};
                    Outline(q, 4, w2, mark);
                }
                else
                {
                    const float q[6] = {cx, cy - s * 1.1f, cx + s * 1.05f, cy + s * 0.75f, cx - s * 1.05f, cy + s * 0.75f};
                    Outline(q, 3, w2, mark);
                }
            }
            else
            {
                static const wchar_t* kXbox[4] = {L"A", L"B", L"X", L"Y"};
                static const wchar_t* kNin[4] = {L"B", L"A", L"Y", L"X"};
                Mark(cx, cy, (fam == glyphs::Family::Nintendo ? kNin : kXbox)[id], h * 0.56f, mark);
            }
            break;
        case glyphs::LS:
        case glyphs::L3: letter(L"L", 0.52f); break;
        case glyphs::RS:
        case glyphs::R3: letter(L"R", 0.52f); break;
        case glyphs::VIEW:
        {
            const float s = r * 0.36f, w2 = std::max(1.2f, h * 0.06f);
            const float b1[8] = {cx - s * 1.1f, cy - s * 0.9f, cx + s * 0.5f, cy - s * 0.9f, cx + s * 0.5f, cy + s * 0.5f,
                                 cx - s * 1.1f, cy + s * 0.5f};
            Outline(b1, 4, w2, argb);
            Rect(cx - s * 0.5f, cy - s * 0.3f, s * 1.6f, s * 1.3f, argb);
            break;
        }
        case glyphs::MENU:
        {
            const float s = r * 0.42f, w2 = std::max(1.2f, h * 0.065f);
            for (int i = -1; i <= 1; ++i)
                Line(cx - s, cy + i * s * 0.6f, cx + s, cy + i * s * 0.6f, w2, argb);
            break;
        }
        default: break;
        }
    }
    if (hold) // the broken outer ring: hold this button
        for (int k = 0; k < 4; ++k)
            Arc(cx, cy, h * 0.62f, -60.0f + k * 90.0f, -10.0f + k * 90.0f, std::max(1.5f, h * 0.06f), Argb(rgb, a * 0.9f));
    (void)rgb;
}

void Glyph(glyphs::Id id, float cx, float cy, float h, u32 argb, bool hold)
{
    const glyphs::Family fam = glyphs::Current();
    GlyphOf(fam, glyphs::LookFor(true) == glyphs::Look::Coloured, glyphs::FaceColours(fam), id, cx, cy, h, argb, hold);
}

void Glyph(const GlyphStyle& style, glyphs::Id id, float cx, float cy, float h, u32 argb, bool hold)
{
    GlyphOf(style.family, glyphs::LookOf(style.look, true) == glyphs::Look::Coloured, glyphs::FaceColoursOf(style.look, style.family),
            id, cx, cy, h, argb, hold);
}

float Keycap(const std::wstring& name, float cx, float cy, float h, u32 argb, bool measure, bool tight)
{
    argb = KeyTone(argb);
    if (tight) // the dense panels' keycap (hud2_kit.h): the name at the floor, the cap 1.2 x the name, no lip margin
    {
        const float ts = promptfit::KeycapTightNameSize(h, std::max(0.024f * g_sh, g_minPx)), hc = ts * 1.2f;
        const float w = promptfit::KeycapTightWidth(TextWidth(name, ts, 0.04f), ts); // (the layout tests' numbers)
        if (measure)
            return w;
        const RecScope rs;
        if (rs.top)
            if (Drawn* d = Rec('K', cx - w * 0.5f, cy - hc * 0.5f, cx + w * 0.5f, cy + hc * 0.5f, ts, AlphaOf(argb)))
                d->text = name;
        const float a = (argb >> 24) / 255.0f;
        const float lw = std::max(1.5f, hc * 0.07f);
        Chamfered(cx, cy, w, hc, hc * 0.18f, lw, argb, Argb(0x0D0B1A, 0.75f * a));
        Rect(cx - w * 0.5f + hc * 0.18f, cy + hc * 0.5f - lw * 0.5f, w - hc * 0.36f, lw, Argb(argb & 0xFFFFFF, a * 0.6f));
        Text(cx, cy - hc * 0.03f, name, ts, argb, Center, 0.04f, false);
        return w;
    }
    // the key's name never under the 0.024 H text floor (UI_HUD2.md 1.9; the round 3 critique measured ~10 px keycaps):
    // the cap grows around it (promptfit.h KeycapNameSize / KeycapHeight / KeycapWidth: the layout tests' same numbers)
    const float ts = promptfit::KeycapNameSize(name.size(), h, static_cast<float>(g_sh));
    const float w = promptfit::KeycapWidth(TextWidth(name, ts, 0.04f), name.size(), h, static_cast<float>(g_sh));
    h = promptfit::KeycapHeight(name.size(), h, static_cast<float>(g_sh));
    if (measure)
        return w;
    const RecScope rs;
    if (rs.top)
        if (Drawn* d = Rec('K', cx - w * 0.5f, cy - h * 0.43f, cx + w * 0.5f, cy + h * 0.43f, ts, AlphaOf(argb)))
            d->text = name;
    const float a = (argb >> 24) / 255.0f;
    const float lw = std::max(1.5f, h * 0.07f);
    Chamfered(cx, cy, w, h * 0.86f, h * 0.18f, lw, argb, Argb(0x0D0B1A, 0.75f * a));
    // the key's lower lip (a keycap, not a button)
    Rect(cx - w * 0.5f + h * 0.18f, cy + h * 0.43f - lw * 0.5f, w - h * 0.36f, lw, Argb(argb & 0xFFFFFF, a * 0.6f));
    Text(cx, cy - h * 0.03f, name, ts, argb, Center, 0.04f, false);
    return w;
}

// ---------------------------------------------------------------- the pass

void SetKeepDestAlpha() { g_keepDestAlpha = true; }

void Mark(const char* name)
{
    MarkAt m;
    m.name = name;
    for (int li = 0; li < LCount; ++li)
        m.counts[li] = static_cast<u32>(g_layers[li].v.size());
    g_marks.push_back(m);
}
const std::vector<MarkAt>& Marks() { return g_marks; }
OpenPass PassNow() { return {g_layers, g_sw, g_sh, g_keepDestAlpha}; }
const std::wstring& AddedChars()
{
    static std::wstring o;
    o.clear();
    EachFont([](const render::Font& f) {
        for (const wchar_t c : f.chars + f.asks)
            if (Chars().find(c) == std::wstring::npos && o.find(c) == std::wstring::npos)
                o += c;
    });
    return o;
}

// ---------------------------------------------------------------- the pass dump (hud2_kit.h DumpPasses)
static FILE* g_dumpTxt = nullptr;
static FILE* g_dumpBin = nullptr;
static int g_dumpLeft = 0, g_dumpPass = 0;

static void DumpClose()
{
    if (g_dumpTxt)
        fclose(g_dumpTxt);
    if (g_dumpBin)
        fclose(g_dumpBin);
    g_dumpTxt = g_dumpBin = nullptr;
    g_dumpLeft = 0;
}

std::string DumpPasses(const std::string& path, int passes)
{
    DumpClose();
    if (passes <= 0)
        return "kitdump off";
    if (fopen_s(&g_dumpTxt, path.c_str(), "wb") != 0 || fopen_s(&g_dumpBin, (path + ".bin").c_str(), "wb") != 0)
    {
        DumpClose();
        return "kitdump: cannot write " + path;
    }
    g_dumpLeft = passes, g_dumpPass = 0;
    return "kitdump: the next " + std::to_string(passes) + " passes -> " + path + " (+ .bin)";
}

// One pass as End is about to submit it: per layer its vertex count, its texture by role and an FNV-1a 64 of its
// vertices (text); the vertices themselves (binary: per layer u32 layer, role, count, then 28-byte vertices).
static void DumpPass()
{
    auto role = [](const void* t) -> u32
    {
        return !t ? 0 : t == g_small.texture ? 1 : t == g_big.texture ? 2 : t == g_caption.texture ? 3 : 4;
    };
    static const char* const kRoles[] = {"none", "small", "big", "caption", "other"};
    fprintf(g_dumpTxt, "pass %d kitpass=%u size=%dx%d keepDestAlpha=%d", g_dumpPass, g_frames, g_sw, g_sh,
            g_keepDestAlpha ? 1 : 0);
    for (int li = 0; li < LCount; ++li)
    {
        const Layer& l = g_layers[li];
        unsigned long long h = 1469598103934665603ull;
        const u8* b = reinterpret_cast<const u8*>(l.v.data());
        for (size_t i = 0; i < l.v.size() * sizeof(Vertex); ++i)
            h = (h ^ b[i]) * 1099511628211ull;
        const u32 head[3] = {static_cast<u32>(li), role(l.tex), static_cast<u32>(l.v.size())};
        fprintf(g_dumpTxt, " | L%d n=%u tex=%s h=%016llx", li, head[2], kRoles[head[1]], h);
        fwrite(head, sizeof head, 1, g_dumpBin);
        if (!l.v.empty())
            fwrite(l.v.data(), sizeof(Vertex), l.v.size(), g_dumpBin);
    }
    fputc('\n', g_dumpTxt);
    ++g_dumpPass;
    if (--g_dumpLeft <= 0)
        DumpClose();
}

void End()
{
    if (g_dumpLeft > 0)
        DumpPass();
    u32 verts = 0;
    for (const Layer& l : g_layers)
        verts += static_cast<u32>(l.v.size());
    g_lastVerts = verts, g_lastCalls = 0;
    {
        const unsigned long long finds = render::GlyphMapFinds();
        g_lastLookups = static_cast<u32>(g_glyphLookups - g_lookupsAtEnd), g_lastMapFinds = static_cast<u32>(finds - g_mapFindsAtEnd);
        g_lookupsAtEnd = g_glyphLookups, g_mapFindsAtEnd = finds;
    }
    ++g_frames;
    if (g_dev && verts)
    {
        if (g_passEnd)
            g_passEnd(); // (the pass recorder: the pass as Submit draws it, still open)
        perf::Scope ps("kit.Submit"); // (the back end's part: the states, the draw calls; log.h)
        backend::Submit(g_layers, LAll, g_sw, g_sh, g_keepDestAlpha, g_lastCalls); // the six draw calls and the ships' outlines
        g_keepDestAlpha = false;
    }
}

void Shutdown()
{
    DumpClose();
    backend::FreeFont(g_small);
    backend::FreeFont(g_big);
    backend::FreeFont(g_caption);
    for (FontSet& s : g_spares)
        backend::FreeFont(s.smallFont), backend::FreeFont(s.bigFont);
    for (auto& set : g_vfont)
        for (render::Font& f : set)
            backend::FreeFont(f);
    g_schemeOn = false;
    g_fontsOk = false;
    for (FontSet& s : g_spares)
        s.ok = false, s.widths.clear(), s.fit.Clear();
    for (Layer& l : g_layers)
        std::vector<Vertex>().swap(l.v);
    g_widths.clear();
    g_fit.Clear();
}

static std::string FaceA()
{
    std::string s;
    for (wchar_t c : g_small.face)
        s += c == L' ' ? '_' : c < 128 ? static_cast<char>(c) : '?';
    return s.empty() ? "-" : s;
}

unsigned long long GlyphLookups(unsigned long long* mapFinds)
{
    if (mapFinds)
        *mapFinds = render::GlyphMapFinds();
    return g_glyphLookups;
}

std::string Status()
{
    std::ostringstream o;
    o << "kit fonts=" << g_small.px << "/" << g_big.px << "px builds=" << g_fontBuilds << " verts=" << g_lastVerts
      << " calls=" << g_lastCalls << " glyphs=" << g_lastLookups << " (map " << g_lastMapFinds << ")" << " widths=" << g_widths.size() << " fits=" << g_fit.Size() << " fitMisses=" << g_fitMisses
      << " floor=" << static_cast<int>(g_floor + 0.5f) << "px face=" << FaceA() << " chars=" << Chars().size() << " added=";
    for (wchar_t ch : AddedChars())
    {
        char b[12];
        sprintf_s(b, "U+%04X ", static_cast<unsigned>(ch));
        o << b;
    }
    return o.str();
}
} // namespace hud2kit
