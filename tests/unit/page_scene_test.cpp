// The pages' scenes (modules\hud\src\pages\page_scene.h, audit 296_ RF2): a page's real view drawn in the middle of a pass
// as the game's recorder takes it (pagescene::Capture around the view, after a shell's drawing, with the recorder off and with
// it armed), written as a scene and a list, read back and drawn again by the bench (tools\bench\plugins\hud2_pages.cpp):
// every vertex, item and hit box equal, the clock's tape used up. A scene with one model value changed is caught. TextClipped's
// text is in the items ('C'). (The scene's structs' lists are checked whole with the models': hud2_state_test.cpp page_models.)
// The kit's synthetic source (block glyphs): no game text.
#include "test.h"

#include "../../core/game/deckmode.h"
#include "../../core/game/hudsize.h"
#include "../../modules/hud/src/pages/page_kit.h"
#include "../../modules/hud/src/pages/page_scene.h"
#include "../../modules/hud/src/skinkit.h"
#include "../../tools/bench/kitlist.h"
#include "../../tools/bench/plugins/hud2_pages.h"

#include <functional>
#include <memory>

#define FLV_VIEW(ns) namespace ns { void View(const page::ViewIn&, const void*, page::PageState&, page::ViewOut&); }
FLV_VIEW(infopage) FLV_VIEW(statuspage) FLV_VIEW(inventorypage) FLV_VIEW(boardpage)
#undef FLV_VIEW

