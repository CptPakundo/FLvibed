// `flbench classic frame ...`: a whole frame of the game's interface drawn natively from its records (audit 326_ unit E2; 335_).
//   flbench classic frame --install <game folder> --cap <capture folder> [--frame n] [--out <bmp>] [--chain <folder>|system]
//       [--records-only] [--from <the capture's install>] [--size WxH] [--edits <file>]
// The records of one frame (the capture's .ui.txt: every control of the interface tree with the model its holder loaded and the
// pose the engine held for its mesh; the text calls of its .draws.txt; the session's material library, library.txt) are turned
// into drawer commands by the native builder (model.h) and the native text (text.h), and drawn:
//   <out>.native.bmp   the records alone: each drawn control's art at its engine pose in the tree's order (roots in the
//                      control list's order, children depth first), then the frame's text in its call order. No draw call of
//                      the game is used: this is what the bench draws with no engine (the store, `flbench engine replay`)
//   <out>              (not with --records-only) the proof composite: the game's own draw list with every draw the bench made
//                      natively put in its place (a native model draw where level 2 matched it, C2's text where its page
//                      matched, a 3D view's wire in its view's draw); every other draw stays the game's call, "replayed" (HUD
//                      2's own drawing, a 3D view with no wire facts, icons and lines no record names yet). classic_compare.py
//                      --nomask judges it per element against the frame
//   <out>.elements.txt the composite's elements: `element <control> draws <i>..` and `element text draws <i>..`
//   <out>.report.txt   what was built, level 2 per draw, what stayed replayed and why, the order check
// The material clocks (MaterialAnim) come from the game's draws in the composite (the same world and texture); with
// --records-only they are 0 (not in the records: named in the report).
// Exit: 0 drawn and every native draw level-2 equal, 1 an argument or file error, 4 a level-2 or text difference (or a 3D view's
// wire not built from facts present, not placed or differing), 5 the device refused.
#include "capture.h"
#include "engmath.h"
#include "install.h"
#include "layout.h"
#include "model.h"
#include "text.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>

namespace classic
{
namespace
{
// (Arg, Flag, LowerKey, WrapperOf, ChainOf, Near, Level2: classic.cpp; JudgeText, CapturePages, ReadTextLog, Utf8: text_verb.cpp;
// one translation unit, classic_all.cpp)

// What a game draw is, for the report of what stayed replayed: a text page, screen-space quads (pretransformed: HUD 2's own
// drawing, the game's icons and lines), or a transformed draw no native one matched (a 3D view, or a model the records missed)
std::string KindOf(const DrawCmd& d, bool textPage)
{
    if (textPage)
        return "text page";
    if ((d.fvf & 0xE) == 4)
        return d.st[0].tex ? "screen quads, textured" : "screen quads, untextured";
    return d.st[0].tex ? "transformed, textured" : "transformed, untextured";
}

// The edits of one frame's state (`--edits <file>`, the window's State tab for the game's own HUD): one per line,
//   hide <i>          the control at index i of the frame's records (its .ui.txt order) not drawn, its children neither
//   text <i> <string> the frame's i-th text box (its .draws.txt `textbox` lines, from 0) laid out with this string (UTF-8)
// Only what can be drawn: a hidden part must be one the records say is drawn; a text must be a box that painted a string in the
// frame (its colours come from that paint), not a number box (its glyphs are the font's number face).
struct FrameEdits
{
    std::set<size_t> hidden, hiddenAll; // the parts named; with their children (the tree's depth-first order)
    std::map<int, std::wstring> texts;
};
std::wstring WideOf(const std::string& s)
{
    if (s.empty())
        return L"";
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0)
        return L"";
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}
bool ReadFrameEdits(const std::string& path, const Capture& cap, const std::string& drawsPath, FrameEdits& e, std::string& why)
{
    std::ifstream f(path, std::ios::binary);
    if (!f)
        return why = "cannot read " + path, false;
    const std::vector<TextLog> logs = ReadTextLog(drawsPath);
    std::vector<int> paintOf; // per text box: 0 painted nothing, 1 a string, 2 a number
    for (size_t i = 0; i < logs.size(); ++i)
        if (logs[i].kind == "textbox")
            paintOf.push_back(i + 1 < logs.size() && logs[i + 1].kind == "textpaint" ? 1 : i + 1 < logs.size() && logs[i + 1].kind == "numpaint" ? 2 : 0);
    for (std::string l; std::getline(f, l);)
    {
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        if (l.empty())
            continue;
        char* end = nullptr;
        if (l.rfind("hide ", 0) == 0)
        {
            const unsigned long i = strtoul(l.c_str() + 5, &end, 10);
            if (end == l.c_str() + 5 || *end || i >= cap.controls.size())
                return why = "no part " + l.substr(5) + " in the frame's records (it has " + std::to_string(cap.controls.size()) + ")", false;
            if (!cap.controls[i].drawn)
                return why = "part " + l.substr(5) + " (" + cap.controls[i].name + ") is not drawn in the frame: nothing to hide", false;
            e.hidden.insert(i);
        }
        else if (l.rfind("text ", 0) == 0)
        {
            const unsigned long i = strtoul(l.c_str() + 5, &end, 10);
            if (end == l.c_str() + 5 || *end != ' ' || i >= paintOf.size())
                return why = "no text box " + l.substr(5, l.find(' ', 5) - 5) + " in the frame (it has " + std::to_string(paintOf.size()) + ")", false;
            if (paintOf[i] != 1)
                return why = "text box " + std::to_string(i) + (paintOf[i] == 2 ? " is a number (the font's number face): not editable as text" : " painted nothing in the frame: its colours are not recorded"), false;
            const std::string s = end + 1;
            const std::wstring w = WideOf(s);
            if (!s.empty() && w.empty())
                return why = "text box " + std::to_string(i) + ": not UTF-8", false;
            if (w.size() > 400)
                return why = "text box " + std::to_string(i) + ": longer than 400 characters", false;
            e.texts[static_cast<int>(i)] = w;
        }
        else
            return why = "not an edit: " + l.substr(0, 60) + " (hide <part> | text <box> <string>)", false;
    }
    std::set<u32> ctl;
    for (size_t i = 0; i < cap.controls.size(); ++i)
        if (e.hidden.count(i) || ctl.count(cap.controls[i].parent))
            e.hiddenAll.insert(i), ctl.insert(cap.controls[i].ctl);
    return true;
}

// The image control's draw (vt 0x5E4D7C's +0x34 in HDE 0.7.1 and vanilla 1.1: 0x588770, decompiled 22 Nov 2026; audit 335_):
//   the scale: +0x418 / the instance's extent (IEngine vt+0x88) when +0x418 is not 0, else 1 (the engine draws the mesh at it)
//   +0x34B set, its own 3D view: the box (+0xB4 halves) around the instance's position projected by the UI camera (0x67DBF8's
//   vt+0x34), each edge truncated and moved 2 px in, is the viewport (inclusive); the camera there: field of view 35 deg on the
//   vertical (CamSetFov 0x420C0000 = 35.0f: P11 = 1 / tan 35 deg, P00 = P11 x h / w), the UI camera's near / far
//   (0x67DC9C / 0x67DCA0); the mesh moved to (0, 0, -87) (0x420FD0 with 0xC2AE0000) and put back after
constexpr u32 kImageDraw = 0x588770;

// Its draws (the same function, read 23 Nov 2026 in the disassembler; audit 326_ "GAPS"): the first draw of the mesh, in its first
// colour, only while +0x344 is clear (0x588A99: JNZ past it); then, while +0x345 is clear, a second: with +0x2D1 set 0x434630
// (0x434310 only: the mesh's wire in the second colour), with +0x2D1 clear 0x434670, which first draws the whole mesh again
// through 0x433F40 in a colour it zeroes itself (0x434697..0x4346A6) - an "appearance" material the engine's IFLAppearance
// (0x5CAD80) hands out, its parameter 0 set to that colour - with ZFUNC ALWAYS and ZWRITE on (its fifth argument 0,
// 0x433FB5), then the wire. The player status window's reputation bars (+0x344 set, +0x345 and +0x2D1 clear) are drawn so,
// and only so, by their own class: the appearance draw at diffuse alpha 0 and ambient 0, blending on (SRCALPHA / INVSRCALPHA:
// no pixel), the mesh's own texture and states otherwise (measured, the windows0 captures' status frames, draws 647 .. of
// 0.7.1 1280x800 frame 6). The wire stays the game's call in the composite (no native wire yet).
DrawCmd AppearanceDraw(DrawCmd d)
{
    d.rs[27] = 1, d.rs[23] = 8, d.rs[14] = 1;
    d.mat[3] = 0;                                   // diffuse alpha: the colour's alpha (0)
    d.mat[4] = d.mat[5] = d.mat[6] = 0, d.mat[7] = 1; // ambient: the colour (0), alpha 1
    d.tag += " (0x434670's appearance draw, colour 0)";
    return d;
}

// NN_PlayerInfo's draw (vt 0x5D4794's +0x34 in HDE 0.7.1 and vanilla 1.1: 0x4A8200, read 23 Nov 2026; audit 326_ "GAPS"): nothing
// unless the option table's 0xA is set; it marks the six rows' controls drawn or not (scroll +0x420 + row < count +0x41C), draws
// its window (WindowBaseDraw 0x5A0760: the controls), then per shown row the bar's fill from the standing s (the table at
// [+0x410], {faction, standing} pairs): the friendly bar ([+0x37C + 4 row]) for s >= 0 (an unordered s too: TEST AH,5 / JP), the
// hostile one ([+0x364 + 4 row]) for s < 0. For each: ZENABLE 1, ZFUNC ALWAYS, ZWRITE 1 (the pipeline's 0xF0 calls), the bar's
// frame as the matrix (0x422690: its +0x3C 3 x 3, +0x60 + +0xA8 - the place its mesh stands), texture off, blending on with
// ONE / INVSRCCOLOR (0x4220C0(2, 4)), colour 0,0,0,10 (0x421B70), and one quad at z 0.001 (0x3A83126F) over the part of the bar
// left EMPTY: hx = the bar's +0xB4, hy = +0xB8, friendly x from hx - 2 hx s to hx (the quad's corners (-w, hy), (-w, -hy),
// (hx, -hy), (hx, hy) with w = hx - 2 hx s), hostile x from -hx to hx + 2 hx s ((u, hy), (u, -hy), (-hx, -hy), (-hx, hy)), each
// product rounded to float as the game's 24-bit x87 does; black times ONE plus the screen times one: no colour, only depth.
// Then ZFUNC LESSEQUAL and the bar's instance again through the Renderer (vt+0x1C: the UI camera, no matrix, flags 0) at its own
// material: visible only where the quad left the depth alone - the filled part.
constexpr u32 kPlayerInfoDraw = 0x4A8200;

// The icon button's draw (vt 0x5E15F4's +0x34: 0x55AF90, decompiled 22 Nov 2026; audit 335_ "E2 part 2"): it returns before
// anything, its children included (their draw 0x59E5C0 comes after these checks), unless the option table's 6, 9 and 0x14 are
// all set, state bit 1 is set (B1's "drawn"), +0x331 bit 0x10 or state bit 0 is set, and not both +0x333 and +0x334. So a
// room's button of the room the player stands in (RoomControl1: state 0x0A, +0x331 0xEE) is not drawn though B1's bits say so.
// True: the control draws; false with `why`.
constexpr u32 kIconButtonDraw = 0x55AF90;
bool IconButtonDraws(const Control& k, const std::map<int, int>& options, std::string& why)
{
    for (const int i : {6, 9, 0x14})
    {
        auto it = options.find(i);
        if (it != options.end() && it->second == 0)
            return why = "option " + std::to_string(i) + " is 0", false;
    }
    if (k.raw.size() < 0x335)
        return true; // (its bytes not in the records: drawn as B1's bits say, named by the caller)
    if (!(k.B(0x331) & 0x10) && !(k.state & 1))
        return why = "state bit 0 clear and +0x331 bit 0x10 clear", false;
    if (k.B(0x333) && k.B(0x334))
        return why = "+0x333 and +0x334 set", false;
    return true;
}

// ---- The flat icons (plan_050 unit 18; read in the disassembler 4 Dec 2026). The icon button's draw 0x55AF90 (its checks:
// IconButtonDraws) with +0x331 bit 0 clear and no spin (+0x332 with +0x330 bit 0 and an instance: the mesh instead) calls
// 0x559AA0, which draws the part record at +0x338 through HudDrawPart 0x559900 and the holder's mesh only when that returns
// false (no record, or a record with no texture at +0x1C). The record: +0x10 u, +0x14 v, +0x18 the cell's size, +0x1C the sheet,
// +0x20 the scale (0: the instance's extent, IEngine vt+0x88; no instance: 0.022); the scale times sqrt 2 (0x5E1514) is the
// quad's side in the UI camera's space at the place: the instance's position (0x420FB0) or, with no instance (+0x84 = -1), the
// position +0xA8 plus the frame's translation +0x60. HudDrawPart queues one quad (0x4034A0: the UI camera's projection, z = 1 -
// near x rhw, clipped to the screen with its texture coordinates, the cell inset 1/256 = 0x5D748C) in the colour it is handed,
// and the batch draws one pretransformed draw per sheet (XYZRHW | DIFFUSE | SPECULAR | TEX1, corners top-left, bottom-left,
// bottom-right, top-right). The colour (0x55B167..0x55B33D): state bit 0 clear grey 0x808080; +0x330 bit 0x40, or +0x331 bit 4
// with +0x330 bit 4, yellow FFFF00; +0x330 bit 2, or bit 0 with +0x331 bit 8, the rollover colour 0x561DA0 pulses on a clock
// (not in the records: refused); else UiColourNormal (0x679BB0, written by the exe's initialiser 0x561C00); +0x330 bit 0x20
// white; +0x336 the control's own colour +0x370 over all.
// The records name the record only by its address: the game builds them in DATA\INTERFACE\buttonmontage.ini's order, 0x24 bytes
// each (measured: every control whose model the file lists sat at base + 0x24 x its place, one base per run, and the predicted
// quads equal the game's in set, order, colour, cell, depth and place within 0.0005 px in all 36 frames of the instance 98 walk,
// flight and fight at 1280x800 and 3840x2160; research\experience\bench\classicholes\icons_predict.py). The base comes from
// those anchors in each frame (one base, else no icon is drawn); the cell of Montage<size> (size 32: 8 x 8, 64: 4 x 4) is its
// place in its section. Sheets in the order of their first quad (the walks' first quad is always Montage64's NN_Map: first use
// and a fixed order are not told apart).
struct MontageCell
{
    std::string model; // lower case, as the file names it (a model file, or a part's name: CurrentTargetCorner ..)
    int size = 0, index = 0;
    int sheet = 0;     // buttontextures.ini's tex_shape by order: the section's `texture`, else the section's own order
    float scale = 0;
};
// (a binary ini - vanilla 1.1's ButtonMontage.ini and ButtonTextures.ini are BINI - through ReadIni, text.cpp, into the same lines)
bool IsBini(const std::string& path)
{
    char magic[4] = {};
    std::ifstream b(path, std::ios::binary);
    return b.read(magic, 4) && !memcmp(magic, "BINI", 4);
}
bool ReadMontage(const std::string& root, std::vector<MontageCell>& out, std::string& why)
{
    const std::string path = root + "\\DATA\\INTERFACE\\buttonmontage.ini";
    if (IsBini(path))
    {
        bool ok = false;
        int size = 0, index = 0, section = -1, sheet = 0;
        for (const IniLine& l : ReadIni(path, ok))
        {
            if (l.section != "montage")
                continue;
            if (l.key.empty())
            {
                size = 0, index = 0, sheet = ++section;
                continue;
            }
            if (l.key == "size")
                size = atoi(l.value.c_str());
            else if (l.key == "texture")
                sheet = atoi(l.value.c_str());
            else if (l.key != "num_pages" && size)
            {
                const size_t comma = l.value.rfind(',');
                out.push_back({l.key, size, index++, sheet, static_cast<float>(atof(l.value.c_str() + (comma == std::string::npos ? 0 : comma + 1)))});
            }
        }
        return !out.empty() || (why = "buttonmontage.ini (binary) lists no icon", false);
    }
    std::ifstream f(path);
    if (!f)
        return why = "no DATA\\INTERFACE\\buttonmontage.ini", false;
    auto trim = [](std::string s) {
        const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
        return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    };
    int size = 0, index = 0, section = -1, sheet = 0;
    for (std::string l; std::getline(f, l);)
    {
        l = trim(l);
        const std::string low = Lower(l);
        if (low.empty() || low[0] == ';')
            continue;
        if (low == "[montage]")
        {
            size = 0, index = 0, sheet = ++section;
            continue;
        }
        const size_t eq = l.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = Lower(trim(l.substr(0, eq)));
        if (key == "size")
            size = atoi(l.c_str() + eq + 1);
        else if (key == "texture")
            sheet = atoi(l.c_str() + eq + 1);
        else if (key != "num_pages" && size)
        {
            // `<model> = <source art>, <scale>` (the icons), or `<part> = <scale>` (the indicator parts)
            const size_t comma = l.rfind(',');
            out.push_back({key, size, index++, sheet, static_cast<float>(atof(l.c_str() + (comma == std::string::npos || comma < eq ? eq : comma) + 1))});
        }
    }
    return !out.empty() || (why = "buttonmontage.ini lists no icon", false);
}
// A texture shape of a shape list (the ShapeDB's ini under DATA, `ini`: its `file`, the texture library the game loads, and its
// `tex_shape` names): the one numbered `sheet` (in the order listed), or with `sheet` -1 the one named `name` (the ShapeDB's Find,
// case-insensitive); that library's entry of the name
std::shared_ptr<Texture> LoadTexShape(const std::string& root, const std::string& ini, int sheet, std::string& name, std::string& why)
{
    const std::string path = root + "\\DATA\\" + ini;
    std::ifstream f(path);
    if (!f)
        return why = "no DATA\\" + ini, nullptr;
    std::string file;
    int shapes = 0;
    const std::string want = Lower(name);
    name.clear();
    std::vector<std::string> lines; // (the text file's lines, or a binary file's as `key = value`)
    if (IsBini(path))
    {
        bool ok = false;
        for (const IniLine& l : ReadIni(path, ok))
            if (!l.key.empty())
                lines.push_back(l.key + " = " + l.value);
    }
    else
        for (std::string l; std::getline(f, l);)
            lines.push_back(l);
    for (const std::string& l : lines)
    {
        const size_t eq = l.find('=');
        if (eq == std::string::npos)
            continue;
        std::string k = Lower(l.substr(0, eq)), v = l.substr(eq + 1);
        k.erase(std::remove_if(k.begin(), k.end(), [](char c) { return c == ' ' || c == '\t'; }), k.end());
        v.erase(0, v.find_first_not_of(" \t"));
        v.erase(v.find_last_not_of(" \t\r") + 1);
        if (k == "file" && file.empty())
            file = v;
        else if (k == "tex_shape" && (sheet < 0 ? Lower(v) == want && name.empty() : shapes++ == sheet))
            name = v;
    }
    if (file.empty() || name.empty())
        return why = ini.substr(ini.find_last_of('\\') + 1) + " names no file or no tex_shape " +
                     (sheet < 0 ? want : "number " + std::to_string(sheet)), nullptr;
    std::map<std::string, std::vector<u8>> leaves;
    for (const utf::Leaf& l : utf::Leaves(Wide(root + "\\DATA\\" + file)))
    {
        const auto p = Parts(l.path);
        if (p.size() == 3 && Lower(p[0]) == "texture library" && Lower(p[1]) == Lower(name))
            leaves[Lower(p[2])] = l.data;
    }
    auto t = std::make_shared<Texture>();
    if (leaves.empty() || !DecodeTexture(leaves, name, *t, why))
        return why = file + ": " + (why.empty() ? "no entry " + name : why), nullptr;
    return t;
}
// An icon sheet: buttontextures.ini's tex_shape number `sheet` (Montage32, Montage64, HUD_targetingelement, HUD_talkelement on
// HDE 0.7.1)
std::shared_ptr<Texture> LoadIconSheet(const std::string& root, int sheet, std::string& name, std::string& why)
{
    return LoadTexShape(root, "INTERFACE\\buttontextures.ini", sheet, name, why);
}
// An interface colour as the exe's static initialiser `fn` writes it (four MOV BYTE PTR [at + i], imm8 - R, G, B, A), as ARGB;
// 0 with `why` when the bytes are not those instructions
u32 ExeColourOf(const std::string& install, u32 fn, u32 at, std::string& why)
{
    u8 b[28] = {};
    for (u32 i = 0; i < 28; i += 4)
    {
        u32 v = 0;
        if (!ExeDword(install, fn + i, v))
            return why = benchfmt::Fmt("the exe's initialiser 0x%X not read", fn), 0;
        memcpy(b + i, &v, 4);
    }
    u8 c[4] = {};
    for (u32 i = 0; i < 4; ++i)
    {
        u32 addr = 0;
        memcpy(&addr, b + 7 * i + 2, 4);
        if (b[7 * i] != 0xC6 || b[7 * i + 1] != 0x05 || addr != at + i)
            return why = benchfmt::Fmt("the exe's 0x%X is not the initialiser of 0x%X", fn, at), 0;
        c[i] = b[7 * i + 6];
    }
    return static_cast<u32>(c[3]) << 24 | static_cast<u32>(c[0]) << 16 | static_cast<u32>(c[1]) << 8 | c[2];
}
// UiColourNormal as the exe's initialiser writes it (0x561C00 into 0x679BB0)
u32 UiColourNormalOf(const std::string& install, std::string& why)
{
    return ExeColourOf(install, 0x561C00, 0x679BB0, why);
}
u32 RawU32(const Control& k, size_t off)
{
    u32 v = 0;
    if (off + 4 <= k.raw.size())
        memcpy(&v, &k.raw[off], 4);
    return v;
}
void PutIconVert(std::vector<u8>& v, float x, float y, float z, float rhw, u32 colour, float u, float t)
{
    const float f[4] = {x, y, z, rhw};
    const u32 spec = 0;
    const size_t at = v.size();
    v.resize(at + 32);
    memcpy(&v[at], f, 16), memcpy(&v[at + 16], &colour, 4), memcpy(&v[at + 20], &spec, 4), memcpy(&v[at + 24], &u, 4), memcpy(&v[at + 28], &t, 4);
}

bool ImagePlacement(const Control& k, const std::array<float, 16>& ui, int W, int H, Placement& at, std::ostringstream& report)
{
    if (k.raw.size() < 0x41C)
        return report << k.name << ": its bytes to +0x41C are not in the records (a capture before E2)\n", false;
    const float target = k.F(0x418);
    float s = 1;
    if (target != 0)
    {
        if (!(k.radius > 0))
            return report << k.name << ": +0x418 " << target << " asks a scale but the instance's extent is not recorded\n", false;
        s = target / k.radius;
    }
    for (int i = 0; i < 9; ++i)
        at.m[i] = k.eori[i] * s;
    if (!k.B(0x34B))
        return true;
    // the view's rectangle: the UI camera's projection of position -/+ box, in pixels
    auto px = [&](float x, float z) { return (ui[0] * x / -z + 1.0f) * 0.5f * static_cast<float>(W); };
    auto py = [&](float y, float z) { return (1.0f - ui[5] * y / -z) * 0.5f * static_cast<float>(H); };
    const float* p = k.epos;
    const float bx = k.F(0xB4), by = k.F(0xB8), bz = k.F(0xBC);
    const float xa = px(p[0] - bx, p[2] - bz), xb = px(p[0] + bx, p[2] + bz), ya = py(p[1] - by, p[2] - bz), yb = py(p[1] + by, p[2] + bz);
    const int l = static_cast<int>((std::min)(xa, xb)) + 2, r = static_cast<int>((std::max)(xa, xb)) - 2;
    const int t = static_cast<int>((std::min)(ya, yb)) + 2, b = static_cast<int>((std::max)(ya, yb)) - 2;
    if (l < 0 || t < 0 || r >= W || b >= H || r < l || b < t)
        return report << k.name << ": its 3D view is off the screen (the game draws nothing)\n", false;
    at.vp[0] = static_cast<u32>(l), at.vp[1] = static_cast<u32>(t), at.vp[2] = static_cast<u32>(r - l + 1), at.vp[3] = static_cast<u32>(b - t + 1);
    const float p11 = 1.0f / std::tan(35.0f * 3.14159265358979f / 180.0f);
    at.proj = ui;
    at.proj[5] = p11, at.proj[0] = p11 * static_cast<float>(at.vp[3]) / static_cast<float>(at.vp[2]);
    at.pos[0] = 0, at.pos[1] = 0, at.pos[2] = -87.0f;
    return true;
}

// ---- The gauges (plan_050 unit 18, hole 2; read in the disassembler 4 Dec 2026). HUD_Core's draw (vt 0x5D7C54's +0x34:
// 0x4D56D0) draws its window (0x5A06A0: the children), then fills three bars through 0x4D5410 (stdcall(float y, u32 colour,
// float fraction)): power (y 735, FFA7A15E, the ship's +0x198 / +0x19C), shield (745, FF3E3DB5, ShieldLevels' share, at most
// 1), hull (755, FF782A33, get_relative_health), then its two texts. The fractions are the ship's state: the capture logs each
// call (`gauge` lines of the draw log, flmptest_classicref.h GaugeHook), no record holds them. 0x4D5410 in the x87's 24-bit
// precision (every product and sum rounded to a float): the cell step s = ftol(W x [0x5D7E60] x [0x5D7E58]) (W = [0x610850]
// unredirected; [0x5D7E58] the bar width, 0.125 in the exe, 4/3 / 8 / ratio once jflp.dll or FLvibed's interface fit writes it:
// docs\game\engine.md "The interface's fit"), the cells 0.85 s wide (0x5D7E50), the row from x = s / 2 + (W / 2 - 16 s / 2), y0 =
// y / 768 x H (0x5D7E38), y1 = y0 + 2 x H / 192 (0x5D7E68); the fill's end e = 16 s x fraction + x; per cell (at most 16, at
// least one): the quad x .. min(right, e) (right starts at x + 0.85 s, then steps by s), then the next x = x + s, and the loop
// ends when that is past e. One quad = {x0, y0, x1, y1, z 1, rhw 1, the uv 0x6101DC (0, 0, 1, 1), the colour}; the batch
// (0x402E30 "core_bars", flushed by 0x403EA0) draws them as one untextured pretransformed draw per bar (XYZRHW | DIFFUSE |
// SPECULAR | TEX1, corners top-left, bottom-left, bottom-right, top-right), blending off.
constexpr u32 kCoreDraw = 0x4D56D0;
struct GaugeCall
{
    float y = 0, fraction = 0;
    u32 colour = 0;
};
// the draw log's `gauge` lines in call order; `seen` false: a capture before them
std::vector<GaugeCall> ReadGauges(const std::string& drawsPath, bool& seen)
{
    std::vector<GaugeCall> out;
    seen = false;
    std::ifstream f(drawsPath);
    for (std::string l; std::getline(f, l);)
    {
        if (l.rfind("gauge ", 0))
            continue;
        GaugeCall g;
        if (sscanf_s(l.c_str(), "gauge y=%f colour=%x fraction=%f", &g.y, &g.colour, &g.fraction) == 3)
            out.push_back(g), seen = true;
    }
    return out;
}
// ---- The indicator parts (plan_050 unit 18, hole 4; read in the disassembler 4 Dec 2026). In flight the target's bracket and
// the off-screen arrows are not drawn in the UI pass: the UI update (0x59E080) runs the indicators' slot 6 0x4EC450, whose target
// draw 0x4EF030 queues the four corners (+0x7A0 CurrentTargetCorner, corners 1, 2, 0, 3, rotation 0, the side its scale x
// [0x5D845C]) through HudDrawPart 0x559900 into the batch [0x679A28], which WorldUpdate flushes (0x54B119 CALL 0x559C20) after
// the scene and before UiRender. HudDrawPart's quad is the icons' (0x4034A0) with the side it is handed and the cell's texture
// coordinates turned by the corner (its table 0x559A84); the colour arrives as R, G, B, A bytes. The capture logs every call
// but the icon button's (`part` lines; " pre" = queued before the frame's logging began, so in that flush) and, with Arm's flags
// bit 2, starts the frame at WorldUpdate's flushes (header `from=hudflush`, flmptest_classicref.h HudFlushHook): only then is
// the flush in the frame. The off-screen arrows are rotated quads (0x4034A0's other path: putQuad below).
struct PartCall
{
    u32 from = 0, rec = 0;
    float pos[3] = {}, scale = 0, angle = 0;
    u8 rgba[4] = {};
    int corner = 0;
    bool pre = false;
};
// the draw log's `part` lines in call order; `hudFlush`: the frame began at WorldUpdate's flushes (its header says so)
std::vector<PartCall> ReadParts(const std::string& drawsPath, bool& hudFlush)
{
    std::vector<PartCall> out;
    hudFlush = false;
    std::ifstream f(drawsPath);
    for (std::string l; std::getline(f, l);)
    {
        if (!l.rfind("frame ", 0))
            hudFlush = l.find(" from=hudflush") != std::string::npos;
        if (l.rfind("part ", 0))
            continue;
        PartCall p;
        u32 c = 0;
        if (sscanf_s(l.c_str(), "part from=%x rec=%x pos=%f,%f,%f colour=%x scale=%f corner=%d angle=%f", &p.from, &p.rec, &p.pos[0],
                     &p.pos[1], &p.pos[2], &c, &p.scale, &p.corner, &p.angle) != 9)
            continue; // (a capture before the angle was logged: no part drawn from it)
        p.rgba[0] = static_cast<u8>(c >> 24), p.rgba[1] = static_cast<u8>(c >> 16), p.rgba[2] = static_cast<u8>(c >> 8), p.rgba[3] = static_cast<u8>(c);
        p.pre = l.size() >= 4 && l.compare(l.size() - 4, 4, " pre") == 0;
        out.push_back(p);
    }
    return out;
}
float F32(double v) { return static_cast<float>(v); } // (one x87 step at 24-bit precision)
struct BarRule
{
    int step = 0;          // s, the cell step in pixels
    float uv[4] = {};      // 0x6101DC
    double c38 = 0, c50 = 0, c68 = 0;
    std::string how;
};
bool ExeDouble(const std::string& install, u32 va, double& v)
{
    u32 lo = 0, hi = 0;
    if (!ExeDword(install, va, lo) || !ExeDword(install, va + 4, hi))
        return false;
    const unsigned long long b = static_cast<unsigned long long>(hi) << 32 | lo;
    memcpy(&v, &b, 8);
    return true;
}
bool BarRuleOf(const std::string& install, int W, int H, BarRule& r, std::string& why)
{
    // the instructions the rule is read from (FILD [0x610854] / FMUL [0x5D7E68] .. ): another build fails closed
    static const struct
    {
        u32 va;
        u8 b[6];
    } kSites[] = {{0x4D5428, {0xDB, 0x05, 0x54, 0x08, 0x61, 0x00}}, {0x4D5431, {0xDC, 0x0D, 0x68, 0x7E, 0x5D, 0x00}},
                  {0x4D543C, {0xDB, 0x05, 0x50, 0x08, 0x61, 0x00}}, {0x4D5442, {0xDC, 0x0D, 0x60, 0x7E, 0x5D, 0x00}},
                  {0x4D5448, {0xDC, 0x0D, 0x58, 0x7E, 0x5D, 0x00}}, {0x4D546B, {0xDC, 0x0D, 0x50, 0x7E, 0x5D, 0x00}},
                  {0x4D54DB, {0xDC, 0x0D, 0x38, 0x7E, 0x5D, 0x00}}, {0x4D55D7, {0x8B, 0x15, 0xDC, 0x01, 0x61, 0x00}}};
    for (const auto& s : kSites)
    {
        u32 a = 0, b = 0;
        if (!ExeDword(install, s.va, a) || !ExeDword(install, s.va + 4, b))
            return why = "the exe's gauge fill 0x4D5410 not read", false;
        u8 got[8];
        memcpy(got, &a, 4), memcpy(got + 4, &b, 4);
        if (memcmp(got, s.b, 6))
            return why = benchfmt::Fmt("the exe's gauge fill differs at 0x%X (another build: not drawn)", s.va), false;
    }
    double c58 = 0, c60 = 0;
    if (!ExeDouble(install, 0x5D7E38, r.c38) || !ExeDouble(install, 0x5D7E50, r.c50) || !ExeDouble(install, 0x5D7E58, c58) ||
        !ExeDouble(install, 0x5D7E60, c60) || !ExeDouble(install, 0x5D7E68, r.c68))
        return why = "the gauge fill's constants (0x5D7E38 ..) not read", false;
    for (int i = 0; i < 4; ++i)
    {
        u32 v = 0;
        if (!ExeDword(install, 0x6101DC + 4 * static_cast<u32>(i), v))
            return why = "the bars' uv (0x6101DC) not read", false;
        memcpy(&r.uv[i], &v, 4);
    }
    const bool wider = W > 0 && H > 0 && static_cast<long long>(W) * 3 > static_cast<long long>(H) * 4;
    double bar = c58;
    if (DacomLoads(install, "jflp.dll"))
    {
        const float ratio = static_cast<float>(W) / static_cast<float>(H); // (jflp.c Resolution: 4.0f/3 / 8 / ratio, in floats)
        bar = static_cast<double>(4.0f / 3 / 8 / ratio), r.how = "jflp.dll's bar width " + benchfmt::Fmt("%.9g", bar);
    }
    else if (FlvibedFitsFonts(install, W, H) && wider)
        bar = (4.0 / 3.0) / 8.0 / (static_cast<double>(W) / H), r.how = "FLvibed's interface fit's bar width " + benchfmt::Fmt("%.9g", bar);
    else
        r.how = "the exe's bar width " + benchfmt::Fmt("%.9g", bar);
    r.step = static_cast<int>(F32(static_cast<double>(F32(static_cast<double>(W) * c60)) * bar)); // (ftol 0x5B7EC0 truncates)
    r.how += benchfmt::Fmt(", cells every %d px", r.step);
    return r.step > 0 || (why = "the cell step is 0 at this size", false);
}
DrawCmd GaugeDraw(const GaugeCall& g, const BarRule& r, int W, int H, const TextScreen& ts, const InstallStates& states)
{
    DrawCmd d = TextCmd(nullptr, 0, ts, states.rs, states.stage0Mip, benchfmt::Fmt("gauge %08X", g.colour));
    // what the text pass's setup 0x403EA0 does not set stands from HUD_Core's model draws just before (model.cpp's pass: z writes
    // on, MAG / MIN LINEAR): 0x403EA0 sets stage 0's 11, 24, 13 and 14 only, the bars' code no filter (4 Dec). POINT here drew the
    // cells without multisampling (the wrapper's rule, drawer.cpp msaaOffOnPointSampler): 1 px small, hard-edged
    d.rs[14] = 1;
    d.st[0].tss[16] = 2, d.st[0].tss[17] = 2;
    const float s =static_cast<float>(r.step), s16 = static_cast<float>(r.step << 4);
    const float hh = F32(static_cast<double>(H) * r.c68);
    const float w85 = F32(static_cast<double>(r.step) * r.c50);
    const float half16 = F32(static_cast<double>(s16) * 0.5);
    const float t = F32(static_cast<double>(W / 2) - half16);
    float x = F32(F32(static_cast<double>(r.step) * 0.5) + static_cast<double>(t));
    const float y0 = F32(static_cast<double>(F32(static_cast<double>(g.y) * r.c38)) * H);
    const float y1 = F32(static_cast<double>(F32(static_cast<double>(hh) + hh)) + y0);
    const float e = F32(static_cast<double>(F32(static_cast<double>(s16) * g.fraction)) + x);
    float right = F32(static_cast<double>(x) + w85);
    if (!(right <= e) && !std::isnan(right) && !std::isnan(e))
        right = e;
    for (int i = 0; i < 16; ++i)
    {
        const float next = F32(static_cast<double>(s) + x);
        const u16 n0 = static_cast<u16>(d.verts.size() / 32);
        PutIconVert(d.verts, x, y0, 1.0f, 1.0f, g.colour, r.uv[0], r.uv[1]);
        PutIconVert(d.verts, x, y1, 1.0f, 1.0f, g.colour, r.uv[0], r.uv[3]);
        PutIconVert(d.verts, right, y1, 1.0f, 1.0f, g.colour, r.uv[2], r.uv[3]);
        PutIconVert(d.verts, right, y0, 1.0f, 1.0f, g.colour, r.uv[2], r.uv[1]);
        for (int q : {0, 1, 2, 0, 2, 3})
            d.idx.push_back(static_cast<u16>(n0 + q));
        x = next;
        if (next > e) // (FCOMP next, e; TEST AH,41h / JZ: neither less nor equal - an unordered compare goes on)
            break;
        right = F32(static_cast<double>(s) + right);
        if (!(right <= e) && !std::isnan(right) && !std::isnan(e))
            right = e;
    }
    d.prims = static_cast<u32>(d.idx.size() / 3);
    return d;
}

// ---- The line batches (plan_050 unit 18, row "lead cross"; read in the disassembler 4 Dec 2026). WorldUpdate's 0x54B114 (CALL
// 0x5A2A20) flushes two line batches before the indicator parts: 0x67DD90 (0x5A3420's, a vtable method's), then 0x67DD68, which
// the UI update fills through 0x5A2940 (cdecl, 0x5A2A40's wrapper into it): the contacts' boxes 0x4EADA0 (from 0x4EBF70: each
// object of the HUD's list but the player's target - 8 lines of corners, or a hostile's (AttitudeBand -1) 4 cut corners; the
// colour its attitude's, the alpha by distance), the lead crosses 0x4F2070 (two lines a node: docs\game\hud.md "The lead crosses")
// and the waypoint 0x4EBDE0. 0x5A2A40 adds a line a..b as two quads, 8 vertices {x, y, z, colour} (XYZ | DIFFUSE): a, a + o,
// b, b + o, a, a - o, b, b - o, the a and b ones in the centre colour, the others in the edge colour, indices n + 0 1 2 2 3 1 4 5
// 6 6 7 5; t = FPATAN(b.x - a.x, b.y - a.y) (atan2) + [0x5D3E88] (pi / 2, a double), o = (sin t x w, (float) cos t x w), each
// sum and product a float (the x87 at 24-bit precision; the transcendentals at full precision). The rule predicted every vertex
// of proof71's 28 flush line draws exactly (2952; lane classicholes5 scratch\lines\predict.py). Its flush 0x5A2EE0 draws a batch
// as one indexed triangle list: COLORVERTEX 1, DIFFUSEMATERIALSOURCE 1 (its table 0x5E6014), LIGHTING 0, stages 0 and 1 COLOROP and
// ALPHAOP DISABLE (table 0x5E603C), blending SRCALPHA / INVSRCALPHA (0x4220C0(5, 6)); the other states through the pipeline's
// state ids (0x421ED0 0xB50 ..; not read) as all 28 draws held them (ZENABLE 0, CULL NONE, CLIPPING 1, ZWRITE 1, ZFUNC 4), and
// so the matrices: world diag(1, 1, -1), view identity, projection 2 / W, -2 / H, 1 and translation -1, 1, 0.5 (both sizes).
// The capture logs each add (`line` lines, flmptest_classicref.h LineHook, ` pre` = queued in the UI update, so drawn by this
// frame's flush); its header's ` lines=logged` says it had the hook.
struct LineCall
{
    u32 batch = 0, from = 0, centre = 0, edge = 0;
    float a[3] = {}, b[3] = {}, w = 0;
    bool pre = false;
};
// the draw log's `line` lines in call order; `logged`: the frame's header says the capture had the line hook
std::vector<LineCall> ReadLines(const std::string& drawsPath, bool& logged)
{
    std::vector<LineCall> out;
    logged = false;
    std::ifstream f(drawsPath);
    for (std::string l; std::getline(f, l);)
    {
        if (!l.rfind("frame ", 0))
            logged = l.find(" lines=logged") != std::string::npos;
        if (l.rfind("line ", 0))
            continue;
        LineCall c;
        if (sscanf_s(l.c_str(), "line batch=%x from=%x a=%f,%f,%f b=%f,%f,%f centre=%x edge=%x w=%f", &c.batch, &c.from, &c.a[0], &c.a[1],
                     &c.a[2], &c.b[0], &c.b[1], &c.b[2], &c.centre, &c.edge, &c.w) != 11)
            continue;
        c.pre = l.size() >= 4 && l.compare(l.size() - 4, 4, " pre") == 0;
        out.push_back(c);
    }
    return out;
}
// The rule's constants and the flush's order from the install's exe: the two batches 0x5A2A20 flushes (MOV ECX, imm32 / CALL; MOV
// ECX, imm32 / JMP 0x5A2EE0), the wrapper's batch (0x5A2958 MOV ECX, imm32), FPATAN at 0x5A2BFC and the FADD of [0x5D3E88] at
// 0x5A2C3E. Another build fails closed (the game's line draws stay, named)
struct LineRule
{
    u32 order[2] = {};
    double halfPi = 0;
};
bool LineRuleOf(const std::string& install, LineRule& r, std::string& why)
{
    auto bytes = [&](u32 va, u8* out, int n) {
        for (int i = 0; i < n; i += 4)
        {
            u32 v = 0;
            if (!ExeDword(install, va + static_cast<u32>(i), v))
                return false;
            memcpy(out + i, &v, (std::min)(4, n - i));
        }
        return true;
    };
    u8 flush[16] = {}, wrap[8] = {}, atan[4] = {}, add[8] = {};
    if (!bytes(0x5A2A20, flush, 16) || !bytes(0x5A2958, wrap, 8) || !bytes(0x5A2BFC, atan, 4) || !bytes(0x5A2C3E, add, 8))
        return why = "the exe's line batch code (0x5A2A20 ..) not read", false;
    static const u8 kAdd[6] = {0xDC, 0x05, 0x88, 0x3E, 0x5D, 0x00};
    if (flush[0] != 0xB9 || flush[5] != 0xE8 || flush[10] != 0xB9 || flush[15] != 0xE9 || wrap[1] != 0xB9 || atan[0] != 0xD9 || atan[1] != 0xF3 ||
        memcmp(add, kAdd, 6))
        return why = "the exe's line batch code differs from 0x5A2A20 / 0x5A2958 / 0x5A2BFC / 0x5A2C3E's (another build: not drawn)", false;
    memcpy(&r.order[0], flush + 1, 4), memcpy(&r.order[1], flush + 11, 4);
    u32 wrapped = 0;
    memcpy(&wrapped, wrap + 2, 4);
    if (wrapped != r.order[1])
        return why = benchfmt::Fmt("the wrapper's batch %08X is not the one flushed last (%08X)", wrapped, r.order[1]), false;
    if (!ExeDouble(install, 0x5D3E88, r.halfPi))
        return why = "the line rule's constant 0x5D3E88 not read", false;
    return true;
}
// one batch's draw: its lines' quads by 0x5A2A40's rule, the flush's states (above)
DrawCmd LineDraw(const std::vector<const LineCall*>& calls, const LineRule& r, int W, int H, const TextScreen& ts, const InstallStates& states)
{
    DrawCmd d = TextCmd(nullptr, 2, ts, states.rs, states.stage0Mip, "line batch");
    d.fvf = 0x42, d.stride = 16, d.prim = 4;
    d.rs[14] = 1, d.rs[23] = 4, d.rs[136] = 1; // (ZWRITE, ZFUNC as the draws held them - no z test: ZENABLE 0; CLIPPING on)
    d.stages = 0;                              // (stages 0 and 1 DISABLE: the vertex colour alone)
    d.st[0].tex = nullptr;
    d.world = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1};
    d.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    d.proj = {F32(2.0 / W), 0, 0, 0, 0, F32(-2.0 / H), 0, 0, 0, 0, 1, 0, -1, 1, 0.5f, 1};
    auto put = [&d](float x, float y, float z, u32 c) {
        const size_t at = d.verts.size();
        d.verts.resize(at + 16);
        memcpy(&d.verts[at], &x, 4), memcpy(&d.verts[at + 4], &y, 4), memcpy(&d.verts[at + 8], &z, 4), memcpy(&d.verts[at + 12], &c, 4);
    };
    for (const LineCall* c : calls)
    {
        const u16 n = static_cast<u16>(d.verts.size() / 16);
        const float dx = F32(static_cast<double>(c->b[0]) - c->a[0]), dy = F32(static_cast<double>(c->b[1]) - c->a[1]);
        const float t = F32(std::atan2(static_cast<double>(dx), static_cast<double>(dy)) + r.halfPi);
        const float s = F32(std::sin(static_cast<double>(t)) * c->w);
        const float k = F32(static_cast<double>(F32(std::cos(static_cast<double>(t)))) * c->w);
        put(c->a[0], c->a[1], c->a[2], c->centre);
        put(F32(static_cast<double>(c->a[0]) + s), F32(static_cast<double>(c->a[1]) + k), c->a[2], c->edge);
        put(c->b[0], c->b[1], c->b[2], c->centre);
        put(F32(static_cast<double>(c->b[0]) + s), F32(static_cast<double>(c->b[1]) + k), c->b[2], c->edge);
        put(c->a[0], c->a[1], c->a[2], c->centre);
        put(F32(static_cast<double>(c->a[0]) - s), F32(static_cast<double>(c->a[1]) - k), c->a[2], c->edge);
        put(c->b[0], c->b[1], c->b[2], c->centre);
        put(F32(static_cast<double>(c->b[0]) - s), F32(static_cast<double>(c->b[1]) - k), c->b[2], c->edge);
        for (int q : {0, 1, 2, 2, 3, 1, 4, 5, 6, 6, 7, 5})
            d.idx.push_back(static_cast<u16>(n + q));
    }
    d.prims = static_cast<u32>(d.idx.size() / 3);
    return d;
}
// what drew a line, by its logged caller (the return address inside it)
std::string LineSource(u32 from)
{
    if (from >= 0x4EADA0 && from < 0x4EBDDF)
        return "contact box";
    if (from >= 0x4F2070 && from < 0x4F2220)
        return "lead cross";
    if (from >= 0x4EBDE0 && from < 0x4EBF70)
        return "waypoint";
    return benchfmt::Fmt("caller %08X", from);
}

