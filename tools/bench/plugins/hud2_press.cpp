// FLvibed design bench - a press into a recorded page scene: hud2_press.h. The pages' own files are compiled into this one, as
// tests\unit\pagewalk_test.cpp compiles its pages, and what they call of the game is answered here: an action (pagerun::Act)
// is recorded and never run; a read of the game's window is answered from the scene's model, which holds what the game
// answered for that frame (named in the result; stale once the page's focus left the scene's). Their kept state (the
// INVENTORY's and STATUS's one Kept, the board's stick clock) starts from the scene for each press.
// flbench only: the unit build compiles some of these page files with its own answers (pagewalk_test.cpp), so this file is not
// in tests\unit\sources.d (its pure part, the input words and frames, is hud2_press.h, tested by bench_press_test.cpp).
// The pages here and the inputs that are theirs: INVENTORY (dealers\inventory_page.cpp), STATUS (status_page.cpp), BEST PRICES
// (prices_page.cpp), LOG (neuronet\mlog_page.cpp), the job board and the news (board_page.cpp), INFO (info_page.cpp: bindings),
// the commodity / equipment dealer and the final stage (market_page.cpp: its reads of the game's windows - the trade's button,
// the slider, BUY SHIP, BACK, BEST PRICES, the compare tag, the filter - are the scene's model, which ReadFrame filled from
// them for that frame; its view runs every frame after the pad, as the runtime draws it, because the view lays out the card and
// clamps where it stands: page_kit.h Card). Not built: the repair and ship dealer pages (repair_page.cpp:41 Refocus, the card
// of the new focus; shiptrade_page.cpp:100-104 the pad's raw sticks and the ship's 3D view), the dialogs, the hosted pages
// and the chat.
#ifndef NOMINMAX
#define NOMINMAX // (the page files use std::min / std::max, as the module's pre.h has it)
#endif
#include "hud2_press.h"

#include <windows.h>
#include <Xinput.h>

#include "../../../modules/hud/src/pages/page_scene.h"

#pragma warning(push)
#pragma warning(disable : 4459) // (views.h's parameters named as its own namespace's `device`: not this file's)
#include "../../../modules/hud/src/pages/pagepad.h"
#include "../../../modules/hud/src/pages/dealers/inventory_page.cpp"
#include "../../../modules/hud/src/pages/dealers/market_page.cpp"
#include "../../../modules/hud/src/pages/dealers/prices_page.cpp"
#include "../../../modules/hud/src/pages/dealers/status_page.cpp"
#include "../../../modules/hud/src/pages/neuronet/board_page.cpp"
#include "../../../modules/hud/src/pages/neuronet/info_page.cpp"
#include "../../../modules/hud/src/pages/neuronet/mlog_page.cpp"
#pragma warning(pop)

#include "../kitlist.h"
#include "../replay.h"
#include "../../../modules/hud/src/skinkit.h"
#include "game/textfit.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <set>

static_assert(benchpress::kDU == XINPUT_GAMEPAD_DPAD_UP && benchpress::kDD == XINPUT_GAMEPAD_DPAD_DOWN && benchpress::kDL == XINPUT_GAMEPAD_DPAD_LEFT &&
                  benchpress::kDR == XINPUT_GAMEPAD_DPAD_RIGHT && benchpress::kL3 == XINPUT_GAMEPAD_LEFT_THUMB && benchpress::kR3 == XINPUT_GAMEPAD_RIGHT_THUMB &&
                  benchpress::kLB == XINPUT_GAMEPAD_LEFT_SHOULDER && benchpress::kRB == XINPUT_GAMEPAD_RIGHT_SHOULDER && benchpress::kA == XINPUT_GAMEPAD_A &&
                  benchpress::kB == XINPUT_GAMEPAD_B && benchpress::kX == XINPUT_GAMEPAD_X && benchpress::kY == XINPUT_GAMEPAD_Y,
              "hud2_press.h's button bits are XInput's");
static_assert(benchpress::kRsUp == views::kPagePadRsUp && benchpress::kRsDown == views::kPagePadRsDown, "hud2_press.h's stick bits are views.h's");

