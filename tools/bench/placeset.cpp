// The live HUD editor's places (placeset.h): /api/places and /api/placeset, out of serve.cpp's Handle.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "placeset.h"

#include "core_run.h"
#include "fldl_write.h"
#include "live.h"
#include "../../modules/hud/src/h2/h2_lookfile.h" // (the layout's draft as the look files' lines)

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <vector>

namespace benchplaces
{
namespace
{
namespace lf = h2::lookfile;
Answer Fail(int code, const std::string& why) { return {code, "{\"ok\": false, \"error\": " + benchlive::Esc(why) + "}"}; }
uint64_t Fnv(const std::string& t)
{
    uint64_t h = 1469598103934665603ull;
    for (const unsigned char c : t)
        h = (h ^ c) * 1099511628211ull;
    return h;
}
// a draft's stamp: its bytes' (none or empty: "none")
std::string StampOf(const std::string& t)
{
    char b[20];
    snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(Fnv(t)));
    return t.empty() ? std::string("none") : std::string(b);
}
// one writer of a draft at a time, in every process (the server, `flbench do placeset`): a named mutex of the draft's file,
// held from the draft's reading to its swap
struct Hold
{
    HANDLE h = nullptr;
    bool held = false;
    explicit Hold(const std::string& file)
    {
        std::string low = file;
        for (char& c : low)
            c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        char name[64];
        snprintf(name, sizeof name, "Local\\flbench_placeset_%016llx", static_cast<unsigned long long>(Fnv(low)));
        h = CreateMutexA(nullptr, FALSE, name);
        const DWORD w = h ? WaitForSingleObject(h, 30000) : WAIT_FAILED;
        held = w == WAIT_OBJECT_0 || w == WAIT_ABANDONED;
    }
    ~Hold()
    {
        if (held)
            ReleaseMutex(h);
        if (h)
            CloseHandle(h);
    }
};
size_t IdOf(const Ids& ids, const lf::Cells& c) // (0, a row the reader has not: all its cells)
{
    const auto it = ids.find(c[0]);
    return it == ids.end() || it->second == 0 ? c.size() : it->second;
}
// the line a draft's line stands for: a `gone` row's, the file's line it takes out (h2_lookfile.h)
lf::Cells Target(const lf::Cells& d) { return d[0] == "gone" ? lf::Cells(d.begin() + 1, d.end()) : d; }
// a draft's line with the approved line it was written over: the comment row `#over<TAB>that line` before it (nothing after the
// word: the file had none), which every reader of look files leaves out. A line written by hand has none: not known
constexpr char kOver[] = "#over";
struct Own
{
    lf::Cells c;
    bool known = false;
    std::string over;
};
std::string Joined(const lf::Cells& c)
{
    std::string s;
    for (size_t k = 0; k < c.size(); ++k)
        s += (k ? "\t" : "") + c[k];
    return s;
}
std::vector<Own> Owns(const std::string& text)
{
    std::vector<Own> out;
    Own next;
    for (size_t at = 0; at < text.size();)
    {
        const size_t nl = std::min(text.find('\n', at), text.size());
        std::string l = text.substr(at, nl - at);
        at = nl + 1;
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        if (l.compare(0, sizeof kOver - 1, kOver) == 0)
            next.known = true, next.over = l.size() > sizeof kOver ? l.substr(sizeof kOver) : "";
        else if (const std::vector<lf::Line> one = lf::Lines(l); !one.empty())
            next.c = one[0].c, out.push_back(next), next = Own();
    }
    return out;
}
} // namespace

