// FLvibed - the per-frame UI trace (uitrace.h): the game's control tree, as the UI pass will draw it, once a frame while armed.
#include "game/uitrace.h"

#include "clock.h"
#include "flexe.h"
#include "game/render.h"
#include "log.h"
#include "safemem.h"
#include "ui/hud2_kit.h"
#include "ui/ui.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace uitrace
{
namespace
{
// One control as the last frame wrote it (the delta's base). `n` is the record's numbers, compared as one block.
struct Numbers
{
    u32 state = 0, art = 0, layer = 0, hint = 0;
    u32 drawn = 0, projects = 0;
    int rect[4] = {};
    float pos[3] = {}, box[3] = {}, mat[12] = {};
    int tbox[4] = {}; // a rich text's own box (VtText +0x348 left, +0x34C top, +0x358 width, +0x35C height: pixels, windowtext.cpp)
};
struct Seen
{
    u32 parent = 0, vt = 0;
    Numbers n;
    char name[33] = {};
    std::string text; // a text control's string (UTF-8), its font entry and fixed height, its colour: one `t` line
    u32 frame = 0;    // the frame it was last seen in the tree
};

struct Trace
{
    FILE* file = nullptr;
    std::string path;
    int left = 0; // frames still to write
    u32 frame = 0;
    unsigned long long cycles = 0; // the game thread's cycle count at the last frame
    std::unordered_map<u32, Seen> seen;
    std::vector<std::string> marks; // written before the next frame's lines
    std::string buf;
} g;

std::vector<hud2kit::Drawn> g_kit; // the overlay pass's records (OverlayBegin / OverlayEnd)
bool g_kitOn = false;
std::string g_kitLast; // the last written frame's text lines: written again only when they change

bool Read(uintptr_t a, void* out, size_t n) { return safemem::Read(a, out, n); }

void Flush()
{
    if (g.file && !g.buf.empty())
        fwrite(g.buf.data(), 1, g.buf.size(), g.file);
    g.buf.clear();
}

void Close(const char* why)
{
    if (!g.file)
        return;
    Flush();
    fclose(g.file);
    g.file = nullptr;
    Log("uitrace: %u frames written to %s (%s)", g.frame, g.path.c_str(), why);
    g.left = 0;
    g.seen.clear();
}

void Add(const char* fmt, ...)
{
    char line[256];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n > 0)
        g.buf.append(line, static_cast<size_t>(std::min<int>(n, static_cast<int>(sizeof(line)) - 1)));
}

// A text control's string (the text object's +0 wide pointer), at most 400 characters, as UTF-8 with \ and line breaks escaped.
std::string WideAt(u32 p)
{
    std::string out;
    for (int i = 0; p && i < 400; ++i, p += 2)
    {
        wchar_t c = 0;
        if (!Read(p, &c, 2) || !c)
            break;
        if (c == L'\\')
            out += "\\\\";
        else if (c == L'\n')
            out += "\\n";
        else if (c == L'\r')
            out += "\\r";
        else if (c < 0x80)
            out += static_cast<char>(c);
        else if (c < 0x800)
            out += static_cast<char>(0xC0 | (c >> 6)), out += static_cast<char>(0x80 | (c & 0x3F));
        else
            out += static_cast<char>(0xE0 | (c >> 12)), out += static_cast<char>(0x80 | ((c >> 6) & 0x3F)), out += static_cast<char>(0x80 | (c & 0x3F));
    }
    return out;
}

// A string the draw kit drew, as UTF-8 with \ and line breaks escaped (WideAt's form), at most 400 characters
std::string Utf8(const std::wstring& w)
{
    std::string out;
    for (size_t i = 0; i < w.size() && i < 400; ++i)
    {
        const wchar_t c = w[i];
        if (c == L'\\')
            out += "\\\\";
        else if (c == L'\n')
            out += "\\n";
        else if (c == L'\r')
            out += "\\r";
        else if (c < 0x80)
            out += static_cast<char>(c);
        else if (c < 0x800)
            out += static_cast<char>(0xC0 | (c >> 6)), out += static_cast<char>(0x80 | (c & 0x3F));
        else
            out += static_cast<char>(0xE0 | (c >> 12)), out += static_cast<char>(0x80 | ((c >> 6) & 0x3F)), out += static_cast<char>(0x80 | (c & 0x3F));
    }
    return out;
}

// The record's numbers as the file writes them (after the drawn flag): art layer hint rect pos box matrix tbox.
void AddNumbers(const Numbers& n)
{
    char rect[64];
    if (n.projects)
        sprintf_s(rect, "%d %d %d %d", n.rect[0], n.rect[1], n.rect[2], n.rect[3]);
    else
        strcpy_s(rect, "? ? ? ?");
    Add(" %08X %X %X %s %g,%g,%g %g,%g,%g", n.art, n.layer, n.hint, rect, n.pos[0], n.pos[1], n.pos[2], n.box[0], n.box[1], n.box[2]);
    Add(" %g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g", n.mat[0], n.mat[1], n.mat[2], n.mat[3], n.mat[4], n.mat[5], n.mat[6], n.mat[7], n.mat[8], n.mat[9],
        n.mat[10], n.mat[11]);
    Add(" %d,%d,%d,%d", n.tbox[0], n.tbox[1], n.tbox[2], n.tbox[3]);
}

// One control and its subtree (children +0xC, siblings +0x8), drawn = bit 1 here and on every parent.
void Walk(u32 ctl, u32 parent, bool parentDrawn, int depth, std::unordered_set<u32>& visited, int& budget)
{
    if (!ctl || depth > 48 || budget-- <= 0 || !visited.insert(ctl).second)
        return;
    Seen now;
    u32 child = 0;
    if (!Read(ctl, &now.vt, 4) || !Read(ctl + 0xC, &child, 4))
        return;
    now.parent = parent;
    Numbers& n = now.n;
    Read(ctl + 0x6C, &n.state, 4);
    n.state &= 0xFF;
    Read(ctl + 0x84, &n.art, 4);
    Read(ctl + 0x70, &n.layer, 4); // (the UI pass sorts by +0x70 layer, then +0x68 depth: docs\game\README.md 0x59E300)
    Read(ctl + 0xCC, &n.hint, 4);
    Read(ctl + 0xA8, n.pos, 12);
    Read(ctl + 0xB4, n.box, 12);
    Read(ctl + 0x3C, n.mat, 48); // (the frame: 3 x 3 then the translation +0x60..+0x68, ui::ControlRect's arithmetic)
    Read(ctl + 0x18, now.name, 32);
    now.name[32] = 0;
    for (char& c : now.name) // (one token in the file: a name never holds a space the reader would split on)
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
            c = '_';
    n.drawn = parentDrawn && (n.state & 0x02);
    ui::Item it;
    if (ui::ControlRect(ctl, it))
    {
        n.projects = 1;
        n.rect[0] = static_cast<int>(it.x - it.hw), n.rect[1] = static_cast<int>(it.y - it.hh);
        n.rect[2] = static_cast<int>(it.x + it.hw), n.rect[3] = static_cast<int>(it.y + it.hh);
    }
    if (exe::VtText.is(now.vt)) // a rich text's box, pixels
    {
        int b[4] = {};
        if (Read(ctl + 0x348, &b[0], 8) && Read(ctl + 0x358, &b[2], 8))
            n.tbox[0] = b[0], n.tbox[1] = b[1], n.tbox[2] = b[0] + b[2], n.tbox[3] = b[1] + b[3];
    }
    else if (exe::VtTitleText.is(now.vt) || exe::VtTextEdit.is(now.vt)) // the text object +0x334: +0 the string, +0x1C the font entry (+0xD0 fixed_height)
    {
        u32 obj = 0, str = 0, font = 0, colour = 0;
        float fh = 0;
        if (Read(ctl + 0x334, &obj, 4) && obj && Read(obj, &str, 4))
        {
            Read(obj + 0x1C, &font, 4);
            if (font)
                Read(font + 0xD0, &fh, 4);
            Read(ctl + 0x348, &colour, 4);
            char head[64];
            sprintf_s(head, "%08X %g %08X ", font, fh, colour);
            now.text = head + WideAt(str);
        }
    }
    now.frame = g.frame;
    auto at = g.seen.find(ctl);
    const bool same = at != g.seen.end() && at->second.vt == now.vt && at->second.parent == now.parent &&
                      strcmp(at->second.name, now.name) == 0;
    if (!same)
    {
        if (at != g.seen.end())
            Add("- %08X\n", ctl);
        Add("+ %08X %08X %08X %02X %d", ctl, parent, now.vt, n.state, n.drawn ? 1 : 0);
        AddNumbers(n);
        Add(" %s\n", now.name[0] ? now.name : "-");
        if (!now.text.empty())
            Add("t %08X ", ctl), g.buf += now.text, g.buf += '\n';
    }
    else
    {
        const Seen& was = at->second;
        if (memcmp(&was.n, &n, sizeof(n)) != 0)
        {
            Add("~ %08X %02X %d", ctl, n.state, n.drawn ? 1 : 0);
            AddNumbers(n);
            Add("\n");
        }
        if (was.text != now.text)
            Add("t %08X ", ctl), g.buf += now.text, g.buf += '\n';
    }
    g.seen[ctl] = now;
    u32 c = child, prev = 0;
    for (int guard = 0; c && c != prev && guard < 600; ++guard)
    {
        Walk(c, ctl, n.drawn != 0, depth + 1, visited, budget);
        prev = c;
        u32 next = 0;
        if (!Read(c + 0x8, &next, 4))
            break;
        c = next;
    }
}
} // namespace

