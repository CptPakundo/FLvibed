// The holographic reticle's looks resolved offline over an install's DATA (core\game\screens\reticle_look.h): every ship
// a dealer sells with its stock equipment, then every piece of equipment sold, each resolved or its fallback with the
// missing link. The cheapest test of a mod's data: no game, seconds. `build.cmd looks` -> build\looks\flreticlelooks.exe.
//   flreticlelooks --install <folder> [--install <folder> ...] [--loadout <nickname>]... [--out <file>] [--detail] [--patterns]
// --patterns: each ship's looks as the HoloHUD's meters take them (modules\hud\src\h2\h2_pattern.h PatternsOf: the shield and
// hull bands, the engine, the thruster), a row each with its key's ids (a model's own ship_key, shield_key, engine_key,
// thruster_key), then per meter: resolved, the pictures and items, each fallback counted by its reason.
// Several --install folders are read as one install, the first that holds a file wins (a mod's folder over the base
// game's: upstream HD Edition's repository over vanilla 1.1). The ships and equipment sold come from freelancer.ini's
// [Data] markets and goods files (market [BaseGood] marketgood -> goods [Good] category ship: hull -> [Good] shiphull
// ship, addon = <equipment>; category equipment: equipment); the names from the [Resources] DLLs (ids_name).
#include "../../core/game/screens/reticle_look.h"
#include "../../modules/hud/src/h2/h2_pattern.h"

#include "../../core/game/flhash.h"
#include "../../core/game/ini.h"
#include "../../core/str.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <set>

namespace
{
using str::Lower;

struct DirFiles : reticlelook::Files
{
    std::vector<std::string> roots;
    bool Read(const std::string& path, std::vector<uint8_t>& out) const override
    {
        for (const std::string& r : roots)
        {
            std::ifstream in(r + "\\" + path, std::ios::binary);
            if (!in)
                continue;
            out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            return true;
        }
        return false;
    }
    std::string Find(const std::string& path) const
    {
        for (const std::string& r : roots)
            if (GetFileAttributesA((r + "\\" + path).c_str()) != INVALID_FILE_ATTRIBUTES)
                return r + "\\" + path;
        return {};
    }
};

double Ms(std::chrono::steady_clock::time_point a) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); }

// The game's strings: ids_name >> 16 is the DLL's place (0 = EXE\resources.dll, then freelancer.ini [Resources] DLL in order).
struct Names
{
    std::vector<HMODULE> dlls;
    void Load(const DirFiles& f, const std::vector<ini::Section>& fl)
    {
        std::vector<std::string> list = {"resources.dll"};
        for (const ini::Section& s : fl)
            if (s.type == "resources")
                for (const std::string& v : s.All("dll"))
                    list.push_back(v);
        for (const std::string& n : list)
        {
            const std::string p = f.Find("EXE\\" + n);
            dlls.push_back(p.empty() ? nullptr : LoadLibraryExA(p.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE));
        }
    }
    std::string Of(int ids) const
    {
        const unsigned dll = static_cast<unsigned>(ids) >> 16;
        if (ids <= 0 || dll >= dlls.size() || !dlls[dll])
            return "";
        wchar_t w[256] = {};
        if (LoadStringW(dlls[dll], static_cast<UINT>(ids) & 0xFFFF, w, 255) <= 0)
            return "";
        char a[512] = {};
        WideCharToMultiByte(CP_UTF8, 0, w, -1, a, sizeof a - 1, nullptr, nullptr);
        return a;
    }
};

std::string Hex6(uint32_t v)
{
    char b[8];
    snprintf(b, sizeof b, "%06X", v & 0xFFFFFF);
    return b;
}
std::string Short(reticlelook::Why w, const std::string& detail)
{
    return std::string("FALLBACK ") + reticlelook::WhyName(w) + (detail.empty() ? "" : " (" + detail + ")");
}
std::string MeterCell(const reticlelook::Meter& m, bool two)
{
    if (!m.ok)
        return Short(m.why, m.detail);
    std::string s = m.effect + ":";
    auto ramp = [](const alefx::MeterFx& x) {
        if (!x.ok)
            return std::string(" dark");
        std::string r;
        for (int i = 0; i < alefx::kRamp; ++i)
            r += " " + Hex6(x.raw[i]);
        return r;
    };
    s += ramp(m.a);
    if (two)
        s += " |" + ramp(m.b);
    return s;
}
} // namespace

