// The hull floor of a mission's Act_Invulnerable (core\game\space.h InvincibleHullFloor / AtHullFloor): GetInvincible's
// float is the share of max hull that may still be lost (server.dll damage clamp .text:06ceed45: floor = 1 - value;
// docs\game\missions.md "GetInvincible"). Script cases: m01a's `Act_Invulnerable = <ship>, true` (stores 0), M04's
// cruisers 0.4, M02's / M04's escorts 0.9, Ashcroft 0.5.
#include "game/space.h"

#include "test.h"

void Test_invincible_floor()
{
    CHECK_NEAR(space::InvincibleHullFloor(0.0f), 1.0f, 1e-6);
    CHECK_NEAR(space::InvincibleHullFloor(0.5f), 0.5f, 1e-6);
    CHECK_NEAR(space::InvincibleHullFloor(0.9f), 0.1f, 1e-6);
    CHECK_NEAR(space::InvincibleHullFloor(0.4f), 0.6f, 1e-6);

    // 0.9 (M02 m02.ini:516): a wounded ship at 0.92 / 0.5 is still a target; at 0.11 it is at its floor
    CHECK(!space::AtHullFloor(0.92f, 0.9f));
    CHECK(!space::AtHullFloor(0.5f, 0.9f));
    CHECK(space::AtHullFloor(0.11f, 0.9f));
    // 0.4 (M04 cruisers m04.ini:3066): the floor is 0.6, not 0.4
    CHECK(!space::AtHullFloor(0.7f, 0.4f));
    CHECK(space::AtHullFloor(0.61f, 0.4f));
    CHECK(space::AtHullFloor(0.60f, 0.4f));
    // 0 (no 4th argument): untouchable at full hull
    CHECK(space::AtHullFloor(1.0f, 0.0f));
    // 1.0 (Act_Invulnerable false: SetInvincible stores 1.0): never at a floor while alive
    CHECK(!space::AtHullFloor(0.05f, 1.0f));
}
