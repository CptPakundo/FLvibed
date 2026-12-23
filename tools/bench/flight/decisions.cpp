// `flbench core --decisions <folder>`: every stored scene of the flight HUD drawn as the game draws it (scene.h) and judged
// against the decisions (draw.h Judged: presence and light, not colour or place): a line a scene, what a frame contradicts or
// lacks named. No picture. lane.ps1 verify runs it over tests\unit\fixtures\hud2core\.
// THE LIST is the folder's scenes.tsv, a row a scene: the models it lays one over the other (a+b: an add-on, some facts only,
// stands over a whole one), then the decided elements it must show at every size ("-": none, its model says so itself,
// Scene::nothing), then, for a state no fact holds, a scene's own options (scene.h: a house, the pad's commands, a timeline's
// moment; @<file> or <name>=@<file>: a file of the repository). A scene that draws the
// same pictures as another shows nothing of its own and fails. A model no scene names, a scene whose model is gone and a row
// that says no element each fail, so a scene cannot vanish or draw less without a change of that list; and an element of the
// renderer, or a row of the decisions that a frame draws, that no scene draws fails, so a new one, or one whose scene went from
// the list too, is named. A flight's scene with a face of letters that the flight made ahead of every one, in every situation,
// lacks (modules\hud\src\h2_ahead.h) fails too: the game would raster it in the middle of a flight. A docked page's are made
// with the page as it opens (h2_making.h), whatever it opens on: a face it shows that the same page with nothing on sale and
// nothing held is made without fails as well (BareFaces).
// OVER TIME (overtime.h): each scene without a moment, a press or a frame before of its own is held for kHeldS seconds at the
// first size; then the clips of the folder's clips.tsv, a row a clip: the models, its timeline (@<file>), its cues (by ;, ReadCue;
// "-": none), a scene's options if it has any. At the first size for the rules, at the smallest for its cues.
#include "draw.h"
#include "overtime.h"
#include "plates.h"
#include "program.h"

#include "../../../core/clock.h"
#include "../../../modules/hud/src/h2_ahead.h"
#include "../decided_map.h"
#include "../h2time.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <sstream>

