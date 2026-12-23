// The game's comm window (the speaker's live head or its generic icon, top left) placed by its live fields: docs\game\hud.md "The comm window live". The subtitles' panel holds it in
// a slot (modules\subtitles\src\impl\display.cpp), and HUD 2 keeps it under its nav whenever the panel does not hold it (modules\hud\src\hud2_comm.*): no subtitles, no line, no slot.
// Whoever holds it this frame says so by Put; the natives are read once, here, so a hand-over between the two never reads the other's place for the game's.
#pragma once
#include "common.h"

namespace commwin
{
// The window's place as the game (or HudShift) set it, read while nothing has moved it.
struct Natives
{
    float pos[3] = {}, size[2] = {}, iconPos[3] = {}; // window centre and size in UI camera space, the icon control's position
};
// A screen square, px; sx, sy: the window's width and height in it (the opening animation: < 1, centred); fs: its outline's size in it.
struct Slot
{
    float x = 0, y = 0, s = 0, sx = 1, sy = 1, fs = 1;
};
// What Place did, for GiveBack and the slot's users.
struct Placed
{
    u32 icon = 0, caption = 0; // the controls moved / hidden (0 = none)
    float w = 0, h = 0;        // the window's size on the screen (smaller while it opens)
    float f = 0;               // its outline's size (px, square, centred)
};

enum class Who : int
{
    None,
    Subtitles,
    Hud
};

u32 Receiver();         // the HUD's comm receiver, 0 outside flight
bool IsOpen(u32 recv);  // its window is open
bool Speaks(u32 id);    // this object is speaking on it now (a window or not; the game's own question, 0x4CC880)
// The open window shows a live head, by the game's own tests (HUD_Receiver::Draw 0x4CD8A0: no cutscene, nav map or trade,
// character detail on and a body built); else its generic icon, or nothing.
bool HeadStands(u32 recv);
// The window is open and the game leaves the head out of it: under the star map and a trade between players (HeadStands' test), an empty frame. Not
// so with the generic icon, which stands on.
bool HeadKeptOff(u32 recv);
// Whose head that is, the game's own for it: the body it keeps for each costume (FEngineCharacterCache, by the message's costume; the channel's,
// Appearance 0x4CB250): the same for the same one each time he speaks. 0: none.
u32 Face(u32 recv);
// The game's own draw of that head - its plate, the head, its noise - over the whole of the target bound now (w x h px, the
// game's screen sw x sh): nothing of the window, its outline or its corners. The camera's rectangle is put back, after a fault
// too; the render states are the caller's to put back. False: no head, a symbol not found, or the draw faulted (the first
// fault logged, all counted).
// The game draws the window's outline first (0x4CC440), and the plate relies on what that leaves: NO CULLING. Not drawing the outline, we
// turn it off ourselves (and empty the light list, as it does): the interface pass leaves it on, and the plate, whose face is turned the
// other way, was not drawn: black behind the head (22 Dec 2026; docs\game\hud.md "The comm head drawn elsewhere").
bool DrawHead(u32 recv, int w, int h, int sw, int sh);
unsigned HeadFaults();
float NativePx();       // the window's size on the screen at its own place, px; 0 unknown
// The window into the slot, the caption hidden (the slot's holder names the speaker): each frame it holds it. False: the natives or the camera do not read, nothing moved.
bool Put(Who who, const Slot& s, Placed& out);
// `who` lets go: the game's place back, if `who` holds it.
void Let(Who who);
// `who` held it within the last frames.
bool HeldBy(Who who);
// A control's position by its own setter (a written +0xA8 would not move an icon button's mesh).
bool SetPosition(u32 ctl, const float* v);

// The window on the screen, px x0 y0 x1 y1, from its win_pos / win_size (UI camera space) and the UI camera's centre (cx0,
// cy0) and scale (kx, ky): Place's own sums turned round (the head renders between the window's corners). False when the
// window stands at no depth in front (z > -0.01) or the camera has no scale.
inline bool ScreenRect(const float pos[3], const float size[2], float cx0, float cy0, float kx, float ky, float out[4])
{
    const float z = pos[2];
    if (!(z < -0.01f) || !(kx * kx >= 1.0f) || !(ky * ky >= 1.0f))
        return false;
    const float cx = cx0 + kx * (pos[0] / -z), cy = cy0 + ky * (pos[1] / -z);
    const float hw = 0.5f * size[0] * (kx < 0 ? -kx : kx) / -z, hh = 0.5f * size[1] * (ky < 0 ? -ky : ky) / -z;
    out[0] = cx - hw, out[1] = cy - hh, out[2] = cx + hw, out[3] = cy + hh;
    return true;
}
// Read only (nothing moved): the open window's rectangle now (ScreenRect of its live fields, wherever its holder put it).
// False while no comm window is open or a field does not read.
bool WindowRect(float out[4]);
// The window's caption control ("CommText"), 0 while no comm window is open (its text: the caller's text read).
u32 Caption();
} // namespace commwin
