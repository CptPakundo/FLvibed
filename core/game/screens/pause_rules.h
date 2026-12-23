// FLvibed - the pause menu's rules (NN_Pause as a page, audit 176_ U1), pure: which codes the game builds, when it offers
// Save, when its opener refuses, which code a press may run, and the Escape path. Every rule is the game's, read in
// Freelancer.exe (HDE 0.7.1) and cited where it stands (docs\game\menus.md).
// No game include: core\game\screens\pause_screen.cpp reads the game's values into them; tests\unit\pause_rules_test.cpp holds them.
#pragma once

namespace pauserules
{
// The action codes at NN_Pause +0x360 + 4 * i (the box at +0x338 + 4 * i), run by 0x4A7210 thiscall(code) from the window's
// own handler PauseMessage 0x4A7130 (msg 0x26, the clicked box).
enum Code : int
{
    kResume = 1,   // 0x42D6F0(0), the cursor back, hide, delete
    kSave = 2,     // 0x488970(2): NN_LoadSave in save mode
    kLoad = 3,     // 0x488970(1): NN_LoadSave in load mode
    kOptions = 4,  // NN_Preferences
    kQuit = 5,     // NN_Confirm with text 0x75B; YES = PauseMessage's 0x3006 branch: USER_EXIT_GAME 0xC5
    kLeave = 6,    // multiplayer: 0x564B10(2), then 0x5763B0(0xC5, 0), then the Resume sequence
    kNewServer = 7 // multiplayer: 0x564B10(3), then NN_Confirm with 0x76B
};
constexpr int kSlots = 5; // PauseMessage compares the clicked box with five slots (this[0xCE + i], i < 5)

// The Escape path out of the open menu (read 17 Nov 2026, audit 176_ U1): PauseInitElements 0x4A6BA0 registers the window's
// key handler at +0x32C (vtable 0x5D4614, set by the constructor at 0x4A7772) for the commands 0x11, 0x0F and 0x14
// (USER_CANCEL, Escape) through 0x5760D0 (0x4A7025..0x4A703B); HandleKey 0x576410 asks the handlers newest first, so this one
// answers before the key dispatcher's 0x5B2440 (whose 0x14 opens the menu). Its entry 0x4A7070 runs 0x4A7210(1) on each of
// the three and returns 1 (handled): Escape is code 1, Resume, the same call as the Resume button.
constexpr int kCancelCode = kResume;

// Save is offered (0x4A6BA0 at 0x4A6CD0..0x4A6CE7): single player, docked (DockedBaseId != 0) and no scene running (ScriptsIdle).
inline bool SaveAllowed(bool singlePlayer, bool docked, bool scriptsIdle) { return singlePlayer && docked && scriptsIdle; }

// The codes the game builds, in its order (0x4A6BA0): single player 1 2 3 4 5 with Save, else 1 3 4 5; multiplayer 1 6 7 4 5.
// Writes at most kSlots into `out`; returns the count.
inline int ContextCodes(bool singlePlayer, bool saveAllowed, int* out)
{
    static const int spSave[] = {kResume, kSave, kLoad, kOptions, kQuit};
    static const int spNoSave[] = {kResume, kLoad, kOptions, kQuit};
    static const int mp[] = {kResume, kLeave, kNewServer, kOptions, kQuit};
    const int* c = !singlePlayer ? mp : saveAllowed ? spSave : spNoSave;
    const int n = !singlePlayer || saveAllowed ? 5 : 4;
    for (int i = 0; i < n; ++i)
        out[i] = c[i];
    return n;
}

// Why the opener 0x4A75C0 (Escape's path when no menu is up) does nothing (82c 2a), in its order; None: it opens.
enum class OpenRefusal : int
{
    None = 0,
    UiBusy,       // [0x67DCC8] set (the NavBar busy)
    Modal,        // 0x42D730(): the pause count [0x667D54] > 0 (another modal window holds it; multiplayer too)
    WorldLoading, // [0x668761] set (the world-loading routine 0x5588A0)
    NoPlayer,     // the cursor shown, no base (PlayerBase & 0x3FFFFFFF == 0) and no player object (GetPlayerIObj() == 0)
    AlreadyOpen,  // 0x59D9C0("NN_Pause") finds one
};
struct OpenGates
{
    bool uiBusy = false;
    int pauseCount = 0;
    bool worldLoading = false;
    bool cursorShown = false;
    unsigned playerBase = 0;
    bool playerObject = false;
    bool menuOpen = false;
};
inline OpenRefusal OpenRefused(const OpenGates& g)
{
    if (g.uiBusy)
        return OpenRefusal::UiBusy;
    if (g.pauseCount > 0)
        return OpenRefusal::Modal;
    if (g.worldLoading)
        return OpenRefusal::WorldLoading;
    if (g.cursorShown && (g.playerBase & 0x3FFFFFFFu) == 0 && !g.playerObject)
        return OpenRefusal::NoPlayer;
    if (g.menuOpen)
        return OpenRefusal::AlreadyOpen;
    return OpenRefusal::None;
}
inline const char* OpenRefusalName(OpenRefusal r)
{
    switch (r)
    {
    case OpenRefusal::None: return "none";
    case OpenRefusal::UiBusy: return "ui busy";
    case OpenRefusal::Modal: return "a modal window holds the pause count";
    case OpenRefusal::WorldLoading: return "world loading";
    case OpenRefusal::NoPlayer: return "no base and no player ship";
    case OpenRefusal::AlreadyOpen: return "already open";
    }
    return "?";
}

// Why a press of `code` is refused (0: it may run). The window's own slots decide (a code the window did not build has no
// button, so the game cannot run it); beside them the mode's own rule: Save only where the game offers it (a Save slot
// standing after the context changed is still the window's, but the game would not build it now), the multiplayer codes
// only in multiplayer, Save / Load only in single player.
enum Refusal : int
{
    kMay = 0,
    kNoSlot = 1,       // the window has no button with that code
    kSaveNotNow = 2,   // Save outside single player, docked, ScriptsIdle
    kWrongMode = 3,    // a multiplayer code in single player or a single-player one in multiplayer
};
inline int CodeMay(const int* codes, int n, int code, bool singlePlayer, bool saveAllowed)
{
    bool slot = false;
    for (int i = 0; i < n && i < kSlots; ++i)
        slot |= codes[i] == code;
    if (!slot)
        return kNoSlot;
    const bool mpOnly = code == kLeave || code == kNewServer, spOnly = code == kSave || code == kLoad;
    if ((mpOnly && singlePlayer) || (spOnly && !singlePlayer))
        return kWrongMode;
    if (code == kSave && !saveAllowed)
        return kSaveNotNow;
    return kMay;
}

inline const char* CodeName(int code)
{
    switch (code)
    {
    case kResume: return "resume";
    case kSave: return "save";
    case kLoad: return "load";
    case kOptions: return "options";
    case kQuit: return "quit";
    case kLeave: return "leave";
    case kNewServer: return "newserver";
    }
    return "?";
}
} // namespace pauserules
