// FLvibed - the full-screen nav map's furniture as a page scene for the design bench (bench takeover unit 10): what
// navmap_scene.h's Furniture was given (SceneIn as plain values: its chips' words copied, its click box replaced by the answers
// the game's gave, in order), the state it found, written under the page id "navmap" through the pages' scene recorder
// (pages\page_record.h; the host: navskin.cpp DrawFull) and drawn again by the bench through RecordView as if it were a page
// view (tools\bench\plugins\hud2_pages.cpp). Game-free. The map itself, its legend (mapcells.cpp) and PAUSED (nnpage.cpp) are
// not in it: the game's draws are the scene's holes, the other two draw outside the furniture.
#pragma once
#include "navmap_scene.h"
#include "pages/page_view.h"
#include "fields.h"

#include <string>
#include <vector>

namespace navscene
{
constexpr const char* kSceneId = "navmap";

struct ChipRec
{
    int id = -1;
    std::wstring word;
    bool enabled = false, current = false;
};
// SceneIn as values (the members in SceneIn's order; the glyph style as its two ints), the state as the furniture found it, and
// the click box's answers.
struct Record
{
    float W = 0, H = 0, side = 0, panel = 0, top = 0, laneTopH = 0, laneBottomH = 0, size = 0, signH = 0;
    int glyphFamily = 0, glyphLook = 0;
    bool pad = false, laneTaken = false, share = false;
    float shareRight = 0, shareNeed = 0, shareNeedMin = 0, shareNeedLeast = 0, shareLineTop = 0;
    int view = 1;
    bool zoomed = false, inSpace = false, listOpen = false;
    int focus = -1;
    bool layersOpen = false;
    int hover = -1, openLayersId = -1;
    std::wstring system;
    float titleLeft = 0, titleY = 0;
    std::vector<Rect> after;
    std::wstring objective;
    std::vector<RouteRow> route;
    std::vector<ChipRec> mission;
    bool card = false;
    u32 selEdge = 0;
    bool selRead = false;
    std::wstring selName, selLine;
    bool selHasId = false;
    std::vector<ChipRec> select;
    ChipRec views[2];
    std::vector<ChipRec> layers;
    float mouseX = 0, mouseY = 0;
    bool clicked = false;
    float dt = 0;
    SceneState state;     // as the furniture found it
    std::vector<int> hot; // the click box's answers (a slot, -1 none) in the order the furniture asked; empty with no click box
    bool hotOn = false;   // the game's furniture had a click box (SceneIn hot not null)
};

// `in` and the state the furniture is about to draw from, as a record (its click box's answers not yet: Tape adds them).
void ToRecord(const SceneIn& in, const SceneState& state, Record& out);
// The click box of a recording: the game's own answers, each kept in `answers`. Set in.hot = Tape::Hot, in.hotCtx = &tape.
struct Tape
{
    int (*hot)(void* ctx, const Rect& r, int id) = nullptr;
    void* ctx = nullptr;
    std::vector<int>* answers = nullptr;
    static int Hot(void* ctx, const Rect& r, int id);
};
// The chips placed this frame as the scene's hit boxes (action the chip's id, arg 1 enabled + 2 a stepper), the game's and the
// bench's alike.
void ToViewOut(const SceneOut& out, page::ViewOut& view);
// The furniture drawn again from a record (`model`: a Record), as a page view: the record's state copied, its click box
// answering from the record's tape. ViewOut::used -1 when the furniture asked the click box more or fewer times than the game's
// did (a difference the scene's comparison names), else 0.
void RecordView(const page::ViewIn& in, const void* model, page::PageState& st, page::ViewOut& out);

template <class V> void Fields(V& v, ChipRec& x) { v("id", x.id), v("word", x.word), v("enabled", x.enabled), v("current", x.current); }
template <class V> void Fields(V& v, RouteRow& x) { v("label", x.label), v("distance", x.distance); }
template <class V> void Fields(V& v, SceneState& x) { v("panel_h", x.panelH), v("card_at", x.cardAt), v("card_up", x.cardUp), v("click_was", x.clickWas); }
template <class V> void Fields(V& v, Record& x)
{
    v("W", x.W), v("H", x.H), v("side", x.side), v("panel", x.panel), v("top", x.top), v("lane_top_h", x.laneTopH);
    v("lane_bottom_h", x.laneBottomH), v("size", x.size), v("glyph_family", x.glyphFamily), v("glyph_look", x.glyphLook), v("pad", x.pad);
    v("sign_h", x.signH), v("lane_taken", x.laneTaken), v("share", x.share), v("share_right", x.shareRight), v("share_need", x.shareNeed);
    v("share_need_min", x.shareNeedMin), v("share_need_least", x.shareNeedLeast), v("share_line_top", x.shareLineTop), v("view", x.view);
    v("zoomed", x.zoomed), v("in_space", x.inSpace), v("list_open", x.listOpen), v("focus", x.focus), v("layers_open", x.layersOpen);
    v("hover", x.hover), v("open_layers_id", x.openLayersId), v("system", x.system), v("title_left", x.titleLeft), v("title_y", x.titleY);
    v("after", x.after), v("objective", x.objective), v("route", x.route), v("mission", x.mission), v("card", x.card), v("sel_edge", x.selEdge);
    v("sel_read", x.selRead), v("sel_name", x.selName), v("sel_line", x.selLine), v("sel_has_id", x.selHasId), v("select", x.select);
    v("views", x.views), v("layers", x.layers), v("mouse_x", x.mouseX), v("mouse_y", x.mouseY), v("clicked", x.clicked), v("dt", x.dt);
    v("state", x.state), v("hot", x.hot), v("hot_on", x.hotOn);
}
} // namespace navscene

namespace navlayout
{
template <class V> void Fields(V& v, Rect& x) { v("x0", x.x0), v("y0", x.y0), v("x1", x.x1), v("y1", x.y1); }
} // namespace navlayout

// The pins (core\fields.h; FLVIBED_STATE_PINS=1 fltest prints them: tests\unit\hud2_state_test.cpp page_models).
FLV_FIELDS_PIN(navlayout::Rect, 16, 4);
FLV_FIELDS_PIN(navscene::ChipRec, FLV_ARCH_SIZE(32, 48), 4);
FLV_FIELDS_PIN(navscene::RouteRow, FLV_ARCH_SIZE(48, 64), 2);
FLV_FIELDS_PIN(navscene::SceneState, 24, 7);
FLV_FIELDS_PIN(navscene::Record, FLV_ARCH_SIZE(392, 540), 51);