// ---------------------------------------------------------------- the press under way (one at a time: the server's thread)
namespace benchpress
{
namespace
{
struct Under
{
    const page::PageDesc* desc = nullptr;
    void* model = nullptr;
    std::vector<Sent>* sent = nullptr;
    std::vector<std::string> notes, needGame;
    pageinput::RepeatState scroll; // a bindings page's scroll repeat (pagerun.cpp's Slot::repeat)
    u32 ms = 0;                    // the press's own clock (a status walk's step time: status_screen.cpp Stepped)
    int sel0 = 0, filter0 = 0;  // the scene's focus (a read answered from the scene is stale once the focus left it)
} g;
void Note(const std::string& s)
{
    if (std::find(g.notes.begin(), g.notes.end(), s) == g.notes.end())
        g.notes.push_back(s);
}
void Need(const std::string& s)
{
    if (std::find(g.needGame.begin(), g.needGame.end(), s) == g.needGame.end())
        g.needGame.push_back(s);
}
std::string Utf8(const wchar_t* w)
{
    if (!w || !*w)
        return "";
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1)
        WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr);
    return s;
}
const char* ActionName(int action)
{
    if (g.desc)
        for (int a = 0; a < g.desc->core.nActions; ++a)
            if (g.desc->core.actions[a].id == action)
                return g.desc->core.actions[a].name;
    return "";
}
void Call(const std::string& what) // a call of the game's that is not an action (the compare tag's store)
{
    if (g.sent)
        g.sent->push_back({-1, 0, what});
    Need(what + ": the game's (not run on the bench)");
}

inventoryscreen::Kept g_inv;    // inventory_screen.cpp's one Kept, from the scene's model.shown
statusscreen::Focus g_status;   // status_screen.cpp's one Focus, from the scene's model.focus
} // namespace
} // namespace benchpress

// ---------------------------------------------------------------- the game's answers to the page files
namespace pagerun
{
// the runner: recorded, never run (its answer, the game's window, comes with the held engine)
bool Act(int action, int arg, bool unasked)
{
    using benchpress::g;
    const char* name = benchpress::ActionName(action);
    page::Question q; // (what the runtime asks before it: the question box is not on this scene, the action is recorded as if confirmed)
    if (!unasked && g.desc && g.desc->core.input && g.desc->core.input->Asks && g.desc->core.input->Asks(g.model, action, arg, q))
        benchpress::Note("asked first, CONFIRM / CANCEL: " + benchpress::Utf8(q.title.c_str()) + " " + benchpress::Utf8(q.line.c_str()));
    if (g.sent)
        g.sent->push_back({action, arg, *name ? name : "action " + std::to_string(action)});
    benchpress::Need(std::string(g.desc ? g.desc->core.id : "?") + "." + (*name ? name : std::to_string(action)) +
                     ": the game's window answers it (what it shows next comes from the game, not the bench)");
    return true;
}
} // namespace pagerun

namespace inventoryscreen
{
using benchpress::g;
using benchpress::g_inv;
static const Model& M() { return *static_cast<const Model*>(g.model); }
static void Stale(const char* what)
{
    if (g_inv.list.sel != g.sel0)
        benchpress::Note(std::string("STALE: ") + what + " is the scene's answer for its focus (row " + std::to_string(g.sel0) + "); the focus is row " +
                         std::to_string(g_inv.list.sel) + " now: the game's answer for it is not known here");
}
const Kept& State() { return g_inv; }
Kept& Edit() { return g_inv; }
int FilterOf(u32) { return benchpress::Note("the window's filter: the scene's (model.filter)"), M().filter; }
bool JettisonOpen() { return M().jettison; }
bool CanMount(u32) { return Stale("MOUNT / UNMOUNT standing (model.can_mount)"), M().canMount; }
bool JettisonShown() { return Stale("JETTISON standing (model.jet_button)"), M().jetButton; }
bool TradeOffered(u32) { return Stale("BEST PRICES standing (model.trade)"), M().trade; }
bool CanTag() { return Stale("the compare tag (model.can_tag)"), M().canTag; }
bool Tagged() { return Stale("the compare tag (model.tagged)"), M().tagged; }
void ToggleTag() { benchpress::Call("inventory: the compare tag (gamedata::TagCompare)"); }
void Update(Model&, u32, float) {} // (the rows read every 0.5 s and the game's selection synced: the game's, not run)
void Prepare(Model& m, u32) { m.shown = static_cast<const Shown&>(g_inv); } // (inventory_screen.cpp Prepare's first line; its reads are the scene's)
void Drawn(const Model& m)                                                  // (inventory_screen.cpp Drawn, the view's layout taken back)
{
    const Shown& s = m.shown;
    g_inv.list = s.list;
    g_inv.shipView = s.shipView;
    for (int c = 0; c < 4; ++c)
        g_inv.shipRect[c] = s.shipRect[c];
    g_inv.nCells = s.nCells;
    for (int i = 0; i < screens::kMeshes; ++i)
        for (int c = 0; c < 4; ++c)
            g_inv.cells[i][c] = s.cells[i][c];
}
const screens::ActionDesc kActions[] = {{kActSelect, "select"}, {kActFilter, "filter"}, {kActMount, "mount"}, {kActJettison, "jettison"},
                                        {kActRoutes, "routes"}, {kActSlide, "slide"}, {kActBar, "bar"}, {kActAccept, "accept"}, {kActCancel, "cancel"}};
const int kActionCount = sizeof(kActions) / sizeof(kActions[0]);
const hk::Sym* const kWindowClass = nullptr;
} // namespace inventoryscreen