namespace
{
double g_now = 100.0; // the game's clock in this test: it runs on between the passes
double Now() { return g_now; }

// One page drawn in a pass after the shell's drawing, captured, written, replayed. `armed`: the recorder was on before (the
// `page texts` verb's case). Returns the scene and its list for the planted check.
template <class M>
void Trip(const char* id, const M& fixture, void (*view)(const page::ViewIn&, const void*, page::PageState&, page::ViewOut&), bool pad, bool armed,
          std::string& sceneOut, std::string& listOut, std::vector<pagescene::Item>* itemsOut = nullptr)
{
    const int Wi = 1280, Hi = 800;
    const float W = static_cast<float>(Wi), H = static_cast<float>(Hi);
    hudsize::Apply(hudsize::Normal, H, 100);
    const pagekit::Frame f = pagekit::Bounds(W, H, deckmode::SideW(), nullptr);
    page::ViewIn in{W, H, f.left, f.right, f.top, f.bottom};
    in.titleY = f.titleY, in.pageTop = 0.165f * H, in.pad = pad;
    in.laneY = deckmode::LaneTopH() * H, in.laneH = (deckmode::LaneBottomH() - deckmode::LaneTopH()) * H;
    in.laneMid = (deckmode::LaneTopH() + deckmode::LaneBottomH()) / 2 * H;
    page::PageState st;
    auto model = std::make_unique<M>(fixture);
    hud2kit::SetClock(Now);
    // two frames before: the marquees' table holds their clocks when the recorded one comes
    std::vector<hud2kit::Drawn> shellRec;
    for (int frame = 0; frame < 3; ++frame)
    {
        CHECK(hud2kit::Begin(kitlist::Device(), Wi, Hi, 20));
        skinkit::SetScreen(W, H);
        if (armed)
            shellRec.clear(), hud2kit::Record(&shellRec), hud2kit::RecordTag("strip.words");
        hud2kit::Rect(10, 10, 200, 30, 0xFF102030); // (the shell's drawing before the view: outside the slice)
        hud2kit::Text(20, 25, L"SHELL", 20, 0xFFFFFFFF);
        page::ViewOut out;
        if (frame < 2)
            view(in, model.get(), st, out);
        else
        {
            pagescene::Scene<M> s;
            s.head.page = id, s.head.mode = pagescene::ModeOf(&fixture), s.head.name = "test", s.head.list = std::string(id) + ".fldl.json";
            s.head.modelSchema = pagescene::ModelSchema<M>(), s.head.sceneSchema = pagescene::SceneSchema<M>(), s.head.walk = "test";
            s.in = in, s.state = st, s.model = *model;
            pagescene::Capture cap;
            cap.Begin(s.kit, static_cast<int>(kitlist::In().family), kitlist::In().glyphLook, textfit::g_floorH, skinkit::Px(1.0f));
            view(in, model.get(), st, out);
            fldl::Pass pass;
            std::vector<std::unique_ptr<fldl::Texture>> textures;
            std::string err;
            CHECK(cap.End(pass, textures, s.items, err));
            s.out.used = out.used;
            for (int i = 0; i < out.nHits; ++i)
                s.out.hits.push_back(out.hits[i]);
            fldl::Meta meta;
            meta.state = id, meta.priv = false;
            CHECK(fldl::ListJson(meta, nullptr, pass, {}, listOut, err));
            s.head.priv = false;
            sceneOut = hud2state::WriteAs(s);
            if (itemsOut)
                *itemsOut = s.items;
            CHECK(!s.kit.clock.empty() || !s.kit.marquees.empty() || std::string(id) != "inventory"); // (the inventory's long names run)
        }
        hud2kit::Text(20, 60, L"AFTER", 20, 0xFFFFFFFF); // (the shell's drawing after the view)
        if (armed)
            hud2kit::Record(nullptr);
        hud2kit::End();
        kitlist::Take();
        g_now += 0.25;
    }
    hud2kit::SetClock(nullptr);
    benchpages::Verdict v;
    benchpages::Replay(sceneOut, listOut, v);
    for (const std::string& l : v.lines)
        fprintf(stderr, "page_scene %s: %s\n", id, l.c_str());
    CHECK(v.ok && !v.partial && v.differences == 0);
}
// The nav map's furniture (navmap_record.h) as the game's recorder takes it (navskin.cpp DrawFull: the furniture drawn with its
// click box taped, the record amended with the answers) and as the bench draws it again (RecordView): equal; a tape one answer
// short is caught (ViewOut::used -1).
int NavHot(void*, const navlayout::Rect&, int id) { return id % 3 == 0 ? id : -1; }
void NavTrip(bool pad, bool layers)
{
    const int Wi = 1280, Hi = 800;
    const float W = static_cast<float>(Wi), H = static_cast<float>(Hi);
    hudsize::Apply(hudsize::Normal, H, 100);
    navscene::SceneIn in;
    in.W = W, in.H = H, in.side = 0.04f * W, in.panel = 0.3f * H, in.top = deckmode::EdgeH() * H;
    in.laneTopH = deckmode::LaneTopH(), in.laneBottomH = deckmode::LaneBottomH(), in.size = 0.022f * H, in.signH = hudsize::SignH(H);
    in.pad = pad, in.view = 1, in.inSpace = true, in.focus = pad && layers ? 13 : -1, in.layersOpen = !pad && layers, in.openLayersId = 11;
    in.hover = 3, in.system = L"SYSTEM", in.titleLeft = 0.04f * W, in.titleY = 0.07f * H, in.objective = L"Fly to the base.";
    in.route = {{L"1  BASE", L"12.3 K"}, {L"2  OTHER BASE", L"45.6 K"}};
    in.mission = {{2, L"CONTINUE", true, false}};
    in.card = true, in.selRead = true, in.selEdge = 0xFF808080u, in.selName = L"BASE", in.selHasId = true, in.selLine = L"FACTION  1.2 K";
    if (!pad)
        in.select = {{4, L"SET WAYPOINT", true, false}, {5, L"BEST PATH", false, false}};
    in.views[0] = {0, L"SYSTEM", false, true}, in.views[1] = {1, L"SIRIUS", true, false};
    for (int i = 0; i < 5; ++i)
        in.layers.push_back({12 + i, L"LAYER", true, i == 1});
    in.mouseX = W * 0.6f, in.mouseY = H * 0.4f, in.dt = 0.02f, in.hot = NavHot;
    navscene::SceneState st;
    st.panelH[0] = 0.2f * H; // (a plate mid-ease)
    hud2kit::SetClock(Now);
    CHECK(hud2kit::Begin(kitlist::Device(), Wi, Hi, 20));
    skinkit::SetScreen(W, H);
    hud2kit::Rect(10, 10, 200, 30, 0xFF102030); // (the shell's drawing before: outside the slice)
    pagescene::Scene<navscene::Record> s;
    s.head.page = navscene::kSceneId, s.head.name = "test", s.head.list = "navmap.fldl.json", s.head.walk = "test";
    s.head.modelSchema = pagescene::ModelSchema<navscene::Record>(), s.head.sceneSchema = pagescene::SceneSchema<navscene::Record>();
    s.in.W = W, s.in.H = H;
    navscene::ToRecord(in, st, s.model);
    navscene::Tape tape;
    tape.hot = in.hot, tape.ctx = in.hotCtx, tape.answers = &s.model.hot;
    in.hot = navscene::Tape::Hot, in.hotCtx = &tape;
    pagescene::Capture cap;
    cap.Begin(s.kit, static_cast<int>(kitlist::In().family), kitlist::In().glyphLook, textfit::g_floorH, skinkit::Px(1.0f));
    navscene::SceneOut so;
    navscene::Furniture(in, st, so);
    page::ViewOut out;
    navscene::ToViewOut(so, out);
    fldl::Pass pass;
    std::vector<std::unique_ptr<fldl::Texture>> textures;
    std::string err, list;
    CHECK(cap.End(pass, textures, s.items, err));
    for (int i = 0; i < out.nHits; ++i)
        s.out.hits.push_back(out.hits[i]);
    fldl::Meta meta;
    meta.state = navscene::kSceneId, meta.priv = false;
    CHECK(fldl::ListJson(meta, nullptr, pass, {}, list, err));
    s.head.priv = false;
    hud2kit::End();
    kitlist::Take();
    hud2kit::SetClock(nullptr);
    CHECK(!s.model.hot.empty() && out.nHits > 0 && !s.items.empty());
    const std::string scene = hud2state::WriteAs(s);
    benchpages::Verdict v;
    benchpages::Replay(scene, list, v);
    for (const std::string& l : v.lines)
        fprintf(stderr, "page_scene navmap: %s\n", l.c_str());
    CHECK(v.ok && !v.partial && v.differences == 0);
    // one answer short: the replay asks more than the tape holds
    s.model.hot.pop_back();
    benchpages::Verdict w;
    benchpages::Replay(hud2state::WriteAs(s), list, w);
    CHECK(w.ok && w.differences > 0);
}

// The NeuroNet strip (nnstrip_view.h) as nnstrip.cpp Draw records it (DrawStrip with its click box taped) and as the bench draws
// it again (StripView): equal, mid-slide and in place, both forms; a tape one answer short is caught.
int StripHot(void*, const navlayout::Rect&, int tab) { return tab + 2; }
void StripTrip(bool pad, float slide)
{
    const int Wi = 1280, Hi = 800;
    const float W = static_cast<float>(Wi), H = static_cast<float>(Hi);
    hudsize::Apply(hudsize::Normal, H, 100);
    nnstrip::StripScene sc;
    sc.W = W, sc.H = H, sc.side = deckmode::SideW(), sc.laneTop = deckmode::EdgeH(), sc.laneBottom = deckmode::EdgeH() + 0.04f, sc.floorH = 0.024f;
    sc.tabs = 5, sc.pad = pad, sc.bumperW = pad ? 20.0f : 0, sc.closeTop = deckmode::LaneTopH() * H, sc.closeBottom = deckmode::LaneBottomH() * H;
    sc.slide = slide, sc.tab = 2, sc.hover = 4, sc.docked = pad, sc.hotOn = true;
    hud2kit::SetClock(Now);
    CHECK(hud2kit::Begin(kitlist::Device(), Wi, Hi, 20));
    skinkit::SetScreen(W, H);
    hud2kit::Rect(10, 10, 200, 30, 0xFF102030); // (the shell's drawing before: outside the slice)
    pagescene::Scene<nnstrip::StripScene> s;
    s.head.page = nnstrip::kSceneId, s.head.name = "test", s.head.list = "nnstrip.fldl.json", s.head.walk = "test";
    s.head.modelSchema = pagescene::ModelSchema<nnstrip::StripScene>(), s.head.sceneSchema = pagescene::SceneSchema<nnstrip::StripScene>();
    s.in.W = W, s.in.H = H;
    s.model = sc;
    nnstrip::Tape tape;
    tape.hot = StripHot, tape.answers = &s.model.hot;
    pagescene::Capture cap;
    cap.Begin(s.kit, static_cast<int>(kitlist::In().family), kitlist::In().glyphLook, textfit::g_floorH, skinkit::Px(1.0f));
    nnstrip::StripDrawn d;
    nnstrip::DrawStrip(sc, nnstrip::Tape::Hot, &tape, d);
    page::ViewOut out;
    nnstrip::ToViewOut(d, out);
    fldl::Pass pass;
    std::vector<std::unique_ptr<fldl::Texture>> textures;
    std::string err, list;
    CHECK(cap.End(pass, textures, s.items, err));
    for (int i = 0; i < out.nHits; ++i)
        s.out.hits.push_back(out.hits[i]);
    fldl::Meta meta;
    meta.state = nnstrip::kSceneId, meta.priv = false;
    CHECK(fldl::ListJson(meta, nullptr, pass, {}, list, err));
    s.head.priv = false;
    hud2kit::End();
    if (pad)
        CHECK(d.outer.x0 < d.box.x0); // (the docked pad's View badge widens it)
    kitlist::Take();
    hud2kit::SetClock(nullptr);
    CHECK(s.model.hot.size() == (pad ? 5u : 6u) && !s.items.empty());
    benchpages::Verdict v;
    benchpages::Replay(hud2state::WriteAs(s), list, v);
    for (const std::string& l : v.lines)
        fprintf(stderr, "page_scene nnstrip: %s\n", l.c_str());
    CHECK(v.ok && !v.partial && v.differences == 0);
    s.model.hot.pop_back();
    benchpages::Verdict w;
    benchpages::Replay(hud2state::WriteAs(s), list, w);
    CHECK(w.ok && w.differences > 0);
}

// Three toy field lists for the schema id (hud2_state_io.h SchemaId): a member renamed, a member's kind changed, an array's length
struct ToyA { int n = 0; float x = 0; std::vector<page::Hit> hits; };
struct ToyB { int count = 0; float x = 0; std::vector<page::Hit> hits; };
struct ToyC { int n = 0; double x = 0; std::vector<page::Hit> hits; };
struct ToyD { int n[2] = {}; float x = 0; std::vector<page::Hit> hits; };
template <class V> void Fields(V& v, ToyA& t) { v("n", t.n), v("x", t.x), v("hits", t.hits); }
template <class V> void Fields(V& v, ToyB& t) { v("count", t.count), v("x", t.x), v("hits", t.hits); }
template <class V> void Fields(V& v, ToyC& t) { v("n", t.n), v("x", t.x), v("hits", t.hits); }
template <class V> void Fields(V& v, ToyD& t) { v("n", t.n), v("x", t.x), v("hits", t.hits); }
bool ms_differ()
{
    const std::string a = hud2state::SchemaId<ToyA>();
    bool ok = a.size() == 16 && a == hud2state::SchemaId<ToyA>();
    for (const std::string& o : {hud2state::SchemaId<ToyB>(), hud2state::SchemaId<ToyC>(), hud2state::SchemaId<ToyD>()})
        ok = ok && o != a;
    hud2state::Shape s; // (a vector's element is in the shape: the hit's own members)
    ToyA t;
    Fields(s, t);
    ok = ok && s.out.find("hits[]{x0:f4;") != std::string::npos;
    // every page's model and scene have their own ids
    ok = ok && pagescene::ModelSchema<statusscreen::Model>() != pagescene::ModelSchema<inventoryscreen::Model>();
    ok = ok && pagescene::SceneSchema<statusscreen::Model>() != pagescene::ModelSchema<statusscreen::Model>();
    if (!ok)
        fprintf(stderr, "page_scene schema: %s / %s\n", a.c_str(), s.out.c_str());
    return ok;
}
} // namespace

