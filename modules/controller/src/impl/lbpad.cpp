// The LB layer on the pad (lbpad.h): whether it runs, what it offers, the shoulders.
#include "lbpad.h"

#include "clock.h"
#include "controller.h"
#include "device.h"
#include "gamepad.h"
#include "settings.h"
#include "controller_internal.h"
#include "game/events.h"
#include "game/fl.h"
#include "game/hudinfo.h"
#include "game/space.h"
#include "picker.h"
#include "ui/uiopt.h"
#include "ui/views.h"
#include "wgroups.h"
#include "wgroups_rules.h"
#include "wheel.h"

#include <sstream>

// (ASCII only: the build reads the sources as cp1252)
namespace lbpad
{
using ctl::g_table;

static lbmod::Offer g_offer;
static lbmod::Facts g_facts;
static presets::Table g_layer;
static bool g_was[glyphs::kAllCount] = {};
static bool g_spent = false; // the modifier did something during this press: its release opens nothing, the hints stay away

// whether the target has parts to step through: read as it is chosen, then twice a second (a part may be shot off)
static bool HasParts(u32 target)
{
    static u32 of = 0;
    static double next = 0;
    static bool has = false;
    if (const double now = flclock::WallSec(); target != of || now >= next)
    {
        static std::vector<space::SubPart> parts;
        of = target, next = now + 0.5, has = target && space::SubtargetParts(target, parts) && !parts.empty();
    }
    return has;
}
// what the game says this frame (the wheel's own reads: wheel.cpp Build, controller_flight.cpp Action::WeaponGroup)
static lbmod::Facts ReadFacts()
{
    lbmod::Facts f;
    const u32 tid = fl::TargetId();
    f.target = tid != 0, f.parts = HasParts(tid);
    if (tid)
        for (const space::Contact& c : space::Contacts()) // (per-frame memo: space.h)
            if (c.id == tid)
            {
                f.shipTarget = c.ship;
                break;
            }
    const int active = hudinfo::ActiveWeaponGroup();
    const unsigned guns = wgroups::GroupsWithGuns();
    f.otherGroup = guns != 0 && wgroups::NextGroup(guns, active >= 1 ? active : 1) != active;
    for (const space::Weapon& w : space::PlayerWeapons())
        f.disruptor = f.disruptor || w.cruiseDisruptor;
    f.autopilot = views::ApPresent();
    f.order = views::ApOrderHint(tid);
    f.hud2 = views::HudActive();
    f.hudFades = uiopt::Get().hudFade != 0;
    return f;
}

static bool g_factsRead = false;
const lbmod::Facts& FactsNow()
{
    if (!g_factsRead)
        g_facts = ReadFacts(), g_factsRead = true;
    return g_facts;
}

// The layer's button: the one held, else the live table's first; COUNT none
static glyphs::Id ModifierOf(const bool down[glyphs::kAllCount])
{
    if (down[g_offer.modifier] && bindings::IsModifier(g_table, static_cast<glyphs::Id>(g_offer.modifier)))
        return static_cast<glyphs::Id>(g_offer.modifier);
    glyphs::Id first = glyphs::COUNT;
    for (int b = 0; b < glyphs::kAllCount; ++b)
        if (const glyphs::Id id = static_cast<glyphs::Id>(b); bindings::IsModifier(g_table, id))
        {
            if (down[b])
                return id;
            first = first == glyphs::COUNT ? id : first;
        }
    return first;
}
static glyphs::Id PartnerOf(const presets::Table& layer)
{
    for (int b = 0; b < glyphs::kAllCount; ++b)
        if (g_table.b[b].tap == presets::Action::Missile && g_table.b[b].hold == presets::Action::Torpedo && !presets::Bound(layer.b[b]))
            return static_cast<glyphs::Id>(b);
    return glyphs::COUNT;
}
static bool ModalOpen() { return picker::IsOpen() || wheel::IsOpen() || views::PanelOpen() || wgroups::IsOpen(); }

// ---- the shoulders
static float g_wait = -1;     // the partner went down with the modifier up: the seconds it has waited for it (kShoulderSec); < 0 none
static bool g_tapLate = false; // it came up inside the wait, alone: the dispatch gets its press this frame (the tap)
static bool g_pass = false;    // the wait ran out: it is the dispatch's until it comes up (its tap / hold as ever)
static bool g_torp = false;    // both together: the torpedoes until it comes up
static void ShouldersOff() { g_wait = -1, g_tapLate = g_pass = g_torp = false; }
// `phys`: the pad's buttons as read; `down[partner]` becomes what the dispatch may see of it
static void Shoulders(float dt, const bool phys[glyphs::kAllCount], bool down[glyphs::kAllCount])
{
    const int m = g_offer.modifier, p = g_offer.partner;
    const bool mod = phys[m], partner = phys[p], modNew = mod && !g_was[m], partnerNew = partner && !g_was[p];
    g_tapLate = false;
    if (partnerNew && mod)
        g_torp = true, g_wait = -1;
    else if (partnerNew)
        g_wait = 0, g_pass = false;
    if (g_wait >= 0)
    {
        if (modNew) // (the partner first, the modifier inside the window: together)
            g_torp = true, g_wait = -1;
        else if (!partner) // (a tap shorter than the window: the dispatch gets it now, a frame down then up)
            g_tapLate = true, g_wait = -1;
        else if ((g_wait += dt) >= lbmod::kShoulderSec)
            g_pass = true, g_wait = -1;
    }
    if (!partner)
        g_torp = g_pass = false;
    if (g_torp)
        g_spent = true, g_offer.shown = false; // (no layer while the torpedoes fly)
    down[p] = g_tapLate || (g_pass && partner);
}

void Update(float dt, bool down[glyphs::kAllCount], const bindings::Layout& layout)
{
    g_factsRead = false;
    const glyphs::Id modifier = ModifierOf(down);
    const bool may = lbmod::ChordSetNow() != 0 && modifier != glyphs::COUNT && !device::KbMouse();
    if (modifier != glyphs::COUNT)
        g_offer.modifier = modifier;
    g_offer.set = lbmod::ChordSetNow();
    g_offer.on = may && fl::PlayerIObj() && !ModalOpen();
    if (g_offer.on)
    {
        FactsNow();
        g_layer = lbmod::LayerNow(g_facts, layout.binds[bindings::Layer].table, layout.binds[bindings::Flight].table, modifier);
        lbmod::Build(g_facts, g_layer, g_offer);
        g_offer.disruptor = g_facts.disruptor;
    }
    const glyphs::Id partner = PartnerOf(g_layer);
    // (the shoulders stay what the setting and the table make them while a modal has the pad: the HUD's keys do not
    // flicker; the partner is the modal's then)
    g_offer.torpedoChord = may && partner != glyphs::COUNT;
    if (g_offer.torpedoChord && g_offer.partner != partner)
        g_offer.partner = partner, ShouldersOff();
    if (!g_offer.on)
    {
        g_offer.held = g_offer.shown = false, g_offer.heldFor = 0, g_offer.entries.clear();
        memcpy(g_was, down, sizeof g_was);
        g_spent = false;
        ShouldersOff();
        return;
    }
    bool phys[glyphs::kAllCount];
    memcpy(phys, down, sizeof phys);
    const bool held = down[modifier];
    if (held && !g_offer.held)
        g_spent = false, g_offer.heldFor = 0;
    g_offer.held = held;
    g_offer.heldFor = held ? g_offer.heldFor + dt : 0;
    g_offer.shown = held && g_offer.heldFor >= layout.holdTime && !g_spent;
    if (g_offer.torpedoChord)
        Shoulders(dt, phys, down);
    else
        ShouldersOff();
    memcpy(g_was, phys, sizeof g_was);
}

bool CanAct(presets::Action a) { return MayAct(a, FactsNow()); }

bool Begins(presets::Action a)
{
    const lbmod::ActRow* r = lbmod::RowOf(a);
    const bool ready = CanAct(a);
    g_spent = true, g_offer.shown = false;
    if (r)
        g_offer.lastAct = static_cast<int>(r->act), g_offer.lastDone = ready, ++g_offer.seq;
    events::Push("lb chord %s%s", r ? r->name : bindings::Name(a).c_str(), ready ? "" : ": cannot apply now");
    return ready;
}

bool On() { return g_offer.on; }

const presets::Table& Table()
{
    static const presets::Table none;
    return g_offer.on ? g_layer : none;
}

bool Held(glyphs::Id& modifier)
{
    modifier = static_cast<glyphs::Id>(g_offer.modifier);
    return g_offer.on && g_offer.held;
}

bool Together() { return g_offer.on && g_torp; }

bool Spent() { return g_offer.on && g_spent; }

glyphs::Id Partner() { return g_offer.on && g_offer.torpedoChord ? static_cast<glyphs::Id>(g_offer.partner) : glyphs::COUNT; }

bool DisruptorMounted() { return g_offer.disruptor; }

void Cancel()
{
    g_offer.held = g_offer.shown = false, g_offer.heldFor = 0;
    g_spent = false;
}

bool Publish(lbmod::Offer& out)
{
    out = g_offer;
    return g_offer.on;
}

std::string Command(std::istream&)
{
    std::ostringstream o;
    o << "lb on=" << g_offer.on << " modifier=" << glyphs::Name(static_cast<glyphs::Id>(g_offer.modifier)) << " partner=" << glyphs::Name(Partner())
      << " held=" << g_offer.held << " shown=" << g_offer.shown << " for=" << g_offer.heldFor << " spent=" << g_spent << " last=" << g_offer.lastAct << "\n";
    static constexpr const char* kPress[] = {"", " held", " twice"};
    int n;
    const lbmod::ActRow* rows = lbmod::Rows(n);
    for (const lbmod::Entry& e : g_offer.entries)
        o << "  " << glyphs::Name(static_cast<glyphs::Id>(e.button)) << kPress[e.press] << " " << rows[static_cast<int>(e.act)].name << (e.ready ? "" : " (cannot apply)") << "\n";
    return o.str();
}
} // namespace lbpad
