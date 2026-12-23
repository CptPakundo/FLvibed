// FLvibed design bench - the made set (U12a; `flbench made`, madeset.cpp): the states the game's recordings hold
// (tests\game\bench_record.ps1: HUD 2's 25 debug states x the pad and keyboard-and-mouse forms, and its variants) made by
// the bench itself, every one under the same case name as the recording's, so `flbench agree` (agree.h) can hold each made
// state against its record and the bench's checks can run on states the current code makes (no re-record when a format
// changes). A case is the game's own fill (hud2_simfill.h SimFill, as `hud2 sim <name>` runs it) with the frame's inputs a
// flight gives (situation.h MakeInputs / FillFrameWith), the settings bench_record.ps1 sets (ApplySet's names), the
// form's prompts (the pad's buttons from the preset's table; the keyboard's keys from the install's keymap, kbm_keys.h).
// madeset.cpp runs each case frame by frame through StepStart, Step and Draw and writes its last frames with the game's own
// recorder (modules\hud\src\hud2_record.cpp, linked unchanged) around the bench's host. Pure here
// (tests\unit\bench_situation_test.cpp): the names, the settings, the hooks.
#pragma once
#include "game/handheld.h"
#include "kbm_keys.h"
#include "situation.h"
#include "str.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace madeset
{
// A case: "<form>_<sim>[_<variant>]" (bench_record.ps1's names: form pad | kbm, sim one of hud2_sim.h kNames).
struct Case
{
    std::string name, sim, variant; // variant "" (none), arch, scale80, scale130, groups2
    bool kbm = false;
};

// bench_record.ps1's variants (its $variantTable): the setting each changes and the states it records them for (empty: all).
struct Variant
{
    const char* name;
    const char* setting;
    const char* value;
    const char* states; // "a,b" or "" every state
};
inline constexpr Variant kVariants[] = {
    {"arch", "hud_arch", "1", ""}, // (`hud2 arch 1`: hud_arch, hud2.cpp GameParts)
    {"scale80", "hud_scale", "80", "cruise,combat"},
    {"scale130", "hud_scale", "130", "cruise,combat"},
    {"groups2", "weapon_groups", "2", "ap,apwait,groups"},
};
inline const Variant* VariantOf(const std::string& name)
{
    for (const Variant& v : kVariants)
        if (name == v.name)
            return &v;
    return nullptr;
}
inline bool VariantHas(const Variant& v, const std::string& sim)
{
    const std::string list = std::string(",") + v.states + ",";
    return !*v.states || list.find("," + sim + ",") != std::string::npos;
}

// "<form>_<sim>[_<variant>]" read; false: not a case of the set.
inline bool ParseCase(const std::string& name, Case& c)
{
    c = Case();
    const size_t a = name.find('_');
    if (a == std::string::npos)
        return false;
    const std::string form = name.substr(0, a);
    if (form != "pad" && form != "kbm")
        return false;
    const size_t b = name.find('_', a + 1);
    c.sim = name.substr(a + 1, b == std::string::npos ? std::string::npos : b - a - 1);
    c.variant = b == std::string::npos ? "" : name.substr(b + 1);
    bool known = false;
    for (const char* n : hud2sim::kNames)
        known = known || c.sim == n;
    const Variant* v = c.variant.empty() ? nullptr : VariantOf(c.variant);
    if (!known || (!c.variant.empty() && (!v || !VariantHas(*v, c.sim))))
        return false;
    c.name = name, c.kbm = form == "kbm";
    return true;
}

// Every case, in bench_record.ps1's order: per form its states, then per variant its states - the variants named
// (`variants`: its -Variants, in kVariants' order; null every one).
inline std::vector<std::string> Cases(const std::vector<std::string>* variants = nullptr)
{
    std::vector<std::string> out;
    for (const char* form : {"pad", "kbm"})
    {
        for (const char* s : hud2sim::kNames)
            out.push_back(std::string(form) + "_" + s);
        for (const Variant& v : kVariants)
            if (!variants || std::find(variants->begin(), variants->end(), v.name) != variants->end())
                for (const char* s : hud2sim::kNames)
                    if (VariantHas(v, s))
                        out.push_back(std::string(form) + "_" + s + "_" + v.name);
    }
    return out;
}

// The settings the recording's game ran the case with, as ApplySet's name = value pairs: bench_record.ps1's glyph_style 1
// (Xbox); the pad: input_mode 1; the keyboard: input_mode 2 and `hud2 on`; then the variant's. (Its `set hud_style 1`
// is HUD 2 on: hud_style is 0 or 2, "never 1", core\ui\uiopt.h hudStyle; the default 2 stands.) And pad_cursor at the
// settings' default 2 (core\ui_meta.h pad_cursor "2"), which uiopt's initial value (1) is not: DefaultParts takes those.
// First hud_size at its default, Automatic, as the game's frame resolves it on a desktop of this size (core\game\coreframe.cpp
// ApplySize: handheld::Decide over the machine's facts; a desktop's are none, so exactly 1280x800 reads Large).
inline std::vector<std::pair<std::string, std::string>> Settings(const Case& c, int W, int H)
{
    handheld::Facts desktop;
    desktop.W = static_cast<float>(W), desktop.H = static_cast<float>(H);
    const bool large = handheld::Decide(desktop).preset == hudsize::Large;
    std::vector<std::pair<std::string, std::string>> s = {
        {"hud_size", large ? "large" : "normal"}, {"glyph_style", "1"}, {"input_mode", c.kbm ? "2" : "1"}, {"pad_cursor", "2"}};
    if (const Variant* v = VariantOf(c.variant))
        s.push_back({v->setting, v->value});
    return s;
}

// The case as a situation (situation.h): the sim's fill, the fight rule's flag as the still sky gives it (no hostiles
// near: off; the fill's fight sets it).
inline benchsit::Situation SituationOf(const Case& c) { return {c.sim.c_str(), false}; }

// The frame's inputs (situation.h MakeInputs) in the case's form: the keyboard's has no pad (StepStart then sets the
// model's kbm), and `hud2 on` wants HUD 2 whatever hud_style says. The autopilot's prompts known as core's frame makes
// it with FLvibed's autopilot present: ap_hints (core\game\coreframe.cpp apKnown).
inline void MakeInputs(const Case& c, int W, int H, const hud2::PartsIn& parts, hud2::FrameIn& in, hud2::DrawIn& draw)
{
    benchsit::MakeInputs(SituationOf(c), W, H, parts, in, draw);
    in.ctx.pad = !c.kbm;
    in.ctx.apKnown = parts.opt.apHints;
    if (c.kbm)
        in.want = true;
}

// MADE BY DATA (agree.h kMadeByData labels them): the recordings' ship and place, not made by the code but a fixed fact of
// the save the game ran every case on (tests\game\bench_record.ps1 makes SaveC706sky.fl: ship_archetype 2986822601, system
// Li01, a launcher on HpTorpedo01; research\experience\bench\record\ud_run1\SaveC706sky.fl:79-95), as the game named them in
// every ud_run1 record (frame_state.m ship_name, ship_class, where; the pad's torpedo_btn: btn 5, a hold, in 110 states).
struct RecordedShip
{
    const wchar_t* name;
    const wchar_t* cls;
    const wchar_t *system, *zone; // m.where: the two joined by the middle dot (hud2_data.cpp Place)
    bool torpedo;                 // a launcher on a torpedo hardpoint (hud2_data.cpp Slow's torpedo row)
    std::wstring Where() const { return std::wstring(system) + L" " + static_cast<wchar_t>(0x00B7) + L" " + zone; }
};
inline constexpr RecordedShip kRecordedShip = {L"Barracuda", L"FIGHTER", L"NEW YORK", L"LIBERTY SPACE", true};

// The fill's host (hud2_simfill.h Hooks) in either form, as hud2_data.cpp's hooks make them: the form read from the model
// when a prompt is made (MakePrompt reads g_m.kbm: alertlist's fill sets it), the pad's buttons from the preset's table,
// the keyboard's keys from the install's keymap (kbm_keys.h); the torpedo row's key in its text; the tractor's prompts
// (TractorCtx's twin).
struct Hooks
{
    hud2::Model& m;
    const presets::Table& table;
    const kbmkeys::Keys& keys;
    bool combat = false;
    float W = 0, H = 0;
    int lootN = 0;
    std::wstring lootName, lootDist;

    bool Make(hud2::Prompt& p, presets::Action a, const wchar_t* label, bool dock = false, bool loot = false)
    {
        p = hud2::Prompt();
        p.label = label ? label : L"";
        return m.kbm ? kbmkeys::KeyPrompt(p, a, keys, dock, loot) : hud2::PadPrompt(p, a, table);
    }
    void AddCtx(presets::Action a, const wchar_t* label, bool dock = false, bool loot = false)
    {
        if (m.nCtx >= 3)
            return;
        hud2::Prompt p;
        if (Make(p, a, label, dock, loot))
            hud2::PushCtx(m, p, a, label);
    }
    void AlertPrompt(presets::Action a, const wchar_t* label) { hud2::AlertPromptAdd(m, *this, a, label); } // (the game's rule)
    // hud2_simfill.h SlowPrompts' hooks: the keymap's key of a command by its nickname, the autopilot's key
    std::wstring Key(hud2::KeyCmd c)
    {
        const auto it = keys.of.find(hud2::KeyCmdName(c));
        return it == keys.of.end() ? std::wstring() : it->second;
    }
    std::wstring AutopilotKey() { return keys.autopilot; }
    void TorpedoPrompt(hud2::Model& mm, presets::Action a) { hud2::TorpedoRowPrompt(mm, *this, a); } // (the game's rule)
    // the threat list's header word as Slow and the contact list mode's fill name it (hud2_impl.h ListHeadWord, the game's
    // rule). FillList's rows are the game's contacts: not made (the still sky's IMPORTANT ones are none: ud_run1 list_total 0
    // but where a fill sets its own). Pinned by tests\unit\bench_reach_test.cpp.
    void SlowFilter() { m.filter = hud2::ListHeadWord(m); }
    // hud2_data.cpp TractorCtx's twin: [A] TRACTOR <item> . <range>, [X] TRACTOR ALL n
    void TractorCtx(bool aFree)
    {
        auto item = [](const std::wstring& name, const std::wstring& dist) {
            return L"TRACTOR " + str::Upper(name) + L" " + static_cast<wchar_t>(0x00B7) + L" " + dist;
        };
        std::wstring one;
        if (aFree)
        {
            if (m.target && m.tLootReach)
                one = item(m.tName, m.tDist);
            else if (!m.target && !m.kbm && m.loot > 0 && !m.lootName.empty())
                one = item(m.lootName, m.lootDist);
        }
        if (!one.empty())
            AddCtx(presets::Action::Context, one.c_str(), false, true);
        if (m.loot <= 0 || m.presetDrawn == hud2preset::Focus)
            return;
        std::wstring all;
        if (m.loot > 1)
            all = L"TRACTOR ALL " + std::to_wstring(m.loot);
        else if (one.empty() && !m.lootName.empty())
            all = item(m.lootName, m.lootDist);
        else if (one.empty())
            all = L"TRACTOR ALL";
        if (!all.empty())
            AddCtx(presets::Action::Tractor, all.c_str());
    }
};

// MADE BY DATA, the recorder's clock (tests\game\bench_record.ps1's run, research\experience\bench\record\ud_run1; not the
// default take since 3 Dec 2026, ud_run2_arch, whose clock differs: the numbers below are ud_run1's, not retuned): the game's
// frame and the case's age at its record, which the made run takes (madeset.cpp RunFrames) so that what runs on the frame's
// time or the case's own clock stands where the game's stood (agree's "tape" and "age" rows, U12d-2):
//  - the frame: frame_in.dt 0.005 s in 193 of ud_run1's 228 f0 records (both sizes), never shorter (the others 0.0053-0.027:
//    slower frames), 50 of rc049_run2's 50 at 1280x800 (the f1 records follow f0's write: longer, not the run's frame);
//  - the age: f0 about 1.74 s into its case (bench_record.ps1 SettleSec 1.5 and its round trips): 4 s less the most a
//    timer the case's start woke had left (hudwake.h / promptshow.h, 4 s from the wake), median 1.739 s over the 188 f0
//    records with one (1.64-1.93).
inline constexpr double kRecordedDt = 0.005;
inline constexpr double kRecordedAgeS = 1.74;
// The milliseconds `t` s into the run as the game's host reads them (hud2.cpp GameTickMs64: core\clock.h WallMs64, the
// stand-in for GetTickCount64, "its ~16 ms steps"): in steps of the system tick, 1/64 s (15 or 16 ms), so at the recorder's
// 5 ms frames most frames read the tick of the frame before and the layout's eases (hud2_frame.cpp navEase / panelEase,
// stepped by the tick's change) stand still on them (MADE BY DATA, ud_run1: a record's tick less the eases' last step 0 in
// 125 of its 228 f0 records, else 15, 16 or 31 ms; f1's tick 0, 15, 16, 31 .. ms after f0's. A tick of every frame's
// length, 5 ms, eased the sweep's one Step where the game's stood: pad / kbm_formation's `+full offscreen ship`, U12d-2).
// (A recording on the game's virtual clock, bench_record.ps1 -VirtualFps, has no steps: `flbench made --tick virtual`.)
inline unsigned long long TickMsOf(double t)
{
    constexpr double step = 1000.0 / 64;
    return static_cast<unsigned long long>(std::floor(std::floor(t * 1000.0 / step + 1e-6) * step));
}

// ---- MADE BY DATA, the live ship's loadout (U12d-3): what hud2_data.cpp Slow's loadout block (:1119-1262, with hudinfo.cpp
// Weapons and space_weapons.cpp's counts) writes of the ship the recordings' save flies, made of that save's [Player] lines
// (equip = <arch>, <hardpoint>; cargo = <arch>, <count>; wg = <group - 1>, <hardpoint>: bench_record.ps1's SaveC706sky.fl)
// and the install's equipment (madeset.cpp ReadLiveLoadout). Where the game's readers hold what no file does, the load's
// own: the weapons in the save's mount order (the equip traverser's), the stored groups as the current group's (group 1,
// the frame's weapon_group), no fire slots. Pinned: the keyboard form's live loadout eases the panel to 133.056 px at
// 1280x800, the height every recorded run's pad_combat holds (11 runs, research\experience\bench\record; the pad form's
// would be 129.6).
struct LiveEquip // an equipment section of the install: its class (the ini section, lower case) and what Slow's block reads
{
    std::string type;
    u32 ids = 0, proj = 0;          // ids_name; projectile_archetype's hash
    bool lock = false;              // a munition's seeker = LOCK (homing: space_weapons.cpp:60, baseinfo.cpp:821)
    bool needsAmmo = false;         // requires_ammo (CELauncher::GetAmmoCount: the cargo's rounds, else -1)
    bool disruptor = false;         // a munition's cruise_disruptor
};
struct LiveSave // the save's [Player] lines Slow's block reads
{
    std::vector<std::pair<u32, std::string>> equip; // archetype, hardpoint
    std::vector<std::pair<u32, int>> cargo;         // archetype, count
    std::vector<std::pair<int, std::string>> wg;    // group (0-based), hardpoint
};
struct LiveLoadout
{
    bool ok = false;
    int nano = -1, batt = -1, cm = -1, mines = -1, ammo = -1, torpedoAmmo = -1;
    std::wstring launcher, torpedo, ungrouped, groups[3];
    int groupNum[3] = {}, nGroups = 0, activeGroup = 0;
    bool realGroups = false, torpedoIsRound = false;
};
// The block's twin over the save and the equipment (`nameOf(arch)`: the item's display name, "" unknown; `activeNum` the
// current group, 1-6). Line for line hud2_data.cpp:1119-1247: a change there changes this copy.
template <class NameOf> LiveLoadout BuildLive(const LiveSave& s, const std::unordered_map<u32, LiveEquip>& eq, NameOf nameOf, int activeNum)
{
    LiveLoadout L;
    auto find = [&](u32 a) -> const LiveEquip* {
        const auto it = eq.find(a);
        return it == eq.end() ? nullptr : &it->second;
    };
    auto cargoOf = [&](u32 a) {
        int n = 0;
        for (const auto& c : s.cargo)
            n += c.first == a ? c.second : 0;
        return n;
    };
    auto ieq = [](const std::string& a, const char* b) { return _strnicmp(a.c_str(), b, strlen(b)) == 0; };
    // the self's nanobots and batteries (the cargo's repair kits and shield batteries); the droppers by their rounds
    // (space_weapons.cpp PlayerCountermeasures / PlayerMines: -1 with none mounted)
    L.nano = L.batt = 0;
    for (const auto& c : s.cargo)
        if (const LiveEquip* e = find(c.first))
        {
            if (e->type == "repairkit")
                L.nano += c.second;
            else if (e->type == "shieldbattery")
                L.batt += c.second;
        }
    struct W
    {
        u32 arch = 0, ammoArch = 0;
        std::string hp;
        bool homing = false, disruptor = false;
        int ammo = -1;
        u32 groups = 0;
    };
    std::vector<W> ws;
    for (const auto& q : s.equip)
    {
        const LiveEquip* e = find(q.first);
        if (!e)
            continue;
        const LiveEquip* p = find(e->proj);
        const int rounds = p && p->needsAmmo ? cargoOf(e->proj) : -1;
        if (e->type == "countermeasuredropper" || e->type == "minedropper")
        {
            int& n = e->type == "minedropper" ? L.mines : L.cm;
            n = std::max(n, 0) + std::max(0, rounds);
            continue;
        }
        if (e->type != "gun")
            continue;
        W w;
        w.arch = q.first, w.hp = q.second, w.ammoArch = e->proj, w.ammo = rounds;
        w.homing = p && p->lock, w.disruptor = p && p->disruptor;
        for (const auto& g : s.wg)
            if (g.first >= 0 && g.first < 6 && _stricmp(g.second.c_str(), q.second.c_str()) == 0)
                w.groups |= 1u << g.first;
        ws.push_back(w);
    }
    // :1142-1160 the torpedo hardpoints' row
    for (const W& w : ws)
    {
        if (!w.homing || !ieq(w.hp, "HpTorpedo") || (L.torpedoIsRound && w.disruptor))
            continue;
        if (!w.disruptor && !L.torpedoIsRound)
            L.torpedo.clear(), L.torpedoAmmo = -1, L.torpedoIsRound = true;
        if (L.torpedo.empty())
        {
            L.torpedo = str::Upper(nameOf(w.ammoArch));
            if (L.torpedo.empty())
                L.torpedo = w.disruptor ? L"CRUISE DISRUPTOR" : L"TORPEDOES";
        }
        L.torpedoAmmo = std::max(0, L.torpedoAmmo) + std::max(0, w.ammo);
    }
    const int groupRows = L.torpedo.empty() ? 3 : 2;
    using Guns = std::vector<std::pair<std::wstring, int>>;
    auto addName = [](Guns& v, const std::wstring& n) {
        if (n.empty())
            return;
        for (auto& e : v)
            if (e.first == n)
            {
                ++e.second;
                return;
            }
        v.push_back({n, 1});
    };
    auto joined = [](const Guns& v) {
        const std::wstring sep = std::wstring(L"  ") + static_cast<wchar_t>(0x00B7) + L"  ", times(1, static_cast<wchar_t>(0x00D7));
        std::wstring s;
        for (const auto& e : v)
        {
            s += (s.empty() ? std::wstring() : sep) + e.first; // (the separator the weapon rows wrap at)
            if (e.second > 1)
                s += L" " + times + std::to_wstring(e.second);
        }
        return s;
    };
    bool anyGroups = false;
    for (const W& w : ws)
        anyGroups |= !w.homing && w.groups != 0;
    L.realGroups = anyGroups;
    if (anyGroups)
    {
        std::wstring names[6];
        for (int g = 0; g < 6; ++g)
        {
            Guns row;
            for (const W& w : ws)
                if (!w.homing && (w.groups & (1u << g)))
                {
                    const std::wstring n = nameOf(w.arch);
                    addName(row, n.empty() ? std::wstring(L"GUN") : n);
                }
            names[g] = joined(row);
        }
        int nums[6], n = 0;
        for (int g = 0; g < 6; ++g)
            if (!names[g].empty())
                nums[n++] = g + 1;
        bool activeIn = false;
        for (int i = 0; i < n && i < groupRows; ++i)
            activeIn |= nums[i] == activeNum;
        if (n > groupRows && !activeIn && activeNum >= 1 && activeNum <= 6 && !names[activeNum - 1].empty())
            nums[groupRows - 1] = activeNum;
        L.nGroups = std::min(n, groupRows);
        for (int i = 0; i < L.nGroups; ++i)
            L.groups[i] = names[nums[i] - 1], L.groupNum[i] = nums[i];
        Guns loose;
        for (const W& w : ws)
            if (!w.homing && w.groups == 0)
            {
                const std::wstring nm = nameOf(w.arch);
                addName(loose, nm.empty() ? std::wstring(L"GUN") : nm);
            }
        L.ungrouped = L.nGroups >= groupRows ? std::wstring() : joined(loose);
    }
    Guns guns;
    int nGuns = 0;
    for (const W& w : ws)
    {
        if (w.homing)
        {
            if (ieq(w.hp, "HpTorpedo"))
                continue;
            if (w.ammo >= 0)
                L.ammo = std::max(0, L.ammo) + w.ammo;
            if (L.launcher.empty())
            {
                L.launcher = str::Upper(nameOf(w.ammoArch));
                if (L.launcher.empty())
                    L.launcher = L"MISSILES";
            }
        }
        else
            ++nGuns, addName(guns, nameOf(w.arch));
    }
    if (!anyGroups && nGuns)
    {
        L.groups[0] = guns.empty() ? std::to_wstring(nGuns) + (nGuns == 1 ? L" GUN" : L" GUNS") : joined(guns);
        L.groupNum[0] = 1, L.nGroups = 1;
    }
    L.activeGroup = anyGroups ? -1 : 0;
    for (int i = 0; anyGroups && i < L.nGroups; ++i)
        if (L.groupNum[i] == activeNum)
            L.activeGroup = i;
    L.ok = true;
    return L;
}

// One frame's model refresh for the case (situation.h FillFrameWith with the case's hooks); `frame` the run's frame counter;
// `live` the live ship's loadout (LiveCase's frames: Slow's block writes it; null: not made).
inline void FillFrame(const Case& c, const kbmkeys::Keys& keys, double t, u32 frame, int W, int H, hud2::FrameIn& in, hud2::FrameState& st,
                      const LiveLoadout* live = nullptr)
{
    Hooks h{st.m, in.ctx.table, keys};
    // Slow before the fill (hud2.cpp Update): its prompts of the bindings - the game's own list, hud2_simfill.h SlowPrompts,
    // written in the form StepStart set (m.kbm = !pad, hud2_frame.cpp StepStart), so the fill's own form (alertlist's m.kbm)
    // never reaches them; pinned to the game's records by tests\unit\bench_reach_test.cpp -, the ship panel's name and class
    // and the nav's standing line (hud2_data.cpp Slow, Place) - those three made by data (kRecordedShip); the fill writes none of them
    hud2::SlowPrompts(st.m, h);
    if (kRecordedShip.torpedo) // (Slow's loadout block's torpedo row's prompt, MADE BY DATA: the recordings' ship carries a launcher
    {                          // on HpTorpedo01; the row's text is the fill's, the prompt stays as Slow left it)
        st.m.torpedo = L"TORPEDO";
        h.TorpedoPrompt(st.m, presets::Action::Torpedo);
    }
    h.SlowFilter();
    st.m.shipName = kRecordedShip.name, st.m.shipClass = kRecordedShip.cls, st.m.where = kRecordedShip.Where();
    if (c.sim.empty() && live && live->ok) // (the live ship: Slow's loadout block, no debug state over it)
    {
        hud2::Model& m = st.m;
        m.nano = live->nano, m.batt = live->batt, m.cm = live->cm, m.mines = live->mines;
        m.torpedo = live->torpedo, m.torpedoAmmo = live->torpedoAmmo;
        if (!m.torpedo.empty())
            h.TorpedoPrompt(m, live->torpedoIsRound || !m.kbm ? presets::Action::Torpedo : presets::Action::CruiseDisruptor);
        m.nGroups = live->nGroups, m.realGroups = live->realGroups, m.ungrouped = live->ungrouped, m.activeGroup = live->activeGroup;
        for (int i = 0; i < live->nGroups && i < 3; ++i) // (Slow writes the rows it fills only, :1223-1225)
            m.groups[i] = live->groups[i], m.groupNum[i] = live->groupNum[i];
        m.launcher = live->launcher, m.ammo = live->ammo;
    }
    const benchsit::Situation s = SituationOf(c);
    benchsit::FillFrameWith(h, s, t, W, H, in, st);
    in.targetId = 0; // (the game's target, fl::TargetId (hud2.cpp Update): the recordings' still sky has none; the fill's own is the model's)
    // the subtitles' record as the frame reads it off the HUD bus (hud2.cpp GameSubs): read, the subtitles' counter and the
    // bus's each a frame on, no dialogue or chat panel - as in every ud_run1 record, the comm states' too (their rectangles
    // all 0: the still sky has no line; a comm state's surface is the debug state's, st.simComm). The counters are the
    // run's own (agree: volatile).
    in.subs = hud2::SubsIn();
    in.subs.read = true, in.subs.frame = frame, in.subs.rec.frame = frame;
}

// ---- The recorder's session (U12d-3). bench_record.ps1 records the cases of a size in ONE game, one after the other on one
// model (hud2.cpp g_m) and one frame state (g_fs); `flbench made` runs them the same way, as one session per size on one
// frame state, so each case meets what the cases before it left - the list mode, the keyboard's keys, the panels' eases, the
// wake's signatures and lingers, the breaths and the cards' beat, the blooms' clocks - none of it seeded. The session as the
// recorder runs it (tests\game\bench_record.ps1:205-221):
//  - the game's start: HUD 2 shows the live ship a moment (`hud2 auto`, `set input_mode 1`, the pad plugged, then `hud2 sim
//    <first>`: kRecordedLiveS) in the keyboard form: Slow writes the keyboard's keys there (hud2_simfill.h KeyboardKeys; the pad form
//    leaves them: every recorded pad_combat holds them) and the panels ease to the keyboard form's live loadout (133.056 px at
//    1280x800, LiveLoadout; the pad form's is 129.6);
//  - each case `hud2 sim <name>` (SimSwitch), its record kRecordedAgeS into it, the next case kRecordedPeriodS after its start
//    (the recorder's settle, round trips, kitdumps and frame shot);
//  - per form its states, then each variant's (its setting on, its states, off: -Variants, Cases' list), then `hud2 sim off`;
//  - between the forms the live ship (`hud2 sim off`, the pad unplugged, `set input_mode 2`, `hud2 on`): kRecordedGapS more
//    than a case's period, run in the keyboard form.
// MADE BY DATA, the recordings' clocks at 1280x800 (each record's update.tape.tick_ms64, research\experience\bench\record):
//  - the period, record to record: median 2.000 s in rc049_run2 and rc048_run1, 2.015 s rc049_run1 (1.98-2.17: a case with
//    more to draw kitdumps longer), 2.047 s ud_run1 (its variants' setting commands);
//  - the live ship before the first case: the cards' own beat (parts.beat_own: stepped from HUD 2's first frame whenever no
//    bar breathes, held through pad_combat's breathing shield) had counted 0.218-0.343 s quiet at pad_combat's record in the
//    11 recorded runs, median 0.262;
//  - between the forms: pad_disrupt's record to kbm_combat's 2.000-2.094 s in the 10 runs without variants, median 2.047.
// Not known to the session (agree: "history"): the live ship's own panels (no ship read here: the live frames hold the model
// the case before left, a fresh one at the start), where between the forms' commands the form changed, each frame's length
// (kRecordedDt every one).
inline constexpr double kRecordedPeriodS = 2.0;
inline constexpr double kRecordedLiveS = 0.262;
inline constexpr double kRecordedGapS = 0.047;
// `hud2 sim <name>` / `hud2 sim off` (""), as hud2.cpp's command does it (:1525-1528): the debug state named, the place line
// and the alert's time cleared ("the live values again"), Focus's reveal started over (its g_objSeq / g_slow: the game's Slow,
// not run here).
inline void SimSwitch(hud2::FrameState& st, const std::string& sim)
{
    const hud2sim::Parsed p = hud2sim::Parse(sim);
    st.sim = p.base, st.simComm = p.comm;
    st.m.place.clear(), st.m.placeLeft = 0, st.m.alertLeft = 0;
    st.reveal = hud2layout::Reveal();
}
// The model at a `hud2 sim` as the game's live code leaves it on the still sky before the debug state's fill: hud2_data.cpp's
// Slow (every 0.1 s), Fast, Place, the marks and the cue rewrite the model's live members (the target and its marks, the hit,
// the bars, the loadout, the escorts, the maneuver ...), so what one fill wrote and the next does not is gone in the game
// (pad_combat's target 424242 and its mark: pad_travel's record reads target_id 0). No ship is read here: those members
// stand at a fresh model's (FillFrame writes the made-by-data ship's name, class and place). The members the live code
// never writes stay as the session left them: the contact list's mode, filter and first row (hud2.cpp, hud2_click.cpp and
// the fills only) and the keyboard's keys (Slow writes them in the keyboard form only). The frame state (eases, wake,
// breaths, beat, forms, blooms) runs on whole.
inline void LiveModel(hud2::Model& m)
{
    hud2::Model fresh;
    fresh.list = m.list, fresh.listFilter = m.listFilter, fresh.listFirst = m.listFirst;
    for (int i = 0; i < 5; ++i)
        fresh.manBtn[i] = m.manBtn[i];
    for (int g = 0; g < 3; ++g)
        fresh.groupBtn[g] = m.groupBtn[g];
    fresh.nextEnemyBtn = m.nextEnemyBtn;
    m = std::move(fresh);
}
// The session's start: a fresh frame state (the DLL's load) whose model holds the keyboard's keys (above).
inline void SessionStart(const kbmkeys::Keys& keys, const hud2::FrameIn& in, hud2::FrameState& st)
{
    Hooks h{st.m, in.ctx.table, keys};
    hud2::KeyboardKeys(st.m, h);
}
// The live ship's frames as a case of the session: its form, no debug state.
inline Case LiveCase(bool kbm)
{
    Case c;
    c.name = kbm ? "kbm_live" : "pad_live", c.kbm = kbm;
    return c;
}

// `flbench made [--install <game folder>] [--set <name>] [--sizes WxH,..] [--cases a,b,..] [--variants all|none|a,b] [--seconds <s>]
// [--period <s>] [--dt <s>] [--live <s>] [--gap <s>] [--save <file>|none] [--tick system|virtual] [--root <FLvibed>]`
// (--save by default the install's SAVE\Accts\SinglePlayer\SaveC706.fl, bench_record.ps1's source: missing, the run fails)
// (madeset.cpp): the cases written into <root>build\bench\made\<set>\<WxH>\.
int Main(int argc, char** argv, const std::string& root);
} // namespace madeset
