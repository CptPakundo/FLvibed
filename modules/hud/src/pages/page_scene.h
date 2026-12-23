// FLvibed - a page's scene (audit 296_ RF2; 267_ section 2.2): one frame of one HUD 2 page view as the design bench draws it
// again with no game. A scene holds what the view was given (ViewIn, its PageState, its model by the model's field list,
// core\game\screens\model_fields.h), what the kit's pass gave it (the text size, the alpha and offset, the text floor, the
// glyph family and look, the characters the atlases had gained, the marquees' clocks and table, the recorder's tag), and what
// it gave back (its hit boxes, the items the kit's recorder took); beside it, the view's own slice of the pass as a display
// list (fldl/0). What the shell drew round the view, and what the game draws through its holes, are named as holes: "drawn by
// the shell, not judged". The game writes scenes (pages\page_record.cpp, the verb `page scene`); the bench reads and replays
// them (tools\bench\plugins\hud2_pages.cpp, `flbench pages`). Game-free: written and read by hud2_state_io.h's writer and
// reader (`flpage/0`, UTF-8 JSON). Capture is the one piece both sides share around a view call (the game's recorder and the
// unit test, tests\unit\page_scene_test.cpp): it takes the kit's state before, the view's slice and items after.
#pragma once
#include "page_view.h"
#include "../hud2_state_io.h"
#include "../navmap_record.h"
#include "../nnstrip_view.h"
#include "game/screens/model_fields.h"
#include "ui/hud2_kit_fldl.h"

#include <memory>
#include <string>
#include <vector>

// ---- what a view is given and gives back, as fields
namespace page
{
template <class V> void Fields(V& v, Holes& x) { v("r", x.r), v("n", x.n); }
template <class V> void Fields(V& v, ViewIn::LaneShare& x)
{
    v("on", x.on), v("left", x.left), v("right", x.right), v("need", x.need), v("need_min", x.needMin), v("need_least", x.needLeast);
    v("line_top", x.lineTop);
    v.note(x.drawn); // (the recorder's list while the view draws: a scene with the lane shared is not recorded, page_record.cpp)
    v("words", x.words), v("least", x.least);
}
template <class V> void Fields(V& v, ViewIn::Sent& x) { v("window", x.window), v("first", x.first), v("n", x.n), v("mesh_of", x.meshOf); }
template <class V> void Fields(V& v, ViewIn& x)
{
    v("W", x.W), v("H", x.H), v("x0", x.x0), v("x1", x.x1), v("top", x.top), v("bottom", x.bottom), v("hover", x.hover);
    v("title_y", x.titleY), v("page_top", x.pageTop), v("pad", x.pad), v("lane_y", x.laneY), v("lane_h", x.laneH);
    v("lane_mid", x.laneMid), v("lane_taken", x.laneTaken), v("share", x.share), v("holes", x.holes), v("text", x.text);
    v("text_ok", x.textOk), v("text_ready", x.textReady), v("sent", x.sent);
}
template <class V> void Fields(V& v, PageState& x) { v("first", x.first), v("room", x.room), v("scrolls", x.scrolls), v("wrap_w", x.wrapW); }
template <class V> void Fields(V& v, Hit& x)
{
    v("x0", x.x0), v("y0", x.y0), v("x1", x.x1), v("y1", x.y1), v("action", x.action), v("arg", x.arg);
}
} // namespace page

