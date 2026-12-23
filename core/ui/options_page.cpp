// The FLVIBED OPTIONS page, simple mode (docs\UI_OPTIONS.md) - see options_page.h.
//
// Rows come from core\ui_meta.h (the spec's tabs by owner: kind, words, range, tier, needs, parent, help) and their values from the settings bus (core\settings_bus.h): no
// copy of any value lives here. A change goes to the bus at once (bus->Set: settings::Apply + the owner's `applied`); DEFAULT resets the tab's rows; CANCEL puts every value
// back to the snapshot taken when the page opened; leaving saves every section with a change (bus->Save, the owner's ini writer). A preset row (autopilot `preset`, controller
// `pad_preset`, the bundles) applies its table and reads CUSTOM when a member deviates. The rules (head states, what a head writes, what lists under YOU CHANGED) are
// core\ui\options_rules.h. The tier `simple` always shows; `show_advanced` (Show all settings) adds the spec's other rows; without it a hidden row away from its default
// comes back under YOU CHANGED. A bus row the spec does not name is never listed: it is set in its ini (docs\SETTINGS.md), and MORE counts the ones away from their
// default (Other changed settings, RESET THEM). A key with no module on the bus is written to its file when the page keeps.
//
// Hosting: (a) inside the game's Options screen when the host switched to FLvibed's page (HostApi v18 OptionsPageState() == 2: the host hid the game's page controls; this draws
// the page in the panel area with the game's measured geometry, docs\game\menus.md "Options screen"); (b) standalone as an overlay panel from the
// debug command `ui options` or Open(). The first-start card is the same machinery over the main menu, on four rows. Geometry = fractions of the screen height, times the
// page's text scale (HUD size and text_size), so every resolution, aspect and DPI works and the page previews HUD size.
#include "ui/options_page.h"

#include "clock.h"

#include "game/choices/choices.h" // the install's own choices (options_kit.h)
#include "game/fl.h"
#include "game/fov.h"
#include "game/gamefont.h"
#include "game/menu.h"
#include "game/render.h"
#include "game/uidraw.h"
#include "log.h"
#include "game/coreframe.h"
#include "game/hostcalls.h"
#include "game/hudsize.h"
#include "game/modslots.h"
#include "game/navview.h" // the map's wheel
#include "game/session.h" // MainMenuVisible: when the first-start card opens
#include "modules_rules.h"
#include "settings_reset.h" // the first card's stamp
#include "ui/hud_door.h"
#include "ui/views.h"
#include "ui_buttons.h"
#include "text.h"
#include "version.h"
#include "settings_bus.h"
#include "settings_owed.h" // (the local bus's)
#include "ui/ui.h" // ControlRect: the Options screen's panel ("big box") while it slides
#include "ui/hud_rows.h"
#include "ui/options_kit.h"
#include "ui/options_rules.h"
#include "ui/subsbox.h" // the sample line of a page that sets the subtitles
#include "ui/bindings.h" // the player's own layouts: the layout card, the rows one of them answers itself
#include "ui/presets.h"  // the layout card's tables
#include "ui/winplates.h"
#include "ui/hud2_kit.h" // ui_style HUD 2: the tabs, buttons and focus in HUD 2's kit (docs\design\hud2_skin.md 3)
#include "ui/uiopt.h"
#include "ui_meta.h"
#include "ui/uikit.h"
#include "str.h"
#include "game/room.h" // uiclick::FindVisible
#include "ui/flufaware.h"    // the FLUF row's note

#include <algorithm>
#include <fstream>
#include <list>
#include <map>
#include <sstream>

