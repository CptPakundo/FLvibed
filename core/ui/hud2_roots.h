// The registry of the game's flight roots (modules\hud\docs\UI_HUD2_SKIN.md 3.1, the HUD 2 inputs record 3, private): one row per native root, so nothing
// native reaches the screen by default and nothing wanted goes by accident. Each row says hide, keep, keep the root with its art gone, or
// hidden with a home that says the same thing in HUD 2. A root with no row stays visible and is logged: a true deny would blank
// brackets, the banner and waypoints. Pure: hudvis.cpp walks the game's roots against it, winplates.cpp Rescan takes none of
// them for a window, whatever button stands in it (HUD_Target's TargetCloseButton); tests\unit\hud2_roots_test.cpp holds the rules.
#pragma once
#include <cstring>

namespace hudroots
{
enum Action : int
{
    Hide,      // hidden while HUD 2 shows
    Keep,      // stays the game's, on purpose
    KeepNoArt, // the root stays (a window lives under it), its art goes
    Home       // hidden: HUD 2 says the same thing in `home`
};

struct Row
{
    const char* name;
    Action action;
    const char* home; // where HUD 2 carries it, "" none
};

inline constexpr Row kRows[] = {
    {"HUD_Maneuvers", Hide, ""},
    {"HUD_Target", Hide, ""},
    {"HUD_ContactList", Hide, ""},
    {"HUD_Status", Hide, ""},
    {"HUD_Core", Hide, ""},
    {"HUD_CruiseProgress", Hide, ""}, // (its keep rule: the disrupted cruise line's seconds)
    {"HUD_DamageIndicator", Hide, ""},
    {"MsgWin", Hide, ""},
    {"NN_MainButton", KeepNoArt, ""},
    {"Targetable_Objects", Keep, ""},
    {"HUD_Waypoint", Keep, ""},
    {"NN_GroupControl", Keep, ""},
    {"BriefingParentWindow", Keep, ""},
    {"LoadingProgressBar", Keep, ""},
    {"MissionObjectiveWindow", Keep, ""},
    {"CommText", Keep, ""},
    {"Rollover", Keep, ""},
    {"ToolTip", Keep, ""},
    {"FLvibedHud2Hotspots", Keep, ""},
    {"NN_ArrivalText", Home, "the nav's place line"},
    {"MissileAlert", Home, "the MISSILE INCOMING card and the ring's chevrons"},
    {"RadiationAlert", Home, "the nav's amber line"},
    {"TrailAlert", Home, "the ring's tail mark"},
    {"LagAlert", Home, "the nav's small word"},
};

// Below the kept `Targetable_Objects`: its parts by what HUD 2 does with them (6.10). The child alerts have rows above; `ReticleRangeText` keeps drawing what the
// mute leaves: off-screen names, group names.
inline constexpr Row kTargetParts[] = {
    {"corners", Home, "the targeting display's caret"},
    {"label", Home, "the targeting display's words"},
    {"bars", Home, "the targeting display's bars"},
};

// The kept `CommText` (the game's comm window) under a HUD 2 page goes as under a modal menu (GitHub issue 89): kept only
// while no page stands (`pageOn`: pagerun::Standing). hudvis.cpp's keep rule for the row.
inline bool CommKept(bool pageOn) { return !pageOn; }

// The hidden `MsgWin` (the chat window) is kept while the player types (`typing`: the chat input CTID shown), unless S2's switch
// `hideTyping` is on (the TEST ONLY verb `hudoff chat`). hud2.cpp kCarried hides it over this rule while HUD 2's typing box stands:
// text typed over the pad keyboard's path still reaches CTID then (held world, SaveG004, 9 Dec 2026; a real keyboard not checked). hudvis.cpp's keep rule for the row, read by Apply and HideChat alike.
inline bool ChatKept(bool typing, bool hideTyping) { return typing && !hideTyping; }

// The NeuroNet box's children by name (`NN_MainButton`, built by 0x45B8F0): a window's switch button `NN<name>Button` (the box is
// kept while one shows), and its art, `NNBackground` and the icons `NN<name>ButtonRoot` (hidden while the box is kept). hudvis.cpp
// caches them by address; a load frees the box and builds the new one in the same blocks, so a cached address is checked by
// these names before it is read or written (audit 282_: "NNNavmapButtonRoot is open" was read through a cached switch's address).
inline bool NNSwitchName(const char* n)
{
    const size_t len = n ? strlen(n) : 0;
    return len > 8 && strncmp(n, "NN", 2) == 0 && strcmp(n + len - 6, "Button") == 0;
}
inline bool NNArtName(const char* n)
{
    const size_t len = n ? strlen(n) : 0;
    return len && (strcmp(n, "NNBackground") == 0 || (len > 10 && strcmp(n + len - 10, "ButtonRoot") == 0));
}

// A flight's first frames (a cutscene's end, a launch, a load): the game flies at once, HUD 2 only after the frame's mode has counted (3 frames) and
// the worker has made its frame (20 to 40 ms), and in between the game's own marks, its crosshair and the subtitles' older look showed (the maintainer's
// test, 21 Dec 2026, the Donau's end). While this gap is open nothing of them is drawn. It closes with HUD 2's first frame, with the flight, or, whatever
// keeps HUD 2 away, after kGapMost: the game's pieces are then the game's again by the rules above. Its marks are off through a scene of the flight
// already (MarksOff): the flight's first frame draws them with what stood the frame before.
inline constexpr double kGapMost = 1.0; // seconds
struct FlightGap
{
    bool flying = false, drew = false, scene = false;
    double from = 0;
    bool Open(double now) const { return flying && !drew && now - from < kGapMost; }
    bool MarksOff(double now) const { return scene || Open(now); }
    // each UI pass, before the game draws its HUD; `flight`: the game flies now, HUD 2 selected and not stood down; `inScene`: the same, its camera a scene's
    bool Step(bool flight, bool inScene, double now)
    {
        if (flight && !flying)
            drew = false, from = now;
        flying = flight, scene = inScene;
        return Open(now);
    }
    // HUD 2 drew a frame of this flight: whole, its marks too (`marks`), it closes the gap. Of `rowsOnly` (h2::Given::bars) under a scene's
    // `letterbox` still going the gap stays: no marks are drawn and the lines are not its own yet. With the HUD hidden by the player
    // (rowsOnly, no letterbox) no marks will come, and the game draws none of its own: closed
    void Drew(bool rowsOnly, bool letterbox, bool marks) { drew = drew || (rowsOnly ? !letterbox : marks); }
};

inline const Row* Find(const char* name)
{
    if (!name)
        return nullptr;
    for (const Row& r : kRows)
        if (strcmp(r.name, name) == 0)
            return &r;
    return nullptr;
}

inline const char* ActionName(const Row* r)
{
    if (!r)
        return "unknown";
    switch (r->action)
    {
    case Hide: return "hide";
    case Keep: return "keep";
    case KeepNoArt: return "keep, art hidden";
    case Home: return "home";
    }
    return "?";
}
} // namespace hudroots
