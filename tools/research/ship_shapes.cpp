// The threat sphere's ship outlines resolved offline over an install's DATA (core\game\shipshape.h, audit 284_ S4): every
// [Ship] of freelancer.ini's [Data] ships files, its outline (vertices, parts, box and middle) or the missing link, the time
// each took and all of them, and a second reading of the same model as a check (modules\hud\src\npcicons_rules.h
// TopDown: the triangles' x / z extents, by the meshes' index lists, against the box). Then the scanners: every [Scanner]
// range, and the one each ship package of the goods files carries (the threat sphere's "near", 284_ section 5).
// `build.cmd looks` -> build\looks\flshipshapes.exe.
//   flshipshapes --install <folder> [--install <folder> ...] [--out <file>]
// Several --install folders are read as one install, the first that holds a file wins (a mod's folder over the base
// game's: upstream HD Edition's repository over vanilla 1.1).
#include "../../core/game/shipshape.h"

#include "../../core/game/flhash.h"
#include "../../core/game/ini.h"
#include "../../core/game/utf.h"
#include "../../core/str.h"
#include "../../modules/hud/src/npcicons_rules.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <set>

namespace
{
using str::Lower;

struct DirFiles : shipshape::Files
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
};

// a picture's or an outline's bytes as one number: two runs of this tool, before and after a change of the reader, compared
uint64_t Hash(const void* p, size_t n)
{
    uint64_t k = 14695981039346656037ull;
    for (size_t i = 0; i < n; ++i)
        k = (k ^ static_cast<const uint8_t*>(p)[i]) * 1099511628211ull;
    return k;
}

double Ms(std::chrono::steady_clock::time_point a) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); }

std::vector<ini::Section> Ini(const DirFiles& f, const std::string& path)
{
    std::vector<uint8_t> b;
    return f.Read(path, b) ? ini::Parse(std::vector<char>(b.begin(), b.end())) : std::vector<ini::Section>();
}
} // namespace

