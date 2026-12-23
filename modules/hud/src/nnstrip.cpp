// The strip of words: nnstrip.h. Its place: navmap_layout.h; its tabs: core\game\nntabs.h.
#include "nnstrip.h"

#include "game/hudsize.h"
#include "flexe.h"
#include "game/baseinfo.h"
#include "game/deckmode.h"
#include "game/nntabs.h"
#include "game/nnwin.h"
#include "game/room.h"
#include "game/screens/modwindows.h"
#include "game/screens/mpchat_screen.h"
#include "game/textfit.h"
#include "h2/h2_buttonnames.h" // the tabs' names
#include "binds_screen.h"
#include "h2_ask.h"  // Holds
#include "h2_dock.h" // Shown
#include "h2_menus.h" // Stands
#include "nnstrip_view.h"
#include "pages/page_scene.h"
#include "pages/page_record.h"
#include "skinchip.h"
#include "str.h"
#include "ui/ease.h"
#include "ui/glyphs.h"
#include "ui/hud2_kit.h"
#include "ui/ui.h"
#include "ui/views.h"
#include "ui/winplates.h"

#include <sstream>
#include <vector>

namespace nnstrip
{
using namespace hud2kit;
static_assert(nntabs::kAllTabs == h2::kNnTabNames, "a name for every Neural Net tab (h2\\h2_buttonnames.h NnTabWord)");

static bool g_pad = false, g_standing = false, g_stood = false; // (g_stood: it stood in the last pass)
static navlayout::Rect g_box, g_outer, g_close; // (g_outer: with the View badge beside it, docked on the pad; g_close: the mouse's CLOSE, else empty)
static int g_tab = -1;
static float g_in = 0, g_dt = 0; // the slide in: 0 at the top left, 1 in place
static bool g_roomUp = false;    // the room's words stand this frame
// The room stands this frame, its words or, where they do not fit (multiplayer's seven NeuroNet words at 4:3 and 5:4 until audit 251_; a room with more words
// than the bar holds), the game's own icons: the click
// box is the room's, and the pages' chips ride on it (was the words' alone: a page over a room whose words did not fit had no mouse clicks)
static bool g_roomStands = false;
// How the room's words last fitted, for `nnstrip rooms`: 0 not (the old look), 1 at their size and gap, 2 at the floor with the space narrowed on, 3 that with the pad's LB / RB under the bar, 4 and View under the NeuroNet's plate; the gap
// between the words in pixels
static int g_fitStep = 0;
static float g_fitGap = 0;
static float g_left = 0, g_foot = 0, g_leftNext = 0, g_footNext = 0, g_read = 1;
constexpr float kSlideIn = 0.30f;

// The scrim of the five windows (R8, 6.9): the full map's, set by the maintainer's frames.
constexpr float kScrim = 0.78f;

// What the hover help asks (WordAt): each word's click box with the game control it stands for, and the plates under them. Drawn into `next` this pass,
// read from `last` - the pass before, since the help is decided before the game's UI pass and the words draw after it.
struct Spot
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    u32 ctl = 0;
    std::wstring word; // empty: a plate
};
static std::vector<Spot> g_spotsLast, g_spotsNext;
static void Note(float x0, float y0, float x1, float y1, u32 ctl = 0, const std::wstring& word = std::wstring())
{
    Spot s;
    s.x0 = x0, s.y0 = y0, s.x1 = x1, s.y1 = y1, s.ctl = ctl, s.word = word;
    g_spotsNext.push_back(s);
}

// A dealer shares the inventory's command and a room's window can hold the manager too: those screens have their own frame.
static bool OwnFrameShown()
{
    using namespace winplates;
    for (const Win& w : g_wins)
        if ((w.fam == kFamDealer || w.fam == kFamShipDealer || w.fam == kFamJobBoard || w.fam == kFamOffer || w.fam == FamilyIndex("news") ||
             w.fam == FamilyIndex("repair")) &&
            Shown(w.root))
            return true;
    return false;
}

// The log after a death or a failed mission (single player): no tab leads anywhere from it, its page is nnpage's (issue 50). Looked up once a frame in Update: Wanted runs
// several times a frame, and a lookup by name walks the UI tree - in every call it made the NeuroNet pages' pad sluggish (issue 68).
static bool g_death = false;