namespace pagescene
{
constexpr const char* kSchema = "flpage/0";

// One item of the kit's recorder (hud2_kit.h Drawn) as text: what the layout checks read, compared with the bench's own.
struct Item
{
    int kind = 0; // the recorder's letter ('T' text, 'P' plate, ...)
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0, size = 0, alpha = 0;
    std::wstring text;
    int cut = 0; // 'E', 'M', 'C' or 0
    std::string tag;
    int unit = 0, allow = 0;
    std::string allowOwner;
};
// What the shell drew round the view or the game draws through it: named, never judged.
struct Hole
{
    std::string kind;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
// The kit's pass as the view found it.
struct Kit
{
    int sw = 0, sh = 0, textPx = 0; // the pass's size, the kit's text size (hud2kit::TextPx, after Begin's floor)
    float alpha = 1, ox = 0, oy = 0; // hud2kit::Alpha, the offset
    float floorH = 0;               // textfit::g_floorH (hud_size)
    float skinH = 0;                // skinkit's screen height (skinkit::Px(1))
    int family = 0, glyphLook = 0;  // glyphs::Current, the glyph_look setting (the kit's plain glyph forms read them)
    bool icons = false;             // the icon atlas stands
    std::wstring extra;             // the characters the atlases gained (hud2kit::AddedChars): seeded before a replay's pass
    unsigned passes = 0;            // the passes the kit had ended (the marquees' `seen` counts them)
    std::vector<hud2state::MarqueeEntry> marquees; // the marquee table in force, sorted by key
    std::vector<double> clock;      // the clock's answers the view asked, in order (a tape: a replay that asks more or fewer fails)
    std::string tag;                // the recorder's tag in force when the view began
    bool ownRecord = false;         // the recorder was off: the capture armed it for the view (the tag then starts empty)
};
struct Out
{
    float used = 0;
    std::vector<page::Hit> hits;
};
struct Head
{
    bool priv = true;     // the private marker (tools\build\private_check.py): the game's names and text
    std::string build;    // the build that recorded it
    std::string page;     // the page's id (pagelist), e.g. "inventory"
    int mode = 0;         // the dealer's mode (market) or the board's (jobs / news); 0 elsewhere
    std::string name;     // the scene's name (the recording's)
    unsigned index = 0;   // its number in the recording
    std::string list;     // the display list beside it (fldl/0: the view's slice of the pass)
    std::string listHash; // FNV-1a 64 of the list file's bytes
    // Its origin (bench U4, audit 306_; 267_ 3.2), so a scene is never taken for one of another install, build or field list.
    // The game's own: the build's source state, the exe's size and FNV-1a 64, the time, the two schema ids (SchemaId). The walk's
    // (`page scene take`): the walk and its step (the walk's record key), its run, the game target, the save it stood on.
    std::string buildSrc;    // FLvibed.build.txt's second word: "src:clean" or what the build says else
    unsigned exeBytes = 0;   // Freelancer.exe's size
    std::string exeHash;     // Freelancer.exe's FNV-1a 64
    std::string recorded;    // UTC, ISO 8601
    std::string modelSchema; // SchemaId of the page's model
    std::string sceneSchema; // SchemaId of the whole scene (this head, the kit, the view's in and out, the model)
    std::string walk, step, run, target, save;
};
template <class M> struct Scene
{
    Head head;
    Kit kit;
    page::ViewIn in;
    page::PageState state;
    M model;
    Out out;
    std::vector<Item> items;
    std::vector<Hole> holes;
};

template <class V> void Fields(V& v, Item& x)
{
    v("kind", x.kind), v("x0", x.x0), v("y0", x.y0), v("x1", x.x1), v("y1", x.y1), v("size", x.size), v("alpha", x.alpha);
    v("text", x.text), v("cut", x.cut), v("tag", x.tag), v("unit", x.unit), v("allow", x.allow), v("allow_owner", x.allowOwner);
}
template <class V> void Fields(V& v, Hole& x) { v("kind", x.kind), v("x0", x.x0), v("y0", x.y0), v("x1", x.x1), v("y1", x.y1); }
template <class V> void Fields(V& v, Kit& x)
{
    v("sw", x.sw), v("sh", x.sh), v("text_px", x.textPx), v("alpha", x.alpha), v("ox", x.ox), v("oy", x.oy), v("floor_h", x.floorH);
    v("skin_h", x.skinH), v("family", x.family), v("glyph_look", x.glyphLook), v("icons", x.icons), v("extra", x.extra);
    v("passes", x.passes), v("marquees", x.marquees), v("clock", x.clock), v("tag", x.tag), v("own_record", x.ownRecord);
}
template <class V> void Fields(V& v, Out& x) { v("used", x.used), v("hits", x.hits); }
// The file: the schema and the privacy first (as hud2_state_io.h StateDoc).
template <class V> void Fields(V& v, Head& x)
{
    std::string schema = kSchema, privacy = x.priv ? hud2state::PrivateMarker() : "public";
    v.note(x.priv);
    if constexpr (V::kFills)
        x.priv = !x.priv;
    else
    {
        v("schema", schema), v("privacy", privacy);
        if constexpr (V::kSets)
        {
            if (schema != kSchema)
                v.fail("schema", "not flpage/0");
            if (privacy != "public" && privacy != hud2state::PrivateMarker())
                v.fail("privacy", "neither public nor the private marker");
            x.priv = privacy != "public";
        }
    }
    v("build", x.build), v("page", x.page), v("mode", x.mode), v("name", x.name), v("index", x.index), v("list", x.list);
    v("list_hash", x.listHash), v("build_src", x.buildSrc), v("exe_bytes", x.exeBytes), v("exe_hash", x.exeHash), v("recorded", x.recorded);
    v("model_schema", x.modelSchema), v("scene_schema", x.sceneSchema), v("walk", x.walk), v("step", x.step), v("run", x.run);
    v("target", x.target), v("save", x.save);
}
template <class V, class M> void Fields(V& v, Scene<M>& x)
{
    v("head", x.head), v("kit", x.kit), v("view_in", x.in), v("state", x.state), v("model", x.model), v("out", x.out);
    v("items", x.items), v("holes", x.holes);
}

// The model each page's view draws (its PageDesc's ModelOps::size), by the page's id: f(static_cast<M*>(nullptr)) for
// its type. False: a page whose scene is not recorded (the chat window, the menus' and multiplayer's hosted pages, whose views draw nothing).
// The ids are each page's kId; "navmap" and "nnstrip" are no pages: the full-screen nav map's furniture (navmap_record.h) and the NeuroNet strip
// (nnstrip_view.h), drawn by the bench as views.
template <class F> bool WithModel(const std::string& page, F&& f)
{
    if (page == "jobs" || page == "news")
        f(static_cast<boardscreen::Model*>(nullptr));
    else if (page == "info")
        f(static_cast<infobody::Model*>(nullptr));
    else if (page == "log")
        f(static_cast<mlogscreen::Model*>(nullptr));
    else if (page == "death")
        f(static_cast<mlogscreen::DeathModel*>(nullptr));
    else if (page == "inventory")
        f(static_cast<inventoryscreen::Model*>(nullptr));
    else if (page == "market")
        f(static_cast<marketscreen::Model*>(nullptr));
    else if (page == "prices")
        f(static_cast<pricesscreen::Model*>(nullptr));
    else if (page == "repair")
        f(static_cast<repairscreen::Model*>(nullptr));
    else if (page == "shiptrade")
        f(static_cast<shiptradescreen::Model*>(nullptr));
    else if (page == "status")
        f(static_cast<statusscreen::Model*>(nullptr));
    else if (page == navscene::kSceneId)
        f(static_cast<navscene::Record*>(nullptr));
    else if (page == nnstrip::kSceneId)
        f(static_cast<nnstrip::StripScene*>(nullptr));
    else
        return false;
    return true;
}
// The two schema ids of a page's scene with model M (Head's model_schema, scene_schema): what the recorder writes and what the
// bench's replay compares a scene's head with (a scene of another field list is OLD there, never judged).
template <class M> std::string ModelSchema() { return hud2state::SchemaId<M>(); }
template <class M> std::string SceneSchema() { return hud2state::SchemaId<Scene<M>>(); }
// The mode a model carries (the market's three, the board's two), for the scene's head and its name.
inline int ModeOf(const void*) { return 0; }
inline int ModeOf(const boardscreen::Model* m) { return m->mode; }
inline int ModeOf(const marketscreen::Model* m) { return m->mode; }

// Around one view call (the game's recorder, the unit test): Begin before the view, End after it. Begin takes the kit's pass as
// the view finds it and puts the marquees' clock on a tape; End takes the view's slice of every layer, its items, and gives the
// kit back its clock and recorder. Nothing drawn changes: the clock answers as it would, the recorder only adds records.
class Capture
{
public:
    // `family`, `glyphLook`, `floorH`, `skinH`: the host's reads the kit and the skin make (the caller's: the game's or a test's).
    void Begin(Kit& kit, int family, int glyphLook, float floorH, float skinH)
    {
        kit_ = &kit;
        const hud2kit::OpenPass p = hud2kit::PassNow();
        for (int li = 0; li < hud2kit::LCount; ++li)
            before_[li] = p.layers[li].v.size();
        const hud2kit::PassState s = hud2kit::StateNow();
        kit.sw = p.sw, kit.sh = p.sh, kit.textPx = hud2kit::TextPx(), kit.alpha = hud2kit::Alpha(), kit.ox = s.ox, kit.oy = s.oy;
        kit.floorH = floorH, kit.skinH = skinH, kit.family = family, kit.glyphLook = glyphLook, kit.icons = s.icons;
        kit.extra = hud2kit::AddedChars(), kit.passes = s.passes, kit.tag = s.tag ? s.tag : "";
        kit.marquees.clear();
        if (s.marquees)
            for (const auto& e : s.marquees->clocks)
                kit.marquees.push_back({e.first, e.second});
        std::sort(kit.marquees.begin(), kit.marquees.end(), [](const hud2state::MarqueeEntry& a, const hud2state::MarqueeEntry& b) { return a.key < b.key; });
        kit.clock.clear();
        clockWas_ = s.clock;
        Taping() = this;
        hud2kit::SetClock(Taped);
        list_ = hud2kit::Recording();
        kit.ownRecord = !list_;
        if (!list_)
            own_.clear(), hud2kit::Record(&own_), list_ = &own_, kit.tag.clear(); // (Record starts its tag empty)
        itemsBefore_ = list_->size();
    }
    // The view's slice of the open pass into `pass` (its textures described into `textures`), its items into `items`. False with
    // `error`: a layer whose texture the kit's back end does not know.
    bool End(fldl::Pass& pass, std::vector<std::unique_ptr<fldl::Texture>>& textures, std::vector<Item>& items, std::string& error)
    {
        hud2kit::SetClock(clockWas_);
        Taping() = nullptr;
        items.clear();
        for (size_t i = itemsBefore_; i < list_->size(); ++i)
        {
            const hud2kit::Drawn& d = (*list_)[i];
            Item it;
            it.kind = d.kind, it.x0 = d.x0, it.y0 = d.y0, it.x1 = d.x1, it.y1 = d.y1, it.size = d.size, it.alpha = d.alpha, it.text = d.text;
            it.cut = d.cut, it.tag = d.tag ? d.tag : "", it.unit = d.unit, it.allow = d.allow, it.allowOwner = d.allowOwner ? d.allowOwner : "";
            items.push_back(std::move(it));
        }
        if (kit_->ownRecord)
            hud2kit::Record(nullptr), own_.clear();
        if (!fldl::CopyOpenPass(pass, textures, error))
            return false;
        for (int li = 0; li < hud2kit::LCount; ++li)
        {
            std::vector<hud2kit::Vertex>& v = pass.v[li];
            v.erase(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(std::min(before_[li], v.size())));
        }
        pass.marks.clear();
        return true;
    }

private:
    static Capture*& Taping()
    {
        static Capture* on = nullptr; // (the capture whose tape the kit's clock feeds; one view at a time, on the game's thread)
        return on;
    }
    static double Taped()
    {
        Capture* c = Taping();
        const double t = c && c->clockWas_ ? c->clockWas_() : 0;
        if (c)
            c->kit_->clock.push_back(t);
        return t;
    }
    Kit* kit_ = nullptr;
    size_t before_[hud2kit::LCount] = {};
    size_t itemsBefore_ = 0;
    std::vector<hud2kit::Drawn>* list_ = nullptr;
    std::vector<hud2kit::Drawn> own_;
    double (*clockWas_)() = nullptr;
};
} // namespace pagescene

// The scene's own pins (core\fields.h; FLVIBED_STATE_PINS=1 fltest prints them: tests\unit\hud2_state_test.cpp page_models).
FLV_FIELDS_PIN(page::Holes, 260, 65);
FLV_FIELDS_PIN(page::ViewIn::LaneShare, FLV_ARCH_SIZE(36, 48), 10);
FLV_FIELDS_PIN(page::ViewIn::Sent, 32, 8);
FLV_FIELDS_PIN(page::ViewIn, FLV_ARCH_SIZE(436, 448), 24);
FLV_FIELDS_PIN(page::PageState, 16, 4);
FLV_FIELDS_PIN(page::Hit, 24, 6);
FLV_FIELDS_PIN(pagescene::Item, FLV_ARCH_SIZE(112, 144), 13);
FLV_FIELDS_PIN(pagescene::Hole, FLV_ARCH_SIZE(40, 48), 5);
FLV_FIELDS_PIN(pagescene::Kit, FLV_ARCH_SIZE(124, 176), 17);
FLV_FIELDS_PIN(pagescene::Out, FLV_ARCH_SIZE(16, 32), 2);
FLV_FIELDS_PIN(pagescene::Head, FLV_ARCH_SIZE(376, 512), 19);
