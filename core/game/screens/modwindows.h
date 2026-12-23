// FLvibed - the windows another mod made beside the game's: every top-level control (exe::UiControls) the game itself has no piece of.
// No mod is named here. Two tests, neither safe alone (seen on HD Edition 0.8): the name first - a control whose name stands in
// Freelancer.exe is a piece the game has, whoever made it (Zone.dll makes the game's arrival line, VersionText.dll the version's text) -
// then another module made it (maker.h) or holds its class. One that cannot be told is the game's, so it stays as it is without us.
// Windows drawn another way (ImGui, Direct3D) are in no list of the game's; FLUF's come over the bus (core\ui\flufaware.h).
#pragma once
#include "common.h"
#include "ui/ui.h"

#include <cstring>
#include <string>
#include <vector>

namespace modwindows
{
struct Window
{
    u32 ctl = 0;
    std::string name;
    std::wstring maker; // "" not seen made
    std::vector<ui::Piece> pieces; // what it takes of the screen (px): its pieces, never the room between them
    bool takes = false;            // one of them answers a click: a press on any of them is the window's
};
// Those shown this frame with a place on the screen. The list is walked only when a control came or went; none there costs nothing a frame.
const std::vector<Window>& Shown(); // (but the one HUD 2 stands for: winplates::Caught)
bool Takes(float x, float y); // a press there (px) is such a window's

// The panels those windows' pieces stand in (px): pieces near each other share one, one far off has its own, so nothing between them is taken.
// Our pages and menus keep clear of them (h2_game.cpp Draw) and their presses do (h2_reads.cpp).
struct Panel
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool takes = false; // of a window that takes presses
    bool shows = false; // one of its pieces is drawn (ui::Piece::shows): bare hot spots alone get no frame, no ground, no cut - only their presses
    float in[4] = {};   // the box round its pieces alone
};
const std::vector<Panel>& Panels();
bool Meets(float x0, float y0, float x1, float y1); // one of them meets this rectangle (px)
constexpr float kPanelPad = 0.022f, kPanelEdge = 0.0075f; // (shares of the screen's height: a panel past its pieces; from the screen's edge, where a piece leaves that)
// One window's pieces as panels, added to `out`: pure
inline void PanelsOf(const Window& w, float W, float H, std::vector<Panel>& out)
{
    const float pad = kPanelPad * H, edge = kPanelEdge * H;
    const size_t from = out.size();
    for (const ui::Piece& p : w.pieces)
        out.push_back({p.x0 - pad, p.y0 - pad, p.x1 + pad, p.y1 + pad, w.takes, p.shows});
    for (size_t i = from; i < out.size();) // (two that meet are one; a joined one is asked again against all)
    {
        bool joined = false;
        for (size_t k = from; k < out.size() && !joined; ++k)
            if (Panel &a = out[i], &b = out[k]; k != i && a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1)
            {
                b.x0 = a.x0 < b.x0 ? a.x0 : b.x0, b.y0 = a.y0 < b.y0 ? a.y0 : b.y0, b.x1 = a.x1 > b.x1 ? a.x1 : b.x1, b.y1 = a.y1 > b.y1 ? a.y1 : b.y1, b.shows = b.shows || a.shows;
                out.erase(out.begin() + static_cast<std::ptrdiff_t>(i)), i = from, joined = true;
            }
        i += !joined;
    }
    for (size_t i = from; i < out.size(); ++i) // (on the screen, a piece at its very edge whole)
    {
        Panel& a = out[i];
        auto low = [&](float v) { return v >= edge ? v : v + pad < edge ? v + pad : edge; };
        auto high = [&](float v, float most) { return v <= most - edge ? v : v - pad > most - edge ? v - pad : most - edge; };
        a.in[0] = a.x0 + pad, a.in[1] = a.y0 + pad, a.in[2] = a.x1 - pad, a.in[3] = a.y1 - pad;
        a.x0 = low(a.x0), a.y0 = low(a.y0), a.x1 = high(a.x1, W), a.y1 = high(a.y1, H);
    }
}