bool Wanted()
{
    return winplates::g_on && !winplates::g_scene && !winplates::g_modalOpen && !views::PanelOwnsHotspots() && nnwin::OpenTab() >= 0 && !OwnFrameShown() && !g_death;
}

void Update(float dt, bool pad)
{
    g_pad = pad;
    g_dt = dt;
    g_death = winplates::g_on && nnwin::OpenTab() >= 0 && !nnwin::Multiplayer() && uiclick::FindVisible("LoadAutosaveButton");
    g_read += dt; // (the held press is sent by core's frame, nnwin::Frame)
    skinchip::Frame(g_standing || g_roomStands || h2dock::Shown() || h2dock::Slides() || h2ask::Holds() || h2menus::Stands() || h2binds::IsOpen());
}

void BeginPass()
{
    g_stood = g_standing;
    g_standing = g_roomUp = g_roomStands = false;
    g_left = g_leftNext, g_foot = g_footNext, g_leftNext = g_footNext = 0;
    g_spotsLast.swap(g_spotsNext), g_spotsNext.clear();
    skinchip::HotBegin();
}

float ScrimAlpha() { return Wanted() ? kScrim : 0; }

// A tab word's press: CHAT and GROUP through their actions (core\game\screens\mpchat_*: the rules, then the box's command), the others the
// box's command itself. From the strip only the open window's switch; from the room's words the button's own command with none open.
// False: refused, or from the strip with no window open (`why` says which).
static bool GoTab(int tab, bool fromRoom, const char** why)
{
    *why = "";
    const int cmd = nntabs::kTabs[tab].cmd;
    if (const int action = mpchatrules::ActionOfCommand(cmd))
        return mpchat::PressTab(action, fromRoom ? mpchatrules::kFromRoom : mpchatrules::kFromStrip, why);
    if (nnwin::Go(cmd))
        return true;
    if (!fromRoom)
    {
        *why = "no window open";
        return false;
    }
    nnwin::Press(cmd);
    return true;
}
static void Press(int tab)
{
    const char* why = "";
    GoTab(tab, false, &why);
}
static void CloseChip(int) { nnwin::Close(); }
// The strip's click box (nnstrip_view.h HotFn): a word's press, or the mouse's CLOSE.
static int HotOf(void*, const navlayout::Rect& r, int tab) { return tab >= 0 ? skinchip::Hot(r, Press, tab) : skinchip::Hot(r, CloseChip, 0); }

// What the strip draws from this frame (its drawing: nnstrip_view.cpp DrawStrip), at the slide `slide`: read, nothing written.
static StripScene SceneNow(float slide)
{
    const float W = winplates::g_W, H = winplates::g_H;
    const bool mp = nnwin::Multiplayer();
    StripScene s;
    s.W = W, s.H = H, s.side = deckmode::SideW(), s.laneTop = deckmode::EdgeH(), s.laneBottom = deckmode::EdgeH() + (deckmode::LaneBottomH() - deckmode::LaneTopH());
    s.floorH = textfit::g_floorH, s.tabs = nntabs::Count(mp), s.pad = g_pad;
    s.bumperW = g_pad ? GlyphWidth(glyphs::LB, hudsize::SignH(H)) : 0;
    s.closeTop = deckmode::LaneTopH() * H, s.closeBottom = deckmode::LaneBottomH() * H;
    s.slide = slide, s.tab = nntabs::IndexOf(nnwin::Held() ? nnwin::Held() : nnwin::OpenCommand(), mp);
    s.hover = skinchip::Hovered(), s.docked = g_pad && baseinfo::Docked();
    s.hotOn = true;
    return s;
}
bool Draw()
{
    using namespace navlayout;
    if (!Wanted())
    {
        g_in = 0;
        return false;
    }
    g_in = std::min(1.0f, g_in + g_dt / kSlideIn);
    const StripScene s = SceneNow(g_in);
    g_tab = s.tab;
    StripDrawn d;
    pagerec::Stands(kSceneId, pagerec::Rank::Named); // (a take that names the strip: page_record.h)
    if (pagerec::On() && pagerec::Wants(kSceneId)) // (a take that names the strip only)
    {
        // the scene recorder (nnstrip_view.h): the same strip, its click box's answers kept; drawn exactly as below
        StripScene rec = s;
        Tape tape;
        tape.hot = HotOf, tape.answers = &rec.hot;
        page::ViewIn vin = {};
        vin.W = s.W, vin.H = s.H;
        page::PageState pst = {};
        pagerec::Before(kSceneId, vin, &rec, pst);
        DrawStrip(s, Tape::Hot, &tape, d);
        pagerec::Amend(&rec);
        page::ViewOut vo;
        ToViewOut(d, vo);
        pagerec::After(vo);
    }
    else
        DrawStrip(s, HotOf, nullptr, d);
    g_box = d.box, g_outer = d.outer, g_close = d.close;
    for (int i = 0; i < d.tabs; ++i)
        Note(d.word[i].x0, d.word[i].y0, d.word[i].x1, d.word[i].y1, nnwin::BoxButton(nntabs::kTabs[i].cmd), h2::NnTabWord(i));
    Note(d.box.x0, d.box.y0, d.box.x1, d.box.y1);
    if (!g_pad)
    {
        winplates::g_keep.push_back({d.close.x0, d.close.y0, d.close.x1, d.close.y1});
        Note(d.close.x0, d.close.y0, d.close.x1, d.close.y1);
    }
    winplates::g_keep.push_back({d.box.x0, d.box.y0, d.box.x1, d.box.y1});
    g_standing = true;
    return true;
}

