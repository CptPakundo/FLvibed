// The nav map's furniture as a page scene: navmap_record.h.
#include "navmap_record.h"

namespace navscene
{
static ChipRec RecOf(const ChipIn& c) { return {c.id, c.word ? c.word : L"", c.enabled, c.current}; }
static ChipIn InOf(const ChipRec& c) { return {c.id, c.word.c_str(), c.enabled, c.current}; }

void ToRecord(const SceneIn& in, const SceneState& state, Record& o)
{
    o.W = in.W, o.H = in.H, o.side = in.side, o.panel = in.panel, o.top = in.top, o.laneTopH = in.laneTopH, o.laneBottomH = in.laneBottomH;
    o.size = in.size, o.signH = in.signH, o.glyphFamily = static_cast<int>(in.glyphs.family), o.glyphLook = in.glyphs.look;
    o.pad = in.pad, o.laneTaken = in.laneTaken, o.share = in.share, o.shareRight = in.shareRight, o.shareNeed = in.shareNeed;
    o.shareNeedMin = in.shareNeedMin, o.shareNeedLeast = in.shareNeedLeast, o.shareLineTop = in.shareLineTop;
    o.view = in.view, o.zoomed = in.zoomed, o.inSpace = in.inSpace, o.listOpen = in.listOpen, o.focus = in.focus;
    o.layersOpen = in.layersOpen, o.hover = in.hover, o.openLayersId = in.openLayersId;
    o.system = in.system, o.titleLeft = in.titleLeft, o.titleY = in.titleY, o.after = in.after;
    o.objective = in.objective, o.route = in.route;
    o.mission.clear(), o.select.clear(), o.layers.clear();
    for (const ChipIn& c : in.mission)
        o.mission.push_back(RecOf(c));
    o.card = in.card, o.selEdge = in.selEdge, o.selRead = in.selRead, o.selName = in.selName, o.selLine = in.selLine, o.selHasId = in.selHasId;
    for (const ChipIn& c : in.select)
        o.select.push_back(RecOf(c));
    for (int i = 0; i < 2; ++i)
        o.views[i] = RecOf(in.views[i]);
    for (const ChipIn& c : in.layers)
        o.layers.push_back(RecOf(c));
    o.mouseX = in.mouseX, o.mouseY = in.mouseY, o.clicked = in.clicked, o.dt = in.dt;
    o.state = state;
    o.hot.clear();
    o.hotOn = in.hot != nullptr;
}

int Tape::Hot(void* ctx, const Rect& r, int id)
{
    Tape& t = *static_cast<Tape*>(ctx);
    const int slot = t.hot ? t.hot(t.ctx, r, id) : -1;
    if (t.answers)
        t.answers->push_back(slot);
    return slot;
}

void ToViewOut(const SceneOut& out, page::ViewOut& view)
{
    view.nHits = 0;
    for (const PlacedChip& c : out.chips)
        if (view.nHits < page::ViewOut::kHits)
            view.hits[view.nHits++] = {c.r.x0, c.r.y0, c.r.x1, c.r.y1, c.id, (c.enabled ? 1 : 0) | (c.stepper ? 2 : 0)};
}

namespace
{
// The replay's click box: the record's answers in order.
struct Replay
{
    const std::vector<int>* answers = nullptr;
    size_t at = 0;
    bool over = false;
    static int Hot(void* ctx, const Rect&, int)
    {
        Replay& r = *static_cast<Replay*>(ctx);
        if (r.at >= r.answers->size())
            return r.over = true, -1;
        return (*r.answers)[r.at++];
    }
};
} // namespace

void RecordView(const page::ViewIn&, const void* model, page::PageState&, page::ViewOut& out)
{
    const Record& r = *static_cast<const Record*>(model);
    SceneIn in;
    in.W = r.W, in.H = r.H, in.side = r.side, in.panel = r.panel, in.top = r.top, in.laneTopH = r.laneTopH, in.laneBottomH = r.laneBottomH;
    in.size = r.size, in.signH = r.signH, in.glyphs.family = static_cast<glyphs::Family>(r.glyphFamily), in.glyphs.look = r.glyphLook;
    in.pad = r.pad, in.laneTaken = r.laneTaken, in.share = r.share, in.shareRight = r.shareRight, in.shareNeed = r.shareNeed;
    in.shareNeedMin = r.shareNeedMin, in.shareNeedLeast = r.shareNeedLeast, in.shareLineTop = r.shareLineTop;
    in.view = r.view, in.zoomed = r.zoomed, in.inSpace = r.inSpace, in.listOpen = r.listOpen, in.focus = r.focus;
    in.layersOpen = r.layersOpen, in.hover = r.hover, in.openLayersId = r.openLayersId;
    in.system = r.system, in.titleLeft = r.titleLeft, in.titleY = r.titleY, in.after = r.after;
    in.objective = r.objective, in.route = r.route;
    for (const ChipRec& c : r.mission)
        in.mission.push_back(InOf(c));
    in.card = r.card, in.selEdge = r.selEdge, in.selRead = r.selRead, in.selName = r.selName, in.selLine = r.selLine, in.selHasId = r.selHasId;
    for (const ChipRec& c : r.select)
        in.select.push_back(InOf(c));
    for (int i = 0; i < 2; ++i)
        in.views[i] = InOf(r.views[i]);
    for (const ChipRec& c : r.layers)
        in.layers.push_back(InOf(c));
    in.mouseX = r.mouseX, in.mouseY = r.mouseY, in.clicked = r.clicked, in.dt = r.dt;
    Replay tape;
    tape.answers = &r.hot;
    if (r.hotOn)
        in.hot = Replay::Hot, in.hotCtx = &tape;
    SceneState state = r.state;
    SceneOut so;
    Furniture(in, state, so);
    ToViewOut(so, out);
    out.used = tape.over || tape.at != r.hot.size() ? -1.0f : 0.0f;
}
} // namespace navscene
