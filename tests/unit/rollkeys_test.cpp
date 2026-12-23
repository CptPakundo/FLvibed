// Keyboard roll put into an install's two key files (core\game\choices\rollkeys.h): a small binary pair as the plain game's, a text pair
// as a mod's; taking the added bytes out gives the file as it was; a second time, a file with roll, a broken one: nothing.
#include "test.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "game/choices/rollkeys.h"

#include <cmath> // NAN

namespace
{
using namespace rollkeys;

struct Sec
{
    std::string type;
    std::vector<std::pair<std::string, std::string>> kv;
};
// The sections as the plain game's binary form.
std::string Bini(const std::vector<Sec>& secs)
{
    std::string table, body;
    const auto at = [&](const std::string& s) {
        for (size_t p = 0; p < table.size(); p += strlen(table.c_str() + p) + 1)
            if (s == table.c_str() + p)
                return static_cast<u32>(p);
        table += s, table += '\0';
        return static_cast<u32>(table.size() - s.size() - 1);
    };
    for (const Sec& s : secs)
    {
        body += Bytes(at(s.type), 2) + Bytes(static_cast<u32>(s.kv.size()), 2);
        for (const auto& [k, v] : s.kv)
            body += Bytes(at(k), 2) + Bytes(1, 1) + Bytes(3, 1) + Bytes(at(v), 4);
    }
    return "BINI" + Bytes(1, 4) + Bytes(static_cast<u32>(12 + body.size()), 4) + body + table;
}
std::string Text(const std::vector<Sec>& secs)
{
    std::string o = "; keys\r\n";
    for (const Sec& s : secs)
    {
        o += "[" + s.type + "]\r\n";
        for (const auto& [k, v] : s.kv)
            o += k + " = " + v + " ; said\r\n";
        o += "\r\n";
    }
    return o;
}
// "type:key=value,...;" of all
std::string Said(const std::string& bytes)
{
    std::vector<Section> s;
    if (!ReadSections(bytes, s))
        return "broken";
    std::string o;
    for (const Section& x : s)
    {
        o += x.type + ":";
        for (const Entry& e : x.entries)
            o += e.key + "=" + e.value + ",";
        o += ";";
    }
    return o;
}
const std::vector<Sec> kListOf = {{"Group", {{"name", "a"}}}, {"key", {{"id", "USER_REMAPPABLE_DOWN"}}}, {"key", {{"id", "USER_FIRE"}}},
                                  {"Group", {{"name", "b"}}}, {"key", {{"id", "USER_CHAT"}}}};
const std::vector<Sec> kMapOf = {{"KeyCmd", {{"nickname", "USER_Z_ROTATE"}}}, {"KeyCmd", {{"nickname", "USER_Z_UNROTATE"}}},
                                 {"KeyMap", {{"nickname", "IDR_COCKPIT"}, {"key", "USER_FIRE"}}},
                                 {"KeyMap", {{"nickname", "IDR_CHASECAM"}, {"key", "USER_Z_ROTATE"}, {"key", "USER_Z_UNROTATE"}}}};
} // namespace

void Test_rollhalves(); // (below: the gyro's part in the key halves; run from here)

void Test_rollkeys()
{
    Test_rollhalves();
    for (const bool binary : {true, false})
    {
        const std::string list0 = binary ? Bini(kListOf) : Text(kListOf), map0 = binary ? Bini(kMapOf) : Text(kMapOf);
        std::string list = list0, map = map0;
        CHECK(Add(list, map));
        CHECK(Said(list) == "Group:name=a,;key:id=USER_REMAPPABLE_DOWN,;key:id=USER_Z_ROTATE,;key:id=USER_Z_UNROTATE,;key:id=USER_FIRE,;Group:name=b,;key:id=USER_CHAT,;");
        CHECK(Said(map) == "KeyCmd:nickname=USER_Z_ROTATE,;KeyCmd:nickname=USER_Z_UNROTATE,;KeyMap:nickname=IDR_COCKPIT,key=USER_FIRE,key=USER_Z_ROTATE,key=USER_Z_UNROTATE,;"
                           "KeyMap:nickname=IDR_CHASECAM,key=USER_Z_ROTATE,key=USER_Z_UNROTATE,;");
        // a second time: nothing; and one file that has roll is enough for that
        std::string l2 = list, m2 = map;
        CHECK(!Add(l2, m2) && l2 == list && m2 == map);
        l2 = list0, m2 = map;
        CHECK(!Add(l2, m2) && l2 == list0 && m2 == map);
        l2 = list, m2 = map0;
        CHECK(!Add(l2, m2) && l2 == list && m2 == map0);
        // cut anywhere: never a crash, never half a change
        for (size_t n = 0; binary && n < map0.size(); ++n)
        {
            l2 = list0, m2 = map0.substr(0, n);
            if (!Add(l2, m2))
                CHECK(l2 == list0 && m2 == map0.substr(0, n));
        }
        // no commands, or no flight group: nothing
        std::vector<Sec> without = kMapOf;
        without.erase(without.begin());
        l2 = list0, m2 = binary ? Bini(without) : Text(without);
        CHECK(!Add(l2, m2) && l2 == list0);
        without = {kMapOf[0], kMapOf[1], kMapOf[3]};
        l2 = list0, m2 = binary ? Bini(without) : Text(without);
        CHECK(!Add(l2, m2) && l2 == list0);
    }
    // a text file whose last line has no end
    std::string list = "[Group]\n[key]\nid = USER_FIRE", map = Text(kMapOf);
    CHECK(Add(list, map) && Said(list) == "Group:;key:id=USER_FIRE,;key:id=USER_Z_ROTATE,;key:id=USER_Z_UNROTATE,;");
}

