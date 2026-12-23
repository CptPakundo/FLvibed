// Access to Freelancer's own UI controls (FlControl tree) for gamepad focus navigation.
#pragma once
#include "common.h"

namespace ui
{
struct Item
{
    uintptr_t ctl = 0;
    uintptr_t root = 0;   // top-level window this control belongs to
    float x = 0, y = 0;   // screen center (pixels)
    float hw = 0, hh = 0; // half extents (pixels)
    float depth = 0;      // camera distance (smaller = closer to the player)
    char name[33] = {};
};

// Project a point in UI camera space to screen pixels. Returns false if behind the camera.
bool Project(float x, float y, float z, float& sx, float& sy);

// All visible, enabled, clickable controls with their screen rectangles.
std::vector<Item> Collect();

// Control currently under Freelancer's cursor (null if none).
uintptr_t Hovered();

// Root window that currently holds Freelancer's keyboard focus (modal windows such as the
// pause menu or the save dialog), if it is one of the roots in `items`; otherwise 0.
uintptr_t ModalRoot(const std::vector<Item>& items);

// Index of the best item in direction (dx, dy) from point (fx, fy), or -1.
int FindInDirection(const std::vector<Item>& items, float fx, float fy, float dx, float dy, uintptr_t exclude);
// TEST ONLY (debug `navplant <ctl hex> | off`): a planted dead end - this control is never a D-pad target, so the focus
// crawler (tools\test\harness\flcrawl.ps1) must report it unreachable. 0 = none (the default; never set by the game).
void SetNavPlant(uintptr_t ctl);
uintptr_t NavPlant();

// Index of the item containing (x, y), or -1.
int FindAt(const std::vector<Item>& items, float x, float y);

const char* ControlName(uintptr_t ctl);
uintptr_t FindControl(const char* name);

// Ask Freelancer which control would be hovered with the cursor at screen pixel (x, y). The game's test shows the hover
// help of what it passes (ui.cpp QuietHelp): `quiet` takes back what this call showed; false leaves it, as the game's own
// hover does (a test aid's stand-in for the hover a background game does not compute).
uintptr_t HitTest(float x, float y, bool quiet = true);
// The hover help (ToolTip, Rollover) off for this frame, the game's way: its timer starts over. `bits`: the state bits
// cleared, 2 its shown bit (the pad's hit test), 3 its update too (the idle rule of modules\hud\src\extras). How many were hidden.
int HideHoverHelp(u8 bits = 2);
// A window of the game's kept from drawing (the top-level control over the named one), by its shown bit (2) alone: its update bit stays, so it
// ticks on and keeps its lines. Called with `hide` before the UI pass and with false after it: the bit is given back once, if this took it and
// the game still runs the window. `st` is the caller's, one per window.
struct DrawHide
{
    uintptr_t ctl = 0; // the window whose bit this took, 0 none
};
void HideDraw(const char* child, bool hide, DrawHide& st);
// The player types into the game's chat line (its input CTID shown). Looked up once a tick, about a frame.
bool ChatInputShown();

// Discover clickable controls by probing Freelancer's own hit test on a screen grid
// (works for every UI class, whatever its internal layout). `step` is in pixels.
std::vector<Item> Probe(float step);

// Clickable controls from both the control tree and hit-test probing, without duplicates.
std::vector<Item> CollectAll();
// CollectAll for per-frame readers, shared: the hit-test probe inside it is ~2800 game hit tests (2.5 ms in a room,
// 7 ms on a dealer at 4K: perf 25 Oct 2026, research\experience\runs\perf_pad_2026-10-25), so it runs again only when
// the tree walk's clickable set (Collect, ~12 us: controls, roots, rectangles) changed - at most every 50 ms then, the
// old refresh rate - else every 2 s (what only the probe sees: front-end lists, covered tree items). A reader that acts
// on the controls right now (a D-pad step, a click) takes CollectAll.
const std::vector<Item>& CollectAllCached();

// True for scrolling list controls (navigated row by row).
bool IsList(uintptr_t ctl);
// Row height and first-row center (screen pixels) of a list control; false if not a list.
bool ListRows(uintptr_t ctl, float& rowH, float& firstRowY);
// The row under the game's cursor as the list itself holds it (+0x7C on both list classes: the data index its click
// handler selects, the scroll position included); -1 when none or not a list.
int ListHoveredRow(uintptr_t ctl);

// Visible top-level windows (roots of the control tree).
std::vector<uintptr_t> VisibleRoots();

// One control's screen rectangle by the same arithmetic Collect uses (its parents' +0xA8 chain, or a parent's / its own
// +0x3C frame), whatever its class and state: the passive panels Collect skips (the Options screen's "big box") can be
// measured. False when the control cannot be read or projects behind the camera.
bool ControlRect(uintptr_t ctl, Item& out);
bool PieceRect(uintptr_t ctl, u32 vt, Item& out); // ... and a text's (`vt` its class), whose size is not in its box
// What each shown control of one top-level window takes of the screen (px), itself with them, one that has no extent left out. One as large
// as the screen is a backdrop, no piece of a window.
enum PieceKind : int
{
    kPieceUnsaid = 0, // its class says nothing of what a press of it does
    kPieceButton,     // one of the game's button classes (VtIconButton, VtFrontButton, VtFrontTextButton): a press acts
    kPieceRow,        // a list's row (VtListRow): a press chooses it
};
struct Piece
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool clicks = false; // it answers a click
    bool shows = false;  // something of it may be drawn: all but an image or an icon button whose drawing +0x84 reads -1 (a bare hot spot)
    int kind = kPieceUnsaid; // what the game's own control is, by its class (the one plate's kind: modules\hud\src\h2\h2_plate.h)
};
void TreePieces(uintptr_t root, std::vector<Piece>& out);
// The game's interface height over the screen's `H` from the UI camera (uiscale.h): exactly 1 where the interface fits the
// screen's height (HD Edition), 1.2 on vanilla 1.1 at 16:10; 1 while the camera cannot be read.
float InterfaceScale(float H);
// A main-menu front button's (VtFrontButton) projected rect: its translation +0x60 and its hit size +0xB4 spanning right
// and down (Collect's rule); false when it is not projectable or has no size.
bool FrontButtonRect(uintptr_t ctl, Item& out);
} // namespace ui