bool Plain(const std::string& s)
{
    return !s.empty() && s.size() <= 40 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == std::string::npos;
}
bool IdsOf(const std::string& json, Ids& ids) // ("ids": {"order": 2, "el": 4, "set": 3})
{
    ids.clear();
    size_t at = json.find("\"ids\": {");
    if (at == std::string::npos)
        return false;
    const size_t end = json.find('}', at);
    for (at += 8; at < end;)
    {
        const size_t q0 = json.find('"', at), q1 = q0 == std::string::npos ? q0 : json.find('"', q0 + 1);
        if (q1 == std::string::npos || q1 > end)
            break;
        const size_t colon = json.find(':', q1);
        ids[json.substr(q0 + 1, q1 - q0 - 1)] = strtoul(json.c_str() + colon + 1, nullptr, 10);
        at = json.find_first_of(",}", colon);
        at = at == std::string::npos ? end : at + 1;
    }
    return !ids.empty();
}
bool SameLine(const Ids& ids, const lf::Cells& a, const lf::Cells& b)
{
    const size_t n = IdOf(ids, a);
    if (a.size() < n || b.size() < n || a[0] != b[0])
        return false;
    return std::equal(a.begin(), a.begin() + static_cast<std::ptrdiff_t>(n), b.begin());
}
std::vector<Change> Changes(const std::string& draft, const std::string& approved, const Ids& ids)
{
    std::vector<Change> out;
    const std::vector<lf::Line> file = lf::Lines(approved);
    const auto from = [](const lf::Cells& c, size_t at) {
        std::string s;
        for (size_t k = at; k < c.size(); ++k)
            s += (s.empty() ? "" : " ") + c[k];
        return s;
    };
    for (const Own& d : Owns(draft))
    {
        const lf::Cells c = Target(d.c);
        const auto was = std::find_if(file.begin(), file.end(), [&](const lf::Line& l) { return SameLine(ids, l.c, c); });
        const size_t n = IdOf(ids, c);
        Change g;
        for (size_t k = c[0] == "el" || c[0] == "set" ? 2 : 0; k < n && k < c.size(); ++k)
            if (k != 1) // (the look's key: one look is edited)
                g.what += (g.what.empty() ? "" : " ") + c[k];
        g.from = was == file.end() ? "not in the file" : from(was->c, n);
        g.to = d.c[0] == "gone" ? "none (out of the file)" : from(c, n);
        if (!d.known)
            g.older = "not known";
        else if (d.over != (was == file.end() ? std::string() : Joined(was->c)))
        {
            const std::vector<lf::Line> then = lf::Lines(d.over);
            g.older = then.empty() ? "not in the file" : from(then[0].c, n);
        }
        out.push_back(g);
    }
    return out;
}
static std::map<std::string, size_t> LooksIn(const std::string& dir) // (a folder's look files, each with its lines' count)
{
    std::map<std::string, size_t> parts;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*.tsv").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            const std::string f = fd.cFileName;
            std::string t;
            if (benchlive::ReadAll(dir + "\\" + f, t))
                if (const size_t n = lf::Lines(t).size())
                    parts[f.substr(0, f.rfind('.'))] = n;
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    return parts;
}
std::map<std::string, size_t> Drafted(const std::string& root, const std::string& draft) { return LooksIn(root + "tools\\bench\\drafts\\" + draft); }