// ---- The 3D views' wire (the ship and target panels; 5 Dec 2026, wirecap / wirecap2 / wire3). ViewDrawObject 0x406510 (core\
// flexe.h) draws a view's scene - the parts ViewWireBuild 0x405B10 made for the watched object, one per engine instance of its
// model and mounted equipment - as one line list (fvf 0x42, XYZ | DIFFUSE): the drawn parts' vertices in order, each part's
// indices after the vertices before it, each vertex in its part's colour (ViewPrepare's, by health). From the records alone:
//   the parts   from the build (wire.txt): each part's model file (carch, else arch), its VWireData by the logged header, its
//               vertices through TransformXform at 53-bit (the build's cw 027F) with the transform logged at the build
//               (model.cpp LoadWirePart, engmath.h TransformXform53); the colours and the drawn flags the view line's
//   the world   MulTransform(the camera's view, the pose) (state 7 set: the view identity), as the row-vector 4 x 4 times
//               diag(1, 1, -1, 1) (engmath.h ViewOfCamera, MulTransform, D3DWorldFlipZ); the camera's pose is the owner's +0x3BC
//   the camera  CamProject 0x422910 -> 0x422820: rp8's perspective from the camera (owner +0x3B8)'s +0x9C vertical half-angle,
//               +0xA0 ratio, +0xA4 near, +0xA8 far; the viewport CamViewport 0x422610 from its rectangle +0xAC..+0xB8
//               (x = left, y = top, w = right - left + 1, h = bottom - top + 1)
//   the states  ViewDrawObject's tables: 0x5C7608 LIGHTING 0, SPECULARENABLE 0, ALPHABLENDENABLE 0, no texture; 0x5C7628
//               COLORVERTEX 1, DIFFUSEMATERIALSOURCE 1; 0x5C7650 stage 0 colour and alpha DISABLE; the rest the pass's as
//               the line batches hold them (ZWRITE 1, ZFUNC 4, CLIPPING 1: who sets ZFUNC 4 not traced; the check holds it)
// Every view line comes just before its draw (the draw log's next number). The records alone place the wire where the panel's
// draw 0x4E7890 calls the view: right after the drawn child whose control is the panel's +0x494 (its vt+8 returning the control
// itself), read from the record's r3 bytes (capture.h WireAfterChild; in the frames captured so far that child is the
// background); a record that does not say leaves the wire out of the records alone, named.
// Not built (fails closed, named): a view line or build that faulted, state 7 not 1, a build not at 53-bit, a part not drawn or
// of the mesh path (0x406200: never seen), a part whose instance or counts differ from the build's, a model file, wire or
// VMeshData missing, counts that differ from the game's. No wire facts (the capture holds none: no wire.txt, no `view` line, no
// build of the view's cache before the frame): the game's draw stays, named so (frame_compare.py leaves view.unrecorded out).
DrawCmd WireDraw(const TextScreen& ts, const InstallStates& states, const std::string& tag)
{
    DrawCmd d = TextCmd(nullptr, 0, ts, states.rs, states.stage0Mip, tag);
    d.fvf = 0x42, d.stride = 16, d.prim = 2;
    d.rs[14] = 1, d.rs[23] = 4, d.rs[136] = 1;                         // (the pass's, as the line batches hold them)
    d.rs[137] = 0, d.rs[29] = 0, d.rs[27] = 0, d.rs[141] = 1, d.rs[145] = 1; // (0x5C7608, 0x5C7628)
    d.stages = 0;                                                      // (0x5C7650: stage 0 colour and alpha DISABLE)
    d.st[0].tex = nullptr;
    d.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    return d;
}
// The wire of one view line. False with `why`; `recorded` false when the capture holds no wire facts for it (no wire.txt, no
// build of its cache), true when they are there and the wire was refused (or built)
bool BuildViewWire(Install& in, const Capture& cap, const ViewDraw& v, const TextScreen& ts, const InstallStates& states, const std::string& tag,
                   DrawCmd& d, std::string& why, bool& recorded)
{
    recorded = false;
    if (cap.wireLog == 0)
        return why = "no wire.txt (a capture before it)", false;
    const u32 cache = v.owner + 0x3A0;
    const WireBuild* b = nullptr;
    for (const WireBuild& w : cap.wireBuilds)
        if (w.cache == cache)
            b = &w; // (the last build of the cache before the frame)
    recorded = true;
    if (cap.wireLog < 0)
        return why = "wire.txt has no `frame " + std::to_string(cap.frame) + "` mark", false;
    if (!b)
        return recorded = false, why = benchfmt::Fmt("no build of the view's cache %08X before the frame in wire.txt", cache), false;
    if (v.fault)
        return why = "the view line faulted", false;
    if (b->fault || !b->ended)
        return why = benchfmt::Fmt("build %d %s", b->id, b->fault ? "faulted" : "has no end line"), false;
    if (v.state7 != 1)
        return why = benchfmt::Fmt("the pipeline's state 7 is %d (the world the pose, the view the camera's: not read)", v.state7), false;
    if (!v.hasPose || !v.hasCam || v.own.size() < 0xF4)
        return why = "the view line lacks its pose, its camera or the owner's bytes to +0x474", false;
    if (((b->cw >> 8) & 3) != 2 || ((b->cw >> 10) & 3) != 0)
        return why = benchfmt::Fmt("the build's x87 control word %04X is not 53-bit, round to nearest", static_cast<unsigned>(b->cw)), false;
    if (v.parts.size() != b->end.size())
        return why = benchfmt::Fmt("the view draws %zu parts, build %d made %zu", v.parts.size(), b->id, b->end.size()), false;
    d = WireDraw(ts, states, tag);
    size_t parts = 0;
    for (size_t pi = 0; pi < v.parts.size(); ++pi)
    {
        const ViewPart& q = v.parts[pi];
        auto e = b->end.find(q.index);
        if (q.index != static_cast<int>(pi) || e == b->end.end() || e->second.inst != q.inst || e->second.nv != q.nv || e->second.ni != q.ni)
            return why = benchfmt::Fmt("part %zu: not the build's (instance or counts)", pi), false;
        if (!q.drawn)
            return why = benchfmt::Fmt("part %zu not drawn (+0x19 clear: never seen, not read)", pi), false;
        if (!q.nv && !q.ni && e->second.path == '-' && !b->parts.count(q.index))
            continue; // (neither interface: no vertices)
        if (e->second.path != 'w')
            return why = benchfmt::Fmt("part %zu: path %c (only the wire path is read: the mesh path 0x406200 never seen)", pi, e->second.path), false;
        auto p = b->parts.find(q.index);
        if (p == b->parts.end() || p->second.fault || p->second.path != "wire" || p->second.inst != q.inst || p->second.nv != q.nv || p->second.ni != q.ni)
            return why = benchfmt::Fmt("part %zu: no whole `part` line of the build agrees with it", pi), false;
        const WirePart& P = p->second;
        WirePoints wp;
        std::string err;
        if (!LoadWirePart(in, P.carch.empty() ? P.arch : P.carch, P.wire, wp, err))
            return why = benchfmt::Fmt("part %zu (%s): %s", pi, P.name.c_str(), err.c_str()), false;
        const std::vector<shipshape::P3>& pts = wp.lines.points;
        if (pts.size() != q.nv || wp.lines.index.size() != q.ni)
            return why = benchfmt::Fmt("part %zu (%s): the model gives %zu:%zu, the game %u:%u", pi, wp.where.c_str(), pts.size(), wp.lines.index.size(),
                                       q.nv, q.ni), false;
        const size_t base = d.verts.size() / 16;
        if (base + pts.size() > 0xFFFF)
            return why = "over 65535 vertices", false;
        for (const shipshape::P3& pt : pts)
        {
            const std::array<float, 3> o = engmath::TransformXform53(P.xf, pt.v);
            const size_t at = d.verts.size();
            d.verts.resize(at + 16);
            memcpy(&d.verts[at], o.data(), 12), memcpy(&d.verts[at + 12], &q.argb, 4);
        }
        for (u32 i : wp.lines.index)
            d.idx.push_back(static_cast<u16>(base + i));
        ++parts;
    }
    if (d.idx.empty() || d.idx.size() % 2)
        return why = benchfmt::Fmt("%zu indices: no line list", d.idx.size()), false;
    d.prims = static_cast<u32>(d.idx.size() / 2);
    auto F = [&v](size_t off) { float x = 0; memcpy(&x, &v.own[off], 4); return x; };
    auto I = [&v](size_t off) { int x = 0; memcpy(&x, &v.own[off], 4); return x; };
    // (the owner's bytes start at +0x380: the camera +0x3B8's +0x9C .. +0xB8 are at +0xD4 .. +0xF0)
    const float vertical = F(0xD4), ratio = F(0xD8), zn = F(0xDC), zf = F(0xE0);
    if (!(vertical > 0 && vertical < 90 && ratio > 0 && zn > 0 && zf > zn))
        return why = benchfmt::Fmt("the camera's projection %g deg, ratio %g, %g .. %g not sane", vertical, ratio, zn, zf), false;
    PerspectiveOf(vertical, ratio, d.proj, zn, zf);
    const int l = I(0xE4), t = I(0xE8), r = I(0xEC), bt = I(0xF0);
    if (l < 0 || t < 0 || r < l || bt < t)
        return why = benchfmt::Fmt("the camera's rectangle %d,%d,%d,%d", l, t, r, bt), false;
    d.vp[0] = static_cast<u32>(l), d.vp[1] = static_cast<u32>(t), d.vp[2] = static_cast<u32>(r - l + 1), d.vp[3] = static_cast<u32>(bt - t + 1);
    d.vpz[0] = 0, d.vpz[1] = 1;
    d.world = engmath::D3DWorldFlipZ(engmath::MulTransform(engmath::ViewOfCamera(v.camxf), v.pose));
    why = benchfmt::Fmt("build %d, %zu parts with a wire, %zu vertices, %zu lines", b->id, parts, d.verts.size() / 16, d.idx.size() / 2);
    return true;
}
// The wire's own check against the game's draw (as the line batches': a disabled stage 0 leaves its other states as they were,
// so classic.cpp's Level2 does not judge it): the vertices, indices and colours bit for bit, the world, view and projection bit
// for bit (-0 is not +0), the viewport, every render state but 181 (the chain's 'SSAA' marker, no native draw sets it), stage 0
// colour and alpha DISABLE with no texture. Empty: equal
std::string WireL2(const DrawCmd& n, const DrawCmd& g, const std::string& gameTex0)
{
    std::string d;
    if (g.fvf != n.fvf || g.prim != n.prim || g.stride != n.stride || g.prims != n.prims)
        d += benchfmt::Fmt(" draw fvf %X prim %d stride %u, %u lines (records %u)", g.fvf, g.prim, g.stride, g.prims, n.prims);
    if (g.verts != n.verts)
    {
        size_t first = SIZE_MAX, count = 0;
        for (size_t v = 0; v < (std::min)(g.verts.size(), n.verts.size()) / 16; ++v)
            if (memcmp(&g.verts[v * 16], &n.verts[v * 16], 16))
                ++count, first = (std::min)(first, v);
        d += benchfmt::Fmt(" vertices differ (%zu of %zu; %zu in the game; the first %zu)", count, n.verts.size() / 16, g.verts.size() / 16, first);
    }
    if (g.idx != n.idx)
        d += " indices differ";
    if (memcmp(g.world.data(), n.world.data(), 64))
        d += " world differs";
    if (memcmp(g.view.data(), n.view.data(), 64))
        d += " view differs";
    if (memcmp(g.proj.data(), n.proj.data(), 64))
        d += " projection differs";
    if (memcmp(g.vp, n.vp, sizeof g.vp) || g.vpz[0] != n.vpz[0] || g.vpz[1] != n.vpz[1])
        d += benchfmt::Fmt(" viewport %u,%u,%u,%u (records %u,%u,%u,%u)", g.vp[0], g.vp[1], g.vp[2], g.vp[3], n.vp[0], n.vp[1], n.vp[2], n.vp[3]);
    std::set<int> keys;
    for (const auto& r : g.rs)
        keys.insert(r.first);
    for (const auto& r : n.rs)
        keys.insert(r.first);
    for (int s : keys)
    {
        if (s == 181)
            continue;
        auto gn = g.rs.find(s);
        auto nn = n.rs.find(s);
        if (gn == g.rs.end() || nn == n.rs.end() || gn->second != nn->second)
            d += benchfmt::Fmt(" rs%d %s/game %s", s, nn == n.rs.end() ? "unset" : benchfmt::Fmt("%X", nn->second).c_str(),
                               gn == g.rs.end() ? "unset" : benchfmt::Fmt("%X", gn->second).c_str());
    }
    auto op = [&g](int t) {
        auto f = g.st[0].tss.find(t);
        return f == g.st[0].tss.end() ? 0u : f->second;
    };
    if (op(1) != 1 || op(4) != 1 || gameTex0 != "0" || n.stages != 0)
        d += benchfmt::Fmt(" stage 0 colour / alpha op %u / %u, texture %s (records: DISABLE, none)", op(1), op(4), gameTex0.c_str());
    return d;
}

