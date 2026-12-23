// The NeuroNet's left column's reads: places_screen.h. nnpage.cpp's Here (its reads), ReadPlaces and Offers, moved unchanged
// (audit 70b F4a).
#include "places_screen.h"

#include "game/baseinfo.h"
#include "game/fl.h"
#include "game/hudinfo.h"
#include "game/space.h"
#include "str.h"

#include <algorithm>
#include <utility>

namespace screens
{
Here ReadHere()
{
    Here h;
    h.docked = fl::PlayerBase() != 0;
    h.system = h.docked ? baseinfo::SystemName() : hudinfo::SystemName();
    h.place = h.docked ? baseinfo::BaseName() : hudinfo::ZoneName();
    return h;
}

std::wstring Offers(const gamedata::BaseFacts& b)
{
    std::wstring s;
    const auto add = [&](bool on, const wchar_t* word)
    {
        if (on)
            s += (s.empty() ? L"" : L", "), s += word;
    };
    add(b.ships, L"SHIPS");
    add(b.equipment, L"EQUIPMENT");
    add(b.trader, L"TRADE");
    add(b.bar, L"BAR");
    return s;
}

static std::wstring Upper(std::wstring s)
{
    return str::Upper(std::move(s));
}

// a place the player has found: the target menu's own test
static bool IsPlace(const space::Contact& c) { return !c.ship && c.dock && c.id && !hudinfo::IsLaneRing(c.id) && !hudinfo::Undiscovered(c.id); }
// ... of this name, with what the data says of it: where a gate leads, what a base offers
static Place PlaceOf(const space::Contact& c, std::wstring name)
{
    Place p;
    p.name = std::move(name), p.what = hudinfo::ClassName(c.id), p.distance = c.distance;
    for (const gamedata::SolarFact& s : gamedata::System(fl::PlayerSystem()).solars)
        if (s.id == c.id)
        {
            if (!s.goesToName.empty())
                p.what += L" TO " + Upper(s.goesToName);
            else if (s.base)
            {
                const std::wstring o = Offers(gamedata::Base(s.base));
                if (!o.empty())
                    p.what += L": " + o;
            }
        }
    return p;
}

int ReadNearest(std::vector<Place>& places, size_t most)
{
    places.clear();
    if (fl::PlayerBase())
        return 0;
    const std::vector<space::Contact> all = space::Contacts();
    std::vector<std::pair<const space::Contact*, std::wstring>> found;
    for (const space::Contact& c : all)
        if (IsPlace(c))
            if (std::wstring name = hudinfo::DisplayName(c.id); !name.empty())
                found.emplace_back(&c, std::move(name));
    const size_t n = std::min(most, found.size());
    std::partial_sort(found.begin(), found.begin() + static_cast<std::ptrdiff_t>(n), found.end(), [](const auto& a, const auto& b) { return a.first->distance < b.first->distance; });
    for (size_t i = 0; i < n; ++i)
        places.push_back(PlaceOf(*found[i].first, std::move(found[i].second)));
    return static_cast<int>(found.size());
}

void ReadPlaces(std::vector<Place>& places, std::vector<Place>& ships)
{
    places.clear(), ships.clear();
    if (fl::PlayerBase())
        return;
    for (const space::Contact& c : space::Contacts())
    {
        if (c.ship && c.id && !c.player)
        {
            Place p;
            p.name = hudinfo::DisplayName(c.id);
            p.what = hudinfo::FactionName(c.id);
            p.distance = c.distance, p.attitude = c.attitude;
            if (!p.name.empty())
                ships.push_back(p);
        }
        if (IsPlace(c))
            if (std::wstring name = hudinfo::DisplayName(c.id); !name.empty())
                places.push_back(PlaceOf(c, std::move(name)));
    }
    const auto nearest = [](const Place& a, const Place& b) { return a.distance < b.distance; };
    std::sort(places.begin(), places.end(), nearest);
    std::sort(ships.begin(), ships.end(), nearest);
}
} // namespace screens
