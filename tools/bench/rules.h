// The bench's rule rows (plan_050 unit 17, "No, bench carries them"): the game nets that judge game rules (purchase sums,
// dealer and mount rules, autopilot, input owner), each as a row run on the held hidden copy of the installed game
// (tools\bench\engine\press_drive.ps1 -Rows <row>: hidden, muted, stepped frames, the player files put back byte for byte),
// its result a line of the run's rows.tsv (row, pass / fail / cannot, checks, why). The table of every such in-game check, its
// bench row and its state: tools\bench\rule_rows.tsv.
// Used by the window's server (serve.cpp: /api/rules*, the Rules place, web\bench_rules.js) and `flbench rules` (bench.cpp).
#pragma once
#include "live.h"

#include <algorithm>

namespace benchrules
{
using benchlive::Esc;
using benchlive::ReadAll;
using benchlive::Wide;

inline std::vector<std::vector<std::string>> Tsv(const std::string& text) // the rows of a .tsv, '#' lines and the header left out
{
    std::vector<std::vector<std::string>> rows;
    std::istringstream in(text);
    bool head = true;
    for (std::string l; std::getline(in, l);)
    {
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        if (l.empty() || l[0] == '#')
            continue;
        if (head)
        {
            head = false;
            continue;
        }
        std::vector<std::string> c;
        std::istringstream cl(l);
        for (std::string x; std::getline(cl, x, '\t');)
            c.push_back(x);
        rows.push_back(c);
    }
    return rows;
}
inline std::string Table(const std::string& root) { return root + "tools\\bench\\rule_rows.tsv"; }
inline std::string Runs(const std::string& root) { return root + "research\\experience\\bench\\rules\\"; }
inline std::string Script(const std::string& root) { return root + "tools\\bench\\engine\\press_drive.ps1"; }

// The bench rows the table names (its bench_row column: one or several, comma-separated; '-' none)
inline std::vector<std::string> KnownRows(const std::vector<std::vector<std::string>>& table)
{
    std::vector<std::string> out;
    for (const auto& r : table)
        if (r.size() > 3 && r[3] != "-")
        {
            std::istringstream s(r[3]);
            for (std::string x; std::getline(s, x, ',');)
                if (!x.empty())
                    out.push_back(x);
        }
    return out;
}
// The rows asked (comma-separated), each a bench row of the table; empty: the table's own rule rows (state not "carried" by
// another unit's run: the rows unit 17 built, those whose net line names the row's script as its own)
inline bool Rows(const std::string& root, const std::string& asked, std::string& rows, std::string& why)
{
    std::string text;
    if (!ReadAll(Table(root), text))
        return why = "no table " + Table(root), false;
    const auto table = Tsv(text);
    const auto known = KnownRows(table);
    rows.clear();
    std::istringstream s(asked);
    for (std::string x; std::getline(s, x, ',');)
    {
        if (x.empty())
            continue;
        if (std::find(known.begin(), known.end(), x) == known.end())
            return why = "no bench row " + x + " in " + Table(root), false;
        rows += (rows.empty() ? "" : ",") + x;
    }
    // (a line may name several rows, e.g. state_fixes_logic's sfpause,sfrear,sfload: each one runs; unit 11's lines stay out by their why)
    if (asked.empty())
        for (const auto& r : table)
            if (r.size() > 5 && r[3] != "-" && r[5].find("unit 11") == std::string::npos)
            {
                std::istringstream rs(r[3]);
                for (std::string x; std::getline(rs, x, ',');)
                    if (!x.empty() && ("," + rows + ",").find("," + x + ",") == std::string::npos)
                        rows += (rows.empty() ? "" : ",") + x;
            }
    if (rows.empty())
        return why = "no rows to run", false;
    return true;
}

// The newest run folder (its name starts with the time: the largest is the newest) that holds a rows.tsv
inline std::string Latest(const std::string& root)
{
    std::string best;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(std::filesystem::path(Wide(Runs(root))), ec))
        if (e.is_directory() && std::filesystem::exists(e.path() / "rows.tsv"))
        {
            const std::string n = e.path().filename().string();
            if (n > best)
                best = n;
        }
    return best.empty() ? best : Runs(root) + best;
}

inline benchlive::Session& Current()
{
    static benchlive::Session s; // (the server's one rules run)
    return s;
}
inline std::string Stamp()
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    char stamp[32];
    snprintf(stamp, sizeof stamp, "%04u%02u%02u_%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    return stamp;
}
// A run of the rows on the instance (a number: none is assumed), into a new folder under Runs; `wait`: until it ends (exit)
inline bool Run(const std::string& root, const std::string& instance, const std::string& asked, bool wait, std::string& out, DWORD& code, std::string& why)
{
    benchlive::Session& s = Current();
    if (!wait && benchlive::Running(s))
        return why = "a rules run is going (" + s.out + "): wait for it", false;
    if (!benchlive::SafeArg(instance) || instance.find_first_not_of("0123456789") != std::string::npos)
        return why = "an instance is a number (a test copy: Install\\instances\\<n>); none is assumed", false;
    std::string rows;
    if (!Rows(root, asked, rows, why))
        return false;
    out = Runs(root) + Stamp() + "_i" + instance;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(Wide(out)), ec);
    if (ec)
        return why = "cannot make " + out, false;
    if (s.process)
        CloseHandle(s.process), s.process = nullptr;
    if (s.job)
        CloseHandle(s.job), s.job = nullptr;
    benchlive::Session mine;
    benchlive::Session& use = wait ? mine : s;
    use.out = out, use.instance = instance, use.save = rows;
    return benchlive::Spawn(root, "-Instance " + instance + " -Rows " + rows + " -Out \"" + out + "\"", out + "\\console.txt", wait, use, code, why,
                            Script(root));
}