// ---- The damage arcs (plan_050 unit 18, hole 2; read 4 Dec 2026). HUD_DamageIndicator's draw (vt 0x5D804C's +0x34: 0x4D65F0),
// with the option table's 6 and 10 set and a player ship: four mesh holders (+0x32C, +0x358, +0x384, +0x3B0, each 0x2C bytes,
// HUD_damagebottom.3db, posed by the game in four quarter turns), drawn in the order +0x358, +0x32C, +0x384, +0x3B0, each only
// when its intensity (the holder's +0x28: +0x380, +0x354, +0x3AC, +0x3D8) / 0.7 (0x5D800C) is above 0 (0x5C7474), the share a
// = min(that, 0.8) (0x5D8010). The colour bytes from 0x679BA8 (written by the exe's initialiser at 0x561C40: R, G, B, A)
// in the order R, B, G - the green and blue swapped, all four arcs (0x4D667A .. 0x4D6727; 0x4D6A40 for the last two) - each
// ftol(c / 255 x 255) clamped to a byte (0x4104C0), the alpha ftol(a x 255); 0x4A1AF0 writes them to the holder's colour
// (+0x14, +0x18, +0x1C, and +0x24 the alpha, each byte / 255), which a HUDIconMaterial takes as its ambient and diffuse alpha;
// then the Renderer draws the instance with the UI camera at scale 1 (vt+0x1C). Not drawn: the hit's fade (the intensity is
// the records' at the frame).
constexpr u32 kDamageDraw = 0x4D65F0;
// the damage colour 0x679BA8 as the initialiser writes it (MOV AL,imm8 / MOV BYTE [0x679BA8],imm8 / MOV [0x679BA9],AL /
// MOV [0x679BAA],AL / MOV BYTE [0x679BAB],imm8): R, G, B, A; false with `why` when the bytes are not those instructions
bool DamageColourOf(const std::string& install, u8 rgba[4], std::string& why)
{
    u8 b[28] = {};
    for (u32 i = 0; i < 28; i += 4)
    {
        u32 v = 0;
        if (!ExeDword(install, 0x561C40 + i, v))
            return why = "the exe's initialiser 0x561C40 not read", false;
        memcpy(b + i, &v, 4);
    }
    static const u8 shape[] = {0xB0, 0, 0xC6, 0x05, 0xA8, 0x9B, 0x67, 0x00, 0, 0xA2, 0xA9, 0x9B, 0x67, 0x00, 0xA2, 0xAA, 0x9B, 0x67, 0x00, 0xC6, 0x05, 0xAB, 0x9B, 0x67, 0x00, 0};
    for (size_t i = 0; i < sizeof shape; ++i)
        if (i != 1 && i != 8 && i != 25 && b[i] != shape[i])
            return why = "the exe's 0x561C40 is not the damage colour's initialiser", false;
    rgba[0] = b[8], rgba[1] = b[1], rgba[2] = b[1], rgba[3] = b[25];
    return true;
}

// The frame's text made natively from its calls alone (the records-only picture): each painted line's pages and quads, each
// number face's batch, in call order (text_verb.cpp's JudgeText makes the same draws and checks them against the game's). With
// `flushOut`, a frame begun at WorldUpdate's flushes also has the paints queued before its logging began (` pre`: the indicators'
// names and distances, ReadTextLog's withFlush): those go to *flushOut with their own number batches (0x54B11E flushes them)
void RecordText(const FontSet& fs, const std::string& drawsPath, const TextScreen& sc,
                const InstallStates& states, std::vector<DrawCmd>& uiOut, std::ostringstream& report, std::vector<DrawCmd>* flushOut = nullptr)
{
    const std::vector<TextLog> logs = ReadTextLog(drawsPath, flushOut != nullptr);
    std::map<std::string, std::unique_ptr<GameFont>> fonts;
    std::map<std::string, std::unique_ptr<NumberFace>> faces;
    std::map<std::string, DrawCmd> batches; // (by "<pre|ui> <font>": one batch per face and flush)
    std::vector<std::string> batchOrder;
    TextScratch scratch(fs.cap);
    int lines = 0, numbers = 0, missing = 0, flushed = 0;
    auto colours = [](const TextLog& t, TextPaint& p) {
        const u32 tint = t.hex("tint"), col = t.hex("colour");
        p.tint = (tint & 0xFF000000u) | ((tint & 0xFF) << 16) | (tint & 0xFF00) | ((tint >> 16) & 0xFF);
        p.shadowColour = (tint & 0xFF000000u) | ((col & 0xFF) << 16) | (col & 0xFF00) | ((col >> 16) & 0xFF);
        p.shadow = t.num("shadow") != 0;
    };
    for (const TextLog& t : logs)
    {
        if (t.kind == "textbox" || (t.kind == "textpaint" && t.text.empty()))
            continue; // (the layout's result is the paints that follow it; an empty string paints nothing)
        std::vector<DrawCmd>& out = t.pre ? *flushOut : uiOut;
        flushed += t.pre;
        const std::string nick = t.s("font");
        const FontDef* def = FindFont(fs, nick);
        if (!def)
        {
            report << "text \"" << Utf8(t.text) << "\": font " << nick << " not in fonts.ini\n";
            ++missing;
            continue;
        }
        auto& f = fonts[nick];
        if (!f)
            f = std::make_unique<GameFont>(*def, sc);
        TextPaint p;
        p.x = t.f("origin", 0), p.y = t.f("origin", 1);
        colours(t, p);
        if (t.kind == "numpaint")
        {
            ++numbers;
            auto& face = faces[nick];
            if (!face)
            {
                face = std::make_unique<NumberFace>();
                if (!BuildNumberFace(scratch, *f, *face))
                    report << "number face " << nick << ": " << face->error << "\n";
            }
            const std::string key = (t.pre ? "pre " : "ui ") + nick;
            if (!batches.count(key))
                batchOrder.push_back(key);
            std::vector<u8> glyphs;
            const std::string gh = t.s("glyphs");
            for (size_t k = 0; k + 2 <= gh.size(); k += 2)
                glyphs.push_back(static_cast<u8>(strtoul(gh.substr(k, 2).c_str(), nullptr, 16)));
            p.tag = "numbers " + nick;
            PaintNumber(*face, glyphs, p, sc, states.rs, states.stage0Mip, batches[key]);
            continue;
        }
        ++lines;
        TextImage img;
        if (!scratch.Rasterize(*f, t.text, img))
        {
            report << "text \"" << Utf8(t.text) << "\": " << img.error << "\n";
            ++missing;
            continue;
        }
        p.trimLeft = t.f("trims", 0), p.trimRight = t.f("trims", 1);
        p.tag = "text \"" + Utf8(t.text) + "\"";
        PaintText(img, p, sc, states.rs, states.stage0Mip, out);
    }
    for (const std::string& key : batchOrder) // the number batches after the lines (0x417F10 flushes the faces last)
        if (!batches[key].verts.empty())
            (key.rfind("pre ", 0) ? uiOut : *flushOut).push_back(batches[key]);
    report << "text from the records: " << lines << " lines, " << numbers << " number strings in " << batchOrder.size()
           << " face batches" << (missing ? ", " + std::to_string(missing) + " not made" : std::string())
           << (flushed ? "; " + std::to_string(flushed) + " of them queued before the pass (WorldUpdate's text flush)" : std::string()) << "\n";
}

// The frame's text for another install or size (audit 326_ E4): each logged box (`textbox`, in the capture's pixels) mapped to the
// target's screen through both interface projections, moved with the control that holds it (the smallest drawn control whose
// box, projected, holds the box's corner; its rebase delta), then laid out anew in the target's font for its screen
// (LayoutText: 0x4143C0's rule) and painted as the game paints it; a number box's string (its `numpaint` glyphs) placed by
// the box's alignment from the glyphs' advances. The colours and the shadow are the logged paint's. What has no box is named.
// With edits (the State tab's, ReadFrameEdits): a box whose holder is a hidden part (or a hidden part's child) is not painted,
// and a box with a changed string is laid out with that string.
void RebasedText(const FontSet& fs, const std::string& drawsPath, const TextScreen& sc, const InstallStates& states, const ScreenMap& map,
                 const std::vector<Control>& before, const std::vector<Control>& after, std::vector<DrawCmd>& out, std::ostringstream& report,
                 const FrameEdits* edits)
{
    const std::vector<TextLog> logs = ReadTextLog(drawsPath);
    std::map<std::string, std::unique_ptr<GameFont>> fonts;
    std::map<std::string, std::unique_ptr<NumberFace>> faces;
    std::map<std::string, DrawCmd> batches;
    std::vector<std::string> batchOrder;
    TextScratch scratch(fs.cap);
    int boxes = 0, lines = 0, numbers = 0, missing = 0, owned = 0, nearest = 0, hiddenBoxes = 0;
    // the control holding a screen point at the capture's size (before the rebase): its index, or -1
    auto ownerOf = [&](float x, float y) {
        int best = -1;
        float bestArea = 0;
        for (size_t i = 0; i < before.size(); ++i)
        {
            const Control& k = before[i];
            if (!k.drawn || !(k.box[0] > 0) || !(k.box[1] > 0))
                continue;
            const float p[3] = {k.m[9] + k.pos[0], k.m[10] + k.pos[1], k.m[11] + k.pos[2]}; // (the base setter's place: 0x5A0880)
            const float z = p[2] < 0 ? -p[2] : 1.0f;
            const float x0 = (map.from[0] * (p[0] - k.box[0]) / z + 1) * 0.5f * map.fw, x1 = (map.from[0] * (p[0] + k.box[0]) / z + 1) * 0.5f * map.fw;
            const float y0 = (1 - map.from[5] * (p[1] + k.box[1]) / z) * 0.5f * map.fh, y1 = (1 - map.from[5] * (p[1] - k.box[1]) / z) * 0.5f * map.fh;
            if (x < x0 - 0.5f || x > x1 + 0.5f || y < y0 - 0.5f || y > y1 + 0.5f)
                continue;
            const float area = (x1 - x0) * (y1 - y0);
            if (best < 0 || area < bestArea)
                best = static_cast<int>(i), bestArea = area;
        }
        if (best >= 0)
            return best;
        // no box holds it (the panels are image controls whose records carry no box): the drawn model's anchor nearest to it,
        // within a quarter of the screen's width (a HUD panel's text stands on its panel); counted apart in the report
        float bestD = 0.25f * static_cast<float>(map.fw);
        for (size_t i = 0; i < before.size(); ++i)
        {
            const Control& k = before[i];
            if (!k.drawn || k.model.empty())
                continue;
            const float p[3] = {k.m[9] + k.pos[0], k.m[10] + k.pos[1], k.m[11] + k.pos[2]};
            const float z = p[2] < 0 ? -p[2] : 1.0f;
            const float ax = (map.from[0] * p[0] / z + 1) * 0.5f * map.fw, ay = (1 - map.from[5] * p[1] / z) * 0.5f * map.fh;
            const float dd = std::sqrt((ax - x) * (ax - x) + (ay - y) * (ay - y));
            if (dd < bestD)
                bestD = dd, best = static_cast<int>(i), ++nearest;
        }
        return best;
    };
    for (size_t i = 0; i < logs.size(); ++i)
    {
        const TextLog& t = logs[i];
        if (t.kind != "textbox")
            continue;
        const int boxIndex = boxes++;
        const auto edit = edits ? edits->texts.find(boxIndex) : std::map<int, std::wstring>::const_iterator();
        const bool textEdited = edits && edit != edits->texts.end();
        const std::wstring& str = textEdited ? edit->second : t.text;
        // the paints this box made (up to the next box): their colours, shadow and number glyphs
        std::vector<const TextLog*> paints;
        for (size_t j = i + 1; j < logs.size() && logs[j].kind != "textbox"; ++j)
            paints.push_back(&logs[j]);
        if (paints.empty())
            continue; // (laid out but painted nothing: an empty string; ReadFrameEdits refuses a string for it: no colours recorded)
        const std::string nick = t.s("font");
        const FontDef* def = FindFont(fs, nick);
        if (!def)
        {
            report << "text \"" << Utf8(str) << "\": font " << nick << " not in the target's fonts.ini\n";
            ++missing;
            continue;
        }
        auto& f = fonts[nick];
        if (!f)
            f = std::make_unique<GameFont>(*def, sc);
        // the box on the target's screen
        float bx = t.f("box", 0), by = t.f("box", 1), bx1 = bx + t.f("box", 2), by1 = by + t.f("box", 3);
        float dx = 0, dy = 0, z = 1;
        const int own = ownerOf(bx + 0.5f, by + 0.5f);
        if (own >= 0 && edits && edits->hiddenAll.count(static_cast<size_t>(own)))
        {
            ++hiddenBoxes; // (its holder hidden by the edit: the text goes with it)
            continue;
        }
        if (own >= 0)
        {
            ++owned;
            const Control& a = before[static_cast<size_t>(own)];
            const Control& b = after[static_cast<size_t>(own)];
            dx = (b.m[9] + b.pos[0]) - (a.m[9] + a.pos[0]);
            dy = (b.m[10] + b.pos[1]) - (a.m[10] + a.pos[1]);
            z = a.m[11] + a.pos[2];
        }
        map.Point(bx, by, z, dx, dy);
        map.Point(bx1, by1, z, dx, dy);
        const float box[4] = {bx, by, bx1 - bx, by1 - by};
        const unsigned hA = static_cast<unsigned>(t.f("align", 0)), vA = static_cast<unsigned>(t.f("align", 1));
        TextPaint p;
        const u32 tint = paints[0]->hex("tint"), col = paints[0]->hex("colour");
        p.tint = (tint & 0xFF000000u) | ((tint & 0xFF) << 16) | (tint & 0xFF00) | ((tint >> 16) & 0xFF);
        p.shadowColour = (tint & 0xFF000000u) | ((col & 0xFF) << 16) | (col & 0xFF00) | ((col >> 16) & 0xFF);
        p.shadow = paints[0]->num("shadow") != 0;
        p.trimLeft = t.f("trims", 0) ? t.f("trims", 0) * map.ScaleX() : 0, p.trimRight = t.f("trims", 1) ? t.f("trims", 1) * map.ScaleX() : 0;
        if (paints[0]->kind == "numpaint")
        {
            ++numbers;
            auto& face = faces[nick];
            if (!face)
            {
                face = std::make_unique<NumberFace>();
                if (!BuildNumberFace(scratch, *f, *face))
                    report << "number face " << nick << ": " << face->error << "\n";
                batchOrder.push_back(nick);
            }
            std::vector<u8> glyphs;
            const std::string gh = paints[0]->s("glyphs");
            for (size_t k = 0; k + 2 <= gh.size(); k += 2)
                glyphs.push_back(static_cast<u8>(strtoul(gh.substr(k, 2).c_str(), nullptr, 16)));
            float width = 0;
            for (const u8 g : glyphs)
                width += g < 17 ? static_cast<float>(face->adv[g]) : 0;
            p.x = hA == 1 ? box[0] + (box[2] - width) / 2 : hA == 2 ? box[0] + box[2] - width : box[0];
            p.y = box[1];
            p.tag = "numbers " + nick;
            PaintNumber(*face, glyphs, p, sc, states.rs, states.stage0Mip, batches[nick]);
            continue;
        }
        const bool multi = t.num("ml") != 0;
        const int maxLines = t.num("max") ? t.num("max") : 32767;
        for (const TextLine& l : LayoutText(*f, str, box, hA, vA, multi, maxLines))
        {
            ++lines;
            TextImage img;
            if (!scratch.Rasterize(*f, l.text, img))
            {
                report << "text \"" << Utf8(l.text) << "\": " << img.error << "\n";
                ++missing;
                continue;
            }
            TextPaint lp = p;
            lp.x = l.x, lp.y = l.y, lp.tag = "text \"" + Utf8(l.text) + "\"";
            PaintText(img, lp, sc, states.rs, states.stage0Mip, out);
        }
    }
    for (const std::string& nick : batchOrder)
        if (!batches[nick].verts.empty())
            out.push_back(batches[nick]);
    report << "text re-laid for the target: " << boxes << " boxes (" << owned << " moved with a control: the one holding it, or the nearest "
           << "drawn model's anchor - " << nearest << " nearer-anchor steps), " << lines << " lines, "
           << numbers << " number strings" << (missing ? ", " + std::to_string(missing) + " not made" : std::string())
           << (hiddenBoxes ? ", " + std::to_string(hiddenBoxes) + " left out with their hidden part" : std::string()) << "\n";
}
} // namespace

