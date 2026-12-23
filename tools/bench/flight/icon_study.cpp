// `flbench core --icon-study <folder>` (studies.h): the game's button pictures over their names in HUD 2's look, as decided
// (the maintainer, 12 Dec 19:22: the game's icons "with the name ... in a small row just under the icon ... rendered in the
// HoloHUD design language"; 22:42: the key "Either to the left of the name, or below it", the names "A: short, small", and
// "Both": the pad's LB words get icons, the mouse gets the Neural Net's five in flight). The cells are h2\h2_iconcell.h
// IconCell, as the mode bar draws them (h2_edges_man.cpp); drawn over the scene's own frame, as it is, in the open middle:
//   icons_<W>x<H>.png  the mode bar in every state with its keys left of the names and under them (IconRowKey's two answers),
//                      and the Neural Net's five as cells: not placed in the frame yet (his word on the place waits). The pad's
//                      LB items stand in the frame itself (h2_lb.cpp)
// Its pictures: the model's maneuver paths through the host's read (h2_frame.h IconPicture), the rest read here by the game's
// rule (GameIcon) from icon_table.h. The report says each picture's source and each row's width.
#include "studies.h"

#include "../../../modules/hud/src/h2/h2_buttonnames.h"
#include "../../../modules/hud/src/h2/h2_iconcell.h"
#include "../../../modules/hud/src/h2_picread.h"
#include "../fldl_write.h"
#include "../kitlist.h"
#include "icon_table.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>

