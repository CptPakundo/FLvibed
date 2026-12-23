// FLvibed design bench - HUD 2's game-free core as a library of its own (audit 321_ section 6, unit B6: "edit, save, test
// in seconds"). The flight HUD's frame, parts, target, cue and the keyboard form's clickable parts
// (modules\hud\src\hud2_frame.cpp, hud2_parts.cpp, hud2_target.cpp, hud2_cue.cpp, hud2_click_draw.cpp) and the holographic
// reticle's arch (reticle_view.cpp, since U-G), files tools\test\module_lint.py BENCH_CORE holds game-free, are linked into build\bench\flbench_hud2.dll, not into flbench.exe.
// The program reaches them through this table only (core_proxy.cpp defines hud2::StepStart ... DrawUnder in the program
// as calls through it), so `flbench serve` can build the library again when one of its sources is saved and load the
// new one while it runs (hot.cpp), with no restart: what the server holds (the records read, the kit's fonts and
// atlases, the window's state) stays.
//
// The library draws with the program's draw kit: its calls into hud2kit (and Log) are imported from flbench.exe, which
// exports exactly those (build.cmd bench writes build\bench\flbench.def from the objects: core\exports.ps1). So there is
// one kit, one font cache and one atlas whichever library is loaded. A library is never unloaded (the kit may hold its
// clock function and the strings it was handed): each build is loaded from its own folder and stays until the program
// ends.
//
// What makes a library safe to load into a program built from other sources: the table's version and size, and the
// layout print (LayoutPrint below), every member's place and size in every struct the two sides hand each other,
// computed in both from the same field lists (hud2_state_io.h Fields). A library whose print is not the program's is
// refused: the structs changed, the program must be built again (hot.cpp then runs the full build).
#pragma once
#include "../../../modules/hud/src/hud2_state_io.h"

#include <cstdint>
#include <string>
#include <vector>