namespace options_page
{
using optrules::Head;
using optrules::SameValue;
using uikit::Widen;

// ------------------------------------------------------------------ state
enum class Host
{
    None,
    Options,   // inside the game's Options screen (the host's page switch)
    Standalone // the overlay panel
};

// One line of the current tab: a section header or a spec row.
struct Entry
{
    enum Kind
    {
        Header,
        Row
    } kind = Row;
    const uimeta::Row* meta = nullptr; // Row: the spec's row
    const settings::Def* def = nullptr; // Row with a registry row: the bus row
    std::string section, key;          // the bus section and registry key (Row: empty for a virtual row)
    std::wstring label;
    const char* help = "";
    bool interactive = false;
    bool indent = false;       // stands indented under its head (MORE)
    const char* head = nullptr; // the spec key of the head it stands under; null = none
    std::wstring offNote; // its module is off or stopped: `ui rows` says so,
    std::string offHelp;  // and the description says what to do
};

// What stands over the page, with the keys and the pointer to itself.
enum class Modal
{
    None,
    DisableController,
    ResetEverything,
    Layout,
    Leave,  // keep the open tab's changes? (docs\design\settings.md 6.6)
    Picture // is the new picture right? (choices.h NewPicture)
};

// A chip: DEFAULT, CANCEL, CLOSE and their kin. Each carries its button and is what a mouse clicks, so the page needs no second lane of prompts.
enum class ChipAct
{
    Default,
    Cancel,
    Close,
    LayoutPrev,
    LayoutNext,
    Confirm,
    Refuse
};
struct Chip
{
    float x = 0, y = 0, w = 0, h = 0;
    std::wstring word, key;
    glyphs::Id pad = glyphs::COUNT; // COUNT: a dialog's answer, no button of its own
    ChipAct act = ChipAct::Close;
    const char* help = "";
};

struct Layout
{
    float sw = 0, sh = 0, cx = 0;
    float k = 1;                     // the page's text scale
    float left = 0, right = 0;       // the plate the page stands on
    float panelTop = 0, panelBottom = 0;
    float titleY = 0, titleX = 0;    // the title's centre (0: no title, the hosted page: the column's lit FLVIBED button names it)
    float tabsY = 0, tabH = 0, tabsLeft = 0, tabsRight = 0;
    float tabX[uimeta::kTabCount] = {}, tabW[uimeta::kTabCount] = {};
    float rowsTop = 0, rowsBottom = 0, rowH = 0, pitch = 0;
    float labelX = 0, controlLeft = 0, controlRight = 0;
    float previewTop = 0, previewH = 0; // the subtitles' sample (0 = none)
    float previewGap = 0;               // the room it takes between the rows
    int previewAfter = 0;               // the rows above it
    float descTop = 0, descH = 0;       // the description band
    float noteH = 0;                    // the card's flash warning under its rows (0: the page)
    int visible = 0; // rows that fit
};

struct Snapshot
{
    std::string section, key, value; // the value as the open tab was entered
    std::string back;                // ... or as another hand than this page's left it since: what CANCEL and REVERT go back to
    bool players = false;            // the player's change on this page stands in it
};

static Host g_hostMode = Host::None;
static float g_previewNeedH = 0; // the sample's height, as DrawPreview measured it, for the next layout
static bool g_open = false;
static int g_tab = 0;
static int g_tabFocus[uimeta::kTabCount] = {}; // on return to a tab the focus is where it was
static int g_focus = 0;  // index into g_entries
static int g_scroll = 0; // the first visible entry
static int g_hover = -1; // the entry under the pointer (-1 none), -2 - i chip i, -10 - i tab i
static bool g_card = false;  // the first-start card, not the page
static Modal g_modal = Modal::None;
static int g_modalFocus = 1; // the dialog's answer: the safe one first
static int g_leaveTab = -1;  // Modal::Leave: the tab it goes on to; -1 the page's end ...
static u32 g_leaveButton = 0; // ... and the button of the game's window that was clicked (0 none)
static int g_layoutShown = 0; // the layout card's layout
static bool g_layoutKept = false; // the bindings screen's layout is set and waits for its file (KeptLayout)
static bool g_bindsStood = false; // the bindings screen stood over the page last frame
static std::vector<Chip> g_chips;  // what answers the pointer now
static std::vector<Chip> g_behind; // the page's own, behind what stands over it
static bool g_cardChecked = false; // this start looked for the first card's stamp
static bool g_cardDue = false, g_cardStamps = false; // the card waits to be shown; showing it stamps it (not the debug channel's)
static std::wstring g_picture;         // Modal::Picture: what is new
static float g_pictureWaited = 0;     // ... seconds it has waited for a menu of HUD 2's to ask it
static float g_cardWaited = 0;     // seconds the main menu has stood with it due
constexpr float kCardWaitS = 10;   // so long HUD 2's menu has for it (its slide is about 2 s, the frame made once on top)
static std::vector<Entry> g_entries;
static std::vector<Snapshot> g_snapshot; // every value the bus has, taken as the open tab is entered
static u32 g_lookedAt = 0;               // the bus's generation when g_snapshot was last held against it (Look)
static int g_writing = 0;                // inside a write of this page's (PlayersWrite)
static bool g_capturing = false;   // a key row waits for a key
static uikit::Input g_input;
static Layout g_layout;
static bool g_dragging = false;    // the pointer drags a slider
// The scroll bar as Draw drew it (screen px), for the pointer: its arrows, track and thumb (the
// bars did not take the mouse; only the keys scrolled). Codes in HitTest: -20 / -21 the arrows, -22 / -23 the track above /
// below the thumb, -24 the thumb.
struct ScrollBar
{
    bool on = false;
    float x = 0, a = 0, upY = 0, downY = 0, trackTop = 0, trackH = 0, thumbY = 0, thumbH = 0;
};
static ScrollBar g_sb;
static int g_sbHeld = 0;         // the arrow / track part held down (0 none): steps repeat while held
static float g_sbRepeat = 0;     // seconds to its next step
static bool g_sbDrag = false;    // the pointer drags the thumb
static float g_sbGrab = 0;       // where on the thumb it was taken (px from its top)
static bool g_lastAdvanced = false; // show_advanced as the entries were last built (its confirmation)
static std::string g_toast;        // a line shown in the help area for a while (About, a refused key)
static float g_toastTime = 0;
static std::string g_startSays;   // said over this start's first main menu: a settings reset's word (once), the layout to fly has a file that does not read whole
static float g_startSaysTime = 0; // ... seconds of it still to come
static float g_startSaysWaited = 0;   // ... it has waited for a menu of HUD 2's to say it
static bool g_startSaysHere = false;  // ... this page says it this frame, HUD 2 drawing no menu
static bool g_toldOwed = false;   // the settings reset's word is in it and not stamped yet (settings_reset.h StampTold)
static float g_toldStood = 0;     // ... seconds it has stood over the menu
constexpr float kToldRead = 8.0f; // stamped after this long over the menu: read, not just flashed
static bool g_padDrove = false;    // the last input came from the pad (the pointer is ignored until it moves)
static float g_lastPx = -1, g_lastPy = -1;
static optrules::BuiltAnew g_anew;
static bool g_suppressed = false;  // the game's window under the page takes no click (HoldWindow)
static u32 g_busGeneration = 0;
// The game's Options screen slides its parts in on every page switch (about 2 s: the page buttons from the left, the
// panel from the right, its own rows riding on the panel). The hosted page draws at the settled geometry, so during
// the slide it stood over the moving frame (release acceptance 25 Oct 2026 at 4:3: read as "the box narrower, the page's
// right third over its frame line" - the same at every aspect, a_options_flvibed_4x3_midslide_1s). The page waits:
// the host's page button rides the page buttons' frame (uibtn.cpp), so its rectangle - and the main menu's "big box"
// (ui::ControlRect: the panel itself) - standing still for kSettleMs says the screen has settled; kSettleCapMs in case
// the game never stands still.
static bool g_settled = false;
static float g_settleRect[7] = {};
static ULONGLONG g_settleChangedTick = 0, g_settleOpenTick = 0;
constexpr ULONGLONG kSettleMs = 150, kSettleCapMs = 3000;
static void FreePreview();
static void FreeCaption();

// ------------------------------------------------------------------ the local bus (a host without one)
namespace localbus
{
struct Entry
{
    int id;
    SettingsBusSection sec;
    std::vector<std::string> defaults; // snapshotted at registration
};
static std::vector<Entry> g_sections;
static int g_nextId = 1;
static u32 g_generation = 0;
static settings::OwedWrites g_owed;

static Entry* FindSection(const char* section)
{
    for (Entry& e : g_sections)
        if (strcmp(e.sec.section, section) == 0)
            return &e;
    return nullptr;
}
static const settings::Def* FindDef(const char* section, const char* key, Entry** owner = nullptr)
{
    Entry* e = FindSection(section);
    if (owner)
        *owner = e;
    return e ? settings::Find(e->sec.defs, e->sec.count, key) : nullptr;
}
static int Register(const SettingsBusSection* s)
{
    if (!s || FindSection(s->section))
        return 0;
    Entry e;
    e.id = g_nextId++;
    e.sec = *s;
    for (size_t i = 0; i < s->count; ++i)
        e.defaults.push_back(s->defaults ? s->defaults[i] : settings::Value(s->defs[i]));
    g_sections.push_back(e);
    return e.id;
}
static void Unregister(int id)
{
    for (size_t i = 0; i < g_sections.size(); ++i)
        if (g_sections[i].id == id)
        {
            g_sections.erase(g_sections.begin() + i);
            return;
        }
}
static int Count() { return static_cast<int>(g_sections.size()); }
static const SettingsBusSection* Section(int i)
{
    return i >= 0 && i < Count() ? &g_sections[i].sec : nullptr;
}
static const settings::Def* Find(const char* section, const char* key) { return FindDef(section, key); }
static bool Default(const char* section, const char* key, char* out, int outLen)
{
    Entry* e = nullptr;
    const settings::Def* d = FindDef(section, key, &e);
    if (!d)
        return false;
    strncpy_s(out, outLen, e->defaults[d - e->sec.defs].c_str(), _TRUNCATE);
    return true;
}
static bool Set(const char* section, const char* key, const char* value)
{
    Entry* e = nullptr;
    const settings::Def* d = FindDef(section, key, &e);
    if (!d || !settings::Apply(*d, value))
        return false;
    ++g_generation;
    if (e->sec.applied)
        e->sec.applied(e->sec.ctx, d);
    return true;
}
static bool Get(const char* section, const char* key, char* out, int outLen)
{
    const settings::Def* d = FindDef(section, key);
    if (!d)
        return false;
    strncpy_s(out, outLen, settings::Value(*d).c_str(), _TRUNCATE);
    return true;
}
static bool Reset(const char* section, const char* key)
{
    char buf[128];
    return Default(section, key, buf, sizeof(buf)) && Set(section, key, buf);
}
static bool Save(const char* section)
{
    Entry* e = FindSection(section);
    if (!e || !e->sec.save)
        return false;
    const bool ok = e->sec.save(e->sec.ctx);
    if (ok)
        g_owed.Paid(section);
    else
        g_owed.Section(section);
    return ok;
}
static u32 Generation() { return g_generation; }
static void Owe(const char* ini, const char* section, const char* key, const char* value) { g_owed.Row(ini, section, key, value); }
static bool SaveOwed(void (*say)(const char* line))
{
    return g_owed.Pay([](const char* section) { Entry* e = FindSection(section); return !e || !e->sec.save || e->sec.save(e->sec.ctx); }, say);
}
static bool OwedRow(const char* section, const char* key, char* out, int outLen)
{
    std::string value;
    return g_owed.Holds(section, key, value) && strncpy_s(out, outLen, value.c_str(), _TRUNCATE) != EINVAL;
}
static const char* OwedSection(int i) { return g_owed.At(i); }
static const SettingsBus g_bus = {2, Register, Unregister, Count, Section, Find, Default, Set, Get, Reset, Save,
                                  Generation, Owe, SaveOwed, OwedRow, OwedSection};
} // namespace localbus

const SettingsBus* LocalBus() { return &localbus::g_bus; }

static const SettingsBus* Bus()
{
    if (hostcalls::g.GetSettingsBus)
        if (const SettingsBus* b = hostcalls::g.GetSettingsBus())
            return b;
    return localbus::Count() ? &localbus::g_bus : nullptr;
}

// A row with no owner on the bus, its module off: the value its file holds or is owed, read once per list of rows, so the page never shows a false OFF.
static std::map<std::string, std::string> g_fileRows;

static std::string SpecDefault(const std::string& section, const std::string& key)
{
    const uimeta::Row* row = uimeta::FindRegistryRow(section.c_str(), key.c_str());
    return row && row->def ? row->def : "";
}

// A key no module owns right now, as the page keeps it: written to its file when the tab is left and kept, forgotten by CANCEL. `gone`: the key leaves the file (a reset).
struct FileWrite
{
    std::string section, key, value;
    bool gone = false;
};
static std::map<std::string, FileWrite> g_fileWrites;

static const char* FileOf(const std::string& section) { return section == "Subtitles" ? "FLSubtitles.ini" : section == "Modules" ? "FLvibed.ini" : "FLController.ini"; }
static std::string IniOf(const std::string& section) { return std::string(DllDir().c_str()) + FileOf(section); }

static std::string WriteValue(const FileWrite& w) { return w.gone ? SpecDefault(w.section, w.key) : w.value; }

static std::string SavedRow(const std::string& section, const std::string& key)
{
    const std::string id = section + "." + key;
    const auto have = g_fileRows.find(id);
    if (have != g_fileRows.end())
        return have->second;
    char buf[128] = {};
    const SettingsBus* bus = Bus();
    if (bus && bus->OwedRow(section.c_str(), key.c_str(), buf, sizeof(buf))) // (kept, and the file has not taken it yet)
        return g_fileRows[id] = buf[0] ? buf : SpecDefault(section, key);
    const bool found = section != "Modules" && GetPrivateProfileStringA(section.c_str(), key.c_str(), "", buf, sizeof(buf), IniOf(section).c_str()) > 0;
    return g_fileRows[id] = found ? buf : SpecDefault(section, key);
}

static std::string FileRow(const std::string& section, const std::string& key)
{
    const auto pending = g_fileWrites.find(section + "." + key);
    return pending != g_fileWrites.end() ? WriteValue(pending->second) : SavedRow(section, key);
}

static std::string Get(const std::string& section, const std::string& key)
{
    char buf[128] = {};
    const SettingsBus* bus = Bus();
    if (bus && bus->Get(section.c_str(), key.c_str(), buf, sizeof(buf)))
        return buf;
    return FileRow(section, key);
}

static std::string Default(const std::string& section, const std::string& key)
{
    char buf[128] = {};
    const SettingsBus* bus = Bus();
    if (bus && bus->Default(section.c_str(), key.c_str(), buf, sizeof(buf)))
        return buf;
    return SpecDefault(section, key);
}

static void Toast(const std::string& s);

static bool Want(int row) { return atof(Get("Modules", modules::kRowNames[row]).c_str()) != 0; }

// The bus's values held against the tab's, only when its generation has moved: what moved by this page's own write is the player's (the rows its
// owner changed with it too), what moved by another hand is where the row goes back to.
// `always`: before a write of the page's own, for what the debug channel and `config reload` change without the bus.
static void Look(bool ownWrite, bool always = false)
{
    const SettingsBus* bus = Bus();
    if (!bus || (!always && bus->Generation() == g_lookedAt))
        return;
    g_lookedAt = bus->Generation();
    for (Snapshot& s : g_snapshot)
        if (bus->Find(s.section.c_str(), s.key.c_str())) // (else its module is off now)
            optrules::LookAt(Get(s.section, s.key), ownWrite, s.back, s.players);
}
// Round every write of this page's to the bus; one inside another counts once.
struct PlayersWrite
{
    PlayersWrite()
    {
        if (!g_writing++)
            Look(false, true);
    }
    ~PlayersWrite()
    {
        if (!--g_writing)
            Look(true);
    }
    PlayersWrite(const PlayersWrite&) = delete;
    PlayersWrite& operator=(const PlayersWrite&) = delete;
};

static bool BusSet(const std::string& section, const std::string& key, const std::string& value)
{
    const PlayersWrite mark;
    const SettingsBus* bus = Bus();
    const bool ok = bus && bus->Set(section.c_str(), key.c_str(), value.c_str());
    if (!ok)
        Log("options page: set %s.%s = %s refused", section.c_str(), key.c_str(), value.c_str());
    return ok;
}

// A value on the bus when a module owns its key, else for the file when the page keeps: a head's live key must reach the next start whichever modules run now.
static void SetAnywhere(const std::string& section, const std::string& key, const std::string& value)
{
    const SettingsBus* bus = Bus();
    if (bus && bus->Find(section.c_str(), key.c_str()))
        BusSet(section, key, value);
    else
        g_fileWrites[section + "." + key] = {section, key, value, false};
}

// A row of [Modules] the rule "one of Subtitles and Controller stays on" (options_rules.h PlanHead) has a word on. With both off nothing of FLvibed starts, this page included.
static void SetModule(const char* name, bool on)
{
    const bool subtitles = !strcmp(name, "subtitles"), controller = !strcmp(name, "controller");
    const optrules::Feature feature = subtitles ? optrules::Feature::Subtitles : controller ? optrules::Feature::Controller : optrules::Feature::Other;
    const bool other = feature != optrules::Feature::Other && Want(subtitles ? modules::kController : modules::kSubtitles);
    const optrules::HeadPlan p = optrules::PlanHead(feature, false, on, other, true);
    if (p.setModule)
        BusSet("Modules", name, p.module ? "1" : "0");
    else
        SetAnywhere("Subtitles", "enabled", "0"); // the Subtitles module stays loaded, showing nothing
    if (p.subtitlesStayLoaded)
    {
        BusSet("Modules", "subtitles", "1");
        SetAnywhere("Subtitles", "enabled", "0");
    }
}

static bool Set(const std::string& section, const std::string& key, const std::string& value)
{
    if (section == "Modules")
    {
        SetModule(key.c_str(), atof(value.c_str()) != 0);
        return true;
    }
    return BusSet(section, key, value);
}

static std::string FormatNumber(double v, int decimals)
{
    char buf[64];
    if (decimals <= 0)
        sprintf_s(buf, "%.0f", v);
    else
        sprintf_s(buf, "%.*f", decimals, v);
    return buf;
}

static int Decimals(float step)
{
    if (step <= 0 || step >= 1)
        return 0;
    int d = 0;
    double s = step;
    while (d < 4 && std::fabs(s - std::round(s)) > 1e-4) // (0.01f is 0.00999999977: compare rounded)
        s *= 10, ++d;
    return d;
}

// ------------------------------------------------------------------ the rows of a tab
static bool ShowAdvanced() { return atof(Get("Controller", "show_advanced").c_str()) != 0; }

static bool TabIs(const char* id) { return g_tab >= 0 && g_tab < uimeta::kTabCount && !strcmp(uimeta::kTabs[g_tab].id, id); }

// The [Modules] row that a row belongs to; -1 = core's: it acts whatever is on. A row of `[Controller]` that a cut module reads has its home with that module
// (core\ui\shared_rows.h, core\ui\hud_rows.h); the rest of a section is that section's module.
static int RowOwner(const char* section, const char* key)
{
    static const struct
    {
        const char* key;
        int row;
    } kRows[] = {{"speedrun_timer", modules::kSpeedrun},
                 {"livesplit", modules::kSpeedrun},        {"livesplit_port", modules::kSpeedrun},    {"livesplit_gametime", modules::kSpeedrun},
                 {"movie_fit", modules::kMovies},
                 {"npc_stall_log", modules::kNpc},         {"maneuver_button", modules::kAutopilot},  {"autopilot_key", modules::kAutopilot},
                 {"autopilot_cancel", modules::kAutopilot}, {"ap_hints", modules::kAutopilot},        {"maneuver_watchdog", -1},
                 {"text_size", -1},                        {"hud_size", -1},                          {"fluf_windows", -1},
                 {"camera_fit", modules::kDisplay},        {"camera_motion", modules::kDisplay},
                 {"mouse_raw", -1},                        {"fov", modules::kDisplay},              {"show_advanced", -1},                    {"button_hints", -1}, {"hud_parts", -1},
                 {"hit_effects", modules::kHud},           {"hud_font_source", -1},
                 {"hud_house", modules::kHud},             {"dock_camera", -1}};
    for (const auto& r : kRows)
        if (!strcmp(key, r.key))
            return r.row;
    for (const settings::Def& d : hudrows::kRows)
        if (!strcmp(key, d.name))
            return modules::kHud;
    if (!strcmp(section, "Modules") || !strcmp(section, "Choices"))
        return -1;
    return !strcmp(section, "Autopilot") ? modules::kAutopilot : !strcmp(section, "Subtitles") ? modules::kSubtitles : modules::kController;
}

// The flight's own rows: the pad's, and the autopilot's math reads them too.
static bool AutopilotReads(const char* key) { return !strcmp(key, "steer_scale") || !strcmp(key, "aim_cone") || !strcmp(key, "invert_y"); }

// The module's words in `ui rows` and the description, when it is off or a fault stopped it.
static void NoteModule(Entry& e)
{
    static const struct
    {
        const wchar_t* note;
        const char* name;
        int slot;
    } kWords[modules::kRows] = {{L"SUBTITLES MODULE OFF", "Subtitles", -1},  {L"CONTROLLER MODULE OFF", "Controller", -1},
                                {L"HUD MODULE OFF", "HUD", modslots::kHud},  {L"AUTOPILOT MODULE OFF", "Autopilot", modslots::kAutopilot},
                                {L"SPEEDRUN MODULE OFF", "Speedrun", modslots::kSpeedrun}, {L"DISPLAY MODULE OFF", "Display", -1},
                                {L"NPC MODULE OFF", "NPC", modslots::kNpc},  {L"MOVIES MODULE OFF", "Movies", -1}};
    if (!hostcalls::g.ModuleOn || (e.kind == Entry::Row && e.meta->head))
        return;
    const char* key = !e.key.empty() ? e.key.c_str() : e.kind == Entry::Row ? e.meta->key : "";
    if (e.key.empty() && !(e.kind == Entry::Row && e.meta->preset)) // (a button of the page's own)
        return;
    const int row = RowOwner(e.section.c_str(), key);
    if (row < 0)
        return;
    const auto& w = kWords[row];
    const std::string name = w.name;
    if (hostcalls::g.ModuleOn(row))
    {
        if (w.slot >= 0 && modslots::g_fault[w.slot])
        {
            e.offNote = L"MODULE STOPPED";
            e.offHelp = "It stopped after a fault. Restart the game.";
        }
        return;
    }
    if (AutopilotReads(key) && hostcalls::g.ModuleOn(modules::kAutopilot))
        return;
    e.offNote = w.note;
    e.offHelp = "The " + name + " module is off, so this row does nothing: it shows the value in the file.";
}

static Entry RowEntry(const uimeta::Row& row, const char* head, bool indent)
{
    const SettingsBus* bus = Bus();
    Entry e;
    e.kind = Entry::Row;
    e.meta = &row;
    e.label = Widen(row.label);
    e.help = row.help;
    e.section = row.section;
    e.key = row.regKey ? row.regKey : "";
    e.def = (bus && row.regKey) ? bus->Find(row.section, row.regKey) : nullptr;
    e.head = head;
    e.indent = indent && !row.head;
    // a row with a registry key the bus does not have (its module is off): shown dimmed, so the spec's rows are all visible and the gap is honest
    e.interactive = row.kind == uimeta::Button || !row.regKey || e.def != nullptr;
    NoteModule(e);
    return e;
}

static void HeaderEntry(const std::wstring& label)
{
    Entry h;
    h.kind = Entry::Header;
    h.label = label;
    g_entries.push_back(h);
}

static const uimeta::PresetSet* PresetsOf(const uimeta::Row& row) { return row.preset ? uimeta::FindPresets(row.key) : nullptr; }

static int PresetIndexOf(const uimeta::Row& row);

// A hidden row a preset covers: while the preset reads a word the row's value is that word's, and the row needs no line of its own.
static bool NamedByPreset(const uimeta::Row& row)
{
    if (!row.regKey)
        return false;
    for (const uimeta::PresetSet& s : uimeta::kPresetSets)
    {
        const uimeta::Row* owner = uimeta::FindRow(s.rowKey);
        if (!owner || PresetIndexOf(*owner) == owner->optionCount - 1)
            continue;
        for (int m = 0; m < s.presets[0].count; ++m)
            if (!strcmp(s.presets[0].values[m].key, row.regKey))
                return true;
    }
    return false;
}

// A registry row the spec does not name and no row lists: never on the page (the ini and docs\SETTINGS.md hold it), a count on
// MORE when it differs from its default.
template <class Fn>
static void ForEachRawRow(Fn fn)
{
    const SettingsBus* bus = Bus();
    for (int i = 0; bus && i < bus->Count(); ++i)
    {
        const SettingsBusSection* sec = bus->Section(i);
        for (size_t r = 0; sec && r < sec->count; ++r)
            if (strcmp(sec->section, "Choices") != 0 && !uimeta::FindRegistryRow(sec->section, sec->defs[r].name)) // (the install's choices have their pages: options_kit.h)
                fn(*sec, sec->defs[r]);
    }
}

static int OtherChanged()
{
    int n = 0;
    ForEachRawRow([&n](const SettingsBusSection& sec, const settings::Def& d)
                  { n += !SameValue(Get(sec.section, d.name), Default(sec.section, d.name)); });
    return n;
}

// ------------------------------------------------------------------ the install's choices (core\game\choices\), for both looks
// Where a choice stands is its row's word (rows.h `page`, OW 2318); here only which page of the options that word is. (New Game's own is on the
// page NEW GAME opens.)
constexpr int kOnHud = 0; // (the tab; the game's pages: prefsrules::Page, options_kit.h)
constexpr struct
{
    const char* word;
    int page;
} kPages[] = {{"general", kit::kGamePages + 1}, {"performance", kit::kGamePages + 2}, {"audio", kit::kGamePages + 3}, {"hud", kOnHud}};
constexpr const char* kChoices = "Choices"; // (their section on the settings bus)
constexpr const char* kAsInstalled = "-1";

static const choices::Live* Live() { return choices::Instance(); }
static int ChoiceOf(const std::string& id)
{
    for (int c = 0; Live() && c < Live()->Count(); ++c)
        if (id == Live()->Id(c))
            return c;
    return -1;
}
// What a choice stands on: the player's pick, else as the setup left it
static int ValueOf(int c)
{
    const int picked = atoi(Get(kChoices, Live()->Id(c)).c_str());
    return picked >= 0 ? picked : Live()->Installed(c);
}
static std::vector<int> ValuesOf(int c)
{
    std::vector<int> all;
    for (int v = 0; v < Live()->Values(c); ++v)
        if (Live()->Offered(c, v) || v == ValueOf(c))
            all.push_back(v);
    return all;
}
static void SetChoice(int c, int v) { BusSet(kChoices, Live()->Id(c), v == Live()->Installed(c) ? kAsInstalled : std::to_string(v)); }

static int PageOf(int head)
{
    for (const auto& p : kPages)
        if (!strcmp(p.word, Live()->HeadPage(head)))
            return p.page;
    return kit::kNone;
}
static std::vector<int> ChoicesUnder(int head)
{
    std::vector<int> all;
    for (int c = 0; c < Live()->Count(); ++c)
        if (Live()->HeadOf(c) == head)
            all.push_back(c);
    return all;
}
// A value in the page's words.
static std::string ValueWord(int c, int v)
{
    std::string word = v < 0 ? "as installed" : Live()->ValueName(c, v);
    if (word == "On" || word == "Off")
        return word == "On" ? "ENABLED" : "DISABLED";
    for (char& ch : word)
        ch = static_cast<char>(toupper(static_cast<unsigned char>(ch)));
    return word;
}

// The choices under a head that this start came too late for: how many, and why.
static int LateOnes(int head, std::string& why)
{
    int n = 0;
    for (const int c : ChoicesUnder(head))
        if (*Live()->Late(c))
            why = Live()->Late(c), ++n;
    return n;
}
constexpr const wchar_t* kLateWord = L"FLVIBED STARTS TOO LATE";
static std::string LateName(int n) { return std::to_string(n) + (n == 1 ? " more choice" : " more choices"); }

// With the game's own HUD there is no page of the game's to stand on: the choices are rows of MORE here, those of the original HUD of HUD.
// A row's words are made for it and live as long as the entries.
struct ChoiceRow
{
    std::string label;
    std::vector<std::string> words, numbers;
    std::vector<const char*> options, values;
    uimeta::Row row{};
};
static std::list<ChoiceRow> g_choiceRows;

static void ChoiceEntry(int c)
{
    g_choiceRows.emplace_back();
    ChoiceRow& r = g_choiceRows.back();
    r.label = Live()->Name(c);
    for (const int v : ValuesOf(c))
        r.words.push_back(ValueWord(c, v)), r.numbers.push_back(std::to_string(v));
    for (size_t i = 0; i < r.words.size(); ++i)
        r.options.push_back(r.words[i].c_str()), r.values.push_back(r.numbers[i].c_str());
    r.row.key = r.row.regKey = Live()->Id(c), r.row.section = kChoices, r.row.kind = uimeta::Picker, r.row.label = r.label.c_str();
    r.row.options = r.options.data(), r.row.values = r.values.data(), r.row.optionCount = static_cast<int>(r.options.size());
    r.row.scale = 1, r.row.unit = "", r.row.def = kAsInstalled, r.row.tier = uimeta::Simple, r.row.help = Live()->Help(c);
    r.row.needs = Live()->When(c) == 's' ? uimeta::Restart : uimeta::Live;
    g_entries.push_back(RowEntry(r.row, nullptr, false));
}

static void ChoiceEntries()
{
    std::string why;
    int late = 0;
    for (int h = 0; Live() && h < Live()->Heads(); ++h)
    {
        if (PageOf(h) == kOnHud ? !TabIs("hud") : !TabIs("more"))
            continue;
        bool head = false;
        for (const int c : ChoicesUnder(h))
            if (Live()->Offered(c, -1))
            {
                if (!head)
                    HeaderEntry(Widen(Live()->HeadName(h))), head = true;
                ChoiceEntry(c);
            }
        late += LateOnes(h, why);
    }
    if (!late)
        return;
    g_choiceRows.emplace_back();
    ChoiceRow& r = g_choiceRows.back();
    r.label = LateName(late);
    r.row.key = "choices_late", r.row.section = kChoices, r.row.kind = uimeta::Button, r.row.label = r.label.c_str(), r.row.btn = "NOT AVAILABLE", r.row.help = "";
    r.row.scale = 1, r.row.unit = "", r.row.tier = uimeta::Simple, r.row.needs = uimeta::Live;
    Entry e = RowEntry(r.row, nullptr, false);
    e.interactive = false, e.offNote = kLateWord, e.offHelp = why;
    g_entries.push_back(e);
}

static bool g_looksDue = false; // the look's row was built while the HUD could not name its looks (LookEntry): built again once it can (Update)

// The faction look's row: the spec's words with the looks between them that this install has (the HUD's: hud_door.h Looks), each by its own name. None yet
// (the classic HUD, or their files not read): a look the player chose before reads KEPT, never its bare letters
static void LookEntry(const uimeta::Row& row, const char* head, bool indent)
{
    std::vector<huddoor::Look> looks;
    huddoor::Looks(looks);
    g_looksDue = looks.empty();
    g_choiceRows.emplace_back();
    ChoiceRow& r = g_choiceRows.back();
    for (int i = 0; i < row.optionCount; ++i)
    {
        if (i + 1 == row.optionCount) // (the spec's last, NONE, stands last)
            for (const huddoor::Look& l : looks)
                r.words.push_back(str::Narrow(str::Upper(l.name))), r.numbers.push_back(l.id);
        r.words.push_back(row.options[i]), r.numbers.push_back(row.values[i]);
    }
    if (const std::string v = Get(row.section, row.regKey); looks.empty() && std::none_of(r.numbers.begin(), r.numbers.end(), [&](const std::string& n) { return SameValue(v, n); }))
        r.words.push_back("KEPT"), r.numbers.push_back(v);
    for (size_t i = 0; i < r.words.size(); ++i)
        r.options.push_back(r.words[i].c_str()), r.values.push_back(r.numbers[i].c_str());
    r.row = row, r.row.options = r.options.data(), r.row.values = r.values.data(), r.row.optionCount = static_cast<int>(r.options.size());
    g_entries.push_back(RowEntry(r.row, head, indent));
}

static void BuildCardEntries()
{
    for (int i = 0; i < uimeta::kCardRowCount; ++i)
    {
        const uimeta::CardRow& c = uimeta::kCardRows[i];
        const uimeta::Row* row = !strcmp(c.key, uimeta::kCardSubtitles.key) ? &uimeta::kCardSubtitles : uimeta::FindRow(c.key);
        if (!row)
            continue;
        Entry e = RowEntry(*row, nullptr, false);
        e.help = c.help;
        g_entries.push_back(e);
    }
}

static void BuildEntries()
{
    g_entries.clear();
    g_looksDue = false;
    g_choiceRows.clear();
    g_fileRows.clear();
    if (g_tab < 0 || g_tab >= uimeta::kTabCount)
        g_tab = 0;
    const bool advanced = ShowAdvanced();
    g_lastAdvanced = advanced;
    if (g_card)
    {
        BuildCardEntries();
        return;
    }
    const uimeta::Tab& tab = uimeta::kTabs[g_tab];
    const int otherChanged = OtherChanged();
    std::vector<Entry> changed; // YOU CHANGED
    for (int s = 0; s < tab.count; ++s)
    {
        const uimeta::Section& sec = tab.sections[s];
        bool header = !sec.label || !*sec.label; // (no header wanted)
        for (int r = 0; r < sec.count; ++r)
        {
            const uimeta::Row& row = sec.rows[r];
            // (the one row by pad: CONTROLLER is full at Large, and the handheld that sets Large has no such triggers; docs\UI_OPTIONS.md 1)
            const bool shown = row.tier == uimeta::Simple || advanced || (uiopt::Get().padTriggers && !strcmp(row.key, "trigger_effects"));
            if (!strcmp(row.key, "other_changed") && otherChanged == 0)
                continue;
            if (!optrules::OffersChoice(row.kind == uimeta::Picker, row.optionCount)) // (one word: nothing to choose; options_rules.h)
                continue;
            if (!shown)
            {
                const bool alias = row.regKey && uimeta::FindRegistryRow(row.section, row.regKey) != &row; // the same key stands on another row
                const bool differs = row.regKey && !alias && !SameValue(Get(row.section, row.regKey), Default(row.section, row.regKey));
                if (differs && optrules::ListChanged(true, differs, NamedByPreset(row)))
                    changed.push_back(RowEntry(row, sec.head, false));
                continue;
            }
            if (!header)
            {
                HeaderEntry(Widen(sec.label));
                header = true;
            }
            if (!strcmp(row.key, "hud_house"))
                LookEntry(row, sec.head, sec.indent);
            else
                g_entries.push_back(RowEntry(row, sec.head, sec.indent));
            if (!strcmp(row.key, "other_changed"))
                g_entries.back().label = Widen(("Other changed settings: " + std::to_string(otherChanged)).c_str());
        }
    }
    if (!changed.empty())
    {
        HeaderEntry(L"YOU CHANGED");
        g_entries.insert(g_entries.end(), changed.begin(), changed.end());
    }
    if (!kit::Opened()) // (the one options screen puts them by their pages: kit::Make)
        ChoiceEntries();
}

// Everything but a section label takes the focus: a row that cannot change says why in the description.
static bool Interactive(int i)
{
    return i >= 0 && i < static_cast<int>(g_entries.size()) && g_entries[i].kind != Entry::Header;
}

// The parent row (the spec's `parent` key) is off: the row is greyed and inert. With `parentOn` the row is live only
// while the parent holds that value (the aim assists: RETICLE aim only). A parent greyed by its own parent counts as off
// (the hull pattern under the hull cue under the shield cue).
static bool RowParentOff(const uimeta::Row& r, int depth)
{
    if (!r.parent || r.head || depth > 4)
        return false;
    const uimeta::Row* p = uimeta::FindRow(r.parent);
    if (!p || !p->regKey || p->head) // (a head has its own word on its rows)
        return false;
    return optrules::ParentOff(Get(p->section, p->regKey), r.parentOn) || RowParentOff(*p, depth + 1);
}

static bool ParentOff(const Entry& e)
{
    return e.kind == Entry::Row && RowParentOff(*e.meta, 0);
}

// ------------------------------------------------------------------ the heads
static int ModuleRow(const uimeta::Row& head)
{
    for (int r = 0; head.head && r < modules::kRows; ++r)
        if (!strcmp(modules::kRowNames[r], head.head))
            return r;
    return -1;
}

static bool TwoKeys(const uimeta::Row& head) { return head.regKey && strcmp(head.section, "Modules") != 0; }

static bool Faulted(int row)
{
    const int slot = row == modules::kHud ? modslots::kHud : row == modules::kAutopilot ? modslots::kAutopilot : row == modules::kSpeedrun ? modslots::kSpeedrun
                     : row == modules::kNpc ? modslots::kNpc : -1;
    return slot >= 0 && modslots::g_fault[slot] != 0;
}

static Head HeadStateOf(const uimeta::Row& head)
{
    const int row = ModuleRow(head);
    optrules::HeadKeys k;
    if (row < 0)
        return Head::Enabled;
    k.twoKeys = TwoKeys(head);
    k.live = k.twoKeys && atof(Get(head.section, head.regKey).c_str()) != 0;
    k.want = Want(row);
    k.running = hostcalls::g.ModuleOn ? hostcalls::g.ModuleOn(row) : true;
    k.fault = Faulted(row);
    return optrules::HeadState(k);
}

static const uimeta::Row* HeadRowOf(const Entry& e)
{
    if (!e.head || (e.kind == Entry::Row && e.meta->head))
        return nullptr;
    return uimeta::FindRow(e.head);
}

static bool IsFov(const Entry& e) { return e.kind == Entry::Row && e.key == "fov"; }

// The slot the pad flies (bindings.h SlotOf); -1: a shipped layout
static int SlotFlown() { return bindings::SlotOf(atoi(Get("Controller", "pad_preset").c_str())); }
// A row a shipped layout is flown with, while a layout of the player's own flies: that one answers it itself (bindings.h Flown)
static bool OwnLayoutSays(const Entry& e)
{
    if (e.kind != Entry::Row || (e.key != "weapon_groups" && e.key != "y_swap" && e.key != "holds_as_toggles"))
        return false;
    const int slot = SlotFlown();
    return slot >= 0 && bindings::InSlot(slot).status == bindings::File::Ok;
}

// the row that opens the list of the flight HUD's parts under itself (hudparts.h). The game's own page has no list: there its button turns the
// one part both HUDs have, the button hints, on and off
constexpr const char* kPartsKey = "hud_parts";
static hudparts::Mask PartsNow() { return hudparts::Read(Get("Controller", kPartsKey).c_str()); }
static bool OnBothHuds(const Entry& e) { return e.kind == Entry::Row && (e.key == kPartsKey || !strcmp(e.meta->key, "button_hints")); }
// BUTTON HINTS says when the hints show. It stays live with their part off in the list: the part takes the flight's hints only, and its
// prompt_bar still says when the row shows docked, in windows, the map and menus (OW 2458-2462; it waited dimmed from the MARKS review of
// 20 Dec until then)

// The row does nothing on the HUD that is on (the cues' rows, the game's text size, on the game's own HUD)
static bool Idle(const Entry& e)
{
    if (e.kind != Entry::Row || !e.meta->acts)
        return false;
    const uimeta::Row* hud = uimeta::FindRow("hud_style");
    return !optrules::Acts(e.meta->acts, hud && optrules::RowsLive(HeadStateOf(*hud)), atof(Get("Controller", "classic_cues").c_str()) != 0);
}

// The row cannot change now: under a head that is not ENABLED, its owner is not on the bus, or another mod holds what it sets.
static bool Dimmed(const Entry& e)
{
    if ((IsFov(e) && !fovrules::Free(fov::Now().state)) || OwnLayoutSays(e) || Idle(e))
        return true;
    if (e.kind == Entry::Header || (e.kind == Entry::Row && e.meta->head))
        return false;
    if (const uimeta::Row* head = HeadRowOf(e))
        if (!OnBothHuds(e) && !optrules::RowsLive(HeadStateOf(*head)))
            return true;
    return !e.interactive || !e.offNote.empty();
}

// What the description says of a dimmed row.
static std::string DimHelp(const Entry& e)
{
    if (const uimeta::Row* head = HeadRowOf(e))
        switch (HeadStateOf(*head))
        {
        case Head::Disabled: return head->offHelp ? head->offHelp : "";
        case Head::DisabledAtNextStart: return "It keeps working until you restart.";
        case Head::EnabledAtNextStart: return "It comes on at the next start. Your setting is kept.";
        case Head::Stopped: return "It stopped after a fault. Restart the game.";
        default: break;
        }
    if (e.offHelp.empty() && Idle(e))
        return e.meta->offHelp ? e.meta->offHelp : "";
    if (e.offHelp.empty() && OwnLayoutSays(e))
        return "Custom layouts set this in BINDINGS.";
    if (IsFov(e) && e.offHelp.empty())
        return std::string(fov::Now().state == fovrules::Cams::Others ? "Another mod sets the camera's angle" : "FLvibed cannot reach this game's cameras") +
               ", so this row does nothing. Your setting is kept.";
    return e.offHelp;
}

// Acting on a head: `pick` for the row with words, the option chosen; else the wanted state. `confirmed`: the Controller's dialog was answered.
static void ActHead(const uimeta::Row& head, bool on, int pick, bool confirmed)
{
    const int row = ModuleRow(head);
    if (row < 0)
        return;
    const bool subtitles = row == modules::kSubtitles, controller = row == modules::kController;
    const optrules::Feature feature = subtitles    ? optrules::Feature::Subtitles
                                      : controller ? optrules::Feature::Controller
                                      : row == modules::kHud && TwoKeys(head) ? optrules::Feature::Hud2
                                                                              : optrules::Feature::Other;
    const bool other = (subtitles || controller) && Want(subtitles ? modules::kController : modules::kSubtitles);
    const optrules::HeadPlan p = optrules::PlanHead(feature, TwoKeys(head), on, other, confirmed);
    if (p.ask)
    {
        g_modal = Modal::DisableController;
        g_modalFocus = 1;
        return;
    }
    if (p.setLive)
    {
        const int option = pick >= 0 ? pick : p.live ? 0 : head.optionCount - 1; // (a head with words: its first is on, its last off)
        SetAnywhere(head.section, head.regKey, head.values ? head.values[option] : p.live ? "1" : "0");
    }
    if (!p.moduleStays)
        SetModule(modules::kRowNames[row], on);
    Log("options page: head %s -> %s%s", head.key, on ? "on" : "off", p.moduleStays ? " (the module row kept)" : "");
}

// ------------------------------------------------------------------ presets
// A member a module owns now: the others cannot be set, so they do not decide the word.
static bool MemberOwned(const uimeta::PresetValue& m)
{
    const SettingsBus* bus = Bus();
    return bus && bus->Find(m.section, m.key);
}

// The preset row's option index: the matching preset, else the last option (CUSTOM). A real row (pad_preset) names its preset.
static int PresetIndexOf(const uimeta::Row& row)
{
    const int custom = row.optionCount - 1;
    const uimeta::PresetSet* s = PresetsOf(row);
    if (!s)
        return custom;
    const int chosen = row.regKey ? atoi(Get(row.section, row.regKey).c_str()) : -1;
    return optrules::PresetWord(s->presets, s->count, custom, chosen, [](const uimeta::PresetValue& m) { return Get(m.section, m.key); }, MemberOwned);
}

static int PresetIndex(const Entry& e) { return PresetIndexOf(*e.meta); }

static void SetPreset(const Entry& e, int index)
{
    const uimeta::PresetSet* s = PresetsOf(*e.meta);
    if (!s || index < 0 || index >= s->count)
        return;
    if (e.meta->regKey)
        Set(e.section, e.key, std::to_string(index));
    const uimeta::Preset& p = s->presets[index];
    for (int i = 0; i < p.count; ++i)
        if (MemberOwned(p.values[i]))
            Set(p.values[i].section, p.values[i].key, p.values[i].value);
    Log("options page: preset %s", p.name);
}

// ------------------------------------------------------------------ row values
// The card's Subtitles row: off is the head, a word is the head on and `size`.
static bool IsCardSubtitles(const Entry& e) { return e.kind == Entry::Row && e.meta == &uimeta::kCardSubtitles; }

static const uimeta::Row* SubtitlesHead()
{
    static const uimeta::Row* const head = uimeta::FindRow("enabled");
    return head;
}

// The picker's option index of a spec row (-1 = the registry holds a value no option names).
static int PickerIndex(const Entry& e)
{
    if (e.meta->preset)
        return PresetIndex(e);
    if (IsCardSubtitles(e))
    {
        const Head h = SubtitlesHead() ? HeadStateOf(*SubtitlesHead()) : Head::Disabled;
        return h == Head::Enabled || h == Head::EnabledAtNextStart ? 1 + atoi(Get("Subtitles", "size").c_str()) : 0;
    }
    const std::string v = e.section == kChoices ? std::to_string(ValueOf(ChoiceOf(e.key))) : Get(e.section, e.key);
    if (e.meta->values)
    {
        for (int i = 0; i < e.meta->optionCount; ++i)
            if (SameValue(v, e.meta->values[i]))
                return i;
        return -1;
    }
    const int i = atoi(v.c_str());
    return i >= 0 && i < e.meta->optionCount ? i : -1;
}

// hud_size on this screen (core\game\hudsize.h OnScreen, core\ui\hud_door.h SizeSameAs; HUD 2 only, the classic HUD keeps every
// preset): the preset `value` draws as here. Another than itself = greyed: never picked, a saved one drawn grey with what draws instead.
static bool IsHudSize(const Entry& e) { return e.kind == Entry::Row && e.meta && e.meta->key && !strcmp(e.meta->key, "hud_size"); }
static int SizeOnScreen(int value)
{
    const float W = static_cast<float>(fl::ScreenWidth()), H = static_cast<float>(fl::ScreenHeight());
    return hudsize::OnScreen(value, huddoor::SizeSameAs(value, W, H));
}

static void SetPickerIndex(const Entry& e, int i)
{
    if (e.meta->preset)
    {
        // CUSTOM has no table to apply: the row reads it when a member differs, and either step from it lands on a word (docs\UI_OPTIONS.md 6.2)
        const uimeta::PresetSet* s = PresetsOf(*e.meta);
        const int n = s ? s->count : 0;
        if (n > 0)
            SetPreset(e, i >= n ? 0 : i < 0 ? n - 1 : i);
        return;
    }
    const int n = e.meta->optionCount;
    i = ((i % n) + n) % n;
    if (IsCardSubtitles(e))
    {
        if (SubtitlesHead())
            ActHead(*SubtitlesHead(), i != 0, -1, true);
        if (i != 0)
            SetAnywhere("Subtitles", "size", std::to_string(i - 1));
        return;
    }
    if (e.section == kChoices)
        return SetChoice(ChoiceOf(e.key), atoi(e.meta->values[i]));
    Set(e.section, e.key, e.meta->values ? e.meta->values[i] : std::to_string(i));
}

// The row's highest value: the field of view's ends where this screen's does.
static float SliderMax(const Entry& e) { return IsFov(e) ? std::min(fov::Now().highest, e.meta->max) : e.meta->max; }

static float SliderValue(const Entry& e) // in ui units
{
    const float v = static_cast<float>(atof(Get(e.section, e.key).c_str())) * e.meta->scale;
    return IsFov(e) ? std::min(v, SliderMax(e)) : v; // (a file from another screen may hold more: the saved value stays)
}

static void SetSliderValue(const Entry& e, float v)
{
    const uimeta::Row& m = *e.meta;
    const float step = m.step > 0 ? m.step : 1.0f;
    v = std::round(v / step) * step;
    v = std::clamp(v, m.min, SliderMax(e));
    char buf[64];
    sprintf_s(buf, "%g", v / m.scale);
    Set(e.section, e.key, buf);
}

static std::wstring SliderCaption(const Entry& e, float v)
{
    if (IsFov(e))
        return !e.offNote.empty() || fovrules::Free(fov::Now().state) ? Widen(fov::Caption(v).c_str()) : L"NOT AVAILABLE";
    const uimeta::Row& m = *e.meta;
    std::string s = FormatNumber(v, Decimals(m.step)) + m.unit;
    if (m.optionCount > 0 && m.max > m.min)
    {
        const int i = static_cast<int>(std::lround((v - m.min) / (m.max - m.min) * (m.optionCount - 1)));
        s += std::string("  ") + m.options[std::clamp(i, 0, m.optionCount - 1)];
    }
    return Widen(s.c_str());
}

static bool Changed(const Entry& e)
{
    if (e.kind == Entry::Row && e.meta->preset && !e.meta->regKey)
        return PresetIndex(e) != 0; // a bundle's first word is its default
    if (IsCardSubtitles(e)) // (its one word stands for the head and the size: what ResetEntry puts back)
        return optrules::HeadChanged(Get("Modules", "subtitles"), Default("Modules", "subtitles"), true, Get("Subtitles", "enabled"), Default("Subtitles", "enabled")) ||
               !SameValue(Get("Subtitles", "size"), Default("Subtitles", "size"));
    if (e.kind == Entry::Row && e.meta->head)
        return optrules::HeadChanged(Get("Modules", e.meta->head), Default("Modules", e.meta->head), TwoKeys(*e.meta), Get(e.section, e.key), Default(e.section, e.key));
    if (e.key.empty())
        return false;
    return !SameValue(Get(e.section, e.key), Default(e.section, e.key));
}

static void Toast(const std::string& s)
{
    g_toast = s;
    g_toastTime = 4.0f;
}

// ------------------------------------------------------------------ open / close / save
static void TakeSnapshot()
{
    g_snapshot.clear();
    const SettingsBus* bus = Bus();
    if (!bus)
        return;
    g_lookedAt = bus->Generation();
    for (int i = 0; i < bus->Count(); ++i)
    {
        const SettingsBusSection* sec = bus->Section(i);
        if (!sec)
            continue;
        for (size_t r = 0; r < sec->count; ++r)
        {
            const std::string now = Get(sec->section, sec->defs[r].name);
            g_snapshot.push_back({sec->section, sec->defs[r].name, now, now});
        }
    }
}

static bool IsOwed(const SettingsBus* bus, const std::string& section)
{
    for (int i = 0; const char* s = bus->OwedSection(i); ++i)
        if (section == s)
            return true;
    return false;
}

// Leaving a tab or the page. Kept: the rows no module owns go to what is owed to the files, and every section with a value changed since the
// snapshot is written through its owner. Either way what an earlier save still owes is tried again (core\settings_owed.h).
static void SaveChanged(bool keep)
{
    const SettingsBus* bus = Bus();
    if (!bus)
        return;
    if (keep)
        for (const auto& w : g_fileWrites)
            bus->Owe(IniOf(w.second.section).c_str(), w.second.section.c_str(), w.second.key.c_str(), w.second.gone ? nullptr : w.second.value.c_str());
    g_fileWrites.clear();
    g_fileRows.clear();
    if (bus->OwedSection(0))
        Log("options page: owed writes -> %s", bus->SaveOwed([](const char* line) { Log("%s", line); }) ? "ok" : "not written, still owed");
    const bool layout = g_layoutKept;
    g_layoutKept = false;
    if (!keep)
    {
        if (layout) // (kept on its own screen; what this tab changed beside it is taken back by now: RevertTab)
            Log("options page: save Controller -> %s", bus->Save("Controller") ? "ok" : "not written, owed");
        return;
    }
    std::vector<std::string> sections;
    for (const Snapshot& s : g_snapshot)
        if (!SameValue(Get(s.section, s.key), s.value) &&
            std::find(sections.begin(), sections.end(), s.section) == sections.end())
            sections.push_back(s.section);
    for (const std::string& s : sections)
        Log("options page: save %s -> %s", s.c_str(), bus->Save(s.c_str()) ? "ok" : IsOwed(bus, s) ? "not written, owed" : "no writer");
}

// The open tab has a change of the player's: on the bus, or a pending one for a file that says another (asked every frame).
static bool HasChanges()
{
    Look(false);
    for (const auto& w : g_fileWrites)
        if (!SameValue(WriteValue(w.second), SavedRow(w.second.section, w.second.key)))
            return true;
    return std::any_of(g_snapshot.begin(), g_snapshot.end(), [](const Snapshot& s) { return s.players; });
}

// The player's changes on the open tab taken back, and nothing else: a value a module changed meanwhile stays.
static void RevertTab()
{
    const PlayersWrite mark;
    const SettingsBus* bus = Bus(); // (not Set: going back is no player's choice to refuse)
    g_fileWrites.clear();
    int n = 0;
    for (const Snapshot& s : g_snapshot)
        if (bus && s.players)
            n += bus->Set(s.section.c_str(), s.key.c_str(), s.back.c_str()) ? 1 : 0;
    Log("options page: %d value(s) of tab %s taken back", n, uimeta::kTabs[g_tab].label);
}

// A row back to its default: on the bus, or for its file when no module owns it now.
static bool ResetRow(const char* section, const char* key)
{
    const PlayersWrite mark;
    const SettingsBus* bus = Bus();
    if (bus && bus->Find(section, key))
        return bus->Reset(section, key);
    if (!strcmp(section, "Modules"))
        return false;
    g_fileWrites[std::string(section) + "." + key] = {section, key, "", true};
    return true;
}

// An entry of the page back to its default, a head's and a bundle's too (a bundle's members are hidden rows, so its row resets them): the values reset
static int ResetEntry(const Entry& e)
{
    int n = 0;
    if (e.kind == Entry::Header)
        return n;
    if (e.kind == Entry::Row && e.meta->head)
        n += ResetRow("Modules", e.meta->head) ? 1 : 0;
    if (IsCardSubtitles(e))
    {
        ResetRow("Modules", "subtitles");
        ResetRow("Subtitles", "enabled");
        ResetRow("Subtitles", "size");
        return n;
    }
    if (!e.key.empty())
        n += ResetRow(e.section.c_str(), e.key.c_str()) ? 1 : 0;
    if (e.kind == Entry::Row && e.meta->preset)
        if (const uimeta::PresetSet* s = PresetsOf(*e.meta))
            for (int m = 0; m < s->presets[0].count; ++m)
                n += ResetRow(s->presets[0].values[m].section, s->presets[0].values[m].key) ? 1 : 0;
    return n;
}

// DEFAULT: this tab's rows, heads and bundles and YOU CHANGED rows included, back at once.
static void ResetTab()
{
    const PlayersWrite mark;
    int n = 0;
    for (const Entry& e : g_entries)
        n += ResetEntry(e);
    Log("options page: default reset %d row(s) of tab %s", n, g_card ? "card" : uimeta::kTabs[g_tab].label);
}

// RESET THEM: the keys no row lists. CANCEL still takes it back.
static void ResetOthers()
{
    const PlayersWrite mark;
    const SettingsBus* bus = Bus();
    int n = 0;
    ForEachRawRow([&](const SettingsBusSection& sec, const settings::Def& d)
                  {
                      if (!SameValue(Get(sec.section, d.name), Default(sec.section, d.name)))
                          n += bus->Reset(sec.section, d.name) ? 1 : 0;
                  });
    Log("options page: reset %d other row(s)", n);
}

static void ResetEverything()
{
    const PlayersWrite mark;
    const SettingsBus* bus = Bus();
    if (!bus)
        return;
    int n = 0;
    for (int i = 0; i < bus->Count(); ++i)
    {
        const SettingsBusSection* sec = bus->Section(i);
        if (!sec)
            continue;
        for (size_t r = 0; r < sec->count; ++r)
            n += bus->Reset(sec->section, sec->defs[r].name) ? 1 : 0;
    }
    // A module that is off has no registry on the bus: its rows go from the file, or they would come back with the module, which this reset has just turned on. They go when
    // the page keeps, so CANCEL reverses this too.
    int gone = 0;
    for (int t = 0; t < uimeta::kTabCount; ++t)
        for (int s = 0; s < uimeta::kTabs[t].count; ++s)
            for (int r = 0; r < uimeta::kTabs[t].sections[s].count; ++r)
            {
                const uimeta::Row& row = uimeta::kTabs[t].sections[s].rows[r];
                if (!row.regKey || !strcmp(row.section, "Modules") || bus->Find(row.section, row.regKey))
                    continue;
                gone += ResetRow(row.section, row.regKey) ? 1 : 0;
            }
    Log("options page: reset everything (%d rows, %d from the files)", n, gone);
    Toast("Every FLvibed setting is back to its default");
}

// The game's window under the page takes no click (0: it does again). Told every frame while it holds.
static void HoldWindow(uintptr_t root)
{
    g_suppressed = root != 0 && hostcalls::g.SetHudHitSuppression;
    hostcalls::LeaveOutOfHitTest(hostcalls::kHitOptions, &root, root ? 1 : 0);
}

static void SuppressPauseMenu(bool on)
{
    // under the standalone panel the game's own buttons must not take the clicks: the pause menu's, the main menu's under the first-start card
    const uintptr_t root = !on ? 0 : g_card ? session::MainMenuRoot() : menu::PauseMenu();
    HoldWindow(root);
}

// The game's window our page is hosted in: the parent of the button the host put there. 0 none.
static u32 HostWindow()
{
    u32 root = 0;
    const u32 ours = g_hostMode == Host::Options ? uiclick::FindVisible("FLvibedOptionsButton") : 0;
    return ours && winplates::R32(ours + winplates::kParent, root) ? root : 0;
}

// Hosted, with a change to ask about: the window's own buttons (the game's pages, its close) would take a click and turn the page before any question.
// They take none then; the page sees the click itself (GameButtonAt) and runs the button once it has its answer.
static void HoldGameButtons()
{
    if (g_hostMode == Host::Options)
        HoldWindow(HasChanges() ? HostWindow() : 0);
    else if (g_hostMode == Host::Standalone)
        SuppressPauseMenu(true);
}
static u32 GameButtonAt(float px, float py)
{
    const u32 root = g_suppressed ? HostWindow() : 0;
    if (root)
        for (const ui::Item& i : ui::Collect())
            if (i.root == root && strcmp(i.name, "FLvibedOptionsButton") != 0 && std::fabs(px - i.x) <= i.hw && std::fabs(py - i.y) <= i.hh)
                return static_cast<u32>(i.ctl);
    return 0;
}

// The focus stands on a row: never past the list's end or on a section label.
static void SettleFocus()
{
    const int n = static_cast<int>(g_entries.size());
    g_focus = std::clamp(g_focus, 0, std::max(0, n - 1));
    while (g_focus < n && !Interactive(g_focus))
        ++g_focus;
    if (g_focus >= n)
        g_focus = 0;
}

// The list built anew under the player's hand (a setting changed, from here or elsewhere): the focus stays on its row and the row where it stood on
// the screen, so a second press, by whatever device, is for the same row. (23 Dec 2026: SHOW ALL SETTINGS adds rows above itself, and the next press
// changed another setting)
static void RebuildInPlace()
{
    const auto key = [](int i) { return Interactive(i) && g_entries[i].meta ? std::string(g_entries[i].meta->key) : std::string(); };
    const std::string was = key(g_focus);
    const int at = g_focus, rows = static_cast<int>(g_entries.size());
    BuildEntries();
    if (!was.empty())
        g_focus = optrules::PlaceOf(static_cast<int>(g_entries.size()), at, [&](int i) { return key(i) == was; });
    g_scroll = optrules::TopFor(g_focus, static_cast<float>(at - g_scroll), [](int) { return 1.0f; });
    g_anew.on = g_anew.on || g_focus != at || static_cast<int>(g_entries.size()) != rows;
    SettleFocus();
}

static void OpenAs(Host how)
{
    g_hostMode = how;
    g_open = true;
    g_modal = Modal::None;
    g_focus = g_card ? 0 : g_tabFocus[std::clamp(g_tab, 0, uimeta::kTabCount - 1)];
    g_scroll = 0;
    g_capturing = false;
    g_dragging = false;
    g_padDrove = false;
    g_lastPx = g_lastPy = -1;
    g_input.Reset();
    g_fileWrites.clear();
    TakeSnapshot();
    BuildEntries();
    SettleFocus();
    if (how == Host::Standalone)
        SuppressPauseMenu(true);
    g_settled = how != Host::Options; // hosted: drawn once the screen's slide has settled (HostedSettled)
    g_settleOpenTick = g_settleChangedTick = flclock::WallMs64();
    memset(g_settleRect, 0, sizeof(g_settleRect));
    Log("options page: open (%s, %u rows on tab %s, %u values snapshotted)",
        how == Host::Options ? "options screen" : "standalone", static_cast<unsigned>(g_entries.size()),
        uimeta::kTabs[g_tab].label, static_cast<unsigned>(g_snapshot.size()));
}

static void CloseAs(bool keep)
{
    if (!g_open)
        return;
    huddoor::BindsClose(); // (the game left the page by itself: what its screen asked was not answered)
    SaveChanged(keep);
    if (!g_card)
        g_tabFocus[g_tab] = g_focus;
    g_open = false;
    g_card = false;
    g_modal = Modal::None;
    g_capturing = false;
    SuppressPauseMenu(false);
    if (g_hostMode == Host::Options && hostcalls::g.OptionsPageState &&
        hostcalls::g.OptionsPageState() == 2 && hostcalls::g.ShowOptionsPage)
        hostcalls::g.ShowOptionsPage(false); // the game's page back
    g_hostMode = Host::None;
    g_input.Reset();
    Log("options page: closed (%s)", keep ? "kept" : "reverted");
}

// Opens the page where it belongs: with the game's Options screen up, hosted in its panel (the host switches to FLvibed's
// page and Update opens it hosted) - never the standalone panel on top of the screen (hotfix 0.2.5: the spec capture's
// "off-centre" page was the standalone panel, centred on the screen, over the Options screen's right-of-centre panel);
// else the standalone panel. Returns false when the host switch was asked for (the page opens at the next Update).
static bool OpenBest()
{
    if (g_open)
        return true;
    const int state = hostcalls::g.OptionsPageState ? hostcalls::g.OptionsPageState() : 0;
    if (state == 1 && hostcalls::g.ShowOptionsPage)
    {
        hostcalls::g.ShowOptionsPage(true);
        Log("options page: the Options screen is open - hosted there");
        return false;
    }
    OpenAs(state == 2 ? Host::Options : Host::Standalone);
    return true;
}

void Open()
{
    OpenBest();
}
void Close() { CloseAs(true); }
bool IsOpen() { return g_open; }
bool WantsInput() { return g_open; }

void Init()
{
    g_input.Init();
    g_input.SetRepeat(optrules::kRepeatFirst, optrules::kRepeatNext);
    g_input.SetPageKeys(true);
}

void Shutdown()
{
    if (g_open)
        CloseAs(true);
    else if (kit::Opened())
        kit::Close(true);
    else
        SaveChanged(false); // (what is owed, while its owners are there)
    uikit::FreeFonts();
    FreePreview();
    FreeCaption();
}

// The hosted screen's slide has settled (see g_settled): once per frame from Draw.
static bool HostedSettled()
{
    if (g_settled)
        return true;
    float r[7] = {};
    const bool button = hostcalls::g.UiButtonRect &&
                        hostcalls::g.UiButtonRect(kUiBtnOptionsPage, &r[0], &r[1], &r[2], &r[3]);
    ui::Item box;
    if (const u32 b = uiclick::FindVisible("big box"))
        if (ui::ControlRect(b, box))
            r[4] = box.x, r[5] = box.y, r[6] = box.depth;
    const ULONGLONG now = flclock::WallMs64();
    if (!button || memcmp(r, g_settleRect, sizeof(r)) != 0)
    {
        memcpy(g_settleRect, r, sizeof(r));
        g_settleChangedTick = now;
    }
    if (now - g_settleChangedTick >= kSettleMs || now - g_settleOpenTick >= kSettleCapMs)
    {
        g_settled = true;
        Log("options page: the screen settled after %u ms", static_cast<unsigned>(now - g_settleOpenTick));
    }
    return g_settled;
}

// ------------------------------------------------------------------ layout
static bool InGame() { return fl::PlayerIObj() != nullptr || fl::PlayerBase() != 0; }

// The player's text_size as the page draws it: the same clamp as HUD 2's (80..150 %). hud_size's Large is in it already (hudsize::Apply).
static int TextPercent() { return std::clamp(uiopt::Get().textSize, 80, 150); }

// The page's own text follows HUD size, so the page previews that row; Small's base keeps the handheld's floor (hudsize::BaseK).
static float PageScale() { return TextPercent() / 100.0f * hudsize::g_baseK; }

// The chips along a plate's foot, equal widths; a chip's word follows its button, the keyboard's key beside it.
static void FootChips(const Layout& l, float bottom, std::initializer_list<Chip> items)
{
    const float H = l.sh, h = 0.048f * H * l.k, gap = 0.014f * H, x0 = l.left + 0.020f * H;
    const float w = (l.right - l.left - 0.040f * H - gap * (items.size() - 1)) / items.size();
    float x = x0;
    for (Chip c : items)
    {
        c.x = x, c.y = bottom - h - 0.012f * H, c.w = w, c.h = h;
        g_chips.push_back(c);
        x += w + gap;
    }
}

static Chip MakeChip(const wchar_t* word, glyphs::Id pad, const wchar_t* key, ChipAct act, const char* help)
{
    Chip c;
    c.word = word, c.pad = pad, c.key = key, c.act = act, c.help = help;
    return c;
}

// Tab widths by their words: room for the longest at Large with no measuring pass, since the layout runs before the fonts.
static void LayTabs(Layout& l)
{
    int chars = 0;
    for (const uimeta::Tab& t : uimeta::kTabs)
        chars += static_cast<int>(strlen(t.label)) + 2;
    const float gap = 0.012f * l.sh, room = l.tabsRight - l.tabsLeft - gap * (uimeta::kTabCount - 1);
    float x = l.tabsLeft;
    for (int t = 0; t < uimeta::kTabCount; ++t)
    {
        l.tabW[t] = room * (strlen(uimeta::kTabs[t].label) + 2) / chars;
        l.tabX[t] = x;
        x += l.tabW[t] + gap;
    }
}

// The screen's numbers (docs\UI_OPTIONS.md 8 and tools\uimock\options.py): the plate, a tab strip, rows, the description band, the chips. Rows, tabs and chips grow with the
// text, the widths stay the plate's: a word that no longer fits takes the fit rule, and rows that no longer fit scroll.
// The Options window's frame as it is drawn, pixels (x0 y0 x1 y1): the skin's measured plate on the game's own box (OptionsBox in game, big box from the
// main menu), the same rectangle RenderUnder fills. False while the box is not up.
static bool HostedPlate(float out[4])
{
    const char* anchor = uiclick::FindVisible("OptionsBox") ? "OptionsBox" : "big box"; // in game / the main menu
    const u32 box = uiclick::FindVisible(anchor);
    float off[4];
    ui::Item it;
    int w = 0, h = 0;
    if (!box || !winplates::PlateOffsets("options", anchor, off) || !ui::ControlRect(box, it) || !render::ScreenSize(w, h) || h < 100)
        return false;
    const float H = static_cast<float>(h), s = ui::InterfaceScale(H); // (the skin's plate in the game's interface lengths, as winplates WindowPlates places it)
    out[0] = it.x + off[0] * s * H, out[1] = it.y + off[1] * s * H, out[2] = it.x + off[2] * s * H, out[3] = it.y + off[3] * s * H;
    return true;
}

static Layout ComputeLayout()
{
    Layout l;
    int sw = 0, sh = 0;
    if (!render::ScreenSize(sw, sh) || sw <= 0 || sh <= 0)
    {
        sw = fl::ScreenWidth();
        sh = fl::ScreenHeight();
    }
    l.sw = static_cast<float>(sw), l.sh = static_cast<float>(sh);
    l.cx = l.sw * 0.5f;
    const float H = l.sh, k = PageScale();
    l.k = k;
    float stripTop = 0;
    if (g_card)
    {
        // over the main menu, one plate, its title and lead above the sample
        const float halfW = std::min(0.55f * H, l.sw * 0.49f);
        l.left = l.cx - halfW, l.right = l.cx + halfW;
        // the flash warning (OW 1074): two lines of the description's text under the rows; the plate grows by them (to the
        // page's own foot at most), so the rows keep the room they had
        l.noteH = 0.030f * H * k * 1.28f * 2 + 0.012f * H;
        l.panelTop = 0.12f * H, l.panelBottom = std::min(0.83f * H + l.noteH, 0.972f * H);
        l.titleX = l.cx, l.titleY = l.panelTop + 0.036f * H * k;
        stripTop = l.panelTop + 0.104f * H * k;
    }
    else if (g_hostMode == Host::Options)
    {
        // the game's panel: 0.825 H wide, 0.125..0.965 H, its left edge 0.215 H left of the screen's centre at 16:10 and 16:9 (measured frames, tools\uimock\options.py).
        // No title: the lit FLVIBED button in the game's column names the page. In game the panel stands a little lower.
        const float ig = InGame() ? 0.012f : 0.0f;
        l.left = l.cx - 0.215f * H;
        l.right = std::min(l.cx + 0.610f * H, l.sw - 0.01f * H);
        l.panelTop = (0.125f + ig) * H;
        l.panelBottom = 0.965f * H;
        // ... but the page stands in the window's frame as it is drawn (Shockwave via the maintainer, 7 Nov 2026: "In-game FLvibed menu clips pretty roughly" -
        // the tabs on the frame's top edge, the chips under its foot, the rows on its left line: the measured panel is 0.825 H wide and 0.125..0.965 H,
        // the frame drawn round it - the skin's plate, the one RenderUnder fills - 0.77 H and 0.150..0.920 H in game). The plate read live, as RenderUnder does
        float plate[4];
        if (HostedPlate(plate))
            l.left = plate[0], l.panelTop = plate[1], l.right = plate[2], l.panelBottom = plate[3];
        stripTop = l.panelTop + 0.012f * H;
    }
    else
    {
        const float halfW = std::min(0.52f * H, l.sw * 0.49f);
        l.left = l.cx - halfW;
        l.right = l.cx + halfW;
        l.panelTop = 0.028f * H;
        l.panelBottom = 0.972f * H;
        l.titleX = l.cx;
        l.titleY = l.panelTop + 0.036f * H * k;
        stripTop = l.panelTop + 0.074f * H * k;
    }
    l.rowH = (0.046f + 0.035f * std::max(0.0f, k - 1)) * H;
    l.pitch = l.rowH + 0.004f * H;
    l.labelX = l.left + 0.034f * H;
    l.controlRight = l.right - 0.032f * H;
    l.controlLeft = l.controlRight - 0.32f * H;
    // the tab strip, LB and RB beside it
    l.tabH = 0.052f * H * k;
    l.tabsY = stripTop + l.tabH * 0.5f;
    const float gl = 0.040f * H * k;
    l.tabsLeft = l.left + 0.016f * H + gl;
    l.tabsRight = l.right - 0.016f * H - gl;
    // hosted, the window's own close X (PreferencesCloseButton) stands in the frame's top-right corner, on the strip's line: RB and the tabs end left of it,
    // and the first row starts under its foot (at small sizes it reached the head row's box)
    float closeFoot = 0;
    if (g_hostMode == Host::Options && !g_card)
    {
        ui::Item x;
        if (const u32 close = uiclick::FindVisible("PreferencesCloseButton"))
            if (ui::ControlRect(close, x) && x.hh > 0.5f && x.y + x.hh > l.tabsY - l.tabH * 0.5f && x.y - x.hh < l.tabsY + l.tabH * 0.5f)
                l.tabsRight = std::min(l.tabsRight, x.x - x.hw - 0.008f * H - gl), closeFoot = x.y + x.hh + 0.004f * H;
    }
    LayTabs(l);
    // the chips, bottom up
    g_chips.clear();
    if (g_card)
        FootChips(l, l.panelBottom, {MakeChip(L"DEFAULT", glyphs::X, L"D", ChipAct::Default, "These four rows back to their defaults."),
                                     MakeChip(L"CLOSE", glyphs::Menu(glyphs::B), L"ESC", ChipAct::Close, "Keeps what is set here, and goes on.")});
    else
        FootChips(l, l.panelBottom, {MakeChip(L"DEFAULT", glyphs::X, L"D", ChipAct::Default, "This tab back to its defaults, at once. CANCEL takes it back."),
                                     MakeChip(L"CANCEL", glyphs::Y, L"C", ChipAct::Cancel, "What you changed on this tab since you came to it is undone."),
                                     MakeChip(L"CLOSE", glyphs::Menu(glyphs::B), L"ESC", ChipAct::Close, "Closes the page. With changes it asks first whether to keep them.")});
    const float footTop = g_chips[0].y - 0.006f * H;
    // the description: inside the plate, under the rows, in the same place on every tab
    l.descH = 0.030f * H * k * 1.28f * 2 + 0.016f * H;
    l.descTop = footTop - l.descH;
    l.rowsTop = g_card ? stripTop + 0.010f * H : std::max(stripTop + l.tabH + 0.008f * H, closeFoot);
    l.rowsBottom = l.descTop - l.noteH; // (the card's flash warning kept under its rows at every size)
    if (g_card || TabIs("subtitles"))
    {
        // the sample stands under the head, always, and as tall as it needs; the card has no head, so it stands first
        l.previewAfter = g_card ? 0 : 1;
        const float rows = l.rowsBottom - l.rowsTop - (g_card ? 4 : 5) * l.pitch;
        l.previewH = std::clamp(g_previewNeedH, 0.092f * H * k, std::max(0.092f * H * k, rows - 0.008f * H));
        l.previewTop = l.rowsTop + l.previewAfter * l.pitch;
        l.previewGap = l.previewH + 0.008f * H;
    }
    l.visible = std::max(1, static_cast<int>((l.rowsBottom - l.rowsTop - l.previewGap) / l.pitch));
    return l;
}

// Over the page: a dialog's two answers, the layout card's foot. Fills g_chips; the page's own chips do not answer while it stands.
static void ModalChips(Layout& l)
{
    if (g_modal == Modal::None)
        return;
    g_behind = g_chips;
    g_chips.clear();
    const float H = l.sh, k = l.k;
    if (g_modal == Modal::Layout)
    {
        Layout c = l;
        const float halfW = std::min(0.68f * H, l.sw * 0.49f);
        c.left = l.cx - halfW, c.right = l.cx + halfW;
        FootChips(c, 0.975f * H, {MakeChip(L"PREVIOUS LAYOUT", glyphs::LB, L"Q", ChipAct::LayoutPrev, ""), MakeChip(L"NEXT LAYOUT", glyphs::RB, L"E", ChipAct::LayoutNext, ""),
                                  MakeChip(L"CLOSE", glyphs::Menu(glyphs::B), L"ESC", ChipAct::Close, "")});
        return;
    }
    const float w = std::min(1.02f * H, l.sw * 0.96f), hh = (0.300f + 0.2f * std::max(0.0f, k - 1)) * H;
    const float x0 = l.cx - w * 0.5f, y0 = H * 0.5f - hh * 0.5f, bw = w * 0.5f - 0.066f * H, bh = 0.062f * H * k, by = y0 + hh - bh - 0.032f * H;
    const bool reset = g_modal == Modal::ResetEverything, leave = g_modal == Modal::Leave || g_modal == Modal::Picture; // (the same two words)
    Chip act = MakeChip(leave ? L"KEEP" : reset ? L"RESET EVERYTHING" : L"DISABLE IT", glyphs::COUNT, L"", ChipAct::Confirm, "");
    Chip safe = MakeChip(leave ? L"REVERT" : reset ? L"KEEP MY SETTINGS" : L"KEEP IT ON", glyphs::COUNT, L"", ChipAct::Refuse, "");
    act.x = x0 + 0.050f * H, act.y = by, act.w = bw, act.h = bh;
    safe.x = x0 + w - 0.050f * H - bw, safe.y = by, safe.w = bw, safe.h = bh;
    g_chips.push_back(act);
    g_chips.push_back(safe);
}

static void KeepFocusVisible()
{
    const int n = static_cast<int>(g_entries.size());
    if (g_focus < n)
    {
        if (g_focus < g_scroll)
            g_scroll = g_focus;
        if (g_focus >= g_scroll + g_layout.visible)
            g_scroll = g_focus - g_layout.visible + 1;
        // a header directly above the focused row comes along
        if (g_focus - 1 >= 0 && g_entries[g_focus - 1].kind == Entry::Header && g_scroll == g_focus)
            g_scroll = g_focus - 1;
    }
    g_scroll = std::clamp(g_scroll, 0, std::max(0, n - g_layout.visible));
}

// The pointer's scrolling (bar, wheel): the rows move and the focus comes along into view (KeepFocusVisible would pull the
// list back to a focus left outside it): the first visible row when scrolled down past it, the last when up.
static void ScrollBy(int rows)
{
    const int n = static_cast<int>(g_entries.size());
    g_scroll = std::clamp(g_scroll + rows, 0, std::max(0, n - g_layout.visible)), g_anew.on = false;
    const int last = std::min(n, g_scroll + g_layout.visible) - 1;
    // a focus on the top row under a header that just scrolled out would pull the list back (KeepFocusVisible keeps that
    // header in view): the focus moves on to the next row instead
    if (g_focus < n && g_focus == g_scroll && g_focus > 0 && g_entries[g_focus - 1].kind == Entry::Header)
        for (int i = g_focus + 1; i <= last; ++i)
            if (Interactive(i))
            {
                g_focus = i;
                return;
            }
    if (g_focus >= n || (g_focus >= g_scroll && g_focus < g_scroll + g_layout.visible))
        return;
    if (g_focus < g_scroll)
    {
        for (int i = g_scroll; i <= last; ++i)
            if (Interactive(i))
            {
                g_focus = i;
                return;
            }
    }
    else
        for (int i = last; i >= g_scroll; --i)
            if (Interactive(i))
            {
                g_focus = i;
                return;
            }
}

static uikit::RowGeom GeomOf(int visibleIndex)
{
    uikit::RowGeom g;
    g.y = g_layout.rowsTop + visibleIndex * g_layout.pitch + (visibleIndex >= g_layout.previewAfter ? g_layout.previewGap : 0);
    g.h = g_layout.rowH;
    g.labelX = g_layout.labelX;
    g.controlLeft = g_layout.controlLeft;
    g.controlRight = g_layout.controlRight;
    g.sh = g_layout.sh;
    return g;
}

// ------------------------------------------------------------------ actions
// The list loops within its rows: the chips answer to their own buttons, so nobody walks past a page of rows to reach one.
static void MoveFocus(int dir)
{
    const int n = static_cast<int>(g_entries.size());
    int f = g_focus;
    for (int tries = 0; tries < n; ++tries)
    {
        f += dir;
        if (f < 0)
            f = n - 1;
        if (f >= n)
            f = 0;
        if (Interactive(f))
            break;
    }
    g_focus = f;
    g_capturing = false;
    KeepFocusVisible();
}

static void SwitchTab(int tab)
{
    const int n = uimeta::kTabCount;
    g_tabFocus[g_tab] = g_focus;
    g_tab = ((tab % n) + n) % n;
    g_focus = g_tabFocus[g_tab];
    g_scroll = 0;
    g_capturing = false;
    BuildEntries();
    SettleFocus();
}

// On from the open tab, its changes kept (written) or taken back: the tab, or the page's end and the game's button that was clicked.
static void Go(bool keep)
{
    const u32 button = g_leaveButton;
    g_modal = Modal::None;
    g_leaveButton = 0;
    if (!keep)
        RevertTab();
    if (g_leaveTab >= 0)
    {
        SaveChanged(keep);
        SwitchTab(g_leaveTab);
        TakeSnapshot();
        return;
    }
    CloseAs(keep); // hosted: back to the game's page (the host keeps the screen open)
    if (button && !uiclick::Click(button))
        Log("options page: the game's button 0x%08X takes no click", button);
}

// Away from the open tab: at once, or past the question when it has changes.
static void Leave(int tab, u32 button)
{
    g_leaveTab = tab, g_leaveButton = button;
    g_capturing = false;
    if (!optrules::AsksOnLeave(HasChanges(), g_card))
    {
        Go(true);
        return;
    }
    g_modal = Modal::Leave;
    g_modalFocus = 0; // (KEEP, where the game's question puts YES)
    Log("options page: leaving tab %s with changes: asked", uimeta::kTabs[g_tab].label);
}
static void LeavePage(u32 button = 0) { Leave(-1, button); }
static void LeaveForTab(int tab)
{
    const int n = uimeta::kTabCount, to = ((tab % n) + n) % n;
    if (to != g_tab)
        Leave(to, 0);
}

// the layouts the card shows, by pad_preset's numbers: the shipped ones, and each slot that holds one
static std::vector<int> CardLayouts()
{
    std::vector<int> all = {presets::FREELANCER, presets::ACE};
    for (int i = 0; i < bindings::kSlots; ++i)
        if (bindings::InSlot(i).status == bindings::File::Ok)
            all.push_back(presets::CUSTOM + i);
    return all;
}
static void ShowLayout(int step)
{
    const std::vector<int> all = CardLayouts();
    const int n = static_cast<int>(all.size()), at = static_cast<int>(std::find(all.begin(), all.end(), g_layoutShown) - all.begin());
    g_layoutShown = all[static_cast<size_t>(((at + step) % n + n) % n)];
}

static void PressChip(ChipAct act)
{
    switch (act)
    {
    case ChipAct::Default: ResetTab(); break;
    case ChipAct::Cancel:
        RevertTab(); // (and stays, as the game's own)
        RebuildInPlace();
        break;
    case ChipAct::Close:
        if (g_modal == Modal::Layout)
            g_modal = Modal::None;
        else
            LeavePage();
        break;
    case ChipAct::LayoutPrev: ShowLayout(-1); break;
    case ChipAct::LayoutNext: ShowLayout(1); break;
    case ChipAct::Confirm:
    {
        const Modal was = g_modal;
        g_modal = Modal::None;
        if (was == Modal::Picture)
            Live()->KeepPicture(), CloseAs(false);
        else if (was == Modal::Leave)
            Go(true);
        else if (was == Modal::ResetEverything)
            ResetEverything();
        else if (const uimeta::Row* head = uimeta::FindRow("mod_controller"))
            ActHead(*head, false, -1, true);
        break;
    }
    case ChipAct::Refuse:
        if (g_modal == Modal::Picture)
            Live()->Revert(), CloseAs(false);
        else if (g_modal == Modal::Leave)
            Go(false);
        else
            g_modal = Modal::None;
        break;
    }
}

// A head: left / right step its words, A flips it; a stopped one takes nothing.
static void ActOnHead(const Entry& e, int dir)
{
    const uimeta::Row& m = *e.meta;
    const Head state = HeadStateOf(m);
    if (!optrules::Takes(state))
        return;
    const bool now = state == Head::Enabled || state == Head::EnabledAtNextStart; // what the row reads
    if (m.kind == uimeta::Picker) // HUD 2: words, the last is off
    {
        const int n = m.optionCount, i = now ? std::max(0, PickerIndex(e)) : n - 1, next = (i + (dir < 0 ? -1 : 1) + n) % n;
        ActHead(m, next != n - 1, next, false);
        return;
    }
    const bool want = dir == 0 ? !now : dir > 0;
    if (want != now)
        ActHead(m, want, -1, false);
}

// The bindings screen's KEEP: the layout to fly, on the bus and in the file now. Its own question has been answered, so neither CANCEL nor this
// tab's REVERT takes it back. With other changes on the tab the file waits for the tab's end (SaveChanged): they are not kept yet.
static void KeptLayout(int preset)
{
    const SettingsBus* bus = Bus();
    const std::string value = std::to_string(preset);
    if (!bus || !bus->Set("Controller", "pad_preset", value.c_str()))
        return Log("options page: layout %d not set", preset);
    Look(false, true);
    for (Snapshot& s : g_snapshot)
        if (s.section == "Controller" && s.key == "pad_preset")
            s.back = value, s.players = false;
    if (g_layoutKept = HasChanges(); !g_layoutKept)
        Log("options page: save Controller -> %s", bus->Save("Controller") ? "ok" : "not written, owed");
    RebuildInPlace();
}
// Every button of the layout: the bindings screen (modules\hud\src\binds_screen.h); where HUD 2 does not draw, the card that only shows them
static void OpenBindings()
{
    if (huddoor::BindsOpen(atoi(Get("Controller", "pad_preset").c_str()), atoi(Get("Controller", "weapon_groups").c_str()),
                           atof(Get("Controller", "y_swap").c_str()) != 0, atof(Get("Controller", "holds_as_toggles").c_str()) != 0, KeptLayout))
        return;
    g_modal = Modal::Layout;
    g_layoutShown = atoi(Get("Controller", "pad_preset").c_str());
    const std::vector<int> all = CardLayouts();
    if (std::find(all.begin(), all.end(), g_layoutShown) == all.end())
        g_layoutShown = presets::FREELANCER; // (a slot that holds none flies it)
}

// left / right on a row (dir -1 / +1), accept (dir 0)
static void ActOnRow(Entry& e, int dir)
{
    if (e.kind == Entry::Row && e.meta->head)
    {
        ActOnHead(e, dir);
        return;
    }
    if (Dimmed(e))
    {
        // the second signal: nothing to change here, A or Enter goes where it can change
        if (const char* const where = OwnLayoutSays(e) ? "pad_preset" : e.head; dir == 0 && where)
            for (size_t i = 0; i < g_entries.size(); ++i)
                if (g_entries[i].kind == Entry::Row && !strcmp(g_entries[i].meta->key, where))
                {
                    g_focus = static_cast<int>(i);
                    KeepFocusVisible();
                    break;
                }
        return;
    }
    if (ParentOff(e))
        return;
    const uimeta::Row& m = *e.meta;
    switch (m.kind)
    {
    case uimeta::Toggle:
    {
        const bool on = atof(Get(e.section, e.key).c_str()) != 0;
        const bool want = dir == 0 ? !on : dir > 0;
        if (want != on)
            Set(e.section, e.key, want ? "1" : "0");
        break;
    }
    case uimeta::Picker:
    {
        if (dir == 0 && !strcmp(m.key, "pad_preset")) // A shows every button of the layout
        {
            OpenBindings();
            break;
        }
        const int i = PickerIndex(e);
        int next = i < 0 ? 0 : i + (dir == 0 ? 1 : dir);
        // hud_size: a preset this screen draws as another is passed over (Automatic and Normal never are: the walk ends)
        if (IsHudSize(e))
            for (int k = 0, n = m.optionCount; k < n && SizeOnScreen(((next % n) + n) % n) != ((next % n) + n) % n; ++k)
                next += dir < 0 ? -1 : 1;
        SetPickerIndex(e, next);
        break;
    }
    case uimeta::Slider:
        if (dir != 0)
            SetSliderValue(e, SliderValue(e) + dir * (m.step > 0 ? m.step : 1.0f));
        break;
    case uimeta::Key:
        if (dir == 0)
            g_capturing = !g_capturing;
        break;
    case uimeta::Button:
        if (dir == 0)
        {
            if (strcmp(m.key, "reset_all") == 0)
            {
                g_modal = Modal::ResetEverything;
                g_modalFocus = 1;
            }
            else if (strcmp(m.key, "other_changed") == 0)
                ResetOthers();
            else if (strcmp(m.key, kPartsKey) == 0)
            {
                hudparts::Mask parts = PartsNow();
                parts.off ^= hudparts::Bit("keys");
                Set(e.section, e.key, hudparts::Write(parts));
            }
            else if (strcmp(m.key, "about") == 0)
                Toast("FLvibed " FLV_VERSION " (built " __DATE__ "). Freelancer (c) Microsoft; subtitle data GPL-3.0; credits in the README. "
                      "Settings: FLController.ini, FLSubtitles.ini and FLvibed.ini in the EXE folder.");
            else if (strcmp(m.key, "edit_bindings") == 0)
                OpenBindings();
        }
        break;
    }
}

static void CaptureKey(int vk)
{
    if (g_focus >= static_cast<int>(g_entries.size()))
        return;
    Entry& e = g_entries[g_focus];
    const std::string name = uikit::KeyName(vk);
    if (name.empty())
    {
        Toast("That key has no name here; try a letter, a function key or Insert / Delete / Home / End");
        return;
    }
    Set(e.section, e.key, name);
    g_capturing = false;
}

// ------------------------------------------------------------------ the pointer
// What is under the pointer: an entry index, -2 - chip, -10 - tab, -20 .. -24 the scroll bar.
static int HitChip(float px, float py)
{
    for (size_t i = 0; i < g_chips.size(); ++i)
    {
        const Chip& c = g_chips[i];
        if (px >= c.x && px <= c.x + c.w && py >= c.y && py <= c.y + c.h)
            return -2 - static_cast<int>(i);
    }
    return -1;
}

// The visible row at a height, the sample's gap left out; -1 none.
static int RowAt(float py)
{
    const Layout& l = g_layout;
    float rel = py - l.rowsTop;
    if (rel < 0)
        return -1;
    const float gapAt = l.previewAfter * l.pitch;
    if (rel >= gapAt)
    {
        if (rel < gapAt + l.previewGap)
            return -1;
        rel -= l.previewGap;
    }
    const int vi = static_cast<int>(rel / l.pitch);
    return vi < l.visible ? vi : -1;
}

static int HitTest(float px, float py)
{
    const Layout& l = g_layout;
    const int n = static_cast<int>(g_entries.size());
    if (g_modal != Modal::None) // only what stands over the page answers
        return HitChip(px, py);
    if (g_sb.on && std::fabs(px - g_sb.x) <= g_sb.a * 1.3f) // the scroll bar (before the rows: it may overlap them)
    {
        if (std::fabs(py - g_sb.upY) <= g_sb.a * 1.3f)
            return -20;
        if (std::fabs(py - g_sb.downY) <= g_sb.a * 1.3f)
            return -21;
        if (py >= g_sb.trackTop && py <= g_sb.trackTop + g_sb.trackH)
            return py < g_sb.thumbY ? -22 : py > g_sb.thumbY + g_sb.thumbH ? -23 : -24;
    }
    if (px >= l.left && px <= l.right && py >= l.rowsTop && py < l.rowsBottom)
    {
        const int vi = RowAt(py), i = vi < 0 ? -1 : g_scroll + vi;
        return i >= 0 && i < n && Interactive(i) ? i : -1;
    }
    const int chip = HitChip(px, py);
    if (chip != -1)
        return chip;
    if (!g_card && std::fabs(py - l.tabsY) <= l.tabH * 0.5f)
        for (int t = 0; t < uimeta::kTabCount; ++t)
            if (px >= l.tabX[t] && px <= l.tabX[t] + l.tabW[t])
                return -10 - t;
    return -1;
}

static void ClickRow(Entry& e, int visibleIndex, float px, bool firstClick)
{
    if ((e.kind == Entry::Row && e.meta->head) || Dimmed(e)) // a head flips, a dimmed row goes to its head
    {
        if (firstClick)
            ActOnRow(e, 0);
        return;
    }
    if (ParentOff(e))
        return;
    const uikit::RowGeom g = GeomOf(visibleIndex);
    switch (e.meta->kind)
    {
    case uimeta::Slider:
    {
        const uikit::SliderHit a = uikit::SliderArea(g);
        if (px >= a.x - g.sh * 0.02f && px <= a.x + a.w + g.sh * 0.02f)
        {
            const float t = std::clamp((px - a.x) / a.w, 0.0f, 1.0f);
            SetSliderValue(e, e.meta->min + t * (SliderMax(e) - e.meta->min));
            g_dragging = true;
        }
        break;
    }
    case uimeta::Picker:
        if (firstClick)
        {
            const uikit::PickerHit a = uikit::PickerArea(g);
            if (px >= a.x && px <= a.x + a.w)
                ActOnRow(e, px < a.x + (a.w - a.cell) * 0.5f ? -1 : 1);
            else
                ActOnRow(e, !strcmp(e.meta->key, "pad_preset") ? 0 : 1); // (the mouse's way to the layout card: the row's label)
        }
        break;
    default:
        if (firstClick)
            ActOnRow(e, 0);
        break;
    }
}

// ------------------------------------------------------------------ per frame
// What stands over the page keeps the keys and the pad: a dialog's two answers, the safe one focused and B or Esc its way out; the layout card's chips.
static void ModalInput(const uikit::UiInput& in)
{
    if (g_modal == Modal::Layout)
    {
        if (in.tabPrev || in.left)
            ShowLayout(-1);
        if (in.tabNext || in.right)
            ShowLayout(1);
        if (in.back || in.accept)
            g_modal = Modal::None;
        return;
    }
    if (in.left)
        g_modalFocus = 0;
    if (in.right)
        g_modalFocus = 1;
    if (g_modal == Modal::Leave)
    {
        const optrules::LeaveAnswer a = optrules::AnswerOf(in.back, in.accept, g_modalFocus);
        if (a != optrules::LeaveAnswer::None)
            Go(a == optrules::LeaveAnswer::Keep);
        return;
    }
    if (in.back)
        PressChip(ChipAct::Refuse);
    else if (in.accept)
        PressChip(g_modalFocus == 0 ? ChipAct::Confirm : ChipAct::Refuse);
}

static void HandleInput(const uikit::UiInput& in, float dt)
{
    const int n = static_cast<int>(g_entries.size());
    // the pad / keyboard
    if (in.anyPad || in.anyKey)
        g_padDrove = true;
    if (g_capturing && in.capturedVk)
    {
        CaptureKey(in.capturedVk);
        return;
    }
    const uikit::Input::PadExtra pad = g_input.Extra();
    const bool wasModal = g_modal != Modal::None;
    if (wasModal)
        ModalInput(in);
    else if (in.back)
    {
        if (g_capturing)
            g_capturing = false;
        else
            LeavePage();
        return;
    }
    else if (!g_capturing && (in.defaultKey || pad.x))
        PressChip(ChipAct::Default);
    else if (!g_capturing && (in.cancelKey || pad.y) && !g_card)
    {
        PressChip(ChipAct::Cancel);
        return;
    }
    else
    {
        if (!g_card && in.tabPrev)
            LeaveForTab(g_tab - 1);
        else if (!g_card && in.tabNext)
            LeaveForTab(g_tab + 1);
        if (g_modal != Modal::None) // (asked: the same frame's other keys are not the page's any more)
            return;
        if (in.up || in.down || in.pageUp || in.pageDown)
            g_anew.on = false;
        if (in.up)
            MoveFocus(-1);
        if (in.down)
            MoveFocus(+1);
        if (in.pageUp)
        {
            g_focus = std::max(0, g_focus - g_layout.visible);
            SettleFocus();
            KeepFocusVisible();
        }
        if (in.pageDown)
        {
            g_focus = std::min(n - 1, g_focus + g_layout.visible);
            while (g_focus > 0 && !Interactive(g_focus))
                --g_focus;
            KeepFocusVisible();
        }
        if (g_focus < static_cast<int>(g_entries.size()))
        {
            if (in.left)
                ActOnRow(g_entries[g_focus], -1);
            if (in.right)
                ActOnRow(g_entries[g_focus], +1);
            if (in.accept)
                ActOnRow(g_entries[g_focus], 0);
        }
    }
    if (!g_open)
        return;
    // the pointer: hover = focus once it moved since the pad drove; a click acts
    const bool moved = in.pointer && (in.px != g_lastPx || in.py != g_lastPy);
    if (moved)
        g_lastPx = in.px, g_lastPy = in.py, g_padDrove = false, g_anew.on = false;
    g_hover = -1;
    if (in.pointer && !g_padDrove)
    {
        const int hit = HitTest(in.px, in.py);
        g_hover = hit;
        if (g_modal != Modal::None)
        {
            if (hit <= -2 && (g_modal != Modal::Layout) && moved)
                g_modalFocus = -2 - hit;
            if (in.click && hit <= -2 && -2 - hit < static_cast<int>(g_chips.size()))
                PressChip(g_chips[-2 - hit].act);
            return;
        }
        if (hit >= 0 && moved && !g_dragging && !g_sbDrag)
        {
            g_focus = hit;
            if (!g_capturing)
                KeepFocusVisible();
        }
        if (g_dragging && in.held && g_focus < n)
            ClickRow(g_entries[g_focus], g_focus - g_scroll, in.px, false);
        if (!in.held)
            g_dragging = false, g_sbDrag = false, g_sbHeld = 0;
        // the scroll bar: the thumb follows the pointer while dragged; a held arrow / track part repeats its step
        const int range = std::max(0, n - g_layout.visible);
        if (g_sbDrag && in.held && g_sb.on && range > 0 && g_sb.trackH > g_sb.thumbH)
        {
            const float t = std::clamp((in.py - g_sbGrab - g_sb.trackTop) / (g_sb.trackH - g_sb.thumbH), 0.0f, 1.0f);
            ScrollBy(static_cast<int>(std::lround(t * range)) - g_scroll);
        }
        auto step = [&](int part) { ScrollBy(part == -20 ? -1 : part == -21 ? 1 : part == -22 ? -g_layout.visible : g_layout.visible); };
        if (g_sbHeld && in.held && hit == g_sbHeld && (g_sbRepeat -= dt) <= 0)
            step(g_sbHeld), g_sbRepeat = 0.06f;
        if (in.click && hit <= -20 && hit >= -24)
        {
            if (hit == -24)
                g_sbDrag = true, g_sbGrab = in.py - g_sb.thumbY;
            else
                step(hit), g_sbHeld = hit, g_sbRepeat = 0.35f;
        }
        else if (in.click)
        {
            if (hit >= 0)
            {
                const bool takes = g_anew.OnlyTakes(hit, g_focus);
                g_focus = hit;
                if (!takes)
                    ClickRow(g_entries[hit], hit - g_scroll, in.px, true);
            }
            else if (hit <= -10)
                LeaveForTab(-10 - hit);
            else if (hit <= -2)
                PressChip(g_chips[-2 - hit].act);
            else if (g_capturing)
                g_capturing = false;
            else if (const u32 button = GameButtonAt(in.px, in.py))
                LeavePage(button);
        }
    }
}

// The settings reset's word has been read: not said again at the next start
static void StampTold()
{
    g_toldOwed = false;
    if (std::string why; !settings_reset::StampTold(DllDir().c_str(), why))
        Log("settings: %s; the reset's word is said at the next start too", why.c_str());
    else
        Log("settings: the reset's word was read: not said again");
}

void Update(double dtd)
{
    const float dt = std::clamp(static_cast<float>(dtd), 0.0f, 0.25f);
    // the host's page switch: the Options screen on FLvibed's page opens the hosted page, leaving it closes it
    const int state = hostcalls::g.OptionsPageState ? hostcalls::g.OptionsPageState() : 0;
    if (state == 2 && !g_open)
        OpenAs(Host::Options);
    else if (state != 2 && g_open && g_hostMode == Host::Options)
        CloseAs(true); // (the game left by itself: nobody can be asked any more, so it keeps)
    HoldGameButtons();
    // the page button while the Options screen is open: lit (the selected page's yellow) on our page. Only where the game's own window is seen:
    // HUD 2's options have these pages among their tabs (OW 2368)
    if (state != 0 && hostcalls::g.SetUiButton)
        hostcalls::g.SetUiButton(kUiBtnOptionsPage, !kit::Opened(), state == 2, true, false);
    // the first-start card: once, at the first main menu after the startup movies (settings_reset.h CardShowsFor, the one rule); stamped as it
    // stands (options_kit.h CardTaken), so a crash or a quit never shows it twice
    if (!g_cardChecked && !g_open && session::MainMenuVisible())
    {
        g_cardChecked = true;
        const std::string dir = DllDir().c_str();
        // a settings reset of this release (settings_reset.h Run): where the old files are, once; stamped once it has stood
        // kToldRead seconds over the menu (below), so a player who leaves the menu at once reads it at the next start
        const std::string told = settings_reset::ToldWords(dir.c_str()), trouble = bindings::SlotTrouble(SlotFlown());
        g_toldOwed = !told.empty();
        if (g_startSays = told + (told.empty() || trouble.empty() ? "" : " ") + trouble; !g_startSays.empty())
            g_startSaysTime = told.empty() ? 12.0f : 25.0f, Log("options page: said at the main menu: %s", g_startSays.c_str());
        g_cardDue = g_cardStamps = settings_reset::CardShowsFor(settings_reset::CardStamp(dir.c_str()));
    }
    // HUD 2's main menu takes it (options_kit.h CardTaken). Where HUD 2 draws no menu - the classic HUD, or it could not in kCardWaitS -
    // this page's own card says it: the flash warning is never lost
    if (g_cardDue && !g_open && !kit::Opened() && session::MainMenuVisible())
        if (g_cardWaited += dt; !huddoor::FlightHud() || g_cardWaited > kCardWaitS)
        {
            kit::CardTaken();
            g_card = true;
            OpenAs(Host::Standalone);
        }
    // what waits for a menu of HUD 2's to say it is this page's where that draws none: on the classic HUD, or not in kCardWaitS
    const auto here = [&](float& waited) {
        waited = huddoor::PageOn() ? 0 : waited + dt;
        return !huddoor::FlightHud() || waited > kCardWaitS;
    };
    // whether a new picture is right, and that one went back: HUD 2's main menu asks and says it (h2_menus_columns.cpp MainSays), else
    // this page. The time to answer runs in the host
    if (const choices::Live* const c = Live(); c && !g_open && !kit::Opened() && session::MainMenuVisible())
    {
        const choices::Word word = choices::NextWord(c->NewPicture(), c->Notice(), false, false);
        if (word == choices::Word::Picture && here(g_pictureWaited))
        {
            g_picture = Widen(c->NewPicture());
            c->PictureAsked();
            OpenAs(Host::Standalone);
            g_modal = Modal::Picture, g_modalFocus = 1;
        }
        else if (word == choices::Word::Notice && !huddoor::FlightHud() && g_startSaysTime <= 0)
            g_startSays = c->Notice(), g_startSaysTime = 12, c->NoticeSeen();
    }
    if (g_open && g_modal == Modal::Picture && Live()->PictureLeft() <= 0)
        CloseAs(false);
    g_startSaysHere = false;
    if (kit::StartSays()) // (gone with the menu)
    {
        const bool shown = session::MainMenuVisible();
        g_startSaysHere = shown && here(g_startSaysWaited);
        g_startSaysTime = !shown ? 0 : g_startSaysHere ? g_startSaysTime - dt : g_startSaysTime;
        if (g_toldOwed && g_startSaysHere && (g_toldStood += dt) >= kToldRead)
            StampTold();
    }
    if (!g_open)
    {
        const bool boxReads = coreframe::g_frame - hostcalls::g_wheelReadAt <= 1; // (a long question's, over a flight too: it read last frame)
        if (hostcalls::g.RealMouseWheel && !boxReads && !navview::Movable() && !huddoor::PageOn()) // (the nav map's wheel is the map's, a page's or a menu's of HUD 2 its own)
            hostcalls::g.RealMouseWheel(); // drained while closed: no old notches on the next open
        g_sb.on = false, g_sbDrag = false, g_sbHeld = 0;
        return;
    }
    if (g_toastTime > 0)
        g_toastTime -= dt;
    // a bus change from elsewhere: the entries' availability may change (show_advanced). The debug channel's `set` /
    // `ap set` and `config reload` write the registry without the bus, so the generation stays: Show all settings
    // changed that way is caught by its own value (options_rules.h Rebuild)
    const SettingsBus* bus = Bus();
    const u32 gen = bus ? bus->Generation() : 0;
    if (optrules::Rebuild(gen, g_busGeneration, [] { return ShowAdvanced(); }, g_lastAdvanced))
    {
        g_busGeneration = gen;
        const bool wasAdvanced = g_lastAdvanced;
        RebuildInPlace();
        // its rows land on every tab, and few on MORE where the switch is: say so
        if (g_lastAdvanced != wasAdvanced)
            Toast(g_lastAdvanced ? "All settings shown: more rows on every tab." : "Only the main settings shown.");
    }
    if (g_looksDue)
    {
        std::vector<huddoor::Look> looks;
        huddoor::Looks(looks);
        if (!looks.empty())
            RebuildInPlace();
    }
    g_layout = ComputeLayout();
    ModalChips(g_layout);
    KeepFocusVisible();
    if (huddoor::BindsStand()) // (the bindings screen: the pad, the keys, the mouse and the wheel are its own)
    {
        g_bindsStood = true, g_capturing = false;
        views::NoteFrame(true);
        return;
    }
    uikit::UiInput in = g_input.Poll(dt, g_capturing);
    if (g_bindsStood) // (the press that closed it is not this page's)
        g_bindsStood = false, g_input.Reset(), in = {};
    uikit::Input::TakeTest(in);
    HandleInput(in, dt);
    // the mouse wheel: 3 rows a notch (+ = up), the list's own as in the game's lists
    const int wheel = hostcalls::g.RealMouseWheel ? hostcalls::g.RealMouseWheel() : 0;
    if (wheel && g_open && !g_capturing)
        ScrollBy(-wheel * 3);
    // the prompt pills (FIX2: every menu shows at least A and B; this page owns the pad while open, so padmenus' Options
    // prompts do not run here): a key row waiting for its key offers only B CANCEL
    if (g_open)
    {
        // the game's arrow follows the pad cursor rule here too (padbases decides; the pad's menu code does not run
        // while this page owns the pad - the arrow stood over the page's tabs; keyboard and mouse get it back there)
        views::NoteFrame(true);
        using prompts::Prompt;
        if (g_capturing)
        {
            static const Prompt p[] = {{glyphs::B, L"CANCEL"}};
            views::SetPrompts("options.flvibed.key", p, 1, true, 10);
        }
        // (else nothing: the chips carry the page's buttons)
    }
}

// ------------------------------------------------------------------ the subtitles preview (settings.md 1.6)
// A sample line drawn from the SAME settings the subtitles module reads (size words -> fraction of H, the faces, the
// text colour, the shadow, the background style / opacity, the speaker-name mode, the speaker colours), through the
// shared core\game\uidraw / gamefont code - the display's own drawing lives in the subtitles DLL, so this is a
// replica built from display.cpp's rules (kSizes, the Arial leading, the name font 1.2x bold, the paddings).
static render::Font g_pvText, g_pvName;
static int g_pvPx = 0, g_pvFace = -1;
static u32 g_juni = 0; // Juni's colour from EXE\FLSubtitles\speaker_colors.tsv (0 = not read)
static std::vector<std::wstring> Wrap(const render::Font& font, const std::wstring& s, float maxW, int maxLines);

static void FreePreview()
{
    render::FreeFont(g_pvText);
    render::FreeFont(g_pvName);
    g_pvPx = 0;
}

static u32 SampleSpeakerColor()
{
    if (g_juni)
        return g_juni;
    g_juni = 0xFF8DDB85; // the ally green until the table says otherwise
    std::ifstream in(std::string(DllDir().c_str()) + "FLSubtitles\\speaker_colors.tsv");
    std::string l;
    while (std::getline(in, l))
    {
        if (l.rfind("Juni\t", 0) != 0)
            continue;
        std::vector<std::string> f;
        std::stringstream ss(l);
        std::string t;
        while (std::getline(ss, t, '\t'))
            f.push_back(t);
        if (f.size() > 4)
            g_juni = 0xFF000000 | static_cast<u32>(strtoul(f[4].c_str(), nullptr, 16));
        break;
    }
    return g_juni;
}

static void DrawPreview(const uikit::Fonts& f)
{
    const Layout& l = g_layout;
    if (l.previewH <= 0)
        return;
    const float sh = l.sh;
    // the band: a dark space-like backing
    render::Box(l.left + sh * 0.02f, l.previewTop, l.right - l.left - sh * 0.04f, l.previewH, 0xC0050812);
    uidraw::Frame(l.left + sh * 0.02f, l.previewTop, l.right - l.left - sh * 0.04f, l.previewH,
                  std::max(1.0f, sh * 0.001f), uidraw::Fade(uidraw::kFrame, 0.5f));
    if (!SubtitlesHead() || !optrules::RowsLive(HeadStateOf(*SubtitlesHead())))
    {
        render::SetFont(f.body);
        const std::wstring off = L"No subtitles";
        render::Text((l.left + l.right - render::TextWidth(f.body, off)) * 0.5f, l.previewTop + (l.previewH - f.body.lineHeight) * 0.5f, off, uidraw::kDisabled);
        g_previewNeedH = 0;
        return;
    }
    static const float kSizes[] = {0.030f, 0.036f, 0.044f, 0.054f, 0.072f};
    const int size = std::clamp(atoi(Get("Subtitles", "size").c_str()), 0, 4);
    // the subtitles' font setting: 0 the game's (Arial Unicode MS text), 1 Segoe UI, 2 HUD 2's (Agency FB text, 1.2x as
    // the names); 0 and 2 need the game's fonts, else Segoe UI (modules\subtitles\src\impl\display.cpp BuildFonts)
    const int fontSet = atoi(Get("Subtitles", "font").c_str());
    const int face = (fontSet == 0 || fontSet == 2) && gamefont::Load() ? fontSet : 1;
    const int px = std::max(8, static_cast<int>(sh * kSizes[size] + 0.5f));
    if (px != g_pvPx || face != g_pvFace || !g_pvText.texture)
    {
        std::wstring chars;
        for (wchar_t c = 32; c < 127; ++c)
            chars += c;
        const bool text = face == 0   ? render::BuildFont(g_pvText, L"Arial Unicode MS", px, 400, chars)
                          : face == 2 ? render::BuildFont(g_pvText, L"Agency FB", static_cast<int>(px * 1.2f + 0.5f), 400, chars)
                                      : render::BuildFont(g_pvText, L"Segoe UI", px, 600, chars);
        if (!text && !render::BuildFont(g_pvText, L"Segoe UI", px, 600, chars))
            return;
        if (!(face != 1 && render::BuildFont(g_pvName, L"Agency FB", static_cast<int>(px * 1.2f + 0.5f), 700, chars)) &&
            !render::BuildFont(g_pvName, L"Segoe UI", px, 700, chars))
            render::FreeFont(g_pvName);
        g_pvPx = px;
        g_pvFace = face;
    }
    const render::Font& nameFont = g_pvName.texture ? g_pvName : g_pvText;
    const bool arial = g_pvText.face == L"Arial Unicode MS";
    const float lineH = g_pvText.lineHeight * (arial ? 0.98f : 1.10f);
    const float padX = px * 0.35f, padY = (lineH - g_pvText.lineHeight) * 0.5f;
    const float nameH = nameFont.lineHeight * 1.02f;
    const int nameMode = std::clamp(atoi(Get("Subtitles", "speaker_names").c_str()), 0, 2);
    const bool colors = atof(Get("Subtitles", "speaker_colors").c_str()) != 0;
    const bool shadow = atof(Get("Subtitles", "shadow").c_str()) != 0;
    const int opacity = std::clamp(atoi(Get("Subtitles", "background_opacity").c_str()), 0, 100);
    const int style = atoi(Get("Subtitles", "background_style").c_str());
    const u32 textArgb = atoi(Get("Subtitles", "text_color").c_str()) == 1 ? 0xFFFFF04A : 0xFFFFFFFF;
    const u32 nameArgb = colors ? SampleSpeakerColor() : 0xFF8DDB85;
    const float shadowOff = std::max(1.0f, px / 16.0f);
    const std::wstring name = L"Juni";
    // the sample sentence wrapped as the module wraps (at most 42 characters a row: display.cpp kMaxChars), and to the
    // band's width when that is narrower (the module's rows may run wider on the full screen)
    const int avg = render::TextWidth(g_pvText, L"abcdefghijklmnopqrstuvwxyz ") / 27;
    const float bandW = l.right - l.left - sh * 0.04f;
    const float maxW = std::min(bandW - 2 * padX - sh * 0.04f, static_cast<float>(avg * 42));
    const std::wstring sample = L"Trent, this is Juni. Meet me at the bar.";
    const std::vector<std::wstring> rows = Wrap(g_pvText, nameMode == 1 ? name + L": " + sample : sample, maxW, 4);
    // the block: the name row (own row), then the text rows; inline: the name leads the first row
    std::vector<std::pair<std::wstring, bool>> lines; // text, isName
    if (nameMode == 0)
        lines.push_back({name, true});
    for (const std::wstring& r : rows)
        lines.push_back({r, false});
    float wmax = 0, h = 0;
    for (const auto& ln : lines)
    {
        const render::Font& fnt = ln.second ? nameFont : g_pvText;
        wmax = std::max(wmax, static_cast<float>(render::TextWidth(fnt, ln.first)));
        h += ln.second ? nameH : lineH;
    }
    g_previewNeedH = h + 2 * padY + sh * 0.016f; // the next layout sizes the band to it (its margins)
    // centred on the band (the hosted panel sits right of the screen's centre)
    const float cx = (l.left + l.right) * 0.5f, y0 = l.previewTop + (l.previewH - h) * 0.5f;
    const float bx = cx - wmax * 0.5f - padX, by = y0 - padY, bw = wmax + 2 * padX, bh = h + 2 * padY;
    if (opacity > 0)
    {
        if (style == 1)
            uidraw::HudPanel(bx, by, bw, bh, opacity / 100.0f, sh, flclock::WallMs64() / 1000.0);
        else
            uidraw::SoftPanel(bx, by, bw, bh, opacity / 100.0f, std::max(2.0f, px * 0.12f));
    }
    float y = y0;
    for (const auto& ln : lines)
    {
        const render::Font& fnt = ln.second ? nameFont : g_pvText;
        render::SetFont(fnt);
        const float w = static_cast<float>(render::TextWidth(fnt, ln.first));
        const float x = cx - w * 0.5f;
        if (ln.second)
            uidraw::TextShadow(x, y, ln.first, nameArgb, shadow ? shadowOff : 0);
        else if (nameMode == 1 && ln.first.rfind(name + L": ", 0) == 0)
        {
            // inline: the name coloured, the text in the text colour
            const std::wstring head = name + L": ";
            const float hw = static_cast<float>(render::TextWidth(fnt, head));
            uidraw::TextShadow(x, y, head, nameArgb, shadow ? shadowOff : 0);
            uidraw::TextShadow(x + hw, y, ln.first.substr(head.size()), textArgb, shadow ? shadowOff : 0);
        }
        else
            uidraw::TextShadow(x, y, ln.first, textArgb, shadow ? shadowOff : 0);
        y += ln.second ? nameH : lineH;
    }
}

// ------------------------------------------------------------------ the page button's caption
// The FLVIBED caption of the Options screen's page button, drawn over the button's rectangle (HostApi v18 UiButtonRect)
// whenever the screen is open: the HOST created the button like the game's but could not make a native caption draw
// (uibtn.cpp kNativeOptionsCaption). The sibling captions' style, measured on options_general-003103.png
// at 4K: Agency FB Regular with the caps 56 px tall ("GENERAL" 188 px wide, "MAIN MENU" 239) = 72 px em, 0.0333 H;
// centred on the button; the normal light blue (uidraw::kText), the selected page's yellow while FLvibed's page shows
// (OptionsPageState 2); the game's dark shadow down-right.
static render::Font g_capFont;

static void FreeCaption() { render::FreeFont(g_capFont); }

static void DrawCaption()
{
    if (!hostcalls::g.UiButtonRect || !hostcalls::g.OptionsPageState || !hostcalls::g.GetD3DDevice)
        return;
    const int state = hostcalls::g.OptionsPageState();
    if (state == 0)
        return;
    float cx = 0, cy = 0, hw = 0, hh = 0;
    if (!hostcalls::g.UiButtonRect(kUiBtnOptionsPage, &cx, &cy, &hw, &hh) || hh <= 1)
        return;
    if (!winplates::Enabled(uiclick::FindVisible("FLvibedOptionsButton"))) // (a HUD 2 page stands in the screen's place and the
        return;                                                           // button is out of sight: modules\hud\src\pages\sight.h)
    void* device = hostcalls::g.GetD3DDevice();
    if (!device)
        return;
    render::SetDevice(device); // (in menus nothing else sets it: ScreenSize needs it)
    int sw = 0, sh = 0;
    if (!render::ScreenSize(sw, sh) || sh < 100)
        return;
    // (+1.5 px: the game's captions come out 56 px tall at 2160 and 20 px at 720 - its rasteriser rounds up at small
    // sizes; 72 / 24 px from the fraction alone gave 55 / 18, 73 / 26 give 56 / 20)
    const int px = std::max(8, static_cast<int>(sh * 0.0333f + 1.5f));
    if (g_capFont.px != px || !g_capFont.texture)
    {
        const bool game = gamefont::Load();
        if (!render::BuildFont(g_capFont, game ? gamefont::LabelFace() : L"Segoe UI", px, game ? 400 : 600,
                               L"ABCDEFGHIJKLMNOPQRSTUVWXYZ "))
            return;
    }
    if (!render::Begin(g_capFont))
        return;
    const std::wstring cap = L"FLVIBED";
    const float w = static_cast<float>(render::TextWidth(g_capFont, cap));
    // the capitals centred on the button (the game centres its captions' caps on the button): the 'F' glyph's box
    float capTop = g_capFont.ascent * 0.25f, capH = g_capFont.ascent * 0.75f;
    const auto it = g_capFont.glyphs.find(L'F');
    if (it != g_capFont.glyphs.end() && it->second.h > 0)
        capTop = static_cast<float>(it->second.oy), capH = static_cast<float>(it->second.h);
    const float x = cx - w * 0.5f, y = cy - capTop - capH * 0.5f;
    // the sibling captions as the game draws them: (132, 199, 231) normal (measured on CONTROLS / MAIN MENU), the
    // selected (247, 236, 65) ~ uidraw::kSelected
    constexpr u32 kCaptionNormal = 0xFF84C7E7;
    uidraw::TextShadow(x, y, cap, state == 2 ? uidraw::kSelected : kCaptionNormal, std::max(1.0f, sh * 0.0012f));
    render::End(false);
}

// ------------------------------------------------------------------ drawing
static std::vector<std::wstring> Wrap(const render::Font& font, const std::wstring& s, float maxW, int maxLines)
{
    std::vector<std::wstring> out;
    std::wstring line, word;
    auto flush = [&]()
    {
        if (!line.empty())
            out.push_back(line);
        line.clear();
    };
    for (size_t i = 0; i <= s.size(); ++i)
    {
        const wchar_t c = i < s.size() ? s[i] : L' ';
        if (c != L' ')
        {
            word += c;
            continue;
        }
        if (word.empty())
            continue;
        const std::wstring cand = line.empty() ? word : line + L" " + word;
        if (render::TextWidth(font, cand) > maxW && !line.empty())
        {
            flush();
            line = word;
        }
        else
            line = cand;
        word.clear();
    }
    flush();
    if (static_cast<int>(out.size()) > maxLines)
    {
        out.resize(maxLines);
        out.back() += L"\x2026";
    }
    return out;
}

// The spec's words with a button or the version in them, in the live family's names.
static std::string Expand(const char* text, bool upper)
{
    std::string s = optrules::ExpandButtons(text ? text : "", static_cast<int>(glyphs::Current()), views::DevicePad(), upper);
    const size_t at = s.find("{version}");
    if (at != std::string::npos)
        s.replace(at, 9, FLV_VERSION);
    return s;
}

static std::string RowHelp(const Entry& e)
{
    if (e.kind == Entry::Row && e.meta->head && HeadStateOf(*e.meta) == Head::Stopped)
        return "It stopped after a fault. Restart the game.";
    if (Dimmed(e))
    {
        const std::string why = DimHelp(e);
        if (!why.empty())
            return why;
    }
    if (e.kind == Entry::Row && e.key == "pad_preset") // (the flown one's stands on every tab: DrawDescription)
        for (int i = 0; i < bindings::kSlots; ++i)
            if (const std::string trouble = bindings::SlotTrouble(i); i != SlotFlown() && !trouble.empty())
                return trouble;
    if (e.key == "pad_preset" && SlotFlown() >= 0 && bindings::InSlot(SlotFlown()).status == bindings::File::Ok)
        return Expand("Your own layout. {A} shows the buttons.", false);
    if (e.kind == Entry::Row && e.meta->kind == uimeta::Picker && e.meta->valueHelp)
    {
        const int i = PickerIndex(e);
        if (i >= 0 && i < e.meta->optionCount && e.meta->valueHelp[i])
            return Expand(e.meta->valueHelp[i], false);
    }
    // hud_size: which sizes this screen has, where it has fewer than all three (the greyed ones are passed over, unseen on the picker);
    // first, as the description keeps two lines (Wrap cuts the rest)
    if (IsHudSize(e))
    {
        static const char* const kNames[] = {"Small", "Normal", "Large"};
        std::string has;
        int count = 0;
        for (int p = hudsize::Small; p <= hudsize::Large; ++p)
            if (SizeOnScreen(p) == p)
                has += std::string(count++ ? " and " : "") + kNames[p - hudsize::Small];
        if (count < 3)
            return "This resolution has " + (count == 1 ? has + " only. " : has + ". ") + Expand(e.help, false);
    }
    return Expand(e.help, false);
}

// The files that have not taken what the player kept, in words; "" while there is none.
static std::string OwedWords()
{
    const SettingsBus* bus = Bus();
    std::vector<std::string> files;
    for (int i = 0; const char* s = bus ? bus->OwedSection(i) : nullptr; ++i)
        if (const char* file = FileOf(s); std::find(files.begin(), files.end(), file) == files.end())
            files.push_back(file);
    return optrules::OwedWords(files);
}

// The description: inside the plate, under the rows, in the same place on every tab, what the focused row or the chip under the pointer does.
// While a file does not take the player's changes, or the layout picked cannot be read from its own, its first line says so and the row's
// words have the rest.
static void DrawDescription(const uikit::Fonts& f)
{
    const Layout& l = g_layout;
    const float H = l.sh;
    std::string text;
    if (g_toastTime > 0)
        text = g_toast;
    else if (g_hover <= -2 && g_hover > -10 && -2 - g_hover < static_cast<int>(g_chips.size()))
        text = g_chips[-2 - g_hover].help;
    else if (g_hover >= 0 && g_hover < static_cast<int>(g_entries.size()))
        text = RowHelp(g_entries[g_hover]);
    else if (g_focus < static_cast<int>(g_entries.size()))
        text = RowHelp(g_entries[g_focus]);
    render::Box(l.left + 0.018f * H, l.descTop, l.right - l.left - 0.036f * H, std::max(2.0f, H * 0.0012f), uidraw::Fade(uidraw::kFrame, 0.5f));
    std::string owed = OwedWords();
    if (owed.empty() && SlotFlown() >= 0)
        owed = bindings::SlotTrouble(SlotFlown());
    if (text.empty() && owed.empty())
        return;
    render::SetFont(f.body);
    const float lh = f.body.lineHeight * 1.05f, x = l.left + 0.026f * H, w = l.right - l.left - 0.052f * H;
    std::vector<std::wstring> lines;
    if (!owed.empty())
        lines = Wrap(f.body, Widen(owed.c_str()), w, 2);
    if (lines.size() < 2 && !text.empty())
        for (const std::wstring& line : Wrap(f.body, Widen(text.c_str()), w, 2 - static_cast<int>(lines.size())))
            lines.push_back(line);
    for (size_t i = 0; i < lines.size(); ++i)
        render::Text(x, l.descTop + 0.008f * H + i * lh, lines[i], uidraw::kText);
}

// A head's row: its label, and its value in the words of its state; the wait in amber, on the row itself.
static void DrawHead(const uikit::Fonts& f, const uikit::RowGeom& g, const uikit::RowStyle& s, const Entry& e, bool focused)
{
    uikit::RowStyle label = s;
    label.enabled = true;
    uikit::RowLabel(f, g, label, e.label);
    const Head state = HeadStateOf(*e.meta);
    const u32 amber = hud2kit::Argb(hud2kit::kAmber, 1);
    const u32 ink = focused ? uidraw::kSelected : uidraw::kText;
    std::wstring word = L"ENABLED";
    if (e.meta->kind == uimeta::Picker && state == Head::Enabled)
    {
        const int i = PickerIndex(e);
        if (i >= 0)
            word = Widen(e.meta->options[i]);
    }
    switch (state)
    {
    case Head::Enabled: uikit::RowHead(f, g, word, ink, true, true); break;
    case Head::Disabled: uikit::RowHead(f, g, L"DISABLED", ink, true, false); break;
    case Head::DisabledAtNextStart: uikit::RowHead(f, g, L"DISABLED AT NEXT START", amber, true, false); break;
    case Head::EnabledAtNextStart: uikit::RowHead(f, g, L"ENABLED AT NEXT START", amber, true, true); break;
    case Head::Stopped: uikit::RowHead(f, g, L"STOPPED", amber, false, false); break;
    }
    if (!g_card && !TabIs("more")) // the head stands apart from the rows it switches
        render::Box(g.labelX - g.sh * 0.01f, g.y + g.h + g.sh * 0.001f, g.controlRight - g.labelX + g.sh * 0.02f, std::max(1.0f, g.sh * 0.0008f), uidraw::Fade(uidraw::kFrame, 0.43f));
}

// A picker's value in words.
static std::wstring PickerWord(const Entry& e)
{
    if (e.key == "pad_preset" && SlotFlown() >= 0)
        return L"CUSTOM " + std::to_wstring(SlotFlown() + 1); // (which of the player's own: the bindings screen's word)
    if (const int i = PickerIndex(e); i >= 0)
        return Widen(Expand(e.meta->options[i], true).c_str());
    if (e.section == kChoices)
        return L"AS INSTALLED";
    const std::string v = e.key.empty() ? "" : Get(e.section, e.key);
    return v.empty() ? L"NOT AVAILABLE" : Widen(v.c_str());
}

static void DrawEntry(const uikit::Fonts& f, Entry& e, int visibleIndex, bool focused)
{
    const uikit::RowGeom g = GeomOf(visibleIndex);
    if (e.kind == Entry::Header)
    {
        render::SetFont(f.title);
        uidraw::TextShadow(g.labelX - g.sh * 0.010f, g.y + (g.h - f.title.lineHeight) * 0.5f, e.label, uidraw::kText,
                           std::max(1.0f, g.sh * 0.001f));
        return;
    }
    const bool skin = huddoor::SkinOn();
    const bool dim = Dimmed(e);
    uikit::RowStyle s;
    s.focused = focused && !skin; // HUD 2: the one focus style is drawn by DrawHud2Back
    s.lit = focused && skin;
    s.ownCase = skin; // sentence case on the skin's plate; the game's look keeps the game's capitals
    s.enabled = !dim && !ParentOff(e);
    s.bare = dim;
    s.changed = Changed(e);
    s.indent = e.indent ? g.sh * 0.026f : 0;
    if (e.kind == Entry::Row && e.meta->head)
    {
        DrawHead(f, g, s, e, focused);
        return;
    }
    if (e.kind == Entry::Row)
    {
        if (e.meta->needs == uimeta::Load)
            s.note = L"AT THE NEXT LOAD";
        static std::wstring stateNote;
        if (const int c = e.section == kChoices ? ChoiceOf(e.key) : -1; c >= 0 && *Live()->State(c))
            stateNote = Widen(Live()->State(c)), s.note = stateNote.c_str();
        // the FLUF row says whether FLUF is there and whether FLvibed reads its windows (docs\MOD_COMPATIBILITY.md FLUF)
        if (e.meta->key && strcmp(e.meta->key, "fluf_windows") == 0)
            s.note = !flufaware::Present()               ? L"NO FLUF INSTALLED"
                     : flufaware::State().present == 2   ? L"FLUF DETECTED"
                                                         : L"FLUF DETECTED - CO-RESIDENCY ONLY";
        // hud_size: a saved preset this screen draws as another stays saved (a larger screen brings it back), drawn grey, the note
        // naming what draws (hudsize::OnScreen)
        if (IsHudSize(e))
        {
            static std::wstring sizeNote;
            const int pick = atoi(Get(e.section, e.key).c_str()), drawn = SizeOnScreen(pick);
            if (drawn != pick && drawn >= 0 && drawn < e.meta->optionCount)
                sizeNote = Widen(e.meta->options[drawn]) + L" AT THIS RESOLUTION", s.note = sizeNote.c_str(), s.greyValue = true;
        }
        if (dim)
            s.note = nullptr;
    }
    s.labelRight = uikit::RowLabel(f, g, s, e.label);
    const std::string v = e.key.empty() ? "" : Get(e.section, e.key);
    const uimeta::Row& m = *e.meta;
    switch (m.kind)
    {
    case uimeta::Toggle: uikit::RowToggle(f, g, s, atof(v.c_str()) != 0); break;
    case uimeta::Picker: uikit::RowPicker(f, g, s, PickerWord(e)); break;
    case uimeta::Slider:
    {
        const float val = SliderValue(e), top = SliderMax(e);
        const float t = top > m.min ? std::min((val - m.min) / (top - m.min), 1.0f) : 0;
        uikit::RowSlider(f, g, s, t, SliderCaption(e, val));
        break;
    }
    case uimeta::Key: uikit::RowKey(f, g, s, Widen(v.c_str()), focused && g_capturing); break;
    case uimeta::Button:
    {
        const float bw = g.sh * 0.335f, bh = g.h * 0.72f;
        const std::wstring word = strcmp(m.key, kPartsKey) ? Widen(m.btn ? m.btn : "...")
                                                           : std::wstring(L"BUTTON HINTS ") + (hudparts::Off(PartsNow(), "keys") ? L"DISABLED" : L"ENABLED");
        uikit::Button(f, g.controlRight - bw, g.y + (g.h - bh) * 0.5f, bw, bh, g.sh, word,
                      focused, true);
        break;
    }
    }
}

// The chips the page itself shows: under a dialog they stand behind the scrim.
static const std::vector<Chip>& PageChips() { return g_modal == Modal::None ? g_chips : g_behind; }

// Something on this tab waits for the next start: the amber mark shows it from any tab.
static bool TabWaits(int tab)
{
    const uimeta::Tab& t = uimeta::kTabs[tab];
    for (int s = 0; s < t.count; ++s)
        for (int r = 0; r < t.sections[s].count; ++r)
            if (t.sections[s].rows[r].head && optrules::Waits(HeadStateOf(t.sections[s].rows[r])))
                return true;
    return false;
}

static bool KitBegin(int& w, int& h)
{
    void* device = hostcalls::g.GetD3DDevice ? hostcalls::g.GetD3DDevice() : nullptr;
    if (!device || !render::ScreenSize(w, h) || h < 100)
        return false;
    if (!hud2kit::Begin(device, w, h, std::max(8, static_cast<int>(0.026f * h * g_layout.k + 0.5f))))
        return false;
    hud2kit::SetAlpha(1), hud2kit::SetOffset(0, 0);
    return true;
}

// A tab or chip plate of the skin; the current tab carries the yellow underline.
static void Hud2Plate(float x, float y, float tw, float th, bool current, bool lit)
{
    const float H = g_layout.sh;
    hud2kit::Plate(x, y, x + tw, y + th, H * 0.010f, hud2kit::kTL | hud2kit::kBR, 220 / 255.0f, hud2kit::kChrome, (current || lit ? 200 : 120) / 255.0f);
    if (current)
        hud2kit::Line(x + H * 0.012f, y + th - H * 0.004f, x + tw - H * 0.012f, y + th - H * 0.004f, H * 0.004f, hud2kit::Argb(hud2kit::kActive, 1));
}

// ui_style HUD 2 (docs\design\hud2_skin.md 3; the mock tools\uimock\options.py): the page's chrome in HUD 2's kit, under the texts the classic pass draws after it -
// the tab and chip plates (no purple fill; the current tab with the yellow underline), the focused row's fill at 28 % active yellow with the bar outside its left edge, the
// standalone panel as one glass plate over a scrim.
static void DrawHud2Back(const Layout& l, int n)
{
    int w = 0, h = 0;
    if (!KitBegin(w, h))
        return;
    const float H = l.sh;
    // the standalone panel fully opaque (fix-text 3: at 0.85 the room behind - a character's name label "Trent" - showed
    // through the rows); hosted, the Options screen's own window is the backing
    if (g_hostMode == Host::Standalone)
    {
        hud2kit::Rect(0, 0, static_cast<float>(w), static_cast<float>(h), hud2kit::Argb(0, 0.70f));
        hud2kit::Plate(l.left, l.panelTop, l.right, l.panelBottom, H * 0.012f, hud2kit::kTL | hud2kit::kBR, 1.0f, hud2kit::kChrome, 175 / 255.0f);
    }
    if (!g_card)
        for (int t = 0; t < uimeta::kTabCount; ++t)
            Hud2Plate(l.tabX[t], l.tabsY - l.tabH * 0.5f, l.tabW[t], l.tabH, t == g_tab, g_hover == -10 - t);
    const std::vector<Chip>& chips = PageChips();
    for (size_t i = 0; i < chips.size(); ++i)
        Hud2Plate(chips[i].x, chips[i].y, chips[i].w, chips[i].h, false, g_modal == Modal::None && g_hover == -2 - static_cast<int>(i));
    // the focus: its label to the control's right end, as the classic frame
    if (g_focus >= 0 && g_focus < n && g_focus >= g_scroll && g_focus - g_scroll < l.visible && g_entries[g_focus].kind != Entry::Header)
    {
        const uikit::RowGeom g = GeomOf(g_focus - g_scroll);
        const float fx0 = g.labelX - H * 0.012f, fx1 = g.controlRight + H * 0.012f;
        hud2kit::Rect(fx0, g.y, fx1 - fx0, g.h, hud2kit::Argb(hud2kit::kActive, 0.28f));
        hud2kit::Rect(fx0 - H * 0.008f, g.y, H * 0.005f, g.h, hud2kit::Argb(hud2kit::kActive, 1));
    }
    hud2kit::End();
}

// Hosted, the page's backing is the Options screen's own window - translucent in both looks (the game's art; HUD 2's
// glass at 0.85): the room behind showed through the rows (fix-text 3). Under the UI pass, before the skin's glass and
// the game's art, an opaque plate fills the window's frame (the skin's measured plate for that window, any ui_style), so
// the window keeps its look over a solid base. Standalone, the page's own panel is opaque (Draw / DrawHud2Back).
void RenderUnder(void* device)
{
    if (!g_open || g_hostMode != Host::Options || !g_settled || !device)
        return;
    float r[4];
    int w = 0, h = 0;
    if (!HostedPlate(r) || !render::ScreenSize(w, h) || h < 100)
        return;
    const float H = static_cast<float>(h);
    if (!hud2kit::Begin(device, w, h, std::max(8, static_cast<int>(0.026f * H + 0.5f))))
        return;
    hud2kit::SetAlpha(1), hud2kit::SetOffset(0, 0);
    hud2kit::Plate(r[0], r[1], r[2], r[3], H * 0.012f, hud2kit::kTL | hud2kit::kBR, 1.0f, hud2kit::kChrome, 0);
    hud2kit::End();
}

// A caption centred in a box (the HUD 2 form of uikit's TabButton / Button: the plate is DrawHud2Back's).
static void Hud2Caption(const uikit::Fonts& f, float x, float y, float w, float h, float sh, const std::wstring& caption,
                        bool selected)
{
    render::SetFont(f.label);
    const textfit::Result c = uidraw::FitText(f.label, caption, w - sh * 0.01f, textfit::MinSize(sh)); // the fit rule
    uidraw::TextShadowFit(x + (w - c.width) * 0.5f, y + (h - f.label.lineHeight) * 0.5f, f.label, c,
                          selected ? uidraw::kSelected : uidraw::kText, std::max(1.0f, sh * 0.001f));
}

// A chip's plate in the game's look, and its word in either look: the word moves right of the button that goes with it.
static void DrawChip(const uikit::Fonts& f, const Chip& c, bool lit, bool hud2)
{
    const float sh = g_layout.sh;
    if (!hud2)
        uikit::Button(f, c.x, c.y, c.w, c.h, sh, L"", lit, true);
    const float shift = c.pad != glyphs::COUNT ? 0.012f * sh * g_layout.k : 0;
    Hud2Caption(f, c.x + shift, c.y, c.w, c.h, sh, c.word, lit);
}

// The buttons beside the words: the live device's only, drawn in one kit pass over the page's text.
static void DrawButtons(const uikit::Fonts& f, const std::vector<Chip>& chips, const std::vector<presets::LayoutLine>* lines, float lineX, float lineY, float pitch)
{
    int w = 0, h = 0;
    if (!KitBegin(w, h))
        return;
    const Layout& l = g_layout;
    const float gh = hudsize::SignH(l.sh);
    const u32 tint = hud2kit::Argb(hud2kit::kChrome, 1);
    const bool pad = views::DevicePad();
    for (const Chip& c : chips)
    {
        if (c.pad == glyphs::COUNT)
            continue;
        float x = c.x + c.w * 0.5f - render::TextWidth(f.label, c.word) * 0.5f - 0.016f * l.sh * l.k;
        const float y = c.y + c.h * 0.5f;
        if (pad)
            hud2kit::Glyph(c.pad, x, y, gh, tint);
        else
        {
            // (a wide cap stands off the word by its own width: ESC touched CLOSE. The word starts at the caption's shift)
            const float wordX = c.x + 0.012f * l.sh * l.k + c.w * 0.5f - render::TextWidth(f.label, c.word) * 0.5f;
            x = std::min(x, wordX - 0.008f * l.sh * l.k - hud2kit::Keycap(c.key, 0, 0, gh, 0, true) * 0.5f);
            hud2kit::Keycap(c.key, x, y, gh, tint);
        }
    }
    if (!g_card && g_modal == Modal::None)
    {
        const float xl = l.tabsLeft - 0.020f * l.sh * l.k, xr = l.tabsRight + 0.020f * l.sh * l.k;
        if (pad)
            hud2kit::Glyph(glyphs::LB, xl, l.tabsY, gh, tint), hud2kit::Glyph(glyphs::RB, xr, l.tabsY, gh, tint);
        else
            hud2kit::Keycap(L"Q", xl, l.tabsY, gh, tint), hud2kit::Keycap(L"E", xr, l.tabsY, gh, tint);
    }
    if (lines)
        for (size_t i = 0; i < lines->size(); ++i)
            hud2kit::Glyph((*lines)[i].btn, lineX, lineY + (i + 0.5f) * pitch, gh, tint);
    hud2kit::End();
}

// A dialog or the layout card over the page: the scrim, the plate, its words, its answers.
static void DrawModal(const uikit::Fonts& f, const Layout& l, bool hud2)
{
    const float H = l.sh, k = l.k;
    const bool card = g_modal == Modal::Layout;
    const float w = card ? std::min(1.36f * H, l.sw * 0.98f) : std::min(1.02f * H, l.sw * 0.96f);
    const float hh = (0.300f + 0.2f * std::max(0.0f, k - 1)) * H;
    const float x0 = l.cx - w * 0.5f, y0 = card ? 0.035f * H : H * 0.5f - hh * 0.5f, y1 = card ? 0.975f * H : y0 + hh;
    if (hud2)
    {
        int sw = 0, sh = 0;
        if (KitBegin(sw, sh))
        {
            hud2kit::Rect(0, 0, static_cast<float>(sw), static_cast<float>(sh), hud2kit::Argb(0, 0.70f));
            hud2kit::Plate(x0, y0, x0 + w, y1, H * 0.012f, hud2kit::kTL | hud2kit::kBR, 1.0f, hud2kit::kChrome, 175 / 255.0f, card ? 0 : 't', hud2kit::kAmber);
            for (size_t i = 0; i < g_chips.size(); ++i)
            {
                const bool focus = !card && static_cast<int>(i) == g_modalFocus;
                const Chip& c = g_chips[i];
                Hud2Plate(c.x, c.y, c.w, c.h, false, focus || g_hover == -2 - static_cast<int>(i));
                if (focus)
                {
                    hud2kit::Rect(c.x, c.y, c.w, c.h, hud2kit::Argb(hud2kit::kActive, 0.28f));
                    hud2kit::Rect(c.x - H * 0.008f, c.y, H * 0.005f, c.h, hud2kit::Argb(hud2kit::kActive, 1));
                }
            }
            hud2kit::End();
        }
    }
    if (!render::Begin(f.label))
        return;
    if (!hud2)
    {
        render::Box(0, 0, l.sw, l.sh, 0xB3000000);
        uidraw::HudPanel(x0, y0, w, y1 - y0, 1.0f, H, flclock::WallMs64() / 1000.0);
    }
    const auto centred = [&](const render::Font& font, float y, const std::wstring& s, u32 col)
    {
        render::SetFont(font);
        uidraw::TextShadow(l.cx - render::TextWidth(font, s) * 0.5f, y - font.lineHeight * 0.5f, s, col, std::max(1.0f, H * 0.001f));
    };
    std::vector<presets::LayoutLine> lines;
    float lineY = 0, pitch = 0;
    if (card)
    {
        // (as it flies: a slot's own table, a shipped one with the options applied)
        const presets::Table t = bindings::Flown(g_layoutShown, atoi(Get("Controller", "weapon_groups").c_str()), atof(Get("Controller", "y_swap").c_str()) != 0, false)
                                     .binds[bindings::Flight]
                                     .table;
        lines = presets::LayoutLines(t);
        centred(f.big, y0 + 0.034f * H * k, L"LAYOUT: " + Widen(presets::PresetName(g_layoutShown)), uidraw::kText);
        render::Box(x0 + 0.018f * H, y0 + 0.072f * H * k, w - 0.036f * H, std::max(2.0f, H * 0.0012f), uidraw::Fade(uidraw::kFrame, 0.5f));
        lineY = y0 + 0.086f * H * k;
        pitch = (g_chips[0].y - 0.006f * H - lineY) / std::max<size_t>(1, lines.size());
        render::SetFont(f.label);
        for (size_t i = 0; i < lines.size(); ++i)
            render::Text(x0 + 0.110f * H, lineY + (i + 0.5f) * pitch - f.label.lineHeight * 0.5f, Widen(lines[i].words.c_str()), uidraw::kText);
    }
    else
    {
        const bool reset = g_modal == Modal::ResetEverything;
        if (g_modal == Modal::Leave) // the game's own question, in the player's language
        {
            std::wstring ask = text::Ids(1912);
            if (ask.empty())
                ask = L"DO YOU WANT TO KEEP THESE SETTINGS?";
            centred(render::TextWidth(f.big, ask) <= 0.94f * w ? f.big : f.body, y0 + 0.105f * H * k, ask, uidraw::kText);
        }
        else
        {
            const bool picture = g_modal == Modal::Picture;
            centred(f.big, y0 + 0.052f * H * k, picture ? L"IS THE PICTURE RIGHT?" : reset ? L"RESET EVERYTHING?" : L"DISABLE THE CONTROLLER?", uidraw::kText);
            centred(f.body, y0 + 0.108f * H * k,
                    picture ? g_picture + L". With no answer the last one comes back: " + std::to_wstring(static_cast<int>(std::ceil(Live()->PictureLeft())))
                    : reset ? std::wstring(L"Every FLvibed setting goes back to its default, hidden ones too.")
                            : std::wstring(L"From the next start the game is keyboard and mouse only."),
                    uidraw::kText);
        }
    }
    for (size_t i = 0; i < g_chips.size(); ++i)
        DrawChip(f, g_chips[i], (!card && static_cast<int>(i) == g_modalFocus) || g_hover == -2 - static_cast<int>(i), hud2);
    render::End(false);
    DrawButtons(f, g_chips, card ? &lines : nullptr, x0 + 0.060f * H, lineY, pitch);
}

// What the start has to say where HUD 2 draws no menu (else that menu's box: options_kit.h StartSays), at the foot of the main menu for a
// while; after that the options page alone says it (DrawDescription)
static void DrawStartSays()
{
    void* const device = g_startSaysHere && !g_open && hostcalls::g.GetD3DDevice ? hostcalls::g.GetD3DDevice() : nullptr;
    int w = 0, h = 0;
    if (!device || !session::MainMenuVisible())
        return;
    render::SetDevice(device);
    if (!render::ScreenSize(w, h) || h < 100)
        return;
    const uikit::Fonts& f = uikit::PageFontsFor(h, 100);
    if (!f.ok || !render::Begin(f.body))
        return;
    const float W = static_cast<float>(w), H = static_cast<float>(h), pad = 0.014f * H, line = f.body.lineHeight * 1.1f;
    const std::vector<std::wstring> lines = Wrap(f.body, Widen(g_startSays.c_str()), 0.7f * W, 4);
    float wide = 0;
    for (const std::wstring& s : lines)
        wide = std::max(wide, static_cast<float>(render::TextWidth(f.body, s)));
    const float high = static_cast<float>(lines.size()) * line, y = 0.95f * H - high;
    render::Box((W - wide) / 2 - pad, y - pad, wide + 2 * pad, high + 2 * pad, 0xD0000000);
    for (size_t i = 0; i < lines.size(); ++i)
        uidraw::TextShadow((W - static_cast<float>(render::TextWidth(f.body, lines[i]))) / 2, y + static_cast<float>(i) * line, lines[i], uidraw::kText, std::max(1.0f, H * 0.001f));
    render::End(false);
}

void Draw()
{
    if (huddoor::BindsStand()) // (drawn before this pass, in this page's place)
        return;
    DrawStartSays();
    DrawCaption(); // the page button's caption whenever the Options screen is open (the page itself only when open)
    if (!g_open || !HostedSettled())
        return;
    if (g_layout.sh <= 0)
    {
        g_layout = ComputeLayout();
        ModalChips(g_layout);
    }
    const Layout& l = g_layout;
    if (hostcalls::g.GetD3DDevice)
        render::SetDevice(hostcalls::g.GetD3DDevice()); // the renderer's device (in menus nothing else sets it)
    const uikit::Fonts& f = uikit::PageFontsFor(static_cast<int>(l.sh), static_cast<int>(l.k * 100 + 0.5f));
    const bool hud2 = huddoor::SkinOn();
    if (hud2 && f.ok)
        DrawHud2Back(l, static_cast<int>(g_entries.size()));
    if (!f.ok || !render::Begin(f.label))
    {
        static u32 warned = 0;
        if (warned++ == 0)
            Log("options page: nothing drawn (fonts %d, device %p)", f.ok ? 1 : 0,
                hostcalls::g.GetD3DDevice ? hostcalls::g.GetD3DDevice() : nullptr);
        return;
    }
    const float sh = l.sh;
    const double now = flclock::WallMs64() / 1000.0;
    if (g_hostMode == Host::Standalone && !hud2)
    {
        render::Box(0, 0, l.sw, l.sh, 0xB3000000);
        uidraw::HudPanel(l.left, l.panelTop, l.right - l.left, l.panelBottom - l.panelTop, 1.0f, sh, now); // opaque: nothing of the room behind shows through (fix-text 3)
    }
    // the title: not on the hosted page, where the lit FLVIBED button in the game's column names it
    if (l.titleY > 0)
    {
        render::SetFont(f.big);
        const std::wstring title = g_card ? Widen(uimeta::kCardTitle) : L"FLVIBED OPTIONS";
        uidraw::TextShadow(l.titleX - render::TextWidth(f.big, title) * 0.5f, l.titleY - f.big.lineHeight * 0.5f, title, uidraw::kText, std::max(1.0f, sh * 0.001f));
    }
    if (g_card)
    {
        render::SetFont(f.body);
        const std::wstring lead = Widen(uimeta::kCardLead);
        render::Text(l.titleX - render::TextWidth(f.body, lead) * 0.5f, l.panelTop + 0.076f * sh * l.k - f.body.lineHeight * 0.5f, lead, uidraw::kText);
    }
    // the tabs, an amber mark on one that waits for the next start
    for (int t = 0; t < uimeta::kTabCount && !g_card; ++t)
    {
        const float ty = l.tabsY - l.tabH * 0.5f;
        if (hud2)
            Hud2Caption(f, l.tabX[t], ty, l.tabW[t], l.tabH, sh, Widen(uimeta::kTabs[t].label), t == g_tab);
        else
            uikit::TabButton(f, l.tabX[t], ty, l.tabW[t], l.tabH, sh, Widen(uimeta::kTabs[t].label), t == g_tab, g_hover == -10 - t);
        if (TabWaits(t))
            uidraw::Dot(l.tabX[t] + l.tabW[t] - 0.012f * sh, ty + 0.012f * sh, 0.006f * sh * l.k, hud2kit::Argb(hud2kit::kAmber, 1));
    }
    // the rows
    const int n = static_cast<int>(g_entries.size());
    for (int i = g_scroll, vi = 0; i < n && vi < l.visible; ++i, ++vi)
        DrawEntry(f, g_entries[i], vi, i == g_focus);
    if (g_card) // the flash warning, always shown, right under the rows (beside Hit effects): in the room the layout kept for it
    {
        render::SetFont(f.body);
        const float lh = f.body.lineHeight * 1.05f, top = l.rowsTop + l.previewGap + std::min(n, l.visible) * l.pitch + 0.006f * sh;
        const std::vector<std::wstring> lines = Wrap(f.body, Widen(uimeta::kCardWarning), l.right - l.left - 0.052f * sh, 2);
        for (size_t i = 0; i < lines.size(); ++i)
            render::Text(l.left + 0.026f * sh, top + i * lh, lines[i], uidraw::kText);
    }
    g_sb.on = n > l.visible;
    if (n > l.visible) // the scroll arrows at the right, as the Controls page's table has them
    {
        const float ax = l.controlRight + sh * 0.020f, a = sh * 0.012f, listH = l.visible * l.pitch + l.previewGap;
        uidraw::Triangle(ax, l.rowsTop + a, a, 0, g_scroll > 0 ? uidraw::kText : uidraw::kDisabled);
        uidraw::Triangle(ax, l.rowsTop + listH - a, a, 1,
                         g_scroll + l.visible < n ? uidraw::kText : uidraw::kDisabled);
        // the thumb between them
        const float trackTop = l.rowsTop + 2.5f * a, trackH = listH - 5.0f * a;
        const float th = std::max(a, trackH * l.visible / n), ty = trackTop + (trackH - th) * g_scroll / std::max(1, n - l.visible);
        g_sb.x = ax, g_sb.a = a, g_sb.upY = l.rowsTop + a, g_sb.downY = l.rowsTop + listH - a;
        g_sb.trackTop = trackTop, g_sb.trackH = trackH, g_sb.thumbY = ty, g_sb.thumbH = th;
        render::Box(ax - a * 0.25f, trackTop, a * 0.5f, trackH, uidraw::Fade(uidraw::kTrack, 0.4f));
        render::Box(ax - a * 0.4f, ty, a * 0.8f, th, uidraw::kThumb);
    }
    if (l.previewH > 0)
        DrawPreview(f);
    // the chips, the description
    const std::vector<Chip>& chips = PageChips();
    for (size_t i = 0; i < chips.size(); ++i)
        DrawChip(f, chips[i], g_modal == Modal::None && g_hover == -2 - static_cast<int>(i), hud2);
    DrawDescription(f);
    render::End(false);
    DrawButtons(f, chips, nullptr, 0, 0, 0);
    if (g_modal != Modal::None)
        DrawModal(f, l, hud2);
}

// ------------------------------------------------------------------ host events
void OnUiButton(int id)
{
    if (id == kUiBtnOptionsPage)
    {
        // the host switches the page itself (the state byte); Update sees state 2 and opens the hosted page
        if (hostcalls::g.OptionsPageState && hostcalls::g.OptionsPageState() == 1 && hostcalls::g.ShowOptionsPage)
            hostcalls::g.ShowOptionsPage(true);
    }
}

bool OnRawKey(int vk, bool down, bool textField)
{
    if (!g_open || textField || huddoor::BindsStand()) // (the bindings screen's keys go to the HUD's module)
        return false;
    return g_input.PushKey(vk, down, g_capturing); // (Esc too, hosted: CLOSE goes back to the game's Options column, as B does)
}

// ------------------------------------------------------------------ debug
static std::string RowsReport()
{
    std::ostringstream o;
    o << "tab " << g_tab << " " << uimeta::kTabs[g_tab].label << " rows=" << g_entries.size() << " focus=" << g_focus
      << " scroll=" << g_scroll << " visible=" << g_layout.visible << " bar=" << (g_sb.on ? 1 : 0) << " x="
      << static_cast<int>(g_sb.x) << " up=" << static_cast<int>(g_sb.upY) << " down=" << static_cast<int>(g_sb.downY)
      << " thumb=" << static_cast<int>(g_sb.thumbY) << "+" << static_cast<int>(g_sb.thumbH) << "\n";
    for (size_t i = 0; i < g_entries.size(); ++i)
    {
        Entry& e = g_entries[i];
        o << (static_cast<int>(i) == g_focus ? "> " : "  ");
        if (e.kind == Entry::Header)
        {
            o << "[" << uikit::Narrow(e.label) << "]\n";
            continue;
        }
        o << (e.kind == Entry::Row ? e.meta->key : e.key);
        if (!e.key.empty())
        {
            o << " = " << Get(e.section, e.key);
            if (!e.offNote.empty())
                o << " note=" << uikit::Narrow(e.offNote);
            if (e.kind == Entry::Row && e.meta->kind == uimeta::Picker)
            {
                const int pi = PickerIndex(e);
                o << " (" << (pi >= 0 ? e.meta->options[pi] : "?") << ")";
            }
            else if (e.kind == Entry::Row && e.meta->kind == uimeta::Slider)
                o << " (" << uikit::Narrow(SliderCaption(e, SliderValue(e))) << ")";
            if (Changed(e))
                o << " *";
        }
        else if (e.kind == Entry::Row && e.meta->preset)
        {
            const int pi = PickerIndex(e);
            o << " = (" << (pi >= 0 ? e.meta->options[pi] : "?") << ")";
        }
        if (e.kind == Entry::Row && e.meta->head)
        {
            static const char* const kStates[] = {"enabled", "disabled", "disabled at next start", "enabled at next start", "stopped"};
            o << " [" << kStates[static_cast<int>(HeadStateOf(*e.meta))] << "]";
        }
        else if (Dimmed(e))
            o << " [dimmed]";
        else if (ParentOff(e))
            o << " [parent off]";
        o << "\n";
    }
    return o.str();
}

std::string Command(std::istream& in)
{
    std::string sub, arg;
    in >> sub >> arg;
    if (sub == "options")
    {
        if (arg == "close")
            CloseAs(true);
        else if (arg == "cancel")
        {
            if (g_open)
                RevertTab();
            CloseAs(false);
        }
        else if (arg == "open" || !g_open)
        {
            if (!OpenBest())
                return "hosting"; // the Options screen switches to FLvibed's page; Update opens it hosted
        }
        else
            CloseAs(true);
        return g_open ? "open" : "closed";
    }
    if (sub == "tab")
    {
        if (!g_open)
            return "closed";
        int t = -1;
        for (int i = 0; i < uimeta::kTabCount; ++i)
            if (_stricmp(uimeta::kTabs[i].id, arg.c_str()) == 0 || _stricmp(uimeta::kTabs[i].label, arg.c_str()) == 0)
                t = i;
        if (t < 0 && !arg.empty() && isdigit(static_cast<unsigned char>(arg[0])))
            t = atoi(arg.c_str());
        if (t < 0 || t >= uimeta::kTabCount)
            return "tabs: 0 hud, 1 controller, 2 subtitles, 3 autopilot, 4 more";
        g_leaveTab = t; // (a test's own way, asked nothing: kept and on)
        Go(true);
        return std::string("tab ") + uimeta::kTabs[g_tab].label;
    }
    if (sub == "rows")
        return g_open ? RowsReport() : "closed";
    if (sub == "card") // ui card: the first-start card, as a fresh install meets it; the stamp stays as it is
    {
        if (g_open || kit::Opened())
            return "open";
        g_cardDue = true, g_cardStamps = false, g_cardWaited = 0;
        return "card";
    }
    if (sub == "press") // ui press up|down|left|right|a|b|x|y|lb|rb|pgup|pgdn [...]: on whichever page reads its input now
    {
        int n = 0;
        do
            if (!arg.empty() && !uikit::Input::TestPress(arg))
                return "closed";
            else
                n += !arg.empty();
        while (in >> arg);
        return "queued " + std::to_string(n);
    }
    if (sub == "focus") // ui focus <key>: the focus onto a row of the current tab
    {
        for (size_t i = 0; i < g_entries.size(); ++i)
            if (g_entries[i].kind != Entry::Header &&
                ((g_entries[i].kind == Entry::Row && arg == g_entries[i].meta->key) || arg == g_entries[i].key))
            {
                g_focus = static_cast<int>(i);
                KeepFocusVisible();
                return "focus " + std::to_string(i);
            }
        return "no row " + arg;
    }
    if (sub == "default")
    {
        if (g_open)
            ResetTab();
        return g_open ? "defaults applied" : "closed";
    }
    if (sub == "state")
    {
        std::ostringstream o;
        o << "open=" << (g_open || (kit::Opened() && kit::Page() == kit::kCard) ? 1 : 0) << " host=" << (g_hostMode == Host::Options ? "options" : g_hostMode == Host::Standalone ? "standalone" : "none")
          << " tab=" << g_tab << " focus=" << g_focus << " capturing=" << (g_capturing ? 1 : 0)
          << " bus=" << (Bus() ? Bus()->Count() : -1) << " pageState="
          << (hostcalls::g.OptionsPageState ? hostcalls::g.OptionsPageState() : -1)
          << " pad=" << (g_input.PadConnected() ? 1 : 0) << " screen=" << g_layout.sw << "x" << g_layout.sh
          << " tabs=" << uimeta::kTabCount << " settled=" << (g_settled ? 1 : 0) << " text=" << TextPercent()
          << " panel=" << g_layout.left << ".." << g_layout.right << " cx=" << g_layout.cx << " tabs=" << g_layout.tabsLeft << ".." << g_layout.tabsRight
          << " label=" << g_layout.labelX << " control=" << g_layout.controlLeft << ".." << g_layout.controlRight
          << " pitch=" << g_layout.pitch << " k=" << g_layout.k << " desc=" << g_layout.descTop << " card=" << (g_card ? 1 : 0) << " modal=" << static_cast<int>(g_modal);
        for (const Chip& c : g_chips)
            o << " chip=" << uikit::Narrow(c.word) << "@" << c.x << "," << c.y;
        return o.str();
    }
    return "ui: options [open|close|cancel] | tab <n|name> | rows | press <keys...> | focus <key> | default | card | state";
}

// ------------------------------------------------------------------ the rows without a look (options_kit.h)
namespace kit
{
struct Stood // what a line is
{
    int entry = -1, choice = -1, part = -1;
};
static bool g_partsOpen = false;
static bool g_on = false, g_made = false;
static int g_at = 0, g_goes = kNone;
static std::vector<Line> g_lines;
static std::vector<Stood> g_stood;
static u32 g_madeAt = 0;
static float g_madeFor = 0;

static std::wstring Upper(std::wstring s)
{
    return str::Upper(std::move(s));
}
static int OnValue(int c) // which of its two values is "On"; -1: it is no on and off
{
    for (int v = 0; Live()->Values(c) == 2 && v < 2; ++v)
        if (!strcmp(Live()->ValueName(c, v), "On") && !strcmp(Live()->ValueName(c, 1 - v), "Off"))
            return v;
    return -1;
}

static Line LineOf(int c)
{
    Line o;
    const std::vector<int> all = ValuesOf(c);
    const int now = ValueOf(c), installed = Live()->Installed(c);
    o.id = Live()->Id(c), o.name = Widen(Live()->Name(c)), o.help = Widen(Live()->Help(c));
    o.name = o.name.substr(0, o.name.find(L" (")); // ("(original HUD)": the head over it says so)
    o.restart = Live()->When(c) == 's', o.mod = Upper(Widen(Live()->Mod(c)));
    o.changed = now != installed, o.state = Widen(Live()->State(c));
    const auto word = [c](int v) { return Widen(ValueWord(c, v).c_str()); };
    o.value = word(now);
    if (const int on = OnValue(c); on >= 0)
        o.look = Look::Toggle, o.on = now == on;
    else
    {
        for (const int v : all)
        {
            o.at = v == now ? static_cast<int>(o.values.size()) : o.at;
            o.values.push_back(word(v));
        }
        o.usual = o.changed ? word(installed) : L"";
    }
    return o;
}

static Line LineOf(const Entry& e)
{
    Line o;
    o.name = e.label;
    if (e.kind == Entry::Header)
        return o.look = Look::Head, o;
    const uimeta::Row& m = *e.meta;
    o.id = m.key, o.help = Widen(RowHelp(e).c_str()), o.indent = e.indent;
    o.off = Dimmed(e) || ParentOff(e);
    o.changed = Changed(e);
    o.restart = m.needs == uimeta::Restart;
    o.state = m.needs == uimeta::Load ? L"AFTER LOADING" : L"";
    if (m.key && !strcmp(m.key, "fluf_windows"))
        o.state = !flufaware::Present() ? L"NO FLUF" : flufaware::State().present == 2 ? L"FLUF DETECTED" : L"FLUF FOUND, NOT READ";
    if (m.head)
    {
        const Head h = HeadStateOf(m);
        o.on = h == Head::Enabled || h == Head::EnabledAtNextStart;
        const bool onOff = m.kind != uimeta::Picker || (m.optionCount == 2 && !strcmp(m.options[0], "ENABLED") && !strcmp(m.options[1], "DISABLED")); // (HUD 2's)
        o.look = onOff ? Look::Toggle : Look::Value;
        o.value = h == Head::Enabled ? L"ENABLED" : h == Head::Disabled ? L"DISABLED" : h == Head::DisabledAtNextStart ? L"OFF AFTER RESTART" : h == Head::EnabledAtNextStart ? L"ON AFTER RESTART" : L"STOPPED";
        o.off = h == Head::Stopped, o.restart = o.restart && !o.off;
        if (!onOff)
        {
            o.at = o.on ? std::max(0, PickerIndex(e)) : m.optionCount - 1;
            for (int i = 0; i < m.optionCount; ++i)
                o.values.push_back(Widen(m.options[i]));
            if (h == Head::Enabled)
                o.value = o.values[static_cast<size_t>(o.at)];
        }
        return o;
    }
    const std::string def = e.key.empty() ? "" : Default(e.section, e.key);
    switch (m.kind)
    {
    case uimeta::Toggle:
        o.look = Look::Toggle, o.on = atof(Get(e.section, e.key).c_str()) != 0, o.value = o.on ? L"ENABLED" : L"DISABLED";
        break;
    case uimeta::Picker:
        o.value = PickerWord(e), o.at = PickerIndex(e);
        for (int i = 0; i < m.optionCount; ++i)
            o.values.push_back(Widen(Expand(m.options[i], true).c_str()));
        if (IsHudSize(e))
            if (const int pick = atoi(Get(e.section, e.key).c_str()), drawn = SizeOnScreen(pick); drawn != pick && drawn >= 0 && drawn < m.optionCount)
                o.state = Widen(m.options[drawn]) + L" AT THIS RESOLUTION";
        if (o.changed && IsCardSubtitles(e))
            o.usual = o.values[static_cast<size_t>(std::clamp(atof(Default("Modules", "subtitles").c_str()) != 0 ? 1 + atoi(Default("Subtitles", "size").c_str()) : 0, 0, m.optionCount - 1))];
        else if (o.changed)
            for (int i = 0; i < m.optionCount; ++i)
                if (m.preset ? i == 0 && !m.regKey : SameValue(def, m.values ? m.values[i] : std::to_string(i)))
                    o.usual = o.values[static_cast<size_t>(i)];
        break;
    case uimeta::Slider:
    {
        const float v = SliderValue(e), top = SliderMax(e);
        o.look = Look::Slider, o.share = top > m.min ? std::clamp((v - m.min) / (top - m.min), 0.0f, 1.0f) : 0, o.value = SliderCaption(e, v);
        o.usual = o.changed ? SliderCaption(e, static_cast<float>(atof(def.c_str())) * m.scale) : L"";
        break;
    }
    case uimeta::Key:
        o.look = Look::Key, o.value = Widen(Get(e.section, e.key).c_str()), o.usual = o.changed ? Widen(def.c_str()) : L"";
        break;
    case uimeta::Button: o.look = Look::Button, o.value = Widen(m.btn ? m.btn : "..."); break;
    }
    return o;
}

// A part of the flight HUD as a line: on, off, and for the four panels that close to their title bar that too
static bool PartActs(const hudparts::Part& part) { return part.classic || huddoor::Style() != 0; } // (with HUD 2 off only what both HUDs have)
static Line PartLine(int i)
{
    const hudparts::Part& part = hudparts::kParts[i];
    const hudparts::Mask now = PartsNow();
    const bool off = now.off >> i & 1, closed = now.closed >> i & 1, second = part.second && (now.second >> i & 1);
    Line o;
    o.id = std::string("part_") + part.key, o.name = part.name, o.help = part.help, o.indent = true, o.changed = off || closed || second;
    o.value = off ? L"DISABLED" : closed ? L"MINIMIZED" : L"ENABLED";
    if (part.closes)
        o.values = {L"ENABLED", L"MINIMIZED", L"DISABLED"}, o.at = off ? 2 : closed ? 1 : 0, o.help += L" Minimized: its title alone.";
    else if (part.second) // (its two forms in this one row, hudparts.h Part::second: no second switch, OW 2427)
        o.values = {part.forms[0], part.forms[1], L"DISABLED"}, o.at = off ? 2 : second ? 1 : 0, o.value = o.values[static_cast<size_t>(o.at)];
    else
        o.look = Look::Toggle, o.on = !off;
    o.off = !PartActs(part);
    return o;
}
static void ActOnPart(int i, int dir)
{
    if (!PartActs(hudparts::kParts[i]))
        return;
    hudparts::Mask m = PartsNow();
    const uint32_t bit = 1u << i;
    const bool forms = !hudparts::kParts[i].closes && hudparts::kParts[i].second; // (its second form the middle value, as MINIMIZED is)
    const int n = hudparts::kParts[i].closes || forms ? 3 : 2, at = m.off & bit ? n - 1 : (forms ? m.second : m.closed) & bit ? 1 : 0, to = (at + (dir < 0 ? n - 1 : 1)) % n;
    m.off &= ~bit, m.closed &= ~bit, m.second &= ~bit;
    (to == n - 1 ? m.off : forms ? m.second : m.closed) |= to ? bit : 0;
    Set("Controller", kPartsKey, hudparts::Write(m));
}
static int LineOfEntry(int entry)
{
    for (size_t i = 0; i < g_stood.size(); ++i)
        if (g_stood[i].entry == entry)
            return static_cast<int>(i);
    return kNone;
}

// The open page's lines made again: its entries (a tab's), then the choices that stand on it
static void Make()
{
    g_made = true, g_madeAt = Bus() ? Bus()->Generation() : 0, g_madeFor = 0;
    g_lines.clear(), g_stood.clear();
    g_card = g_at == kCard;
    if (g_at < uimeta::kTabCount)
        g_tab = g_at;
    if (g_at < uimeta::kTabCount || g_card)
        BuildEntries();
    else
        g_entries.clear();
    for (size_t i = 0; i < g_entries.size(); ++i)
    {
        const bool parts = g_entries[i].key == kPartsKey;
        // (a part with a row of its own: over the list, always in sight, and not in the list again: one switch, OW 2427)
        for (int k = 0; parts && k < hudparts::kCount; ++k)
            if (hudparts::kParts[k].alone)
                g_lines.push_back(PartLine(k)), g_lines.back().indent = false, g_stood.push_back({-1, -1, k});
        g_lines.push_back(LineOf(g_entries[i])), g_stood.push_back({static_cast<int>(i)});
        if (!parts)
            continue;
        const bool open = g_partsOpen && !g_lines.back().off;
        g_lines.back().value = open ? L"CLOSE LIST" : L"OPEN LIST";
        for (int k = 0; open && k < hudparts::kCount; ++k)
            if (!hudparts::kParts[k].alone)
                g_lines.push_back(PartLine(k)), g_stood.push_back({-1, -1, k});
    }
    int late = 0;
    std::string lateWhy;
    for (int h = 0; Live() && h < Live()->Heads(); ++h)
    {
        if (PageOf(h) != g_at)
            continue;
        std::wstring whose; // (a head for each mod's: it names the mod)
        for (const int c : ChoicesUnder(h))
        {
            if (!Live()->Offered(c, -1))
                continue;
            const Line l = LineOf(c);
            if (l.mod != whose)
            {
                Line o;
                o.look = Look::Head, o.name = Widen(Live()->HeadName(h)), o.mod = whose = l.mod;
                g_lines.push_back(o), g_stood.push_back({});
            }
            g_lines.push_back(l), g_stood.push_back({-1, c});
        }
        late += LateOnes(h, lateWhy);
    }
    if (late)
    {
        Line l;
        l.id = "choices_late", l.name = Widen(LateName(late).c_str()), l.value = L"NOT AVAILABLE", l.state = kLateWord, l.help = Widen(lateWhy.c_str()), l.off = true;
        g_lines.push_back(l), g_stood.push_back({});
    }
    if (const int at = g_capturing ? LineOfEntry(g_focus) : kNone; at != kNone)
        g_lines[static_cast<size_t>(at)].waits = true;
}

int Tabs() { return uimeta::kTabCount; }
std::wstring Word(int tab) { return tab >= 0 && tab < uimeta::kTabCount ? Widen(uimeta::kTabs[tab].label) : L""; }

bool Open(int page)
{
    if (g_open || g_on)
        return g_on;
    g_on = true, g_card = false, g_modal = Modal::None, g_capturing = false, g_toastTime = 0;
    g_fileWrites.clear();
    TakeSnapshot();
    Enter(page);
    return true;
}
bool Opened() { return g_on; }
int Page() { return g_at; }
void Enter(int page)
{
    g_at = page, g_focus = 0, g_capturing = g_partsOpen = false, g_goes = kNone;
    Make();
}
void Close(bool keep)
{
    if (!g_on)
        return;
    huddoor::BindsClose();
    if (!keep)
        RevertTab();
    SaveChanged(keep);
    g_on = g_capturing = g_card = false, g_modal = Modal::None;
    g_lines.clear(), g_stood.clear();
    Log("options: closed (%s)", keep ? "kept" : "reverted");
}

bool CardDue() { return g_cardDue; }
void CardTaken()
{
    g_cardDue = false;
    if (std::string why; g_cardStamps && !settings_reset::StampCardSeen(DllDir().c_str(), why))
        Log("settings: %s; the old file stands, the card shows at the next start too", why.c_str());
    g_cardStamps = false;
}
const char* StartSays() { return g_startSaysTime > 0 && !g_open && !g_cardDue && !g_card ? g_startSays.c_str() : nullptr; }
void StartSaid()
{
    g_startSaysTime = 0;
    if (g_toldOwed)
        StampTold();
}
std::wstring CardTitle() { return Widen(uimeta::kCardTitle); }
std::wstring CardLead() { return Widen(uimeta::kCardLead); }
std::wstring CardWarning() { return Widen(uimeta::kCardWarning); }
bool SetsSubtitles(int page) { return page == kCard || (page >= 0 && page < uimeta::kTabCount && !strcmp(uimeta::kTabs[page].id, "subtitles")); }
bool Sample(const SampleBox& in, subsbox::Line& line, bool& box, bool largest)
{
    if (!SubtitlesHead() || HeadStateOf(*SubtitlesHead()) != Head::Enabled)
        return false;
    const bool colors = atof(Get("Subtitles", "speaker_colors").c_str()) != 0;
    const int size = largest ? static_cast<int>(std::size(subsbox::kSizes)) - 1 : atoi(Get("Subtitles", "size").c_str());
    line = subsbox::SampleLine(static_cast<float>(fl::ScreenHeight()), in.x0, in.y0, in.x1, in.y1, size, atoi(Get("Subtitles", "speaker_names").c_str()),
                               colors ? SampleSpeakerColor() : 0x8DDB85, atoi(Get("Subtitles", "text_color").c_str()) == 1 ? 0xFFF04A : 0);
    box = atof(Get("Subtitles", "box_behind").c_str()) != 0;
    return true;
}

const std::vector<Line>& Lines()
{
    if (g_on && (!g_made || (Bus() && Bus()->Generation() != g_madeAt) || g_madeFor > 0.5f)) // (what another hand or the game changes without the bus)
        Make();
    return g_lines;
}
bool Changed() { return g_on && HasChanges(); }
void Keep()
{
    SaveChanged(true);
    TakeSnapshot();
    g_made = false;
}
void Revert()
{
    RevertTab();
    SaveChanged(false);
    TakeSnapshot();
    g_made = false;
}
void Defaults()
{
    if (g_at < uimeta::kTabCount || g_at == kCard)
        ResetTab();
    const PlayersWrite mark;
    for (const Stood& s : g_stood)
        if (s.choice >= 0)
            BusSet(kChoices, Live()->Id(s.choice), kAsInstalled);
    g_made = false;
}
bool MayReset(int line) { return line >= 0 && line < static_cast<int>(g_lines.size()) && g_lines[static_cast<size_t>(line)].changed && !g_lines[static_cast<size_t>(line)].off; }
bool ResetLine(int line)
{
    if (!MayReset(line))
        return false;
    const PlayersWrite mark;
    const Stood s = g_stood[static_cast<size_t>(line)];
    if (s.choice >= 0)
        BusSet(kChoices, Live()->Id(s.choice), kAsInstalled);
    else if (s.part >= 0)
    {
        hudparts::Mask m = PartsNow();
        const uint32_t bit = 1u << s.part;
        m.off &= ~bit, m.closed &= ~bit, m.second &= ~bit;
        Set("Controller", kPartsKey, hudparts::Write(m));
    }
    else if (s.entry >= 0)
        (void)ResetEntry(g_entries[static_cast<size_t>(s.entry)]);
    Log("options page: %s back to its default", g_lines[static_cast<size_t>(line)].id.c_str());
    g_made = false;
    return true;
}

Asks Act(int line, int dir)
{
    g_goes = kNone;
    if (line < 0 || line >= static_cast<int>(g_stood.size()))
        return Asks::No;
    const Stood s = g_stood[static_cast<size_t>(line)];
    g_made = false;
    if (s.choice >= 0)
    {
        const std::vector<int> all = ValuesOf(s.choice);
        const int n = static_cast<int>(all.size()), at = static_cast<int>(std::find(all.begin(), all.end(), ValueOf(s.choice)) - all.begin());
        if (n)
            SetChoice(s.choice, all[static_cast<size_t>(at >= n ? 0 : ((at + (dir < 0 ? -1 : 1)) % n + n) % n)]);
        return Asks::No;
    }
    if (s.part >= 0)
        return ActOnPart(s.part, dir), Asks::No;
    if (s.entry < 0 || s.entry >= static_cast<int>(g_entries.size()) || g_entries[static_cast<size_t>(s.entry)].kind == Entry::Header)
        return Asks::No;
    if (g_entries[static_cast<size_t>(s.entry)].key == kPartsKey && !Dimmed(g_entries[static_cast<size_t>(s.entry)]))
        return g_partsOpen = dir ? dir > 0 : !g_partsOpen, Asks::No;
    g_focus = s.entry, g_modal = Modal::None;
    ActOnRow(g_entries[static_cast<size_t>(s.entry)], dir);
    const Modal asks = g_modal;
    g_modal = Modal::None;
    g_goes = g_focus != s.entry ? LineOfEntry(g_focus) : kNone;
    if (asks == Modal::Layout) // (the bindings screen did not open)
        Toast("The bindings cannot be shown now.");
    return asks == Modal::ResetEverything ? Asks::ResetAll : asks == Modal::DisableController ? Asks::DisableController : Asks::No;
}
void Yes(Asks asked)
{
    if (asked == Asks::ResetAll)
        ResetEverything();
    else if (const uimeta::Row* head = uimeta::FindRow("mod_controller"); asked == Asks::DisableController && head)
        ActHead(*head, false, -1, true);
    g_made = false;
}
void SetShare(int line, float share)
{
    const int i = line >= 0 && line < static_cast<int>(g_stood.size()) ? g_stood[static_cast<size_t>(line)].entry : -1;
    if (i < 0 || g_entries[static_cast<size_t>(i)].kind == Entry::Header)
        return;
    const Entry& e = g_entries[static_cast<size_t>(i)];
    if (e.meta->kind == uimeta::Slider && !Dimmed(e) && !ParentOff(e))
        SetSliderValue(e, e.meta->min + std::clamp(share, 0.0f, 1.0f) * (SliderMax(e) - e.meta->min)), g_made = false;
}
bool Listens() { return g_on && g_capturing; }
void Heard(int vk)
{
    if (vk)
        CaptureKey(vk);
    else
        g_capturing = false;
    g_made = false;
}
int Goes() { return g_goes; }
std::wstring Said() { return g_toastTime > 0 ? Widen(g_toast.c_str()) : Widen(OwedWords().c_str()); }
void Step(float dt) { g_toastTime -= g_on && g_toastTime > 0 ? dt : 0, g_madeFor += dt; }
} // namespace kit
} // namespace options_page