namespace statusscreen
{
using benchpress::g;
using benchpress::g_status;
void Open(Model&) { g_status.list.count = 0; }
const Focus& Kept() { return g_status; }
Focus& Edit() { return g_status; }
void Prepare(Model& m) { m.focus = g_status; }           // (status_screen.cpp Prepare, as it is)
void Drawn(const Model& m) { g_status.list = m.focus.list; } // (status_screen.cpp Drawn, as it is)
uint64_t Stamp() { return 0; }
bool Read(Model&, u32) { return false; }
// status_screen.cpp ShowReps as it is: the game's own pure ShowRepsOf (status_model.h) on the one Focus (the scene's factions)
void ShowReps(Model& m) { ShowRepsOf(m, g_status); }
void Stepped(Model& m) { m.stepAt = g.ms | 1; }
void Follow(Model& m)
{
    if (g_status.list.count > 0 && g_status.list.sel < static_cast<int>(m.shown.size()) && m.shown[g_status.list.sel].index != m.cardShown)
        benchpress::Need("status: the faction card follows the focus (the game's window, exe::StatusFactionCard): the card drawn is the scene's");
}
const hk::Sym* const kWindowClass = nullptr;
} // namespace statusscreen

namespace marketscreen
{
using benchpress::g;
static const Model& M() { return *static_cast<const Model*>(g.model); }
static int FocusKey(const Model& m) { return (m.buyStop ? 100000 : 0) + m.side * 1000 + m.list[m.side].sel; }
static void Stale(const char* what)
{
    if (FocusKey(M()) != g.sel0)
        benchpress::Note(std::string("STALE: ") + what + " is the scene's answer for its focus; the focus moved (side, row or BUY SHIP): the game's answer for the new one is not known here");
}
uint64_t Stamp() { return 0; }
bool Read(Model&, u32) { return false; }
void ReadFrame(Model&) {} // (the frame's reads of the game's windows: the scene's model holds them for its frame; the card's text stays the scene's focus's)
void Filtered(Model&)     // (market_screen.cpp Filtered: both lists and the card from the top as the game's windows refill: the game side's, not applied)
{
    benchpress::Need("market: the rows of the new filter and the lists from their top (market_screen.cpp Filtered): the game's windows refill them");
}
bool CanTrade(const Model& m) { return Stale("the trade's button standing (model.can_trade)"), m.canTrade; }
bool Slider() { return Stale("the quantity slider standing (model.slider)"), M().slider; }
bool CanBuyFinal() { return benchpress::Note("BUY SHIP standing: the scene's (model.can_buy_final)"), M().canBuyFinal; }
bool RoutesStand() { return benchpress::Note("BEST PRICES standing: the scene's (model.routes)"), M().routes; }
bool BackStands() { return benchpress::Note("BACK TO SHIPS standing: the scene's (model.back)"), M().back; }
bool CanTag(const Model& m) { return Stale("the compare tag (model.can_tag)"), m.canTag; }
bool Tagged(const Model& m) { return Stale("the compare tag (model.tag_on)"), m.tagOn; }
int NowFilter(const Model& m) { return benchpress::Note("the window's filter: the scene's (model.filter_now)"), m.filterNow; }
int Qty() { return M().qty; }
int QtyMost() { return M().most; }
const screens::ActionDesc kActions[] = {{kActSelect, "select"}, {kActTrade, "trade"},  {kActLess, "less"},         {kActMore, "more"},
                                        {kActMax, "max"},       {kActMount, "mount"},  {kActUnmount, "unmount"},   {kActTag, "tag"},
                                        {kActFilter, "filter"}, {kActRoutes, "routes"}, {kActFinalBuy, "buyship"}, {kActFinalBack, "back"},
                                        {kActClose, "close"}};
const int kActionCount = sizeof(kActions) / sizeof(kActions[0]);
const hk::Sym* const kWindowClass = nullptr;
const hk::Sym* const kPartnerClass = nullptr;
} // namespace marketscreen

