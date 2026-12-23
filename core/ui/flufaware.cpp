// FLUF awareness (flufaware.h).
#include "ui/flufaware.h"

#include "fluf_rules.h"
#include "game/hostcalls.h"
#include "log.h"
#include "ui/ease.h"

#include <sstream>

namespace flufaware
{
namespace
{
HudFluf g_state = {};
HudFlufExtra g_extra = {};
bool g_haveExtra = false; // bus v5 and the extras belong to this snapshot
std::string g_lastNames;
u32 g_frame = 0;
float g_dt = 0;
std::string g_lastStatus;
int g_lastPolicy = -1;
u8 g_lastKinds = 0;
struct DimState
{
    float value = 1;
    u32 frame = 0;
};
DimState g_dims[SlotCount];
// TEST ONLY (`fluf stage`, default off): one window laid beside FLUF's own, so what yields to FLUF's windows is seen without FLUF
HudFlufWindow g_stage = {};
void Staged()
{
    if (g_stage.rect.x1 > g_stage.rect.x0 && g_state.count < kHudFlufMax)
        g_state.win[g_state.count++] = g_stage, g_state.kinds |= 1u << g_stage.kind;
}

const HudBus* Bus()
{
    if (!hostcalls::g.GetHudBus)
        return nullptr;
    const HudBus* bus = hostcalls::g.GetHudBus();
    return bus && bus->ReadFluf && bus->SetFlufPolicy ? bus : nullptr;
}

const char* KindName(u8 k)
{
    switch (k)
    {
    case FlufPalette: return "palette";
    case FlufWindow: return "options/status";
    case FlufMap: return "map";
    case FlufDebug: return "debug";
    case FlufToast: return "toast";
    case FlufOther: return "other";
    default: return "?";
    }
}

std::string Kinds(u8 kinds)
{
    std::string s;
    for (u8 k = FlufPalette; k <= FlufOther; ++k)
        if (kinds & (1u << k))
            s += (s.empty() ? "" : ", ") + std::string(KindName(k));
    return s.empty() ? "none" : s;
}
} // namespace

void Update(float dt, int policy)
{
    ++g_frame;
    g_dt = dt;
    const HudBus* bus = Bus();
    if (!bus)
    {
        g_state = {};
        g_haveExtra = false;
        return Staged();
    }
    bus->SetFlufPolicy(policy);
    HudFluf f = {};
    bus->ReadFluf(&f);
    g_state = f;
    g_haveExtra = bus->ReadFlufExtra && bus->ReadFlufExtra(&g_extra);
    // every window by its ImGui name once per change (which window a palette command opened, and whether it takes input)
    {
        std::string names;
        for (int i = 0; g_haveExtra && i < f.count && i < kHudFlufMax; ++i)
            names += (names.empty() ? "" : ", ") + std::string(g_extra.win[i].name) + " (" + KindName(f.win[i].kind) +
                     (fluf::TakesInput(f, &g_extra, i) ? ", input" : "") +
                     (g_extra.win[i].closeX >= 0 ? ", close button" : "") + (g_extra.win[i].focused ? ", focused" : "") +
                     ")";
        if (names != g_lastNames)
        {
            g_lastNames = names;
            Log("fluf: windows %s", names.empty() ? "none" : names.c_str());
        }
    }
    if (f.present && (g_lastStatus != f.status || g_lastPolicy != policy))
    {
        g_lastStatus = f.status, g_lastPolicy = policy;
        Log("fluf: %s; fluf_windows %d (%s)", f.status, policy,
            policy == 0 ? "ignore: co-residency only, keys still yield to FLUF's text box"
            : policy == 1 ? "FLUF's player windows are keep-outs, the pad drives them"
                          : "every FLUF window incl. its developer windows is a keep-out");
    }
    if (f.kinds != g_lastKinds) // open / close of a kind: one line (the harness and A3 read it)
    {
        Log("fluf: open %s%s", Kinds(f.kinds).c_str(), f.textInput ? " (text input)" : "");
        g_lastKinds = f.kinds;
    }
    Staged();
}

std::string Command(std::istream& in)
{
    std::string verb, off;
    if (!(in >> verb))
        return Describe();
    HudFlufWindow w = {};
    w.kind = FlufWindow, w.mouse = 1;
    const bool rect = verb == "stage" && (in >> w.rect.x0 >> w.rect.y0 >> w.rect.x1 >> w.rect.y1) && w.rect.x1 > w.rect.x0 && w.rect.y1 > w.rect.y0;
    if (!rect && (in.clear(), verb != "stage" || !(in >> off) || off != "off"))
        return "usage: fluf | fluf stage <x0> <y0> <x1> <y1> [toast] (TEST ONLY: a window there, shares of the screen; toast: one that "
               "takes no mouse) | fluf stage off\n";
    if (std::string kind; rect && in >> kind && kind == "toast")
        w.kind = FlufToast, w.mouse = 0;
    g_stage = rect ? w : HudFlufWindow{};
    return rect ? "fluf: a staged window from the next frame on (TEST ONLY)\n" : "fluf: no staged window\n";
}

const HudFluf& State() { return g_state; }
bool Present() { return g_state.present != 0; }
bool TextInput() { return g_state.present && g_state.textInput; }
bool PaletteOpen() { return (g_state.kinds & (1u << FlufPalette)) != 0; }

bool HoldsKeys() { return fluf::HoldsKeys(g_state); }
bool OwnsPad() { return fluf::OwnsPad(g_state, g_haveExtra ? &g_extra : nullptr); }
bool InputWindowOpen()
{
    if (!g_state.present)
        return false;
    if (g_state.textInput || g_state.palette)
        return true;
    for (int i = 0; i < g_state.count && i < kHudFlufMax; ++i)
        if (fluf::TakesInput(g_state, g_haveExtra ? &g_extra : nullptr, i))
            return true;
    return false;
}

bool CloseTarget(bool& byEscape, float& fx, float& fy, std::string& name)
{
    const HudFlufExtra* x = g_haveExtra ? &g_extra : nullptr;
    const int i = fluf::CloseTarget(g_state, x);
    byEscape = fluf::CloseByEscape(g_state, x, i);
    fx = fy = -1;
    name = i >= 0 && x ? x->win[i].name : "";
    if (i < 0)
        return false;
    if (!byEscape)
        fx = x->win[i].closeX, fy = x->win[i].closeY;
    return true;
}

bool WindowOpen(const std::string& name)
{
    for (int i = 0; g_haveExtra && i < g_state.count && i < kHudFlufMax; ++i)
        if (name == g_extra.win[i].name)
            return true;
    return false;
}

bool Meets(float x0, float y0, float x1, float y1, float W, float H)
{
    if (x1 <= x0 || y1 <= y0 || W <= 0 || H <= 0)
        return false;
    for (int i = 0; i < g_state.count && i < kHudFlufMax; ++i)
    {
        const HudRect& r = g_state.win[i].rect;
        if (r.x0 * W < x1 && r.x1 * W > x0 && r.y0 * H < y1 && r.y1 * H > y0)
            return true;
    }
    return false;
}

float Dim(Slot slot, float x0, float y0, float x1, float y1, float W, float H)
{
    if (slot < 0 || slot >= SlotCount)
        return 1;
    DimState& d = g_dims[slot];
    if (d.frame != g_frame) // once per frame per slot
    {
        d.frame = g_frame;
        d.value = uiease::Under(d.value, Meets(x0, y0, x1, y1, W, H), g_dt);
    }
    return d.value;
}

void KeepOuts(float W, float H, void (*add)(float, float, float, float, void*), void* ctx)
{
    for (int i = 0; add && i < g_state.count && i < kHudFlufMax; ++i)
    {
        const HudRect& r = g_state.win[i].rect;
        add(r.x0 * W, r.y0 * H, r.x1 * W, r.y1 * H, ctx);
    }
}

std::string Describe()
{
    std::ostringstream o;
    if (!Bus())
        return "fluf: no bus\n";
    const HudFluf& f = g_state;
    o << "present=" << int(f.present) << " build=" << (f.build[0] ? f.build : "-") << " policy=" << int(f.policy)
      << " frame=" << f.frame << " textInput=" << int(f.textInput) << " mouseOver=" << int(f.mouseOver)
      << " ownsPad=" << OwnsPad() << " palette=" << int(f.palette) << " holdsKeys=" << HoldsKeys()
      << " extra=" << g_haveExtra << "\nstatus: " << f.status << "\nopen: " << Kinds(f.kinds) << "\n";
    for (int i = 0; i < f.count && i < kHudFlufMax; ++i)
    {
        const HudRect& r = f.win[i].rect;
        char line[128];
        _snprintf_s(line, sizeof(line), _TRUNCATE, "  %s mouse=%d rect=%.3f,%.3f-%.3f,%.3f\n", KindName(f.win[i].kind),
                    f.win[i].mouse, r.x0, r.y0, r.x1, r.y1);
        o << line;
        if (g_haveExtra && i < g_extra.count)
        {
            const HudFlufWindowExtra& e = g_extra.win[i];
            char more[128];
            _snprintf_s(more, sizeof(more), _TRUNCATE, "    name='%s' input=%d focused=%d close=%.3f,%.3f\n", e.name,
                        fluf::TakesInput(f, &g_extra, i), e.focused, e.closeX, e.closeY);
            o << more;
        }
    }
    return o.str();
}
} // namespace flufaware