// ---- the room's words
struct RoomWord
{
    std::wstring word;
    std::string label;
    float x = 0; // the game's button's centre: the words stand in the buttons' order
    u32 ctl = 0; // that button (a tab: the box's button of its command), whose help the word shows
    u32 type = 0; // room::Hotspot::type
};
static std::vector<RoomWord> g_rooms, g_acts;
static std::vector<std::pair<std::string, std::wstring>> g_said; // a label's word, read once
static std::string g_here;

// A room's word is its hotspot's label ("ShipDealer": SHIP DEALER; the game's hint names the room's character more than the room), an action's the game's own hint, else the label
static const std::wstring& Said(const room::Hotspot& h, bool action)
{
    for (const auto& s : g_said)
        if (s.first == h.label)
            return s.second;
    std::wstring w = action ? baseinfo::HintText(h.ctl) : L"";
    if (w.empty())
    {
        std::string s = h.label;
        for (const char* cut : {"IDS_HOTSPOT_", "IDS_NN_"})
            if (s.rfind(cut, 0) == 0)
                s = s.substr(strlen(cut));
        for (size_t i = 0; i < s.size(); ++i)
        {
            if (s[i] == '_' || (i && isupper(static_cast<unsigned char>(s[i])) && islower(static_cast<unsigned char>(s[i - 1]))))
                w += L' ';
            if (s[i] != '_')
                w += static_cast<wchar_t>(static_cast<unsigned char>(s[i]));
        }
    }
    g_said.push_back({h.label, str::Upper(w)});
    return g_said.back().second;
}

// At most 10 Hz, from the game's list as it stands now (the buttons are made anew per room).
static void ReadRoom()
{
    g_read = 0;
    g_rooms.clear(), g_acts.clear();
    g_here = winplates::CurrentRoomKey();
    for (const room::Hotspot& h : room::Hotspots())
    {
        winplates::Box b;
        if (!h.ctl || !winplates::FullyShown(h.ctl) || !winplates::RectOf(h.ctl, b) || !b.box)
            continue;
        const bool action = h.control.rfind("ButtonControl", 0) != 0;
        RoomWord r;
        r.word = Said(h, action), r.label = h.label, r.x = b.cx, r.ctl = h.ctl, r.type = h.type;
        (action ? g_acts : g_rooms).push_back(r);
    }
    auto byX = [](const RoomWord& a, const RoomWord& b) { return a.x < b.x; };
    std::sort(g_rooms.begin(), g_rooms.end(), byX);
    std::sort(g_acts.begin(), g_acts.end(), byX);
}

static float RowWidth(const std::vector<RoomWord>& v, float size, float gap)
{
    float w = gap * (static_cast<float>(v.size()) - 1);
    for (const RoomWord& r : v)
        w += TextWidth(r.word, size);
    return w;
}

static void Pick(const std::vector<RoomWord>& v, int i)
{
    std::string what;
    if (i >= 0 && i < static_cast<int>(v.size()))
        room::Goto(v[i].label, &what); // (busy: the game would have swallowed the click too)
}
static void RoomClick(int i) { Pick(g_rooms, i); }
static void ActClick(int i) { Pick(g_acts, i); }
static void TabClick(int i)
{
    const char* why = "";
    GoTab(i, true, &why);
}