// The table and a run's rows (the one going, else the newest) as JSON
inline std::string Json(const std::string& root)
{
    std::string text, why;
    ReadAll(Table(root), text);
    std::string o = "{\"ok\": true, \"table\": [";
    int n = 0;
    for (const auto& r : Tsv(text))
    {
        if (r.size() < 6)
            continue;
        o += std::string(n++ ? ", " : "") + "{\"check\": " + Esc(r[0]) + ", \"net\": " + Esc(r[1]) + ", \"judges\": " + Esc(r[2]) + ", \"row\": " + Esc(r[3]) +
             ", \"state\": " + Esc(r[4]) + ", \"why\": " + Esc(r[5]) + "}";
    }
    o += "]";
    benchlive::Session& s = Current();
    const bool running = benchlive::Running(s);
    const std::string run = !s.out.empty() ? s.out : Latest(root);
    o += ", \"running\": " + std::string(running ? "true" : "false") + ", \"run\": " + Esc(run) + ", \"results\": [";
    std::string rt, log;
    n = 0;
    if (!run.empty() && ReadAll(run + "\\rows.tsv", rt))
        for (const auto& r : Tsv(rt))
            if (r.size() >= 3)
                o += std::string(n++ ? ", " : "") + "{\"row\": " + Esc(r[0]) + ", \"result\": " + Esc(r[1]) + ", \"checks\": " + Esc(r[2]) +
                     ", \"why\": " + Esc(r.size() > 3 ? r[3] : "") + "}";
    o += "]";
    if (!run.empty() && ReadAll(run + "\\run.log", log)) // (its last line: where a run stands)
    {
        while (!log.empty() && (log.back() == '\n' || log.back() == '\r'))
            log.pop_back();
        o += ", \"last\": " + Esc(log.substr(log.find_last_of('\n') == std::string::npos ? 0 : log.find_last_of('\n') + 1));
    }
    return o + "}";
}

// `flbench rules`: the table and the newest run's results as text; `flbench rules run --instance <n> [--rows a,b]`: a run, waited
// for, its results printed, its exit code the drive's (0 every row passed, 1 a check failed, 6 a row could not judge)
inline int Main(int argc, char** argv, const std::string& root)
{
    std::string instance, rows;
    bool run = false;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "run")
            run = true;
        else if (a == "list")
            ;
        else if (a == "--instance" && i + 1 < argc)
            instance = argv[++i];
        else if (a == "--rows" && i + 1 < argc)
            rows = argv[++i];
        else
            return fprintf(stderr, "usage: flbench rules [list] | flbench rules run --instance <n> [--rows <row>,<row>]\n"), 1;
    }
    std::string why, out, text;
    int exit = 0;
    if (run)
    {
        if (instance.empty())
            return fprintf(stderr, "flbench rules run: --instance <n> (no instance is assumed)\n"), 1;
        DWORD code = 1;
        fprintf(stderr, "flbench rules: rows %s on instance %s\n", rows.empty() ? "(the table's own)" : rows.c_str(), instance.c_str());
        if (!Run(root, instance, rows, true, out, code, why))
            return fprintf(stderr, "flbench rules: %s\n", why.c_str()), 1;
        fprintf(stderr, "flbench rules: the drive's exit %lu -> %s\n", code, out.c_str());
        exit = static_cast<int>(code);
    }
    if (!ReadAll(Table(root), text))
        return fprintf(stderr, "flbench rules: no table %s\n", Table(root).c_str()), 1;
    const std::string from = run ? out : Latest(root);
    std::map<std::string, std::vector<std::string>> res;
    std::string rt;
    if (!from.empty() && ReadAll(from + "\\rows.tsv", rt))
        for (const auto& r : Tsv(rt))
            if (!r.empty())
                res[r[0]] = r;
    printf("check\tbench_row\tstate\tlast run\n");
    for (const auto& r : Tsv(text))
    {
        if (r.size() < 6)
            continue;
        std::string last = "-";
        if (res.count(r[3]))
        {
            const auto& x = res[r[3]];
            last = (x.size() > 1 ? x[1] : "?") + " (" + (x.size() > 2 ? x[2] : "?") + " checks)" + (x.size() > 3 && !x[3].empty() ? ": " + x[3] : "");
        }
        printf("%s\t%s\t%s\t%s\n", r[0].c_str(), r[3].c_str(), r[4].c_str(), last.c_str());
    }
    if (!from.empty())
        printf("# last run: %s\n", from.c_str());
    return exit;
}
} // namespace benchrules
