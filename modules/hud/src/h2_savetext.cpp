// What HUD 2's menus say of a save: h2_savetext.h.
#include "h2_savetext.h"

#include "clock.h"
#include "game/baseinfo.h"
#include "game/session.h"
#include "game/shipname.h"
#include "skin_rules.h"

#include <algorithm>

namespace savetext
{
const std::vector<savelist::Row>& Rows()
{
    static std::vector<savelist::Row> rows;
    static unsigned long long stamp = 0, at = 0;
    const unsigned long long now = flclock::WallMs64(), s = savelist::Stamp();
    if (!at || s != stamp || now - at >= 1000)
        rows = savelist::Rows(), stamp = s, at = now ? now : 1;
    return rows;
}
bool Loads(const savelist::Row& r) { return !r.ship || shipname::Installed(r.ship); }
const savelist::Row* Latest(const std::vector<savelist::Row>& rows)
{
    std::vector<skinrules::SaveStamp> stamps;
    for (const savelist::Row& r : rows)
    {
        skinrules::SaveStamp s;
        s.file = r.file.c_str(), s.time = r.stamp, s.hidden = r.hidden || !Loads(r);
        stamps.push_back(s);
    }
    const int best = skinrules::LatestSave(stamps.data(), static_cast<int>(stamps.size()));
    return best < 0 ? nullptr : &rows[static_cast<size_t>(best)];
}
std::wstring ModeOf(const std::string& file)
{
    const session::Mode m = session::OfSave(file);
    if (m != session::ASSISTED && m != session::SPEEDRUN)
        return L"";
    const std::string s = session::ModeName(m);
    return std::wstring(s.begin(), s.end());
}
std::wstring PlaceOf(u32 base, u32 system)
{
    const std::wstring b = baseinfo::BaseNameOf(base), s = savelist::SystemName(system);
    return b.empty() || s.empty() ? b + s : b + L", " + s;
}
std::wstring Join(const std::wstring& a, const std::wstring& b)
{
    constexpr wchar_t kDot[] = {L' ', L' ', static_cast<wchar_t>(0xB7), L' ', L' ', 0}; // (the middle dot, U+00B7)
    return a.empty() || b.empty() ? a + b : a + kDot + b;
}
} // namespace savetext