// A row of words over [x0, x1] x [y0, y1]: the air shared out, each word's click reaching half way to the next and the row's whole height.
static void Row(const std::vector<RoomWord>& v, float x0, float x1, float y0, float y1, float size, skinchip::Action act, bool here)
{
    const float air = (x1 - x0 - RowWidth(v, size, 0)) / static_cast<float>(v.size());
    const float cy = (std::max(y0, 0.0f) + y1) / 2, h = size * 1.7f;
    const int hover = skinchip::Hovered();
    float x = x0;
    for (size_t i = 0; i < v.size(); ++i)
    {
        const float w = TextWidth(v[i].word, size);
        const int slot = skinchip::Hot({x, std::max(y0, 0.0f), x + w + air, y1}, act, static_cast<int>(i));
        skinchip::Tab({x + air / 2, cy - h / 2, x + air / 2 + w, cy + h / 2}, v[i].word, size, here && !_stricmp(v[i].label.c_str(), g_here.c_str()), slot >= 0 && slot == hover);
        Note(x, std::max(y0, 0.0f), x + w + air, y1, v[i].ctl, v[i].word);
        x += w + air;
    }
}

// How the room's words fit this frame (FitWords): their size, the two plates' widths, the space at the rows' ends, the badges' room in the plates and
// whether they stand under them instead; the step and the gap for `nnstrip rooms`
struct Fit
{
    float size = 0, barW = 0, nnW = 0, rowPad = 0, side = 0, viewW = 0, gap = 0;
    bool bumpersOut = false, viewOut = false;
    int step = 0;
};

// The NeuroNet's tab words on the room's bar, when its box stands
static std::vector<RoomWord> TabWords(bool nn)
{
    std::vector<RoomWord> tabs;
    for (int i = 0; nn && i < nntabs::Count(nnwin::Multiplayer()); ++i)
    {
        RoomWord r;
        r.word = h2::NnTabWord(i), r.ctl = nnwin::BoxButton(nntabs::kTabs[i].cmd);
        tabs.push_back(r);
    }
    return tabs;
}

void Words(std::vector<Word>& out)
{
    out.clear();
    ReadRoom();
    for (const RoomWord& r : g_rooms)
        out.push_back({r.word, r.label, 0, !_stricmp(r.label.c_str(), g_here.c_str()), -1, r.ctl});
    for (const RoomWord& r : g_acts) // (the room's actions - the job board, the news, repair -: pressed as their own words are, room::Goto)
        out.push_back({r.word, r.label, 2, false, -1, r.ctl, r.type});
    // (the Neural Net's window open lit as the room the player stands in: one rule for both bars - the maintainer, 19 Dec 2026, OW 2242:
    // "Visual consistency is key")
    const std::vector<RoomWord> tabs = TabWords(true);
    const int open = nnwin::OpenTab();
    for (size_t i = 0; i < tabs.size(); ++i)
        if (tabs[i].ctl)
            out.push_back({tabs[i].word, "", 1, open == static_cast<int>(i), static_cast<int>(i), tabs[i].ctl});
}
bool PressWord(const Word& w)
{
    std::string what;
    const char* why = "";
    return w.tab >= 0 ? GoTab(w.tab, true, &why) : room::Goto(w.label, &what);
}