int main(int argc, char** argv)
{
    DirFiles files;
    std::string outPath;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--install" && i + 1 < argc)
            files.roots.push_back(argv[++i]);
        else if (a == "--out" && i + 1 < argc)
            outPath = argv[++i];
        else
        {
            fprintf(stderr, "usage: flshipshapes --install <folder> [--install <folder> ...] [--out <file>]\n");
            return 2;
        }
    }
    if (files.roots.empty())
        return fprintf(stderr, "name the install: --install <folder>\n"), 2;
    FILE* out = stdout;
    if (!outPath.empty() && fopen_s(&out, outPath.c_str(), "wb") != 0)
        return fprintf(stderr, "cannot write %s\n", outPath.c_str()), 2;

    const auto t0 = std::chrono::steady_clock::now();
    shipshape::Table table;
    const bool ok = shipshape::ReadTable(files, table, shipshape::Kind::Ship);
    const double tableMs = Ms(t0);
    fprintf(out, "# ship outlines over");
    for (const std::string& r : files.roots)
        fprintf(out, " %s", r.c_str());
    fprintf(out, "\n# table: %s, %d ships files (%d missing), %zu ships, %d nicknames met again; %.1f ms\n", ok ? "read" : "NOT READ", table.files,
            table.filesMissing, table.rows.size(), table.duplicates, tableMs);
    if (!ok)
        return fprintf(out, "# no data: %s\n", table.detail.c_str()), 1;

    std::vector<std::pair<std::string, uint32_t>> order; // by nickname
    for (const auto& [id, s] : table.rows)
        order.push_back({Lower(s.nick), id});
    std::sort(order.begin(), order.end());
    fprintf(out, "\n## every ship: outline or missing link\tms\tlibraries of another declared stride\tcheck (TopDown x / z extents)\twhat is drawn, as numbers to compare two runs by\n");
    std::map<std::string, int> whys;
    int resolved = 0, checked = 0, checkDiffer = 0, strideShips = 0;
    double sum = 0, max = 0, sumOk = 0, maxOk = 0;
    std::string maxNick;
    const auto all0 = std::chrono::steady_clock::now();
    for (const auto& [nick, id] : order)
    {
        const auto s0 = std::chrono::steady_clock::now();
        const shipshape::Shape s = shipshape::Resolve(table, files, id);
        const double ms = Ms(s0);
        sum += ms;
        if (ms > max)
            max = ms, maxNick = nick;
        ++whys[shipshape::WhyName(s.why)];
        std::string check = "-";
        if (s.ok())
        {
            ++resolved, sumOk += ms, maxOk = std::max(maxOk, ms);
            strideShips += s.strideOther > 0;
            {
                const shipshape::Model model = shipshape::ModelOf(table, files, id, shipshape::Lines::None);
                const std::vector<npcicons::Tri2> tris = npcicons::TopDown(model);
                float lx = 1e30f, hx = -1e30f, lz = 1e30f, hz = -1e30f;
                for (const npcicons::Tri2& t : tris)
                    for (int k = 0; k < 3; ++k)
                        lx = std::min(lx, t.x[k]), hx = std::max(hx, t.x[k]), lz = std::min(lz, t.y[k]), hz = std::max(hz, t.y[k]);
                char c[128];
                const bool same = !tris.empty() && std::fabs(lx - s.lo[0]) < 0.05f && std::fabs(hx - s.hi[0]) < 0.05f &&
                                  std::fabs(lz - s.lo[2]) < 0.05f && std::fabs(hz - s.hi[2]) < 0.05f;
                if (same)
                    snprintf(c, sizeof c, "same");
                else
                    snprintf(c, sizeof c, "DIFFERS: %zu triangles, x %.2f..%.2f z %.2f..%.2f", tris.size(), lx, hx, lz, hz);
                check = c, ++checked, checkDiffer += !same;
                // what is drawn of it: the outline's 96 points and box, the icon's mask as the NPC icons keep it, the own
                // ship's picture (h2_picread.h Ship: the mask baked 92 px)
                npcicons::Mask m;
                const bool mask = npcicons::Silhouette(tris, 256, npcicons::WidthFloor(model.type), m);
                const std::vector<npcicons::byte> a = npcicons::Bake(m, 92);
                snprintf(c, sizeof c, "\tshape %016llx\tmask %016llx\tpicture %016llx", Hash(s.pts, sizeof s.pts) ^ Hash(s.lo, sizeof s.lo) ^ 3 * Hash(s.hi, sizeof s.hi),
                         mask ? Hash(m.px.data(), m.px.size()) : 0ull, Hash(a.data(), a.size()));
                check += c;
            }
        }
        fprintf(out, "%s\t%.2f\t%d\t%s\n", shipshape::Text(s).c_str(), ms, s.strideOther, check.c_str());
    }
    const double allMs = Ms(all0);
    fprintf(out, "\n# %d of %zu ships resolved;", resolved, order.size());
    for (const auto& [w, n] : whys)
        fprintf(out, " %s %d;", w.c_str(), n);
    fprintf(out, "\n# time: the table %.1f ms; one ship mean %.2f ms, max %.2f ms (%s); resolved ones mean %.2f, max %.2f ms; all %zu in %.1f ms "
                 "(without the check: their sum %.1f ms)\n",
            tableMs, order.empty() ? 0.0 : sum / order.size(), max, maxNick.c_str(), resolved ? sumOk / resolved : 0.0, maxOk, order.size(), allMs, sum);
    fprintf(out, "# the check: %d of %d resolved ships read by TopDown, %d differ; ships with a library of another declared stride: %d\n", checked,
            resolved, checkDiffer, strideShips);

    // ---- every kind's models: what the reader gives for each (parts, points, triangles, the file's own wire lines), or the missing link
    static constexpr const char* kKinds[] = {"ship", "solar", "mine", "mounted"};
    static_assert(std::size(kKinds) == shipshape::kKinds, "a word for each kind");
    for (int k = 0; k < shipshape::kKinds; ++k)
    {
        shipshape::Table rows;
        const auto k0 = std::chrono::steady_clock::now();
        if (!shipshape::ReadTable(files, rows, static_cast<shipshape::Kind>(k)))
        {
            fprintf(out, "\n## %s models: no data: %s\n", kKinds[k], rows.detail.c_str());
            continue;
        }
        fprintf(out, "\n## %s models (%zu; the table %.1f ms): nickname\ttype\tmodel\tparts\tpoints\ttriangles\twire lines\tms\tengines (number:width m)\n", kKinds[k], rows.rows.size(), Ms(k0));
        size_t read = 0, wired = 0, most = 0, mostPoints = 0;
        double all = 0, worst = 0;
        for (const auto& [id, r] : rows.rows)
        {
            const auto m0 = std::chrono::steady_clock::now();
            const shipshape::Model m = shipshape::ModelOf(rows, files, id, shipshape::Lines::Too);
            const double ms = Ms(m0);
            all += ms, worst = std::max(worst, ms);
            read += m.ok(), wired += !m.wire.empty(), most = std::max(most, m.tris.size() / 3), mostPoints = std::max(mostPoints, m.points.size());
            if (m.ok())
            {
                fprintf(out, "%s\t%s\t%s\t%zu\t%zu\t%zu\t%zu\t%.2f\t", r.nick.c_str(), r.type.c_str(), r.model.c_str(), m.parts.size(), m.points.size(), m.tris.size() / 3,
                        m.wire.size() / 2, ms);
                for (const shipshape::Engine& e : m.engines)
                    fprintf(out, "%d:%.1f ", e.n, e.size);
                fprintf(out, "of %d\n", r.nozzles);
            }
            else
                fprintf(out, "%s\t%s\t%s\tNO MODEL: %s (%s)\n", r.nick.c_str(), r.type.c_str(), r.model.c_str(), shipshape::WhyName(m.why), m.detail.c_str());
        }
        fprintf(out, "# %zu of %zu %s models read, %zu with wire lines; most triangles %zu, points %zu; mean %.2f ms, max %.2f ms\n", read, rows.rows.size(), kKinds[k], wired, most, mostPoints,
                rows.rows.empty() ? 0.0 : all / static_cast<double>(rows.rows.size()), worst);
    }

    std::vector<ini::Section> fl = Ini(files, "EXE\\freelancer.ini");
    // ---- the collision groups (a wing, an arm, each with hit points): their `obj` must be a part of the model's file, the one name
    // the target's wire view colours a hurt part by
    const std::pair<const char*, shipshape::Kind> grouped[] = {{"ships", shipshape::Kind::Ship}, {"solar", shipshape::Kind::Solar}};
    for (const auto& [key, kind] : grouped)
    {
        shipshape::Table rows;
        shipshape::ReadTable(files, rows, kind);
        size_t groups = 0, met = 0, owners = 0, here = 0, most = 0;
        std::string mostOf;
        fprintf(out, "\n## %s: collision groups naming no part of the model\n", key);
        for (const ini::Section& d : fl)
            for (const std::string& v : d.type == "data" ? d.All(key) : std::vector<std::string>())
            {
                std::string owner;
                std::set<std::string> parts;
                for (const ini::Section& s : Ini(files, "DATA\\" + v))
                {
                    if (s.type != "collisiongroup")
                        owner = s.Get("nickname") ? *s.Get("nickname") : std::string(), parts.clear(), here = 0;
                    else if (const std::string* obj = s.Get("obj"))
                    {
                        if (parts.empty())
                            for (const shipshape::Part& p : shipshape::ModelOf(rows, files, flhash::CreateId(owner.c_str()), shipshape::Lines::None).parts)
                                parts.insert(Lower(p.object)), owners += parts.size() == 1;
                        ++groups;
                        if (++here > most)
                            most = here, mostOf = owner;
                        if (parts.count(Lower(*obj)))
                            ++met;
                        else
                            fprintf(out, "%s\t%s\t%s\n", owner.c_str(), obj->c_str(), parts.empty() ? "no model" : "no such part");
                    }
                }
            }
        fprintf(out, "# %zu of %zu collision groups of %zu models name a part; the most on one: %zu (%s)\n", met, groups, owners, most, mostOf.c_str());
    }
    // ---- how much one object carries on hardpoints (what its wire view hangs on it): the largest loadout
    size_t carried = 0;
    std::string carrier;
    for (const ini::Section& d : fl)
        for (const std::string& v : d.type == "data" ? d.All("loadouts") : std::vector<std::string>())
            for (const ini::Section& s : Ini(files, "DATA\\" + v))
            {
                size_t n = 0;
                for (const std::string& e : s.type == "loadout" ? s.All("equip") : std::vector<std::string>())
                    if (const std::vector<std::string> f = ini::Fields(e); f.size() > 1 && !f[1].empty())
                        ++n;
                if (n > carried && s.Get("nickname"))
                    carried = n, carrier = *s.Get("nickname");
            }
    fprintf(out, "\n# the most one loadout hangs on hardpoints: %zu (%s)\n", carried, carrier.c_str());

    // ---- the scanners: every [Scanner] range; the one each ship package carries
    std::map<std::string, float> scanners;
    std::map<std::string, std::string> hullShip;                           // shiphull good -> ship
    std::vector<std::pair<std::string, std::pair<std::string, std::vector<std::string>>>> packages; // (package, (hull, addons))
    for (const ini::Section& d : fl)
        if (d.type == "data")
        {
            for (const std::string& v : d.All("equipment"))
                for (const ini::Section& s : Ini(files, "DATA\\" + v))
                    if (s.type == "scanner" && s.Get("nickname"))
                        scanners[Lower(*s.Get("nickname"))] = s.Get("range") ? static_cast<float>(atof(s.Get("range")->c_str())) : -1.0f;
            for (const std::string& v : d.All("goods"))
                for (const ini::Section& s : Ini(files, "DATA\\" + v))
                {
                    const std::string* n = s.Get("nickname");
                    const std::string* c = s.Get("category");
                    if (s.type != "good" || !n || !c)
                        continue;
                    if (Lower(*c) == "shiphull" && s.Get("ship"))
                        hullShip[Lower(*n)] = Lower(*s.Get("ship"));
                    else if (Lower(*c) == "ship")
                    {
                        std::vector<std::string> addons;
                        for (const std::string& a : s.All("addon"))
                            addons.push_back(Lower(ini::Fields(a)[0]));
                        packages.push_back({Lower(*n), {s.Get("hull") ? Lower(*s.Get("hull")) : std::string(), addons}});
                    }
                }
        }
    std::map<float, int> ranges;
    for (const auto& [n, r] : scanners)
        ++ranges[r];
    fprintf(out, "\n## scanners: %zu; ranges (m: how many):", scanners.size());
    for (const auto& [r, n] : ranges)
        fprintf(out, " %.0f: %d;", r, n);
    fprintf(out, "\n## ship packages: package\tship\tscanner\trange\n");
    std::map<float, int> packageRanges;
    for (const auto& [pkg, hv] : packages)
    {
        const auto hs = hullShip.find(hv.first);
        std::string sc = "(none)";
        float r = -1;
        for (const std::string& a : hv.second)
            if (const auto it = scanners.find(a); it != scanners.end())
                sc = a, r = it->second;
        ++packageRanges[r];
        fprintf(out, "%s\t%s\t%s\t%.0f\n", pkg.c_str(), hs == hullShip.end() ? "?" : hs->second.c_str(), sc.c_str(), r);
    }
    fprintf(out, "# %zu packages; their scanners' ranges (m: how many; -1 none):", packages.size());
    for (const auto& [r, n] : packageRanges)
        fprintf(out, " %.0f: %d;", r, n);
    fprintf(out, "\n");
    if (out != stdout)
        fclose(out);
    return resolved == static_cast<int>(order.size()) ? 0 : 3;
}