namespace pricesscreen
{
uint64_t Stamp() { return 0; }
bool Read(Model&, u32) { return false; }
const screens::ActionDesc kActions[] = {{kActClose, "close"}};
const int kActionCount = 1;
} // namespace pricesscreen

namespace mlogscreen
{
uint64_t Stamp() { return 0; }
bool Read(Model&, u32) { return false; }
void Prepare(Model&, u32) {}
const screens::ActionDesc kActions[] = {{kActTab, "tab"}, {kActShowOnMap, "show_on_map"}};
const int kActionCount = 2;
const hk::Sym* const kWindowClass = nullptr;
} // namespace mlogscreen

namespace boardscreen
{
using benchpress::g;
static const Model& M() { return *static_cast<const Model*>(g.model); }
uint64_t Stamp() { return 0; }
bool Read(Model&, u32) { return false; }
void ReadFrame(Model&) {}
void Drawn(const Model&) {}
int Sel(int) { return benchpress::Note("the board's chosen row: the scene's (model.sel)"), M().sel; }
u32 TextBar(int) { return benchpress::Note("the board's text bar: the scene's (model.bar)"), M().bar ? 1u : 0u; }
bool AcceptStands() { return benchpress::Note("the board's ACCEPT standing: the scene's (model.accept)"), M().accept; }
const screens::ActionDesc kJobsActions[] = {{kActPick, "pick"}, {kActStep, "step"}, {kActText, "text"}, {kActAccept, "accept"}, {kActClose, "close"}};
const int kJobsActionCount = 5;
const screens::ActionDesc kNewsActions[] = {{kActPick, "pick"}, {kActStep, "step"}, {kActText, "text"}, {kActClose, "close"}};
const int kNewsActionCount = 4;
const hk::Sym* const kJobsClass = nullptr;
const hk::Sym* const kNewsClass = nullptr;
} // namespace boardscreen

namespace infobody
{
uint64_t Stamp() { return 0; }
bool Read(Model&) { return false; }
bool ReadWindow(u32, Body&) { return false; }
std::wstring Dump(const Body&, bool) { return L""; }
const screens::ActionDesc kActions[] = {{kActShowOnMap, "show_on_map"}};
const int kActionCount = 1;
const hk::Sym* const kWindowClass = nullptr;
} // namespace infobody

namespace winplates
{
float g_H = 0, g_W = 0; // (the board's text scroll: a pixel step of the screen's height; set from the scene per press)
}