// The fit of the words read last (ReadRoom) on the docked geometry `d`. False: they do not fit, the old look stands.
static bool FitWords(const winplates::DockedGeo& d, const std::vector<RoomWord>& tabs, Fit& f)
{
    using namespace navlayout;
    f = Fit();
    const float W = winplates::g_W, H = winplates::g_H, pad = kStripPad * H, glyphH = hudsize::SignH(H);
    float& side = f.side;
    side = g_pad ? GlyphWidth(glyphs::LB, glyphH) + pad : 0;
    // View opens the NeuroNet docked (padbases DockedView): its badge on the NeuroNet's own words, as LB / RB on the rooms' (the maintainer's yes to Shockwave,
    // 7 Nov 2026; the lanes are full, so not a pill)
    float& viewW = f.viewW;
    viewW = g_pad && d.nn ? GlyphWidth(glyphs::VIEW, glyphH) + pad : 0; // (at a dealer too, where the bumpers are the page's and LB / RB go)
    bool &bumpersOut = f.bumpersOut, &viewOut = f.viewOut; // the badges stand under their plates instead (fit steps 3 and 4 below)
    // the plates cover the game's icons and their old glass; the largest words that leave the strip its room and the NeuroNet's plate clear; else the old look stands
    const float cx = (d.bx0 + d.bx1) / 2, nativeW = d.bx1 - d.bx0 + 2 * 0.029f * H, nnRight = d.nx1 + 0.020f * H, nnNative = d.nx1 - d.nx0 + 0.046f * H;
    const float least = W * deckmode::SideW() + 0.30f * H, floorPx = textfit::g_floorH * H;
    float &size = f.size, &barW = f.barW, &nnW = f.nnW, &rowPad = f.rowPad; // (rowPad: the rows' space at their plates' ends)
    size = kWordH * H, rowPad = pad;
    auto fitsAt = [&](float s, float gap, float ends, float clear)
    {
        barW = std::max(RowWidth(g_rooms, s, gap) + 2 * (ends + side), nativeW);
        nnW = d.nn ? std::max(RowWidth(tabs, s, gap) + 2 * ends + viewW, nnNative) : 0;
        return cx - barW / 2 >= least && (!d.nn || cx + barW / 2 + clear <= nnRight - nnW);
    };
    for (bool fits = false; !fits; size -= 0.001f * H)
    {
        const float s = std::max(size, floorPx);
        for (float gap : {kWordGap * H, kWordGapMin * H})
            if (fitsAt(s, gap, pad, 0.012f * H))
            {
                fits = true, f.step = 1, f.gap = gap;
                break;
            }
        if (fits)
        {
            size = s + 0.001f * H;
            break;
        }
        if (size <= floorPx)
        {
            // Still too wide at the floor (multiplayer's seven NeuroNet words at 4:3 and 5:4, audit 251_): the space narrows on - between the words, at the
            // rows' ends and between the two plates, together - only as far as needed and none of it under a quarter of the text floor (the dealers' filter
            // tabs' bound, hud2_skin.md 6.9); the words stay whole at the floor.
            const float spaceLeast = floorPx / 4, kLeast = std::max(spaceLeast / (kWordGapMin * H), spaceLeast / pad);
            auto squeeze = [&](int step)
            {
                for (float k = 1; k > kLeast;)
                {
                    k = std::max(kLeast, k - 0.01f);
                    if (fitsAt(floorPx, k * kWordGapMin * H, k * pad, std::max(spaceLeast, k * 0.012f * H)))
                    {
                        f.step = step, f.gap = k * kWordGapMin * H, rowPad = k * pad;
                        return true;
                    }
                }
                return false;
            };
            fits = squeeze(2);
            // The pad form still too wide (its badges in the plates; multiplayer at 4:3 / 5:4): LB / RB leave the bar for under its ends, then the View badge
            // the NeuroNet's plate for under its right end, each at its own size (the driver for the maintainer, audit 248_ row 27). Only then the old look stands.
            if (!fits && side > 0)
                side = 0, bumpersOut = true, fits = squeeze(3);
            if (!fits && viewW > 0)
                viewW = 0, viewOut = true, fits = squeeze(4);
            if (!fits)
                return false;
            size = floorPx + 0.001f * H;
            break;
        }
    }
    size -= 0.001f * H;
    return true;
}

bool RoomWordsFit(const winplates::DockedGeo& d)
{
    if (!winplates::g_on || !d.live || winplates::g_modalOpen || winplates::g_scene)
        return false;
    ReadRoom();
    Fit f;
    return !g_rooms.empty() && FitWords(d, TabWords(d.nn), f);
}

bool WordControls(const winplates::DockedGeo& d, std::vector<u32>& out)
{
    out.clear();
    if (!RoomWordsFit(d))
        return false;
    for (const RoomWord& r : g_rooms)
        out.push_back(r.ctl);
    if (d.sub) // (DrawRoom's action row: d.sub with actions read)
        for (const RoomWord& r : g_acts)
            out.push_back(r.ctl);
    for (const RoomWord& r : TabWords(d.nn))
        if (r.ctl)
            out.push_back(r.ctl);
    return true;
}

