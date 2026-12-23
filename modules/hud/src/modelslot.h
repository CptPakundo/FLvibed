// The model slot (audit 70b F7, from the model probe of 48_): a page asks "draw this ship's or item's 3D model in this
// rectangle", each frame it wants it, and the slot does the rest: its own mesh holder, camera and lights, the draw in HUD 2's
// pass under the game's UI (so the page's own text and frames draw over it), only inside the rectangle, nothing while the
// model is not loaded, and every holder freed when the page stops asking, over a save load, a base or system change, a device
// Reset, HUD 2 leaving, the module's stop and the logic's reload. Up to 12 models at once. No page type in here: a page
// knows only Model, its key and Status. How a page asks: modules\hud\docs\UI_HUD2_SKIN.md section 8.
#pragma once
#include "modelslot_rules.h"

#include <string>

namespace modelslot
{
// What a page asks for, each frame it wants the model drawn.
struct Model
{
    const char* file = nullptr; // the model's file under DATA, as the game's ini names it (a ship's or an item's DA_archetype)
    Rect rect;                  // back-buffer pixels; drawn only when it lies wholly inside the screen and `clip`
    Rect clip;                  // the page's own clip (a list's area); w 0 = the screen only
    float yaw = 0, pitch = 0;   // radians; pitch about the screen's horizontal axis (its sign not yet judged in game)
    float spin = 0;             // radians a second added to yaw while it shows (0.8: the experiment's turn, about 46 degrees a second)
    float fill = 0.6f;          // the bounds' radius over half the rectangle's smaller side (0.6 fits a whole ship: 48_ 4)
    float fov = 25.0f;          // the camera's vertical half angle, degrees (the ship view's +0x4B4)
    unsigned flags = 0x300;     // the renderer's flags (the ship view's)
    int ambient = 0;            // the ambient light 0..255 (the ship view's is black: its three lights light the model)
};

// A page's ask for `key`'s model this frame (KeyOf(page, row)), from any pass of the game's thread: drawn at the next pass.
// A key not asked for half a second gives its holder and its place back. False: no file, or all 12 places taken.
bool Show(unsigned key, const Model& m);
// The page closes: the key's holder freed at the next pass.
void Drop(unsigned key);

enum class Status
{
    None,    // not asked (or given back)
    Pending, // asked, not loaded yet: the page draws its flat fallback (an icon or text: 48_ 6)
    Ready,   // drawn at the last pass
    Hidden,  // loaded, but its rectangle was off the screen or out of the clip at the last pass
    Failed,  // the file did not load (or a draw faulted): the flat fallback stays
};
Status StatusOf(unsigned key);

// HUD 2's pass under the UI (hud2_entry UnderBegin): loads, draws and frees what was asked. Nothing at all when nothing is.
void Pass();
// The comm head's (h2_head.cpp): the game's viewport and culling as they are now, and, after the game's own 3D draw of the
// head, its states put back as after a slot's draw (Z off, the UI camera, no lights) with that viewport and that culling (read
// in a held world, 10 Dec: none, 1, before it; 2 after a head with no noise over it). False: a symbol or a fault.
struct View
{
    int vp[4] = {}, cull = 0;
};
bool ViewNow(View& v);
bool ViewBack(const View& v);

// ---- The engine's draw of a model with a camera of our own: ONE way, shared by the slots and the live ships (h2_livecells.cpp).
// Each call is guarded alike: any fault in the engine's code is caught and gives false. A STATE fault (the camera or lamps
// made, the flush, the game's states put back) stops the caller's drawing until a reload, since what the engine was left with
// is not known (the slots' g_broken, the live ships' latch); a fault in one model's draw (RenderOne, the wash) fails only that
// model, its states put back as after any draw. Facts: docs\game\bases.md "A model drawn with no game control", "A live
// object's model drawn again".
struct Engine
{
    void *engine = nullptr, *pipe = nullptr, *rend = nullptr; // DALib's Engine, Pipeline, Renderer
    void** batch = nullptr;                                   // DALib's material batcher (null: Flush is false)
};
bool EngineNow(Engine& e); // false: a symbol did not resolve, or the engine is not made yet
// Depth tested (less or equal) and written, through the engine's own state cache (h2_menus_create.cpp: a body drawn without its window)
bool DepthOn(const Engine& e);
bool DepthClear(const Engine& e, const int box[4]); // the depth of left, top, right, bottom (px of the viewport set) as with nothing drawn
constexpr int kMostLamps = 3;
// Directional lights the engine's list holds BY ADDRESS: in static storage only, never freed (the game's deleting destructor
// would free them to its heap); `made` counts those the engine knows, lamp by lamp, so LampsDrop takes out each of them.
struct Lamps
{
    alignas(16) unsigned char obj[kMostLamps][0xC8];
    void* list[kMostLamps] = {};
    int made = 0;
};
bool LampsMake(Lamps& l);                                                      // every one, as the ship view's ctor makes them
bool LampSet(Lamps& l, int i, const float dir[3], const unsigned char rgba[4]); // its direction (the negated unit vector) and colour
bool LampsOn(Lamps& l, int n, void* camera, unsigned char ambient);             // the list cleared, the ambient, the first n lit
bool LampsDrop(Lamps& l);                                                       // out of the engine's list (before the DLL unloads)
// A camera object: 0x100 bytes, aligned, made once (no destructor, nothing registered)
bool CameraMake(unsigned char* camera);
bool CameraClip(unsigned char* camera, float nearZ, float farZ);
// The rectangle (inclusive), then the vertical half angle (so it holds for every rectangle's shape), the viewport, the
// rectangle's depth cleared when asked, the projection, and depth on (tested less or equal, written)
bool CameraAim(const Engine& e, unsigned char* camera, const int rect[4], float fov, const char* name, bool clearDepth);
// One model of an owner's own beside the slots (the dealer's hardpoint camera: h2_dockcam.cpp): `holder` is kHolderSize zeroed
// bytes the owner keeps still while it holds; the file as the game's ini names it, under DATA. Free is harmless a second time.
constexpr int kHolderSize = 0x28;
bool HolderLoad(unsigned char* holder, const char* file, int& instance);
// A holder for one material file instead (baseinfo::MaterialFiles): held before the models that use it are loaded, freed after them
bool HolderMaterials(unsigned char* holder, const char* file);
bool HolderFree(unsigned char* holder);
// The slots' own rule for it, asked every frame it is drawn: the world is another than at the last ask (a load, a base, a device Reset,
// another screen, the frames stopped: modelslot_rules.h Changed), so the holder is to be freed and loaded again. `kept`: the owner's
bool WorldChanged(World& kept);
// an instance put in the world: nine floats by rows, then its place
bool Place(const Engine& e, int instance, const float xf[12]);
// Renderer vt[0x1C]: the instance (with its children unless flags has 0x2000), its level picked by distance x factor (flags 0x8)
bool RenderOne(const Engine& e, unsigned char* camera, int instance, float factor, unsigned flags);
// DALib's material batcher (Shading.dll FlushAll): what waits in it is drawn now, under the camera and target of now. Only a
// draw into a target of OUR own flushes (h2_livecells, before the target goes back); the slots draw into the game's back buffer
// in its own pass, whose flush is the game's: DrawOne has none, and needs none
bool Flush(const Engine& e);
// Every holder freed now, the asks kept (HUD 2 leaving, a fault's give-back): `why` goes to the log.
void Release(const char* why);
// The module stops or the logic reloads: every holder freed, the lights out of the engine's list, the asks forgotten.
void Shutdown();

// Tests (the model probe's state line): what the slots hold and what the last passes cost.
struct Stats
{
    int used = 0, held = 0, drawn = 0, faults = 0;
    unsigned loads = 0, frees = 0, failures = 0, refused = 0, passes = 0, releases = 0;
    double usLast = 0, usAvg = 0, usMax = 0; // the pass's CPU time while it drew, microseconds
    long frames = 0;                         // passes that drew since the last ResetCost
    bool symbols = false;                    // every signed symbol resolved
    bool vpSame = true;                      // the viewport read back as before every pass
    int vpBefore[4] = {}, vpAfter[4] = {}, d3dAfter[4] = {};
    const char* lastWhy = "-"; // the last release's reason
    std::string why;           // the last refusal or fault
};
const Stats& GetStats();
void ResetCost();
// One slot's load: its handle (-1 none), its load time and its bounds (Engine vt[0x88] A, B); false: not asked.
bool SlotInfo(unsigned key, int* handle, double* loadMs, float boundsA[4], float boundsB[4], float* distance);
} // namespace modelslot