// /api/places?draft=<name> (none: the approved file as it is) the flight HUD's layout as read with the draft's lines over the approved file (`flbench core
// --places`, flight\places.h), with &part=<look file's name> every number of that file (`--numbers`, flight\looknumbers.h), and
// the draft's own text and stamp of it; /api/placeset the one writer of a draft's look files (the window's edits, `flbench do
// placeset`, an agent's): its body's lines are `draft <name>` (made when none), `part <look file's name>` (none: the layout),
// `expect <stamp>` (that file of the draft as the edit saw it; none given: as this request first reads it), then edits, a line
// as the file holds it without its look's name - `set <name> <value> [<floor>]`, `el <element> <field> <value...>`, `order
// <element> ...`, any row the part has -, its cells by spaces, or by TAB when it holds one (a text's words) -, `back <row> <what
// names the line>` (the draft's line out: the approved value again), `gone <row> <what names it>` (the approved file's line
// out: a draft's `gone` row, h2_lookfile.h), or `text` and the whole new draft after it (undo, redo). A line equal to the
// approved file's leaves the draft; which rows there are and which first cells make two lines the same line is the reader's
// rule ("ids"). The new text is written beside the draft (drafts\<name>.<part>.tsv.new) and read there by the one reader (the
// command's --look-draft); refused, it is deleted and the refusal is the answer; read, the draft is read again - changed since
// the expected stamp (another writer, a hand), nothing is written - and the new text swapped in (an empty draft: the file
// goes). Writers of one draft take turns (Hold). The approved file is never written here.
Answer Places(const std::string& root, const std::string& install, bool set, const std::string& draftName, const std::string& partName, const std::string& body)
{
    std::vector<std::string> lines;
    for (size_t at = 0; set && at <= body.size();)
    {
        size_t nl = body.find('\n', at);
        if (nl == std::string::npos)
            nl = body.size();
        std::string l = body.substr(at, nl - at);
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        lines.push_back(l), at = nl + 1;
    }
    std::string name = set ? "" : draftName, part = set ? "" : partName, expect;
    size_t i = 0;
    for (; set && i < lines.size(); ++i) // (the head: draft, part, expect)
        if (lines[i].compare(0, 6, "draft ") == 0)
            name = lines[i].substr(6);
        else if (lines[i].compare(0, 5, "part ") == 0)
            part = lines[i].substr(5);
        else if (lines[i].compare(0, 7, "expect ") == 0)
            expect = lines[i].substr(7);
        else if (!lines[i].empty())
            break;
    const bool numbers = !part.empty(); // (a part named: its numbers are the answer; none: the layout's places)
    if (!numbers)
        part = "layout";
    if (!Plain(name) && (set || !name.empty()))
        return Fail(400, "draft <name>: letters, digits, _ and - (a folder of tools\\bench\\drafts\\), not '" + name + "'");
    if (!Plain(part))
        return Fail(400, "part <name>: a look file's name (modules\\hud\\data\\looks\\<name>.tsv), not '" + part + "'");
    // (the new text beside the draft's folder, on its volume - a rename, no copy -, never in it: the reader refuses a draft
    // folder holding a file that is no look file, flight\scene.cpp, so a picture drawn meanwhile would be refused)
    const std::string dir = root + "tools\\bench\\drafts\\" + name, file = dir + "\\" + part + ".tsv", newFile = dir + "." + part + ".tsv.new";
    std::unique_ptr<Hold> hold;
    if (set && !(hold = std::make_unique<Hold>(file))->held)
        return Fail(503, "the draft " + name + ": another write of it still runs after 30 s, nothing written");
    std::string text, approved;
    const bool had = benchlive::ReadAll(file, text);
    const std::string looks = root + "modules\\hud\\data\\looks";
    if (!benchlive::ReadAll(looks + "\\" + part + ".tsv", approved))
    {
        std::string all;
        for (const auto& p : LooksIn(looks))
            all += (all.empty() ? "" : ", ") + p.first;
        return Fail(400, "part " + part + ": no look file; they are " + all);
    }
    if (expect.empty()) // (none given: the draft as read now; it is read again before the swap all the same)
        expect = StampOf(text);
    else if (set && expect != StampOf(text))
        return Fail(409, "the draft " + name + " changed since (a newer save, " + StampOf(text) + "): read it again, nothing written");
    // the reader through the command: the layout or the part's numbers as read (`draft`: with the draft's lines over it; `over`:
    // the draft's text from that file instead)
    const auto places = [&](bool draft, const std::string& over, std::string& json) {
        std::vector<std::string> args = {"--numbers", part};
        if (!numbers)
        {
            std::string model;
            for (const auto& cs : benchlive::Cases(root))
                if (cs.first == "fight")
                    model = cs.second;
            args = {"--model", model, "--install", install, "--places"};
        }
        if (draft)
            args.insert(args.end(), {"--draft", name});
        if (!over.empty())
            args.insert(args.end(), {"--look-draft", part + "=" + over});
        std::string said;
        // (a picture being drawn: one at a time - its end waited for on the runs' own lock, 10 s at most, then refused)
        const int code = benchcorerun::Run(root, args, said, 10000);
        if (code != 0)
            return json = benchcorerun::Why(said), false;
        return json = said, true;
    };
    // the edits over the draft's lines, each line the same line as another by the reader's ids
    const std::vector<lf::Line> fileLines = lf::Lines(approved);
    std::string key;
    for (const lf::Line& l : fileLines)
        if (key.empty() && l.c[0] == "look" && l.c.size() > 1)
            key = l.c[1];
    Ids ids;
    std::vector<Own> draft = Owns(text);
    bool whole = false;
    int edits = 0;
    std::string newText, json;
    for (; set && i < lines.size(); ++i)
    {
        if (lines[i].empty())
            continue;
        ++edits;
        if (lines[i] == "text") // (the rest: the whole new draft)
        {
            for (size_t k = i + 1; k < lines.size(); ++k)
                newText += lines[k] + (k + 1 < lines.size() ? "\n" : "");
            whole = true;
            break;
        }
        lf::Cells c;
        const char by = lines[i].find('\t') == std::string::npos ? ' ' : '\t'; // (by TAB: a cell may hold spaces, as a text's does)
        for (size_t at = 0; at <= lines[i].size();)
        {
            const size_t sp = std::min(lines[i].find(by, at), lines[i].size());
            if (sp > at)
                c.push_back(lines[i].substr(at, sp - at));
            at = sp + 1;
        }
        if (c.empty()) // (spaces alone)
            continue;
        const bool back = c[0] == "back", out = c[0] == "gone", bare = back || out; // (bare: the line named, no value)
        if (bare)
            c.erase(c.begin());
        // (the ids from the approved file alone: a draft refused as it stands is still edited and discarded)
        if (ids.empty() && !(places(false, "", json) && IdsOf(json, ids)))
            return Fail(500, part + ".tsv's line ids not read (flbench core): " + json);
        const auto row = c.empty() ? ids.end() : ids.find(c[0]);
        if (row == ids.end() || !row->second || (bare ? c.size() + 1 != row->second : c.size() + 1 <= row->second))
        {
            std::string rows;
            for (const auto& r : ids)
                rows += (rows.empty() ? "" : " | ") + r.first + (r.second ? " (" + std::to_string(r.second - 2) + " cells name its line, then its values)" : " (its lines have no name: the file's alone)");
            return Fail(400, "\"" + lines[i] + "\": the lines are " + part + ".tsv's without the look's name: " + rows + "; back or gone before a line's row and name; text");
        }
        c.insert(c.begin() + 1, key);
        draft.erase(std::remove_if(draft.begin(), draft.end(), [&](const Own& d) { return SameLine(ids, Target(d.c), c); }), draft.end());
        if (back)
            continue;
        const auto was = std::find_if(fileLines.begin(), fileLines.end(), [&](const lf::Line& l) { return SameLine(ids, l.c, c); });
        const std::string over = was == fileLines.end() ? std::string() : Joined(was->c);
        if (out) // (the approved file's line taken out by the draft; none in the file: the draft's own was all there was)
        {
            if (was != fileLines.end())
                c.insert(c.begin(), "gone"), draft.push_back({c, true, over});
            continue;
        }
        const bool approvedSo = std::any_of(fileLines.begin(), fileLines.end(), [&](const lf::Line& l) { return l.c == c; });
        if (!approvedSo)
            draft.push_back({c, true, over});
    }
    if (!whole && !edits) // (no edit: the draft as it stands, its bytes untouched)
        newText = text;
    else if (!whole) // (the draft's lines as the look files' lines, each after the approved one it changes: any other comment in it is not kept)
        for (const Own& d : draft)
            newText += (d.known ? kOver + (d.over.empty() ? "" : "\t" + d.over) + "\n" : "") + Joined(d.c) + "\n";
    const bool changed = set && newText != text;
    if (changed)
    {
        CreateDirectoryA(dir.c_str(), nullptr);
        if (!fldl::WriteFile(newFile, newText))
            return DeleteFileA(newFile.c_str()), Fail(500, "cannot write " + newFile);
        if (!places(true, newFile, json))
        {
            DeleteFileA(newFile.c_str());
            for (size_t at; (at = json.find(newFile)) != std::string::npos;)
                json.replace(at, newFile.size(), file);
            return Fail(400, "refused, nothing written: " + json);
        }
        if (!IdsOf(json, ids))
            return DeleteFileA(newFile.c_str()), Fail(500, part + ".tsv's line ids not read (flbench core), nothing written");
        std::string now; // (the draft again, just before the swap: written meanwhile by another, a hand's save)
        benchlive::ReadAll(file, now);
        if (StampOf(now) != expect)
            return DeleteFileA(newFile.c_str()), Fail(409, "the draft " + name + " changed while the edit was read (a newer save, " + StampOf(now) + "): read it again, nothing written");
        if (newText.empty())
            DeleteFileA(newFile.c_str()), DeleteFileA(file.c_str());
        else if (!MoveFileExA(newFile.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING)) // (beside it: one volume, a rename)
            return DeleteFileA(newFile.c_str()), Fail(500, "cannot write " + file);
        text = newText;
    }
    else if (set && !had) // (`draft <name>` alone: the draft's folder, nothing in it)
        CreateDirectoryA(dir.c_str(), nullptr);
    if (!changed && !places(had, "", json))
        return Fail(400, json);
    if (!changed && !IdsOf(json, ids))
        return Fail(500, part + ".tsv's line ids not read (flbench core)");
    // what the draft changes, said: each of its lines against the approved file's same line
    std::string words, drafted;
    int older = 0;
    for (const Change& c : Changes(text, approved, ids))
    {
        older += !c.older.empty();
        words += std::string(words.empty() ? "" : ", ") + benchlive::Esc((c.what == "order" ? std::string("the order") : c.what + ": " + c.from + " to " + c.to) +
                                                                         (c.older.empty() ? "" : " (approved anew since it was drafted; then: " + c.older + ")"));
    }
    for (const auto& p : Drafted(root, name))
        drafted += (drafted.empty() ? "" : ", ") + benchlive::Esc(p.first) + ": " + std::to_string(p.second);
    return {200, "{\"draft\": " + benchlive::Esc(name) + ", \"stamp\": " + benchlive::Esc(StampOf(text)) + ", \"text\": " + benchlive::Esc(text) +
                     ", \"changed\": [" + words + "], \"older\": " + std::to_string(older) + ", \"drafted\": {" + drafted + "}, " + json.substr(json.find('{') + 1)};
}
} // namespace benchplaces