// What is drawn next is plate `i` (0 the actions', 1 the rooms', 2 the tabs'), here: dimmed, eased, while a mod's window made of the game's controls lies
// under it (modwindows.h; the overlay's strip and card likewise: uistrip.cpp Draw)
static void PlateLight(int i, float x0, float y0, float x1, float y1)
{
    static float light[3] = {1, 1, 1};
    light[i] = uiease::Under(light[i], modwindows::Meets(x0, y0, x1, y1), g_dt);
    SetAlpha(light[i]);
}

// DrawRoom's words on the docked geometry `d`, the room read (ReadRoom) and standing
static void BuildRoom(const winplates::DockedGeo& d, const std::vector<RoomWord>& tabs)
{
    using namespace navlayout;
    const float H = winplates::g_H, pad = kStripPad * H, glyphH = hudsize::SignH(H);
    Fit f;
    const bool fits = FitWords(d, tabs, f);
    g_fitStep = f.step;
    if (!fits)
        return;
    g_fitGap = f.gap;
    const float size = f.size, barW = f.barW, nnW = f.nnW, rowPad = f.rowPad, side = f.side, viewW = f.viewW;
    const bool bumpersOut = f.bumpersOut, viewOut = f.viewOut;
    const float cx = (d.bx0 + d.bx1) / 2, nnRight = d.nx1 + 0.020f * H;
    // (one foot: the two rows of words on one line; never higher than a row of words takes: where the game's interface stands taller than the screen - vanilla 1.1
    // wider than 4:3, uiscale.h - its room bar is cut by the screen's top, and the words stood half above it)
    const float x0 = cx - barW / 2, x1 = cx + barW / 2, y0 = -0.02f * H, y1 = navlayout::StripFoot(d.by1 + 0.020f * H, d.nn ? d.ny1 + 0.023f * H : 0, size, pad);
    float foot = y1, left = x0, sx0 = 0, sx1 = 0; // (sx0 / sx1: the action plate's ends, when it stands)
    const bool acts = d.sub && !g_acts.empty();
    if (acts)
    {
        const float scx = (d.sx0 + d.sx1) / 2, sw = std::max(RowWidth(g_acts, size, kWordGap * H) + 2 * pad, d.sx1 - d.sx0 + 2 * 0.039f * H);
        sx0 = scx - sw / 2, sx1 = scx + sw / 2;
        // the character card keeps left of this plate too: where it stands left of the bar (a room's LAUNCH INTO SPACE at 4:3) the card's NEW YORK ran under it
        left = std::min(left, sx0);
        foot = std::max(d.sy1 + 0.012f * H, y1 + size * 1.7f);
        PlateLight(0, sx0, y1, sx1, foot);
        Plate(sx0, y1 - 0.01f * H, sx1, foot, 0.008f * H, kBL | kBR, 1.0f, kChrome, 0.45f);
        Row(g_acts, sx0 + pad, sx1 - pad, y1, foot, size, ActClick, false);
        winplates::g_keep.push_back({sx0, y1, sx1, foot});
        Note(sx0, y1, sx1, foot);
    }
    // the badges under their plates (fit steps 3 / 4): just under the plate's foot, inside its end; one that would meet the action plate stands beside it
    const float under = y1 + 0.006f * H, gapX = 0.010f * H;
    PlateLight(1, x0, 0, x1, y1);
    auto badge = [&](glyphs::Id id, float bx0)
    {
        const float bw = GlyphWidth(id, glyphH);
        Glyph(id, bx0 + bw / 2, under + glyphH / 2, glyphH, Argb(kInk, 1));
        winplates::g_keep.push_back({bx0, under, bx0 + bw, under + glyphH});
        left = std::min(left, bx0), foot = std::max(foot, under + glyphH);
    };
    if (bumpersOut && d.glyphs)
    {
        const float lbW = GlyphWidth(glyphs::LB, glyphH), rbW = GlyphWidth(glyphs::RB, glyphH);
        float lb0 = x0 + pad, rb0 = x1 - pad - rbW;
        if (acts && sx0 < lb0 + lbW + gapX && sx1 > lb0 - gapX)
            lb0 = sx0 - gapX - lbW;
        if (acts && sx0 < rb0 + rbW + gapX && sx1 > rb0 - gapX)
            rb0 = sx1 + gapX;
        badge(glyphs::LB, lb0);
        badge(glyphs::RB, rb0);
    }
    if (viewOut)
        badge(glyphs::VIEW, nnRight - pad - GlyphWidth(glyphs::VIEW, glyphH));
    Plate(x0, y0, x1, y1, 0.008f * H, kBL | kBR, 1.0f, kChrome, 0.45f);
    if (d.glyphs && !bumpersOut)
    {
        Glyph(glyphs::LB, x0 + pad + side / 2 - pad / 2, y1 / 2, glyphH, Argb(kInk, 1));
        Glyph(glyphs::RB, x1 - pad - side / 2 + pad / 2, y1 / 2, glyphH, Argb(kInk, 1));
    }
    Row(g_rooms, x0 + rowPad + side, x1 - rowPad - side, y0, y1, size, RoomClick, true);
    winplates::g_keep.push_back({x0, 0, x1, y1});
    Note(x0, 0, x1, y1);
    if (d.nn)
    {
        PlateLight(2, nnRight - nnW, 0, nnRight, y1);
        Plate(nnRight - nnW, y0, nnRight, y1, 0.008f * H, kBL, 1.0f, kChrome, 0.45f);
        if (viewW > 0)
            Glyph(glyphs::VIEW, nnRight - nnW + pad + (viewW - pad) / 2, y1 / 2, glyphH, Argb(kInk, 1));
        Row(tabs, nnRight - nnW + rowPad + viewW, nnRight - rowPad, y0, y1, size, TabClick, false);
        winplates::g_keep.push_back({nnRight - nnW, 0, nnRight, y1});
        Note(nnRight - nnW, 0, nnRight, y1);
    }
    SetAlpha(1);
    g_leftNext = left, g_footNext = foot, g_roomUp = true;
}