void Frame()
{
    if (g.left <= 0 || !g.file)
        return;
    ++g.frame;
    // (cost kind, core\clock.h: real time on the real thread, never virtual - a picture's Present stamp, grab's qpc.txt, pairs with it)
    const long long q = flclock::CostTicks();
    const unsigned long long cyc = flclock::ThreadCycles();
    for (const std::string& m : g.marks)
        Add("M %s\n", m.c_str());
    g.marks.clear();
    Add("F %u %lld %llu\n", g.frame, q, g.cycles ? cyc - g.cycles : 0ull);
    g.cycles = cyc;
    // the roots: the flat list's controls with no parent (a ring with a sentinel head, as debug::DumpUi walks it)
    std::unordered_set<u32> visited;
    int budget = 20000;
    const u32 head = Mem<u32>(exe::UiControls);
    u32 node = 0;
    if (head && !Read(head + 4, &node, 4))
        node = 0;
    for (int n = 0; node && node != head && n < 20000; ++n)
    {
        u32 next = 0, ctl = 0, parent = 1;
        if (!Read(node + 4, &next, 4) || !Read(node + 8, &ctl, 4))
            break;
        if (ctl && Read(ctl + 4, &parent, 4) && parent == 0)
            Walk(ctl, 0, true, 0, visited, budget);
        node = next;
    }
    for (auto it = g.seen.begin(); it != g.seen.end();)
        if (it->second.frame != g.frame)
            Add("- %08X\n", it->first), it = g.seen.erase(it);
        else
            ++it;
    if (g.buf.size() > (1u << 20))
        Flush();
    if (--g.left == 0)
        Close("done");
}

