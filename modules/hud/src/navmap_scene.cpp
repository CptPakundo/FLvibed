// The full-screen nav map's furniture, legend and PAUSED laid out and drawn from what the host read: navmap_scene.h.
#include "navmap_scene.h"
#include "game/signsize.h" // (a recording made before the size was in it: Normal's)

#include "chiplook.h"
#include "game/promptfit.h"
#include "h2/h2_buttonnames.h" // (the zoom buttons' names)

#include <algorithm>
#include <cmath>

namespace navscene
{
using namespace hud2kit;
using navlayout::Grid;
using navlayout::kChipGap;
using navlayout::kChipH;
using navlayout::kPanelPad;
using navlayout::kSectionH;

void Ease(float& h, float target, float dt)
{
    h += (target - h) * (1 - std::exp(-dt / 0.05f));
    if (std::fabs(target - h) < 1)
        h = target;
}

// The left card's words: the objective, then the route; the y under what it drew (each block only with something to say).
static float LeftWords(const SceneIn& in, const Rect& p, float H)
{
    const float pad = 0.018f * H, x = p.x0 + pad, w = p.W() - 2 * pad, f = 0.030f * H;
    float y = p.y0 + pad - 0.014f * H; // (the first block's own step brings it to the plate's air)
    if (!in.objective.empty())
    {
        y += 0.026f * H;
        Text(x, y, L"OBJECTIVE", TextFloor(), Argb(kChrome, 1));
        y += 0.030f * H;
        std::wstring lines[2];
        float size = f;
        const int n = FitLines(in.objective, f, w, 0, lines, 2, size);
        for (int i = 0; i < n; ++i)
            Text(x, y + i * 0.034f * H, lines[i], size, Argb(kInk, 1));
        y += (n - 1) * 0.034f * H + 0.017f * H;
    }
    if (!in.route.empty())
    {
        y += 0.026f * H;
        Text(x, y, L"ROUTE", TextFloor(), Argb(kChrome, 1));
        y += 0.032f * H;
        for (const RouteRow& r : in.route)
        {
            TextFit(x, y, r.label, TextFloor(), w * 0.72f, Argb(kInk, 1));
            if (!r.distance.empty())
                Text(x + w, y, r.distance, TextFloor(), Argb(kChrome, 1), Right);
            y += 0.036f * H;
        }
        y -= 0.018f * H;
    }
    return y;
}

// The selection's card: the accent edge facing the reading start (R12), the name, the faction and distance; the y under it.
static float RightWords(const SceneIn& in, const Rect& p, float H)
{
    if (!in.card || !in.selRead)
        return p.y0;
    const float x = p.x0 + 0.030f * H, w = p.W() - 0.048f * H;
    hud2kit::Rect(p.x0, p.y0 + 0.012f * H, std::max(2.0f, 0.004f * H), 0.106f * H, Argb(in.selEdge, 1));
    TextFit(x, p.y0 + 0.040f * H, in.selName, 0.040f * H, w, Argb(kInk, 1));
    if (in.selHasId)
        TextFit(x, p.y0 + 0.086f * H, in.selLine, TextFloor(), w, Argb(kChrome, 1));
    return p.y0 + 0.130f * H;
}

// Nothing frames the map (docs\MAP_PLAN.md): the system's name and one row of chips along the top, how the map moves as one dim line above the
// strip, and cards that exist only while they have something to say.
void Furniture(const SceneIn& in, SceneState& st, SceneOut& out)
{
    out.keepOut.clear(), out.keep.clear(), out.chips.clear();
    const float W = in.W, H = in.H, side = in.side, right = W - side, gap = kChipGap * H, pad2 = kPanelPad * H;
    const float top = in.top, chipH = kChipH * H, size = in.size;
    const bool pad = in.pad;
    auto keepOut = [&](const Rect& r) { out.keepOut.push_back(r); };
    auto keep = [&](const Rect& r) { out.keep.push_back(r), out.keepOut.push_back(r); };
    auto chip = [&](int id, const Rect& r, const wchar_t* word, bool enabled, bool current, bool stepper)
    {
        const int slot = enabled && in.hot ? in.hot(in.hotCtx, r, id) : -1;
        skinchip::Look look = !enabled && !current ? skinchip::Look::Disabled : current ? skinchip::Look::Current : skinchip::Look::Plain;
        if (slot >= 0 && slot == in.hover)
            look = skinchip::Look::Hover;
        if (in.focus == id)
            look = skinchip::Look::Focus;
        skinchip::Chip(r, word, size, look);
        out.chips.push_back({id, r, enabled, stepper});
    };
    // the title: the game's own word for the system on show, where every other tab has its title (issue 74: the solver's margin, which gives way to the
    // gutter below about 16:9, is the cards')
    if (!in.system.empty())
    {
        const float h = 0.044f * H; // (the pages' title size, page_kit.h Title)
        RecordTag("title.name"); // (the layout sweep's owners: hud2_sweep.h, a tag's first word)
        Text(in.titleLeft, in.titleY, in.system, h, Argb(kInk, 1));
        keepOut({in.titleLeft, in.titleY - h * 0.6f, in.titleLeft + TextWidth(in.system, h), in.titleY + h * 0.6f});
    }
    // what draws after the map in the pass, at its places of the last frame (issue 72: names stood on the tabs, Trenton Outpost under A SELECT)
    for (const Rect& r : in.after)
        keepOut(r);
    // the mouse's way into the layers' card, where the pad has D-pad right
    if (!pad)
    {
        const float w = TextWidth(L"LAYERS", size) + 2 * pad2;
        RecordTag("layerschip.chip");
        chip(in.openLayersId, {right - w, top, right, top + chipH}, L"LAYERS", true, in.layersOpen, false);
        keepOut({right - w, top, right, top + chipH});
    }
    // the left card: what the mission asks and the route
    const bool info = !in.objective.empty() || !in.route.empty();
    const int nm = static_cast<int>(in.mission.size());
    const float cardTop = top + chipH + 2 * gap + 0.012f * H;
    if (info || nm)
    {
        if (st.panelH[0] <= 0)
            st.panelH[0] = 0.15f * H;
        const Rect p = {side, cardTop, side + in.panel, cardTop + st.panelH[0]};
        RecordTag("left.card");
        Plate(p.x0, p.y0, p.x1, p.y1, 0.012f * H, kTL | kBR, 0.92f, kChrome, 0.69f);
        float y = info ? LeftWords(in, p, H) : p.y0 + pad2 - gap;
        for (const ChipIn& m : in.mission)
        {
            Rect c[1];
            y = Grid(p, H, y + gap, 1, 1, c);
            chip(m.id, c[0], m.word, m.enabled, false, false);
        }
        Ease(st.panelH[0], y + pad2 - p.y0, in.dt);
        keep(p);
    }
    else
        st.panelH[0] = 0;
    // the right card: the selection, and on the mouse what it offers (the pad's are its prompts)
    const int nSel = static_cast<int>(std::min<size_t>(in.select.size(), 8));
    if (in.card || nSel)
    {
        if (st.panelH[1] <= 0)
            st.panelH[1] = 0.15f * H;
        const float w = in.panel;
        Rect p = {right - w, cardTop, right, cardTop + st.panelH[1]};
        // on the mouse the card opens where the click was, as the game's popup did: what it offers stands a short move away
        if (!pad)
        {
            const float mx = in.mouseX, my = in.mouseY;
            const bool inside = mx >= st.cardAt[0] - 1 && mx <= st.cardAt[0] + w + 1 && my >= st.cardAt[1] - 1 && my <= st.cardAt[1] + st.panelH[1] + 1;
            if (!st.cardUp || (in.clicked && !st.clickWas && !inside))
            {
                const float gapX = 0.03f * H;
                st.cardAt[0] = mx + gapX + w <= right ? mx + gapX : std::max(side, mx - gapX - w);
                st.cardAt[1] = my;
            }
            st.clickWas = in.clicked;
            const float at = std::max(cardTop, std::min(st.cardAt[1] - 0.02f * H, in.laneTopH * H - 0.08f * H - st.panelH[1]));
            p = {st.cardAt[0], at, st.cardAt[0] + w, at + st.panelH[1]};
        }
        st.cardUp = true;
        RecordTag("sel.card");
        Plate(p.x0, p.y0, p.x1, p.y1, 0.012f * H, kTL | kBR, 0.92f, kChrome, 0.69f);
        float y = RightWords(in, p, H);
        y = y > p.y0 ? y : p.y0 + pad2 - gap;
        if (nSel)
        {
            Rect c[8];
            y = Grid(p, H, y + gap, nSel, 2, c);
            for (int i = 0; i < nSel; ++i)
                chip(in.select[i].id, c[i], in.select[i].word, in.select[i].enabled, false, false);
        }
        Ease(st.panelH[1], y + pad2 - p.y0, in.dt);
        keep(p);
    }
    else
        st.panelH[1] = 0, st.cardUp = false;
    // the layers' card, under the selection's: it comes when asked for (the pad's D-pad right, the mouse's LAYERS) and goes with the asking. Its chips
    // always answer the pad's walk
    {
        const bool open = pad ? in.focus >= 0 : in.layersOpen;
        const float w = in.panel, head = kSectionH * H, y0 = cardTop + (pad && (in.card || nSel) ? st.panelH[1] + gap : 0);
        const Rect p = {right - w, y0, right, y0 + std::max(st.panelH[2], 0.1f * H)};
        RecordTag("layers.card");
        if (open)
            Plate(p.x0, p.y0, p.x1, p.y1, 0.012f * H, kTL | kBR, 0.92f, kChrome, 0.69f);
        auto place = [&](const ChipIn& c, const Rect& r)
        {
            if (open)
                chip(c.id, r, c.word, c.enabled, c.current, false);
            else
                out.chips.push_back({c.id, r, c.enabled, false});
        };
        float y = p.y0 + pad2;
        if (open)
            skinchip::Section(p.x0 + pad2, y + head / 2, L"VIEW");
        y += head;
        Rect c[12];
        y = Grid(p, H, y, 2, 2, c);
        for (int i = 0; i < 2; ++i)
            place(in.views[i], c[i]);
        y += gap;
        if (open)
            skinchip::Section(p.x0 + pad2, y + head / 2, L"LAYERS");
        y += head;
        const int nt = static_cast<int>(std::min<size_t>(in.layers.size(), 12));
        const bool odd = nt % 2 != 0;
        float bottom = Grid(p, H, y, nt - (odd ? 1 : 0), 2, c);
        if (odd)
        {
            Rect last[1];
            bottom = Grid(p, H, nt > 1 ? bottom + gap : y, 1, 1, last);
            c[nt - 1] = last[0];
        }
        for (int i = 0; i < nt; ++i)
            place(in.layers[i], c[i]);
        Ease(st.panelH[2], bottom + pad2 - p.y0, in.dt);
        if (open)
            keep(p);
    }
    // the bottom's left half, the mirror of the prompts: how to move about the map, in two lines; what does nothing now dims, and a line that does not
    // fit loses its last words first
    RecordTag("foot.line");
    if (in.laneTaken && pad)
        ; // (the open chat line's on-screen keyboard has the pad, controller padmenus.cpp: no press of these does anything now, so they close up)
    else if (pad)
    {
        // (only what a press does right now, the rest closes up: with the layers' card or the list open the D-pad is theirs, the list's A too, so the
        // cursor has no use; zoom and pan go on: the maintainer, 7 Nov 2026)
        const int v = in.view;
        const bool system = v != 0, zoomed = system && in.zoomed, inSpace = in.inSpace, map = !in.listOpen, free = map && in.focus < 0;
        struct Row
        {
            glyphs::Id a, b;
            const wchar_t* word;
            bool lit;
        };
        // (a stick and its click share a glyph, so the words tell them apart, MOVE and CLICK, each stick's two side by side: the maintainer, 7 Nov 2026)
        const Row upper[5] = {{glyphs::LS, glyphs::COUNT, L"MOVE CURSOR", map},
                              {glyphs::L3, glyphs::COUNT, L"CLICK FIND ME", system && inSpace},
                              {glyphs::RS, glyphs::COUNT, L"MOVE MAP", zoomed},
                              {glyphs::R3, glyphs::COUNT, system ? L"CLICK SIRIUS MAP" : L"CLICK BACK TO SYSTEM", true},
                              {glyphs::DU, glyphs::DD, inSpace ? L"NEXT DESTINATION" : L"NEXT OBJECT", system && free}};
        const Row lower[3] = {{glyphs::LT, glyphs::RT, h2::ButtonWord(system ? h2::kBnNavZoom : h2::kBnNavOpenSystem), true},
                              {glyphs::DL, glyphs::COUNT, L"DESTINATIONS", inSpace && free},
                              {glyphs::DR, glyphs::COUNT, L"LAYERS", free}};
        const GlyphStyle& style = in.glyphs;
        const float gh = in.signH > 0 ? in.signH : signsize::Of(1) * H / 1080, limit = W * 0.408f; // (the lower line shares the lane with the prompts; the upper has the screen's width)
        float upperEnd = side;
        auto line = [&](const Row* rows, int count, float y, float room)
        {
            float hx = side;
            for (int i = 0; i < count; ++i)
            {
                const Row& r = rows[i];
                if (!r.lit)
                    continue;
                const float a = 0.95f, wa = GlyphWidth(style, r.a, gh), wb = r.b != glyphs::COUNT ? GlyphWidth(style, r.b, gh) + 0.006f * H : 0;
                const float tw = TextWidth(r.word, TextFloor());
                if (hx + wa + wb + 0.010f * H + tw > room)
                    break;
                Glyph(style, r.a, hx + wa / 2, y, gh, Argb(kChrome, a));
                hx += wa + 0.006f * H;
                if (wb > 0)
                    Glyph(style, r.b, hx + (wb - 0.006f * H) / 2, y, gh, Argb(kChrome, a)), hx += wb;
                Text(hx + 0.004f * H, y, r.word, TextFloor(), Argb(kInk, a));
                hx += 0.004f * H + tw + 0.020f * H;
            }
            upperEnd = std::max(upperEnd, hx);
        };
        const float laneMid = (in.laneTopH + in.laneBottomH) / 2 * H;
        line(upper, 5, laneMid - 0.042f * H, right);
        // (the prompts' second row, when they need one, stands beside what this line leaves)
        keep({side, in.laneTopH * H - 0.06f * H, upperEnd, in.laneTopH * H - 0.001f * H});
        line(lower, 3, laneMid, limit);
        // (this holds the lane's left, as the tabs did: the prompts stand at the right edge as its mirror, promptbar.cpp CentreLane)
        keep({side, in.laneTopH * H, limit, in.laneBottomH * H});
    }
    else
    {
        // the mouse's line: what the buttons do, and the same dim rule (HUD 2 is the mouse's too, the maintainer, 7 Nov 2026). What a selection offers stands
        // on its card
        const bool system = in.view != 0, zoomed = system && in.zoomed;
        const struct
        {
            const wchar_t *key, *word;
            bool lit;
        } rows[5] = {{L"LEFT CLICK", system ? L"SELECT" : L"SELECT SYSTEM", true},
                     {L"RIGHT CLICK", L"WAYPOINT", system},
                     {L"WHEEL", L"ZOOM", system},
                     {L"HOLD AND DRAG", L"MOVE MAP", zoomed},
                     {L"HOVER", L"NAME", true}};
        const float s = TextFloor();
        float y = (in.laneTopH + in.laneBottomH) / 2 * H, end = side;
        for (const auto& r : rows)
            if (r.lit)
                end += TextWidth(r.key, s) + 0.010f * H + TextWidth(r.word, s) + 0.030f * H;
        // the open chat line shares the lane (core\game\promptfit.h Share): the line at the right end, this line where it stands or, without
        // the room, a row up where the map's furniture leaves it free (the pad's upper line's band)
        if (in.share)
        {
            const float laneTop = in.laneTopH * H, rowY0 = in.shareLineTop - 0.008f * H - (in.laneBottomH - in.laneTopH) * H;
            float floor = 0;
            for (const Rect& k : out.keepOut)
                if (k.x1 > side && k.x0 < end && k.y0 < laneTop)
                    floor = std::max(floor, k.y1);
            promptfit::ShareIn si;
            si.left = side, si.right = in.shareRight, si.spread = si.packed = end - 0.030f * H, si.need = in.shareNeed, si.needMin = in.shareNeedMin;
            si.needLeast = in.shareNeedLeast, si.gap = 0.02f * H, si.secondRow = rowY0 >= floor + 0.008f * H;
            const promptfit::ShareOut so = promptfit::Share(si);
            out.lineSet = true, out.lineX0 = so.lineX0, out.lineWords = so.words, out.lineLeast = so.least, out.lineStep = so.step;
            if (so.lift)
                y += rowY0 - laneTop;
        }
        float hx = side;
        for (const auto& r : rows)
        {
            if (!r.lit)
                continue;
            const float a = 0.95f;
            Text(hx, y, r.key, s, Argb(kChrome, a));
            hx += TextWidth(r.key, s) + 0.010f * H;
            Text(hx, y, r.word, s, Argb(kInk, a));
            hx += TextWidth(r.word, s) + 0.030f * H;
        }
        const float half = (in.laneBottomH - in.laneTopH) * H / 2;
        keepOut({side, y - half, hx, y + half});
    }
    RecordTag(nullptr); // (what draws next is not the map's furniture)
}

// The legend (the maintainer's v2B): what the colour, the size and the alternation say. Its box is the column's width, grown rightwards just enough to show
// each line whole (the first rule was cut at 4K: GitHub 94); where it cannot grow (the screen's margin, a keep-out in the way) the rules and the title
// wrap onto a second line (the kit's FitLines) instead of being cut. The words are the game's own, US spelling (the maintainer: GitHub 94).
void Legend(const LegendIn& in)
{
    static const wchar_t* const title = L"POLITICAL MAP";
    static const wchar_t* const names[3] = {L"FRIENDLY SPACE", L"NEUTRAL SPACE", L"HOSTILE SPACE"};
    static const wchar_t* const rules[3] = {L"COLOR = YOUR REPUTATION WITH THE STRONGEST FACTION", L"BIGGER, BRIGHTER = MORE SHIPS", L"ALTERNATING = MIXED FACTIONS"};
    const Rect& legend = in.column;
    const float H = in.H, size = TextFloor(), line = size * 1.25f, pad = 0.012f * H, swatch = size * 1.8f;
    float want = TextWidth(title, size);
    for (int r = 0; r < 3; ++r)
        want = std::max({want, swatch + TextWidth(names[r], size), TextWidth(rules[r], size)});
    want += 2 * pad + 1; // (a pixel's slack against rounding)
    // the lines of the title and the rules at a box width (up to two each), and the box's height for them
    std::wstring wrapped[4][2];
    int count[4] = {};
    const auto heightAt = [&](float boxW)
    {
        int rows = 3; // the three names
        for (int k = 0; k < 4; ++k)
        {
            float z = size;
            count[k] = FitLines(k ? rules[k - 1] : title, size, boxW - 2 * pad, 0, wrapped[k], 2, z);
            rows += count[k];
        }
        return pad * 2 + line * rows;
    };
    const float grownW = std::max(legend.W(), std::min(want, in.edge - legend.x0));
    const Rect box = navlayout::GrowOrWrap(legend, want, in.edge, heightAt(grownW), heightAt(legend.W()), 0.018f * H, in.keep, in.nKeep); // (gives way to the open LAYERS card: GitHub 94)
    const float x = box.x0, y = box.y0, w = box.W(), h = box.H();
    if (w > 0.15f * H && box.y1 <= legend.y1)
    {
        heightAt(w); // (the chosen width's lines)
        RecordTag("legend.box");
        hud2kit::Rect(x, y, w, h, Argb(0x0A1424, 0.82f));
        const float outline[8] = {x, y, x + w, y, x + w, y + h, x, y + h};
        Outline(outline, 4, std::max(1.0f, 0.0012f * H), Argb(kChrome, 0.6f));
        float ty = y + pad + size;
        for (int i = 0; i < count[0]; ++i, ty += line)
            TextFit(x + pad, ty, wrapped[0][i], size, w - 2 * pad, Argb(kChrome, 1));
        for (int r = 0; r < 3; ++r, ty += line)
        {
            hud2kit::Rect(x + pad, ty - size * 0.75f, size * 1.3f, size * 0.7f, Argb(in.colour[r] & 0xFFFFFFu, 1));
            TextFit(x + pad + swatch, ty, names[r], size, w - 2 * pad - swatch, Argb(kInk, 1));
        }
        for (int k = 1; k < 4; ++k)
            for (int i = 0; i < count[k]; ++i, ty += line)
                TextFit(x + pad, ty, wrapped[k][i], size, w - 2 * pad, Argb(kChrome, 0.9f));
        RecordTag(nullptr);
    }
}

void Paused(const PausedIn& in)
{
    // (never a hidden state: the word stands where the eye looks for the time; the map's mouse form: left of LAYERS, the maintainer's option A, GitHub 94)
    RecordTag("paused.word");
    if (in.mapMouse && in.chip)
        Text(in.chipLeft - in.gap, in.titleY, L"PAUSED", 0.030f * in.H, Argb(kDim, 1), Right);
    else
        Text(in.right, in.titleY + (in.mapMouse ? 0.06f * in.H : 0), L"PAUSED", 0.030f * in.H, Argb(kDim, 1), Right);
    RecordTag(nullptr);
}
} // namespace navscene