void DrawRoom()
{
    const winplates::DockedGeo& d = winplates::g_docked;
    if (!winplates::g_on || !d.live || winplates::g_modalOpen || winplates::g_scene)
        return;
    // every frame: at 10 Hz a room change kept the room before's words on the new bar for up to 6 frames (the maintainer: "frame-perfect", 7 Nov 2026); a few
    // controls' rectangles, the words cached by label
    ReadRoom();
    if (g_rooms.empty())
        return;
    g_roomStands = true;
    BuildRoom(d, TabWords(d.nn));
}

float RoomLeft() { return g_left; }
float RoomFoot() { return g_foot; }

bool Rect(float out[4])
{
    if (h2dock::Slides()) // (HUD 2's own head stands for it: the bumpers step the windows all the same)
        return out[0] = out[1] = out[2] = out[3] = 0, true;
    if (!g_standing)
        return false;
    out[0] = g_box.x0, out[1] = g_box.y0, out[2] = g_box.x1, out[3] = g_box.y1;
    return true;
}

bool WordAt(float x, float y, u32& ctl, std::wstring& word, float r[4])
{
    ctl = 0, word.clear();
    const Spot* on = nullptr;
    for (const Spot& s : g_spotsLast)
        if (x >= s.x0 && x < s.x1 && y >= s.y0 && y < s.y1 && (!on || (on->word.empty() && !s.word.empty())))
            on = &s; // (a word before the plate it stands on)
    if (!on)
        return false;
    ctl = on->ctl, word = on->word;
    r[0] = on->x0, r[1] = on->y0, r[2] = on->x1, r[3] = on->y1;
    return true;
}

float CloseLeft()
{
    const float W = winplates::g_W, H = winplates::g_H;
    return W * (1 - deckmode::SideW()) - TextWidth(L"CLOSE", navlayout::kWordH * H) - 2 * navlayout::kStripPad * H;
}

int LastAreas(navlayout::Rect out[2])
{
    if (!g_stood && !g_standing)
        return 0;
    out[0] = g_outer;
    if (!(g_close.W() > 0))
        return 1;
    out[1] = g_close;
    return 2;
}

void Shutdown()
{
    g_standing = g_stood = false;
    skinchip::GiveBack();
    nnwin::SetSlideSeconds(0);
}

