// HUD 2's flight notice (GitHub issues 70 and 69; docs\design\hud2_flight.md 6.5): a short card that appears on an
// event, holds a few seconds and fades - the credits a mission paid, the loot the tractor took in (a take that filled the
// ship to its limit for that item says FULL: issue 87). Nothing permanent: the
// maintainer's B9 (31 Oct 2026) keeps credits and the hold off the flight HUD as standing elements; a notice is new
// information that comes and goes (the maintainer, 11 Nov 2026). This file is the pure half: what the card holds, how a
// second event merges into it, its time and fade, and the credits' gain watch. hud2.cpp / hud2_data.cpp feed it,
// hud2_parts.cpp DrawNotice draws it, hud2_layout.h PlaceNotice places it. No game call, no system headers:
// tests\unit\hud2_notice_test.cpp runs the same code.
#pragma once
#include "common.h"

namespace hud2notice
{
constexpr float kHoldS = 4.0f;     // shown, from the last event that fed it (the old hold strip's wake: hud_wake_s)
constexpr float kFadeInS = 0.15f;  // the alert card's ease in
constexpr float kFadeOutS = 0.4f;  // a calm fade out (not urgent: it leaves slower than it came)
constexpr int kMaxItems = 4;       // item lines; more kinds than that collapse into one "+n MORE" line
constexpr int kMaxExtraKinds = 32; // the extra kinds it remembers to count each once

struct Item
{
    u32 key = 0;       // the item's kind (its good / equipment archetype id; 0 = unknown, merged by name)
    std::wstring name; // as the game names it
    int count = 0;
    bool full = false; // the latest take of it brought the ship to its limit for it (AtLimit): the line says FULL
};

// Whether a take brought the item to its limit (GitHub issue 87, the maintainer's decisions 71 and 72 "any item at its limit"):
// right after the take the ship cannot take one more unit of it, by the game's own answer at that moment (core\game\ai.h
// CargoRoom, CShip::get_space_for_cargo_type: the hold's room by volume, and the ship's limit for batteries, nanobots and
// each munition). One rule for every item: `known` false (the game did not answer) is never FULL, and only a room of
// exactly 0 is: -1 (no limit) and 0x7FFFFFFF (a volume-0 item with no limit of its own) are room.
inline bool AtLimit(bool known, int roomAfter) { return known && roomAfter == 0; }

// One card. A new event while it shows (or fades) feeds the same card and restarts its time; once faded out it empties.
struct Notice
{
    bool credits = false;   // the credits line shows
    long long cash = 0;     // the balance after the payout
    long long gain = 0;     // what came in while the card showed (several payouts add up)
    Item items[kMaxItems];  // the loot lines, in the order the kinds first came
    int nItems = 0;
    u32 extra[kMaxExtraKinds] = {}; // the kinds past kMaxItems (counted once each in the "+n MORE" line)
    int nExtra = 0;
    float left = 0;  // seconds left to hold
    float alpha = 0; // 0..1 as faded

    bool Up() const { return alpha > 0.0f || left > 0.0f; }
    bool Loot() const { return nItems > 0; }
    bool Empty() const { return !credits && nItems == 0; }

    // A payout: the balance now and what it rose by.
    void Credit(long long now, long long rise)
    {
        if (rise <= 0)
            return;
        gain = credits ? gain + rise : rise;
        cash = now, credits = true, left = kHoldS;
    }
    // `count` units of an item came into the hold: its line's count grows, or a new line (or the "+n MORE" line). `atLimit`:
    // this take brought it to the ship's limit (AtLimit); the latest take of a kind decides its line's FULL. Nothing taken
    // (a refusal: count 0) changes nothing, so the line from the take before stays as it was.
    void Add(u32 key, const std::wstring& name, int count, bool atLimit = false)
    {
        if (count <= 0)
            return;
        left = kHoldS;
        for (int i = 0; i < nItems; ++i)
            if (key ? items[i].key == key : (items[i].key == 0 && items[i].name == name))
            {
                items[i].count += count;
                items[i].full = atLimit;
                return;
            }
        if (nItems < kMaxItems)
        {
            items[nItems].key = key, items[nItems].name = name, items[nItems].count = count, items[nItems].full = atLimit;
            ++nItems;
            return;
        }
        for (int i = 0; i < nExtra; ++i)
            if (extra[i] == key)
                return;
        if (nExtra < kMaxExtraKinds)
            extra[nExtra++] = key;
    }
    // Once a frame. `motion` = skin_motion (0 full, 1 fades, 2 none: on and off at once). An emptied card stays empty.
    // `wait`: the layout found it no place (hud2_layout.h PlaceNotice noticeWait): its time and fade stand still until a
    // place frees (the maintainer, 13 Nov 2026: "it waits for room and its clock waits"; card N12).
    void Step(float dt, int motion, bool wait = false)
    {
        if (wait && !Empty())
            return;
        dt = dt > 0 ? dt : 0.0f;
        left = left > dt ? left - dt : 0.0f;
        const bool on = left > 0 && !Empty();
        if (motion >= 2)
            alpha = on ? 1.0f : 0.0f;
        else if (on)
            alpha = alpha + dt / kFadeInS < 1.0f ? alpha + dt / kFadeInS : 1.0f;
        else
            alpha = alpha - dt / kFadeOutS > 0.0f ? alpha - dt / kFadeOutS : 0.0f;
        if (!on && alpha <= 0.0f)
            *this = Notice();
    }
    // Leaving the flight (a dock, a load, the menu): nothing carries over to the next one.
    void Clear() { *this = Notice(); }
};

// The credits' gain watch: a rise of the balance between two reads in flight is a payout. Purchases, repairs and sales
// happen docked, where the watch forgets the balance (Forget), so the first read after a launch only primes it; a load
// forgets it too (LoadWatch), wherever it goes. A fall (the game has no fine in space; a bribe is paid docked) shows nothing.
struct CashWatch
{
    long long last = -1;
    // The rise since the last read (0 none); `armed` false (the first moments in flight, the balance unread: < 0) only primes.
    long long Step(long long now, bool armed)
    {
        if (now < 0)
            return 0;
        const long long was = last;
        last = now;
        return armed && was >= 0 && now > was ? now - was : 0;
    }
    void Forget() { last = -1; }
};

// A game load (a save, New Game, the death screen's LOAD AUTOSAVE / LOAD GAME: each loads a fresh Content.dll, core's
// GameLoads count, the log's "event game-load") ends the flight the notice watched, also when it goes from space into
// space and the HUD never leaves the flight: a richer save loaded from the pause menu in space showed its balance as a
// payout (0.4.6's final check). Step is true once per new load; the first read only primes.
struct LoadWatch
{
    u32 seen = 0;
    bool primed = false;
    bool Step(u32 loads)
    {
        const bool load = primed && loads != seen;
        seen = loads, primed = true;
        return load;
    }
};

// "$50,000": the docked strip's money (uistrip.cpp Money; the dealers' and INVENTORY's alike).
inline std::wstring Money(long long v)
{
    std::wstring d = std::to_wstring(v < 0 ? -v : v), out;
    for (size_t i = 0; i < d.size(); ++i)
    {
        if (i && (d.size() - i) % 3 == 0)
            out += L',';
        out += d[i];
    }
    return (v < 0 ? L"-$" : L"$") + out;
}
} // namespace hud2notice