// The gyro's part in the game's key roll halves (core\host\rollhalves.h): the game writes a half on a key's press and release; ours is added to the player's part
// and only that part comes out again.
#include "host/rollhalves.h"

void Test_rollhalves()
{
    using rollhalves::Half;
    // two halves as input.cpp keeps them: one function = one RollKeys call, `pos` / `neg` the floats in the game's memory
    struct Keys
    {
        Half p, n;
        float pos = 0, neg = 0;
        void Gyro(float roll)
        {
            pos = p.Put(pos, roll > 0 ? roll : 0.0f, true);
            neg = n.Put(neg, roll < 0 ? roll : 0.0f, false);
        }
        float Player() const { return p.Player(pos) + n.Player(neg); }
    };
    {   // the gyro alone: its roll stands, and back to 0 when it ends
        Keys k;
        k.Gyro(0.5f);
        CHECK(k.pos == 0.5f && k.neg == 0 && k.Player() == 0);
        k.Gyro(-0.25f);
        CHECK(k.pos == 0 && k.neg == -0.25f && k.Player() == 0);
        k.Gyro(0);
        CHECK(k.pos == 0 && k.neg == 0 && k.Player() == 0);
    }
    {   // a key held, then the gyro comes and goes: the key keeps its value
        Keys k;
        k.pos = 1.0f; // (the game wrote it at the press)
        CHECK(k.Player() == 1.0f);
        k.Gyro(0.5f);
        CHECK(k.pos == 1.0f && k.Player() == 1.0f); // (a half is held at 1: the player's part is kept apart)
        k.Gyro(-0.5f);
        CHECK(k.pos == 1.0f && k.neg == -0.5f && k.Player() == 1.0f);
        k.Gyro(0);
        CHECK(k.pos == 1.0f && k.neg == 0 && k.Player() == 1.0f);
    }
    {   // a half-pressed key (an analogue value) adds to the gyro's roll below the limit
        Keys k;
        k.pos = 0.25f;
        k.Gyro(0.5f);
        CHECK(k.pos == 0.75f && k.Player() == 0.25f);
        k.Gyro(0);
        CHECK(k.pos == 0.25f);
    }
    {   // the gyro on, the key pressed and released: the gyro still rolls afterwards (the game's 0 at the release is no part of ours)
        Keys k;
        k.Gyro(0.5f);
        k.pos = 1.0f; // press: the game writes 1
        CHECK(k.Player() == 1.0f);
        k.Gyro(0.5f);
        CHECK(k.pos == 1.0f && k.Player() == 1.0f);
        k.pos = 0.0f; // release: the game writes 0
        CHECK(k.Player() == 0.0f);
        k.Gyro(0.5f);
        CHECK(k.pos == 0.5f && k.Player() == 0.0f); // (not 0 + 0.5 - 0.5)
        k.Gyro(0);
        CHECK(k.pos == 0.0f && k.neg == 0.0f);
    }
    for (const float full : {1.0f, -1.0f}) // the gyro at its full, the key pressed: the game's whole 1 is not taken for ours, so the key rolls on as the gyro ends
    {
        Keys k;
        float& half = full > 0 ? k.pos : k.neg;
        k.Gyro(full);
        CHECK(half * full > 0.999f && k.Player() == 0);
        half = full; // press: the game writes its 1
        CHECK(k.Player() == full);
        k.Gyro(full);
        CHECK(half == full && k.Player() == full);
        k.Gyro(0);
        CHECK(half == full);
        half = 0.0f; // release
        k.Gyro(full);
        k.Gyro(0);
        CHECK(half == 0.0f && k.Player() == 0);
    }
    {   // the gyro ends while the key is held; the key then lets go: nothing is left of ours
        Keys k;
        k.Gyro(0.5f);
        k.pos = 1.0f;
        k.Gyro(0);
        CHECK(k.pos == 1.0f && k.Player() == 1.0f);
        k.pos = 0.0f;
        CHECK(k.Player() == 0.0f && k.pos == 0.0f);
    }
    {   // the key on the other half while the gyro rolls the other way, and a NaN the game left
        Keys k;
        k.Gyro(-0.5f);
        k.pos = 1.0f;
        k.Gyro(-0.5f);
        CHECK(k.pos == 1.0f && k.neg == -0.5f && k.Player() == 1.0f);
        k.neg = NAN;
        CHECK(k.Player() == 1.0f);
        k.Gyro(0.5f);
        CHECK(k.neg == 0.0f && k.pos == 1.0f);
    }
}
