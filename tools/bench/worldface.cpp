// flbench world --host / --call: the face of route 1's worlds for agents and the command line (plan 3 unit R1-4; the maintainer,
// 9 Dec 2026: the fast game logic "Move it up, beside HUD"). `flbench world <script>` runs its verbs and ends its worlds with it;
// the host keeps them between calls, so an agent (or a person at a prompt) drives held worlds one call at a time: open a world from
// a save, step it, press, read the game's state by name, run a purchase check, several worlds at once. Every verb is world.cpp's
// (the same code, the same output) plus the few below; every verb's answer ends with its wall time and its speed against 1x.
//
//   flbench world --host [--instance <n>] [--idle <minutes>]
//        holds the worlds of the checkout's instance <n> (default 37; a lane names its own) and answers calls on the pipe
//        \\.\pipe\FLbenchWorld_<n> (this machine only; one host per instance). Ends, its worlds stopped, on `quit`, or after
//        --idle minutes with no call (default 20). Its log (every call and answer), one per start:
//        <worlds>\host_<n>_<date>_<time>.log (<worlds>: a lane's scratch\worlds\, a main checkout's ..\.flvibed\worlds\:
//        classic\install.h ScratchRoot). The worlds run the build the last `make` deployed (`open` makes
//        only missing worlds): after a release build, `stop all` then `make <N>`.
//        Start it from PowerShell (a background command): the worlds join this program's job, which a shell job without
//        nesting refuses ("the script could not join the job").
//   flbench world --call [--instance <n>] <verb line> [<verb line> ...] | -      (- : the lines from the input)
//        one call: the lines run in order on the host (a line that fails does not stop the next); the host's answer printed,
//        then the call's whole time from this program's start. Exit 0 every line passed, 1 a line failed, 3 no host, 4 refused.
//
// The verbs added here (the rest: world.cpp's header):
//   open <k|a-b> <save>          start the worlds not started (made first when none is: `make`), then park them on the save
//   names                        the state that `get` reads by name, each with the game's answer it comes from
//   get <k|a-b|all> <name>...    the game's state by name (`names`); hud2.<field> one field of HUD 2's model; a name the game
//                                does not answer here (a position while docked) is NOT AVAILABLE and fails the line
//   buycheck <k|a-b|all> [good]  the purchase check at a commodity trader, docked (the dealers' probe, core\game\dealers_probe.cpp):
//                                credits at price - 1: refused (the dealer window's rule as the probe reproduces it, `dealprobe
//                                may`; `dealprobe compare` sets it against an open window; the game's own window refusal is
//                                world.cpp's slower `buy`) and nothing changes; at the price: the game's own purchase requests
//                                (GFGoodBuy, ReqAddItem, ReqChangeCash) bought one, the credits fell by exactly the price and the
//                                hold grew; then the credits put back (the unit stays in the hold; a check that fails part way
//                                can leave the credits changed: park the world again)
//   sweep <k|a-b|all> [bases=<regex>] [from=<save>] [pages=1] [plant=dock|spend|undo|page]
//                                every base of the install's universe x its dealers, the bases shared out over the worlds
//                                (plan 3 R1-5; the rows and what is not covered: the sweep's section below); a table in scratch
//   status                       every world: its process, held or not, its mode and frame
//   quit                         stop every world, end the host
// The speed line: the frames the game ran during the verb (the engine's own count, `engine state` frames=, held or not) against
// 60 a second: "x<n> of 1x"; a verb that runs no frame (a read) is set against one 1x frame (16.7 ms).
#include <io.h>
#include <share.h>

#include "game/flhash.h"
#include "game/ini.h"

#include <atomic>
#include <set>