int FrameMain(int argc, char** argv)
{
    const std::string install = Arg(argc, argv, "--install"), capDir = Arg(argc, argv, "--cap");
    const int frame = atoi(Arg(argc, argv, "--frame", "0").c_str());
    bool recordsOnly = Flag(argc, argv, "--records-only");
    if (install.empty() || capDir.empty())
        return fprintf(stderr, "flbench classic frame: --install <game folder> --cap <capture folder> needed\n"), 1;
    Capture cap;
    if (!ReadCapture(capDir, frame, cap))
        return fprintf(stderr, "flbench classic frame: %s\n", cap.error.c_str()), 1;
    std::string out = Arg(argc, argv, "--out", capDir + "\\frame_" + std::to_string(frame) + ".e2.bmp");
    const std::string chainArg = Arg(argc, argv, "--chain");
    std::ostringstream report;
    // the install this picture is of: proven or not (a proof set in the store: install.cpp ProofStatus)
    {
        std::string key, line;
        ProofStatus(install, key, line);
        report << line << "\n";
    }
    // --from <the capture's install> [--size WxH] (audit 326_ E4): the capture's records drawn for another install or size -
    // the positions moved by both installs' HudShift / exe values (layout.cpp Rebase), the text re-laid in the target's fonts,
    // the target's camera, states, models and chain; always the records-only picture (the game's calls are another install's)
    const std::string from = Arg(argc, argv, "--from");
    int W = cap.w, H = cap.h;
    if (!Arg(argc, argv, "--size").empty() && sscanf_s(Arg(argc, argv, "--size").c_str(), "%dx%d", &W, &H) != 2)
        return fprintf(stderr, "flbench classic frame: --size WxH\n"), 1;
    // --edits <file> (the window's State tab for the game's own HUD, audit 346_ "FINISH 2"): what the classic model takes, changed
    // where it can be drawn. A drawn part hidden (its children with it, and the text the drawer moves with it), a text box's
    // string. Any edit draws the text re-laid from its boxes (the --from path), so an edited string is laid out as the game lays
    // it; a bad line refuses the whole picture (fails closed)
    FrameEdits edits;
    if (!Arg(argc, argv, "--edits").empty())
    {
        std::string why;
        if (!ReadFrameEdits(Arg(argc, argv, "--edits"), cap, capDir + "\\frame_" + std::to_string(frame) + ".draws.txt", edits, why))
            return fprintf(stderr, "flbench classic frame: --edits: %s\n", why.c_str()), 1;
    }
    const bool edited = !edits.hidden.empty() || !edits.texts.empty();
    const bool rebase = !from.empty() || W != cap.w || H != cap.h || edited;
    const std::vector<Control> before = cap.controls;
    if (rebase)
    {
        recordsOnly = true;
        const RebaseResult rr = Rebase(cap, from.empty() ? install : from, install, W, H);
        report << rr.report;
    }
    report << "classic frame " << frame << " " << W << "x" << H << " from " << capDir << " (" << cap.w << "x" << cap.h << ")"
           << (recordsOnly ? " (records only)" : "") << "\n";
    // the records cut short (a FAULT line in the frame's ui.txt): every control after the fault unrecorded, its draws replayed as
    // if no control owned them; frame_compare.py holds the frame NOT PROVEN on this line (fails closed)
    if (cap.recordsFault)
        report << "records cut short: the capture's walk of the controls faulted (a FAULT line in frame_" << frame << ".ui.txt; "
               << cap.controls.size() << " controls recorded before it)\n";
    // a capture taken before the engine poses (E2): the record's own placement (C1's: the frame's 3 x 3 at +0x3C, the position
    // at +0xA8, else the frame's translation), named
    bool anyPose = false;
    for (const Control& k : cap.controls)
        anyPose |= k.hasPose;
    if (!anyPose)
        report << "no engine pose in this capture (before E2): each control placed by its record (+0x3C's 3 x 3, +0xA8 or the frame's translation)\n";

    Install in;
    if (!OpenInstall(install, in))
        return fprintf(stderr, "flbench classic frame: %s\n", in.error.c_str()), 1;
    {
        std::string session;
        std::ifstream lf(capDir + "\\loads.txt");
        std::vector<std::string> order;
        for (std::string l; std::getline(lf, l);)
            if (!l.empty())
                order.push_back(l);
        if (!order.empty())
            LoadSession(in, order, session);
        if (!LoadSessionLog(in, capDir + "\\library.txt", frame, session))
            session += "session: no library.txt: materials by first load (deletions not known)\n";
        report << session;
    }
    std::array<float, 16> proj{};
    std::string how;
    if (!InterfaceProjection(install, W, H, proj, how))
        return fprintf(stderr, "flbench classic frame: %s\n", how.c_str()), 1;
    InstallStates states;
    if (!ReadInstallStates(install, states))
        return fprintf(stderr, "flbench classic frame: %s\n", states.how.c_str()), 1;
    const Wrapper wr = WrapperOf(install, "");
    report << "camera: " << how << "\n";
    // the UI camera as the game held it (the capture's camera line, 0x67DBF8): its vertical half-angle (+0x9C) and ratio
    // (+0xA0) are what 0x422820 hands rp8's set_perspective; taken over the install's computation when present and sane
    if (cap.camera.size() > 0xA0 / 4)
    {
        const float v = cap.camera[0x9C / 4], a = cap.camera[0xA0 / 4];
        if (v > 0 && v < 90 && a > 0 && a < 10)
        {
            std::array<float, 16> p{};
            PerspectiveOf(v, a, p);
            if (p != proj)
                report << "camera: the game's (vertical " << v << ", ratio " << a << ") differs from the install's computation: taken\n";
            proj = p;
        }
    }
    if (cap.mip0 >= 0 && static_cast<u32>(cap.mip0) != states.stage0Mip)
    {
        // rebased: the capture's run-time value only where it differs from its own install's file value (a change the game
        // made at run time, as docked rooms hold 0: 335_), else the target's file value stands
        InstallStates fromStates;
        const bool runtime = !rebase || (ReadInstallStates(from.empty() ? install : from, fromStates) && static_cast<u32>(cap.mip0) != fromStates.stage0Mip);
        if (runtime)
        {
            report << "stage-0 mip filter: " << cap.mip0 << " as the exe held it at the frame (the file's " << states.stage0Mip << ")\n";
            states.stage0Mip = static_cast<u32>(cap.mip0);
        }
    }
    ScreenMap smap;
    if (rebase)
    {
        std::string h2;
        smap.fw = cap.w, smap.fh = cap.h, smap.tw = W, smap.th = H, smap.to = proj;
        if (!InterfaceProjection(from.empty() ? install : from, cap.w, cap.h, smap.from, h2))
            return fprintf(stderr, "flbench classic frame: the capture's install: %s\n", h2.c_str()), 1;
        report << "the capture's camera: " << h2 << "\n";
    }

    // ---- the controls' art: every drawn control whose holder loaded a model, at the pose the engine held for its mesh
    // the class's draw (its vtable's +0x34), read from the install's own exe
    std::map<u32, u32> drawOf;
    auto DrawOf = [&](u32 vt) {
        auto it = drawOf.find(vt);
        if (it != drawOf.end())
            return it->second;
        u32 fn = 0;
        if (!ExeDword(install, vt + 0x34, fn))
            fn = 0;
        return drawOf[vt] = fn;
    };
    std::vector<DrawCmd> natives;
    std::map<u32, size_t> nativesAt; // each control the walk reached: the natives drawn before it (where its rich tiles go)
    std::map<u32, size_t> nativesEnd; // each control built: the natives drawn up to its own draws' end (a 3D view's wire goes there)
    std::vector<std::pair<std::string, std::pair<size_t, size_t>>> spans;
    int drawnCtl = 0, built = 0, noPose = 0, failed = 0, noClock = 0;
    std::vector<const MatDef*> unclocked; // a control's animated materials whose clock its place found no draw for
    // the game's own switch: [0x67DCF0] above 0 at the pass's entry and UiRender draws nothing (0x59E30B), text included
    const bool passSkipped = cap.uiSkip > 0;
    if (passSkipped)
        report << "the game's UI pass drew nothing this frame ([0x67DCF0] = " << cap.uiSkip << " at its entry): no control, no text\n";
    else if (cap.uiSkip < 0)
        report << "the pass's skip count is not in the records (a capture before E2): every drawn control is drawn\n";
    if (cap.options.empty())
        report << "the option table's 6 / 9 / 0x14 are not in the records (a capture before them): taken as set\n";
    // the controls a class's own draw leaves out with their children (the icon button's rule; the tree is in depth-first order,
    // so a parent is met before its children)
    std::set<u32> leftOut;
    int iconSkipped = 0, hiddenByEdit = 0;
    // NN_PlayerInfo's standings fill (kPlayerInfoDraw): built once every control of its window's subtree is (the tree is in
    // depth-first order, so the first control after them that is not its descendant marks the end)
    std::map<u32, size_t> indexOf;
    for (size_t i = 0; i < cap.controls.size(); ++i)
        indexOf.emplace(cap.controls[i].ctl, i);
    std::vector<size_t> pendingFill;
    auto within = [&](size_t i, u32 ancestor) {
        for (int guard = 0; guard < 64; ++guard)
        {
            const u32 p = cap.controls[i].parent;
            if (p == ancestor)
                return true;
            auto it = indexOf.find(p);
            if (!p || it == indexOf.end())
                return false;
            i = it->second;
        }
        return false;
    };
    auto buildFill = [&](const Control& w) {
        auto I32 = [&](size_t off) { int32_t v = 0; if (off + 4 <= w.raw.size()) memcpy(&v, &w.raw[off], 4); return v; };
        if (w.standingsCount < 0 || w.raw.size() < 0x424)
        {
            report << w.name << ": its standings are not in the records (a capture before 326_ \"GAPS\"): the reputation bars' fill not drawn\n";
            ++failed;
            return;
        }
        const int count = I32(0x41C), scroll = I32(0x420);
        if (count != w.standingsCount || w.standings.size() < static_cast<size_t>(count) * 8)
        {
            report << w.name << ": its standings (" << w.standings.size() / 8 << " of " << w.standingsCount << " read) do not match its count "
                   << count << ": the fill not drawn\n";
            ++failed;
            return;
        }
        const size_t a = natives.size();
        for (int row = 0; row < 6; ++row)
        {
            const int r = scroll + row;
            if (r >= count)
                continue;
            if (r < 0)
            {
                report << w.name << ": row " << row << " is the table's " << r << ": the fill not drawn\n";
                ++failed;
                return;
            }
            float s = 0;
            memcpy(&s, &w.standings[static_cast<size_t>(r) * 8 + 4], 4);
            const bool friendly = !(s < 0);
            const u32 barCtl = static_cast<u32>(I32((friendly ? 0x37C : 0x364) + 4 * static_cast<size_t>(row)));
            auto bi = indexOf.find(barCtl);
            const Control* b = bi == indexOf.end() ? nullptr : &cap.controls[bi->second];
            std::string err;
            auto model = b && !b->model.empty() ? LoadModel(in, b->model, err) : nullptr;
            if (!b || !b->hasPose || b->raw.size() < 0xC0 || !model)
            {
                report << w.name << ": row " << row << "'s " << (friendly ? "friendly" : "hostile") << " bar "
                       << (b ? b->name + (b->hasPose ? "" : " (no engine pose)") + (model ? "" : ": " + err) : "not in the records") << ": the fill not drawn\n";
                ++failed;
                return;
            }
            Placement at;
            memcpy(at.m, b->eori, sizeof at.m), memcpy(at.pos, b->epos, sizeof at.pos);
            at.proj = proj, at.w = W, at.h = H, at.tag = b->name + " fill", at.states = &states;
            b->Tint(at.tint);
            std::vector<DrawCmd> bar;
            if (!BuildDraws(in, *model, at, bar, err) || bar.empty())
            {
                report << w.name << ": row " << row << "'s bar " << b->name << ": " << (err.empty() ? "no draw" : err) << "\n";
                ++failed;
                return;
            }
            // the quad over the empty part, in the bar's frame (the game's float steps)
            const float hx = b->F(0xB4), hy = b->F(0xB8), twice = hx + hx, part = twice * s;
            float x0, x1;
            if (friendly)
                x0 = -(hx - part), x1 = hx;
            else
                x0 = -hx, x1 = hx - (-part);
            const float corners[4][2] = {{friendly ? x0 : x1, hy}, {friendly ? x0 : x1, -hy}, {friendly ? x1 : x0, -hy}, {friendly ? x1 : x0, hy}};
            DrawCmd m;
            m.prim = 4, m.fvf = 0x142, m.stride = 24, m.prims = 2, m.idx = {0, 1, 2, 0, 2, 3};
            for (const auto& c : corners)
            {
                const float v[6] = {c[0], c[1], 0.001f, 0, 0, 0};
                const u32 colour = 0x0A000000u; // 0,0,0,10
                const size_t at0 = m.verts.size();
                m.verts.resize(at0 + 24);
                memcpy(&m.verts[at0], v, 12), memcpy(&m.verts[at0 + 12], &colour, 4), memcpy(&m.verts[at0 + 16], &v[3], 8);
            }
            // the interface pass's states as the bar's draw holds them, then the depth and blend calls above and the GL layer's
            // own at glEnd (0x421690: LIGHTING from its GL_LIGHTING flag, off; COLORVERTEX on from its table 0x5C9698); stage 0
            // texture off (glDisable(GL_TEXTURE_2D): COLOROP / ALPHAOP DISABLE), its sampler states as the bar's material left them
            m.rs = bar[0].rs;
            m.rs[7] = 1, m.rs[14] = 1, m.rs[23] = 8, m.rs[27] = 1, m.rs[19] = 2, m.rs[20] = 4, m.rs[137] = 0, m.rs[141] = 1;
            m.st[0].tss = bar[0].st[0].tss;
            for (const auto& t : std::initializer_list<std::pair<int, u32>>{{1, 1}, {2, 2}, {3, 1}, {4, 1}, {5, 2}, {6, 1}, {11, 0}, {24, 0}})
                m.st[0].tss[t.first] = t.second;
            m.st[0].ttSet = false, m.st[1].ttSet = false, m.stages = 1;
            m.world = bar[0].world, m.view = bar[0].view, m.proj = bar[0].proj;
            memcpy(m.vp, bar[0].vp, sizeof m.vp), m.vpz[0] = bar[0].vpz[0], m.vpz[1] = bar[0].vpz[1];
            m.mat = bar[0].mat; // (lighting off: the device does not read it)
            m.tag = b->name + " standing mask";
            natives.push_back(std::move(m));
            for (DrawCmd& d : bar)
            {
                d.rs[7] = 1, d.rs[14] = 1, d.rs[23] = 4, d.rs[19] = 2, d.rs[20] = 4; // (the mask's blend factors stand)
                natives.push_back(std::move(d));
            }
        }
        spans.push_back({w.name + " standings", {a, natives.size()}});
        report << w.name << ": the standings' fill drawn (" << count << " standings, rows from " << scroll << ")\n";
    };
    auto flushFills = [&](size_t next) {
        while (!pendingFill.empty() && (next == SIZE_MAX || !within(next, cap.controls[pendingFill.back()].ctl)))
        {
            buildFill(cap.controls[pendingFill.back()]);
            pendingFill.pop_back();
        }
    };
    // the flat icons (the part records' quads, IconCells above): the records' install's montage names a record, the target's
    // gives its cell and scale (the same file on the installs walked); the record base from this frame's anchors
    std::vector<MontageCell> montSrc, montDst;
    std::string iconWhy;
    u32 iconBase = 0, normalColour = 0;
    int anchors = 0;
    if (ReadMontage(from.empty() ? install : from, montSrc, iconWhy) && ReadMontage(install, montDst, iconWhy) &&
        (normalColour = UiColourNormalOf(install, iconWhy)) != 0)
    {
        std::set<u32> bases;
        for (const Control& k : cap.controls)
            if (DrawOf(k.vt) == kIconButtonDraw && k.raw.size() >= 0x374 && RawU32(k, 0x338) && !k.model.empty())
                for (size_t j = 0; j < montSrc.size(); ++j)
                    if (montSrc[j].model == Lower(k.model))
                        bases.insert(RawU32(k, 0x338) - 0x24u * static_cast<u32>(j)), ++anchors;
        if (bases.size() == 1)
            iconBase = *bases.begin();
        else
            iconWhy = bases.empty() ? "no control whose model buttonmontage.ini lists (no anchor for the part records)"
                                    : std::to_string(bases.size()) + " part record bases from the anchors";
    }
    struct IconSheet
    {
        int sheet = 0;
        std::string name; // the tex_shape
        std::shared_ptr<Texture> tex;
        DrawCmd draw;
        std::vector<std::string> who;
        int flat = 0, turned = 0; // quads queued unrotated / rotated (0x4034A0 keeps them in two lists: their order in the
                                  // flush's draw is not read, so a sheet holding both is not drawn)
    };
    std::vector<IconSheet> iconSheets; // in the order of their first quad
    std::map<int, std::string> sheetWhy;
    const float iconRtn = 1.41421354f;  // 0x5E1514 (sqrt 2 as a float)
    const float iconInset = 0.00390625f; // 0x5D748C (1 / 256)
    // one part's quad as HudDrawPart queues it (0x559900 -> 0x4034A0): `s` the side in the UI camera's space at the place p, the
    // cell's texture coordinates turned by `corner` (0x559900's table 0x559A84: 0 as the cell, 1 u mirrored, 2 v mirrored, 3
    // both); unrotated it is clipped to the screen, rotated by `angle` (|angle| above 1e-5, the double at 0x5C75F0) its corners
    // are (read 4 Dec 2026, 0x4036B1..0x4038E3, each step a float; cx, cy here a half pixel up and left, below): c, s the angle's cosine and sine, X0 = (cx - c hx) - s hy,
    // Y0 = (s hx + cy) - c hy, X1 = (cx - c hx) + s hy, Y1 = (c hy + s hx) + cy, X2 = (s hy + c hx) + cx, Y2 = c hy + (cy - s hx),
    // X3 = (c hx + cx) - s hy, Y3 = (cy - s hx) - c hy, the texture coordinates as the unrotated quad's corners, and the quad is
    // dropped whole unless every corner lies in [0, W) x [0, H). Either way none under a pixel's half width (0x403350: hx < 1).
    // Added to the sheet's draw of `sheets` (one per sheet, in the order of first use)
    auto putQuad = [&](std::vector<IconSheet>& sheets, const std::string& label, const MontageCell& cell, const float* p, float s,
                       u32 colour, int corner, const std::string& who, std::string& why, float angle = 0) {
        if (corner < 0 || corner > 3)
            return why = "corner " + std::to_string(corner) + ": the texture library's own coordinates (0x559900 writes none)", false;
        const float d = -p[2];
        if (!(d > 0))
            return why = "behind the UI camera", false;
        const float rhw = 1.0f / d, hw = static_cast<float>(W) * 0.5f, hh = static_cast<float>(H) * 0.5f;
        const float cx = (1.0f + proj[0] * p[0] * rhw) * hw, cy = (1.0f - proj[5] * p[1] * rhw) * hh;
        const float hx = s * 0.5f * proj[0] * rhw * hw, hy = std::fabs(s * 0.5f * proj[5] * rhw * hh);
        if (!(hx >= 1.0f))
            return true; // (0x403350: no quad)
        const int g = cell.size == 32 ? 8 : 4;
        const float c0 = static_cast<float>(cell.index % g) / static_cast<float>(g), r0 = static_cast<float>(cell.index / g) / static_cast<float>(g);
        float u0 = c0 + iconInset, v0 = r0 + iconInset, u1 = c0 + 1.0f / static_cast<float>(g) - iconInset, v1 = r0 + 1.0f / static_cast<float>(g) - iconInset;
        if (corner & 1)
            std::swap(u0, u1);
        if (corner & 2)
            std::swap(v0, v1);
        const bool turned = std::fabs(angle) > 1e-5f;
        float x0 = cx - hx, x1 = cx + hx, y0 = cy - hy, y1 = cy + hy;
        float X[4] = {}, Y[4] = {};
        const float fw = static_cast<float>(W), fh = static_cast<float>(H);
        if (turned)
        {
            const float c = static_cast<float>(std::cos(static_cast<double>(angle))), sn = static_cast<float>(std::sin(static_cast<double>(angle)));
            // (0x403350's centre is a half pixel above and left of cx, cy: its unrotated edges add the half back - the double 0.5
            // at 0x5C75E8, 0x403518..0x403570 - its rotated corners do not; walk4 4 Dec: the arrow's corners 0.5 px up and left)
            const float rx = cx - 0.5f, ry = cy - 0.5f;
            const float chx = c * hx, shx = sn * hx, chy = c * hy, shy = sn * hy, t = rx - chx, t2 = ry - shx;
            X[0] = t - shy, Y[0] = (shx + ry) - chy, X[1] = t + shy, Y[1] = (chy + shx) + ry;
            X[2] = (shy + chx) + rx, Y[2] = chy + t2, X[3] = (chx + rx) - shy, Y[3] = t2 - chy;
            for (int i = 0; i < 4; ++i)
                if (!(X[i] >= 0 && X[i] < fw && Y[i] >= 0 && Y[i] < fh))
                    return true; // (a corner off the screen: no quad)
        }
        else if (x1 <= 0 || y1 <= 0 || x0 >= fw || y0 >= fh)
            return true; // (wholly off the screen: no quad)
        if (!turned)
        {
            if (x0 < 0)
                u0 = u0 + (0 - x0) / (x1 - x0) * (u1 - u0), x0 = 0;
            if (y0 < 0)
                v0 = v0 + (0 - y0) / (y1 - y0) * (v1 - v0), y0 = 0;
            if (x1 > fw)
                u1 = u1 - (x1 - fw) / (x1 - x0) * (u1 - u0), x1 = fw;
            if (y1 > fh)
                v1 = v1 - (y1 - fh) / (y1 - y0) * (v1 - v0), y1 = fh;
            X[0] = x0, Y[0] = y0, X[1] = x0, Y[1] = y1, X[2] = x1, Y[2] = y1, X[3] = x1, Y[3] = y0;
        }
        const float z = 1.0f - 0.1f * rhw; // (the UI camera's near, 0.1: camera +0xA4)
        IconSheet* sh = nullptr;
        for (IconSheet& x : sheets)
            if (x.sheet == cell.sheet)
                sh = &x;
        if (!sh)
        {
            if (sheetWhy.count(cell.sheet))
                return why = sheetWhy[cell.sheet], false;
            std::string swhy, sname;
            auto tex = LoadIconSheet(install, cell.sheet, sname, swhy);
            if (!tex)
                return why = sheetWhy[cell.sheet] = swhy, false;
            TextScreen ts;
            ts.w = W, ts.h = H;
            IconSheet n;
            n.sheet = cell.sheet, n.name = sname, n.tex = tex;
            n.draw = TextCmd(tex, 2, ts, states.rs, states.stage0Mip, label + " " + sname);
            n.draw.st[0].tss[16] = 2, n.draw.st[0].tss[17] = 2; // (MAG / MIN: no call sets them, rp8's LINEAR stands)
            sheets.push_back(std::move(n));
            sh = &sheets.back();
        }
        DrawCmd& dc = sh->draw;
        const u16 n0 = static_cast<u16>(dc.verts.size() / 32);
        PutIconVert(dc.verts, X[0], Y[0], z, rhw, colour, u0, v0);
        PutIconVert(dc.verts, X[1], Y[1], z, rhw, colour, u0, v1);
        PutIconVert(dc.verts, X[2], Y[2], z, rhw, colour, u1, v1);
        PutIconVert(dc.verts, X[3], Y[3], z, rhw, colour, u1, v0);
        for (int q : {0, 1, 2, 0, 2, 3})
            dc.idx.push_back(static_cast<u16>(n0 + q));
        dc.prims = static_cast<u32>(dc.idx.size() / 3);
        sh->who.push_back(who);
        ++(turned ? sh->turned : sh->flat);
        return true;
    };
    auto addIcon = [&](const Control& k, std::string& why) {
        if (!iconBase)
            return why = iconWhy, false;
        const u32 rec = RawU32(k, 0x338);
        if (rec < iconBase || (rec - iconBase) % 0x24 || (rec - iconBase) / 0x24 >= montSrc.size())
            return why = "its part record is not one of buttonmontage.ini's", false;
        const MontageCell* cell = nullptr;
        for (const MontageCell& c : montDst)
            if (c.model == montSrc[(rec - iconBase) / 0x24].model)
                cell = &c;
        if (!cell || (cell->size != 32 && cell->size != 64))
            return why = montSrc[(rec - iconBase) / 0x24].model + " is not on a 32 or 64 sheet of this install", false;
        const bool inst = RawU32(k, 0x84) != 0xFFFFFFFFu;
        if (k.B(0x337) && inst)
            return why = "+0x337: the wire draw 0x434630 after the part is not drawn natively", false;
        // the colour (0x55B167..)
        const u8 a = k.B(0x330), b331 = k.B(0x331);
        u32 colour;
        if (!(k.state & 1))
            colour = 0xFF808080u;
        else if ((a & 0x40) || ((b331 & 4) && (a & 4)))
            colour = 0xFFFFFF00u;
        else if ((a & 2) || ((a & 1) && (b331 & 8)))
            return why = "the rollover colour (0x561DA0 pulses on a clock the records do not hold)", false;
        else
            colour = normalColour;
        if (a & 0x20)
            colour = 0xFFFFFFFFu;
        if (k.B(0x336))
            colour = static_cast<u32>(k.B(0x373)) << 24 | static_cast<u32>(k.B(0x370)) << 16 | static_cast<u32>(k.B(0x371)) << 8 | k.B(0x372);
        // the place and the side
        float p[3];
        if (inst)
        {
            if (!k.hasPose)
                return why = "its instance's position is not in the records", false;
            memcpy(p, k.epos, sizeof p);
        }
        else
            for (int i = 0; i < 3; ++i)
                p[i] = k.pos[i] + k.m[9 + i];
        float s = cell->scale;
        if (s == 0)
        {
            if (!inst || !(k.radius > 0))
                return why = "scale 0 and " + std::string(inst ? "no extent recorded" : "no instance"), false;
            s = k.radius;
        }
        return putQuad(iconSheets, "flat icons", *cell, p, s * iconRtn, colour, 0, k.name, why);
    };
    // the indicator parts WorldUpdate's flush draws before the UI pass (ReadParts above): the frame's `part ... pre` lines, each
    // record named by its address as the icons' (the same array: buttonmontage.ini's third section continues it), drawn first.
    // A sheet with a part not built (a rotated arrow, a record not in the file) is not drawn: the game's draw of it stays (named)
    std::vector<IconSheet> partSheets;
    std::string partsHow;
    int partsPre = 0, partsLate = 0;
    {
        bool hudFlush = false;
        const std::vector<PartCall> parts = ReadParts(capDir + "\\frame_" + std::to_string(frame) + ".draws.txt", hudFlush);
        std::set<int> badSheets;
        std::vector<std::string> bad;
        for (const PartCall& pc : parts)
        {
            if (!pc.pre)
            {
                ++partsLate; // (queued inside the UI pass: flushed with the icons' batch - not met in the walks, not drawn)
                continue;
            }
            ++partsPre;
            if (!hudFlush || rebase)
                continue;
            std::string why;
            const MontageCell* cell = nullptr;
            const u32 at = iconBase && pc.rec >= iconBase && (pc.rec - iconBase) % 0x24 == 0 ? (pc.rec - iconBase) / 0x24 : 0xFFFFFFFFu;
            if (at < montSrc.size())
                for (const MontageCell& c : montDst)
                    if (c.model == montSrc[at].model)
                        cell = &c;
            const std::string name = at < montSrc.size() ? montSrc[at].model : "record " + benchfmt::Fmt("%08X", pc.rec);
            if (!iconBase)
                why = iconWhy;
            else if (!cell || (cell->size != 32 && cell->size != 64))
                why = name + " is not a part of a 32 or 64 sheet of buttonmontage.ini";
            else
            {
                const u32 colour = static_cast<u32>(pc.rgba[3]) << 24 | static_cast<u32>(pc.rgba[0]) << 16 | static_cast<u32>(pc.rgba[1]) << 8 | pc.rgba[2];
                if (putQuad(partSheets, "indicator parts", *cell, pc.pos, pc.scale, colour, pc.corner, name, why, pc.angle))
                    continue;
            }
            if (cell)
                badSheets.insert(cell->sheet);
            bad.push_back(why);
        }
        for (const IconSheet& sh : partSheets)
            if (sh.flat && sh.turned)
                badSheets.insert(sh.sheet), bad.push_back(sh.name + " holds " + std::to_string(sh.flat) + " unrotated and " + std::to_string(sh.turned) +
                                                         " rotated quads (their order in the flush's draw is not read)");
        if (!badSheets.empty())
            partSheets.erase(std::remove_if(partSheets.begin(), partSheets.end(), [&](const IconSheet& s) { return badSheets.count(s.sheet) > 0; }),
                             partSheets.end());
        size_t nq = 0;
        for (const IconSheet& sh : partSheets)
            nq += sh.who.size();
        partsHow = std::to_string(partsPre) + " queued before the pass" + (partsLate ? ", " + std::to_string(partsLate) + " inside it (not drawn)" : "");
        if (partsPre && !hudFlush)
            partsHow += "; the frame began at the UI pass (no `from=hudflush`): WorldUpdate's flush is not in it, none drawn";
        else if (partsPre && rebase)
            partsHow += "; a rebased picture: none drawn";
        else
            partsHow += "; " + std::to_string(nq) + " quads on " + std::to_string(partSheets.size()) + " sheets";
        for (const std::string& b : bad)
            partsHow += "; not drawn: " + b;
    }
    // the line batches WorldUpdate's flush draws first (0x54B114, before the parts; "The line batches" above): the frame's ` pre`
    // `line` lines, one draw per batch in the flush's order. Not drawn: a capture with no line hook (the game's draws stay, named),
    // a frame not begun at the flushes, a rebased picture (its places never judged), a batch past 0x5A2A40's limit (383 lines: it
    // flushes itself mid-add)
    std::vector<DrawCmd> lineDraws;
    std::string linesHow;
    {
        bool logged = false, hudFlush = false;
        const std::string dp = capDir + "\\frame_" + std::to_string(frame) + ".draws.txt";
        const std::vector<LineCall> lines = ReadLines(dp, logged);
        ReadParts(dp, hudFlush);
        int pre = 0, late = 0;
        for (const LineCall& c : lines)
            ++(c.pre ? pre : late);
        LineRule rule;
        std::string why;
        if (!logged)
            linesHow = "not in the records (a capture before the `line` lines): the game's line draws stay";
        else if (!hudFlush)
            linesHow = std::to_string(pre) + " queued before the pass; the frame began at the UI pass (no `from=hudflush`): none drawn";
        else if (rebase)
            linesHow = std::to_string(pre) + " queued before the pass; a rebased picture: none drawn";
        else if (!LineRuleOf(install, rule, why))
            linesHow = std::to_string(pre) + " queued before the pass; not drawn: " + why;
        else
        {
            TextScreen ts;
            ts.w = W, ts.h = H;
            std::map<std::string, int> bySource;
            for (const u32 batch : rule.order)
            {
                std::vector<const LineCall*> mine;
                for (const LineCall& c : lines)
                    if (c.pre && c.batch == batch)
                        mine.push_back(&c), ++bySource[LineSource(c.from)];
                if (mine.empty())
                    continue;
                if (mine.size() > 383)
                {
                    linesHow += benchfmt::Fmt("; batch %08X: %zu lines, past 0x5A2A40's limit (not drawn)", batch, mine.size());
                    continue;
                }
                lineDraws.push_back(LineDraw(mine, rule, W, H, ts, states));
                lineDraws.back().tag = benchfmt::Fmt("line batch %08X", batch);
            }
            int other = 0;
            for (const LineCall& c : lines)
                other += c.pre && c.batch != rule.order[0] && c.batch != rule.order[1];
            std::string src;
            for (const auto& s : bySource)
                src += (src.empty() ? "" : ", ") + std::to_string(s.second) + " " + s.first;
            linesHow = std::to_string(pre) + " queued before the pass (" + (src.empty() ? "none" : src) + ")" +
                       (other ? ", " + std::to_string(other) + " into another batch (not drawn)" : "") + "; " + std::to_string(lineDraws.size()) +
                       " batch draws" + linesHow;
        }
        if (late)
            linesHow += "; " + std::to_string(late) + " added inside the pass (flushed by UiRender: not drawn)";
    }
    // the gauges (GaugeDraw above): HUD_Core's bars from the frame's `gauge` lines, after its subtree; their places in `natives`
    // for the composite (a screen-quad draw: matched as the icons' sheets are, not by level 2)
    bool gaugesSeen = false;
    const std::vector<GaugeCall> gauges = ReadGauges(capDir + "\\frame_" + std::to_string(frame) + ".draws.txt", gaugesSeen);
    std::vector<size_t> gaugeAt;
    std::vector<size_t> pendingCore;
    int coreSeen = 0;
    std::string barsHow = "no HUD_Core drawn";
    auto buildBars = [&](const Control& c) {
        ++coreSeen;
        if (!gaugesSeen)
        {
            barsHow = "not in the records (a capture before the `gauge` lines): the bars stay the game's";
            report << c.name << ": the gauges' fills are " << barsHow << "\n";
            return;
        }
        BarRule rule;
        std::string why;
        if (!BarRuleOf(install, W, H, rule, why))
        {
            barsHow = why;
            report << c.name << ": the bars not drawn (" << why << ")\n";
            ++failed;
            return;
        }
        TextScreen ts;
        ts.w = W, ts.h = H;
        for (const GaugeCall& g : gauges)
        {
            gaugeAt.push_back(natives.size());
            natives.push_back(GaugeDraw(g, rule, W, H, ts, states));
            report << benchfmt::Fmt("%s: bar y %.9g colour %08X fraction %.9g: %u cells\n", c.name.c_str(), g.y, g.colour, g.fraction,
                                    natives.back().prims / 2);
        }
        barsHow = rule.how;
    };
    // the damage arcs (DamageColourOf above): HUD_DamageIndicator's holders, each a native model draw (level 2 in the composite)
    int arcsDrawn = 0;
    auto buildArcs = [&](const Control& k) {
        for (const int i : {6, 10})
            if (auto o = cap.options.find(i); o != cap.options.end() && o->second == 0)
            {
                report << k.name << ": option " << i << " is 0: the damage arcs not drawn (0x4D65F0)\n";
                return;
            }
        if (k.raw.size() < 0x3DC)
        {
            report << k.name << ": its bytes to +0x3DC are not in the records: the damage arcs not drawn\n";
            return;
        }
        u32 bits[2] = {};
        if (!ExeDword(install, 0x5D800C, bits[0]) || !ExeDword(install, 0x5D8010, bits[1]))
        {
            report << k.name << ": the arcs' constants (0x5D800C, 0x5D8010) not read\n";
            ++failed;
            return;
        }
        float div = 0, cap8 = 0;
        memcpy(&div, &bits[0], 4), memcpy(&cap8, &bits[1], 4);
        u8 rgba[4] = {};
        std::string why;
        if (!DamageColourOf(install, rgba, why))
        {
            report << k.name << ": " << why << "\n";
            ++failed;
            return;
        }
        auto byteOf = [](float unit) { // ftol(unit x 255) (24-bit), clamped to a byte (0x4104C0 / 0x4D6A40)
            const int v = static_cast<int>(F32(static_cast<double>(unit) * 255.0));
            return static_cast<u8>(v < 0 ? 0 : v > 255 ? 255 : v);
        };
        auto unitOf = [](int c) { return F32(static_cast<double>(c) * (1.0 / 255.0)); };
        for (const auto& arc : {std::pair<u32, u32>{0x358, 0x380}, {0x32C, 0x354}, {0x384, 0x3AC}, {0x3B0, 0x3D8}})
        {
            const float a0 = F32(static_cast<double>(k.F(arc.second)) / div);
            if (!(a0 > 0))
                continue; // (TEST AH,41h: not above 0, an unordered compare included)
            const float a = a0 < cap8 ? a0 : cap8;
            const Control::Holder* h = k.HolderAt(arc.first);
            std::string err;
            auto model = h && !h->model.empty() ? LoadModel(in, h->model, err) : nullptr;
            if (!h && k.holders.empty())
            {
                // (a capture before the `hi` lines: the arc stays the game's draw in the composite, named, not a failure)
                report << k.name << benchfmt::Fmt(": the arc at +0x%X (intensity %.9g): its holder's pose is not in the records (a capture "
                                                  "before the `hi` lines): not drawn\n", arc.first, k.F(arc.second));
                continue;
            }
            if (!h || !model)
            {
                report << k.name << benchfmt::Fmt(": the arc at +0x%X (intensity %.9g) not drawn: ", arc.first, k.F(arc.second))
                       << (h ? (h->model.empty() ? std::string("its model not in the records") : err) : "no `hi` line for its holder (the control's other holders have one)") << "\n";
                ++failed;
                continue;
            }
            Placement at;
            memcpy(at.m, h->ori, sizeof at.m), memcpy(at.pos, h->pos, sizeof at.pos);
            at.proj = proj, at.w = W, at.h = H, at.tag = k.name + benchfmt::Fmt(" arc +0x%X", arc.first), at.states = &states;
            const u8 c[4] = {byteOf(unitOf(rgba[0])), byteOf(unitOf(rgba[2])), byteOf(unitOf(rgba[1])), byteOf(a)}; // (R, B, G, a)
            const float tint[5] = {F32(c[0] * 0.003921569f), F32(c[1] * 0.003921569f), F32(c[2] * 0.003921569f), h->tint[3], F32(c[3] * 0.003921569f)};
            memcpy(at.tint, tint, sizeof tint);
            if (memcmp(tint, h->tint, sizeof tint))
                report << k.name << benchfmt::Fmt(": the arc at +0x%X: its colour from the rule %.9g,%.9g,%.9g,%.9g differs from the records' %.9g,%.9g,%.9g,%.9g\n",
                                                  arc.first, tint[0], tint[1], tint[2], tint[4], h->tint[0], h->tint[1], h->tint[2], h->tint[4]);
            std::vector<DrawCmd> own;
            const size_t a1 = natives.size();
            if (!BuildDraws(in, *model, at, own, err) || own.empty())
            {
                report << k.name << benchfmt::Fmt(": the arc at +0x%X: ", arc.first) << (err.empty() ? "no draw" : err) << "\n";
                ++failed;
                continue;
            }
            // ZFUNC: not the mesh draw 0x59EFA0's (it sets ALWAYS or LESSEQUAL per call, 0x59EFB7 / 0x59EFD0) - the Renderer's draw
            // here holds LESSEQUAL in every arc draw captured (30 of 30: the walks of instances 92 and 86, 4 Dec 2026); with
            // ZENABLE 0 it decides no pixel
            for (DrawCmd& d : own)
                d.rs[23] = 4;
            natives.insert(natives.end(), own.begin(), own.end());
            spans.push_back({k.name + benchfmt::Fmt(" arc +0x%X", arc.first), {a1, natives.size()}});
            ++arcsDrawn;
            report << k.name << benchfmt::Fmt(": the arc at +0x%X drawn (intensity %.9g, alpha byte %u)\n", arc.first, k.F(arc.second), c[3]);
        }
    };
    auto flushCore = [&](size_t next) {
        while (!pendingCore.empty() && (next == SIZE_MAX || !within(next, cap.controls[pendingCore.back()].ctl)))
        {
            buildBars(cap.controls[pendingCore.back()]);
            pendingCore.pop_back();
        }
    };
    for (size_t ki = 0; ki < cap.controls.size(); ++ki)
    {
        const Control& k = cap.controls[ki];
        if (passSkipped)
            break;
        flushFills(ki);
        flushCore(ki);
        if (leftOut.count(k.parent))
        {
            leftOut.insert(k.ctl);
            continue;
        }
        if (edits.hidden.count(ki))
        {
            report << k.name << ": hidden by the edit, its children too\n";
            leftOut.insert(k.ctl);
            ++hiddenByEdit;
            continue;
        }
        nativesAt[k.ctl] = natives.size(); // (a rich text control's tiles go here: "the rich text boxes" below)
        // HUD_Core's draw (kCoreDraw, read 4 Dec 2026) walks none of its children: it draws the child at its +0x34C (vt+0x34;
        // Background2), its own mesh (0x5A06A0: the +0x80 holder alone, where WindowBaseDraw 0x5A0760 goes on to the children),
        // then the bars (0x4D5410) and its texts. HealthBar, ShieldBar and PowerBar are image controls B1 marks drawn whose models
        // (HUD_hullgradient ..) the game never draws
        if (auto p = indexOf.find(k.parent); p != indexOf.end() && DrawOf(cap.controls[p->second].vt) == kCoreDraw &&
                                             cap.controls[p->second].raw.size() >= 0x350 && RawU32(cap.controls[p->second], 0x34C) != k.ctl)
        {
            if (k.drawn && !k.model.empty())
                report << k.name << ": not drawn (HUD_Core's draw 0x4D56D0 draws only its +0x34C child), its children neither\n";
            leftOut.insert(k.ctl);
            continue;
        }
        std::string why;
        if (k.drawn && DrawOf(k.vt) == kIconButtonDraw && !IconButtonDraws(k, cap.options, why))
        {
            report << k.name << ": not drawn by the icon button's own draw (" << why << "), its children neither\n";
            leftOut.insert(k.ctl);
            ++iconSkipped;
            continue;
        }
        if (k.drawn && DrawOf(k.vt) == kPlayerInfoDraw)
        {
            if (auto o = cap.options.find(0xA); o != cap.options.end() && o->second == 0)
            {
                report << k.name << ": option 10 is 0: NN_PlayerInfo's draw 0x4A8200 draws nothing, its children neither\n";
                leftOut.insert(k.ctl);
                continue;
            }
            // its standings' fill comes after every control of its subtree (flushFills)
            pendingFill.push_back(ki);
        }
        if (k.drawn && DrawOf(k.vt) == kCoreDraw)
            pendingCore.push_back(ki); // (its bars after its subtree: flushCore)
        if (k.drawn && DrawOf(k.vt) == kDamageDraw)
            buildArcs(k);
        // the icon button's part (0x559AA0 -> HudDrawPart): a quad on its sheet, never its mesh (the flat icons above). Not on a
        // rebased picture (--from / --size / --edits): the parts' places there were never judged against a game frame (a 1920 x
        // 1080 rebase of the 1280 flight put the contact list's tabs off its panel), so that path keeps its earlier drawing
        if (!rebase && k.drawn && DrawOf(k.vt) == kIconButtonDraw && k.raw.size() >= 0x374 && RawU32(k, 0x338) != 0 && !(k.B(0x331) & 1) &&
            !(k.B(0x332) && (k.B(0x330) & 1) && RawU32(k, 0x84) != 0xFFFFFFFFu))
        {
            std::string iwhy;
            if (!addIcon(k, iwhy))
            {
                report << k.name << ": its flat icon not drawn (" << iwhy << ")\n";
                ++failed;
            }
            continue;
        }
        if (!k.drawn || k.art == 0xFFFFFFFFu || !k.art || k.model.empty())
            continue;
        ++drawnCtl;
        // the pose the mesh draw saw (capture.h Control::drawPos), over the records'; not for the image control's own 3D view,
        // whose draw moves its instance to the view's centre (ImagePlacement places it from the records' pose)
        Control posed;
        const bool ownView = DrawOf(k.vt) == kImageDraw && k.B(0x34B);
        if (k.drawHasPose && !ownView)
        {
            posed = k;
            posed.hasPose = true;
            memcpy(posed.epos, k.drawPos, sizeof posed.epos), memcpy(posed.eori, k.drawOri, sizeof posed.eori);
        }
        const Control& kp = k.drawHasPose && !ownView ? posed : k;
        if (!kp.hasPose && anyPose)
        {
            report << k.name << ": no engine pose recorded (not drawn)\n";
            ++noPose;
            continue;
        }
        std::string err;
        auto model = LoadModel(in, k.model, err);
        if (!model && rebase && GetFileAttributesW(Wide(install + "\\DATA\\" + k.model).c_str()) == INVALID_FILE_ATTRIBUTES)
        {
            // drawn for another install: a control whose model that install does not have is the recording install's own (a
            // plugin's or a mod's: HudWeaponGroups' buttons, FLvibed's autopilot button); it does not exist there
            report << k.name << ": left out: " << k.model << " is not in this install (the recorded install's plugin or mod)\n";
            continue;
        }
        if (!model)
        {
            report << k.name << ": " << err << "\n";
            ++failed;
            continue;
        }
        Placement at;
        if (kp.hasPose)
            memcpy(at.m, kp.eori, sizeof at.m), memcpy(at.pos, kp.epos, sizeof at.pos);
        else
        {
            // the base setter's rule (0x5A0880; the icon button's 0x55B4A0 the same): the mesh at the frame's translation (+0x60),
            // plus the position (+0xA8) when +0x2F4 bit 0 is set (taken as set when the record's bytes stop before it)
            memcpy(at.m, k.m, sizeof at.m);
            const bool addPos = k.raw.size() <= 0x2F4 || (k.B(0x2F4) & 1);
            for (int i = 0; i < 3; ++i)
                at.pos[i] = k.m[9 + i] + (addPos ? k.pos[i] : 0.0f);
        }
        at.proj = proj, at.w = W, at.h = H, at.tag = k.name, at.states = &states;
        // the mesh holder's (+0x80) colour floats, its engine instances' user data (exe 0x59EC80 -> Engine vt+0x7C): the
        // icon button's draw (0x55AF90 -> 0x559AA0) and the image control's (0x588770) write their colour there before the
        // mesh's draw; a HUDIconMaterial (the install's [MaterialMap] "^ui_.*") takes them as its ambient and diffuse alpha,
        // every other class keeps its own (model.h Placement::tint, texfmt.h HudIconBlends); as the draw saw them when the
        // capture logged it (capture.h Control::Tint)
        k.Tint(at.tint);
        if (DrawOf(k.vt) == kImageDraw && !anyPose && k.raw.size() < 0x41C)
            ; // (a capture before E2: the image control at scale 1 and no 3D view, C1's placement - level 2 equal there for
              // NNBackground, ManeuverFrame and ManeuverTab, audit 328_)
        else if (DrawOf(k.vt) == kImageDraw)
            if (!ImagePlacement(kp, proj, W, H, at, report))
            {
                ++failed;
                continue;
            }
        // The material clocks, from the game's draws (none in a records-only picture: drawn at 0, counted below). Each animated
        // material the model's meshes take (ResolveMaterial: the session's, its animation bound by name - the views' lod1 parts
        // animate by hud_target.cmp's) is clocked by the game's draw OF ITS OWN PART first: the parts built once without the
        // clock give each animated part's world (a part away from the control's origin: the main menu's bImg, 1.2e-4 off at
        // 1280x800, 326_ "MENUS"; the views' lod1 parts), and the game's draw at that world that takes the material is its
        // draw. Only then the draw at the control's place (a capture before E2's poses, a world not equal). Own part first,
        // because two materials of one texture are two animation instances, each its own clock (the target panel's
        // ANIM_HUD_scanline at the control's place and the view's scanline04_lod1 differ in the last bits, proofH5 1280 flight
        // f2 draws 171 / 178). A draw takes the material when it has a texture matrix and the material's texture, or (the
        // texture not held or not the one the game bound: the front end's buttons, whose textures come by loaders the library
        // does not name) the time its offset gives makes the material's own offsets on both axes - another animated part at
        // the same place (bImg: scanline along u, edgepulse along v) gives the other axis off.
        for (u32 crc : MaterialsOf(in, *model))
            if (const MatDef* md = ResolveMaterial(in, *model, crc); md && md->anim)
                unclocked.push_back(md);
        if (!unclocked.empty() && !recordsOnly)
        {
            auto takes = [&](const MatDef& md, size_t i) {
                const DrawCmd& g = cap.draws[i];
                auto f = g.st[0].tss.find(24);
                if (f == g.st[0].tss.end() || !f->second)
                    return false;
                std::shared_ptr<Texture> tex;
                if (auto s = in.sessionTex.find(LowerKey(md.dt)); s != in.sessionTex.end())
                    tex = s->second;
                else if (auto o = model->textures.find(LowerKey(md.dt)); o != model->textures.end())
                    tex = o->second;
                if (tex && !tex->levels.empty() && cap.drawTex0[i].substr(0, 16) == TextureHash(*tex))
                    return true;
                const auto& d = md.anim->deltas;
                const float t = AnimTimeOf(*md.anim, g.st[0].tt);
                return !d.empty() && (d[0][1] != 0 || d[0][2] != 0) && std::fabs(d[0][1] * t - g.st[0].tt[8]) <= 1e-4f &&
                       std::fabs(d[0][2] * t - g.st[0].tt[9]) <= 1e-4f;
            };
            auto clock = [&](size_t u, size_t i, const char* how) {
                const MatDef& md = *unclocked[u];
                at.animTime[LowerKey(md.name)] = AnimTimeOf(*md.anim, cap.draws[i].st[0].tt);
                report << "  clock " << k.name << " " << md.name << ": " << at.animTime[LowerKey(md.name)] << " s from game draw " << i
                       << " (" << how << ")\n";
                unclocked.erase(unclocked.begin() + static_cast<std::ptrdiff_t>(u));
            };
            std::vector<DrawCmd> probe;
            std::string perr;
            if (BuildDraws(in, *model, at, probe, perr))
                for (size_t u = 0; u < unclocked.size(); ++u)
                {
                    const MatDef& md = *unclocked[u];
                    size_t hit = cap.draws.size();
                    for (const DrawCmd& n : probe)
                    {
                        if (!n.st[0].ttSet || n.tag.size() < md.name.size() + 1 ||
                            n.tag.compare(n.tag.size() - md.name.size() - 1, std::string::npos, " " + md.name) != 0)
                            continue;
                        for (size_t i = 0; i < cap.draws.size() && hit == cap.draws.size(); ++i)
                        {
                            bool same = true;
                            for (int c = 12; c < 15 && same; ++c)
                                same = std::fabs(cap.draws[i].world[c] - n.world[c]) <= 1e-6f;
                            if (same && takes(md, i))
                                hit = i;
                        }
                        if (hit != cap.draws.size())
                            break;
                    }
                    if (hit != cap.draws.size())
                        clock(u--, hit, "its part's world");
                }
            const float* where = kp.hasPose ? kp.epos : at.pos; // (the record's placement before E2's poses)
            for (size_t u = 0; u < unclocked.size(); ++u)
                for (size_t i = 0; i < cap.draws.size(); ++i)
                    if (std::fabs(cap.draws[i].world[12] - where[0]) <= 1e-6f && std::fabs(cap.draws[i].world[13] - where[1]) <= 1e-6f &&
                        takes(*unclocked[u], i))
                    {
                        clock(u--, i, "the control's place");
                        break;
                    }
        }
        noClock += static_cast<int>(unclocked.size());
        unclocked.clear();
        const size_t a = natives.size();
        // the image control's two draws (0x588770; ImageDraws): its first only with +0x344 clear; the appearance draw of
        // 0x434670 with +0x345 and +0x2D1 clear
        bool first = true, appearance = false;
        if (DrawOf(k.vt) == kImageDraw && k.raw.size() >= 0x346)
            first = !k.B(0x344), appearance = !k.B(0x345) && !k.B(0x2D1);
        std::vector<DrawCmd> own;
        if ((first || appearance) && !BuildDraws(in, *model, at, own, err))
        {
            report << k.name << ": " << err << "\n";
            ++failed;
            continue;
        }
        if (first)
            natives.insert(natives.end(), own.begin(), own.end());
        if (appearance)
            for (DrawCmd d : own)
                natives.push_back(AppearanceDraw(std::move(d)));
        if (!first)
            report << k.name << ": no first draw (+0x344 set)" << (appearance ? "; the appearance draw of 0x434670 only" : "") << "\n";
        ++built;
        spans.push_back({k.name, {a, natives.size()}});
        nativesEnd[k.ctl] = natives.size();
    }
    flushFills(SIZE_MAX);
    flushCore(SIZE_MAX);
    report << "gauges: " << gaugeAt.size() << " bars natively from " << gauges.size() << " `gauge` lines, " << coreSeen << " HUD_Core drawn ("
           << barsHow << "); damage arcs drawn: " << arcsDrawn << "\n";
    if (gaugesSeen && !coreSeen)
        report << "gauges: the draw log has `gauge` lines but the records draw no HUD_Core (vt draw 0x4D56D0): the bars not drawn\n", ++failed;
    report << "icon buttons their own draw leaves out: " << iconSkipped << "\n";
    if (edited)
        report << "edited: " << hiddenByEdit << " parts hidden, " << edits.texts.size() << " texts changed (the text re-laid from its boxes)\n";
    report << "controls drawn with a model: " << drawnCtl << "; built " << built << " (" << natives.size() << " draws), no engine pose "
           << noPose << ", not built " << failed << "; animated materials with no clock (drawn at 0): " << noClock << "\n";
    // the 3D views' wire ("The 3D views' wire" above): one draw per view line, from the build's parts; its place in the records
    // alone after the child the panel names at +0x494, in the composite at the view's own draw
    struct WireMade
    {
        const ViewDraw* v = nullptr;
        std::string tag, why;
        bool built = false, recorded = false;
        size_t at = SIZE_MAX; // natives drawn before it in the records alone (SIZE_MAX: not there)
        std::vector<DrawCmd> one;
    };
    std::vector<WireMade> wires;
    int wireBad = 0;
    {
        TextScreen ts;
        ts.w = W, ts.h = H;
        int nb = 0, nu = 0, nn = 0, empty = 0;
        for (const ViewDraw& v : cap.views)
        {
            WireMade m;
            m.v = &v;
            std::string name = benchfmt::Fmt("ctl %08X", v.ctl);
            for (const Control& k : cap.controls)
                if (k.ctl == v.ctl)
                {
                    name = k.name;
                    break;
                }
            m.tag = "wire " + name;
            u32 total = 0;
            for (const ViewPart& q : v.parts)
                total += q.drawn ? q.nv : 0;
            if (!v.fault && !v.parts.empty() && !total)
            {
                report << m.tag << ": no vertices (the game draws no wire)\n";
                ++empty;
                continue;
            }
            if (rebase)
            {
                // (records only: no composite to judge; the build's facts are the capture's install's and size)
                report << m.tag << ": not drawn on a rebased picture\n";
                continue;
            }
            DrawCmd d;
            m.built = BuildViewWire(in, cap, v, ts, states, m.tag, d, m.why, m.recorded);
            if (m.built)
            {
                ++nb;
                m.one.push_back(std::move(d));
                // after the child the panel names at +0x494 (the records' r3 bytes; "The 3D views' wire" above)
                std::string at;
                const u32 after = WireAfterChild(cap, v.ctl, [&](u32 va, u32& d) { return ExeDword(install, va, d); }, at);
                if (!after)
                    m.why += "; not in the records alone (" + at + ")";
                else if (auto e = nativesEnd.find(after); e != nativesEnd.end())
                    m.at = e->second;
                else
                    m.why += "; not in the records alone (" + at + " drew nothing)";
                report << m.tag << ": built (" << m.why << ")\n";
            }
            else if (m.recorded)
            {
                ++nn, ++wireBad;
                report << m.tag << ": NOT BUILT (" << m.why << ")\n";
            }
            else
            {
                ++nu;
                report << m.tag << ": no wire facts (" << m.why << ")\n";
            }
            wires.push_back(std::move(m));
        }
        report << "3D views: " << cap.views.size() << " view lines; wire built " << nb << ", not built " << nn << ", no wire facts " << nu
               << ", no vertices " << empty << (cap.wireLog == 0 ? " (no wire.txt)" : "") << "\n";
    }
    {
        size_t nq = 0;
        for (const IconSheet& sh : iconSheets)
            nq += sh.who.size();
        report << "flat icons: " << nq << " quads on " << iconSheets.size() << " sheets (";
        if (rebase)
            report << "none: a rebased picture keeps the meshes (its places not judged)";
        else if (iconBase)
            report << "part records from 0x" << std::hex << iconBase << std::dec << ", " << anchors << " anchors";
        else
            report << "none: " << iconWhy;
        report << ")";
        for (const IconSheet& sh : iconSheets)
            report << "; " << sh.name << " " << TextureHash(*sh.tex) << " (" << sh.tex->levels.size() << " levels): " << sh.who.size();
        report << "\n";
        if (partsPre || partsLate)
            report << "indicator parts: " << partsHow << "\n";
        report << "line batches: " << linesHow << "\n";
    }

    // ---- the text from its calls
    FontSet fs;
    std::vector<DrawCmd> text, flushText; // (flushText: WorldUpdate's text flush 0x54B11E, before the UI pass: the ` pre` paints)
    const TextScreen sc = TextScreenOf(install, W, H);
    if (passSkipped)
        fs.error = "the pass drew nothing";
    else if (!OpenFonts(install, fs))
        report << "fonts: " << fs.error << " (no text drawn)\n";
    else
    {
        // the heights the game's table held at the frame (FLvibed's game text size writes them: gametext.cpp), not fonts.ini's
        int set = 0;
        for (FontDef& d : fs.defs)
            if (auto h = cap.fontHeights.find(d.nick); (from.empty() || from == install) && h != cap.fontHeights.end() && h->second != d.fixedHeight)
                d.fixedHeight = h->second, ++set;
        report << "fonts: " << fs.defs.size() << " from fonts.ini, " << set << " at the height the game's table held ("
               << cap.fontHeights.size() << " recorded)\n";
    }
    if (fs.error.empty() && rebase)
        RebasedText(fs, capDir + "\\frame_" + std::to_string(frame) + ".draws.txt", sc, states, smap, before, cap.controls, text, report, &edits);
    else if (fs.error.empty())
        RecordText(fs, capDir + "\\frame_" + std::to_string(frame) + ".draws.txt", sc, states, text, report, &flushText);

    // ---- The ToolTip's box (plan_050 unit 18, the docked windows' GL draws; hidden setting FLBENCH_CLASSIC_GL=1, default off:
    // off, nothing here runs and the pictures stay as before). NN_ToolTip's draw 0x4BDFE0 (research\repos\Freelancer-Decomp ...
    // nn_tooltip.cpp Draw, read 5 Dec 2026), when its +0xE1 is set: the caption's extent w x h (unsigned, as floats), the
    // position +0x60 projected by the scene camera to Screen; X0 = floor(Screen.X), Y0 = floor(Screen.Y), X1 = X0 + (w + 3),
    // Y1 = Y0 + (h + 2); in the GL layer's 2D projection (0x4225E0: glOrtho(0, W, H, 0, -1, 1)) with depth test, depth write and
    // culling off: a quad (glBegin(8): one indexed triangle list, 0, 1, 2, 0, 2, 3) in its colour +0xD8 (RGBA bytes) with stage 0's
    // texture off, then a line loop (glBegin(7): a strip of the four corners and the closing line 3 - 0) over the same corners in
    // the interface colour 0x679BB4 (its initialiser 0x561BE0); then the caption at (Screen.X + 1, Screen.Y). The records: the
    // control (found by its class's draw, read from the install's exe), its bytes, and the caption's own `textpaint` (its origin
    // minus (1, 0) is Screen as the game computed it, its size the extent) - the paint whose origin is the control's position
    // projected by the bench within 0.05 px, exactly one. The states: the caption's (the interface pass's) with the GL layer's
    // and the tooltip's own calls over them, judged per draw against the game's (level 2). Each refusal named. NN_Rollover's
    // draw 0x4B5720 (nn_rollover.cpp Draw, read 5 Dec 2026) draws the same box from the same fields (+0x60, +0xD8, +0xE1) and
    // calls (depth write, depth test, culling off; the 2D projection), its caption at (Screen.X + 1, Screen.Y) too: the same
    // builder (it draws nothing while the option table's 6 is 0 or the letterbox shows: the records' drawn control is drawn).
    struct GlMade
    {
        std::vector<DrawCmd> draws; // in the game's order (the ToolTip: fill, strip, closing line)
        std::string tag;
        size_t beforeText = SIZE_MAX; // the records alone: before this `text` draw (the caption's)
        size_t at = SIZE_MAX;         // or, set, after this many natives (a control's own draw among the meshes)
        float place = 0.002f;         // the take: each vertex's x, y within this of the game's (the ToolTip's: pixels)
    };
    std::vector<GlMade> glMade;
    if (const char* g = getenv("FLBENCH_CLASSIC_GL"); g && !strcmp(g, "1"))
    {
        std::string why;
        for (const Control& k : cap.controls)
        {
            if (!k.drawn || (DrawOf(k.vt) != 0x4BDFE0 && DrawOf(k.vt) != 0x4B5720))
                continue;
            const std::string tag = k.name + " box";
            if (!k.B(0xE1))
                continue; // (no box: the caption alone)
            if (rebase || !fs.error.empty() || k.raw.size() < 0xE4)
            {
                report << tag << ": not drawn (" << (rebase ? "a rebased picture" : !fs.error.empty() ? "no text from the records" : "its bytes not recorded")
                       << ")\n";
                ++failed;
                continue;
            }
            // the position projected (row vector times the UI camera's projection; the engine's right-handed z negated, as the UI
            // camera's draws hold it: their view identity, w = z), to pixels
            const float p[3] = {k.m[9], k.m[10], -k.m[11]};
            const float cx = p[0] * proj[0] + p[1] * proj[4] + p[2] * proj[8] + proj[12], cy = p[0] * proj[1] + p[1] * proj[5] + p[2] * proj[9] + proj[13],
                        cw = p[0] * proj[3] + p[1] * proj[7] + p[2] * proj[11] + proj[15];
            const float sx = (cx / cw + 1) * 0.5f * static_cast<float>(W), sy = (1 - cy / cw) * 0.5f * static_cast<float>(H);
            int found = 0;
            float ox = 0, oy = 0, tw = 0, th = 0;
            std::wstring caption;
            for (const TextLog& t : ReadTextLog(capDir + "\\frame_" + std::to_string(frame) + ".draws.txt"))
                if (t.kind == "textpaint" && !t.pre && std::fabs(t.f("origin", 0) - 1.0f - sx) < 0.05f && std::fabs(t.f("origin", 1) - sy) < 0.05f)
                    ++found, ox = t.f("origin", 0), oy = t.f("origin", 1), tw = t.f("size", 0), th = t.f("size", 1), caption = t.text;
            if (found != 1)
            {
                report << tag << ": not drawn (" << found << " caption paints at its position " << sx + 1 << ", " << sy << ")\n";
                ++failed;
                continue;
            }
            const u32 chrome = ExeColourOf(install, 0x561BE0, 0x679BB4, why);
            if (!chrome)
            {
                report << tag << ": not drawn (" << why << ")\n";
                ++failed;
                continue;
            }
            const u32 fill = static_cast<u32>(k.B(0xDB)) << 24 | static_cast<u32>(k.B(0xD8)) << 16 | static_cast<u32>(k.B(0xD9)) << 8 | k.B(0xDA);
            // (the extent as the draw stored it, +0xB4 / +0xB8 - the whole caption's; a caption of several lines paints each line
            // apart, the first at the origin: the Rollover's)
            tw = k.F(0xB4), th = k.F(0xB8);
            const float x0 = std::floor(ox - 1.0f), y0 = std::floor(oy), x1 = x0 + (tw + 3.0f), y1 = y0 + (th + 2.0f);
            const float corners[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
            GlMade m;
            m.tag = tag;
            const std::string want = "text \"" + Utf8(caption) + "\"";
            for (size_t i = text.size(); i-- > 0;)
                if (text[i].tag == want)
                {
                    m.beforeText = i;
                    break;
                }
            auto quad = [&](u32 colour) {
                std::vector<u8> v(4 * 24, 0);
                for (int c = 0; c < 4; ++c)
                {
                    const float xyz[3] = {corners[c][0], corners[c][1], 0};
                    memcpy(&v[c * 24], xyz, 12), memcpy(&v[c * 24 + 12], &colour, 4);
                }
                return v;
            };
            DrawCmd d;
            d.fvf = 0x142, d.stride = 24;
            // the GL layer's 2D projection as the device holds it (the logged draws: world z negated, x 2 / W, y -2 / H, z 1 then
            // + 0.5; Win3DSetOrtho2D 0x4225E0 -> 0x422450)
            d.world = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1};
            d.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            d.proj = {2.0f / static_cast<float>(W), 0, 0, 0, 0, -2.0f / static_cast<float>(H), 0, 0, 0, 0, 1, 0, -1, 1, 0.5f, 1};
            d.vp[2] = static_cast<u32>(W), d.vp[3] = static_cast<u32>(H);
            // the interface pass's states (the caption's), then the tooltip's calls through the GL layer (glDisable 0x421ED0: depth
            // test 0xB71 -> ZENABLE 0 and ZFUNC the layer's depth function, LESSEQUAL; depth write 0x422190(0) -> ZWRITEENABLE 0;
            // culling 0xB44 -> CULLMODE NONE), glEnd's (0x421690: CLIPPING 1, LIGHTING from its GL_LIGHTING flag, off; the table
            // 0x5C9698: COLORVERTEX 1, DIFFUSEMATERIALSOURCE 1) and stage 0 with the texture off (0x421290: no texture, the table
            // 0x5C96F8: COLOROP / ALPHAOP DISABLE, ARG1 TEXTURE, ARG2 CURRENT). Blending off as measured (every tooltip draw of the
            // docked0 walks holds ALPHABLENDENABLE 0: none of these calls sets it; the judge below refuses a draw that differs)
            if (m.beforeText != SIZE_MAX)
                d.rs = text[m.beforeText].rs, d.st[0].tss = text[m.beforeText].st[0].tss;
            else
                d.rs = states.rs;
            d.rs[7] = 0, d.rs[23] = 4, d.rs[14] = 0, d.rs[22] = 1, d.rs[27] = 0, d.rs[136] = 1, d.rs[137] = 0, d.rs[141] = 1, d.rs[145] = 1;
            // Its sampler as measured (every GL draw of the HD Edition docked0 walk of 5 Dec: ADDRESSU / V WRAP, MAG / MIN LINEAR, the
            // wrapper's anisotropic after it; MIP POINT): not a pixel of its own with stage 0 off, but the chain turns multisampling
            // off for a POINT-filtered draw (Wrapper::msaaOffOnPointSampler), which moved the box's four corners (the caption's
            // POINT filter: 4 px off by 27 at 1280x800); judged per draw below
            for (const auto& t : std::initializer_list<std::pair<int, u32>>{{1, 1}, {2, 2}, {3, 1}, {4, 1}, {5, 2}, {6, 1}, {13, 1}, {14, 1}, {16, 2}, {17, 2}, {18, 1}})
                d.st[0].tss[t.first] = t.second;
            d.st[0].tex = nullptr, d.st[0].ttSet = false, d.st[1].ttSet = false, d.stages = 1;
            DrawCmd f = d;
            f.prim = 4, f.prims = 2, f.verts = quad(fill), f.idx = {0, 1, 2, 0, 2, 3}, f.tag = tag + " fill";
            DrawCmd s = d;
            s.prim = 3, s.prims = 3, s.verts = quad(chrome), s.tag = tag + " outline";
            DrawCmd e = s;
            e.prim = 2, e.prims = 1, e.idx = {3, 0}, e.tag = tag + " outline closing";
            m.draws = {f, s, e};
            report << tag << ": built (" << x0 << "," << y0 << " - " << x1 << "," << y1 << ", fill " << benchfmt::Fmt("%08X", fill) << ", outline "
                   << benchfmt::Fmt("%08X", chrome) << (m.beforeText == SIZE_MAX ? "; its caption's text draw not found: the records alone draw it last" : "")
                   << ")\n";
            glMade.push_back(std::move(m));
        }
        // ---- UIScroll's bars: its draw 0x596450 (research\repos\Freelancer-Decomp ... ui_scroll.cpp Draw, BeginDraw,
        // DrawArrowVertical 0x596140, DrawArrowHorizontal 0x5962C0; ui_scroll.h's layout; read 5 Dec 2026) reads its parts' rects as
        // stored (X0, Y0, X1, Y1, then the hot byte: +0x33C the up / left arrow, +0x350 the down / right one, +0x364 the track
        // before the thumb, +0x378 after it, +0x38C the thumb) and draws in the control's frame (0x422690 with its +0x3C 3 x 3 and
        // +0x60, under the UI camera: the device's world that transform flipped in z): the down arrow, then the up one (a triangle
        // each in the shape HUD_sliderarrow of Interface\UI\UITextures.ini, the ShapeDB its constructor loads), [vertical: the
        // track's outline, a line loop], the thumb's middle (HUD_slidertexmid) between its two caps (HUD_slidertextopbottom, each
        // 0.002 long: 0x5D3E94), [horizontal: the outline after]. Every part in UiColourNormal (0x679BB0) or, +0x32D set, the
        // control's own +0x32E (RGBA bytes); a hot part (the arrows' +0x10, the thumb's with +0x32C) is pulsed by the clock (not in
        // the records): the bar refused. States: BeginDraw's (ZENABLE 0, ZWRITEENABLE 0, CULLMODE NONE, LIGHTING 0, SRCBLEND
        // SRCALPHA, DESTBLEND INVSRCALPHA, ALPHABLENDENABLE 1) over the interface pass's (UiPassStates), glEnd's (CLIPPING 1, COLORVERTEX 1,
        // DIFFUSEMATERIALSOURCE 1), stage 0 bound (0x421290: TEXCOORDINDEX 0, the table 0x5C96C0: MODULATE the texture by the
        // diffuse, colour and alpha) or not (the table 0x5C96F8: DISABLE), its sampler as the GL layer's other draws hold it
        // (WRAP, LINEAR, MIP POINT); each judged against the game's draw in the take. Not read: the option table's 0x16 (the draw
        // returns while it is 0; the capture logs 6, 9, 0x14 and 0xA): the records' drawn bar is drawn. UICycle (the same object,
        // its own draw 0x597560: the arrows alone) is not this class.
        std::map<std::string, std::shared_ptr<Texture>> sliderShapes;
        std::string shapesWhy;
        auto shapesLoaded = [&]() {
            if (sliderShapes.empty() && shapesWhy.empty())
                for (const char* s : {"HUD_sliderarrow", "HUD_slidertextopbottom", "HUD_slidertexmid"})
                {
                    std::string name = s, w;
                    if (auto t = LoadTexShape(install, "INTERFACE\\UI\\UITextures.ini", -1, name, w))
                        sliderShapes[s] = t;
                    else if (shapesWhy.empty())
                        shapesWhy = w;
                }
            return shapesWhy.empty();
        };
        for (const Control& k : cap.controls)
        {
            if (!k.drawn || DrawOf(k.vt) != 0x596450)
                continue;
            const std::string tag = k.name + " scroll bar";
            const auto place = nativesAt.find(k.ctl);
            std::string no = rebase                     ? "a rebased picture"
                             : k.raw.size() < 0x430     ? "its bytes not recorded"
                             : place == nativesAt.end() ? "not reached by the records' walk"
                             : !shapesLoaded()          ? shapesWhy
                                                        : "";
            if (no.empty() && (k.B(0x34C) || k.B(0x360) || (k.B(0x39C) && k.B(0x32C))))
                no = "a part hot (its colour pulsed by the clock: not in the records)";
            u32 colour = 0;
            if (no.empty())
            {
                colour = k.B(0x32D) ? static_cast<u32>(k.B(0x331)) << 24 | static_cast<u32>(k.B(0x32E)) << 16 | static_cast<u32>(k.B(0x32F)) << 8 | k.B(0x330)
                                    : UiColourNormalOf(install, why);
                if (!colour)
                    no = why;
            }
            if (!no.empty())
            {
                report << tag << ": not drawn (" << no << ")\n";
                ++failed;
                continue;
            }
            struct Rect
            {
                float x0, y0, x1, y1;
            };
            auto rect = [&](size_t o) { return Rect{k.F(o), k.F(o + 4), k.F(o + 8), k.F(o + 12)}; };
            const Rect up = rect(0x33C), down = rect(0x350), track0 = rect(0x364), track1 = rect(0x378), th = rect(0x38C);
            engmath::Transform mv{};
            for (size_t i = 0; i < 12; ++i)
                mv[i] = k.F(0x3C + 4 * i);
            DrawCmd base;
            base.fvf = 0x142, base.stride = 24;
            base.world = engmath::D3DWorldFlipZ(mv);
            base.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            base.proj = proj;
            base.vp[2] = static_cast<u32>(W), base.vp[3] = static_cast<u32>(H);
            base.rs = UiPassStates();
            base.rs[7] = 0, base.rs[14] = 0, base.rs[22] = 1, base.rs[137] = 0, base.rs[19] = 5, base.rs[20] = 6, base.rs[27] = 1, base.rs[136] = 1,
            base.rs[141] = 1, base.rs[145] = 1;
            // (and TEXCOORDINDEX, TEXTURETRANSFORMFLAGS 0 as the pass leaves them: the GL layer sets the first only for a bound
            // texture, the second never; the transform matrix the device's before it)
            for (const auto& t : std::initializer_list<std::pair<int, u32>>{{11, 0}, {13, 1}, {14, 1}, {16, 2}, {17, 2}, {18, 1}, {24, 0}})
                base.st[0].tss[t.first] = t.second;
            base.st[0].ttSet = false, base.st[1].ttSet = false, base.stages = 1;
            // a part: its vertices (x, y, u, v; z 0) in `colour`, textured with a shape or not
            auto part = [&](const char* shape, std::initializer_list<std::array<float, 4>> vs, int prim, u32 prims, std::vector<u16> idx,
                            const std::string& what) {
                DrawCmd d = base;
                for (const auto& p : vs)
                {
                    const size_t o = d.verts.size();
                    d.verts.resize(o + 24, 0);
                    const float xyz[3] = {p[0], p[1], 0}, uv[2] = {p[2], p[3]};
                    memcpy(&d.verts[o], xyz, 12), memcpy(&d.verts[o + 12], &colour, 4), memcpy(&d.verts[o + 16], uv, 8);
                }
                d.prim = prim, d.prims = prims, d.idx = std::move(idx), d.tag = tag + " " + what;
                static const u32 kBound[6] = {4, 2, 0, 4, 2, 0}, kOff[6] = {1, 2, 1, 1, 2, 1};
                for (int s = 0; s < 6; ++s)
                    d.st[0].tss[1 + s] = shape ? kBound[s] : kOff[s];
                if (shape)
                    d.st[0].tss[11] = 0, d.st[0].tex = sliderShapes[shape];
                return d;
            };
            const std::vector<u16> q = {0, 1, 2, 0, 2, 3};
            GlMade m;
            m.tag = tag, m.at = place->second, m.place = 1e-6f;
            auto loop = [&](float x0, float y0, float x1, float y1) {
                m.draws.push_back(part(nullptr, {{x0, y0, 0, 0}, {x1, y0, 0, 0}, {x1, y1, 0, 0}, {x0, y1, 0, 0}}, 3, 3, {}, "outline"));
                m.draws.push_back(part(nullptr, {{x0, y0, 0, 0}, {x1, y0, 0, 0}, {x1, y1, 0, 0}, {x0, y1, 0, 0}}, 2, 1, {3, 0}, "outline closing"));
            };
            const char* arrow = "HUD_sliderarrow";
            const char* mid = "HUD_slidertexmid";
            const char* ends = "HUD_slidertextopbottom";
            const float kCap = 0.002f; // (0x5D3E94, a float the x87 widens)
            if (k.B(0x42C))
            {
                const float dm = static_cast<float>((static_cast<double>(down.y0) + down.y1) * 0.5), um = static_cast<float>((static_cast<double>(up.y0) + up.y1) * 0.5);
                m.draws.push_back(part(arrow, {{down.x0, down.y0, 1, 0}, {down.x0, down.y1, 1, 1}, {down.x1, dm, 0, 1}}, 4, 1, {}, "right arrow"));
                m.draws.push_back(part(arrow, {{up.x1, up.y0, 1, 1}, {up.x1, up.y1, 0, 1}, {up.x0, um, 1, 0}}, 4, 1, {}, "left arrow"));
                const float lead = static_cast<float>(static_cast<double>(th.x0) + kCap), tail = static_cast<float>(static_cast<double>(th.x1) - kCap);
                m.draws.push_back(part(mid, {{lead, th.y0, 1, 0}, {tail, th.y0, 1, 1}, {tail, th.y1, 0, 1}, {lead, th.y1, 0, 0}}, 4, 2, q, "thumb"));
                m.draws.push_back(part(ends, {{lead, th.y0, 1, 1}, {th.x0, th.y0, 1, 1}, {th.x0, th.y1, 1, 0.75f}, {lead, th.y1, 1, 0.75f}}, 4, 2, q, "thumb cap"));
                m.draws.push_back(part(ends, {{tail, th.y0, 0, 0.25f}, {th.x1, th.y0, 1, 0.25f}, {th.x1, th.y1, 1, 0}, {tail, th.y1, 0, 0}}, 4, 2, q, "thumb end cap"));
                loop(track0.x0, track1.y0, track1.x1, track1.y1);
            }
            else
            {
                const float dm = static_cast<float>((static_cast<double>(down.x1) + down.x0) * 0.5), um = static_cast<float>((static_cast<double>(up.x1) + up.x0) * 0.5);
                m.draws.push_back(part(arrow, {{down.x0, down.y0, 0, 1}, {down.x1, down.y0, 1, 0}, {dm, down.y1, 1, 1}}, 4, 1, {}, "down arrow"));
                m.draws.push_back(part(arrow, {{up.x1, up.y1, 1, 1}, {up.x0, up.y1, 0, 1}, {um, up.y0, 1, 0}}, 4, 1, {}, "up arrow"));
                loop(track1.x0, track0.y0, track1.x1, track1.y1);
                const float lead = static_cast<float>(static_cast<double>(th.y0) - kCap), tail = static_cast<float>(static_cast<double>(th.y1) + kCap);
                m.draws.push_back(part(mid, {{th.x0, lead, 0, 0}, {th.x1, lead, 1, 0}, {th.x1, tail, 1, 1}, {th.x0, tail, 0, 1}}, 4, 2, q, "thumb"));
                m.draws.push_back(part(ends, {{th.x0, lead, 1, 1}, {th.x1, lead, 1, 1}, {th.x1, th.y0, 1, 0.75f}, {th.x0, th.y0, 1, 0.75f}}, 4, 2, q, "thumb cap"));
                m.draws.push_back(part(ends, {{th.x0, th.y1, 0, 0.25f}, {th.x1, th.y1, 1, 0.25f}, {th.x1, tail, 1, 0}, {th.x0, tail, 0, 0}}, 4, 2, q, "thumb end cap"));
            }
            report << tag << ": built (" << (k.B(0x42C) ? "horizontal" : "vertical") << ", " << m.draws.size() << " draws, colour "
                   << benchfmt::Fmt("%08X", colour) << ")\n";
            glMade.push_back(std::move(m));
        }
        // ---- CargoBarControl's bar: its draw 0x55EF60 (Decomp cargo_bar_control.cpp Draw and its layout, read 5 Dec 2026), unless
        // +0x34D is clear, draws its window (0x5A0760: its mesh, its children), then in its frame (0x422690: the +0x3C 3 x 3, the
        // place +0x60 plus +0xA8) with the texture and the depth test off (0x421ED0: ZENABLE 0, ZFUNC the layer's LESSEQUAL), its
        // half extents +0xB4 / +0xB8, unless the capacity +0x330 is 0, along x (+0x348 set; y else): the head segment +0x33C and
        // the tail one +0x338 (each where not 0, a quad in +0x344's RGB at alpha 0xFF, the tail ending at the used +0x334) and
        // the fill between them (a quad in +0x340's RGBA), each length a share of the capacity times the extent in the x87's
        // single precision; then, +0x34C set, the border, a line loop in 0x679BB4 (its initialiser 0x561BE0). No blend, cull or
        // alpha call: the states the native draw before it left (its own mesh's, else the last before the walk reached it), with
        // glEnd's (CLIPPING 1, LIGHTING 0, COLORVERTEX 1, DIFFUSEMATERIALSOURCE 1), stage 0 off (the table 0x5C96F8) and the GL
        // layer's sampler (WRAP, LINEAR, MIP POINT); the take judges them against the game's. A bar whose children the records
        // hold, or with no native draw before it, is refused (the draw before it not known).
        for (const Control& k : cap.controls)
        {
            if (!k.drawn || DrawOf(k.vt) != 0x55EF60)
                continue;
            const std::string tag = k.name + " cargo bar";
            // (its place: after its own mesh drawn natively, else where the walk reached it; the draw before it there)
            const auto own = nativesEnd.find(k.ctl), reached = nativesAt.find(k.ctl);
            const size_t at = own != nativesEnd.end() ? own->second : reached != nativesAt.end() ? reached->second : 0;
            bool children = false;
            for (const Control& c : cap.controls)
                children = children || c.parent == k.ctl;
            std::string no = rebase                 ? "a rebased picture"
                             : k.raw.size() < 0x34E ? "its bytes not recorded"
                             : children             ? "it has children (drawn before its quads: the states they leave not read)"
                             : !at                  ? "no native draw before it (the states before its quads not known)"
                                                    : "";
            if (no.empty() && !k.B(0x34D))
                continue; // (+0x34D clear: the draw returns, nothing drawn)
            const float capacity = k.F(0x330);
            u32 chrome = 0;
            if (no.empty() && k.B(0x34C) && !(chrome = ExeColourOf(install, 0x561BE0, 0x679BB4, why)))
                no = why;
            if (!no.empty())
            {
                report << tag << ": not drawn (" << no << ")\n";
                ++failed;
                continue;
            }
            engmath::Transform mv{};
            for (size_t i = 0; i < 9; ++i)
                mv[i] = k.F(0x3C + 4 * i);
            for (size_t i = 0; i < 3; ++i)
                mv[9 + i] = k.F(0x60 + 4 * i) + k.F(0xA8 + 4 * i);
            const DrawCmd& prior = natives[at - 1];
            DrawCmd base;
            base.fvf = 0x142, base.stride = 24;
            base.world = engmath::D3DWorldFlipZ(mv);
            base.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            base.proj = proj;
            base.vp[2] = static_cast<u32>(W), base.vp[3] = static_cast<u32>(H);
            base.rs = prior.rs;
            base.rs[7] = 0, base.rs[23] = 4, base.rs[136] = 1, base.rs[137] = 0, base.rs[141] = 1, base.rs[145] = 1;
            static const u32 kOff[6] = {1, 2, 1, 1, 2, 1};
            for (int s = 0; s < 6; ++s)
                base.st[0].tss[1 + s] = kOff[s];
            for (const auto& t : std::initializer_list<std::pair<int, u32>>{{11, 0}, {13, 1}, {14, 1}, {16, 2}, {17, 2}, {18, 1}, {24, 0}})
                base.st[0].tss[t.first] = t.second;
            base.st[0].ttSet = false, base.st[1].ttSet = false, base.stages = 1;
            auto rgba = [&](size_t o, bool opaque) {
                return static_cast<u32>(opaque ? 0xFF : k.B(o + 3)) << 24 | static_cast<u32>(k.B(o)) << 16 | static_cast<u32>(k.B(o + 1)) << 8 | k.B(o + 2);
            };
            GlMade m;
            m.tag = tag, m.at = at, m.place = 1e-6f;
            // DrawBarQuad: (x0, y0) .. (x0 + w, y0 + h), z 0, a quad (glBegin(8): indexed 0, 1, 2, 0, 2, 3)
            auto quad = [&](float x0, float y0, float w, float h, u32 colour, const char* what) {
                const float x1 = x0 + w, y1 = y0 + h;
                const float c[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
                DrawCmd d = base;
                d.verts.assign(4 * 24, 0);
                for (int i = 0; i < 4; ++i)
                {
                    const float xyz[3] = {c[i][0], c[i][1], 0};
                    memcpy(&d.verts[static_cast<size_t>(i) * 24], xyz, 12), memcpy(&d.verts[static_cast<size_t>(i) * 24 + 12], &colour, 4);
                }
                d.prim = 4, d.prims = 2, d.idx = {0, 1, 2, 0, 2, 3}, d.tag = tag + " " + what;
                m.draws.push_back(std::move(d));
            };
            const float hx = k.F(0xB4), hy = k.F(0xB8), w2 = hx + hx, h2 = hy + hy;
            const float used = k.F(0x334), tailSeg = k.F(0x338), headSeg = k.F(0x33C);
            const bool along = k.B(0x348) != 0;
            const float span = along ? w2 : h2, half = along ? hx : hy;
            if (capacity != 0.0f && span != 0.0f)
            {
                float head = 0.0f;
                if (headSeg != 0.0f)
                {
                    head = headSeg / capacity * span;
                    along ? quad(-hx, -hy, head, h2, rgba(0x344, true), "head") : quad(-hx, -hy, w2, head, rgba(0x344, true), "head");
                }
                const float inv = 1.0f / capacity, usedLen = inv * used * span;
                float tail = 0.0f;
                if (tailSeg != 0.0f)
                {
                    tail = inv * tailSeg * span;
                    const float start = usedLen - half - tail;
                    along ? quad(start, -hy, tail, h2, rgba(0x344, true), "tail") : quad(-hx, start, w2, tail, rgba(0x344, true), "tail");
                }
                const float fill = usedLen - head - tail;
                along ? quad(head - hx, -hy, fill, h2, rgba(0x340, false), "fill") : quad(-hx, head - hy, w2, fill, rgba(0x340, false), "fill");
            }
            if (k.B(0x34C))
            {
                const float c[4][2] = {{-hx, -hy}, {hx, -hy}, {hx, hy}, {-hx, hy}};
                DrawCmd s = base;
                s.verts.assign(4 * 24, 0);
                for (int i = 0; i < 4; ++i)
                {
                    const float xyz[3] = {c[i][0], c[i][1], 0};
                    memcpy(&s.verts[static_cast<size_t>(i) * 24], xyz, 12), memcpy(&s.verts[static_cast<size_t>(i) * 24 + 12], &chrome, 4);
                }
                s.prim = 3, s.prims = 3, s.tag = tag + " border";
                DrawCmd e = s;
                e.prim = 2, e.prims = 1, e.idx = {3, 0}, e.tag = tag + " border closing";
                m.draws.push_back(std::move(s)), m.draws.push_back(std::move(e));
            }
            if (m.draws.empty())
                continue; // (capacity 0 and no border: nothing drawn)
            report << tag << ": built (" << m.draws.size() << " draws, " << (along ? "along x" : "along y") << ", used " << used << " of " << capacity << ")\n";
            glMade.push_back(std::move(m));
        }
    }

    // ---- the rich text boxes (classic\rich.*, the `classic rich` verb's engine): each `richtext` control the frame drew, laid
    // out from its logged source list (RichTextWin's; another class's laid-out list as logged), its surface cut into the
    // device's tiles (rp8's largest texture: Rp8TextureLimit, through the install's chain) and painted as 0x57AED0 does, in the
    // records-alone picture at its control's place in the walk (the tiles are the control's first draws: 0x57AED0 before
    // Win3DDrawChildren 0x59E5C0). Not drawn, named: a rebased or edited picture (the box's rect and pixels are the capture's),
    // no --chain (the tile size would be this machine's Direct3D 9 answer, not the install's), a list the capture faulted on, a
    // control the walk did not reach or one that also draws a mesh (their order not read)
    struct RichMade
    {
        std::string tag;
        std::vector<size_t> game; // the game's draws inside its draw call (the tiles first)
        std::vector<RichTile> tiles;
        std::vector<DrawCmd> mine;
        size_t at = 0; // where in natives
    };
    std::vector<RichMade> richMade;
    std::vector<RichLog> richLogs;
    {
        std::map<int, FontLog> richFonts;
        int richShadow = -1;
        ReadRichLog(capDir + "\\frame_" + std::to_string(frame) + ".draws.txt", richLogs, richFonts, richShadow);
    }
    if (!richLogs.empty())
    {
        int maxW = 0, maxH = 0;
        std::string limitHow;
        RichStyles rs;
        if (rebase || passSkipped || !fs.error.empty())
            report << "rich text: " << richLogs.size() << " box(es) logged, not drawn ("
                   << (rebase ? "a rebased or edited picture: the boxes' rects and pixels are the capture's" : passSkipped ? "the pass drew nothing" : "no fonts")
                   << ")\n";
        else if (chainArg.empty())
            report << "rich text: " << richLogs.size() << " box(es) logged, not drawn (no --chain: the tiles' size is the install's chain's answer)\n";
        else if (!Rp8TextureLimit(install, chainArg, maxW, maxH, limitHow))
            report << "rich text: not drawn (the device's largest texture not decided: " << limitHow << ")\n", ++failed;
        else if (!OpenRichStyles(install, rs))
            report << "rich text: not drawn (" << rs.error << ")\n", ++failed;
        else
        {
            RichFonts rfonts(rs.slots, H);
            RichEngine engine(rfonts, rs);
            for (const RichLog& r : richLogs)
            {
                const std::string self = RField(r.end.empty() ? r.begin : r.end, "this");
                const std::string tag = "rich " + self;
                const u32 ctl = static_cast<u32>(strtoul(self.c_str(), nullptr, 16));
                const auto at = nativesAt.find(ctl);
                const auto k = std::find_if(cap.controls.begin(), cap.controls.end(), [ctl](const Control& c) { return c.ctl == ctl; });
                if (r.fault || r.end.empty())
                {
                    report << tag << ": not drawn (" << (r.fault ? "the capture faulted reading its lists" : "no `richtext end` line") << ")\n";
                    ++failed;
                    continue;
                }
                if (at == nativesAt.end() || k == cap.controls.end())
                {
                    report << tag << ": not drawn (the records' walk did not reach its control)\n";
                    ++failed;
                    continue;
                }
                if (k->drawn && k->art != 0xFFFFFFFFu && k->art && !k->model.empty())
                {
                    report << tag << ": not drawn (" << k->name << " also draws its mesh " << k->model << ": the order of the two not read)\n";
                    ++failed;
                    continue;
                }
                const RichBox box = BoxOf(r);
                RichLayout lay;
                std::string layHow;
                const int gameH = atoi(RField(r.end, "layh").c_str());
                if (r.source || RField(r.end, "vt") == "005E476C")
                {
                    lay = engine.Layout(r.content, box);
                    size_t eq = 0;
                    const std::string d = ListDiff(lay.nodes, r.layout, eq);
                    layHow = d.empty() ? "laid out natively, " + std::to_string(eq) + " nodes as the game's" : "laid out natively DIFFERS at " + d;
                    if (!d.empty() || lay.height != gameH)
                        lay.nodes = r.layout, lay.height = gameH, layHow += "; drawn from the game's laid-out list", ++failed;
                }
                else
                    lay.nodes = r.layout, lay.height = gameH, layHow = "no source list for its class: the laid-out list as logged (" + std::to_string(r.layout.size()) + " nodes)";
                RichMade m;
                m.tag = tag + " " + k->name, m.game = r.draws, m.at = at->second;
                const RichSurface s = engine.Draw(lay, box);
                m.tiles = RichTiles(s, maxW, maxH);
                PaintRich(m.tiles, s, box, maxW, maxH, sc, states.rs, states.stage0Mip, tag, m.mine);
                report << m.tag << ": " << layHow << "; surface " << s.w << "x" << s.h << ", " << m.tiles.size() << " tile(s), " << m.mine.size()
                       << " draw(s) (tiles of " << maxW << "x" << maxH << ": " << limitHow << ")\n";
                richMade.push_back(std::move(m));
            }
        }
    }

    // ---- the records alone
    Target tg;
    tg.w = W, tg.h = H, tg.clear = cap.colour;
    for (int s = 0; s < 2; ++s) // the texture matrices the game's device held when the pass began (cmd.h Stage::ttSet)
        tg.entryTtKnown[s] = EntryTransform(cap.draws, s, tg.entryTt[s]);
    const bool useChain = !chainArg.empty();
    const Chain chain = useChain ? ChainOf(chainArg, install) : Chain{};
    auto draw = [&](const std::vector<DrawCmd>& cmds, const std::string& path, Result& res) {
        if (!(useChain ? RenderChain(tg, cmds, chain, res) : Render(tg, cmds, wr, res)))
            return false;
        // (a picture not written fails the verb, 5: before 28 Nov 2026 the verb ended 0 or 4 with no picture)
        if (!WriteFrame(path, res.bgra.data(), res.w, res.h))
            return res.error = "the picture " + FrameName(path) + " was not written (the line above names why)", false;
        return true;
    };
    {
        std::vector<DrawCmd> all = lineDraws; // (WorldUpdate's flushes before the UI pass: the lines, the indicator parts, the text)
        for (const IconSheet& sh : partSheets)
            all.push_back(sh.draw);
        all.insert(all.end(), flushText.begin(), flushText.end());
        // the controls' draws, each rich text box's tiles at its control's place and each 3D view's wire after its panel's first
        // child (stable: two at one place in log order, the rich tiles first)
        std::vector<std::pair<size_t, const std::vector<DrawCmd>*>> byPlace;
        for (const RichMade& m : richMade)
            byPlace.push_back({m.at, &m.mine});
        for (const WireMade& m : wires)
            if (m.built && m.at != SIZE_MAX)
                byPlace.push_back({m.at, &m.one});
        for (const GlMade& m : glMade)
            if (m.at != SIZE_MAX)
                byPlace.push_back({m.at, &m.draws});
        std::stable_sort(byPlace.begin(), byPlace.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        size_t done = 0;
        for (const auto& m : byPlace)
        {
            all.insert(all.end(), natives.begin() + static_cast<std::ptrdiff_t>(done), natives.begin() + static_cast<std::ptrdiff_t>(m.first));
            all.insert(all.end(), m.second->begin(), m.second->end());
            done = m.first;
        }
        all.insert(all.end(), natives.begin() + static_cast<std::ptrdiff_t>(done), natives.end());
        for (const IconSheet& sh : iconSheets) // (the batch's draws come after the controls' meshes, before the text)
            all.push_back(sh.draw);
        // the text, each ToolTip box just before its caption (the game's order: the box, then the caption, after the controls')
        for (size_t i = 0; i <= text.size(); ++i)
        {
            for (const GlMade& m : glMade)
                if (m.at == SIZE_MAX && (m.beforeText == i || (i == text.size() && m.beforeText == SIZE_MAX)))
                    all.insert(all.end(), m.draws.begin(), m.draws.end());
            if (i < text.size())
                all.push_back(text[i]);
        }
        Result res;
        if (!draw(all, out + ".native.bmp", res))
            return fprintf(stderr, "flbench classic frame: %s\n", res.error.c_str()), 5;
        report << "records alone: " << res.drawn << " drawn, " << res.failed << " failed -> " << out << ".native.bmp ("
               << (useChain ? "the install's chain: " + chain.how : "Direct3D 9, wrapper " + wr.name) << ")\n";
    }
    if (recordsOnly)
    {
        std::ofstream(out + ".report.txt") << report.str();
        fputs(report.str().c_str(), stdout);
        return (failed || wireBad) ? 4 : 0;
    }

    // ---- the proof composite: text first (C2's judge, the game's text draws replaced), then each native model draw put in
    // the place of the game's draw with its world, vertices and indices
    std::vector<DrawCmd> composite;
    std::vector<bool> madeText;
    int textVerdict = 0;
    if (!fs.error.empty() || fs.defs.empty())
        composite = cap.draws, madeText.assign(cap.draws.size(), false);
    else
    {
        // (JudgeText prints its own per-line report on stdout)
        textVerdict = JudgeText(install, fs, cap, sc, CapturePages(cap), out, chainArg, &composite, &madeText);
    }
    std::vector<int> owner(cap.draws.size(), -1); // the span (control) whose native draw took the game's draw
    std::ostringstream elements;
    int l2eq = 0, l2diff = 0, unmatched = 0, inversions = 0;
    for (size_t s = 0; s < spans.size(); ++s)
    {
        const auto& sp = spans[s];
        elements << "element " << sp.first << " draws";
        size_t last = 0;
        for (size_t i = sp.second.first; i < sp.second.second; ++i)
        {
            const DrawCmd& n = natives[i];
            // the game's draw with its world, vertices and indices, the one in its viewport first (audit 326_ "PROOFS 4": a dealer's
            // item icons share one model and world, each in its own viewport; paired by order alone, the selected icon the game
            // draws last took the first icon's slot, and the icons' overlapping edge rows were drawn in another order)
            size_t best = SIZE_MAX;
            for (int pass = 0; pass < 2 && best == SIZE_MAX; ++pass)
                for (size_t j = 0; j < cap.draws.size() && best == SIZE_MAX; ++j)
                    if (owner[j] < 0 && !madeText[j] && Near(n.world, cap.draws[j].world, 1e-5f) && n.verts == cap.draws[j].verts &&
                        n.idx == cap.draws[j].idx && (pass || !memcmp(n.vp, cap.draws[j].vp, sizeof n.vp)))
                        best = j;
            if (best == SIZE_MAX)
            {
                report << "  L2 " << n.tag << ": NO game draw with its world, vertices and indices";
                for (size_t j = 0; j < cap.draws.size(); ++j)
                    if (Near(n.world, cap.draws[j].world, 1e-5f) && n.verts.size() == cap.draws[j].verts.size())
                        report << " (game draw " << j << ": vertices " << (n.verts == cap.draws[j].verts ? "equal" : "differ") << ", indices "
                               << (n.idx == cap.draws[j].idx ? "equal" : "differ") << ")";
                // the game's draw of the same texture and vertices, if any: where the two worlds part (a placement the records
                // do not give yet)
                const std::string nh = n.st[0].tex ? TextureHash(*n.st[0].tex) : "";
                for (size_t j = 0; j < cap.draws.size(); ++j)
                    if (!nh.empty() && cap.drawTex0[j].substr(0, 16) == nh && n.verts == cap.draws[j].verts)
                    {
                        char b[400];
                        const auto& g = cap.draws[j].world;
                        sprintf_s(b, " (game draw %zu, same texture and vertices: world %.4g %.4g %.4g / %.4g %.4g %.4g / %.4g %.4g %.4g @ %.5g %.5g %.5g; "
                                     "native %.4g %.4g %.4g / %.4g %.4g %.4g / %.4g %.4g %.4g @ %.5g %.5g %.5g)",
                                  j, g[0], g[1], g[2], g[4], g[5], g[6], g[8], g[9], g[10], g[12], g[13], g[14], n.world[0], n.world[1], n.world[2],
                                  n.world[4], n.world[5], n.world[6], n.world[8], n.world[9], n.world[10], n.world[12], n.world[13], n.world[14]);
                        report << b;
                        break;
                    }
                report << "\n";
                ++unmatched;
                continue;
            }
            if (best < last)
                ++inversions;
            last = best;
            owner[best] = static_cast<int>(s);
            std::string d = Level2(n, cap.draws[best], cap.drawTex0[best], wr);
            if (memcmp(n.vp, cap.draws[best].vp, sizeof n.vp))
            {
                const u32* gv = cap.draws[best].vp;
                char b[120];
                sprintf_s(b, " viewport %u,%u,%u,%u/game %u,%u,%u,%u", n.vp[0], n.vp[1], n.vp[2], n.vp[3], gv[0], gv[1], gv[2], gv[3]);
                d += b;
            }
            // the largest difference of the world and projection under level 2's tolerance (a sub-pixel shift at an edge)
            float dw = 0, dp = 0;
            for (int q = 0; q < 16; ++q)
                dw = (std::max)(dw, std::fabs(n.world[q] - cap.draws[best].world[q])), dp = (std::max)(dp, std::fabs(n.proj[q] - cap.draws[best].proj[q]));
            // and of the texture matrix it sets (a native draw that sets none leaves the game's: cmd.h Stage::ttSet)
            float dt = 0;
            if (n.st[0].ttSet)
                for (int q = 0; q < 16; ++q)
                    dt = (std::max)(dt, std::fabs(n.st[0].tt[q] - cap.draws[best].st[0].tt[q]));
            char dd[120];
            if (n.st[0].ttSet)
                sprintf_s(dd, " (world within %.3g, proj %.3g, texture matrix %.3g)", dw, dp, dt);
            else
                sprintf_s(dd, " (world within %.3g, proj %.3g)", dw, dp);
            report << "  L2 " << n.tag << " = game draw " << best << (d.empty() ? ": EQUAL" : ": DIFFERS" + d) << dd << "\n";
            if (d.empty())
                ++l2eq;
            else
                ++l2diff;
            composite[best] = n;
            if (getenv("FLBENCH_DIAG_GAME_MATRICES")) // (diagnostic only: the game's own world and projection)
                composite[best].world = cap.draws[best].world, composite[best].proj = cap.draws[best].proj;
            // (diagnostic only, 326_ "PROOFS 2": FLBENCH_DIAG_GAME_DRAW = 1 puts the game's whole draw in the native's place - a miss
            // that stays is no native draw's field; = a field name (st0 st1 tt0 tt1 tss0 tss1 tex rs mat mtx geo vp) only that field)
            if (const char* gd = getenv("FLBENCH_DIAG_GAME_DRAW"))
            {
                DrawCmd& c = composite[best];
                const DrawCmd& g = cap.draws[best];
                const std::string f = gd;
                if (f == "1") c = g;
                if (f == "st0") c.st[0] = g.st[0];
                if (f == "st1") c.st[1] = g.st[1], c.stages = g.stages;
                if (f == "tt0") c.st[0].tt = g.st[0].tt, c.st[0].ttSet = true;
                if (f == "tt1") c.st[1].tt = g.st[1].tt, c.st[1].ttSet = true;
                if (f == "tss0") c.st[0].tss = g.st[0].tss;
                if (f == "tss1") c.st[1].tss = g.st[1].tss;
                if (f == "tex") c.st[0].tex = g.st[0].tex;
                if (f == "texcmp" && c.st[0].tex && g.st[0].tex) // each level of the native's texture against the game's
                {
                    const auto& a = c.st[0].tex->levels;
                    const auto& b = g.st[0].tex->levels;
                    std::string o;
                    for (size_t q = 0; q < (std::max)(a.size(), b.size()); ++q)
                        o += q < a.size() && q < b.size() ? (a[q] == b[q] ? "=" : "x") : "-";
                    fprintf(stderr, "texcmp draw %zu %s: %zu/%zu levels %s\n", best, n.tag.c_str(), a.size(), b.size(), o.c_str());
                }
                if (f == "rs") c.rs = g.rs;
                if (f == "mat") c.mat = g.mat, c.lights = g.lights;
                if (f == "mtx") c.world = g.world, c.view = g.view, c.proj = g.proj;
                if (f == "geo") c.verts = g.verts, c.idx = g.idx, c.prims = g.prims, c.fvf = g.fvf, c.stride = g.stride, c.prim = g.prim;
                if (f == "vp") memcpy(c.vp, g.vp, sizeof c.vp), c.vpz[0] = g.vpz[0], c.vpz[1] = g.vpz[1];
            }
            elements << " " << best;
        }
        elements << "\n";
    }
    // the flat icons' sheets: a game draw takes a sheet's native draw only whole - every quad in the game's order within 0.002 px,
    // its depth, rhw, colour and texture coordinates exact, its texture the same content - else the game's draw stays (named)
    // (the indicator parts' sheets the same way, after the icons': "indicator parts <sheet>")
    for (size_t si = 0; si < iconSheets.size() + partSheets.size(); ++si)
    {
        const bool isPart = si >= iconSheets.size();
        const IconSheet& sh = isPart ? partSheets[si - iconSheets.size()] : iconSheets[si];
        const std::string label = isPart ? "indicator parts" : "flat icons";
        const std::string nh = TextureHash(*sh.tex);
        const DrawCmd& n = sh.draw;
        std::string why = "no game draw of its texture " + nh;
        size_t take = SIZE_MAX;
        float worst = 0;
        for (size_t j = 0; j < cap.draws.size() && take == SIZE_MAX; ++j)
        {
            const DrawCmd& g = cap.draws[j];
            if (owner[j] >= 0 || madeText[j] || g.fvf != 0x1C4 || g.stride != 32 || cap.drawTex0[j].substr(0, 16) != nh)
                continue;
            if (g.verts.size() != n.verts.size() || g.idx != n.idx)
            {
                why = "game draw " + std::to_string(j) + " holds " + std::to_string(g.verts.size() / 128) + " quads, the records " +
                      std::to_string(n.verts.size() / 128);
                continue;
            }
            float w = 0;
            std::string bad;
            for (size_t v = 0; v < n.verts.size() / 32 && bad.empty(); ++v)
            {
                float a[8], b[8];
                memcpy(a, &n.verts[v * 32], 32), memcpy(b, &g.verts[v * 32], 32);
                w = (std::max)(w, (std::max)(std::fabs(a[0] - b[0]), std::fabs(a[1] - b[1])));
                if (std::fabs(a[0] - b[0]) > 0.002f || std::fabs(a[1] - b[1]) > 0.002f || std::fabs(a[2] - b[2]) > 1e-6f || std::fabs(a[3] - b[3]) > 1e-6f ||
                    memcmp(&a[4], &b[4], 8) || std::fabs(a[6] - b[6]) > 1e-6f || std::fabs(a[7] - b[7]) > 1e-6f)
                {
                    char vs[200];
                    unsigned ca = 0, cb = 0;
                    memcpy(&ca, &a[4], 4), memcpy(&cb, &b[4], 4);
                    sprintf_s(vs, "records %.3f,%.3f z %g rhw %g %08X uv %g,%g; game %.3f,%.3f z %g rhw %g %08X uv %g,%g", a[0], a[1],
                              a[2], a[3], ca, a[6], a[7], b[0], b[1], b[2], b[3], cb, b[6], b[7]);
                    bad = "vertex " + std::to_string(v) + " (" + sh.who[v / 4] + ") differs: " + vs;
                }
            }
            if (!bad.empty())
            {
                why = "game draw " + std::to_string(j) + ": " + bad;
                continue;
            }
            take = j, worst = w;
        }
        if (take == SIZE_MAX)
        {
            report << "  " << (isPart ? "parts " : "icons ") << sh.name << ": NOT TAKEN (" << why << ")\n";
            ++unmatched;
            continue;
        }
        owner[take] = static_cast<int>(spans.size() + si);
        report << "  " << (isPart ? "parts " : "icons ") << sh.name << " = game draw " << take << ": " << sh.who.size() << " quads equal (place within "
               << worst << " px)\n";
        composite[take] = n;
        elements << "element " << label << " " << sh.name << " draws " << take << "\n";
    }
    // the gauges' bars, the same way: an untextured pretransformed game draw (stage 0's texture none, or one the capture could
    // not hash: `type5`) takes a bar whole - every quad in order within 0.002 px, depth, rhw, colours and uv exact
    for (size_t gi = 0; gi < gaugeAt.size(); ++gi)
    {
        const DrawCmd& n = natives[gaugeAt[gi]];
        std::string why = "no untextured screen draw of its quads";
        size_t take = SIZE_MAX;
        float worst = 0;
        for (size_t j = 0; j < cap.draws.size() && take == SIZE_MAX; ++j)
        {
            const DrawCmd& g = cap.draws[j];
            if (owner[j] >= 0 || madeText[j] || g.fvf != 0x1C4 || g.stride != 32 || (cap.drawTex0[j] != "0" && cap.drawTex0[j].rfind("type", 0)))
                continue;
            if (g.verts.size() != n.verts.size() || g.idx != n.idx)
                continue;
            float w = 0;
            std::string bad;
            for (size_t v = 0; v < n.verts.size() / 32 && bad.empty(); ++v)
            {
                float a[8], b[8];
                memcpy(a, &n.verts[v * 32], 32), memcpy(b, &g.verts[v * 32], 32);
                w = (std::max)(w, (std::max)(std::fabs(a[0] - b[0]), std::fabs(a[1] - b[1])));
                if (std::fabs(a[0] - b[0]) > 0.002f || std::fabs(a[1] - b[1]) > 0.002f || a[2] != b[2] || a[3] != b[3] || memcmp(&a[4], &b[4], 8) ||
                    a[6] != b[6] || a[7] != b[7])
                    bad = "vertex " + std::to_string(v) + " differs";
            }
            if (!bad.empty())
            {
                why = "game draw " + std::to_string(j) + ": " + bad;
                continue;
            }
            take = j, worst = w;
        }
        if (take == SIZE_MAX)
        {
            report << "  " << n.tag << ": NOT TAKEN (" << why << ")\n";
            ++unmatched;
            continue;
        }
        owner[take] = static_cast<int>(spans.size() + iconSheets.size() + partSheets.size() + gi);
        const std::string l2 = Level2(n, cap.draws[take], cap.drawTex0[take], wr);
        report << "  " << n.tag << " = game draw " << take << ": " << n.verts.size() / 128 << " quads equal (place within " << worst
               << " px); states" << (l2.empty() ? ": equal" : l2) << "\n";
        composite[take] = n;
        elements << "element " << n.tag << " draws " << take << "\n";
    }
    // the line batches (LineDraw): a game draw of WorldUpdate's flush (before `uipass`) takes a batch only whole - XYZ | DIFFUSE,
    // the indices equal, every vertex within 0.002 px, its z and colour exact, the matrices within 1e-6 and the states that decide
    // its pixels as the native's (z test, alpha test, blending, culling, lighting, the vertex colour's source, stage 0 off) - else
    // the game's draw stays (named)
    {
        const size_t flushN = FlushDraws(capDir + "\\frame_" + std::to_string(frame) + ".draws.txt");
        for (size_t li = 0; li < lineDraws.size(); ++li)
        {
            const DrawCmd& n = lineDraws[li];
            std::string why = "no draw of WorldUpdate's flush with its vertices (XYZ | DIFFUSE)";
            size_t take = SIZE_MAX;
            float worst = 0;
            for (size_t j = 0; j < flushN && j < cap.draws.size() && take == SIZE_MAX; ++j)
            {
                const DrawCmd& g = cap.draws[j];
                if (owner[j] >= 0 || madeText[j] || g.fvf != 0x42 || g.stride != 16)
                    continue;
                if (g.verts.size() != n.verts.size() || g.idx != n.idx)
                {
                    why = benchfmt::Fmt("game draw %zu holds %zu lines, the records %zu", j, g.verts.size() / 128, n.verts.size() / 128);
                    continue;
                }
                std::string bad;
                float w = 0;
                for (size_t v = 0; v < n.verts.size() / 16 && bad.empty(); ++v)
                {
                    float a[3], b[3];
                    u32 ca = 0, cb = 0;
                    memcpy(a, &n.verts[v * 16], 12), memcpy(b, &g.verts[v * 16], 12);
                    memcpy(&ca, &n.verts[v * 16 + 12], 4), memcpy(&cb, &g.verts[v * 16 + 12], 4);
                    w = (std::max)(w, (std::max)(std::fabs(a[0] - b[0]), std::fabs(a[1] - b[1])));
                    if (std::fabs(a[0] - b[0]) > 0.002f || std::fabs(a[1] - b[1]) > 0.002f || a[2] != b[2] || ca != cb)
                        bad = benchfmt::Fmt("vertex %zu differs: records %.3f,%.3f,%g %08X; game %.3f,%.3f,%g %08X", v, a[0], a[1], a[2], ca, b[0],
                                            b[1], b[2], cb);
                }
                if (bad.empty() && (!Near(n.world, g.world, 1e-6f) || !Near(n.view, g.view, 1e-6f) || !Near(n.proj, g.proj, 1e-6f)))
                    bad = "its matrices differ (world, view or projection)";
                for (int s : {7, 15, 19, 20, 22, 24, 25, 27, 137, 141, 145})
                {
                    auto gn = g.rs.find(s);
                    auto nn = n.rs.find(s);
                    if (bad.empty() && (gn == g.rs.end() || nn == n.rs.end() || gn->second != nn->second))
                        bad = benchfmt::Fmt("render state %d: records %s, game %s", s, nn == n.rs.end() ? "unset" : std::to_string(nn->second).c_str(),
                                            gn == g.rs.end() ? "unset" : std::to_string(gn->second).c_str());
                }
                auto op = [&g](int t) {
                    auto f = g.st[0].tss.find(t);
                    return f == g.st[0].tss.end() ? 0u : f->second;
                };
                if (bad.empty() && (op(1) != 1 || op(4) != 1))
                    bad = benchfmt::Fmt("stage 0 colour / alpha op %u / %u, not DISABLE", op(1), op(4));
                if (!bad.empty())
                {
                    why = "game draw " + std::to_string(j) + ": " + bad;
                    continue;
                }
                take = j, worst = w;
            }
            if (take == SIZE_MAX)
            {
                report << "  " << n.tag << ": NOT TAKEN (" << why << ")\n";
                ++unmatched;
                continue;
            }
            owner[take] = static_cast<int>(spans.size() + iconSheets.size() + partSheets.size() + gaugeAt.size() + li);
            report << "  " << n.tag << " = game draw " << take << ": " << n.verts.size() / 128 << " lines equal (place within " << worst << " px)\n";
            composite[take] = n;
            elements << "element " << n.tag << " draws " << take << "\n";
        }
    }
    // the GL draws built above (FLBENCH_CLASSIC_GL=1): each draw of one control takes the game's GL draw (fvf 0x142, stride 24) of
    // the same primitive, count and indices whose vertices are its own (place within the builder's `place`, depth and colour exact,
    // a textured draw's texture coordinates exact), each after the one before in the game's order; then level 2 (states,
    // matrices). Else the game's draws stay (named).
    for (size_t gi = 0; gi < glMade.size(); ++gi)
    {
        const GlMade& m = glMade[gi];
        size_t first = 0;
        std::vector<size_t> took;
        std::string why;
        for (const DrawCmd& n : m.draws)
        {
            size_t take = SIZE_MAX;
            why = n.tag + ": no GL draw (fvf 0x142) with its vertices from game draw " + std::to_string(first);
            for (size_t j = first; j < cap.draws.size() && take == SIZE_MAX; ++j)
            {
                const DrawCmd& g = cap.draws[j];
                if (owner[j] >= 0 || madeText[j] || g.fvf != 0x142 || g.stride != 24 || g.prim != n.prim || g.prims != n.prims || g.idx != n.idx ||
                    g.verts.size() != n.verts.size())
                    continue;
                // (a textured draw's texture coordinates too: with stage 0 off they draw nothing, and the GL layer leaves the last
                // ones set in a vertex that sets none)
                const auto st0 = n.st[0].tss.find(1);
                const bool textured = st0 != n.st[0].tss.end() && st0->second != 1;
                bool same = true;
                for (size_t v = 0; v < n.verts.size() / 24 && same; ++v)
                {
                    float a[3], b[3];
                    memcpy(a, &n.verts[v * 24], 12), memcpy(b, &g.verts[v * 24], 12);
                    same = std::fabs(a[0] - b[0]) <= m.place && std::fabs(a[1] - b[1]) <= m.place && a[2] == b[2] &&
                           !memcmp(&n.verts[v * 24 + 12], &g.verts[v * 24 + 12], 4) && (!textured || !memcmp(&n.verts[v * 24 + 16], &g.verts[v * 24 + 16], 8));
                }
                if (!same)
                    continue;
                // the matrices (a draw of another control at its own place: two of one class draw the same vertices), then the
                // states that decide its pixels (as the line batches': depth test, alpha test, blending, culling, fog, lighting, the
                // vertex colour's source, stage 0), else refused, named
                if (!Near(n.world, g.world, 1e-6f) || !Near(n.view, g.view, 1e-6f) || !Near(n.proj, g.proj, 1e-6f))
                {
                    why = n.tag + ": game draw " + std::to_string(j) + " (its vertices): its matrices differ (world, view or projection)";
                    continue;
                }
                std::string bad;
                for (int s : {7, 15, 19, 20, 22, 24, 25, 27, 28, 137, 141, 145})
                {
                    auto gn = g.rs.find(s);
                    auto nn = n.rs.find(s);
                    if (bad.empty() && (gn == g.rs.end() || nn == n.rs.end() || gn->second != nn->second))
                        bad = benchfmt::Fmt("render state %d: records %s, game %s", s, nn == n.rs.end() ? "unset" : std::to_string(nn->second).c_str(),
                                            gn == g.rs.end() ? "unset" : std::to_string(gn->second).c_str());
                }
                // stage 0's colour and alpha op and their arguments as the records' (an op DISABLE in both: its arguments draw
                // nothing), and a textured draw's texture the same content
                for (int t : {1, 4})
                {
                    auto f = g.st[0].tss.find(t);
                    auto nf = n.st[0].tss.find(t);
                    if (bad.empty() && (f == g.st[0].tss.end() || nf == n.st[0].tss.end() || f->second != nf->second))
                        bad = benchfmt::Fmt("stage 0 %s op: records %u, game %u", t == 1 ? "colour" : "alpha", nf == n.st[0].tss.end() ? 0xDEADu : nf->second,
                                            f == g.st[0].tss.end() ? 0xDEADu : f->second);
                    for (int a = t + 1; a <= t + 2 && bad.empty() && f->second != 1; ++a)
                    {
                        auto ga = g.st[0].tss.find(a);
                        auto na = n.st[0].tss.find(a);
                        if (ga == g.st[0].tss.end() || na == n.st[0].tss.end() || ga->second != na->second)
                            bad = benchfmt::Fmt("stage 0 state %d: records %u, game %u", a, na == n.st[0].tss.end() ? 0xDEADu : na->second,
                                                ga == g.st[0].tss.end() ? 0xDEADu : ga->second);
                    }
                }
                if (bad.empty() && textured)
                {
                    const std::string nh = n.st[0].tex ? TextureHash(*n.st[0].tex) : "0";
                    const std::string gh = cap.drawTex0[j].substr(0, cap.drawTex0[j].find(':'));
                    if (nh != gh)
                        bad = "its texture " + nh + ", the game's " + gh;
                }
                // the filters as the device holds them after the wrapper's table (POINT turns the chain's multisampling off)
                for (int t : {16, 17})
                {
                    auto f = g.st[0].tss.find(t);
                    auto nf = n.st[0].tss.find(t);
                    u32 nv = nf == n.st[0].tss.end() ? 0xDEAD : nf->second;
                    if (wr.filterToAniso && nv == 2 && (t == 17 || wr.magToAniso))
                        nv = 3;
                    if (bad.empty() && (f == g.st[0].tss.end() || f->second != nv))
                        bad = benchfmt::Fmt("stage 0 filter %d: records %u, game %u", t, nv, f == g.st[0].tss.end() ? 0xDEADu : f->second);
                }
                if (!bad.empty())
                {
                    why = n.tag + ": game draw " + std::to_string(j) + ": " + bad;
                    break;
                }
                take = j;
            }
            if (take == SIZE_MAX)
                break;
            took.push_back(take), first = take + 1;
        }
        if (took.size() != m.draws.size())
        {
            report << "  " << m.tag << ": NOT TAKEN (" << why << ")\n";
            ++unmatched;
            continue;
        }
        for (size_t i = 0; i < took.size(); ++i)
        {
            const size_t j = took[i];
            owner[j] = (1 << 20) + static_cast<int>(gi);
            std::string l2 = Level2(m.draws[i], cap.draws[j], cap.drawTex0[j], wr);
            // (the chain's 'SSAA' value on every game draw, which no native draw sets: the model draws above read the same)
            if (const size_t p = l2.find(" rs181 not set natively (game "); p != std::string::npos)
                l2.erase(p, l2.find(')', p) + 1 - p);
            // (taken on its vertices, matrices and the states that decide its pixels; what else level 2 sees is named, not counted:
            // with depth and stage 0 off, the depth function, the sampler states and the texture left bound draw nothing)
            report << "  " << m.draws[i].tag << " = game draw " << j << ": vertices, matrices and the states deciding its pixels equal; level 2 "
                   << (l2.empty() ? "EQUAL (rs181 aside)" : "otherwise:" + l2) << "\n";
            composite[j] = m.draws[i];
            // (diagnostic only, as FLBENCH_DIAG_GAME_DRAW for the model draws: FLBENCH_DIAG_GL_DRAW = 1 the game's whole draw in
            // its place; st0 / rs / tex / mtx that field only)
            if (const char* gd = getenv("FLBENCH_DIAG_GL_DRAW"))
            {
                DrawCmd& c = composite[j];
                const DrawCmd& g = cap.draws[j];
                const std::string f = gd;
                if (f == "1")
                    c = g;
                if (f == "st0")
                    c.st[0] = g.st[0];
                if (f == "rs")
                    c.rs = g.rs;
                if (f == "tex")
                    c.st[0].tex = g.st[0].tex;
                if (f == "tss0")
                    c.st[0].tss = g.st[0].tss;
                if (f == "tt0")
                    c.st[0].tt = g.st[0].tt, c.st[0].ttSet = g.st[0].ttSet;
                if (f == "mtx")
                    c.world = g.world, c.view = g.view, c.proj = g.proj;
            }
        }
        elements << "element " << m.tag << " draws";
        for (size_t j : took)
            elements << " " << j;
        elements << "\n";
    }
    // the 3D views' wire: each built wire in the place of the draw its view line names (the next draw: its number, fvf 0x42 and a
    // line list all agree, else not placed: named), judged by its own check (WireL2); a view not built leaves the game's draw,
    // its report line saying why (frame_compare.py: no wire facts left out as owed, records present and not built NOT PROVEN)
    std::map<size_t, std::string> wireNote; // game draw -> the replayed line's suffix
    int wireEq = 0;
    for (size_t wi = 0; wi < wires.size(); ++wi)
    {
        const WireMade& m = wires[wi];
        const size_t j = m.v->before;
        const bool paired = j < cap.draws.size() && cap.draws[j].tag == "draw " + std::to_string(m.v->draw) && cap.draws[j].fvf == 0x42 &&
                            cap.draws[j].prim == 2;
        if (!paired)
        {
            report << "  " << m.tag << ": its view line names draw " << m.v->draw << ", the next draw is "
                   << (j < cap.draws.size() ? cap.draws[j].tag + benchfmt::Fmt(" fvf %X prim %d", cap.draws[j].fvf, cap.draws[j].prim) : "none")
                   << ": not placed\n";
            ++wireBad;
            continue;
        }
        if (!m.built)
        {
            wireNote[j] = std::string("; 3D view wire: ") + (m.recorded ? "NOT BUILT (" : "no wire facts (") + m.why + ")";
            continue;
        }
        if (owner[j] >= 0 || madeText[j])
        {
            report << "  " << m.tag << ": game draw " << j << " taken by another native draw: not placed\n";
            ++wireBad;
            continue;
        }
        owner[j] = static_cast<int>(spans.size() + iconSheets.size() + partSheets.size() + gaugeAt.size() + lineDraws.size() + 1 + wi);
        const std::string l2 = WireL2(m.one[0], cap.draws[j], cap.drawTex0[j]);
        report << "  " << m.tag << " = game draw " << j << ": " << m.one[0].verts.size() / 16 << " vertices, " << m.one[0].prims << " lines; level 2 "
               << (l2.empty() ? "EQUAL (vertices, indices, colours, world, view, projection bit for bit; viewport; states)" : "DIFFERS" + l2) << "\n";
        if (l2.empty())
            ++wireEq;
        else
            ++wireBad;
        composite[j] = m.one[0];
        elements << "element " << m.tag << " draws " << j << "\n";
    }
    // a game line list of fvf 0x42 with no view line (a capture before them): a 3D view's wire with no facts
    for (size_t j = 0; j < cap.draws.size(); ++j)
        if (owner[j] < 0 && !madeText[j] && cap.draws[j].fvf == 0x42 && cap.draws[j].prim == 2 && !wireNote.count(j))
            wireNote[j] = "; 3D view wire: no wire facts (no view line: a capture before them)";
    // the rich text boxes: the game's tile draws (the first of its draw call) take the native tiles only whole - each tile's texture
    // byte for byte (an empty page is a transparent quad: the pixel judge cannot tell it from no draw, so its bytes and quads are
    // the evidence), its quads, indices and stage-0 states as TextL2 reads them; the render states too but 181 (D3DRS_ADAPTIVETESS_Y
    // 0x41415353 'SSAA': the chain's on every game draw of the frame, no native draw sets it - the model draws above read the same)
    for (const RichMade& m : richMade)
    {
        std::string why;
        if (m.game.size() < m.tiles.size() || m.mine.size() != m.tiles.size())
            why = benchfmt::Fmt("%zu tile(s) natively, %zu draw(s) of them, the game %zu draw(s) in its call", m.tiles.size(), m.mine.size(), m.game.size());
        for (size_t i = 0; i < m.tiles.size() && why.empty(); ++i)
        {
            const size_t j = m.game[i];
            if (j >= cap.draws.size() || owner[j] >= 0 || madeText[j])
            {
                why = "its draw " + std::to_string(j) + " is not free";
                break;
            }
            const DrawCmd& g = cap.draws[j];
            const RichTile& t = m.tiles[i];
            const Texture* gt = g.st[0].tex.get();
            const std::string nh = UsedHash(*t.tex, t.w, t.h), gh = gt ? UsedHash(*gt, t.w, t.h) : "none";
            if (!gt || gt->w != t.tex->w || gt->h != t.tex->h || nh != gh)
                why = benchfmt::Fmt("tile %zu: native %dx%d #%s, game draw %zu %s #%s", i, t.tex->w, t.tex->h, nh.c_str(), j,
                                    gt ? (std::to_string(gt->w) + "x" + std::to_string(gt->h)).c_str() : "untextured", gh.c_str());
            std::string d2 = TextL2(m.mine[i], g, wr);
            for (const std::string sentinel : {" rs181 not set natively"})
                if (const size_t p = d2.find(sentinel); p != std::string::npos)
                    d2.erase(p, sentinel.size());
            if (why.empty() && !d2.empty())
                why = "tile " + std::to_string(i) + " = game draw " + std::to_string(j) + ": level 2 differs:" + d2;
        }
        if (!why.empty())
        {
            report << "  " << m.tag << ": NOT TAKEN (" << why << ")\n";
            ++unmatched;
            continue;
        }
        elements << "element " << m.tag << " draws";
        report << "  " << m.tag << " =";
        for (size_t i = 0; i < m.tiles.size(); ++i)
        {
            owner[m.game[i]] = static_cast<int>(spans.size() + iconSheets.size() + partSheets.size() + gaugeAt.size() + lineDraws.size());
            composite[m.game[i]] = m.mine[i];
            elements << " " << m.game[i];
            report << " game draw " << m.game[i] << " (tile " << m.tiles[i].tex->w << "x" << m.tiles[i].tex->h << " byte-equal #"
                   << UsedHash(*m.tiles[i].tex, m.tiles[i].w, m.tiles[i].h) << ")";
        }
        elements << "\n";
        report << "; its quads and states equal (rs181 aside)";
        if (m.game.size() > m.tiles.size())
            report << "; " << m.game.size() - m.tiles.size() << " more draw(s) inside its call (its children: the game's)";
        report << "\n";
    }
    elements << "element text draws";
    for (size_t j = 0; j < madeText.size(); ++j)
        if (madeText[j])
            elements << " " << j;
    elements << "\n";
    // what stayed the game's own call (replayed), by kind
    std::set<size_t> pageDraws;
    for (const CapPage& cp : CapturePages(cap))
        pageDraws.insert(cp.draw);
    std::map<std::string, int> kept;
    int nat = 0;
    for (size_t j = 0; j < cap.draws.size(); ++j)
        if (owner[j] >= 0 || madeText[j])
            ++nat;
        else
        {
            ++kept[KindOf(cap.draws[j], pageDraws.count(j) != 0)];
            const auto note = wireNote.find(j);
            report << "  replayed draw " << j << ": " << KindOf(cap.draws[j], pageDraws.count(j) != 0) << ", texture " << cap.drawTex0[j]
                   << (note != wireNote.end() ? note->second : "") << "\n";
        }
    report << "composite: " << cap.draws.size() << " game draws, " << nat << " made natively (" << l2eq << " model draws level-2 equal, "
           << l2diff << " differ; text " << std::count(madeText.begin(), madeText.end(), true) << "), replayed:";
    for (const auto& k : kept)
        report << " " << k.second << " " << k.first << ";";
    report << " native model draws with no game draw: " << unmatched << "; out of the game's order: " << inversions << "; 3D view wires "
           << wireEq << " level-2 equal, " << wireBad << " not built, not placed or differing\n";
    Result res;
    if (!draw(composite, out, res))
        return fprintf(stderr, "flbench classic frame: %s\n", res.error.c_str()), 5;
    report << "composite: " << res.drawn << " drawn, " << res.failed << " failed -> " << out << "\n";
    std::ofstream(out + ".elements.txt") << elements.str();
    std::ofstream(out + ".report.txt") << report.str();
    fputs(report.str().c_str(), stdout);
    return (l2diff || unmatched || failed || textVerdict || wireBad) ? 4 : 0;
}

namespace
{
std::string JsonStr(const std::string& s)
{
    std::string o = "\"";
    for (const unsigned char c : s)
        if (c == '"' || c == '\\')
            o += '\\', o += static_cast<char>(c);
        else if (c < 0x20)
        {
            char b[8];
            snprintf(b, sizeof b, "\\u%04x", c);
            o += b;
        }
        else
            o += static_cast<char>(c);
    return o + "\"";
}
std::string Num(float v)
{
    char b[32];
    snprintf(b, sizeof b, "%.6g", std::isfinite(v) ? v : 0.0f);
    return b;
}
} // namespace

bool FrameStateJson(const std::string& capDir, int frame, std::string& json, std::string& error)
{
    Capture cap;
    if (!ReadCapture(capDir, frame, cap))
        return error = cap.error, false;
    std::ostringstream o;
    char hex[16];
    snprintf(hex, sizeof hex, "%06X", cap.colour & 0xFFFFFF);
    o << "\"recorded\": \"" << cap.w << "x" << cap.h << "\", \"backdrop\": \"" << hex << "\", \"uiSkip\": " << cap.uiSkip << ", \"mip0\": " << cap.mip0
      << ", \"camera\": " << (cap.camera.size() > 0xA0 / 4 ? "true" : "false") << ", \"options\": {";
    bool first = true;
    for (const auto& op : cap.options)
        o << (first ? "" : ", ") << "\"" << op.first << "\": " << op.second, first = false;
    o << "}, \"fontHeights\": {";
    first = true;
    for (const auto& fh : cap.fontHeights)
        o << (first ? "" : ", ") << JsonStr(fh.first) << ": " << Num(fh.second), first = false;
    // the parts: every control the records say is drawn, in the tree's order, with its depth and the model its holder loaded
    std::map<u32, int> depth;
    o << "}, \"controls\": " << cap.controls.size() << ", \"parts\": [";
    first = true;
    for (size_t i = 0; i < cap.controls.size(); ++i)
    {
        const Control& k = cap.controls[i];
        const auto p = depth.find(k.parent);
        const int d = p == depth.end() ? 0 : p->second + 1;
        depth[k.ctl] = d;
        if (!k.drawn)
            continue;
        snprintf(hex, sizeof hex, "%X", k.state);
        o << (first ? "\n" : ",\n") << "{\"i\": " << i << ", \"name\": " << JsonStr(k.name) << ", \"depth\": " << d << ", \"model\": "
          << JsonStr(k.art == 0xFFFFFFFFu || !k.art ? "" : k.model) << ", \"state\": \"" << hex << "\", \"pose\": " << (k.hasPose || k.drawHasPose ? "true" : "false") << "}";
        first = false;
    }
    // the text boxes, in call order: their string, font, box (the capture's pixels) and what can be changed
    const std::vector<TextLog> logs = ReadTextLog(capDir + "\\frame_" + std::to_string(frame) + ".draws.txt");
    o << "], \"texts\": [";
    first = true;
    int n = 0;
    for (size_t i = 0; i < logs.size(); ++i)
    {
        const TextLog& t = logs[i];
        if (t.kind != "textbox")
            continue;
        const std::string next = i + 1 < logs.size() ? logs[i + 1].kind : "";
        const char* kind = next == "textpaint" ? "text" : next == "numpaint" ? "number" : "empty";
        o << (first ? "\n" : ",\n") << "{\"i\": " << n++ << ", \"text\": " << JsonStr(Utf8(t.text)) << ", \"font\": " << JsonStr(t.s("font")) << ", \"box\": ["
          << Num(t.f("box", 0)) << ", " << Num(t.f("box", 1)) << ", " << Num(t.f("box", 2)) << ", " << Num(t.f("box", 3)) << "], \"kind\": \"" << kind
          << "\", \"lines\": " << (t.num("ml") ? "\"many\"" : "\"one\"") << "}";
        first = false;
    }
    o << "]";
    json = o.str();
    return true;
}
} // namespace classic
