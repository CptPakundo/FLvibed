// A reference capture of the classic HUD (tools\test\mptest\flmptest_classicref.h; tools\bench\classic\classic_ref.ps1) read back:
// one frame's draw calls as drawer commands (the level-2 replay of audit 326_ section 5), its control records (B1's `+` lines
// with this capture's `h` model lines) and its picture. Pure file reading: no device, no game.
#pragma once
#include "cmd.h"

#include <cstdio>
#include <cstring>

#include <map>
#include <string>
#include <vector>

namespace classic
{
// One control of the capture's dump (B1's record, audit 323_; the capture adds the model file its holder at +0x80 loaded)
struct Control
{
    u32 ctl = 0, parent = 0, vt = 0, state = 0, art = 0, layer = 0, hint = 0;
    bool drawn = false;
    float pos[3] = {}, box[3] = {}, m[12] = {};
    std::string name, model;
    // the pose the engine held for the control's mesh instance (+0x84) at the frame (the capture's `e` line, audit 335_):
    // what the class's setters handed DALib's IEngine (position, then the 3 x 3 orientation, rows)
    bool hasPose = false;
    float epos[3] = {}, eori[9] = {};
    // the instance's extent (the `x` line: IEngine vt+0x88, what the image control's draw scales by); 0 not recorded
    float radius = 0;
    // the control's bytes as the capture read them (`r`: 0..0x100, `r2`: 0x100..0x440, `r3`: 0x440..0x4C8, each where they
    // read and only after the part before it read whole): the class's own fields
    std::vector<u8> raw;
    float F(size_t off) const { float v = 0; if (off + 4 <= raw.size()) memcpy(&v, &raw[off], 4); return v; }
    u8 B(size_t off) const { return off < raw.size() ? raw[off] : 0; }
    // what the mesh draw 0x59EFA0 itself saw for the control's holder (+0x80) in the frame (the capture's `meshdraw` line,
    // audit 335_ "E2 part 4"; the records are read after the pass and a window's first frame can change the holder's instance
    // after its draw): ReadCapture puts its model in `model` and its colour and pose here. The pose is the instance's at the
    // draw: the image control's own 3D view moves its instance to the view's centre for the draw (0x588770), so that class
    // keeps the records' pose (frame_verb)
    bool drawSeen = false, drawHasPose = false;
    float drawTint[5] = {}, drawPos[3] = {}, drawOri[9] = {};
    // NN_PlayerInfo's standings table (the capture's `standings` line, audit 326_ "GAPS"): {faction id, standing float} pairs, as
    // many as +0x41C counts; standingsCount -1 = not recorded (a capture before it)
    int standingsCount = -1;
    std::vector<u8> standings;
    // the mesh holders inside the record other than its own (+0x80) (the capture's `h` and `hi` lines, plan_050 unit 18): the
    // holder's offset, the model it loaded, its engine instance, its colour (+0x14 .. +0x24, as the records were read: after the
    // pass) and the pose the engine held for the instance (position, then the 3 x 3, rows); empty in captures before them
    struct Holder
    {
        u32 off = 0, inst = 0;
        std::string model;
        float tint[5] = {}, pos[3] = {}, ori[9] = {};
    };
    std::vector<Holder> holders;
    const Holder* HolderAt(u32 off) const
    {
        for (const Holder& h : holders)
            if (h.off == off)
                return &h;
        return nullptr;
    }
    // the holder's colour (+0x94 .. +0xA4) as the draw used it: the draw's, else the records' (5 floats; false: neither)
    bool Tint(float* out) const
    {
        if (drawSeen)
            return memcpy(out, drawTint, sizeof drawTint), true;
        if (raw.size() < 0xA8)
            return false;
        for (int i = 0; i < 5; ++i)
            out[i] = F(0x94 + 4 * static_cast<size_t>(i));
        return true;
    }
};

// A 3D view's wire draw (the capture's `view` line, flmptest_classicref.h LogView: ViewDrawObject 0x406510, logged just before
// the draw it makes): the view's owner (the panel's control - 0x38), the pipeline's state 7, the pose the object is drawn at,
// the camera's pose (owner +0x3BC) and view, the scene's parts in order (engine instance, colour, drawn, vertices, indices) and
// the owner's bytes +0x380 .. +0x4C8 (the camera's projection and rectangle)
struct ViewPart
{
    int index = 0;
    u32 inst = 0, argb = 0, nv = 0, ni = 0;
    bool drawn = false;
};
struct ViewDraw
{
    int draw = -1;     // the draw number the line names (the session's count: the next `draw` line's)
    size_t before = 0; // Capture::draws' size when the line was read: the index of the draw it precedes
    u32 owner = 0, ctl = 0;
    std::string from;
    int state7 = -1;
    bool fault = false, hasPose = false, hasCam = false, hasView = false;
    std::array<float, 12> pose{}, camxf{}, viewxf{};
    std::vector<ViewPart> parts;
    std::vector<u8> own; // owner +0x380 .. (0x148 bytes)
};
// The 3D views' wire cache builds (the capture's wire.txt, flmptest_classicref.h "the 3D views' wire cache build": ViewWireBuild
// 0x405B10 and its parts), as many as stand before the frame's `frame <n>` mark
struct WirePart
{
    int index = 0;
    std::string path, name, arch, carch; // path: wire | mesh; names with their '*' turned back into spaces
    u32 inst = 0, nv = 0, ni = 0;
    std::array<float, 12> xf{};          // the transform the part was built with (3 x 3 rows, then the position)
    std::vector<u8> wire;                // the VWireData's first 16 bytes
    bool fault = false;
};
struct WireEnd // the `end` line's entry for a part: its instance, counts and path (w, m or -: neither interface)
{
    u32 inst = 0, nv = 0, ni = 0;
    char path = '?';
};
struct WireBuild
{
    int id = 0;
    u32 cache = 0, owner = 0, cw = 0;
    bool fault = false, ended = false;
    std::map<int, WirePart> parts; // by index (a part with neither interface has no `part` line)
    std::map<int, WireEnd> end;
};

// The GL layer's glEnd calls (the capture's `gl` lines, flmptest_classicref.h GlEndHook; none in captures before them): each
// precedes the one draw it makes (mode 7, a loop: two, the strip and the closing line)
struct GlCall
{
    size_t before = 0; // Capture::draws' size when the line was read: the index of its first draw
    u32 from = 0, mode = 0, n = 0, ni = 0;
    bool idx = false;
};

struct Capture
{
    std::string dir;
    int frame = 0;
    u32 colour = 0;          // the flat backdrop of this frame (0x00RRGGBB)
    int w = 0, h = 0;        // the back buffer
    int multisample = 0;     // as the game's device reports it through Direct3D 8
    std::vector<DrawCmd> draws;
    std::vector<std::string> drawTex0; // per draw: stage 0's texture id as logged ("0" none)
    // the capture's `resolve` lines (flmptest_classicref.h CopyRectsHook): FLvibed resolved the multisampled back buffer before
    // these draws (indices into draws; HUD 2's text layers: core\game\render.cpp ResolveBackBuffer); empty in older captures
    std::vector<size_t> resolveBefore;
    std::vector<Control> controls;
    std::vector<float> camera; // 0x67DBF8, 48 floats
    // the fonts.ini table as the game held it (the capture's `font` lines, audit 335_): nickname -> fixed_height, what FLvibed's
    // game text size or a plugin wrote there (empty in captures before E2: fonts.ini's values stand)
    std::map<std::string, float> fontHeights;
    // [0x67DCF0] at the UI pass's entry (the capture's `uiskip` line): above 0 the game's pass drew nothing that frame; -1 not
    // recorded
    int uiSkip = -1;
    // [0x610860] at the pass's entry (the `mip0` line): the stage-0 mip filter the exe sets every frame (0x424F30); a variable,
    // not the file's value (docked rooms hold 0, flight 1: 335_); -1 not recorded
    int mip0 = -1;
    // the option table's entries the icon button's draw asks (the `option <i> <v>` lines, 0x5792B0 at the frame: 6, 9, 0x14;
    // audit 335_ "E2 part 2"); empty in captures before them
    std::map<int, int> options;
    // the 3D views' wire draws of the frame (`view` lines; none in captures before them) and the wire cache's builds before it
    // (wire.txt up to its `frame <n>` mark: wireLog 0 no wire.txt, 1 read, -1 the file has no mark for this frame)
    std::vector<ViewDraw> views;
    int wireLog = 0;
    std::vector<WireBuild> wireBuilds;
    std::vector<GlCall> gls; // the frame's glEnd calls in log order
    // a bare `FAULT` line in frame_<n>.ui.txt (flmptest_classicref.h DumpUi): the walk of the controls faulted, so the controls
    // after the fault, the camera and the fonts were never recorded: the frame cannot be judged (frame_verb.cpp's report says so,
    // frame_compare.py holds it NOT PROVEN)
    bool recordsFault = false;
    std::string error;
};

// Where a 3D view's wire stands among its panel's children (the records alone; frame_verb.cpp "The 3D views' wire"): the panel's
// draw 0x4E7890 (byte +0x498 set) walks its children (+0xC, then each one's +0x8) and, for each one shown (byte +0x6C bit 1),
// takes r = its vt+8 (), draws it (vt+0x34), and calls the view (owner = panel - 0x38, vt+0x38) when r == the panel's +0x494.
// So the wire follows the drawn child whose control is the panel's +0x494 (the `r3` bytes), when that child's vt+8 returns the
// control itself (`mov eax, ecx; ret`, 8B C1 C3, read from the install's exe through exeDword(va, out)). The child's control, 0
// with `why` when the records do not say (no r3 bytes, +0x498 0, no such child, not drawn, another vt+8); `why` names the child
// when found
template <class ExeDword>
u32 WireAfterChild(const Capture& cap, u32 panel, ExeDword exeDword, std::string& why)
{
    const Control* p = nullptr;
    for (const Control& k : cap.controls)
        if (k.ctl == panel)
        {
            p = &k;
            break;
        }
    if (!p)
        return why = "the panel has no record", 0;
    if (p->raw.size() < 0x499)
        return why = "the panel's record has no bytes to +0x498 (no r3 line)", 0;
    if (!p->B(0x498))
        return why = "the panel's +0x498 is 0: its draw calls no view", 0;
    u32 after = 0;
    memcpy(&after, &p->raw[0x494], 4);
    for (const Control& k : cap.controls)
        if (k.ctl == after && k.parent == panel)
        {
            if (!k.drawn)
                return why = k.name + " (the panel's +0x494) is not shown", 0;
            u32 fn = 0, code = 0;
            if (!exeDword(k.vt + 8, fn) || !exeDword(fn, code) || (code & 0xFFFFFF) != 0xC3C18B)
                return why = k.name + " (the panel's +0x494): its vt+8 is not `mov eax, ecx; ret`", 0;
            return why = k.name, after;
        }
    char b[96];
    snprintf(b, sizeof b, "no child of the panel is its +0x494 (%08X)", after);
    return why = b, 0;
}

// Reads <dir>\frame_<n>.draws.txt, .ui.txt and the tex_*.bin it names. False with Capture::error on a missing or broken file.
bool ReadCapture(const std::string& dir, int frame, Capture& out);

// What the classic model takes from one frame of a capture, by part (the window's State tab for the game's own HUD, audit 346_
// "FINISH 2"; frame_verb.cpp): the frame's own values, every drawn control (its index, name, depth, model) and every text box (its
// index, string, font, box, kind). `json` is the body of an object (no braces). What can be changed: frame_verb.cpp FrameEdits.
bool FrameStateJson(const std::string& capDir, int frame, std::string& json, std::string& error);

// A control by name (the first drawn one, else the first), or null
const Control* FindControl(const Capture& c, const std::string& name);

// FNV-1a 64 of a texture's level 0 as the capture hashes it (rows packed): the identity a native texture is checked by
std::string TextureHash(const Texture& t);
} // namespace classic
