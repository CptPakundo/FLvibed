// FLvibed - the per-frame UI trace (test aid, debug verb `uitrace`; the bench's transition watcher, audit 321_ B1, and the reference format
// the native classic model is proven against, audit 326_ section 4 level 1; tools\bench\README.md "The transition watcher"). While armed
// it writes, once a frame at the end of core's under-HUD pass - after every FLvibed hide of that frame and right before the game's UI pass
// draws (docs\game\README.md 0x59E300) - the game's control tree as the UI pass will see it, each control's full record: address, parent,
// vtable (its kind), state byte (+0x6C), drawn (state bit 1 on it and on every parent up to its root), its own art / model handle (+0x84: -1
// = the art taken away, uiskin.h), layer (+0x70: the UI pass's sort key with the depth, the translation's z), help id (+0xCC), projected
// screen rectangle, position (+0xA8), box (+0xB4), frame matrix (+0x3C, 3 x 3 then the translation), a rich text's own box (VtText
// +0x348..+0x35C, pixels), name; for text controls (VtTitleText, VtTextEdit) the string, the font entry, its fixed height and the colour.
// The file is delta coded: a full list at the start, then per frame only what changed. Nothing runs while it is not armed.
//
// The file (EXE\<name>, default uitrace.txt; format in tools\bench\README.md "The trace file"):
//   uitrace 2 qpcfreq=<ticks per second> screen=<w>x<h>
//   F <frame> <qpc> <game-thread cycles since the last frame>     one a frame
//   M <text>                                                      a mark (`uitrace mark <text>`), before its frame's lines
//   + <ctl> <parent> <vt> <state> <drawn> <numbers> <name>         a control seen first (or another at a freed address)
//   ~ <ctl> <state> <drawn> <numbers>                              a control whose numbers changed
//     <numbers> = <art> <layer> <hint> <x0> <y0> <x1> <y1> <px,py,pz> <bx,by,bz> <m0,..,m11> <tx0,ty0,tx1,ty1>
//   t <ctl> <font entry> <fixed height> <colour> <string>         a text control's text (first seen or changed; \\ \n \r escaped)
//   - <ctl>                                                       a control gone from the tree
//   K <count> | K ?, then <count> lines  T <x0> <y0> <x1> <y1> <string>   HUD 2's text boxes of the frame and the string each
//                                                                  drew (OverlayBegin / OverlayEnd; the string since E1, audit 332_),
//     then  P <kind> <x0> <y0> <x1> <y1> <alpha %>                 the rest of HUD 2's drawing: plates (P), shapes (S), glyphs (G),
//                                                                  icons (I), arcs (A), each by its box (E1)
// Rectangles are screen pixels; "? ? ? ?" when the control does not project. Not in the record (not read yet): a rich text's string (its
// node list, +0x48C), a font's face, a model's file name.
#pragma once
#include "common.h"

#include <istream>
#include <string>

namespace uitrace
{
// From core's under-HUD pass, last (coreframe::OnRenderUnderHud): one frame's record while armed.
void Frame();
// `uitrace <frames> [file]` arms (at most 200000 frames; the file a bare name in EXE\), `uitrace mark <text>`, `uitrace stop`,
// `uitrace` = the state. Test aid only: nothing player-facing reads it.
std::string Command(std::istream& in);
// Around core's overlay pass (coreframe::OnRenderOverlay, first and last): while armed, the draw kit's recorder (hud2_kit.h Record) takes the
// boxes of HUD 2's texts drawn in that pass, written as `K <count>` and `T <x0> <y0> <x1> <y1>` lines after the frame's tree lines when they
// changed (a marquee's text left out); `K ?` when another test recorder (`page texts`) held the kit in the pass.
void OverlayBegin();
void OverlayEnd();
// Closes an armed trace (logic unload).
void Stop();
} // namespace uitrace