namespace benchcore
{
// v1: the six entries the program calls (dumpbin of the objects, 22 Nov 2026: hud2::StepStart, Step, Relayout,
// KitTextPx, Draw, DrawUnder are all the program takes from the five sources); v2: the live constants (core\ui\tune.h);
// v3: the holographic reticle's arch (reticle_view.cpp in the library since U-G: reticleview::Settle and Build are all the
// program takes from it - the sweep's arch subject, the situations' --arch, the arch timelines and the server's arch picture)
// v4: the arch's frame as the game's host builds it between Step and Draw (hud2_frame.h ArchWanted, ArchBuild: the replay)
// v5: the arch's pattern pictures (reticleview::Settings::pictures, List::pictures: the structs passed grew)
// v9: PX4's stress scene through the holo panel kit (px4_scene.h Build: bench studio U7; v6 to v8 are lane archtone's)
// v11: PX4's compact rows, the consumables' plates and the arch's outline (px4scene::In grew: compact, cons, keys, arch; v10
// is lane archtone's, v12 lane sphere's: the lead's numbers, 2 Dec)
// v14: PX4's round 3 (px4scene::In grew: layout, tight, dpad, label, line, outlines; v13 is lane px4live's)
// v10: lane archtone's arch: List::Pictured::clear (a picture laid over what is under it, not only added), ::gain (the
// still grain's mask gain, its own entry beside the bursts'); reticleview::Settings::dress (the arch's dress,
// modules\hud\src\arch_dress.h: the structs passed grew); reticlelook::Tile::trace (motiftrace::Trace: a look picture's
// motif as shapes or a material's field, core\game\screens\motif_trace.h), archdress::Motif::trace, material, minStrokePx,
// contrastMin, drawTex, drawLib, drawTile (a traced motif), reticleview::Out::motifCells, motifDrawn (the cells each band's
// traced motif drew in)
// v18: lane archtone's v10 on main's v14 (v15 is lane u12's, v16 lane px4live's, v17 lane benchlogic's: the lead's numbers, 2 Dec)
// v20: lane archtone3's rules for a picture nobody has seen (motiftrace::Trace grew: form and its measures, Element::
// cornered; motiftrace::Lay - a blob the soft glow, a long shape along the cell, the legibility test; reticleview::Out::
// motifSaid: what each band's motif drew in its first cell)
// v21: PX4's round 4 (px4scene::In grew: r4, icons, iconU, longNames, cutWhole; px4panels::Opts with them) (lane
// px4compact4's v20, the lead's number at the sync, 2 Dec)
// v22: PX4's lean drawing (px4scene::In::lean; holopanel::Out grew: lean, atlas - lane px4lean, on px4compact4's v21)
// v24: the card's raster retained (px4scene::In::gpu and mask, px4panels::Opts::gpu; holopanel::Out grew: mesh - lane
// gpuraster; its Mesh the frame's alphas since 3 Dec; the lane's v23, renumbered at the sync onto main's v23)
// v25: the arch's kept list (reticleview::Out grew: reuse, kept, version, key - lane archmesh; its v24, renumbered at the
// sync onto main's v24)
// v26: the clock on the device (holopanel::Clock grew: gpu; Layer grew: life; Out grew: life - lane px4clock)
// v27: the arch's frame takes the bench's pattern pictures and dress (hud2::ArchBuild grew: pictures, dress - lane holodress)
// v29: HUD 2's new renderer in the library (lane hotcore, 9 Dec 2026: modules\hud\src\h2\*.cpp and h2_lib.cpp): `flbench core`
// (h2Main) and the Live place's model text answered (liveJson, liveText) - text in and out, no struct of the renderer crosses,
// so the program includes none of its headers and the layout print below does not change for them
// v30: the arch's frame without v27's two (only the old flight drawer passed them - lane onepath)
// v31: the threat sphere's prototype gone with its four entries (v12, v19, v23, v28: HUD 2's renderer draws the sphere)
// v32: the command's pictures held in the caller's process (h2Held: the Design place and the sheet, no child process); the
// Live place's picture drawn as the command draws, with the install (liveJson grew it: WP2 step 2c, lane dock)
// v33: PX4's stress scene gone (v9 to v26's px4scene and holopanel entries with it)
constexpr int kApiVersion = 33;

struct Api
{
    int version = 0;
    int size = 0;
    const char* layout = nullptr; // LayoutText(): the library's
    const char* built = nullptr; // when the library was compiled (__DATE__ __TIME__)
    hud2::Phase (*stepStart)(const hud2::FrameHost&, const hud2::FrameIn&, hud2::FrameState&, hud2::StartOut&) = nullptr;
    void (*step)(const hud2::FrameHost&, const hud2::FrameIn&, hud2::FrameState&, hud2::StepOut&) = nullptr;
    void (*relayout)(const hud2::FrameHost&, const hud2::PartsIn&, const hud2::SubsIn&, float, float, bool, hud2::FrameState&) = nullptr;
    int (*kitTextPx)(float, float) = nullptr;
    void (*draw)(const hud2::FrameHost&, const hud2::DrawIn&, hud2::FrameState&) = nullptr;
    void (*drawUnder)(const hud2::FrameState&, const bool[2]) = nullptr;
    // the live constants (FLV_TUNE_F): how many, one by its index (its name, file as the compiler spelled it, line, the
    // value written in the source, the value in force), set one, all back to their written values
    int (*tuneCount)() = nullptr;
    bool (*tuneAt)(int, const char**, const char**, int*, float*, float*) = nullptr;
    bool (*tuneSet)(int, float) = nullptr;
    void (*tuneReset)() = nullptr;
    // the arch (reticle_view.h Settle, Build)
    void (*archSettle)(reticleview::State&, const reticlemodel::Model&, const reticleview::Settings&, const reticleview::Clock&) = nullptr;
    void (*archBuild)(const reticlemodel::Model&, const reticlelook::Look*, const reticleview::Size&, const reticleview::Settings&,
                      const reticleview::Clock&, float, reticleview::State&, reticleview::Out&) = nullptr;
    // the arch's frame (hud2_frame.h ArchWanted, ArchBuild)
    bool (*archWanted)(const reticlemodel::Model&, const hud2::DrawIn&, hud2::FrameState&, int, int, double, reticleview::Out&) = nullptr;
    void (*archFrame)(const reticlemodel::Model&, const reticlelook::Look*, const hud2::DrawIn&, hud2::FrameState&, int, int, double,
                      reticleview::Out&) = nullptr;
    // HUD 2's new renderer (h2_lib.cpp): `flbench core` whole (its arguments; its exit code), its pictures' run held in this
    // process (h2core.cpp Held: the arguments after `core`, what it would print; its exit code), the Live place's model text
    // read and answered as the window's JSON (drawn with the install) or as text (live.h ModelJson, ModelText)
    int (*h2Main)(int, char**) = nullptr;
    int (*h2Held)(const std::vector<std::string>&, std::string&) = nullptr;
    bool (*liveJson)(const std::string&, bool, const std::string&, const std::string&, std::string&, std::string&) = nullptr;
    bool (*liveText)(const std::string&, bool, std::string&, std::string&) = nullptr;
};

// ---- the layout print: per struct the two sides share, every listed member's offset from the struct's start, its size
// and its kind, walked by the same Fields lists the record reader and writer use (so a member the lists hold cannot move
// unseen), with the struct's sizeof; then the FNV-1a 64 of that text. FrameHost has no field list: its members are listed
// here (function pointers).
struct Places
{
    static constexpr bool kSets = false, kFills = false;
    std::string out;
    const unsigned char *base = nullptr, *end = nullptr; // the struct walked (a vector's element: its own)
    // A list may hand a stand-in for a member written by meaning (a local copy: its address is not in the struct; the
    // member itself is named by note()): its place is "@", its own members' places from its own start.
    void At(const char* k, const void* p, size_t n, char kind)
    {
        const auto* c = static_cast<const unsigned char*>(p);
        out += (k ? k : "") + std::string(":") + kind + (c >= base && c < end ? std::to_string(c - base) : std::string("@")) + "/" +
               std::to_string(n) + ";";
    }
    template <class T, class F> void Inside(T& x, F f)
    {
        const auto* c = reinterpret_cast<const unsigned char*>(&x);
        if (c >= base && c < end)
            return f();
        const unsigned char *kb = base, *ke = end;
        base = c, end = c + sizeof(T);
        f();
        base = kb, end = ke;
    }
    template <class T> std::enable_if_t<std::is_arithmetic_v<T> || std::is_enum_v<T>> operator()(const char* k, T& x)
    {
        At(k, &x, sizeof(T), std::is_floating_point_v<T> ? 'f' : std::is_enum_v<T> ? 'e' : 'i');
    }
    void operator()(const char* k, std::string& x) { At(k, &x, sizeof x, 's'); }
    void operator()(const char* k, std::wstring& x) { At(k, &x, sizeof x, 'w'); }
    template <class T> std::enable_if_t<std::is_class_v<T> && !hud2state::kIsText<T>> operator()(const char* k, T& x)
    {
        using hud2state::Fields; // (the lists; a struct's own namespace's by argument lookup)
        At(k, &x, sizeof(T), '{');
        Inside(x, [&] { Fields(*this, x); });
        out += "}";
    }
    template <class T, size_t N> void operator()(const char* k, T (&a)[N])
    {
        At(k, &a, sizeof a, '[');
        Inside(a, [&] { (*this)(nullptr, a[0]); });
        out += "]";
    }
    template <class T> void operator()(const char* k, std::vector<T>& x)
    {
        At(k, &x, sizeof x, 'v');
        auto e = std::make_unique<T>(); // (the element's places, from its own start)
        const unsigned char *kb = base, *ke = end;
        base = reinterpret_cast<const unsigned char*>(e.get()), end = base + sizeof(T);
        (*this)(nullptr, *e);
        base = kb, end = ke;
        out += ">";
    }
    template <class T, class F> void group(const char* k, T& x, F f)
    {
        At(k, &x, sizeof(T), '{');
        Inside(x, [&] { f(*this, x); });
        out += "}";
    }
    template <class T> void note(T& x) { At("note", &x, sizeof(T), 'n'); }
    void fail(const char*, const char*) {}
};

template <class T> void PlacesOf(const char* name, std::string& out)
{
    auto x = std::make_unique<T>();
    Places p;
    p.base = reinterpret_cast<const unsigned char*>(x.get()), p.end = p.base + sizeof(T);
    p.out = std::string(name) + "=" + std::to_string(sizeof(T)) + "{";
    using hud2state::Fields;
    Fields(p, *x);
    out += p.out + "}\n";
}

inline std::string LayoutText()
{
    std::string o = "benchcore " + std::to_string(kApiVersion) + "\n";
    PlacesOf<hud2::FrameIn>("FrameIn", o);
    PlacesOf<hud2::DrawIn>("DrawIn", o);
    PlacesOf<hud2::FrameState>("FrameState", o);
    PlacesOf<hud2::PartsIn>("PartsIn", o);
    PlacesOf<hud2::SubsIn>("SubsIn", o);
    PlacesOf<hud2::StartOut>("StartOut", o);
    PlacesOf<hud2::StepOut>("StepOut", o);
    PlacesOf<hud2::ViewBack>("ViewBack", o);
    hud2::FrameHost h;
    const auto* b = reinterpret_cast<const unsigned char*>(&h);
    auto at = [&](const char* k, const void* p, size_t n) { o += std::string(k) + ":" + std::to_string(static_cast<const unsigned char*>(p) - b) + "/" + std::to_string(n) + ";"; };
    o += "FrameHost=" + std::to_string(sizeof h) + "{";
    at("tickMs", &h.tickMs, sizeof h.tickMs), at("tickMs64", &h.tickMs64, sizeof h.tickMs64), at("seconds", &h.seconds, sizeof h.seconds);
    at("typing", &h.typing, sizeof h.typing), at("typeBlock", &h.typeBlock, sizeof h.typeBlock), at("hotStart", &h.hotStart, sizeof h.hotStart);
    at("hotRect", &h.hotRect, sizeof h.hotRect), at("hotHovered", &h.hotHovered, sizeof h.hotHovered), at("preset", &h.preset, sizeof h.preset);
    o += "}\nPreset=" + std::to_string(sizeof(uimeta::hud2p::Preset)) + "\n";
    // the arch's: its facts and carried state by their field lists (the State's geometry is a note there: its size here),
    // the rest it is handed or hands back by size (no field lists; a header both sides include changes them, and that
    // change builds the whole bench anyway: hot.cpp)
    PlacesOf<reticlemodel::Model>("ArchModel", o);
    PlacesOf<reticleview::State>("ArchState", o);
    o += "ArchSizes=" + std::to_string(sizeof(reticleview::Geometry)) + "," + std::to_string(sizeof(reticleview::Size)) + "," +
         std::to_string(sizeof(reticleview::Settings)) + "," + std::to_string(sizeof(reticleview::Clock)) + "," +
         std::to_string(sizeof(reticleview::Metrics)) + "," + std::to_string(sizeof(reticleview::Out)) + "," +
         std::to_string(sizeof(reticleview::List)) + "," + std::to_string(sizeof(reticleview::Text)) + "," +
         std::to_string(sizeof(reticlelook::Look)) + "\n";
    return o;
}

// FNV-1a 64 of LayoutText(), 16 hex digits
inline std::string LayoutPrint()
{
    const std::string t = LayoutText();
    uint64_t h = 1469598103934665603ull;
    for (unsigned char c : t)
        h = (h ^ c) * 1099511628211ull;
    char b[17];
    snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(h));
    return b;
}

// ---- the program's side (core_proxy.cpp)
// The library in use: loaded at the first call (build\bench\flbench_hud2.dll beside the program, or the one Use named).
// Fails closed: a missing or refused library ends the program with exit 5 and the reason (a draw with no core cannot
// answer anything).
const Api& Current();
// Load the library at `dll` and use it from the next call; false and the reason when it does not load or is refused
// (its version, size or layout print is not the program's). The one in use stays then.
bool Use(const std::string& dll, std::string& why);
// The library in use: its path, its build time, how many have been loaded in this run (1 = the first).
std::string CurrentPath();
int Generation();

// The live constants of the library in use (FLV_TUNE_F), each named "tune.<name>@<file>:<line>" with the file relative
// to the FLvibed folder ('/' between folders): the name a draw's `layout` line and Keep take.
struct Tune
{
    std::string id, name, file;
    int line = 0, index = 0;
    float written = 0, value = 0;
};
std::vector<Tune> Tunes(const std::string& root);
// One set for the next draws (false: no such constant in the library in use); every one back to its written value.
bool SetTune(const std::string& root, const std::string& id, float value, std::string& why);
void ResetTunes();
} // namespace benchcore