namespace benchface
{
using namespace benchworld;

static const char* kHelp =
    "flbench world --host [--instance <n>] [--idle <minutes>]   |   flbench world --call [--instance <n>] <verb line>... | -\n";

// ---------------------------------------------------------------- the state by name
struct Name
{
    const char* name;
    const char* cmd; // the debug command (@dealer: `dealprobe state` docked, `dealprobe items` in space)
    const char* re;  // its first group is the value; nullptr: the whole answer (checked)
    const char* about;
};
static const Name kNames[] = {
    {"mode", "state", "mode=(\\S+)", "menu, docked or space (the controller's state)"},
    {"frame", "engine state", "\\bframes=(\\d+)", "the game's frames since its start (the engine's count)"},
    {"system", "uistrip data", "system \"([^\"]+)\"", "the star system's name"},
    {"base", "uistrip data", "base \"([^\"]+)\"", "the base docked at (docked only)"},
    {"room", "uistrip data", "room \"([^\"]+)\"", "the room (docked only)"},
    {"ship", "uistrip data", "ship \"([^\"]+)\"", "the player's ship's name"},
    {"credits", "uistrip data", "credits (-?\\d+)", "the player's credits"},
    {"cargo", "uistrip data", "cargo (\\d+/\\d+)", "the hold: used / capacity"},
    {"rank", "@dealer", "rank=(\\d+)", "the player's rank (the server's)"},
    {"items", "@dealer", nullptr, "the ship's items: id, arch, count, mounted, hardpoint (the dealers' probe)"},
    {"position", "ship", "pos=\\(([^)]*)\\)", "the ship's position x,y,z in metres (in space only)"},
    {"speed", "ship", "speed=(-?[\\d.]+)", "the ship's speed, m/s (in space only)"},
    {"throttle", "ship", "throttle=(-?[\\d.]+)", "the throttle, 0..1 (in space only)"},
    {"target", "targetinfo", nullptr, "the selected target: id, position, radius, attitude, or none"},
    {"hull", "hud2 model", nullptr, "own.hull of HUD 2's model, 0..1 (in space, HUD 2's flight HUD drawn)"},
    {"shield", "hud2 model", nullptr, "own.shield of HUD 2's model, 0..1 (the same)"},
    {"hud2", "hud2 model", nullptr, "HUD 2's whole model of the drawn frame (its text, refused when cut short or none is drawn); hud2.<field> one field"},
};

// HUD 2's model text whole: its end line "# end lines=<n>" and n field lines before it (a text cut short is refused)
static bool ModelWhole(const std::string& t, std::string& why)
{
    std::istringstream in(t);
    std::string l;
    int fields = 0, said = -1;
    while (std::getline(in, l))
    {
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        if (l.rfind("# end lines=", 0) == 0)
            said = atoi(l.c_str() + 12);
        else if (!l.empty() && l[0] != '#')
            ++fields;
    }
    if (t.rfind("# h2 model", 0) != 0)
        return why = "HUD 2's model: " + t.substr(0, 120), false; // (no frame drawn from one: the verb's own words)
    if (said < 0)
        return why = "HUD 2's model has no end line (cut short: '" + t.substr(0, 120) + "')", false;
    if (said != fields)
        return why = "HUD 2's model says " + std::to_string(said) + " lines, has " + std::to_string(fields), false;
    return true;
}
static bool ModelField(const std::string& t, const std::string& key, std::string& v)
{
    std::istringstream in(t);
    std::string l;
    const std::string k = key + " = ";
    while (std::getline(in, l))
        if (l.rfind(k, 0) == 0)
        {
            v = l.substr(k.size());
            while (!v.empty() && (v.back() == '\r' || v.back() == ' '))
                v.pop_back();
            return true;
        }
    return false;
}

// the whole text, asked on from the first line an answer cut (the channel's answer holds 4 KB)
static std::string ModelText(World& w)
{
    std::string all = w.c.Send("hud2 model");
    for (int part = 0; part < 64 && all.find("# end lines=") == std::string::npos && all.rfind("# h2 model", 0) == 0; ++part)
    {
        all.resize(all.rfind('\n') + 1); // (its last line may be cut)
        const std::string more = w.c.Send("hud2 model from " + std::to_string(std::count(all.begin(), all.end(), '\n')));
        if (more.find('\n') == std::string::npos)
            break;
        all += more;
    }
    return all;
}

// one name's value from a world (answers cached for the line: each command sent once); false and why when not available
static bool Value(World& w, const std::string& name, std::map<std::string, std::string>& seen, std::string& v, std::string& why)
{
    auto ask = [&](const std::string& c) -> const std::string& {
        auto it = seen.find(c);
        if (it == seen.end())
            it = seen.emplace(c, c == "hud2 model" ? ModelText(w) : w.c.Send(c)).first;
        return it->second;
    };
    if (name.rfind("hud2.", 0) == 0 || name == "hud2" || name == "hull" || name == "shield")
    {
        const std::string& t = ask("hud2 model");
        if (!ModelWhole(t, why))
            return false;
        if (name == "hud2")
            return v = t, true;
        const std::string key = name == "hull" ? "own.hull" : name == "shield" ? "own.shield" : name.substr(5);
        if (!ModelField(t, key, v))
            return why = "HUD 2's model of this frame has no " + key + (Match(t, "mode docked") ? " (docked: the flight fields are absent)" : ""), false;
        return true;
    }
    const Name* n = nullptr;
    for (const Name& x : kNames)
        if (name == x.name)
            n = &x;
    if (!n)
        return why = "no such name (`names` lists them)", false;
    std::string cmd = n->cmd;
    if (cmd == "@dealer")
        cmd = Match(ask("dealprobe state"), "^dealprobe: not docked") ? "dealprobe items" : "dealprobe state";
    const std::string& r = ask(cmd);
    if (name == "target")
    {
        if (r == "no target")
            return v = "none", true;
        if (r.rfind("target ", 0) != 0)
            return why = "targetinfo: " + r.substr(0, 160), false;
        return v = r.substr(7), true;
    }
    if (name == "items")
    {
        std::istringstream in(r);
        std::string l;
        v.clear();
        while (std::getline(in, l))
            if (l.rfind("  item ", 0) == 0)
                v += "\n  " + l.substr(7);
        if (v.empty())
            return why = cmd + ": " + r.substr(0, 160), false;
        return true;
    }
    std::smatch m;
    if (!std::regex_search(r, m, std::regex(n->re)))
    {
        std::string first = r.substr(0, r.find('\n'));
        return why = "the game's `" + cmd + "` answers no " + name + " here: '" + first.substr(0, 160) + "'", false;
    }
    v = m[1].str();
    return true;
}

static void GetNames(const std::string& which, const std::vector<std::string>& names)
{
    if (names.empty())
        throw std::runtime_error("get <k|a-b|all> <name>... (`names` lists them)");
    std::atomic<int> missing{0};
    const std::string err = Each(Which(which), [&](int k) {
        World& w = benchworld::Get(k);
        std::map<std::string, std::string> seen;
        std::string out;
        for (const std::string& n : names)
        {
            std::string v, why;
            if (Value(w, n, seen, v, why))
                out += "\n  " + n + " = " + v;
            else
                out += "\n  " + n + ": NOT AVAILABLE (" + why + ")", ++missing;
        }
        Say("get %d:%s", k, out.c_str());
    });
    if (!err.empty())
        throw std::runtime_error(err);
    if (missing)
        throw std::runtime_error(std::to_string(missing.load()) + " name(s) not available");
}

// ---------------------------------------------------------------- the purchase check
static long long DealNum(World& w, const char* key)
{
    const std::string s = w.c.Send("dealprobe state");
    if (Match(s, "^dealprobe: not docked"))
        throw std::runtime_error("not docked: the purchase check needs a docked world (open <k> SaveC701)");
    return Num(s, key);
}
static long long HoldUsed(World& w)
{
    std::smatch m;
    const std::string s = w.c.Send("dealprobe state");
    if (!std::regex_search(s, m, std::regex("hold=(\\d+)/")))
        throw std::runtime_error("no hold= in '" + s.substr(0, 120) + "'");
    return atoll(m[1].str().c_str());
}
static void SetCash(World& w, long long to)
{
    const long long c = DealNum(w, "cash");
    if (c != to)
        w.c.Send("cash " + std::to_string(to - c));
    StepUntil(w, 120, "the credits", [&] { return DealNum(w, "cash") == to; });
}

static bool BuyCheck(World& w, const std::string& want)
{
    const double t0 = Now();
    if (!w.held)
        throw std::runtime_error("the world is not held (park it first)");
    const long long cash0 = DealNum(w, "cash");
    // the trader's rows (the game's data: price, stock), the good named or the first with stock
    const std::string list = w.c.Send("dealprobe list trader");
    std::regex row("row \\d+ good=(0x[0-9A-Fa-f]+) stock=(\\d+) price=(\\d+)[^\"]*\"([^\"]*)\"");
    std::string good, gname;
    long long price = 0;
    for (std::sregex_iterator it(list.begin(), list.end(), row), end; it != end; ++it)
    {
        const std::string id = (*it)[1].str(), nm = (*it)[4].str();
        const long long stock = atoll((*it)[2].str().c_str()), p = atoll((*it)[3].str().c_str());
        const bool named = !want.empty() && (_stricmp(want.c_str(), nm.c_str()) == 0 || _stricmp(want.c_str(), id.c_str()) == 0);
        if ((want.empty() && stock > 0 && p > 0) || named)
        {
            good = id, gname = nm, price = p;
            break;
        }
    }
    if (good.empty())
        throw std::runtime_error(want.empty() ? "the base's trader sells nothing (" + list.substr(0, 120) + ")"
                                              : "the base's trader has no " + want);
    const long long hold0 = HoldUsed(w);
    // credits at price - 1: refused, nothing sent, nothing changes
    SetCash(w, price - 1);
    const std::string mayBelow = w.c.Send("dealprobe may trader " + good);
    const std::string buyBelow = w.c.Send("dealprobe buy trader " + good + " 1");
    w.c.Step(2);
    const bool refused = Match(mayBelow, "reason=2\\b") && Match(buyBelow, "REFUSED before any send");
    const bool unchanged = DealNum(w, "cash") == price - 1 && HoldUsed(w) == hold0;
    // credits at the price: allowed, bought; the credits fall by the price exactly, the hold grows
    SetCash(w, price);
    const std::string mayAt = w.c.Send("dealprobe may trader " + good);
    const std::string buyAt = w.c.Send("dealprobe buy trader " + good + " 1");
    const bool allowed = Match(mayAt, "reason=0\\b") && Match(buyAt, "\\bsent GFGoodBuy\\(");
    bool bought = false;
    try
    {
        StepUntil(w, 120, "the purchase", [&] { return DealNum(w, "cash") == 0 && HoldUsed(w) > hold0; });
        bought = true;
    }
    catch (const std::runtime_error&)
    {
    }
    const long long cash1 = DealNum(w, "cash"), hold1 = HoldUsed(w);
    SetCash(w, cash0);
    const bool ok = refused && unchanged && allowed && bought;
    Say("buycheck %d: %s - %s (%s) at %lld credits: at %lld refused %s (\"%s\" / \"%s\"), nothing changed %s; at %lld allowed %s, bought %s "
        "(credits %lld -> %lld, the hold %lld -> %lld); the credits put back to %lld, the unit kept in the hold; %.3f s",
        w.k, ok ? "PROVEN" : "NOT PROVEN", gname.c_str(), good.c_str(), price, price - 1, refused ? "yes" : "NO", mayBelow.c_str(),
        buyBelow.substr(0, 80).c_str(), unchanged ? "yes" : "NO", price, allowed ? "yes" : "NO", bought ? "yes" : "NO", price, cash1, hold0,
        hold1, cash0, Now() - t0);
    return ok;
}

// ---------------------------------------------------------------- open, status, stop
static std::string WorldExe(int k)
{
    return Worlds() + "w" + g_instance + "_" + std::to_string(k) + "\\Freelancer HD Edition\\EXE\\Freelancer.exe";
}
static bool Started(int k)
{
    auto it = g_worlds.find(k);
    return it != g_worlds.end() && it->second->pid && it->second->c.Alive();
}
static void Open(const std::string& which, const std::string& save)
{
    if (save.empty())
        throw std::runtime_error("open <k|a-b> <save>");
    const auto ks = Which(which);
    int top = -1;
    bool missing = false;
    for (int k : ks)
        top = std::max(top, k), missing = missing || GetFileAttributesA(WorldExe(k).c_str()) == INVALID_FILE_ATTRIBUTES;
    if (missing)
    {
        for (auto& w : g_worlds)
            if (w.second->pid && w.second->c.Alive())
                throw std::runtime_error("world folders missing and a world runs: `stop all`, then `make " + std::to_string(top + 1) + "`");
        Verb("make " + std::to_string(top + 1));
    }
    std::vector<int> fresh;
    for (int k : ks)
        if (!Started(k))
            fresh.push_back(k);
    if (!fresh.empty())
    {
        const std::string err = Each(fresh, [&](int k) { benchworld::Start(k, StartOpt()); });
        for (int k : fresh)
            if (g_worlds.count(k) && g_worlds[k]->pid)
                Say("start %d: %s pid %lu, main menu after %.1f s (render off, null device, no sound)", k, g_worlds[k]->name.c_str(),
                    g_worlds[k]->pid, g_worlds[k]->menuS);
        if (!err.empty())
            throw std::runtime_error(err);
    }
    Verb("park " + which + " " + save);
}
static void Status()
{
    int n = 0;
    for (auto& x : g_worlds)
    {
        World& w = *x.second;
        if (!w.pid)
            continue;
        ++n;
        if (!w.c.Alive())
        {
            Say("status %d: %s pid %lu ENDED (%s)", x.first, w.name.c_str(), w.pid, w.c.Exit().c_str());
            continue;
        }
        std::smatch m;
        const std::string s = w.c.Send("state"), e = w.c.Send("engine state");
        const std::string mode = std::regex_search(s, m, std::regex("mode=(\\S+)")) ? m[1].str() : "?";
        Say("status %d: %s pid %lu %s, %s, frame %lld, parked %d time(s)", x.first, w.name.c_str(), w.pid, w.held ? "held" : "running free",
            mode.c_str(), Num(e, "frames"), w.parks);
    }
    if (!n)
        Say("status: no world started (open <k> <save>)");
}
static void StopAll()
{
    for (auto& x : g_worlds)
        if (x.second->pid)
            Verb("stop " + std::to_string(x.first));
}

// ---------------------------------------------------------------- the sweep (plan 3 R1-5): every base x its dealers, pooled worlds
// `sweep <k|a-b|all> [bases=<regex>] [from=<save>] [plant=dock|spend|undo]`: every [Base] of the install's own universe.ini (the
// world's DATA) is reached by a save written from the fixture (from=, default SaveC701: its [Player] system and base lines set to
// the base's), parked on the next free world (the pool: a re-park, no restart); at each base, rows (the dealers' probe,
// core\game\dealers_probe.cpp):
//   dock      the game loaded the save docked at that base (state's base= and system= are the nicknames' ids, flhash)
//   spend     a good the dealer sells at these credits: one bought with the game's own requests; the credits fell by the listed
//             price exactly, the hold grew
//   undo      that unit sold back the same way: the credits rose by the credit the dealer lists for it, the hold as before
//   refusal   a good the dealer's rule refuses here (level, standing, room, credits: `dealprobe may` reason): its purchase is
//             refused before anything is sent and nothing changes
//   NOT COVERED: the equipment dealer's hardpoint goods (the window picks the hardpoint), the ship dealer, repair, jobs,
//             jettison: no probe route without the window (counted, named in the table)
// The commodity trader's goods and the equipment dealer's cargo-bay goods (ammunition, nanobots, batteries: its filters 1 and 3).
// plant= plants a fault in the world after the action (spend / undo: 1 credit taken by the game's own `cash`; dock: the base checked
// against another base's id): every planted row must come out RED. The rows: <worlds>\sweep_<n>_<time>.tsv;
// the answer: the counts, the time, the speed. Each base's state is thrown away by the next park.
struct SweepBase
{
    std::string nick, system;
};
struct SweepRow
{
    std::string base, dealer, item, row, result, detail;
};
static std::string Lower(std::string s)
{
    for (char& c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
static std::string Trim(std::string s)
{
    const size_t a = s.find_first_not_of(" \t\r");
    const size_t b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
static std::string WorldDir(int k) { return Worlds() + "w" + g_instance + "_" + std::to_string(k) + "\\Freelancer HD Edition"; }
static std::vector<SweepBase> UniverseBases(const std::string& dataDir)
{
    // (core\game\ini.cpp: text, or vanilla 1.1's binary BINI)
    const std::string path = dataDir + "\\UNIVERSE\\universe.ini";
    std::vector<SweepBase> o;
    for (const ini::Section& s : ini::Read(path))
        if (s.type == "base" && s.Get("nickname") && s.Get("system"))
            o.push_back({*s.Get("nickname"), *s.Get("system")});
    if (o.empty())
        throw std::runtime_error("no [Base] with a nickname and a system in " + path);
    return o;
}
// the fixture with its [Player] section's system and base lines set (exactly one each there, or refused)
static std::string BaseSave(const std::string& fixture, const SweepBase& b)
{
    std::istringstream in(fixture);
    std::string l, o, sec;
    int sys = 0, base = 0;
    while (std::getline(in, l))
    {
        const std::string t = Trim(l);
        if (!t.empty() && t[0] == '[')
            sec = Lower(t);
        else if (sec == "[player]" && Lower(t).rfind("system =", 0) == 0)
            l = "system = " + b.system + "\r", ++sys;
        else if (sec == "[player]" && Lower(t).rfind("base =", 0) == 0)
            l = "base = " + b.nick + "\r", ++base;
        o += l + "\n";
    }
    if (sys != 1 || base != 1)
        throw std::runtime_error("the fixture's [Player] has " + std::to_string(sys) + " system and " + std::to_string(base) +
                                 " base line(s), not one each: refused");
    return o;
}
// the credits, the hold and every item's count from one `dealprobe state` (one read a look: the sweep's time is its reads)
struct Snap
{
    long long cash = 0, hold = 0;
    std::map<std::string, long long> items; // item id -> count
};
static Snap Look(World& w)
{
    Snap o;
    const std::string s = w.c.Send("dealprobe state");
    if (Match(s, "^dealprobe: not docked"))
        throw std::runtime_error("not docked");
    o.cash = Num(s, "cash");
    std::smatch m;
    if (!std::regex_search(s, m, std::regex("hold=(\\d+)/")))
        throw std::runtime_error("no hold= in '" + s.substr(0, 120) + "'");
    o.hold = atoll(m[1].str().c_str());
    static const std::regex re("item id=(\\d+) arch=\\S+ count=(\\d+)");
    for (std::sregex_iterator it(s.begin(), s.end(), re), end; it != end; ++it)
        o.items[(*it)[1].str()] += atoll((*it)[2].str().c_str());
    return o;
}
struct DealRow
{
    std::string good, name;
    long long price = 0;
    int reason = -1, qty = 0; // (the rule's reason and quantity: reason 0 with quantity 0 is a good the base only buys)
};
static std::vector<DealRow> DealRows(World& w, const std::string& side, int filter)
{
    const std::string s = w.c.Send("dealprobe list " + side + " " + std::to_string(filter));
    std::vector<DealRow> o;
    std::istringstream in(s);
    std::string l;
    std::regex row("^  row \\d+ good=(0x[0-9A-Fa-f]+) stock=\\d+ price=(-?\\d+) .*\"([^\"]*)\"");
    std::regex may("^    may: reason=(-?\\d+) IDS \\S+ qty=(-?\\d+)");
    std::smatch m;
    while (std::getline(in, l))
    {
        if (std::regex_search(l, m, row))
            o.push_back({m[1].str(), m[3].str(), atoll(m[2].str().c_str()), -1});
        else if (std::regex_search(l, m, may) && !o.empty())
            o.back().reason = atoi(m[1].str().c_str()), o.back().qty = atoi(m[2].str().c_str());
        else if (l == "held:")
            break;
    }
    return o;
}
static long long Credit1(World& w, const std::string& side, const std::string& id)
{
    const std::string s = w.c.Send("dealprobe list " + side);
    std::smatch m;
    if (!std::regex_search(s, m, std::regex("\\bid=" + id + " arch=\\S+ class=\\S+ count=\\S+ health=\\S+ old=\\S+ credit1=(-?\\d+)")))
        throw std::runtime_error("no held item " + id + " in the " + side + "'s list");
    return atoll(m[1].str().c_str());
}

// The base's pages (R1-6, pages=1; base_pages' pages that stand on every base, tests\game\base_pages.ps1): every room of the base
// visited by its own button (`hotspots`' ButtonControl rows; the room the player stands in first), and in each room every dealer
// hotspot opened the player's way (`goto`, the game's own click), read through HUD 2's page verb (`basepage`,
// modules\hud\src\basepage.cpp), closed with the pad's B. A dealer is known by its hotspot's behaviour, not its name (San Diego
// Border Station's equipment dealer stands on a hotspot named IDS_HOTSPOT_SHIPDEALER, behaviour 8, 9 Dec 2026): 5 the commodity
// trader, 8 the equipment dealer, 7 the ship dealer, 2 the news, 3 the job board (seen at Manhattan and San Diego, 9 Dec 2026).
// Rows (dealer "page"):
//   commodity / equipment  the page opened; its dealer side lists as many rows as the dealer's own list at the page's filter
//                          (`dealprobe list`: the game's market) and its credits are the player's
//   ships / news / jobs    the page opened (the ship dealer's offers counted in the detail)
// A dealer the base lacks is no row. plant=page: one row more expected (every commodity / equipment page row RED).
// Not here: base_pages' recorded texts, prompts, hotspots and sizes (its baseline), the bar's rumour, best prices, repair, jettison.
template <class Add> static void SweepPages(World& w, const std::string& plant, Add add)
{
    struct P
    {
        int behaviour;
        const char *page, *want;
    };
    static const P kPages[] = {{5, "commodity", "^basepage kind=1 "},
                               {8, "equipment", "^basepage kind=2 "},
                               {7, "ships", "^basepage ships "},
                               {2, "news", "^basepage board "},
                               {3, "jobs", "^basepage board "}};
    w.c.Send("set input_mode 1"); // (the pad's form: B closes a page)
    RoomReady(w);
    auto rows = [&](const char* kind) { // the hotspots' rows of one kind: label -> behaviour
        std::map<std::string, int> o;
        std::istringstream in(w.c.Send("hotspots"));
        std::smatch m;
        const std::regex re(std::string("^(\\S+)\\s+") + kind + "\\d+\\s.*behaviour=(\\d+)");
        for (std::string l; std::getline(in, l);)
            if (std::regex_search(l, m, re))
                o[m[1].str()] = atoi(m[2].str().c_str());
        return o;
    };
    auto roomNow = [&] { // the room the player stands in (`uistrip data`: room "LANDING DECK"), lower case, no spaces
        std::smatch m;
        const std::string s = w.c.Send("uistrip data");
        std::string r = std::regex_search(s, m, std::regex("room \"([^\"]*)\"")) ? m[1].str() : "";
        r.erase(std::remove(r.begin(), r.end(), ' '), r.end());
        return Lower(r);
    };
    auto spots = [&] { // the room's hotspot rows, without the status line ("hotspots <n> ready | busy: ...")
        std::istringstream in(w.c.Send("hotspots"));
        std::string o;
        for (std::string l; std::getline(in, l);)
            if (l.rfind("hotspots ", 0) != 0)
                o += l + "\n";
        return o;
    };
    std::set<int> done;
    // ("": the room the player stands in.) Its virtual rooms (behaviour 11) first, while their button stands in the list: another
    // room need not list them (vanilla 1.1's Planet Gammu bar has no Equipment button, HD Edition's adds one: Ew06_02_bar.ini;
    // a virtual room lists its room's buttons, 9 Dec 2026)
    std::vector<std::string> rooms = {""};
    const std::map<std::string, int> buttons = rows("ButtonControl");
    for (int pass = 0; pass < 2; ++pass)
        for (const auto& b : buttons)
            if ((b.second == 11) == (pass == 0))
                rooms.push_back(b.first);
    for (const std::string& room : rooms)
    {
        if (!room.empty())
        {
            const std::string now = roomNow();
            if (!now.empty() && now.find(Lower(room)) != std::string::npos)
                continue; // (the room the player stands in: seen first)
            try
            {
                // (entered when the room's name or its hotspot list changes: two rooms can list the same hotspots - Planet
                // Sprague's bar and digsite - and a virtual room keeps its room's name - a station's trader on its LANDING DECK;
                // 9 Dec 2026)
                RoomReady(w);
                const std::string r0 = roomNow(), s0 = spots();
                StepUntil(w, 120, ("the room button " + room).c_str(), [&] { return Match(w.c.Send("goto " + room), "^clicked"); }, 6);
                StepUntil(w, 1200, ("the room " + room).c_str(), [&] { return roomNow() != r0 || spots() != s0; }, 2);
                RoomReady(w);
            }
            catch (const std::exception& e)
            {
                add("page", "room " + room, "page", false, std::string("the room not entered: ") + e.what());
                RoomReady(w);
                continue;
            }
        }
        for (const auto& spot : rows("RoomControl"))
        {
            const P* p = nullptr;
            for (const P& q : kPages)
                if (q.behaviour == spot.second)
                    p = &q;
            if (!p || done.count(p->behaviour) || (plant == "page" && p->page[0] != 'c' && p->page[0] != 'e'))
                continue;
            done.insert(p->behaviour);
            const double t0 = Now();
            const unsigned f0 = w.c.stepped;
            const std::string where = " (" + (room.empty() ? std::string("the first room") : room) + ", " + spot.first + ")";
            std::string page;
            try
            {
                StepUntil(w, 120, ("the hotspot " + spot.first).c_str(), [&] { return Match(w.c.Send("goto " + spot.first), "^clicked"); }, 6);
                StepUntil(w, 1200, (std::string("the ") + p->page + " page").c_str(), [&] { return Match(page = w.c.Send("basepage"), p->want); });
                w.c.Step(10);
                page = w.c.Send("basepage");
            }
            catch (const std::exception& e)
            {
                add("page", p->page, "page", false, std::string("not opened: ") + e.what() + where);
                RoomReady(w);
                continue;
            }
            bool ok = true;
            std::string d;
            if (p->page[0] == 'c' || p->page[0] == 'e')
            {
                const char* side = p->page[0] == 'c' ? "trader" : "equip";
                const int filter = static_cast<int>(Num(page, "filter")), theirs = static_cast<int>(Num(page, "theirs"));
                const size_t want = DealRows(w, side, filter).size() + (plant == "page" ? 1 : 0);
                const long long credits = Num(page, "credits"), cash = Look(w).cash;
                ok = theirs == static_cast<int>(want) && credits == cash;
                char s[200];
                sprintf_s(s, "rows %d (the dealer's list at filter %d: %zu%s), credits %lld (the player's %lld)", theirs, filter, want,
                          plant == "page" ? ", planted +1" : "", credits, cash);
                d = s;
            }
            else
                d = p->page[0] == 's' ? std::to_string(std::count(page.begin(), page.end(), '[')) + " offer(s)" : page.substr(0, 60);
            // closed with the pad's B; the room ready again
            try
            {
                StepUntil(w, 600, "the page closed", [&] {
                    if (Match(w.c.Send("basepage"), "^basepage kind=0 "))
                        return true;
                    if (w.c.stepped % 30 < 10)
                        w.c.Pad(Button("B")), w.c.Step(2), w.c.Pad(0);
                    return false;
                }, 10);
                RoomReady(w);
            }
            catch (const std::exception& e)
            {
                ok = false, d += std::string("; NOT CLOSED: ") + e.what();
            }
            char t[80];
            sprintf_s(t, "; %.2f s, %u frames", Now() - t0, w.c.stepped - f0);
            add("page", p->page, "page", ok, d + where + t);
        }
    }
}

static std::mutex g_rowsMx;
static void SweepBaseRows(World& w, const SweepBase& b, const SweepBase& other, const std::string& plant, bool pages, std::vector<SweepRow>& rows)
{
    auto add = [&](const std::string& dealer, const std::string& item, const std::string& row, bool ok, const std::string& detail) {
        std::lock_guard<std::mutex> l(g_rowsMx);
        rows.push_back({b.nick, dealer, item, row, ok ? "ok" : "RED", detail});
    };
    // dock: the ids the game holds are the nicknames' (the planted fault checks another base's)
    {
        const std::string s = w.c.Send("state");
        std::smatch m;
        const SweepBase& want = plant == "dock" ? other : b;
        char ids[64];
        sprintf_s(ids, "base=0x%x system=0x%x", flhash::CreateId(want.nick), flhash::CreateId(want.system));
        const bool docked = Match(s, "mode=docked");
        const bool at = s.find(ids) != std::string::npos;
        std::regex_search(s, m, std::regex("base=\\S+ system=\\S+"));
        add("-", "-", "dock", docked && at, std::string("want ") + ids + (plant == "dock" ? " (planted: another base's)" : "") + ", game " + m.str() +
                                                (docked ? "" : " NOT DOCKED"));
        if (!docked || !at)
            return;
    }
    for (const char* side : {"trader", "equip"})
    {
        const std::string dealer = side[0] == 't' ? "commodity trader" : "equipment dealer";
        std::vector<DealRow> goods;
        std::set<std::string> seen;
        for (int filter : (side[0] == 't' ? std::vector<int>{4} : std::vector<int>{0, 1, 2, 3}))
            for (const DealRow& r : DealRows(w, side, filter))
                if (seen.insert(r.good).second)
                    goods.push_back(r);
        // the refusals first, together: each must be refused before anything is sent; then two frames, and nothing may have changed
        const Snap r0 = Look(w);
        const long long cashR = r0.cash, holdR = r0.hold;
        const auto itemsR = r0.items;
        std::vector<std::pair<std::string, std::string>> refused; // what, why
        std::vector<bool> refusedOk;
        for (const DealRow& g : goods)
        {
            if (g.reason == 0 && g.qty >= 1)
                continue;
            const std::string what = g.name + " (" + g.good + ", " + std::to_string(g.price) + ")";
            const std::string r = w.c.Send("dealprobe buy " + std::string(side) + " " + g.good + " 1");
            if (g.reason != 0 && Match(r, "not a cargo-bay purchase|free ammo"))
            {
                add(dealer, what, "refusal", true, "NOT COVERED (a hardpoint good: the window picks the hardpoint); the rule's reason " + std::to_string(g.reason));
                continue;
            }
            const bool ok = g.reason == 0 ? Match(r, "quantity 0|not a cargo-bay purchase|free ammo") : Match(r, "REFUSED before any send");
            refused.push_back({what, (g.reason == 0 ? std::string("none sold here (quantity 0): ") : "reason " + std::to_string(g.reason) + ": ") + r.substr(0, 90)});
            refusedOk.push_back(ok);
        }
        if (!refused.empty())
        {
            w.c.Step(2);
            const Snap r1 = Look(w);
            const bool still = r1.cash == cashR && r1.hold == holdR && r1.items == itemsR;
            for (size_t i = 0; i < refused.size(); ++i)
                add(dealer, refused[i].first, "refusal", refusedOk[i] && still, refused[i].second + (still ? "" : "; the credits, the hold or the items CHANGED"));
        }
        // the goods sold here: one bought, then sold back; judged by the credits and the item's own count (ammunition, nanobots and
        // batteries take no room in the hold)
        for (const DealRow& g : goods)
        {
            if (g.reason != 0 || g.qty < 1)
                continue;
            const std::string what = g.name + " (" + g.good + ", " + std::to_string(g.price) + ")";
            const Snap s0 = Look(w);
            const long long cash0 = s0.cash, hold0 = s0.hold;
            const auto items0 = s0.items;
            const std::string r = w.c.Send("dealprobe buy " + std::string(side) + " " + g.good + " 1");
            if (Match(r, "not a cargo-bay purchase|free ammo"))
            {
                add(dealer, what, "spend", true, "NOT COVERED (a hardpoint good: the window picks the hardpoint)");
                continue;
            }
            if (!Match(r, "\\bsent GFGoodBuy\\("))
            {
                add(dealer, what, "spend", false, "the rule allowed it, the probe did not send: " + r.substr(0, 120));
                continue;
            }
            std::map<std::string, long long> items1;
            std::string id;
            try
            {
                StepUntil(w, 120, "the purchase", [&] {
                    const Snap s = Look(w);
                    if (s.cash == cash0)
                        return false;
                    items1 = s.items;
                    for (const auto& x : items1)
                        if (x.second > (items0.count(x.first) ? items0.at(x.first) : 0))
                            id = x.first;
                    return !id.empty();
                });
            }
            catch (const std::runtime_error&)
            {
            }
            if (plant == "spend")
                w.c.Send("cash -1"), StepUntil(w, 120, "the planted credit", [&] { return DealNum(w, "cash") != cash0 - g.price; });
            const Snap s1 = Look(w);
            const long long cash1 = s1.cash, hold1 = s1.hold;
            const long long grew = id.empty() ? 0 : items1[id] - (items0.count(id) ? items0.at(id) : 0);
            char d[240];
            sprintf_s(d, "credits %lld -> %lld (want -%lld), item %s +%lld (want +1), hold %lld -> %lld%s", cash0, cash1, g.price,
                      id.empty() ? "none" : id.c_str(), grew, hold0, hold1, plant == "spend" ? " (planted: 1 credit taken)" : "");
            add(dealer, what, "spend", cash1 == cash0 - g.price && grew == 1, d);
            if (id.empty())
            {
                add(dealer, what, "undo", false, "no item grew: nothing to sell back");
                continue;
            }
            const long long credit = Credit1(w, side, id);
            const long long before = items1[id];
            const std::string s = w.c.Send("dealprobe sell " + std::string(side) + " " + id + " 1");
            long long now = before;
            try
            {
                StepUntil(w, 120, "the sale", [&] {
                    const Snap s = Look(w);
                    if (s.cash == cash1)
                        return false;
                    const auto& m = s.items;
                    now = m.count(id) ? m.at(id) : 0;
                    return now != before;
                });
            }
            catch (const std::runtime_error&)
            {
            }
            if (plant == "undo")
                w.c.Send("cash -1"), StepUntil(w, 120, "the planted credit", [&] { return DealNum(w, "cash") != cash1 + credit; });
            const Snap s2 = Look(w);
            const long long cash2 = s2.cash, hold2 = s2.hold;
            const long long want = items0.count(id) ? items0.at(id) : 0;
            sprintf_s(d, "item %s: credits %lld -> %lld (want +%lld, the dealer's credit), count %lld -> %lld (want %lld), hold %lld -> %lld (want %lld)%s",
                      id.c_str(), cash1, cash2, credit, before, now, want, hold1, hold2, hold0, plant == "undo" ? " (planted: 1 credit taken)" : "");
            add(dealer, what, "undo", Match(s, "^before ") && cash2 == cash1 + credit && now == want && hold2 == hold0, d);
        }
    }
    for (const char* other2 : {"ship dealer", "repair", "jobs", "jettison"})
        add(other2, "-", "-", true, "NOT COVERED (its action: no probe route without the window; pages=1 opens its page)");
    if (pages)
        SweepPages(w, plant, add);
}

static void Sweep(const std::string& which, const std::string& opts)
{
    std::string re = ".*", from = "SaveC701", plant;
    std::smatch m;
    if (std::regex_search(opts, m, std::regex("\\bbases=(\\S+)")))
        re = m[1].str();
    if (std::regex_search(opts, m, std::regex("\\bfrom=(\\S+)")))
        from = m[1].str();
    if (std::regex_search(opts, m, std::regex("\\bplant=(\\S+)")))
        plant = m[1].str();
    if (!plant.empty() && plant != "dock" && plant != "spend" && plant != "undo" && plant != "page")
        throw std::runtime_error("plant=dock|spend|undo|page");
    const bool pages = Match(opts, "\\bpages=1\\b") || plant == "page";
    const auto ks = Which(which);
    if (ks.empty())
        throw std::runtime_error("sweep <k|a-b|all> [bases=<regex>] [from=<save>] [pages=1] [plant=dock|spend|undo|page]");
    for (int k : ks)
        if (!Started(k) || !benchworld::Get(k).held)
            throw std::runtime_error("world " + std::to_string(k) + " is not started and parked (open <k> SaveC701 first)");
    // the install the worlds were made from (world.ps1 make: install.txt names another prepared install; none: the test install's mirror)
    auto installOf = [](int k) {
        std::string s;
        benchlive::ReadAll(Worlds() + "w" + g_instance + "_" + std::to_string(k) + "\\install.txt", s);
        s = Trim(s);
        return s.empty() ? std::string("hde ") + "(instance " + g_instance + ")" : s;
    };
    const std::string install = installOf(ks[0]);
    for (int k : ks)
        if (installOf(k) != install)
            throw std::runtime_error("worlds of two installs (" + install + ", " + installOf(k) + "): one install a sweep");
    std::vector<SweepBase> all = UniverseBases(WorldDir(ks[0]) + "\\DATA"), bases;
    const std::regex pick(re, std::regex::icase);
    for (const SweepBase& b : all)
        if (std::regex_search(b.nick, pick))
            bases.push_back(b);
    if (bases.empty())
        throw std::runtime_error("no base of universe.ini's " + std::to_string(all.size()) + " matches bases=" + re);
    std::string fixture;
    if (!benchlive::ReadAll(WorldDir(ks[0]) + "\\SAVE\\Accts\\SinglePlayer\\" + from + ".fl", fixture))
        throw std::runtime_error("no fixture save " + from + " in world " + std::to_string(ks[0]));
    // every base's save (named by the base's place in universe.ini: SaveW<n>) in every world's SAVE: the game reads its list of saves
    // at its start, so a world that lacked one (or held an older one) is started again (counted apart from the sweep's time)
    const double tPrep = Now();
    std::vector<std::string> saves(all.size());
    for (size_t i = 0; i < all.size(); ++i)
        saves[i] = BaseSave(fixture, all[i]); // (refused here, before any park, when the fixture's [Player] is not as expected)
    std::vector<int> restart;
    for (int k : ks)
    {
        bool wrote = false;
        for (size_t i = 0; i < all.size(); ++i)
        {
            char name[32];
            sprintf_s(name, "\\SaveW%03zu.fl", i);
            const std::string path = WorldDir(k) + "\\SAVE\\Accts\\SinglePlayer" + name;
            std::string have;
            if (benchlive::ReadAll(path, have) && have == saves[i])
                continue;
            if (!fldl::WriteFile(path, saves[i]))
                throw std::runtime_error("cannot write " + path);
            wrote = true;
        }
        if (wrote)
            restart.push_back(k);
    }
    if (!restart.empty())
    {
        for (int k : restart)
            Verb("stop " + std::to_string(k));
        const std::string err = Each(restart, [&](int k) {
            benchworld::Start(k, StartOpt());
            Park(benchworld::Get(k), from);
        });
        if (!err.empty())
            throw std::runtime_error("the worlds started again for the new saves: " + err);
        Say("sweep: %zu world(s) started again to read the %zu base saves (%.1f s, not in the sweep's time)", restart.size(), all.size(), Now() - tPrep);
    }
    std::map<std::string, size_t> placeOf; // a base's place in universe.ini: its save's number
    for (size_t i = 0; i < all.size(); ++i)
        placeOf[all[i].nick] = i;
    std::vector<SweepRow> rows;
    std::atomic<size_t> next{0};
    std::atomic<int> parked{0}, failedPark{0}, reparked{0};
    std::map<int, double> busy;
    double parkAll = 0;
    std::mutex bm;
    const double t0 = Now();
    std::vector<std::thread> th;
    for (int k : ks)
        th.emplace_back([&, k] {
            World& w = benchworld::Get(k);
            double mine = 0, parking = 0;
            for (size_t i; (i = next++) < bases.size();)
            {
                const double s = Now();
                const SweepBase& b = bases[i];
                char name[32];
                sprintf_s(name, "SaveW%03zu", placeOf.at(b.nick));
                try
                {
                    // (a park that fails is tried once more and counted: on a loaded PC the channel's 10 s answer limit was
                    // passed, 'saves' or 'state', 9 Dec 2026 at 95 % busy, 1-4 of 198 bases; a second failure is the base's RED)
                    try
                    {
                        Park(w, name);
                    }
                    catch (const std::exception& e)
                    {
                        ++reparked;
                        Say("sweep: world %d, %s: the park failed (%s): once more", k, b.nick.c_str(), e.what());
                        Park(w, name);
                    }
                    parking += Now() - s;
                    ++parked;
                    SweepBaseRows(w, b, bases[(i + 1) % bases.size()], plant, pages, rows);
                }
                catch (const std::exception& e)
                {
                    ++failedPark;
                    std::lock_guard<std::mutex> l(g_rowsMx);
                    rows.push_back({b.nick, "-", "-", "dock", "RED", std::string("the base not reached: ") + e.what()});
                }
                mine += Now() - s;
            }
            std::lock_guard<std::mutex> l(bm);
            busy[k] = mine, parkAll += parking;
        });
    for (auto& t : th)
        t.join();
    const double wall = Now() - t0;
    // the table
    SYSTEMTIME st;
    GetLocalTime(&st);
    char stamp[32];
    sprintf_s(stamp, "%04u%02u%02u_%02u%02u%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    const std::string out = Worlds() + "sweep_" + g_instance + "_" + install.substr(0, install.find(' ')) + "_" + stamp +
                            (plant.empty() ? "" : "_plant_" + plant) + ".tsv";
    std::string tsv = "base\tdealer\titem\trow\tresult\tdetail\n";
    std::sort(rows.begin(), rows.end(), [](const SweepRow& a, const SweepRow& b) { return std::tie(a.base, a.dealer, a.item, a.row) < std::tie(b.base, b.dealer, b.item, b.row); });
    std::map<std::string, std::pair<int, int>> byRow; // row -> ok, RED (covered rows only)
    int notCovered = 0;
    for (const SweepRow& r : rows)
    {
        tsv += r.base + "\t" + r.dealer + "\t" + r.item + "\t" + r.row + "\t" + r.result + "\t" + r.detail + "\n";
        if (r.detail.rfind("NOT COVERED", 0) == 0)
            ++notCovered;
        else
            (r.result == "ok" ? byRow[r.row].first : byRow[r.row].second)++;
    }
    if (!fldl::WriteFile(out, tsv))
        throw std::runtime_error("cannot write " + out);
    std::string counts;
    int red = 0;
    for (const auto& x : byRow)
        counts += " " + x.first + " " + std::to_string(x.second.first) + " ok / " + std::to_string(x.second.second) + " RED;", red += x.second.second;
    double busyAll = 0;
    for (const auto& x : busy)
        busyAll += x.second;
    Say("sweep %s (%s): %zu base(s) of universe.ini's %zu on %zu world(s), %d parked (%d on a second try), %d not reached; rows:%s %d not covered (named in the table); "
        "%.1f s wall, %.2f s a base on its world (%.2f s of it the park, the rest the rows)%s",
        which.c_str(), install.c_str(), bases.size(), all.size(), ks.size(), parked.load(), reparked.load(), failedPark.load(), counts.c_str(), notCovered, wall,
        busyAll / bases.size(), parkAll / bases.size(), plant.empty() ? "" : (" (planted: " + plant + ")").c_str());
    Say("sweep: the table %s", out.c_str());
    if (plant.empty() ? red > 0 || failedPark > 0 : byRow[plant].first > 0)
        throw std::runtime_error(plant.empty() ? std::to_string(red) + " row(s) RED" : std::to_string(byRow[plant].first) + " planted " + plant + " row(s) still ok: the check missed its fault");
}

// ---------------------------------------------------------------- one line: its verb, its time and speed
// the engine's frame count; -1 the world has ended, -2 it runs but did not answer (said on the speed line, never "no frames")
static int EngineFrames(World& w)
{
    if (!w.c.Alive())
        return -1;
    try
    {
        return static_cast<int>(Num(w.c.Send("engine state", 5000), "frames"));
    }
    catch (const std::exception&)
    {
        return w.c.Alive() ? -2 : -1;
    }
}
static bool g_quit = false;

// runs one line; false when it failed
static bool Line(const std::string& line)
{
    std::istringstream in(line);
    std::string verb, a1;
    in >> verb;
    auto rest = [&] {
        std::string r;
        std::getline(in, r);
        while (!r.empty() && r[0] == ' ')
            r.erase(0, 1);
        return r;
    };
    std::map<int, int> f0;
    for (auto& x : g_worlds)
        if (x.second->pid)
            f0[x.first] = EngineFrames(*x.second);
    const int failed0 = g_failed;
    const double t0 = Now();
    std::string err;
    Say("> %s", line.c_str());
    try
    {
        if (verb == "open")
        {
            in >> a1;
            Open(a1, rest());
        }
        else if (verb == "names")
        {
            for (const Name& n : kNames)
                Say("  %-9s %s  (the game's `%s`)", n.name, n.about, n.cmd[0] == '@' ? "dealprobe state / items" : n.cmd);
            Say("  hud2.<field>  one field of HUD 2's model, e.g. hud2.own.hull, hud2.target.id, hud2.weapons.guns[0].name");
        }
        else if (verb == "get")
        {
            in >> a1;
            std::vector<std::string> names;
            for (std::string n; in >> n;)
                names.push_back(n);
            GetNames(a1, names);
        }
        else if (verb == "buycheck")
        {
            in >> a1;
            const std::string good = rest();
            std::atomic<int> bad{0};
            const std::string e = Each(Which(a1), [&](int k) {
                if (!BuyCheck(benchworld::Get(k), good))
                    ++bad;
            });
            if (!e.empty())
                throw std::runtime_error(e);
            if (bad)
                throw std::runtime_error(std::to_string(bad.load()) + " world(s) NOT PROVEN");
        }
        else if (verb == "sweep")
        {
            in >> a1;
            Sweep(a1, rest());
        }
        else if (verb == "status")
            Status();
        else if (verb == "quit")
            StopAll(), g_quit = true;
        else
            Verb(line);
    }
    catch (const std::exception& e)
    {
        err = e.what();
    }
    const double wall = Now() - t0;
    long long frames = 0;
    int worlds = 0, unread = 0;
    for (auto& x : g_worlds)
        if (x.second->pid)
        {
            const int now = EngineFrames(*x.second);
            const auto it = f0.find(x.first);
            const int before = it == f0.end() ? 0 : it->second;
            unread += now == -2 || before == -2;
            if (now >= 0 && before >= 0 && now > before)
                frames += now - before, ++worlds;
        }
    const bool ok = err.empty() && g_failed == failed0;
    char speed[200];
    if (unread)
        sprintf_s(speed, "frames not read on %d world(s) (the engine did not answer `engine state`): no speed", unread);
    else if (frames > 0)
        sprintf_s(speed, "%lld frames on %d world(s) = %.2f s of 1x game time: x%.1f of 1x", frames, worlds, frames / 60.0,
                  frames / 60.0 / std::max(wall, 1e-6));
    else
        sprintf_s(speed, "no frames (a read: one 1x frame is 16.7 ms: x%.1f of it)", (1.0 / 60.0) / std::max(wall, 1e-6));
    if (!err.empty())
        Say("FAILED %s: %s", line.c_str(), err.c_str());
    Say("= %s %.3f s wall; %s", ok ? "ok" : "FAILED", wall, speed);
    return ok;
}

// ---------------------------------------------------------------- the pipe (4-byte length, then the text; each way)
static std::string PipeName() { return "\\\\.\\pipe\\FLbenchWorld_" + g_instance; }
// (the host's end is overlapped: each transfer waits on its own event; the caller's is plain, ev nullptr)
static bool Xfer(HANDLE h, HANDLE ev, bool write, char* p, DWORD n)
{
    for (DWORD done = 0, k = 0; done < n; done += k)
    {
        OVERLAPPED ov = {};
        ov.hEvent = ev;
        k = 0;
        BOOL r = write ? WriteFile(h, p + done, n - done, &k, ev ? &ov : nullptr) : ReadFile(h, p + done, n - done, &k, ev ? &ov : nullptr);
        if (!r && ev && GetLastError() == ERROR_IO_PENDING)
            r = GetOverlappedResult(h, &ov, &k, TRUE);
        if (!r || !k)
            return false;
    }
    return true;
}
static bool SendMsg(HANDLE h, HANDLE ev, std::string s)
{
    uint32_t n = static_cast<uint32_t>(s.size());
    return Xfer(h, ev, true, reinterpret_cast<char*>(&n), 4) && (!n || Xfer(h, ev, true, &s[0], n));
}
static bool RecvMsg(HANDLE h, HANDLE ev, std::string& s)
{
    uint32_t n = 0;
    if (!Xfer(h, ev, false, reinterpret_cast<char*>(&n), 4) || n > (64u << 20))
        return false;
    s.assign(n, '\0');
    return !n || Xfer(h, ev, false, &s[0], n);
}

static int Host(int idleMin)
{
    // (one log per host start, kept: the evidence of what was measured)
    SYSTEMTIME st;
    GetLocalTime(&st);
    char stamp[32];
    sprintf_s(stamp, "%04u%02u%02u_%02u%02u%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    const std::string logPath = Worlds() + "host_" + g_instance + "_" + stamp + ".log";
    CreateDirectoryA(Worlds().c_str(), nullptr);
    HANDLE ev = CreateEventA(nullptr, TRUE, FALSE, nullptr), ioev = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    auto make = [&](bool first) {
        return CreateNamedPipeA(PipeName().c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | (first ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0),
                                PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, PIPE_UNLIMITED_INSTANCES,
                                1 << 16, 1 << 16, 0, nullptr);
    };
    HANDLE pipe = make(true);
    if (pipe == INVALID_HANDLE_VALUE)
        return fprintf(stderr, "flbench world --host: %s is taken (a host for instance %s runs already?) or not made (error %lu)\n",
                       PipeName().c_str(), g_instance.c_str(), GetLastError()),
               4;
    printf("flbench world --host: instance %s, pipe %s, root %s, ends after %d idle minute(s) or `quit`; log %s\n", g_instance.c_str(),
           PipeName().c_str(), Root().c_str(), idleMin, logPath.c_str());
    fflush(stdout);
    // every Say from here goes to the log; a call's answer is what the log gained during it
    // (shared for reading: freopen_s would open it unshared, and the answer is read back from it)
    FILE* log = _fsopen(logPath.c_str(), "wb", _SH_DENYNO);
    if (!log || _dup2(_fileno(log), _fileno(stdout)) != 0)
        return fprintf(stderr, "flbench world --host: cannot write %s\n", logPath.c_str()), 1;
    double last = Now();
    for (;;)
    {
        OVERLAPPED ov = {};
        ov.hEvent = ev;
        ResetEvent(ev);
        bool connected = ConnectNamedPipe(pipe, &ov) != 0;
        if (!connected && GetLastError() == ERROR_PIPE_CONNECTED)
            connected = true;
        else if (!connected && GetLastError() == ERROR_IO_PENDING)
        {
            while (WaitForSingleObject(ev, 1000) == WAIT_TIMEOUT)
                if (Now() - last > idleMin * 60.0)
                    break;
            DWORD k = 0;
            connected = HasOverlappedIoCompleted(&ov) && GetOverlappedResult(pipe, &ov, &k, FALSE);
            if (!connected)
                CancelIo(pipe);
        }
        if (!connected)
        {
            if (Now() - last > idleMin * 60.0)
            {
                Say("host: %d idle minute(s): every world stopped, the host ends", idleMin);
                break;
            }
            DisconnectNamedPipe(pipe);
            continue;
        }
        std::string req;
        if (RecvMsg(pipe, ioev, req))
        {
            const double tReq = Now();
            std::istringstream in(req);
            std::string l, root, ans;
            std::getline(in, root);
            int failed = 0;
            if (_stricmp(root.c_str(), ("root=" + Root()).c_str()) != 0)
                ans = "REFUSED: this host holds the worlds of " + Root() + ", the call came from " + root.substr(5) + "\n", failed = 4;
            else
            {
                fflush(stdout);
                const long long at = _ftelli64(stdout);
                while (std::getline(in, l) && !g_quit)
                {
                    while (!l.empty() && (l.back() == '\r' || l.back() == ' '))
                        l.pop_back();
                    if (l.empty() || l[0] == '#')
                        continue;
                    if (!Line(l))
                        failed = 1;
                }
                fflush(stdout);
                std::ifstream f(logPath, std::ios::binary);
                f.seekg(at);
                // (the sweep's own parks stay in the log, not in the answer: one line a base)
                const std::regex sweepPark("^park \\d+ SaveW\\d+: ");
                bool dropped = false;
                for (std::string x; std::getline(f, x);)
                {
                    const bool drop = std::regex_search(x, sweepPark) || (dropped && x.rfind(")", 0) == 0);
                    if (!drop)
                        ans += x + "\n";
                    dropped = drop;
                }
            }
            char took[96];
            sprintf_s(took, "host: %.3f s for the call\n", Now() - tReq);
            SendMsg(pipe, ioev, ans + took + "#exit " + std::to_string(failed) + "\n");
            FlushFileBuffers(pipe);
        }
        DisconnectNamedPipe(pipe);
        last = Now();
        if (g_quit)
            break;
    }
    StopAll();
    CloseHandle(pipe);
    if (g_job)
        CloseHandle(g_job);
    return 0;
}

static int Call(const std::vector<std::string>& lines)
{
    std::string req = "root=" + Root() + "\n";
    for (const std::string& l : lines)
        req += l + "\n";
    HANDLE h = INVALID_HANDLE_VALUE;
    const double t0 = Now();
    for (;;)
    {
        h = CreateFileA(PipeName().c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE)
            break;
        if (GetLastError() == ERROR_PIPE_BUSY && Now() - t0 < 1800) // (another call runs: wait for it, at most 30 min)
        {
            WaitNamedPipeA(PipeName().c_str(), 5000);
            continue;
        }
        return fprintf(stderr,
                       "flbench world --call: no host for instance %s (error %lu). Start one from PowerShell, in the background:\n"
                       "  & '%s\\build\\bench\\flbench.exe' world --host --instance %s\n",
                       g_instance.c_str(), GetLastError(), Root().c_str(), g_instance.c_str()),
               3;
    }
    const double tConnected = Now();
    std::string ans;
    const bool ok = SendMsg(h, nullptr, req) && RecvMsg(h, nullptr, ans);
    const double tAnswered = Now();
    CloseHandle(h);
    if (!ok)
        return fprintf(stderr, "flbench world --call: the host did not answer (ended?)\n"), 3;
    int code = 1;
    const size_t e = ans.rfind("#exit ");
    if (e != std::string::npos)
        code = atoi(ans.c_str() + e + 6), ans.erase(e);
    fwrite(ans.data(), 1, ans.size(), stdout);
    // the whole call from this program's start (its start, the pipe, the host's work)
    FILETIME c, x, k, u, now;
    GetProcessTimes(GetCurrentProcess(), &c, &x, &k, &u);
    GetSystemTimeAsFileTime(&now);
    auto q = [](FILETIME f) { return (static_cast<unsigned long long>(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    const double whole = (q(now) - q(c)) / 1e7;
    printf("call: %.3f s from this program's start to the answer (the program's start %.3f s, waiting for the host %.3f s, the call "
           "%.3f s; %zu line(s); exit %d)\n",
           whole, whole - (Now() - t0), tConnected - t0, tAnswered - tConnected, lines.size(), code);
    return code;
}

int Main(int argc, char** argv)
{
    bool host = false, call = false;
    int idle = 20;
    std::vector<std::string> lines;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--host")
            host = true;
        else if (a == "--call")
            call = true;
        else if (a == "--instance" && i + 1 < argc)
            g_instance = argv[++i];
        else if (a == "--idle" && i + 1 < argc)
            idle = std::max(1, atoi(argv[++i]));
        else if (a == "-" && call)
        {
            for (std::string l; std::getline(std::cin, l);)
                lines.push_back(l);
        }
        else if (call)
            lines.push_back(a);
        else
            return fprintf(stderr, "%s", kHelp), 1;
    }
    if (!std::regex_match(g_instance, std::regex("\\d{1,2}")) || host == call)
        return fprintf(stderr, "%s", kHelp), 1;
    if (host)
        return Host(idle);
    if (lines.empty())
        return fprintf(stderr, "%s", kHelp), 1;
    return Call(lines);
}
} // namespace benchface
