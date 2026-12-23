// The holographic reticle's own reads of the game: reticle_screen.h.
#include "reticle_screen.h"

#include "game/ai.h"
#include "game/space.h"

namespace reticlescreen
{
// FLHookSDK Enums.hpp EquipmentClass
constexpr u32 kClassThruster = 1u << 10, kClassEngine = 1u << 17;

static void Add(reticlerules::Mounts& out, const space::Weapon& w, bool dropper, reticlemodel::Kind kind)
{
    if (out.n >= reticlerules::kMaxReads)
        return;
    reticlerules::EquipRead& e = out.items[out.n++];
    e.arch = w.archId, e.sub = w.subObj, e.dropper = dropper, e.kind = kind, e.active = w.active;
    e.refire = w.refire, e.elapsed = w.elapsed, e.power = w.power, e.ammo = w.ammo, e.ammoArch = w.ammoArch;
}

bool Read(reticlerules::Mounts& out)
{
    out = reticlerules::Mounts();
    if (!space::PlayerShipId())
        return false;
    for (const space::Weapon& w : space::PlayerWeapons())
        Add(out, w, false, reticlemodel::Kind::Launcher);
    space::Weapon buf[4];
    for (const bool mines : {true, false})
    {
        const int n = space::PlayerDroppers(mines, buf, 4);
        for (int i = 0; i < n; ++i)
            Add(out, buf[i], true, mines ? reticlemodel::Kind::Mine : reticlemodel::Kind::Countermeasure);
    }
    out.engine = ai::MountedArch(kClassEngine);
    out.thruster = ai::MountedArch(kClassThruster);
    ai::PowerPlant(out.powerCap, out.powerRate);
    out.ok = true;
    return true;
}
} // namespace reticlescreen