int main(int argc, char** argv)
{
    DirFiles files;
    std::string outPath;
    bool detail = false, patterns = false;
    std::set<std::string> wanted; // --loadout <nickname>: a [Loadout] resolved as a flown ship (the story's first ship, a mod's)
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--install" && i + 1 < argc)
            files.roots.push_back(argv[++i]);
        else if (a == "--out" && i + 1 < argc)
            outPath = argv[++i];
        else if (a == "--detail")
            detail = true;
        else if (a == "--patterns")
            patterns = true;
        else if (a == "--loadout" && i + 1 < argc)
            wanted.insert(Lower(argv[++i]));
        else
        {
            fprintf(stderr, "usage: flreticlelooks --install <folder> [--install <folder> ...] [--loadout <nickname>]... [--out <file>] [--detail] [--patterns]\n");
            return 2;
        }
    }
    if (files.roots.empty())
    {
        fprintf(stderr, "name the install: --install <folder>\n");
        return 2;
    }
    FILE* out = stdout;
    if (!outPath.empty() && fopen_s(&out, outPath.c_str(), "wb") != 0)
    {
        fprintf(stderr, "cannot write %s\n", outPath.c_str());
        return 2;
    }

    auto t0 = std::chrono::steady_clock::now();
    reticlelook::Data data;
    const bool ok = reticlelook::ReadData(files, reticlelook::Inputs(), data);
    const double tablesMs = Ms(t0);
    fprintf(out, "# reticle looks over");
    for (const std::string& r : files.roots)
        fprintf(out, " %s", r.c_str());
    fprintf(out, "\n# tables: %s, %d files (%d missing), %zu equipment, %zu ships, %zu effects, %zu visual effects, %zu fuses; %.1f ms\n",
            ok ? "read" : "NOT READ", data.files, data.filesMissing, data.items.size(), data.ships.size(), data.effects.size(), data.vis.size(),
            data.fuses.size(), tablesMs);
    fprintf(out, "# name table: %s; MAX_ENGINE_FX_THROTTLE %.3f from %s\n", data.crcFrom.c_str(), data.maxFxThrottle, data.maxFxFrom.c_str());
    if (!ok)
        return fprintf(out, "# no data: %s\n", data.detail.c_str()), 1;

    // what is sold: the markets' goods, the goods' meaning
    std::vector<uint8_t> b;
    std::vector<ini::Section> fl;
    if (files.Read("EXE\\freelancer.ini", b))
        fl = ini::Parse(std::vector<char>(b.begin(), b.end()));
    Names names;
    names.Load(files, fl);
    std::vector<std::string> marketFiles, goodFiles;
    for (const ini::Section& s : fl)
        if (s.type == "data")
        {
            for (const std::string& v : s.All("markets"))
                marketFiles.push_back("DATA\\" + v);
            for (const std::string& v : s.All("goods"))
                goodFiles.push_back("DATA\\" + v);
        }
    std::set<std::string> sold;
    for (const std::string& f : marketFiles)
        if (files.Read(f, b))
            for (const ini::Section& s : ini::Parse(std::vector<char>(b.begin(), b.end())))
                if (s.type == "basegood")
                    for (const std::string& v : s.All("marketgood"))
                        sold.insert(Lower(ini::Fields(v)[0]));
    struct Good
    {
        std::string category, hull, ship, equipment;
        std::vector<std::string> addons;
    };
    std::map<std::string, Good> goods;
    for (const std::string& f : goodFiles)
        if (files.Read(f, b))
            for (const ini::Section& s : ini::Parse(std::vector<char>(b.begin(), b.end())))
                if (s.type == "good")
                    if (const std::string* n = s.Get("nickname"))
                    {
                        Good g;
                        auto low = [&](const char* k) { const std::string* v = s.Get(k); return v ? Lower(*v) : std::string(); };
                        g.category = low("category"), g.hull = low("hull"), g.ship = low("ship"), g.equipment = low("equipment");
                        for (const std::string& v : s.All("addon"))
                            g.addons.push_back(Lower(ini::Fields(v)[0]));
                        goods[Lower(*n)] = g;
                    }

    // the loadouts asked for by name: [Data] loadouts [Loadout] nickname, archetype, equip = <item>[, hardpoint]
    struct Loadout
    {
        std::string ship;
        std::vector<std::string> equip;
    };
    std::map<std::string, Loadout> loadouts;
    if (!wanted.empty())
        for (const ini::Section& s : fl)
            if (s.type == "data")
                for (const std::string& v : s.All("loadouts"))
                    if (files.Read("DATA\\" + v, b))
                        for (const ini::Section& l : ini::Parse(std::vector<char>(b.begin(), b.end())))
                            if (const std::string* n = l.Get("nickname"); n && l.type == "loadout" && wanted.count(Lower(*n)))
                            {
                                Loadout lo;
                                lo.ship = l.Get("archetype") ? Lower(*l.Get("archetype")) : std::string();
                                for (const std::string& e : l.All("equip"))
                                    lo.equip.push_back(Lower(ini::Fields(e)[0]));
                                loadouts[Lower(*n)] = lo;
                            }

    alefx::Rules rules; // HUD 2's identity colours and the readability limits: the ramps show both forms (ramp / own)
    std::string details, patRows;
    struct PatStat
    {
        int ok = 0;
        std::set<std::string> pictures, items;
        std::map<std::string, int> why; // a fallback's reason (its missing link) -> ships
        std::map<std::string, int> from; // a resolved meter's source key (the engine's: trail_effect_player / flame_effect) -> ships
    } patStats[h2::kPatMeters];
    int ships = 0, shipsAllOk = 0;
    double shipMsMax = 0, shipMsSum = 0;
    std::map<std::string, std::pair<float, float>> fires; // a damage fire's picture: light of its first frame, of the frame kFireAt
    std::vector<std::pair<std::string, std::pair<std::string, std::vector<std::string>>>> rows; // (label, (ship, addons))
    for (const std::string& pkg : sold)
    {
        const auto gp = goods.find(pkg);
        if (gp == goods.end() || gp->second.category != "ship")
            continue;
        const auto gh = goods.find(gp->second.hull);
        if (gh == goods.end() || gh->second.ship.empty())
        {
            fprintf(out, "# %s: the package's hull good is missing\n", pkg.c_str());
            continue;
        }
        rows.push_back({pkg, {gh->second.ship, gp->second.addons}});
    }
    const size_t soldRows = rows.size();
    for (const std::string& w : wanted)
        if (const auto lo = loadouts.find(w); lo != loadouts.end())
            rows.push_back({w, {lo->second.ship, lo->second.equip}});
        else
            fprintf(out, "# loadout %s: not in the [Data] loadouts files\n", w.c_str());
    fprintf(out, "\n## ships sold (stock equipment), then the loadouts asked for\nname\tship\tshield\thull\tstages\tengine charge | cruise\tthruster\tguns, launchers\tms\n");
    for (size_t r = 0; r < rows.size(); ++r)
    {
        const std::string& pkg = rows[r].first;
        const std::string& shipNick = rows[r].second.first;
        if (r == soldRows)
            fprintf(out, "# loadouts\n");
        reticlelook::Key key;
        key.ship = flhash::CreateId(shipNick);
        for (const std::string& a : rows[r].second.second)
        {
            const uint32_t id = flhash::CreateId(a);
            const auto it = data.items.find(id);
            if (it == data.items.end())
                continue;
            const std::string& k = it->second.kind;
            if (k == "shieldgenerator" && !key.shield)
                key.shield = id;
            else if (k == "engine" && !key.engine)
                key.engine = id;
            else if (k == "thruster" && !key.thruster)
                key.thruster = id;
            else if (k == "gun" || k == "minedropper" || k == "countermeasuredropper")
                key.weapons.push_back(id);
        }
        reticlelook::Cache cache; // cold: what one ship change costs with nothing kept
        t0 = std::chrono::steady_clock::now();
        const reticlelook::Look look = reticlelook::Resolve(data, files, key, rules, cache);
        const double ms = Ms(t0);
        ++ships, shipMsSum += ms, shipMsMax = std::max(shipMsMax, ms);
        const auto si = data.ships.find(key.ship);
        const std::string name = si != data.ships.end() ? names.Of(si->second.idsName) : std::string();
        int stOk = 0;
        std::string stages;
        for (const reticlelook::Stage& st : look.stages)
        {
            stOk += st.ok;
            if (st.ok)
            {
                fires[st.tex] = {st.lightFirst, st.lightAt};
                char c[96];
                snprintf(c, sizeof c, " %.0f%%:%s", 100 * st.share, Hex6(st.tone).c_str());
                stages += c;
            }
        }
        const bool allOk = look.shield.ok && look.hull.ok && look.engine.ok && look.stagesWhy == reticlelook::Why::None;
        shipsAllOk += allOk;
        std::string weapons;
        for (const reticlelook::Gun& g : look.guns)
            weapons += (weapons.empty() ? "" : "; ") + g.item + " " + (g.ok ? g.from + " " + Hex6(g.tone) : Short(g.why, g.detail));
        for (const reticlelook::Launcher& l : look.launchers)
            weapons += (weapons.empty() ? "" : "; ") + l.item + " " + (l.ok ? l.from + " " + Hex6(l.tone) : Short(l.why, l.detail));
        fprintf(out, "%s\t%s\t%s\t%s\t%d/%zu%s\t%s\t%s\t%s\t%.1f\n", name.empty() ? "?" : name.c_str(), shipNick.c_str(),
                look.shield.ok ? (look.shield.item + " " + look.shield.tiers[look.shield.look].fx.nick + " " + Hex6(look.shield.tone)).c_str()
                               : (look.shield.item + " " + Short(look.shield.why, look.shield.detail)).c_str(),
                look.hull.ok ? (look.hull.tiers[look.hull.look].fx.nick + " " + Hex6(look.hull.tone)).c_str() : Short(look.hull.why, look.hull.detail).c_str(),
                stOk, look.stages.size(), stages.c_str(), (look.engine.item + " " + MeterCell(look.engine, true)).c_str(),
                look.thruster.why == reticlelook::Why::NoItem ? "none with the ship" : MeterCell(look.thruster, false).c_str(),
                weapons.empty() ? "none with the ship" : weapons.c_str(), ms);
        if (detail)
            details += "\n### " + (name.empty() ? shipNick : name) + " (" + pkg + ")\n" + reticlelook::Text(look);
        if (patterns)
        {
            h2::Patterns p;
            h2::PatternsOf(&look, "", p);
            char ids[80];
            snprintf(ids, sizeof ids, "%u %u %u %u", key.ship, key.shield, key.engine, key.thruster);
            patRows += (name.empty() ? "?" : name) + "\t" + shipNick + "\t" + ids;
            for (int i = 0; i < h2::kPatMeters; ++i)
            {
                const h2::PatternIn& m = p.meter[i];
                PatStat& st = patStats[i];
                if (m.ok)
                    ++st.ok, st.pictures.insert(m.tile.tex), st.items.insert(m.item), ++st.from[m.source];
                else
                    ++st.why[m.why.substr(0, m.why.find(':'))];
                patRows += "\t" + (m.ok ? m.item + " " + m.tile.tex : "FALLBACK " + m.why);
            }
            patRows += "\n";
            if (detail)
                details += h2::PatternsText(p);
        }
    }
    fprintf(out, "# %d ships, %d with shield, hull, stages and engine all resolved; resolve %.1f ms each on average, %.1f ms at most (cold cache)\n",
            ships, shipsAllOk, ships ? shipMsSum / ships : 0.0, shipMsMax);
    if (patterns)
    {
        fprintf(out, "\n## the HoloHUD's meter patterns (h2_pattern.h PatternsOf) of the ships above\nname\tship\tkey ids: ship shield engine thruster\t"
                     "shield\thull\tengine\tthruster\tflame\n%s",
                patRows.c_str());
        for (int i = 0; i < h2::kPatMeters; ++i)
        {
            const PatStat& st = patStats[i];
            std::string pics, falls;
            for (const std::string& s : st.pictures)
                pics += (pics.empty() ? "" : ", ") + s;
            for (const auto& w : st.why)
                falls += (falls.empty() ? "" : "; ") + w.first + " " + std::to_string(w.second);
            if (st.from.size() > 1 || (st.from.size() == 1 && !st.from.begin()->first.empty())) // (the resolved ones by their source)
            {
                pics += "; from";
                for (const auto& f : st.from)
                    pics += " " + (f.first.empty() ? std::string("-") : f.first) + " " + std::to_string(f.second);
            }
            fprintf(out, "# %s: %d of %d resolved, %zu items, pictures: %s; fallbacks: %s\n", h2::kPatternMeterNames[i], st.ok, ships, st.items.size(),
                    pics.empty() ? "none" : pics.c_str(), falls.empty() ? "none" : falls.c_str());
        }
    }

    // every piece of equipment sold, alone
    fprintf(out, "\n## equipment sold\nname\titem\tkind\tlook\n");
    reticlelook::Cache cache;
    int items = 0, itemsOk = 0;
    std::set<std::string> seen;
    for (const std::string& gname : sold)
    {
        const auto g = goods.find(gname);
        if (g == goods.end() || g->second.category != "equipment" || g->second.equipment.empty() || !seen.insert(g->second.equipment).second)
            continue;
        const uint32_t id = flhash::CreateId(g->second.equipment);
        const auto it = data.items.find(id);
        if (it == data.items.end())
            continue;
        const std::string& k = it->second.kind;
        reticlelook::Key key;
        if (k == "shieldgenerator")
            key.shield = id;
        else if (k == "engine")
            key.engine = id;
        else if (k == "thruster")
            key.thruster = id;
        else if (k == "gun" || k == "minedropper" || k == "countermeasuredropper")
            key.weapons.push_back(id);
        else
            continue;
        const reticlelook::Look look = reticlelook::Resolve(data, files, key, rules, cache);
        std::string cell;
        bool good = false;
        if (key.shield)
            good = look.shield.ok, cell = good ? look.shield.tiers[look.shield.look].fx.nick + " " + Hex6(look.shield.tone) : Short(look.shield.why, look.shield.detail);
        else if (key.engine)
            good = look.engine.ok, cell = MeterCell(look.engine, true);
        else if (key.thruster)
            good = look.thruster.ok, cell = MeterCell(look.thruster, false);
        else if (!look.guns.empty())
        {
            const reticlelook::Gun& gn = look.guns[0];
            good = gn.ok;
            char d[32];
            snprintf(d, sizeof d, "draw %.0f/s ", gn.draw);
            cell = d + (gn.ok ? gn.from + " " + gn.effect + " " + Hex6(gn.tone) : Short(gn.why, gn.detail));
        }
        else if (!look.launchers.empty())
        {
            const reticlelook::Launcher& l = look.launchers[0];
            good = l.ok, cell = "launcher " + (l.ok ? l.from + " " + l.effect + " " + Hex6(l.tone) : Short(l.why, l.detail));
        }
        ++items, itemsOk += good;
        const std::string name = names.Of(it->second.idsName);
        fprintf(out, "%s\t%s\t%s\t%s\n", name.empty() ? "?" : name.c_str(), it->second.nick.c_str(), k.c_str(), cell.c_str());
    }
    fprintf(out, "# %d pieces of equipment, %d resolved\n", items, itemsOk);

    fprintf(out, "\n## damage fires: light of the picture's first frame against the frame %.1f through its flipbook\n", reticlelook::kFireAt);
    for (const auto& f : fires)
        fprintf(out, "%s\tfirst %.4f\tat %.1f %.4f\n", f.first.c_str(), f.second.first, reticlelook::kFireAt, f.second.second);
    if (detail)
        fprintf(out, "\n## every ship in full\n%s", details.c_str());
    if (out != stdout)
        fclose(out);
    return 0;
}