namespace flight
{
namespace
{
constexpr const char* kList = "scenes.tsv";
constexpr const char* kClips = "clips.tsv";

struct Stored
{
    std::string name;                 // a+b, and its options as the list writes them
    std::vector<std::string> models;  // a, b
    std::vector<std::string> shows;   // the decided elements it must show; none: it draws nothing
    std::vector<std::string> options; // its own, over the command line's
};
std::vector<std::string> Words(const std::string& s, char by)
{
    std::vector<std::string> out;
    std::istringstream in(s);
    for (std::string w; std::getline(in, w, by);)
        if (!w.empty())
            out.push_back(w);
    return out;
}
// the folder's list, held against the models stored there: false and `why` unless each names the other
bool ReadStored(const std::string& folder, std::vector<Stored>& scenes, std::string& why)
{
    const std::string list = folder + "\\" + kList;
    bool ok = false;
    std::set<std::string> seen, unused, gone;
    const decidedmap::Rows rows = decidedmap::ReadTsv(list, ok);
    std::error_code ec;
    for (std::filesystem::directory_iterator f(folder, ec), end; !ec && f != end; f.increment(ec))
        if (f->path().extension() == ".txt")
            unused.insert(f->path().stem().string());
    if (!ok || ec)
        return why = "--decisions " + folder + ": " + (ec ? "the folder does not read to its end: " + ec.message() : std::string("its list ") + kList + " does not open"), false;
    const std::set<std::string> models = unused;
    for (const auto& r : rows)
    {
        Stored s;
        s.name = r[0], s.models = Words(r[0], '+');
        if (r.size() > 1 && r[1] != "-")
            s.shows = Words(r[1], ' ');
        if (r.size() == 3)
            for (std::string o : Words(r[2], ' '))
            {
                const size_t at = o[0] == '@' ? 0 : o.find("=@") + 1; // (0 of a word with neither)
                if (o[at] == '@')
                    o.replace(at, 1, Root());
                s.options.push_back(o);
            }
        if (!s.options.empty())
            s.name += " " + r[2];
        if (r.size() < 2 || r.size() > 3 || (r.size() == 3 && s.options.empty()) || s.models.empty() || (s.shows.empty() && r[1] != "-") ||
            !seen.insert(s.name).second)
            return why = list + ": the row \"" + r[0] + "\": a scene once, then the elements it must show, or -, then its options, if it has any", false;
        for (const std::string& m : s.models)
        {
            unused.erase(m);
            if (!models.count(m))
                gone.insert(m);
        }
        scenes.push_back(std::move(s));
    }
    const auto names = [](const std::set<std::string>& of) {
        std::string all;
        for (const std::string& n : of)
            all += " " + n;
        return all;
    };
    if (!gone.empty())
        why += list + " names models that are not stored there:" + names(gone) + ". ";
    if (!unused.empty())
        why += "models stored there that no scene of " + list + " draws:" + names(unused) + ". ";
    if (rows.empty())
        why += list + " lists no scene. ";
    return why.empty();
}
// what the scene must show and this frame does not, with the frame's reason; for one that draws nothing, what it drew
std::string Lacks(const Stored& st, const Drawn& d, const std::vector<std::string>& drawn)
{
    std::string out;
    if (st.shows.empty())
    {
        for (const std::string& id : drawn)
            out += (out.empty() ? "" : ", ") + id;
        return out.empty() ? out : std::string("drawn in a scene that must draw nothing (") + kList + "): " + out + "; ";
    }
    for (const std::string& id : st.shows)
        if (std::find(drawn.begin(), drawn.end(), id) == drawn.end())
        {
            const h2::ElementOut* e = d.frame.Find(id.c_str());
            const std::string no = !e ? "no such element" : !e->shown ? e->gave : !e->ok ? e->why : "nothing of it drawn, or no decision approves it";
            out += (out.empty() ? "" : ", ") + id + " (" + no + ")";
        }
    return out.empty() ? out : std::string("not drawn, though the scene must show it (") + kList + "): " + out + "; ";
}
// a scene of the folder's models with the options as a person would give them
int SceneOf(const std::string& folder, const Stored& st, std::vector<std::string> options, Scene& s, std::string& why)
{
    for (const std::string& m : st.models)
        s.ask.models.push_back(folder + "\\" + m + ".txt");
    options.insert(options.end(), st.options.begin(), st.options.end());
    for (size_t i = 0; i < options.size(); ++i)
    {
        const std::string& o = options[i];
        const Took took = SceneOption(s, o, [&] { return i + 1 < options.size() ? options[++i] : std::string(); }, why);
        if (took == Took::NotMine)
            why = o + " says nothing of a scene";
        if (took != Took::Yes)
            return 1;
    }
    return ReadScene(s, why);
}
// the folder's clips played (kClips), a line each; what is wrong into `bad`. 0, else flbench core's exit code and `why`
int Clips(const std::string& folder, const std::string& install, const std::vector<std::pair<int, int>>& sizes, std::pair<int, int> smallest,
          const std::vector<std::string>& asked, std::map<std::string, std::string>& bad, size_t& clips, size_t& frames, std::string& why)
{
    const std::string list = folder + "\\" + kClips;
    bool ok = false;
    const decidedmap::Rows rows = decidedmap::ReadTsv(list, ok);
    if (!ok || rows.empty())
        return why = list + (ok ? " lists no clip" : " does not open"), 2;
    for (const auto& r : rows)
    {
        std::vector<Cue> cues;
        std::string text, no;
        if (r.size() < 3 || r.size() > 4 || r[1].size() < 2 || r[1][0] != '@')
            return why = list + ": the row \"" + r[0] + "\": the models, @<timeline>, the cues or -, then its options, if it has any", 2;
        for (std::string c : r[2] == "-" ? std::vector<std::string>() : Words(r[2], ';'))
            if (cues.emplace_back(); !ReadCue(c.substr(c.find_first_not_of(' ') == std::string::npos ? 0 : c.find_first_not_of(' ')), cues.back(), no))
                return why = list + ": " + no, 2;
        Stored st;
        st.name = r[0] + " over " + r[1].substr(r[1].find_last_of('\\') + 1), st.models = Words(r[0], '+');
        if (r.size() == 4)
            st.options = Words(r[3], ' ');
        Scene s;
        Host host;
        benchtimeline::Timeline line;
        if (!ReadText(Root() + r[1].substr(1), text) || !benchtimeline::Read(text, line, no) || line.keys.empty() || !(line.secs > 0))
            return why = list + ": " + r[1] + " " + (no.empty() ? "does not read, or has no `clip` line or no fact" : no), 2;
        int refused = SceneOf(folder, st, asked, s, why);
        if (!refused)
            refused = host.Open(install, s, why);
        if (!refused && !clips && !(no = DimSelfTest(s, host, smallest.first, smallest.second)).empty())
            return why = no, 2;
        Played p;
        if (!refused)
            refused = Play(s, host, line, sizes.front().first, sizes.front().second, {}, p, why);
        const std::string cost = p.cost;
        if (!refused && !cues.empty())
            refused = Play(s, host, line, smallest.first, smallest.second, cues, p, why);
        if (refused)
            return why = st.name + ": " + why, refused;
        ++clips, frames += p.frames;
        printf("%s: %s%s\n%s  cost, a hint: %s\n", st.name.c_str(), p.problems.empty() ? "ok over time" : "FAILED: ", p.problems.c_str(), p.told.c_str(), cost.c_str());
        if (!p.problems.empty())
            bad[p.problems] += (bad[p.problems].empty() ? "" : ", ") + st.name;
    }
    return 0;
}
// the faces of letters a frame rasters, and those of the flight made ahead, in every situation, at each screen
using Faces = std::set<std::string>;
Faces FacesOf(const h2::Frame& f)
{
    Faces all;
    for (const h2::Atlas::Font& a : f.atlas.Faces())
        all.insert(std::to_string(a.px) + " px" + (a.stroke ? " stroke " + std::to_string(a.stroke) : "") + (a.type[0] ? std::string(" ") + a.type + " " + std::to_string(a.voice) : ""));
    return all;
}
// (`as`: a scene's house, HUD size and subtitles' size, which the game makes them for: h2_making.cpp, h2_ahead.h)
int AheadFaces(const std::string& folder, const Stored& of, const std::string& install, const std::vector<std::string>& options, const h2::Model& as,
               const std::vector<std::pair<int, int>>& sizes, std::vector<Faces>& out, std::string& why)
{
    Scene s;
    Host host;
    if (const int refused = SceneOf(folder, of, options, s, why)) // (a whole scene for its looks; its model is not drawn)
        return refused;
    s.model = h2::Model(), s.model.given.house = as.given.house, s.model.given.hudSize = as.given.hudSize, s.model.subs.size = as.subs.size;
    h2::Model asked = s.model;
    int refused = 0;
    bool open = false;
    out.resize(sizes.size());
    // (made for each screen, as the game makes it for its own: h2_making.cpp MadeFor; the subtitles' sizes are the screen's)
    for (size_t i = 0; i < sizes.size(); ++i)
    {
        auto build = [&](const h2::Model& made, std::string& no) { // (the game makes all of them into one atlas: h2_making.cpp Make)
            s.model = made;
            if (!open && (refused = host.Open(install, s, no)) != 0)
                return false;
            open = true;
            Drawn d;
            if ((refused = Draw(s, host, sizes[i].first, sizes[i].second, d, no)) != 0)
                return false;
            out[i].merge(FacesOf(d.frame));
            return true;
        };
        asked.given.W = sizes[i].first, asked.given.H = sizes[i].second;
        if (!h2ahead::Every(asked, build, why))
            return why = "the flight made ahead (h2_ahead.h): " + why, refused ? refused : 2;
    }
    return 0;
}
// the faces a docked page is made with at the least: this one as it would open on a dealer with nothing on sale, a ship with
// nothing on it and so no card (h2_dockfill.h Describe). What the scene shows beyond that came with a press, a row or a sale
int BareFaces(Scene& s, const Host& host, int W, int H, Faces& out, std::string& why)
{
    const h2::Model whole = s.model;
    for (h2::Window& w : s.model.windows)
    {
        for (h2::WinList& l : w.lists)
            l.rows.clear(), l.focus = -1, l.foot = l.footNote = {};
        for (h2::WinCard& k : w.cards)
            k = {};
        for (h2::WinStat& f : w.facts)
            f.change = {}, f.widest.clear();
    }
    Drawn d;
    const int refused = Draw(s, host, W, H, d, why);
    s.model = whole;
    if (!refused)
        out = FacesOf(d.frame);
    return refused;
}
} // namespace

int Decisions(const std::string& folder, const std::string& install, const std::vector<std::pair<int, int>>& sizes, const std::vector<std::string>& asked,
              std::string& why)
{
    std::vector<Stored> scenes;
    if (!ReadStored(folder, scenes, why) || !(why = PlatesSelfTest()).empty())
        return 2;
    const long long t0 = flclock::CostTicks();
    std::map<std::string, std::string> bad; // what is wrong -> the scenes
    std::map<std::vector<unsigned long long>, std::string> pictures; // a scene's frames at every size -> the first scene of them
    std::set<std::string> unseen; // in no frame so far
    size_t frames = 0;
    std::vector<std::pair<Space, std::string>> fullest(sizes.size()); // at each size, the flight's scene nearest to its limit (space.h)
    std::map<std::string, std::vector<Faces>> aheadOf; // the house, the HUD's size and the subtitles' -> the faces made ahead, as the game makes them for all three
    // (the light is judged at the smallest size: the quickest by far, and no colour goes by the size)
    const auto smallest = std::min_element(sizes.begin(), sizes.end(), [](const auto& a, const auto& b) { return a.first * a.second < b.first * b.second; });
    size_t held = 0, over = 0, clips = 0; // (over time: the scenes held, the frames of them and of the clips)
    long long overTicks = 0;
    std::multimap<size_t, std::string> dear; // what a scene held sends at the most -> the scene
    for (const Stored& st : scenes)
    {
        Scene s;
        Host host;
        std::vector<unsigned long long> picture;
        int refused = SceneOf(folder, st, asked, s, why);
        if (!refused)
            refused = host.Open(install, s, why);
        std::vector<Faces>* ahead = &aheadOf[s.model.given.house + " " + std::to_string(s.model.given.hudSize) + " " +
                                             (s.model.subs.size.Has() ? std::to_string(s.model.subs.size.v) : "-")];
        if (!refused && ahead->empty())
            refused = AheadFaces(folder, scenes.front(), install, asked, s.model, sizes, *ahead, why);
        for (size_t i = 0; i < sizes.size() && !refused; ++i)
        {
            const std::string tag = st.name + " " + std::to_string(sizes[i].first) + "x" + std::to_string(sizes[i].second);
            Drawn d;
            refused = Draw(s, host, sizes[i].first, sizes[i].second, d, why);
            if (refused)
                break;
            const Verdict v = Judged(s, host, d, sizes[i] == *smallest);
            if (v.space.judged && (!fullest[i].first.judged || v.space.share - v.space.limit > fullest[i].first.share - fullest[i].first.limit))
                fullest[i] = {v.space, st.name};
            const bool page = !s.model.windows.empty();
            Faces made;
            if (page)
                refused = BareFaces(s, host, sizes[i].first, sizes[i].second, made, why);
            if (refused)
                break;
            std::string late;
            for (const std::string& face : FacesOf(d.frame))
                if (!(page ? made : (*ahead)[i]).count(face))
                    late += (late.empty() ? "" : ", ") + face;
            if (!late.empty())
                late = (page ? "letters the page is not made with (modules\\hud\\src\\h2\\h2_window.cpp PlaceRows must place them): "
                             : "letters the flight made ahead has none of (modules\\hud\\src\\h2_ahead.h needs a line that shows them): ") + late + "; ";
            const std::string problems = v.problems + Lacks(st, d, v.drawn) + late;
            picture.push_back(benchtime::FrameHash(d.frame));
            std::string drawn;
            for (const std::string& id : v.drawn)
                drawn += " " + id;
            printf("%s: %s%s\n", tag.c_str(), problems.empty() ? "ok, drawn:" : "FAILED: ", problems.empty() ? drawn.empty() ? " nothing" : drawn.c_str() : problems.c_str());
            if (!problems.empty())
                bad[problems] += (bad[problems].empty() ? "" : ", ") + tag;
            std::set<std::string> still;
            for (const std::string& id : v.unseen)
                if (!frames || unseen.count(id))
                    still.insert(id);
            unseen = still, ++frames;
        }
        if (!refused && s.ask.timeline.empty() && s.ask.pad.empty() && s.ask.before.empty())
        {
            const long long from = flclock::CostTicks();
            benchtimeline::Timeline still;
            still.secs = kHeldS, still.fps = kHeldFps;
            Played p;
            refused = Play(s, host, still, sizes.front().first, sizes.front().second, {}, p, why);
            ++held, over += p.frames, overTicks += flclock::CostTicks() - from;
            if (!p.problems.empty())
                printf("%s held: FAILED: %s\n", st.name.c_str(), p.problems.c_str()), bad[p.problems] += (bad[p.problems].empty() ? "" : ", ") + st.name + " held";
            dear.insert({p.sent, st.name + ": " + p.cost});
        }
        if (refused)
            return why = st.name + ": " + why, refused;
        // (a state that changes nothing in any of its pictures is not shown by them: its facts reached no element)
        const auto first = pictures.emplace(picture, st.name).first;
        const std::string as = first->second == st.name ? "" : first->second;
        if (!as.empty())
        {
            const std::string no = "the same pictures as " + as + ", so it shows nothing of its own; ";
            printf("%s: FAILED: %s\n", st.name.c_str(), no.c_str());
            bad[no] += (bad[no].empty() ? "" : ", ") + st.name;
        }
    }
    const long long t1 = flclock::CostTicks();
    if (const int refused = Clips(folder, install, sizes, *smallest, asked, bad, clips, over, why))
        return refused;
    overTicks += flclock::CostTicks() - t1;
    int shown = 0;
    for (auto d = dear.rbegin(); d != dear.rend() && shown < 3; ++d, ++shown)
        printf("held, what it sends with only its clock moving (a hint; the bar for an unchanged frame: %zu): %s\n", h2::CostBar::unchangedSent, d->second.c_str());
    printf("over time: %zu scenes held, %zu clips, %zu frames, %.1f s\n", held, clips, over, static_cast<double>(overTicks) / flclock::CostTicksPerSec());
    for (size_t i = 0; i < sizes.size(); ++i)
        if (fullest[i].first.judged)
            printf("screen space: the flight scene nearest to its limit at %dx%d: %.1f %% of the screen, at most %.1f %%: %s\n", sizes[i].first, sizes[i].second,
                   100 * fullest[i].first.share, 100 * fullest[i].first.limit, fullest[i].second.c_str());
    // (lane.ps1 reads this line: without it, or with no scene in it, the run judged nothing)
    printf("decisions: %zu scenes judged in %zu frames, %.1f s\n", scenes.size(), frames, static_cast<double>(flclock::CostTicks() - t0) / flclock::CostTicksPerSec());
    for (const auto& [problems, where] : bad)
        why += (why.empty() ? "decided_fail: " : "") + problems + "in " + where + ". ";
    if (!unseen.empty())
    {
        why += (why.empty() ? "decided_fail: " : "") + std::string("elements and decided rows no scene draws, so nothing judged them (a scene of ") + kList + " must):";
        for (const std::string& id : unseen)
            why += " " + id;
    }
    return why.empty() ? 0 : 5;
}
} // namespace flight