std::string Command(std::istream& in)
{
    std::string a;
    in >> a;
    std::ostringstream o;
    if (a.empty())
    {
        o << "uitrace " << (g.file ? "on" : "off") << " frame=" << g.frame << " left=" << g.left << " controls=" << g.seen.size()
          << " file=" << g.path;
        return o.str();
    }
    if (a == "stop")
    {
        const bool was = g.file != nullptr;
        Close("stopped");
        return was ? "uitrace stopped at frame " + std::to_string(g.frame) + ": " + g.path : "uitrace was off";
    }
    if (a == "mark")
    {
        std::string text;
        std::getline(in >> std::ws, text);
        for (char& c : text)
            if (c == '\r' || c == '\n')
                c = ' ';
        if (!g.file)
            return "uitrace off: no mark";
        g.marks.push_back(text);
        return "marked at frame " + std::to_string(g.frame + 1);
    }
    const int frames = atoi(a.c_str());
    std::string name;
    in >> name;
    if (name.empty())
        name = "uitrace.txt";
    if (frames <= 0 || frames > 200000 || name.find_first_of("\\/:") != std::string::npos)
        return "usage: uitrace <frames 1-200000> [file name in EXE\\] | mark <text> | stop";
    Close("restarted");
    g = Trace();
    g_kitLast.clear();
    g.path = DllDir() + name;
    if (fopen_s(&g.file, g.path.c_str(), "wb") || !g.file)
    {
        g.file = nullptr;
        return "uitrace: cannot write " + g.path;
    }
    int w = 0, h = 0;
    render::ScreenSize(w, h);
    Add("uitrace 2 qpcfreq=%lld screen=%dx%d\n", flclock::CostTicksPerSec(), w, h);
    g.left = frames;
    return "uitrace armed: " + std::to_string(frames) + " frames to " + g.path;
}

// HUD 2's texts of the frame: the draw kit's recorder (hud2_kit.h Record) over core's overlay pass, unless another recorder holds it
void OverlayBegin()
{
    g_kitOn = g.left > 0 && g.file && !hud2kit::Recording();
    if (g_kitOn)
        g_kit.clear(), hud2kit::Record(&g_kit);
}

void OverlayEnd()
{
    if (!g_kitOn)
        return;
    g_kitOn = false;
    if (hud2kit::Recording() != &g_kit) // (a test recorder armed inside the pass took the kit over: this frame's texts are not whole)
    {
        Add("K ?\n");
        g_kitLast.clear();
        return;
    }
    hud2kit::Record(nullptr);
    std::string lines, rest;
    int n = 0;
    for (const hud2kit::Drawn& d : g_kit)
        if ((d.kind == 'T' || d.kind == 'K') && d.cut != 'M') // (a marquee's text scrolls by design)
        {
            char l[80];
            sprintf_s(l, "T %d %d %d %d ", static_cast<int>(d.x0), static_cast<int>(d.y0), static_cast<int>(d.x1 + 0.5f), static_cast<int>(d.y1 + 0.5f));
            lines += l, lines += Utf8(d.text), lines += '\n', ++n;
        }
        else if (d.kind != 'T' && d.kind != 'K') // the rest of HUD 2's drawing (plates, shapes, glyphs, icons, arcs): kind, box, alpha in %
        {
            char l[96];
            sprintf_s(l, "P %c %d %d %d %d %d\n", d.kind ? d.kind : '?', static_cast<int>(d.x0), static_cast<int>(d.y0), static_cast<int>(d.x1 + 0.5f),
                      static_cast<int>(d.y1 + 0.5f), static_cast<int>(d.alpha * 100 + 0.5f));
            rest += l;
        }
    lines += rest;
    if (lines != g_kitLast)
    {
        Add("K %d\n", n);
        g.buf += lines;
        g_kitLast = lines;
    }
}

void Stop() { Close("unload"); }
} // namespace uitrace