std::string Command(std::istream& in)
{
    std::string what;
    in >> what;
    if (what == "go") // go <log|map|inventory|status|info|chat|group> or <0..6>: a press on that tab, as a click
    {
        // (a word read as a number was 0, LOG: `go info` went to LOG, and `go inventory` from LOG pressed the open tab, which does nothing)
        std::string word;
        in >> word;
        const int n = nntabs::Count(nnwin::Multiplayer());
        int t = -1;
        if (!word.empty() && word.find_first_not_of("0123456789") == std::string::npos)
            t = atoi(word.c_str());
        else
            for (int i = 0; i < n && t < 0; ++i)
                if (_stricmp(word.c_str(), str::Narrow(h2::NnTabWord(i)).c_str()) == 0)
                    t = i;
        if (t < 0 || t >= n)
        {
            std::string words;
            for (int i = 0; i < n; ++i)
                words += (i ? "|" : "") + str::Narrow(h2::NnTabWord(i));
            return "nnstrip go: unknown tab \"" + word + "\": <" + words + "> or <0.." + std::to_string(n - 1) + ">";
        }
        const char* why = "";
        return GoTab(t, false, &why) ? "nnstrip: pressed" : std::string("nnstrip: ") + why;
    }
    if (what == "step") // step <-1|1>: the bumpers' press
    {
        int d = 1;
        in >> d;
        return nnwin::Step(d) ? "nnstrip: stepped" : "nnstrip: no window open";
    }
    if (what == "close")
        return nnwin::Close() ? "nnstrip: closing" : "nnstrip: no window open";
    if (what == "slide") // slide <seconds>: each NeuroNet slide, 0 the game's (a probe's: no setting asks for it yet)
    {
        float s = 0;
        in >> s;
        const bool ok = nnwin::SetSlideSeconds(s);
        return std::string(ok ? "nnstrip slide " : "nnstrip slide refused, reads ") + std::to_string(nnwin::SlideSeconds());
    }
    if (what == "rooms")
    {
        std::ostringstream o;
        o << "rooms up=" << g_roomUp << " left=" << g_left << " foot=" << g_foot << " here=" << g_here << "\n";
        o << "fit step=" << g_fitStep << " gap=" << g_fitGap / std::max(1.0f, winplates::g_H) << "H\n";
        for (const RoomWord& r : g_rooms)
            o << "room " << r.label << " \"" << str::Narrow(r.word) << "\"\n";
        for (const RoomWord& r : g_acts)
            o << "act " << r.label << " \"" << str::Narrow(r.word) << "\"\n";
        for (const Spot& s : g_spotsLast) // what the hover help asks: each word's click box and its control, the plates
        {
            char line[96];
            sprintf_s(line, "%s %.0f,%.0f-%.0f,%.0f ctl=%08X", s.word.empty() ? "plate" : "word", s.x0, s.y0, s.x1, s.y1, s.ctl);
            o << line << (s.word.empty() ? "" : " \"" + str::Narrow(s.word) + "\"") << "\n";
        }
        o << skinchip::Status();
        return o.str();
    }
    if (what == "hover") // hover <slot> | hover -1: TEST ONLY - the click box's slot hovered as if the game's cursor stood on it (skinchip.h SetHoverTest)
    {
        int slot = -1;
        in >> slot;
        skinchip::SetHoverTest(slot);
        return "nnstrip hover test " + std::to_string(slot < 0 ? -1 : slot);
    }
    if (what == "hit") // hit <x> <y>: the control the game's own hit test finds there (which of two stands on top)
    {
        float x = 0, y = 0;
        in >> x >> y;
        const u32 c = static_cast<u32>(ui::HitTest(x, y));
        return std::string("hit ") + (c ? ui::ControlName(c) : "-");
    }
    if (what == "room" || what == "act" || what == "tab") // a click on that word
    {
        int i = -1;
        in >> i;
        if (what == "room")
            RoomClick(i);
        else if (what == "act")
            ActClick(i);
        else if (i >= 0 && i < nntabs::Count(nnwin::Multiplayer()))
            TabClick(i);
        return "nnstrip: clicked";
    }
    std::ostringstream o;
    float r[4] = {};
    const bool up = Rect(r);
    o << "nnstrip standing=" << up << " tab=" << g_tab << " open=0x" << std::hex << nnwin::OpenCommand() << " held=0x" << nnwin::Held() << std::dec
      << " mp=" << nnwin::Multiplayer() << " pad=" << g_pad << " slide=" << nnwin::SlideSeconds() << " rect=" << r[0] << "," << r[1] << "," << r[2] << "," << r[3] << " "
      << skinchip::Status();
    return o.str();
}
} // namespace nnstrip
