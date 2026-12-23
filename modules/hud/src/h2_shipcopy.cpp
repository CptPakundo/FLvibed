// The docked own ship as a model of ours (h2_shipcopy.h).
#include "h2_shipcopy.h"

#include "game/baseinfo.h"
#include "game/dealers.h"
#include "game/flhash.h"
#include "h2_pics.h"
#include "log.h"

#include <algorithm>
#include <cstring>

namespace h2shipcopy
{
namespace
{
struct Pose // by rows, and the place
{
    float r[9], p[3];
};
Pose Of(const shipshape::Mount& m)
{
    Pose o;
    memcpy(o.r, m.turn, sizeof o.r), memcpy(o.p, m.at.v, sizeof o.p);
    return o;
}
// `on`, then back along `by`: where a thing stands whose own point `by` lies on the ship's point `on`
Pose Hung(const Pose& on, const Pose& by)
{
    Pose o;
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            o.r[r * 3 + c] = on.r[r * 3] * by.r[c * 3] + on.r[r * 3 + 1] * by.r[c * 3 + 1] + on.r[r * 3 + 2] * by.r[c * 3 + 2];
    for (int r = 0; r < 3; ++r)
        o.p[r] = on.p[r] - (o.r[r * 3] * by.p[0] + o.r[r * 3 + 1] * by.p[1] + o.r[r * 3 + 2] * by.p[2]);
    return o;
}
const shipshape::Mount* Named(const h2::ShipLines& l, u32 name)
{
    for (const shipshape::Mount& m : l.mounts)
        if (name && m.name == name)
            return &m;
    return nullptr;
}
std::string UnderData(std::string file) // (the engine's loader names a file from DATA on)
{
    if (file.size() > 5 && _strnicmp(file.c_str(), "data\\", 5) == 0)
        file.erase(0, 5);
    return file;
}
} // namespace

void Copy::Free()
{
    for (size_t i = holders_.size(); i-- > 0;) // (the models before the material files they are drawn with)
        modelslot::HolderFree(holders_[i]->at);
    holders_.clear(), things_.clear();
}

void Copy::Frame()
{
    if (modelslot::WorldChanged(world_))
        Free(), of_.clear(), why_ = nullptr;
}

const char* Copy::Step(const modelslot::Engine& e, bool& waits)
{
    waits = false;
    const u32 ship = dealers::ShipArch();
    if (!ship)
        return Free(), of_.clear(), "the player has no ship";
    struct On
    {
        u32 arch, place;
    };
    std::vector<On> on;
    std::string of = std::to_string(ship);
    for (const dealers::Desc& d : dealers::Held())
        if (d.mounted && !d.hp.empty())
            on.push_back({d.arch, flhash::CreateId(d.hp)}), of += " " + std::to_string(d.arch) + "@" + std::to_string(on.back().place);
    if (of != of_)
        Free(), of_.clear(), why_ = nullptr;
    if (!of_.empty())
        return why_;
    // their files as the worker read them (the lines' own reader: h2pics::Lines), every one before any is loaded
    const std::shared_ptr<const h2::ShipLines> hull = h2pics::Lines(shipshape::Kind::Ship, ship);
    std::vector<std::shared_ptr<const h2::ShipLines>> its;
    waits = !hull;
    for (const On& q : on)
        its.push_back(h2pics::Lines(shipshape::Kind::Mounted, q.arch)), waits = waits || !its.back();
    if (waits)
        return "its files are being read";
    of_ = of;
    // the material files of them all, each once: a room that shows no ship has not loaded the ship's
    std::vector<std::string> files = baseinfo::MaterialFiles(ship, true);
    for (const On& q : on)
        for (std::string& f : baseinfo::MaterialFiles(q.arch, false))
            files.push_back(std::move(f));
    std::sort(files.begin(), files.end());
    files.erase(std::unique(files.begin(), files.end()), files.end());
    for (const std::string& f : files)
    {
        holders_.push_back(std::make_unique<Holder>());
        if (!modelslot::HolderMaterials(holders_.back()->at, f.c_str())) // (what it holds is missing from the picture, said)
            modelslot::HolderFree(holders_.back()->at), holders_.pop_back(), Log("hud2 ships: the material file %s would not load for the own ship's picture", f.c_str());
    }
    auto load =[&](const h2::ShipLines& l, u32 arch, u32 place, const Pose& at) {
        holders_.push_back(std::make_unique<Holder>());
        Thing t;
        t.arch = arch, t.place = place;
        baseinfo::Gun gun;
        t.gun = place && baseinfo::GunOf(arch, gun);
        float xf[12];
        memcpy(xf, at.r, sizeof at.r), memcpy(xf + 9, at.p, sizeof at.p);
        if (!modelslot::HolderLoad(holders_.back()->at, UnderData(l.file).c_str(), t.inst) || !modelslot::Place(e, t.inst, xf))
            return modelslot::HolderFree(holders_.back()->at), holders_.pop_back(), Log("hud2 ships: %s would not load for the own ship's picture", l.file.c_str()), false;
        return things_.push_back(t), true;
    };
    const Pose here = {{1, 0, 0, 0, 1, 0, 0, 0, 1}, {0, 0, 0}};
    if (hull->file.empty() || !load(*hull, ship, 0, here))
        return why_ = "its model would not load";
    for (size_t i = 0; i < on.size(); ++i)
    {
        const shipshape::Mount* const point = Named(*hull, on[i].place);
        if (!point || its[i]->file.empty()) // (what sits inside has no hardpoint in the file, or no model: nothing of it is seen)
            continue;
        const shipshape::Mount* const by = Named(*its[i], its[i]->child);
        (void)load(*its[i], on[i].arch, on[i].place, by ? Hung(Of(*point), Of(*by)) : Of(*point)); // (one that fails is missing from the picture, said)
    }
    return nullptr;
}
} // namespace h2shipcopy
