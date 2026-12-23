// HUD 2's ONE list of the install's pictures (FrameIn::pictures): whoever reads a picture puts it under an id of its own
// slot, so no caller hands a list of its own over another's. The slots are ranges of ids: the supplies, the own ship's outline,
// the warnings' marks, the host's own textures (the comm head), the items' (one id a model file, whoever shows it:
// the docked pages' rows and cards). A picture put again under its id stands in for the one before; its `key`, what it
// holds, tells the atlas and the kept blocks so (h2_paint.cpp PictureUv, h2_frame.cpp's block keys).
// The game keeps one (h2_pics.h), the bench one (tools\bench\flight\host.cpp). Part of HUD 2's game-free core (tools\test\module_lint.py
// BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_model.h"
#include "h2_paint.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace h2
{
struct PicSlot
{
    int first, last;
    const char* name;
};
constexpr PicSlot kPicSupply = {1, 4, "supply"};      // nanobots, batteries, countermeasures, mines (Supplies' order)
constexpr PicSlot kPicShip = {5, 5, "ship"};          // the own ship's outline (the arch's circle)
constexpr PicSlot kPicSaved = {6, 6, "saved ship"};   // the ship of the save in hand (h2_shipcard.h)
constexpr PicSlot kPicWarning ={21, 29, "warning"};  // h2_gauge.h AlertArt (edges.tsv names them by number)
constexpr PicSlot kPicFilter = {30, 34, "filter"};    // the contact list's filter buttons' icons, in ListFilter's order (h2_panels_list.cpp ListTabs)
constexpr PicSlot kPicHost = {100, 999, "host"};      // the host's own textures (h2_comm.h: the comm head)
constexpr PicSlot kPicItem = {1000, 9999, "item"};    // an item's picture: PictureList::ItemId
constexpr PicSlot kPicShape = {10000, 19999, "shape"}; // a contact's icon: a mark for each ThingKind, then an outline from above for each archetype (ShapeId)
constexpr int kShapeMarks = 16; // (the ids kept for the marks)
constexpr PicSlot kPicIcon = {20000, 20999, "icon"}; // a button's picture as the game draws it (h2_picread.h GameIcon): PictureList::IconId
constexpr PicSlot kPicSlots[] = {kPicSupply, kPicShip, kPicSaved, kPicWarning, kPicFilter, kPicHost, kPicItem, kPicShape, kPicIcon};
// what a button's picture says it is of (Picture::of): its path, but for case, as a number (never 0), so a drawer finds it by
// the path its model names (h2_frame.h IconPicture) whatever id the host gave it
inline uint32_t IconKey(const std::string& path)
{
    uint32_t k = 2166136261u;
    for (const char c : path)
        k = (k ^ static_cast<uint8_t>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c)) * 16777619u;
    return k ? k : 1;
}
// `f(path)` for every button picture's path the model names (a path twice: twice; the hosts read each once: h2_pics.cpp Icons,
// the bench's InstallPictures). Nothing allocated: asked every frame
template <class F> void EachIconPath(const Model& m, F f)
{
    for (const Maneuver& a : m.edges.maneuvers)
        for (const Fact<std::string>* p : {&a.icon, &a.gray})
            if (p->Has() && !p->v.empty())
                f(p->v);
    for (const ModWarning& a : m.edges.mods)
        if (a.icon.Has() && !a.icon.v.empty())
            f(a.icon.v);
    for (const ShortNote& a : m.edges.notes)
        if (a.icon.Has() && !a.icon.v.empty())
            f(a.icon.v);
    for (const NnWindow& a : m.edges.nn.windows)
        if (a.icon.Has() && !a.icon.v.empty())
            f(a.icon.v);
    for (const LbEntry& a : m.pad.entries)
        if (a.icon.Has() && !a.icon.v.empty())
            f(a.icon.v);
    auto tabs = [&](const std::vector<WinTab>& all) {
        for (const WinTab& t : all)
            if (!t.icon.empty())
                f(t.icon);
    };
    for (const Window& w : m.windows)
    {
        tabs(w.tabs);
        for (const WinList& l : w.lists)
            tabs(l.tabs);
    }
}
// the id of a slot's i-th picture; 0 (no picture) outside the slot
constexpr int PicId(const PicSlot& s, int i = 0) { return i >= 0 && i <= s.last - s.first ? s.first + i : 0; }
// the host's own textures by id (ElementOut::hostTex): the speaker's head (h2_comm.h), the live ships' (h2_shipcell.h ShipPics)
constexpr int kHostHead = PicId(kPicHost, 0), kHostShips = PicId(kPicHost, 1), kHostHeadGone = PicId(kPicHost, 2); // (the last: the head before that one, going as it comes)
constexpr const PicSlot* PicSlotOf(int id)
{
    for (const PicSlot& s : kPicSlots)
        if (id >= s.first && id <= s.last)
            return &s;
    return nullptr;
}

