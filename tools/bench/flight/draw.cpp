// A scene of the flight HUD drawn on the bench (draw.h).
#include "draw.h"

#include "plates.h"
#include "program.h"

#include "../../../core/clock.h"
#include "../../../core/game/flhash.h"
#include "../../../modules/hud/src/h2/h2_buttons.h" // (DpadApart: every family's D-pad faces)
#include "../../../modules/hud/src/h2/h2_house.h"
#include "../../../modules/hud/src/h2/h2_lb.h" // (kHoldLost)
#include "../../../modules/hud/src/h2/h2_panels_kit.h" // (kNameLines)
#include "../../../modules/hud/src/h2/h2_standin.h"
#include "../../../modules/hud/src/h2/h2_wire.h"
#include "../../../modules/hud/src/h2_picread.h"
#include "../allocount.h"
#include "../decided_map.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <utility>

namespace flight
{
// the type roles' voices (Look::role) from the scheme's role rows, by name - the file is their source on the bench; a role the
// file lacks keeps its compiled voice, said - then --role's tries over them
bool Host::Voices(const Scene& s, std::string& why)
{
    look = s.look;
    if (OpenTypes().ok)
        for (int r = 0; r < h2::kRoles; ++r)
            if (!RoleVoice(h2::kRoleNames[r], look.role[r]))
                rolesSaid += std::string("type role \"") + h2::kRoleNames[r] + "\": not in the scheme, its compiled voice\n";
    for (const auto& [name, voice] : s.ask.roles)
    {
        int r = 0;
        while (r < h2::kRoles && name != h2::kRoleNames[r])
            ++r;
        const int v = VoiceNamed(voice);
        if (r == h2::kRoles || v < 0)
            return why = "--role \"<a role of type_scheme.tsv HUD 2 draws>=Quiet|Body|Loud|Italic|Wide\" (" + name + ")", false;
        look.role[r] = v, rolesSaid += "type role \"" + name + "\": " + voice + " (--role, a try)\n";
    }
    return true;
}

// the host's own texture handed on the command line (the speaker's head): its middle square, in the edges look's form
bool Host::HostPictures(const Scene& s, std::string& why)
{
    if (s.model.comm.head.Has() && s.ask.pictures.empty())
        picsSaid = "picture " + std::to_string(s.model.comm.head.v) + ": none handed (--picture): the head's place empty\n";
    for (const auto& [id, file] : s.ask.pictures)
    {
        std::vector<uint32_t> px;
        int pw = 0, ph = 0;
        if (!classic::ReadFrame(file, px, pw, ph) || pw < 1 || ph < 1 || px.size() != static_cast<size_t>(pw) * ph)
            return why = "--picture " + std::to_string(id) + "=" + file + " does not read", false;
        h2::Picture p;
        p.n = std::min(pw, ph);
        const int ox = (pw - p.n) / 2, oy = (ph - p.n) / 2;
        p.argb.resize(static_cast<size_t>(p.n) * p.n);
        for (int y = 0; y < p.n; ++y)
            for (int x = 0; x < p.n; ++x)
                p.argb[static_cast<size_t>(y) * p.n + x] = h2::HeadTexel(s.edges.head, px[static_cast<size_t>(y + oy) * pw + x + ox]);
        if (!pictures.Put(id, std::move(p)))
            return why = "--picture " + std::to_string(id) + ": an id of no slot (h2_pictures.h kPicSlots)", false;
        picsSaid += "picture " + std::to_string(id) + ": STAND-IN " + file + " (" + std::to_string(pw) + "x" + std::to_string(ph) +
                    (pw != ph ? ", its middle square" : "") + ")\n";
    }
    return true;
}

// the meters' patterns (h2_pattern.h) from the install's own files through kitlist, asked with the model's own keys as the
// game's host asks its looks worker (PatternKey), or with --equip's; the report says each meter's, or its fallback and why
bool Host::Equipment(const Scene& s, std::string& why)
{
    if (s.ask.without.count("patterns"))
        return true;
    const reticlelook::Key key = h2::PatternKey(s.model.own, &s.model.weapons); // (as the game's host asks: h2_game.cpp PatternsFill)
    std::string no = "no equipment keys in the model (own: ship_key, shield_key, engine_key, thruster_key)", as;
    const bool asked = s.ask.equip.Any();
    const reticlelook::Look* ship = asked ? kitlist::LookAsked(s.ask.equip, as, no) : h2::PatternKeyEmpty(key) ? nullptr : kitlist::LookFor(key, no);
    if (asked && !ship)
        return why = "--equip: " + no, false;
    if (asked)
        equipSaid = "equip: " + as + "\n";
    h2::PatternsOf(ship, no, patterns);
    in.patterns = &patterns;
    patternsSaid = h2::PatternsText(patterns);
    // ... and every other ship's, what its bars wear (h2_barlook.h)
    for (const h2::Model* m : {&s.model, &s.before})
        for (const auto& [band, arch] : h2::BarLooksAsked(*m))
            if (!barLooks.Of(band, arch))
            {
                std::string out;
                const reticlelook::Look* look = kitlist::BandsFor(band ? 0 : arch, band ? arch : 0, out);
                const std::shared_ptr<const h2::PatternIn> worn = h2::BarLookFrom(look, band, out);
                barLooks.all.push_back({band, arch, worn->item, worn});
            }
    in.barLooks = &barLooks;
    patternsSaid += h2::BarLooksText(barLooks);
    return true;
}

// --motif: the bands' values the house gives (its dress row's, else the base's), the try's keys over them
bool Host::MotifTry(const Scene& s, std::string& why)
{
    const std::string& tried = s.ask.motif;
    if (tried.empty())
        return true;
    for (int band = 0; band < 3; ++band) // (2: the throttle's - no house row has one: the base's)
    {
        const std::string& tex = patterns.meter[band == 2 ? h2::kPatFlame : band ? h2::kPatHull : h2::kPatShield].tile.tex;
        const archdress::Row* row = in.dress && band < 2 ? in.dress->RowOf(band) : nullptr;
        motifs[band] = band < 2 ? h2::BandMotif(band, row, tex) : h2::BaseMotif(band, tex); // (the frame's own values first)
        in.patternMotif[band] = &motifs[band];
    }
    for (size_t at = 0; at <= tried.size();)
    {
        const size_t comma = std::min(tried.find(',', at), tried.size());
        const std::string item = tried.substr(at, comma - at);
        at = comma + 1;
        if (item.empty())
            continue;
        const size_t eq = item.find('=');
        std::string key = eq == std::string::npos ? item : item.substr(0, eq);
        int only = -1;
        if (key.compare(0, 7, "shield.") == 0)
            only = 0, key = key.substr(7);
        else if (key.compare(0, 5, "hull.") == 0)
            only = 1, key = key.substr(5);
        else if (key.compare(0, 7, "engine.") == 0)
            only = 2, key = key.substr(7);
        const float v = eq == std::string::npos ? NAN : static_cast<float>(atof(item.c_str() + eq + 1));
        bool known = v == v;
        for (int band = 0; band < 3 && known; ++band)
        {
            if ((only >= 0 && band != only) || (only < 0 && band == 2)) // (no prefix: the two bands)
                continue;
            archdress::Motif& m = motifs[band];
            if (key == "trace")
                m.trace = v != 0;
            else if (key == "count")
                m.count = static_cast<int>(v);
            else
            {
                float* f = key == "size" ? &m.size : key == "a" ? &m.a : key == "v" ? &m.v : key == "spread" ? &m.spread : key == "pitchPx" ? &m.pitchPx
                           : key == "alpha" ? &m.alpha : key == "white" ? &m.white : key == "gain" ? &m.gain : key == "floor" ? &m.floor
                           : key == "clear" ? &m.clear : key == "unlit" ? &m.unlit : key == "minStrokePx" ? &m.minStrokePx : nullptr;
                known = f != nullptr;
                if (f)
                    *f = v;
            }
        }
        if (!known)
            return why = "--motif " + item + ": not [shield.|hull.|engine.]<trace|count|size|a|v|spread|pitchPx|alpha|white|gain|floor|clear|unlit|minStrokePx>=<number>", false;
    }
    patternsSaid += "pattern values tried (--motif " + tried + ")\n";
    return true;
}

struct Host::Wires
{
    h2::WireShot shot;
    h2::WireAsk asked;
    h2picread::WireTarget whole;
    uint64_t made = 0;
    std::string said;
};

int Host::Open(const std::string& install, const Scene& s, std::string& why)
{
    std::string no;
    if (const int opened = kitlist::Open(kitlist::Source::Install, std::wstring(install.begin(), install.end()), no))
        return why = "the install refused: " + no, opened;
    if (!Voices(s, why))
        return 1;
    fonts = Fonts();
    in.fonts = &fonts, in.look = &look, in.fail = s.ask.fail, in.area = true, in.archSolve = ArchSolve;
    in.buttons = true; // (the game's always)
    std::string dressSaid;
    in.houses = &Houses(dressSaid);
    in.dress = DressOf(s.model.given.house, dressSaid);
    // the install's pictures, as the game's host gives them; the ship flown: --ship, else the model's own.ship_key
    const h2::Fact<uint32_t>& flown = s.model.own.shipKey;
    std::string iconsSaid;
    std::vector<h2::Contact> rows;
    h2::EachRow(s.model, [&](const h2::Contact& c) { rows.push_back(c); });
    InstallPictures(install, s.ask.shipSet ? flhash::CreateId(s.ask.ship) : flown.Has() ? flown.v : 0, s.model.art, rows, s.model, pictures, iconsSaid);
    if (!HostPictures(s, why))
        return 1;
    in.pictures = &pictures.All();
    const auto shown = [&](const char* part) { return s.ask.without.count(part) == 0; };
    if (shown("middle"))
        in.middle = &s.middle;
    if (shown("travel"))
        in.travel = &s.travel;
    if (shown("lb"))
        in.lb = &s.lb;
    if (shown("edges"))
        in.edges = &s.edges;
    if (shown("arch12"))
        in.archFin = &s.arch12, in.archSolveAt = ArchSolveAt;
    if (shown("sphere"))
        in.sphere = &s.sphere;
    if (shown("windows"))
        in.windows = &s.windows;
    if (shown("damage"))
        in.damage = &s.damage;
    if (shown("layout")) // (taken away: no frame, said - there is no second copy of the places)
        in.layout = &s.layout;
    in.hud = &s.hud, in.sense = &sense;
    if (s.ask.standIn)
        in.dataUnknown = &s.standIn;
    if (!Equipment(s, why) || !MotifTry(s, why))
        return 1;
    said = iconsSaid + picsSaid + s.looksSaid + equipSaid + s.shipSaid + OpenTypes().said + rolesSaid + dressSaid + patternsSaid + s.lineSaid + s.behindSaid;
    wires = std::make_shared<Wires>();
    in.wires = true, in.wire = &wires->shot;
    return 0;
}

bool Host::Build(h2::Frame& fr, const h2::Model& m, const h2::FrameIn& with, std::string& why) const
{
    if (!fr.Build(m, with, why))
        return false;
    h2::WireAsk ask;
    const reticlelook::Files* files = kitlist::Files();
    if (!files || !h2::WireAsked(fr, m, ask) || (wires->made && h2::WireSame(ask, wires->asked)))
        return true;
    const int reads = InstallModels().reads;
    int jobs = 1;
    h2picread::WireRead r; // (the game's worker's jobs, one after the other)
    r.ask = ask;
    while (!h2picread::WireJob(*files, InstallModels(), wires->whole, r))
        ++jobs;
    wires->shot = std::move(r.shot), wires->asked = ask, wires->shot.serial = ++wires->made;
    char b[200];
    snprintf(b, sizeof b, "; %d files read, %.1f ms in %d jobs (the longest %.1f): %d px, %zu bytes sent\n", InstallModels().reads - reads, r.time.ms, jobs, r.time.most,
             wires->shot.n, (wires->shot.still.size() + wires->shot.beat.size()) * 4);
    wires->said = "wire view: " + r.said + b;
    // (FLBENCH_WIRE_LATE=1, for a film: a view made after the first is shown by the next frame, as the game's worker's is at the
    // soonest. Without it the frame is built a second time at the same moment, and a panel on its way - h2_grow.h - stands at its
    // end at once, since its clock stood: found 21 Dec with the card's drawer, whose opening moves the view and so asks for another)
    char late[4] = {};
    if (wires->made > 1 && GetEnvironmentVariableA("FLBENCH_WIRE_LATE", late, sizeof late) && late[0] == '1')
        return true;
    const size_t sent = fr.cost.sent;
    if (!fr.Build(m, with, why))
        return false;
    fr.cost.sent += sent; // (the two are one frame of the game's)
    return true;
}
std::string Host::WireSaid() const { return wires ? wires->said : std::string(); }

namespace
{
// the data-unknown stand-in: its show edge FAKED (no calm-hide rule exists in code yet: h2_standin.h) - a frame with nothing
// standing (scene none) a frame before the model's clock, the edge at it, then the frames to the asked moment at 60 a second
// (each frame's cost as the game's would be)
bool StandInFrames(const Scene& s, const h2::FrameIn& in, Drawn& d, std::string& why)
{
    h2::Frame& fr = d.frame;
    h2::Model& m = d.model;
    const double edgeT = m.given.t;
    std::string no;
    h2::Model before = m;
    before.given.scene = h2::kSceneNone, before.given.t = edgeT - 1.0 / 60;
    if (!fr.Build(before, in, no))
        return why = "the frame before the edge refused: " + no, false;
    char buf[512];
    size_t sentMost = 0, drawsMost = 0;
    for (int k = 0; k <= static_cast<int>(lroundf(std::max(0.0f, s.ask.standAt) * 60)); ++k)
    {
        m.given.t = edgeT + k / 60.0;
        if (!fr.Build(m, in, no))
            return why = "the frame refused: " + no, false;
        if (k > 0)
            sentMost = std::max(sentMost, fr.cost.sent), drawsMost = std::max(drawsMost, fr.cost.draws);
        else
            snprintf(buf, sizeof buf, "stand-in %s: the edge's frame sent %zu vertices, %zu draws; ", h2::StandStyleName(s.standIn.style), fr.cost.sent, fr.cost.draws),
                d.said += buf;
    }
    snprintf(buf, sizeof buf, "the frames after it to %.2f s: at most %zu vertices sent, %zu draws (the picture's frame below)\n", s.ask.standAt, sentMost, drawsMost);
    d.said += buf;
    return true;
}
// the frames up to the timeline's moment, the last one pictured, by the frame's own input `in` (its threats' models asked as they
// come, baked by Draw after it); an exit code
int TimelineFrames(const Scene& s, const Host& host, const h2::FrameIn& in, Drawn& d, std::string& why)
{
    const h2::Model from = d.model;
    const int n = static_cast<int>(ceil(s.ask.at * s.line.fps - 1e-6));
    h2::RulesCarry rules;
    for (int k = 0; k <= n; ++k)
    {
        std::string no;
        if (!benchtimeline::At(s.text, s.line, std::max(0.0, s.ask.at - (n - k) / static_cast<double>(s.line.fps)), from, d.model, no))
            return why = "--timeline frame " + std::to_string(k) + ": the model refused: " + no, 2;
        h2::RulesFill(d.model, rules, h2::SaidOf(d.model, s.situationSaid));
        if (!host.Build(d.frame, d.model, in, no))
            return why = "--timeline frame " + std::to_string(k) + " refused: " + no, 5;
    }
    return 0;
}
// the pad's commands routed over that frame (h2_input.h Route, as the game's Input), the focus they leave handed to the next
// frame, which is the one pictured (an action they make is reported, not performed)
bool PadFrame(const Scene& s, const h2::FrameIn& in, Drawn& d, std::string& why)
{
    h2::InputEvents ev;
    ev.pad = s.ask.pad;
    std::vector<h2::Action> acts;
    h2::Route(d.frame, ev, d.focus, acts);
    if (d.focus.element.empty() && acts.empty())
        return why = "--pad: the commands reached nothing (no focus, no action)", false;
    h2::FrameIn focused = in;
    focused.focus = &d.focus;
    std::string no;
    if (!d.frame.Build(d.model, focused, no))
        return why = "the frame after --pad refused: " + no, false;
    std::string pad = "pad: focus " + (d.focus.element.empty() ? std::string("none") : d.focus.element + " subject " + std::to_string(d.focus.subject));
    for (const h2::Action& a : acts)
        pad += std::string("; action ") + h2::ActionName(a.kind) + " " + std::to_string(a.subject) + " (not performed)";
    d.said = pad + "\n" + d.said;
    return true;
}
// A SCENE'S PLACES IN PX, its subtitle lines' and a window's by a panel, ARE ITS OWN SCREEN'S PX: the given.w x given.h it states, else the one 1920x1080 base (OW 2093,
// HUDSPACE: one base for everything). Drawn at W x H they are that x H / its height: the text's size, the rows' places, the
// block's top and foot; the centre x about the screen's middle. A game's dump (`hud2 model`, its own screen) draws as it was at
// its own size, a stored scene (tests\unit\fixtures\hud2core\subs.txt) at every size from one set of numbers
void PlacesAt(h2::Model& m, int W, int H)
{
    const float ownH = m.given.H > 0 ? static_cast<float>(m.given.H) : 1080.0f, ownW = m.given.W > 0 ? static_cast<float>(m.given.W) : 1920.0f;
    const float k = H / ownH;
    if (k == 1 && W == ownW)
        return;
    // (the box a window stands by - the map's legend by the layers' panel - is that panel's as it was last drawn, by its side of the screen)
    for (h2::Window& w : m.windows)
        if (!w.by.Empty())
        {
            const float mid = (w.by.x0 + w.by.x1) / 2 / ownW;
            const h2::BaseBox b = h2::FromRef({w.by.x0, w.by.y0, w.by.x1, w.by.y1}, mid < 1 / 3.0f ? h2::BaseAnchor::Left : mid > 2 / 3.0f ? h2::BaseAnchor::Right : h2::BaseAnchor::Centre, ownW, static_cast<float>(W), k);
            w.by = {b.x0, b.y0, b.x1, b.y1};
        }
    for (h2::SubLine& l : m.subs.lines)
    {
        if (l.x.Has())
            l.x.v = W / 2.0f + (l.x.v - ownW / 2) * k;
        for (h2::Fact<float>* f : {&l.top, &l.bottom, &l.px})
            if (f->Has())
                f->v *= k;
        if (l.px.Has()) // (on another screen than its own: whole px there, as the Subtitles module sizes a line: core\ui\subsbox.h PxOf)
            l.px.v = std::floor(l.px.v + 0.5f);
        for (h2::SubRow& r : l.rows)
            if (r.y.Has())
                r.y.v *= k;
    }
}
// EACH D-PAD DIRECTION READS AS ITS OWN (the maintainer, OW 2573 "dpad left and dpad right MUST always appear as their
// appropriate icon"; OW 2580 each vendor's own D-pad, the others' arms dimmed): every family's four direction faces, as
// Painter::Face draws them in this frame's look at the smallest key chip a prompt asks (17 u: the panels', the LB layer's,
// the target card's drawer's; never under the frame's floor), each alone on black; the third of its box toward its
// direction must be kDpadApart times as bright as the third opposite (a cross lit evenly - the four alike - is 1). A line for
// the report; what fails into `problems`
constexpr double kDpadApart = 1.5;
std::string Fixed(double v, int places)
{
    char buf[32];
    snprintf(buf, sizeof buf, "%.*f", places, v);
    return buf;
}
std::string DpadApart(const h2::Frame& fr, const h2::FontSource& fonts, int H, std::string& problems)
{
    static const char* const kFam[] = {"Xbox", "DualSense", "Switch Pro", "Steam Deck"};
    static const char* const kDir[] = {"up", "down", "left", "right"};
    const float u = fr.U(), b = H / 1080.0f;
    std::string line = "d-pad directions (the lit third over the opposite one, at least " + Fixed(kDpadApart, 1) + "):";
    for (int f = 0; f < h2::kPadFamilies; ++f)
    {
        h2::Fact<int> fam;
        fam.Set(f);
        line += std::string(" ") + kFam[f];
        for (int dir = 0; dir < 4; ++dir)
        {
            h2::ButtonFace face;
            if (!h2::PadFace(h2::buttons::kDU + dir, fam, face))
            {
                problems += std::string("no D-pad face: ") + kFam[f] + " " + kDir[dir] + "; ";
                continue;
            }
            h2::Atlas at;
            h2::Lists ls;
            h2::Painter p(ls, at, fonts, fr.LookNow(), u, h2::kSmallest * u, b);
            p.SetScene(fr.Type());
            const float w = p.Face(0, 0, face, false), hh = p.SignH(), pad = 8;
            Image im;
            im.W = static_cast<int>(std::ceil(w + 2 * pad)), im.H = static_cast<int>(std::ceil(hh + 2 * pad));
            im.px.assign(static_cast<size_t>(im.W) * im.H * 3, 0.0f);
            p.Face(pad, pad, face);
            ExecuteLists(ls, at, im);
            // (the thirds of the face's box, toward its direction and opposite)
            auto mean = [&](float fx0, float fy0, float fx1, float fy1) {
                const int x0 = static_cast<int>(pad + fx0 * w), x1 = static_cast<int>(pad + fx1 * w), y0 = static_cast<int>(pad + fy0 * hh), y1 = static_cast<int>(pad + fy1 * hh);
                double s = 0;
                int n = 0;
                for (int y = std::max(0, y0); y < std::min(im.H, y1); ++y)
                    for (int x = std::max(0, x0); x < std::min(im.W, x1); ++x, ++n)
                        for (int c = 0; c < 3; ++c)
                            s += im.px[(static_cast<size_t>(y) * im.W + x) * 3 + c] / 3;
                return n ? s / n : 0.0;
            };
            const double up = mean(0, 0, 1, 1.0f / 3), down = mean(0, 2.0f / 3, 1, 1), left = mean(0, 0, 1.0f / 3, 1), right = mean(2.0f / 3, 0, 1, 1);
            const double toward = dir == 0 ? up : dir == 1 ? down : dir == 2 ? left : right, away = dir == 0 ? down : dir == 1 ? up : dir == 2 ? right : left;
            const double k = toward / std::max(away, 1e-3);
            line += std::string(" ") + kDir[dir] + " " + Fixed(k, 2);
            if (!(k >= kDpadApart))
                problems += std::string("the D-pad's ") + kDir[dir] + " on the " + kFam[f] + " pad does not read as its own at " + Fixed(fr.Type().sign, 1) +
                            " u (its third " + Fixed(k, 2) + " x the opposite, at least " + Fixed(kDpadApart, 1) + ": OW 2573, OW 2580); ";
        }
    }
    return line + "\n";
}
} // namespace

int Draw(const Scene& s, const Host& host, int W, int H, Drawn& d, std::string& why)
{
    h2::FrameIn in = host.in;
    in.models = in.sphere ? &d.models : nullptr;
    std::string no;
    d.model = s.model;
    PlacesAt(d.model, W, H); // (before its screen is set: the places' own screen is the scene's)
    d.model.given.W = d.W = W, d.model.given.H = d.H = H;
    if (!s.ask.before.empty()) // (its frame first; the frame pictured makes again only what its keys say changed)
    {
        h2::Model before = s.before;
        PlacesAt(before, W, H);
        before.given = d.model.given; // (the same screen, house, situation and clock: only the facts differ)
        if (!d.frame.Build(before, in, no))
            return why = "the --before frame refused: " + no, 5;
    }
    const long long t0 = flclock::CostTicks();
    const unsigned long long n0 = benchalloc::News();
    if (s.ask.standIn)
    {
        if (!StandInFrames(s, in, d, why))
            return 5;
    }
    else if (!s.ask.timeline.empty())
    {
        if (const int refused = TimelineFrames(s, host, in, d, why))
            return refused;
    }
    else if (!host.Build(d.frame, d.model, in, no))
        return why = "the frame refused: " + no, 5;
    d.ms = 1000.0 * (flclock::CostTicks() - t0) / flclock::CostTicksPerSec();
    d.news = benchalloc::News() - n0;
    for (const std::string& f : in.fail)
        if (!d.frame.Find(f.c_str()))
            return why = "--fail " + f + ": no element of that name", 1;
    if (const int asked = in.models ? BakeModels(d.models) : 0) // (the models that frame asked for, baked; a frame shows one more)
    {
        for (int k = 0; k < asked; ++k)
            if (!d.frame.Build(d.model, in, no))
                return why = "the frame with a threat's model refused: " + no, 5;
        d.said += d.models.Text() + "\n";
    }
    return s.ask.pad.empty() || PadFrame(s, in, d, why) ? 0 : 5;
}

Verdict Judged(const Scene& s, const Host& host, const Drawn& d, bool light)
{
    const h2::FrameIn& in = host.in;
    std::set<std::string> leftOut = decidedmap::NotHanded(in, true);
    leftOut.insert(s.ask.without.begin(), s.ask.without.end());
    std::vector<std::string> houses;
    for (const h2::HouseRow& hr : in.houses->rows)
        houses.push_back(hr.id);
    // (what the frame holds: the elements shown - one hidden by its model or failed on purpose by --fail: not in this scene,
    // with its reason - the look's parts, the house the frame wears, a current target)
    bool bars = false;
    for (size_t i = 0; in.barLooks && i < in.barLooks->all.size(); ++i)
        bars |= in.barLooks->all[i].look && in.barLooks->all[i].look->ok;
    const decidedmap::Frame held = decidedmap::CoreFrame(d.frame, in.fail, in.dress != nullptr, houses, d.model.target.id.Has(), in.patterns != nullptr,
                                                         in.archFin != nullptr, in.edges && d.model.comm.head.Has() ? h2::kHeadFormNames[in.edges->head.form] : "", leftOut, bars);
    const decidedmap::Account all = decidedmap::JudgeFiles(Root(), "elements_map.tsv", held), acc = decidedmap::JudgeFiles(Root(), "core_map.tsv", held);
    Verdict v;
    v.problems = all.problems + acc.problems;
    v.lines = decidedmap::Elements(d.frame, {&all, &acc}, v.problems, v.drawn); // (adds to the problems)
    if (v.drawn.empty() && !s.nothing)
        v.problems += "no decided element drawn (an add-on model stands over its base: --model <base>+<it>); ";
    // (what a part had to give up, said by itself: each bar of a ship that has a picture, not one of them all; the weapons box's words)
    for (const h2::ElementOut& e : d.frame.els)
        for (const std::string& said : e.pending)
            for (const char* lost : {h2::kBarLost, h2::kHoldLost, h2::kWordsApart, h2::panelkit::kNameLines})
                if (e.row && decidedmap::Covers(e) && said.find(lost) != std::string::npos)
                    v.problems += said + "; ";
    for (const h2::ElementOut& e : d.frame.els)
        if (e.row && !decidedmap::Covers(e) && !(e.need && leftOut.count(e.need)) && !(e.shown && e.ok && all.noted.count(e.row->id)))
            v.unseen.push_back(e.row->id);
    for (const decidedmap::Account* a : {&all, &acc})
        v.unseen.insert(v.unseen.end(), a->notHere.begin(), a->notHere.end());
    // (what stands in the frame lights something of it: the decisions are judged by triangles, which are there in black too)
    v.lines += light ? "light:" : "light: not judged";
    for (size_t i = 0; light && i < d.frame.els.size(); ++i)
    {
        const h2::ElementOut& e = d.frame.els[i];
        if (!e.row || !decidedmap::Covers(e))
            continue;
        const Lit lit = LitBy(d.frame, static_cast<int>(i), d.W, d.H, in.pictures);
        char part[64] = "";
        if (lit.light < 1) // (coming in or going: h2_elements.h kFadeIn, kFadeOut)
            snprintf(part, sizeof part, " at %.3f of its light", lit.light);
        v.lines += " " + std::string(e.row->id) + " " + std::to_string(lit.own) + (e.host.empty() ? "" : " + head " + std::to_string(lit.host)) + " px" + part;
        if (!lit.own)
            v.problems += "drawn, but no pixel of it lit: " + std::string(e.row->id) + part + "; ";
        if (!e.host.empty() && !lit.host)
            v.problems += "no pixel of the speaker's head lit (--picture hands it) in " + std::string(e.row->id) + "; ";
    }
    v.lines += "\n";
    // (every button's sign as high as every other: core\game\signsize.h; a painter that was not given the frame's scene would draw another's)
    for (const h2::ElementOut& e : d.frame.els)
        for (const h2::Painter::SignSpan& s2 : {e.signsKept, e.signsWords})
            if (const float want = signsize::Of(d.model.given.hudSize) * h2::OneBaseOf(static_cast<float>(d.H)).s; e.shown && s2.hi > 0 && (std::abs(s2.lo - want) > 0.05f || std::abs(s2.hi - want) > 0.05f))
                v.problems += std::string("a button's sign in ") + (e.row ? e.row->id : "?") + " stands " + Fixed(s2.lo, 1) + " to " + Fixed(s2.hi, 1) + " px high, every one is " + Fixed(want, 1) + " at this HUD size (the maintainer, 23 Dec 2026 06:52); ";
    v.space = SpaceOf(d.frame, d.model, d.W, d.H, v.problems);
    v.lines += v.space.line;
    v.lines += WordsOf(d.frame, d.W, d.H, v.problems);
    if (!d.model.windows.empty())
        v.lines += PlatesOf(d.frame, d.model, Render(d.frame, d.W, d.H, std::vector<uint32_t>(static_cast<size_t>(d.W) * d.H, 0xFFFFFFFFu), d.W, d.H, in.pictures), d.W, d.H, v.problems);
    // (a pad button is its icon, never its name in a keycap: the maintainer, OW 2573-2574 "dpad left and dpad right MUST always
    // appear as their appropriate icon"; h2_buttons.h ChipFace; and a pad's frame shows no key's or mouse button's sign either,
    // a prompt left at its other hand's binding: CONSIST, 21 Dec. Every element's keycaps, whatever they say: Painter::padWords,
    // as its blocks were made - on a pad's frame (Input::device, unread: a pad's, the game's first) fail the scene)
    {
        const bool pad = !d.model.input.device.Has() || d.model.input.device.v == h2::kDevicePad;
        std::string named;
        int n = 0;
        for (const h2::ElementOut& e : d.frame.els)
            if (e.row && e.shown && e.padWordsKept + e.padWordsWords > 0)
                n += e.padWordsKept + e.padWordsWords, named += (named.empty() ? "" : ", ") + std::string(e.row->id);
        v.lines += "pad keycap words: " + std::to_string(n) + (pad ? " (a pad's frame)" : " (keys)") + (named.empty() ? "" : " in " + named) + "\n";
        if (pad && n)
            v.problems += "keycaps on a pad's frame (OW 2573: a pad button is its icon, h2_buttons.h ChipFace; a key's or a mouse button's sign is the other hand's): "+ std::to_string(n) + " in " + named + "; ";
    }
    v.lines += DpadApart(d.frame, host.fonts, d.H, v.problems);
    v.lines += leftOut.empty() ? "left out: nothing" : "left out:";
    for (const std::string& look : leftOut)
        v.lines += " " + look;
    v.lines += "\n" + decidedmap::Lines(all) + decidedmap::Lines(acc);
    return v;
}

bool BehindOf(const Scene& s, int W, int H, Behind& b)
{
    b = Behind();
    if (s.ask.reference.empty())
        return true;
    if (classic::ReadFrame(s.ask.reference, b.px, b.W, b.H) && b.W == W && b.H == H)
        return true;
    return b = Behind(), false;
}

std::vector<uint32_t> Paint(const Host& host, const h2::Frame& fr, int W, int H, const Behind& behind, const Title* title)
{
    return Render(fr, W, H, behind.px, behind.W, behind.H, host.in.pictures, title ? &title->lists : nullptr, title ? &title->atlas : nullptr);
}

std::vector<uint32_t> CutOut(const std::vector<uint32_t>& px, int W, int x0, int y0, int x1, int y1)
{
    std::vector<uint32_t> cut;
    cut.reserve(static_cast<size_t>(x1 - x0) * (y1 - y0));
    for (int y = y0; y < y1; ++y)
        cut.insert(cut.end(), px.begin() + static_cast<size_t>(y) * W + x0, px.begin() + static_cast<size_t>(y) * W + x1);
    return cut;
}
} // namespace flight