void Test_page_scene()
{
    std::string why;
    CHECK(kitlist::Open(kitlist::Source::Synthetic, L"", why) == 0);
    std::string scene, list;
    // STATUS: the Focus copied into the model (RF1); the list's room laid out by the view
    statusscreen::Model status;
    for (int i = 0; i < statusscreen::kStats; ++i)
        status.focus.head[i] = L"HEADING " + std::to_wstring(i), status.stat[i] = L"123,456";
    for (int i = 0; i < 30; ++i)
        status.reps.push_back({static_cast<u32>(i + 1), i, -0.9f + 0.06f * i, L"FACTION NUMBER " + std::to_wstring(i)});
    status.shown = status.reps, status.focus.list.count = 30, status.focus.list.sel = 12;
    for (bool pad : {true, false})
        for (bool armed : {false, true})
            Trip("status", status, statuspage::View, pad, armed, scene, list);
    // a scene with one value changed draws another picture: caught
    {
        const size_t at = scene.find("HEADING 3"); // (the focus's heading the view draws by its number)
        CHECK(at != std::string::npos);
        const std::string planted = std::string(scene).replace(at, 9, "HEADING X");
        benchpages::Verdict v;
        benchpages::Replay(planted, list, v);
        CHECK(v.ok && v.differences > 0);
    }
    // the origin (bench U4, audit 306_): a scene whose head names another schema id is OLD, never drawn or judged; one recorded
    // before the origin was named (its head's new members gone) is judged as before, not partial, and says so
    {
        const std::string ms = pagescene::ModelSchema<statusscreen::Model>();
        const size_t at = scene.find(ms);
        CHECK(at != std::string::npos);
        const std::string planted = std::string(scene).replace(at, ms.size(), std::string(ms.size(), '0'));
        benchpages::Verdict v;
        benchpages::Replay(planted, list, v);
        CHECK(v.old && !v.ok && !v.lines.empty() && v.lines[0].rfind("OLD: the model's schema", 0) == 0);
        const size_t from = scene.find(",\n  \"build_src\""), to = from == std::string::npos ? from : scene.find("\n }", from);
        CHECK(from != std::string::npos && to != std::string::npos);
        const std::string before = std::string(scene).erase(from, to - from);
        benchpages::Verdict w;
        benchpages::Replay(before, list, w);
        CHECK(w.ok && !w.old && !w.partial && w.differences == 0);
        bool said = false;
        for (const std::string& n : w.notes)
            said = said || n.find("origin not named") != std::string::npos;
        CHECK(said);
    }
    // the schema ids: one per field list, the same every time, another for another list
    CHECK(ms_differ());
    // INVENTORY: long names (marquees on the kit's clock and table), its Shown copied in, the cells it cuts
    inventoryscreen::Model inv;
    for (int i = 0; i < 9; ++i)
    {
        inventoryscreen::Item it;
        it.row = i, it.arch = static_cast<u32>(i + 1), it.id = static_cast<u16>(i + 1), it.mounted = i % 2 == 0, it.health = 0.5f, it.count = 3;
        it.name = L"A VERY LONG EQUIPMENT NAME THAT DOES NOT FIT ITS ROW AT ALL " + std::to_wstring(i);
        inv.shown.items.push_back(it);
        inv.gunLine.push_back(L"HULL 1234/S  SHIELD 1234/S  RANGE 1234 M");
    }
    inv.shown.list.count = 9;
    for (int i = 0; i < 5; ++i)
        inv.shown.filterWord[i] = L"FILTER " + std::to_wstring(i);
    inv.root = 1, inv.visible = true, inv.ship = L"SHIP", inv.credits = 12345, inv.cargo = true, inv.used = 3, inv.cap = 50;
    for (bool pad : {true, false})
        Trip("inventory", inv, inventorypage::View, pad, false, scene, list);
    // The list the runtime keeps past the view (issue 58: the rows' models sent under the next pass from the list as the page's
    // input left it; audit 296_ VERIFIER F2). The view hands its model's copy, which is refreshed only right before the view: the
    // page's Drawn (inventory_page.cpp) points it at the live kept list with page::KeepLive. Held here: the view hands exactly
    // the model's list (else that Drawn would miss it and the runtime would keep a copy one frame old), and KeepLive leaves no
    // kept list inside the model.
    {
        const int Wi = 1280, Hi = 800;
        const float W = static_cast<float>(Wi), H = static_cast<float>(Hi);
        hudsize::Apply(hudsize::Normal, H, 100);
        const pagekit::Frame f = pagekit::Bounds(W, H, deckmode::SideW(), nullptr);
        page::ViewIn in{W, H, f.left, f.right, f.top, f.bottom};
        in.titleY = f.titleY, in.pageTop = 0.165f * H, in.pad = true;
        auto model = std::make_unique<inventoryscreen::Model>(inv);
        page::PageState st;
        page::ViewOut out;
        CHECK(hud2kit::Begin(kitlist::Device(), Wi, Hi, 20));
        skinkit::SetScreen(W, H);
        inventorypage::View(in, model.get(), st, out);
        hud2kit::End();
        kitlist::Take();
        CHECK(out.nLists == 1 && out.lists[0].atSend && out.lists[0].list == &model->shown.list);
        const screens::List live = model->shown.list;
        CHECK(page::KeepLive(out, &model->shown.list, &live) == 1 && out.lists[0].list == &live);
        const char* const at = reinterpret_cast<const char*>(out.lists[0].list), *const m0 = reinterpret_cast<const char*>(model.get());
        CHECK(at < m0 || at >= m0 + sizeof(inventoryscreen::Model));
        CHECK(page::KeepLive(out, &model->shown.list, &live) == 0); // (pointed once: nothing of the model's left)
    }
    // the news: the ticker's offset copied in (RF1), its text clipped (TextClipped's 'C' items)
    boardscreen::Model news;
    news.mode = boardscreen::kNews, news.sel = 0, news.headline = L"HEADLINE";
    for (boardscreen::Row& r : news.rows)
        r.box = true, r.headline = L"A STORY";
    news.tickerText = L"GOOD 123   ---   OTHER GOOD 456   ---   ", news.ticker = 37.5f;
    std::vector<pagescene::Item> items;
    Trip("news", news, boardpage::View, false, false, scene, list, &items);
    int clipped = 0;
    for (const pagescene::Item& it : items)
        clipped += it.kind == 'T' && it.cut == 'C';
    CHECK(clipped >= 1);
    // INFO: its body is TextClipped's, its layout a static of the view (laid out again on the bench)
    infobody::Model info;
    info.body.kase = infobody::Case::Space, info.body.title = L"TITLE";
    inforules::Para p;
    p.runs.push_back({L"Some text of the game's card that wraps over a few lines in the page's column, word by word.", 0, false});
    info.body.paras = {p, p};
    items.clear();
    Trip("info", info, infopage::View, true, false, scene, list, &items);
    clipped = 0;
    for (const pagescene::Item& it : items)
        clipped += it.kind == 'T' && it.cut == 'C';
    CHECK(clipped >= 2);
    // the nav map's furniture
    for (bool pad : {true, false})
        for (bool layers : {false, true})
            NavTrip(pad, layers);
    // the NeuroNet strip
    for (bool pad : {true, false})
        for (float slide : {0.4f, 1.0f})
            StripTrip(pad, slide);
}