class PictureList
{
  public:
    static bool Sound(const Picture& p) { return p.n > 0 && p.argb.size() == static_cast<size_t>(p.n) * p.n; } // (a square picture, whole)
    // a picture under its id (its key made here from its texels); false: the id is in no slot, or no square picture
    bool Put(int id, Picture&& p)
    {
        if (!PicSlotOf(id) || !Sound(p))
            return false;
        uint64_t k = 14695981039346656037ull;
        for (uint32_t c : p.argb)
            k = (k ^ c) * 1099511628211ull;
        p.key = k ? k : 1;
        for (auto& a : all_)
            if (a.first == id)
                return a.second = std::move(p), true;
        all_.push_back({id, std::move(p)});
        return true;
    }
    void Drop(int id)
    {
        for (size_t i = 0; i < all_.size(); ++i)
            if (all_[i].first == id)
                return void(all_.erase(all_.begin() + static_cast<std::ptrdiff_t>(i)));
    }
    // the id of an item's model file, given at its first ask (`fresh`: now, its picture still to be read); 0: the slot is full
    int ItemId(const std::string& file, bool* fresh = nullptr)
    {
        if (fresh)
            *fresh = false;
        for (size_t i = 0; i < files_.size(); ++i)
            if (files_[i] == file)
                return PicId(kPicItem, static_cast<int>(i));
        const int id = PicId(kPicItem, static_cast<int>(files_.size()));
        if (id)
        {
            files_.push_back(file);
            if (fresh)
                *fresh = true;
        }
        return id;
    }
    // the model file an item's id stands for; "": no id given yet
    std::string FileOf(int id) const
    {
        const int i = id - kPicItem.first;
        return i >= 0 && i < static_cast<int>(files_.size()) ? files_[static_cast<size_t>(i)] : std::string();
    }
    // the id of an archetype's outline from above, given at its first ask, as ItemId; the picture put under it says whose it is (Picture::of)
    int ShapeId(uint32_t arch, bool* fresh = nullptr)
    {
        size_t i = 0;
        while (i < archs_.size() && archs_[i] != arch)
            ++i;
        const int id = PicId(kPicShape, kShapeMarks + static_cast<int>(i));
        if (fresh)
            *fresh = id && i == archs_.size();
        if (id && i == archs_.size())
            archs_.push_back(arch);
        return id;
    }
    // the id of a button's picture by its path (h2_picread.h GameIcon: the file under the install's folder), given at its first
    // ask as ItemId; 0: the slot is full
    int IconId(const std::string& path, bool* fresh = nullptr)
    {
        size_t i = 0;
        while (i < icons_.size() && icons_[i] != path)
            ++i;
        const int id = PicId(kPicIcon, static_cast<int>(i));
        if (fresh)
            *fresh = id && i == icons_.size();
        if (id && i == icons_.size())
            icons_.push_back(path);
        return id;
    }
    // the path an icon's id stands for; "": no id given yet
    std::string IconOf(int id) const
    {
        const int i = id - kPicIcon.first;
        return i >= 0 && i < static_cast<int>(icons_.size()) ? icons_[static_cast<size_t>(i)] : std::string();
    }
    const std::vector<std::pair<int, Picture>>& All() const { return all_; }
    void Clear() { all_.clear(), files_.clear(), archs_.clear(), icons_.clear(); }

  private:
    std::vector<std::pair<int, Picture>> all_;
    std::vector<std::string> files_;
    std::vector<std::string> icons_;
    std::vector<uint32_t> archs_;
};
// A contact's icon where no model gives one (kPicShape's first ids, by h2_model.h ThingKind): a plain mark a kind, white on nothing,
// `n` texels square with its drawing on the inner `in` (Picture::lit)
inline bool ThingPicture(int kind, Picture& out, int n = 64, int in = 48)
{
    // whether a point of the drawing is in the mark: x right, y down, both -1..1
    const auto inside = [kind](float x, float y) {
        const float r = std::sqrt(x * x + y * y), ax = std::fabs(x), ay = std::fabs(y);
        switch (kind)
        {
        case kThingShip: return y >= -0.95f && ax <= (y + 0.95f) * 0.42f && y <= 0.85f - 0.45f * std::max(0.0f, 1 - ax / 0.45f); // a dart, its nose up
        case kThingStation: return r < 0.34f || (ax < 0.13f && ay < 0.95f) || (ay < 0.13f && ax < 0.95f) || (r > 0.66f && r < 0.84f); // a hub, arms, a ring
        case kThingPlanet: return r < 0.72f || (std::fabs(y + 0.35f * x) < 0.07f && ax < 0.98f); // a ball and its ring
        case kThingGate: return r > 0.62f && r < 0.92f;                                          // a ring
        case kThingLane: return (ax > 0.52f && ax < 0.8f && ay < 0.85f) || (ay < 0.11f && ax < 0.3f); // two posts, the way between them
        case kThingLoot: return ax < 0.62f && ay < 0.62f && !(ay < 0.1f && ax > 0.16f);          // a crate, its band
        }
        return false;
    };
    constexpr int kOver = 4;
    out = Picture(), out.n = n, out.lit = static_cast<float>(in) / static_cast<float>(n), out.argb.assign(static_cast<size_t>(n) * n, 0xFF000000u);
    bool any = false;
    for (int y = 0; y < in; ++y)
        for (int x = 0; x < in; ++x)
        {
            uint32_t hits = 0;
            for (int s = 0; s < kOver * kOver; ++s)
                hits += inside((static_cast<float>(x) + (static_cast<float>(s % kOver) + 0.5f) / kOver) * 2 / static_cast<float>(in) - 1,
                               (static_cast<float>(y) + (static_cast<float>(s / kOver) + 0.5f) / kOver) * 2 / static_cast<float>(in) - 1);
            any = any || hits;
            out.argb[static_cast<size_t>(y + (n - in) / 2) * n + x + (n - in) / 2] = 0xFF000000u | (hits * 255 / (kOver * kOver)) * 0x010101u;
        }
    return any;
}
} // namespace h2
