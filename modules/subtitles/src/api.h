// Interface between the subtitles module's host (in FLvibed.dll: hooks, D3D capture, debug channel) and its
// logic (subtitle data, timing, layout, drawing). In the dev build the logic is in FLvibedLogic.dll, rebuilt
// and hot-reloaded while the game keeps running; in the release build it is linked into FLvibed.dll (core\loader.h).
#pragma once
#include "common.h"
#include "hud_bus.h"
#include "settings_bus.h"

// The host and the logic always match exactly (core\loader.h kLogicApiVersion, bumped with any change here): a new host
// function is simply a new field, called without a version check.

// Logic DLL API version, checked by the host when loading the logic DLL (v5: OnHudPart, v6: OnManeuverLayout).
constexpr u32 kImplApiVersion = 7;

struct HostApi
{
    const char* dllDir; // directory of FLvibed.dll (the game's EXE folder), trailing backslash
    void (*LogWrite)(const char* line);
    void* (*GetD3DDevice)(); // IDirect3DDevice8 used by Freelancer (null until created)
    // v2: live base-room characters (class vtable 0x5CB930: bar patrons, dealers, story characters), oldest
    // first, tracked by detours on their constructor 0x443ED0 / destructor 0x4440C0. Returns the count.
    int (*GetRoomCharacters)(void** out, int max);
    // v3: the DirectShow filter graph (IGraphBuilder*) Movie.dll created for the movie playing, or null.
    void* (*GetMovieGraph)();
    // v4: moves the space HUD's maneuver bar horizontally by dx HUD units (HudShift's group units: the UI camera's x
    // scale in pixels per unit; 0 = where the game / HudShift put it) - its position constants, read when the HUD is
    // built, so it takes effect at the next game load. Idempotent; re-applied over HudShift's own rewrites. False when
    // refused (a symbol unresolved, or the buttons' x is not HudShift's relocated float: the vanilla one is shared).
    bool (*ShiftManeuverBar)(float dx);
    // v5: moves the comm window (the speaker's portrait, its name lines, the generic icon; HudShift's group Comm)
    // vertically by dy HUD units (negative = down; 0 = where the game / HudShift put it), the same way: its position
    // constants, idempotent, re-applied over HudShift's rewrites. False when a symbol did not resolve.
    bool (*ShiftCommWindow)(float dy);
    // v6: the settings bus (core\settings_bus.h): the logic registers its [Subtitles] registry (display.cpp kDefs, the
    // movie keys included) at Init and unregisters at Shutdown, so the options page (controller logic) lists, changes
    // and saves the subtitle settings live.
    const SettingsBus* (*GetSettingsBus)();
    // v7: unused since the Movies module took the intro (modules\movies\src\api.h); it keeps the later fields' places.
    void (*SetIntroOverride)(const char* path);
    // v8: the HUD bus (core\hud_bus.h): where HUD 2 (the controller logic) draws, so the dialogue panel, the chat
    // column, the objective banner and the arrows keep clear; the logic answers with where its panel landed.
    const HudBus* (*GetHudBus)();
    // v9: how many games were loaded since the start: every game load (a save, New Game, the load after a death) loads
    // a fresh Content.dll (docs\game\missions.md "The client's copy of the objectives and save loads"); its loader
    // notification counts one. The first game after the start reuses the Content.dll loaded at the start (no count).
    u32 (*GameLoads)();
    // The cinematic aspect handed back to its owner, the Display module's view fit (core\host\router.h CinemaRefit): true
    // when it wrote it for the current resolution, false when it does not fit the views (the cutscene bars put back the
    // value they found). A new field (no version check): a host without it leaves it null.
    bool (*CinemaRefit)();
};

// A comm (radio message) as Freelancer.exe receives it at 0x4CE000: a voice and up to 16 line ids.
struct CommInfo
{
    u32 from, to;  // sender / receiver object ids
    u32 voice;     // voice id (CreateID of the voice nickname)
    u32 lines[16]; // msg ids
    int count;
    const void*
        record; // the raw record (the offsets read: impl.cpp CommWord / OnComm; ..\..\docs\game\multiplayer.md "Comms")
};

struct ImplApi
{
    u32 version;
    void (*Init)(const HostApi* host);
    void (*Shutdown)();
    void (*OnFrame)(double dt);
    // Debug command (from tools\flsub.ps1); writes a reply.
    void (*Command)(const char* line, char* reply, int replyLen);
    // Called inside Freelancer's UI rendering, before the mouse cursor is drawn (0x41F150): the
    // overlay draws here, under the cursor, inside the game's own scene.
    void (*OnRenderUi)();
    // Called in Present, after the game has drawn the frame: draws the overlay when the UI pass did not
    // run this frame (cutscenes, movies).
    void (*OnPresent)();
    // Called when the D3D device is about to be reset / was reset.
    void (*OnDeviceLost)();
    void (*OnDeviceReset)();
    // Trace / event hooks
    void (*OnComm)(const CommInfo& comm);
    void (*OnVoiceLookup)(u32 voice, u32 msg, void* sound, u32 caller);
    // A sound archetype starts playing (Freelancer.exe 0x428680): story sounds, scene mixes, effects.
    // id = the archetype's nickname id (CreateID of the story_sounds.ini nickname).
    void (*OnSoundStart)(u32 id, const void* archetype, u32 caller);
    // Movies (Movie.dll, before the frame loop runs: the host loads the logic DLL early for them).
    // event 0 = PlayMovie(hwnd, path), 1 = UpdateMovie (each pass of the movie loop), 2 = StopMovie.
    void (*OnMovie)(int event, void* hwnd, const char* path);
    // v5: a HUD indicator part is about to be drawn (exe::HudDrawPart): callerEbp = the caller's ebp (the target indicators'
    // `this` at their call sites), pos = its position in UI camera space. Returns true with `out` set to draw it there
    // instead (the off-screen arrows kept clear of the HUD's panels and the subtitles).
    bool (*OnHudPart)(u32 callerEbp, const void* part, const float* pos, float* out);
    // v6: the game has just laid the maneuver bar out (exe::ManeuverLayout, every frame in flight): the logic may
    // rescale it now, before it is drawn (space_narrow 4).
    void (*OnManeuverLayout)();
    // v7: the player's skip key has just marked the running scenes it skips (exe::SceneKey returned true): their lines go.
    void (*OnSceneSkip)();
};

typedef const ImplApi*(__cdecl* GetImplApiFn)();