// An alert another mod put beside the game's own (Targetable_Objects' children: MissileAlert and its kin), by the same two tests, with a
// picture's file of its own. On: the mod shows it, or did within a blink's dark time. Its update and its state stay the mod's.
struct Alert
{
    u32 ctl = 0;
    std::string name, picture; // picture: the file under the install's folder ("DATA\...")
    std::wstring maker;
    double onAt = -1, seenAt = -1; // (wall seconds) on since, last seen on; -1 off
    u32 mesh = 0xFFFFFFFF;         // its drawing, taken off for this pass (HideAlerts)
    u32 hidAt = 0;                 // the frame it was last off in (coreframe::g_frame)
    bool left = false;             // the mod puts its drawing back itself: left to it from then on
    // the colour the game's draw adds to its picture (0xRRGGBB; -1 none read: not an image control): the image control's first colour
    // (0x588770: white with +0x346 no_coloring, its own +0x410 with +0x348, else UiColourNormal), which its model's HUDIconMaterial takes
    // (docs\game\hud.md "Which materials take the holder's colour")
    int tint = -1;
};
// The image control's first colour as its draw (0x588770) picks it, 0xRRGGBB (the game's u32 holds R in its low byte): pure
inline int DrawTint(unsigned char noColoring, unsigned char useColours, uint32_t own, uint32_t normal)
{
    const uint32_t c = noColoring ? 0xFFFFFFFFu : useColours ? own : normal;
    return static_cast<int>((c & 0xFF) << 16 | (c & 0xFF00) | (c >> 16 & 0xFF));
}
// Those on now, for who shows them in its own form; while it drew every one of them (`drew` in its last frame) the game does not (HideAlerts,
// after the game's update and before its UI pass; GiveAlertsBack right after the pass). Else they stand as the mod made them.
std::vector<const Alert*> TakeAlerts();
void HideAlerts(int drew);
void GiveAlertsBack();

std::string Report(); // the verb `modwindows`: every window, shown or not, every alert, and what else other modules put into the game's own windows

// A control's name as words: "HUD_JammerAlert" -> "Jammer Alert" (the game's own prefixes off): pure
inline std::string Words(const std::string& name)
{
    const size_t from = !name.compare(0, 4, "HUD_") ? 4 : !name.compare(0, 3, "NN_") ? 3 : 0;
    std::string out;
    for (size_t i = from; i < name.size(); ++i)
    {
        const char c = name[i];
        const bool up = c >= 'A' && c <= 'Z', lowBefore = i > from && ((name[i - 1] >= 'a' && name[i - 1] <= 'z') || (name[i - 1] >= '0' && name[i - 1] <= '9'));
        if ((c == '_' || (up && lowBefore)) && !out.empty() && out.back() != ' ')
            out += ' ';
        if (c != '_')
            out += c;
    }
    return out;
}

// `name` stands in `data` as a whole string, or as the beginning of one that takes a number at its end ("PauseButtonBox%d"): pure
inline bool GameHas(const char* data, size_t size, const std::string& name)
{
    if (name.empty() || size < 2)
        return false;
    size_t lead = name.size();
    while (lead > 0 && name[lead - 1] >= '0' && name[lead - 1] <= '9')
        --lead;
    if (!lead) // (digits alone: looked for whole)
        lead = name.size();
    const char* const end = data + size;
    for (const char* p = data + 1; static_cast<size_t>(end - p) > lead; ++p)
    {
        p = static_cast<const char*>(memchr(p, name[0], static_cast<size_t>(end - p) - lead));
        if (!p)
            return false;
        if (p[-1] || memcmp(p, name.data(), lead) != 0)
            continue;
        if (static_cast<size_t>(end - p) > name.size() && !memcmp(p, name.data(), name.size()) && !p[name.size()])
            return true;
        if (lead < name.size() && p[lead] == '%')
            return true;
    }
    return false;
}
} // namespace modwindows