namespace flight
{
namespace
{
struct Cell
{
    int id = 0;
    const h2::Picture* pic = nullptr;
    std::wstring name, key;
    h2::IconState s = h2::kIconRest;
};
// the pictures read here (by the game's rule), each once a run, under ids the host does not hand out
struct Read
{
    h2picread::IconSheets sheets;
    std::map<std::string, std::pair<int, h2::Picture>> pics;
    int next = h2::kPicIcon.first + 900;
    std::string said;
    const h2::Picture* At(const std::string& what, const std::string& path, int& id)
    {
        auto it = pics.find(path);
        if (it == pics.end())
        {
            h2::Picture p;
            std::string none, from;
            const reticlelook::Files* files = kitlist::Files();
            const bool ok = files && h2picread::GameIcon(*files, sheets, path, p, none, from);
            said += what + ": " + path + (ok ? " (" + from + ")" : ": none, " + (files ? none : "the install's files do not open")) + "\n";
            it = pics.emplace(path, std::make_pair(ok ? next++ : 0, std::move(p))).first;
        }
        return id = it->second.first, id ? &it->second.second : nullptr;
    }
    const h2::Picture* Of(const char* control, int& id)
    {
        for (const IconRow& r : kIconRows)
            if (!strcmp(r.control, control))
                return At(control, r.path, id);
        said += std::string(control) + ": not in icon_table.h\n";
        return id = 0, nullptr;
    }
};
// one picture's painter and lists, written over the frame as it is
struct Sheet
{
    h2::Atlas at;
    h2::Lists ls;
    h2::Painter p;
    Sheet(const h2::Frame& fr, const h2::FontSource& fonts, float u, float floor, float b) : p(ls, at, fonts, fr.LookNow(), u, floor, b) {}
};
std::string Write(const Sheet& s, const std::vector<uint32_t>& base, int W, int H, const std::string& file, std::string& undone)
{
    Image im;
    im.W = W, im.H = H, im.px.resize(base.size() * 3);
    for (size_t i = 0; i < base.size(); ++i)
        im.px[i * 3] = ((base[i] >> 16) & 0xFF) / 255.0f, im.px[i * 3 + 1] = ((base[i] >> 8) & 0xFF) / 255.0f, im.px[i * 3 + 2] = (base[i] & 0xFF) / 255.0f;
    ExecuteLists(s.ls, s.at, im);
    std::vector<uint32_t> out(base.size());
    for (size_t i = 0; i < out.size(); ++i)
    {
        auto c8 = [&](int c) { return static_cast<uint32_t>(std::min(1.0f, std::max(0.0f, im.px[i * 3 + c])) * 255.0f + 0.5f); };
        out[i] = 0xFF000000u | c8(0) << 16 | c8(1) << 8 | c8(2);
    }
    if (!fldl::WriteFile(file, fldl::PngBytes(W, H, out, "flbench core icon study (DESIGN STUDY, not in the game)")))
        return undone += "cannot write " + file + "; ", std::string();
    return file + "\n";
}
// a caption (the panels' title voice) at (x, y top); its height
float Caption(h2::Painter& p, float x, float y, const std::wstring& s, float px)
{
    h2::RoleAs vo(p, h2::kRolePanelTitle);
    p.Word(x, y, s, px, "la", 0.86f, 0);
    return roundf(px * 1.5f);
}
// a row of cells from x, their tops at y, the keys where `key` says (a key word's chip, Painter::Chip, as the edges' Chip
// measures one); its width and height (px); what it could not draw into `said`
struct RowOut
{
    float w = 0, h = 0;
};
RowOut Row(h2::Painter& p, const h2::IconCellLook& k, const std::vector<Cell>& cells, float x, float y, float air, h2::IconKeyAt key, std::string& said)
{
    RowOut r;
    float at = x;
    const float chipH = p.SignH();
    for (const Cell& c : cells)
    {
        float chipW = 0;
        if (!c.key.empty())
        {
            h2::VoiceAs vo(p, h2::kBody);
            chipW = p.KeyW(c.key);
        }
        const h2::IconCellBox b = h2::IconCellMeasure(p, k, c.name, at, y, chipW, chipH, key); // (the chip's height for all: the row level)
        h2::IconCell(p, b, c.id, c.pic, c.name, c.s, &said);
        if (float kx = 0, ky = 0; b.KeyAt(kx, ky))
        {
            h2::VoiceAs vo(p, h2::kBody);
            p.Chip(kx, ky, c.key, h2::kFamKeyGrey);
        }
        at = b.x1 + air;
        r.h = std::max(r.h, b.y1 - y);
    }
    r.w = at - air - x;
    return r;
}
std::wstring Num(float v) { return std::to_wstring(static_cast<int>(lroundf(v))); }
} // namespace

std::string IconStudyPictures(const std::string& dir, const h2::Frame& fr, const h2::Model& m, const h2::FrameIn& in, const std::vector<uint32_t>& base, int W, int H,
                              const h2::FontSource& fonts, std::string& undone)
{
    CreateDirectoryA(dir.c_str(), nullptr);
    const float u = fr.U(), b = H / 1080.0f, frameFloor = h2::kSmallest * u;
    const std::string size = std::to_string(W) + "x" + std::to_string(H);
    const h2::IconCellLook k = h2::GroupCell(fr.Type().sign / h2::Painter::kSignU); // (as the maneuver row and the LB rows have them)
    std::string rep = "icon study " + size + ": u " + std::to_string(u) + " px; the names asked at " + std::to_string(k.name) +
                      " u, drawn at max(that, the frame's floor max(17 u, 14 px) = " + std::to_string(std::max(frameFloor, h2::kTypeFloorPx)) +
                      " px) until a role's own smallest is in the painter\n";
    Read read;
    // the mode bar: the model's maneuvers by their paths (the host's read); refused ones by their grey picture, as the game shows them
    std::vector<Cell> man;
    for (size_t i = 0; i < m.edges.maneuvers.size(); ++i)
    {
        const h2::Maneuver& a = m.edges.maneuvers[i];
        Cell c;
        const bool no = a.possible.Has() && !a.possible.v, on = a.on.Has() && a.on.v;
        c.pic = h2::IconPicture(in, no && a.gray.Has() ? a.gray : a.icon, c.id);
        if (!c.pic && no)
            c.pic = h2::IconPicture(in, a.icon, c.id);
        c.name = a.word.Has() ? a.word.v : L"";
        c.key = a.key.key.Has() ? a.key.key.v : L"";
        c.s = on ? h2::kIconCurrent : no ? h2::kIconRefused : i == 2 ? h2::kIconHover : h2::kIconRest; // (DOCK under the pointer: the study's)
        rep += "maneuver " + std::to_string(i) + ": " + (a.icon.Has() ? a.icon.v : std::string("no path")) + " -> " +
               (c.pic ? "picture " + std::to_string(c.id) : std::string("NO PICTURE (the host read none)")) + ", " + h2::kIconStateNames[c.s] + "\n";
        man.push_back(c);
    }
    // the Neural Net's five
    const char* nn[5] = {"NNMissionLogButton", "NNNavmapButton", "NNInventoryButton", "NNPlayerInfoButton", "NNHelpButton"};
    std::vector<Cell> nns;
    for (int i = 0; i < 5; ++i)
    {
        Cell c;
        c.pic = read.Of(nn[i], c.id), c.name = h2::NnTabWord(i), c.s = i == 1 ? h2::kIconCurrent : h2::kIconRest;
        nns.push_back(c);
    }
    // (from the open middle; a small screen from higher up: the rows would reach the arch)
    const float x0 = roundf(0.30f * W), top = roundf((H < 800 ? 0.17f : 0.22f) * H), air = 10 * u, cap = std::max(h2::kTypeFloorPx, 17 * u);
    Sheet s(fr, fonts, u, frameFloor, b);
    float y = top;
    y += Caption(s.p, x0, y, L"ICON CELLS AS DECIDED (12 DEC): SHORT NAMES, SMALL; NAMES ASKED AT " + Num(k.name) + L" U - DESIGN STUDY", cap);
    const struct
    {
        const wchar_t* say;
        h2::IconKeyAt key;
    } bars[2] = {{L"MODE BAR, ITS KEYS LEFT OF THE NAMES (THE ROW HOLDS ONE LINE IN ITS ROOM)", h2::kKeyLeft},
                 {L"MODE BAR, ITS KEYS UNDER THE NAMES (IT DOES NOT)", h2::kKeyUnder}};
    for (const auto& bar : bars)
    {
        y += Caption(s.p, x0, y, bar.say, cap) + 4 * u;
        const RowOut r = Row(s.p, k, man, x0, y, air, bar.key, rep);
        rep += std::string("mode bar, keys ") + (bar.key == h2::kKeyLeft ? "left" : "under") + ": " + std::to_string(lroundf(r.w)) + " x " + std::to_string(lroundf(r.h)) + " px\n";
        y += r.h + 14 * u;
    }
    y += Caption(s.p, x0, y, L"THE NEURAL NET'S FIVE AS MOUSE BUTTONS IN FLIGHT (NOT PLACED YET)", cap) + 4 * u;
    const RowOut r = Row(s.p, k, nns, x0, y, air, h2::kKeyNone, rep);
    rep += "neural net: " + std::to_string(lroundf(r.w)) + " px\n";
    if (!s.p.ok)
        undone += "icon study: " + s.p.why + "; ";
    rep += Write(s, base, W, H, dir + "\\icons_" + size + ".png", undone);
    return rep + read.said;
}
} // namespace flight