// ---------------------------------------------------------------- the press
namespace benchpress
{
namespace
{
struct Fields : page::FieldVisitor
{
    std::vector<std::pair<std::string, std::string>> out;
    void Field(const char* name, double value) override
    {
        char b[48];
        snprintf(b, sizeof b, "%.10g", value);
        out.push_back({name, b});
    }
    void Text(const char* name, const wchar_t* value) override { out.push_back({name, Utf8(value)}); }
};
const char* GlyphName(int id)
{
    static const char* const k[] = {"A", "B", "X", "Y", "LB", "RB", "LT", "RT", "LS", "RS", "L3", "R3", "DU", "DD", "DL", "DR", "VIEW", "MENU"};
    return id >= 0 && id < static_cast<int>(sizeof(k) / sizeof(k[0])) ? k[id] : "?";
}
std::string PromptText(const views::PagePrompt& p)
{
    std::string s = GlyphName(p.id);
    if (p.id2 >= 0)
        s += std::string("+") + GlyphName(p.id2);
    s += " " + Utf8(p.word);
    if (p.hold)
        s += " (hold)";
    return s;
}

// One page the bench presses: its description (the page file's own), how its kept state starts from the scene, and what of
// the game it reads that the scene answers.
struct Page
{
    const char* id;
    const page::PageDesc* desc;
    void (*seed)(void* model); // the kept state from the scene's model (the page's Prepare copied it there)
    int (*sel)(const void* model);
    const char* reads; // the game's reads the scene answers (said in every result)
    // the page's view runs after each frame's pad, as the runtime draws every frame, for a view that lays out and clamps what
    // the pad moves (its model's mutable fields: the card's first line, lines and room)
    bool viewEachFrame = false;
    void (*extra)(const void* model, Fields& f) = nullptr; // fields the page's Visit leaves out that a press moves (the card)
};
const Page kPages[] = {
    {"inventory", &inventorypage::kInventory,
     [](void* m) {
         g_inv = inventoryscreen::Kept();
         static_cast<inventoryscreen::Shown&>(g_inv) = static_cast<inventoryscreen::Model*>(m)->shown;
     },
     [](const void*) { return g_inv.list.sel; },
     "the window's rows and filter, MOUNT / JETTISON / BEST PRICES / the compare tag standing, the card's numbers and the ship's: "
     "the scene's (the game reads them; inventory_screen.cpp Update, Prepare)"},
    {"status", &statuspage::kStatus, [](void* m) { g_status = static_cast<statusscreen::Model*>(m)->focus; },
     [](const void*) { return g_status.list.sel; }, "the factions and their standing, the faction card: the scene's (status_screen.cpp Read, Follow)"},
    {"prices", &pricespage::kPrices, [](void*) {}, [](const void* m) { return static_cast<const pricesscreen::Model*>(m)->list.sel; },
     "the quotes: the scene's"},
    {"log", &mlogpage::kLog, [](void*) {}, [](const void*) { return 0; }, "the objective, the journal and its tabs: the scene's (the tabs are the game's window)"},
    {"jobs", &boardpage::kJobs, [](void*) { boardpage::g_rsWas = 0, boardpage::g_rsRepeat = 0; },
     [](const void* m) { return static_cast<const boardscreen::Model*>(m)->sel; }, "the rows, the chosen row, the text bar, ACCEPT standing: the scene's (the game's list)"},
    {"news", &boardpage::kNews, [](void*) { boardpage::g_rsWas = 0, boardpage::g_rsRepeat = 0; },
     [](const void* m) { return static_cast<const boardscreen::Model*>(m)->sel; }, "the stories, the chosen one, the text bar: the scene's (the game's list)"},
    {"info", &infopage::kInfo, [](void*) {}, [](const void*) { return 0; }, "the text: the scene's"},
    {"market", &marketpage::kMarket, [](void*) {}, [](const void* m) { return marketscreen::FocusKey(*static_cast<const marketscreen::Model*>(m)); },
     "the rows, the trade's button, the slider, BUY SHIP, BACK TO SHIPS, BEST PRICES, the compare tag, the filter and the card's text: the scene's "
     "(market_screen.cpp ReadFrame read them from the game's windows for that frame)",
     true,
     [](const void* m, Fields& f) {
         const marketscreen::Model& x = *static_cast<const marketscreen::Model*>(m);
         f.Field("card.first", x.cardFirst), f.Field("card.lines", x.cardLines), f.Field("card.room", x.cardRoom);
     }},
};
const Page* PageOf(const std::string& id)
{
    for (const Page& p : kPages)
        if (id == p.id)
            return &p;
    return nullptr;
}

std::vector<std::pair<std::string, std::string>> Visit(const Page& p, const void* model, const page::PageState& st)
{
    Fields f;
    if (p.desc->model.Visit)
        p.desc->model.Visit(model, f);
    if (p.extra)
        p.extra(model, f);
    f.out.push_back({"state.first", std::to_string(st.first)}); // (the page state's first line: a text page's scroll)
    return f.out;
}

// One frame of the pad on the page, in the runtime's order (pagerun::Frame: the page's Tick or Wheel each frame; pagerun::Pad:
// its Pad, or the bindings and the scroll).
unsigned PadFrame(const Page& p, void* model, page::PageState& st, const Frame& fr, bool pad, u32 root)
{
    const page::PageCore& c = p.desc->core;
    g.ms += static_cast<u32>(kDt * 1000 + 0.5f);
    // the runtime's own walks (pagepad.h, which pagerun.cpp runs): an action of a binding goes to the runner, recorded here (Act)
    pagepad::Wheel(c, model, st, root, fr.wheel, kDt, pad);
    return pagepad::Pad(c, model, true, st, g.scroll, fr.pressed, fr.held, kDt, [](int action, int arg) { pagerun::Act(action, arg); });
}

std::vector<std::string> PromptsOf(const Page& p, const void* model, const page::PageState& st)
{
    // the runtime's (pagepad.h Prompts: the page's own hook, or SCROLL and its bindings whose action may run; the bench's
    // action tables carry no May: every one stands)
    std::vector<std::string> out;
    views::PagePrompt pr[promptlane::kMax] = {};
    const int n = pagepad::Prompts(p.desc->core, model, true, st, pr, promptlane::kMax);
    for (int i = 0; i < n; ++i)
        out.push_back(PromptText(pr[i]));
    return out;
}

// A click or a hover after the frame's pad, on the page's boxes as the scene holds them (what its view gave the skin's click box
// for the scene's frame: page_view.h Hit, in its order, an index the box's name as the game's `uibtn click <slot>` has it past
// the shell's own). False (with `err`): a box the scene has not.
template <class S>
bool MouseOn(const Page& p, S& scene, void* model, page::PageState& st, const Step& step, const std::vector<std::pair<std::string, std::string>>& before,
             StepOut& so, std::string& err)
{
    std::vector<Box> boxes;
    for (const page::Hit& h : scene.out.hits)
        boxes.push_back({h.x0, h.y0, h.x1, h.y1, h.action, h.arg});
    const bool click = step.mouse == kClick;
    int box = step.box;
    if (step.atPoint)
    {
        Note("a point to a box: the bench reads the scene's boxes as the skin's click box holds them (skinchip.cpp Hot: whole pixels); the box "
             "under the game's cursor is the game's own hit test's (its controls: core\\host\\uibtn.cpp), answered here only inside one box");
        box = BoxAt(boxes, step.x, step.y);
        if (box == kGameHitTest)
        {
            so.mouse = "on a box's edge or in two boxes: the game's hit test";
            Need(step.text + ": on a box's edge or in two boxes: which one the game's hit test takes is the game's (nothing run here)");
            return true;
        }
        if (box == kNoBox)
        {
            so.mouse = "none of the page's boxes";
            if (click)
                Need(step.text + ": none of the page's boxes there: what lies under it (the shell's strip, CLOSE, the game's window) is the game's");
            else
                scene.in.hover = -1;
            return true;
        }
    }
    else if (box >= static_cast<int>(boxes.size()))
        return err = step.text + ": the scene's view has " + std::to_string(boxes.size()) + " boxes" +
                     (boxes.empty() ? "" : " (0 to " + std::to_string(boxes.size() - 1) + ")"),
               false;
    if (!click)
    {
        scene.in.hover = box;
        so.mouse = box < 0 ? "no box" : "box " + std::to_string(box);
        Note("a hover: the redrawn view lights the box (ViewIn::hover, the page's own view); which box the game hovers is its own "
             "(exe::HoveredControl through core\\host\\uibtn.cpp HudHotspotHovered, a frame late)");
        return true;
    }
    const Box& b = boxes[box];
    so.mouse = "box " + std::to_string(box) + ": action " + std::to_string(b.action) + " arg " + std::to_string(b.arg);
    if (Visit(p, model, st) != before)
        Note("STALE: " + step.text + " took the scene's box (its view drew them for the scene's model); a step before it changed the model: "
             "its arg (a row) is the scene's row there, the game's view would have drawn its own");
    if (b.action < 0)
        return so.mouse += " (no click: the box only keeps the mouse off what lies under it)", true;
    Note("a click: the box's code through the runtime's own HitClick (pagepad.h Click): an action of the page's table to the runner "
         "(recorded, never run), else the page's Hit hook");
    pagepad::Click(p.desc->core, model, pagepad::HitCode(b.action, b.arg), scene.in.pad != 0, [](int action, int arg) { pagerun::Act(action, arg); });
    return true;
}

// The page's view run on the model as the runtime draws it each frame (pagerun::Draw), with the scene's kit (its size, text size,
// alpha, offset, skin screen, glyph family) and its ViewIn; what it drew is thrown away (the result's drawing is the redraw of
// the final scene), what it laid out stays in the model (a card's lines, room and clamped first line: page_kit.h Card). False
// when the kit does not begin (no font): named, and the step's fields then lack the view's layout.
template <class S>
bool ViewFrame(const Page& p, const S& s, void* model, page::PageState& st)
{
    const pagescene::Kit& k = s.kit;
    benchreplay::Unbind();
    textfit::g_floorH = k.floorH;
    kitlist::In().family = static_cast<glyphs::Family>(k.family);
    kitlist::In().glyphLook = k.glyphLook;
    kitlist::In().icons = k.icons;
    void* dev = kitlist::Device();
    kitlist::Take();
    if (!dev || !hud2kit::Begin(dev, k.sw, k.sh, k.textPx))
        return Note("NOT LAID OUT: the kit did not begin (no device or font): the view's layout (the card) is not in the fields"), false;
    hud2kit::SetAlpha(k.alpha);
    hud2kit::SetOffset(k.ox, k.oy);
    skinkit::SetScreen(s.in.W, k.skinH);
    page::ViewIn in = s.in;
    in.share.drawn = nullptr;
    page::ViewOut vo;
    p.desc->view(in, model, st, vo);
    hud2kit::End();
    kitlist::Take();
    benchreplay::Unbind();
    return true;
}

template <class M>
bool RunPage(const Page& p, const std::string& sceneText, const std::vector<Step>& steps, const std::string* judgeAgainst, Result& out)
{
    auto s = std::make_unique<pagescene::Scene<M>>();
    std::string err;
    std::vector<std::string> missing;
    if (!hud2state::ReadAs(sceneText, *s, &err, nullptr, &missing))
        return out.error = "the scene does not read: " + err, false;
    const std::string ms = pagescene::ModelSchema<M>(), ss = pagescene::SceneSchema<M>();
    if ((!s->head.modelSchema.empty() && s->head.modelSchema != ms) || (!s->head.sceneSchema.empty() && s->head.sceneSchema != ss))
        return out.error = "OLD: the scene was written on another field list than this bench's (model " + s->head.modelSchema + ", this bench's " + ms +
                           "); record the walk again",
               false;
    for (const std::string& m : missing)
        if (m.rfind("head.", 0) != 0)
        {
            Note("PARTIAL: the scene lacks members its structs have now (their defaults pressed): " + m);
            break;
        }
    M& model = s->model;
    page::PageState& st = s->state;
    g = Under();
    g.desc = p.desc, g.model = &model;
    winplates::g_H = static_cast<float>(s->in.H), winplates::g_W = static_cast<float>(s->in.W);
    p.seed(&model);
    g.sel0 = p.sel(&model);
    const bool laidOut = p.viewEachFrame && ViewFrame(p, *s, &model, st); // (the scene's own frame as its view laid it out)
    if (laidOut)
        Note("the page's view runs after every frame's pad, as the runtime draws each frame: what it lays out (the card's lines, room and first "
             "line, clamped) is the bench's layout of the scene's text");
    out.before = Visit(p, &model, st);
    const bool pad = s->in.pad != 0;
    const u32 root = 0;
    std::string unanswered; // the first request sent: every step after it ran on a model the game did not answer
    for (const Step& step : steps)
    {
        StepOut so;
        so.input = step.text;
        so.unanswered = unanswered;
        for (int t = 0; t < step.times; ++t)
        {
            bool first = true;
            for (const Frame& fr : FramesOf(step))
            {
                g.sent = &so.sent;
                so.taken |= PadFrame(p, &model, st, fr, pad, root);
                if (first && step.mouse != kNoMouse && !MouseOn(p, *s, &model, st, step, out.before, so, out.error))
                    return g.sent = nullptr, false;
                if (laidOut)
                {
                    if (p.desc->core.input && p.desc->core.input->Prepare)
                        p.desc->core.input->Prepare(&model, root);
                    ViewFrame(p, *s, &model, st);
                }
                g.sent = nullptr;
                first = false;
            }
        }
        // the frame's draw (pagerun::Draw): the page's Prepare (its kept state into the model; its game reads are the scene's)
        if (p.desc->core.input && p.desc->core.input->Prepare)
            p.desc->core.input->Prepare(&model, root);
        so.model = Visit(p, &model, st);
        if (unanswered.empty() && !so.sent.empty())
        {
            const Sent& x = so.sent.front();
            unanswered = step.text + ": " + x.name + (x.action >= 0 ? "(" + std::to_string(x.arg) + ")" : "");
            if (&step != &steps.back())
                Note("UNANSWERED: the steps after " + unanswered + " ran on a model the game did not answer (what it sent is not applied here)");
        }
        out.steps.push_back(std::move(so));
    }
    out.prompts = PromptsOf(p, &model, st);
    if (p.sel(&model) != g.sel0)
        Note("the focus moved from row " + std::to_string(g.sel0) + " to row " + std::to_string(p.sel(&model)) +
             ": what the game shows for the new focus (its card, its numbers) is the scene's, not the new row's");
    if (judgeAgainst) // (the view's items, hit boxes and holes compared with the other scene's, as its list is)
    {
        auto e = std::make_unique<pagescene::Scene<M>>();
        std::vector<std::string> eMissing;
        if (!hud2state::ReadAs(*judgeAgainst, *e, &err, nullptr, &eMissing))
            return out.error = "the expected scene does not read: " + err, false;
        s->items = e->items, s->out = e->out, s->holes = e->holes;
    }
    out.scene = hud2state::WriteAs(*s);
    return true;
}
} // namespace

std::vector<std::string> Pages()
{
    std::vector<std::string> v;
    for (const Page& p : kPages)
        v.push_back(p.id);
    return v;
}

bool Press(const std::string& sceneText, const std::string& keys, Result& out, const std::string* judgeAgainst)
{
    out = Result();
    std::vector<Step> steps;
    std::string err;
    if (!Parse(keys, steps, err))
        return out.error = err, false;
    hud2state::Json root;
    hud2state::JsonParser jp{sceneText};
    std::string page;
    if (jp.Value(root) && root.kind == hud2state::Json::Object)
        for (const auto& m : root.members)
            if (m.first == "head" && m.second.kind == hud2state::Json::Object)
                for (const auto& h : m.second.members)
                    if (h.first == "page" && h.second.kind == hud2state::Json::String)
                        page = h.second.text;
    if (page.empty())
        return out.error = "not a page scene (no head.page)", false;
    out.page = page;
    const Page* p = PageOf(page);
    if (!p)
    {
        std::string known;
        for (const Page& q : kPages)
            known += std::string(known.empty() ? "" : ", ") + q.id;
        return out.error = "the bench does not press page " + page + " yet (not built: its input's game reads are not answered from its scene); pressed: " + known, false;
    }
    out.how = p->desc->core.input && p->desc->core.input->Pad ? "PageInput" : "bindings";
    bool ran = false;
    pagescene::WithModel(page, [&](auto* tag) {
        using M = std::remove_pointer_t<decltype(tag)>;
        ran = RunPage<M>(*p, sceneText, steps, judgeAgainst, out);
    });
    out.notes = g.notes, out.needGame = g.needGame;
    if (out.how == "bindings")
        out.notes.insert(out.notes.begin(), "a page of bindings: the runtime's own walk of its bindings and scroll (pagepad.h Pad, as pagerun.cpp runs it)");
    out.notes.insert(out.notes.begin(), std::string("the game's reads answered from the scene: ") + p->reads);
    g = Under();
    return out.ok = ran;
}

namespace
{
std::string J(const std::string& s)
{
    std::string o = "\"";
    for (unsigned char c : s)
    {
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
    }
    return o + "\"";
}
std::string JList(const std::vector<std::string>& v)
{
    std::string o = "[";
    for (size_t i = 0; i < v.size(); ++i)
        o += (i ? ", " : "") + J(v[i]);
    return o + "]";
}
std::string JFields(const std::vector<std::pair<std::string, std::string>>& v)
{
    std::string o = "{";
    for (size_t i = 0; i < v.size(); ++i)
        o += (i ? ", " : "") + J(v[i].first) + ": " + J(v[i].second);
    return o + "}";
}
} // namespace

std::string JsonMembers(const Result& r)
{
    std::string steps = "[";
    for (size_t i = 0; i < r.steps.size(); ++i)
    {
        const StepOut& s = r.steps[i];
        std::string sent = "[";
        for (size_t k = 0; k < s.sent.size(); ++k)
            sent += std::string(k ? ", " : "") + "{\"action\": " + std::to_string(s.sent[k].action) + ", \"arg\": " + std::to_string(s.sent[k].arg) +
                    ", \"name\": " + J(s.sent[k].name) + "}";
        char taken[16];
        snprintf(taken, sizeof taken, "0x%05X", s.taken);
        steps += std::string(i ? ",\n " : "") + "{\"input\": " + J(s.input) + ", \"taken\": " + J(taken) + ", \"sent\": " + sent + "], \"unanswered\": " + J(s.unanswered) +
                 (s.mouse.empty() ? "" : ", \"mouse\": " + J(s.mouse)) + ", \"model\": " + JFields(s.model) + "}";
    }
    steps += "]";
    return "\"page\": " + J(r.page) + ", \"how\": " + J(r.how) + ", \"before\": " + JFields(r.before) + ",\n\"steps\": " + steps +
           ",\n\"prompts\": " + JList(r.prompts) + ", \"notes\": " + JList(r.notes) + ", \"need_game\": " + JList(r.needGame);
}
} // namespace benchpress
