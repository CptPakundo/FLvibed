// FLvibed design bench - sequences: clips and pure timelines (timeline.h).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "timeline.h"

#include "fldl_write.h"
#include "game/screens/reticle_rules.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

namespace benchtime
{
using hud2state::Json;

// ---------------------------------------------------------------- small things
static bool ReadFileText(const std::string& path, std::string& out)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") != 0 || !f)
        return false;
    char b[65536];
    size_t n;
    out.clear();
    while ((n = fread(b, 1, sizeof b, f)) > 0)
        out.append(b, n);
    fclose(f);
    return true;
}
static bool Exists(const std::string& path)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") != 0 || !f)
        return false;
    fclose(f);
    return true;
}
static std::string Utf8(const std::wstring& w)
{
    std::string o;
    for (size_t i = 0; i < w.size(); ++i)
    {
        unsigned c = static_cast<unsigned>(w[i]);
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < w.size())
            c = 0x10000 + ((c - 0xD800) << 10) + (static_cast<unsigned>(w[++i]) - 0xDC00);
        if (c < 0x80)
            o += static_cast<char>(c);
        else if (c < 0x800)
            o += static_cast<char>(0xC0 | (c >> 6)), o += static_cast<char>(0x80 | (c & 0x3F));
        else if (c < 0x10000)
            o += static_cast<char>(0xE0 | (c >> 12)), o += static_cast<char>(0x80 | ((c >> 6) & 0x3F)), o += static_cast<char>(0x80 | (c & 0x3F));
        else
            o += static_cast<char>(0xF0 | (c >> 18)), o += static_cast<char>(0x80 | ((c >> 12) & 0x3F)),
                o += static_cast<char>(0x80 | ((c >> 6) & 0x3F)), o += static_cast<char>(0x80 | (c & 0x3F));
    }
    return o;
}
static std::string Folder(const std::string& path)
{
    const size_t s = path.find_last_of("\\/");
    return s == std::string::npos ? std::string() : path.substr(0, s + 1);
}
static std::string ScalarText(const Json& j)
{
    return j.kind == Json::Bool ? (j.text == "true" ? "1" : "0") : j.text;
}
static benchseq::Frame FrameOf(const std::vector<hud2kit::Drawn>& drawn, double t)
{
    benchseq::Frame f;
    f.t = t;
    f.items.reserve(drawn.size());
    for (const hud2kit::Drawn& d : drawn)
    {
        benchseq::Item it;
        it.kind = d.kind, it.tag = d.tag ? d.tag : "", it.glyph = d.glyph;
        it.x0 = d.x0, it.y0 = d.y0, it.x1 = d.x1, it.y1 = d.y1, it.alpha = d.alpha;
        it.text = Utf8(d.text);
        f.items.push_back(std::move(it));
    }
    return f;
}

// ---------------------------------------------------------------- the timeline file
static bool Pairs(const Json& j, const char* what, std::vector<std::pair<std::string, std::string>>& out, std::string& why)
{
    if (j.kind != Json::Object)
        return why = std::string("\"") + what + "\": an object of name: value", false;
    for (const auto& m : j.members)
    {
        if (m.second.kind != Json::Number && m.second.kind != Json::String && m.second.kind != Json::Bool)
            return why = std::string("\"") + what + "\": \"" + m.first + "\" is not a number, text or true / false", false;
        out.push_back({m.first, ScalarText(m.second)});
    }
    return true;
}
static bool Number(const Json& j, const std::string& what, double& v, std::string& why)
{
    if (j.kind != Json::Number)
        return why = "\"" + what + "\": not a number", false;
    char* end = nullptr;
    v = strtod(j.text.c_str(), &end);
    if (!end || *end || !std::isfinite(v))
        return why = "\"" + what + "\": not a finite number", false;
    return true;
}

bool ReadTimeline(const std::string& text, const std::string& file, Timeline& tl, std::string& why)
{
    tl = Timeline();
    tl.file = file;
    Json root;
    hud2state::JsonParser p{text};
    const bool read = p.Value(root);
    while (p.at < text.size() && strchr(" \t\r\n", text[p.at]))
        ++p.at;
    if (!read || root.kind != Json::Object || p.at != text.size())
        return why = "not one JSON object" + (p.err.empty() ? std::string() : ": " + p.err), false;
    double seconds = -1, frames = -1;
    for (const auto& m : root.members)
    {
        const std::string& k = m.first;
        const Json& v = m.second;
        if (!k.empty() && k[0] == '_')
            continue;
        if (k == "about" || k == "subject" || k == "stage" || k == "size")
        {
            if (v.kind != Json::String)
                return why = "\"" + k + "\": text", false;
            if (k == "about")
                tl.about = v.text;
            else if (k == "subject")
                tl.subject = v.text;
            else if (k == "stage")
                tl.stage = v.text;
            else if (sscanf_s(v.text.c_str(), "%dx%d", &tl.w, &tl.h) != 2 || tl.w < 100 || tl.h < 100 || tl.w > 16384 || tl.h > 16384)
                return why = "\"size\": WxH, 100..16384 a side", false;
        }
        else if (k == "dt")
        {
            if (!Number(v, k, tl.dt, why))
                return false;
            if (tl.dt < 0.001 || tl.dt > 0.5)
                return why = "\"dt\": 0.001..0.5 s", false;
        }
        else if (k == "seconds")
        {
            if (!Number(v, k, seconds, why))
                return false;
        }
        else if (k == "frames")
        {
            if (!Number(v, k, frames, why))
                return false;
        }
        else if (k == "set")
        {
            if (!Pairs(v, "set", tl.set, why))
                return false;
        }
        else if (k == "rules")
        {
            if (v.kind != Json::Array)
                return why = "\"rules\": a list of \"T1\", \"T3\", \"T4\", \"T5\"", false;
            for (const Json& r : v.items)
            {
                if (r.kind != Json::String || (r.text != "T1" && r.text != "T3" && r.text != "T4" && r.text != "T5"))
                    return why = "\"rules\": \"T1\", \"T3\", \"T4\" or \"T5\" (B4's)", false;
                tl.rules.insert(r.text);
            }
            if (tl.rules.empty())
                tl.rules.insert("none");
        }
        else if (k == "settle_seconds")
        {
            if (!Number(v, k, tl.r.settleSec, why))
                return false;
        }
        else if (k == "judge_from")
        {
            if (!Number(v, k, tl.judgeFrom, why))
                return false;
        }
        else if (k == "couple")
        {
            if (v.kind != Json::Object)
                return why = "\"couple\": an object", false;
            for (const auto& c : v.members)
            {
                if (c.first != "subtitles" || c.second.kind != Json::Object)
                    return why = "\"couple\": only \"subtitles\": {\"text_w\", \"text_h\", \"from\"}", false;
                tl.coupleSubs = true;
                for (const auto& s : c.second.members)
                {
                    double d = 0;
                    if (!Number(s.second, "couple.subtitles." + s.first, d, why))
                        return false;
                    if (s.first == "text_w")
                        tl.subsTextW = static_cast<float>(d);
                    else if (s.first == "text_h")
                        tl.subsTextH = static_cast<float>(d);
                    else if (s.first == "from")
                        tl.subsFrom = d;
                    else
                        return why = "\"couple.subtitles\": text_w, text_h, from", false;
                }
            }
        }
        else if (k == "base")
        {
            if (!Pairs(v, "base", tl.base, why))
                return false;
        }
        else if (k == "events")
        {
            if (v.kind != Json::Array)
                return why = "\"events\": a list", false;
            for (const Json& e : v.items)
            {
                if (e.kind != Json::Object)
                    return why = "an event: an object", false;
                Event ev;
                bool hasT = false;
                for (const auto& em : e.members)
                {
                    if (em.first == "t" || em.first == "every" || em.first == "until")
                    {
                        double d = 0;
                        if (!Number(em.second, "events." + em.first, d, why))
                            return false;
                        (em.first == "t" ? ev.t : em.first == "every" ? ev.every : ev.until) = d;
                        hasT = hasT || em.first == "t";
                    }
                    else if (em.first == "label")
                    {
                        if (em.second.kind != Json::String)
                            return why = "events.label: text", false;
                        ev.label = em.second.text;
                    }
                    else if (em.first == "set")
                    {
                        if (!Pairs(em.second, "events.set", ev.set, why))
                            return false;
                    }
                    else if (em.first == "add")
                    {
                        if (em.second.kind != Json::Object)
                            return why = "events.add: an object of name: number", false;
                        for (const auto& a : em.second.members)
                        {
                            double d = 0;
                            if (!Number(a.second, "events.add." + a.first, d, why))
                                return false;
                            ev.add.push_back({a.first, d});
                        }
                    }
                    else if (em.first == "expect")
                    {
                        if (!Pairs(em.second, "events.expect", ev.expect, why))
                            return false;
                    }
                    else if (em.first == "ease") // (the add spread over these seconds: personas_motion\synth.py ease(), smoothstep)
                    {
                        if (!Number(em.second, "events.ease", ev.ease, why))
                            return false;
                        if (!(ev.ease > 0 && ev.ease <= 60))
                            return why = "an event's \"ease\": 0..60 s, more than 0 (the seconds its add is spread over)", false;
                    }
                    else if (em.first[0] != '_')
                        return why = "an event: unknown key \"" + em.first + "\" (t, every, until, label, set, add, ease, expect)", false;
                }
                if (!hasT || ev.t < 0)
                    return why = "an event without its time \"t\" (seconds from the start)", false;
                if (ev.ease > 0 && ev.add.empty())
                    return why = "an event's \"ease\" spreads its \"add\": an event with an ease and no add", false;
                if (ev.every < 0 || (ev.every > 0 && ev.every < tl.dt * 0.5))
                    return why = "an event's \"every\": at least half a frame", false;
                tl.events.push_back(std::move(ev));
            }
        }
        else
            return why = "unknown key \"" + k +
                         "\" (about, subject, stage, size, dt, seconds, frames, set, rules, settle_seconds, judge_from, couple, "
                         "base, events)",
                   false;
    }
    if (tl.subject != "hud2" && tl.subject != "reticle" && tl.subject != "arch")
        return why = "\"subject\": \"hud2\" (the flight HUD's frame), \"reticle\" (the reticle's facts) or \"arch\" (the facts and the "
                     "holographic reticle's arch drawn from them)",
               false;
    if (tl.subject == "hud2" && tl.stage.empty())
        return why = "a hud2 timeline needs its \"stage\" (a recorded state)", false;
    if (tl.subject == "reticle" && (!tl.stage.empty() || tl.coupleSubs || tl.w))
        return why = "a reticle timeline has no stage, size or coupling (its \"base\" is the first frame's input)", false;
    if (tl.subject == "arch" && (!tl.stage.empty() || tl.coupleSubs))
        return why = "an arch timeline has no stage or coupling (its \"base\" is the first frame's input, its \"size\" the screen)", false;
    if (tl.subject == "arch" && !tl.w)
        tl.w = 1280, tl.h = 800;
    if (tl.subject == "hud2" && !tl.base.empty())
        return why = "\"base\" is a reticle or arch timeline's (a hud2 timeline starts from its stage)", false;
    if (tl.subject == "hud2")
        for (const Event& e : tl.events)
            if (e.ease > 0)
                return why = "an event's \"ease\" is a reticle or arch timeline's (a hud2 timeline's adds are at once)", false;
    const double n = frames >= 0 ? frames : seconds >= 0 ? std::floor(seconds / tl.dt + 0.5) + 1 : -1;
    if (n < 2 || n > 36000)
        return why = "\"seconds\" or \"frames\": 2..36000 frames", false;
    tl.frames = static_cast<int>(n);
    return true;
}

// The frames each event fires in, in order: frame -> the events' indexes.
static std::map<int, std::vector<size_t>> Schedule(const Timeline& tl)
{
    std::map<int, std::vector<size_t>> at;
    for (size_t i = 0; i < tl.events.size(); ++i)
    {
        const Event& e = tl.events[i];
        const double until = e.every > 0 ? (e.until >= 0 ? e.until : (tl.frames - 1) * tl.dt) : e.t;
        for (double t = e.t; t <= until + 1e-9; t += e.every > 0 ? e.every : 1e300)
        {
            const int k = static_cast<int>(std::floor(t / tl.dt + 0.5));
            if (k < tl.frames)
                at[k].push_back(i);
            if (e.every <= 0)
                break;
        }
    }
    return at;
}

// ---------------------------------------------------------------- the bench's clock (a hud2 timeline's host)
namespace
{
struct Clock
{
    u32 ms0 = 0;
    unsigned long long ms64 = 0;
    double sec0 = 0, t = 0;
    bool typing = false;
    int hovered = -1;
};
Clock g_clock;
u32 TickMs() { return g_clock.ms0 + static_cast<u32>(std::llround(g_clock.t * 1000.0)); }
unsigned long long TickMs64() { return g_clock.ms64 + static_cast<unsigned long long>(std::llround(g_clock.t * 1000.0)); }
double Seconds() { return g_clock.sec0 + g_clock.t; }
bool Typing() { return g_clock.typing; }
int Hovered() { return g_clock.hovered; }
void HotStart(bool) {}
void HotRect(int, float, float, float, float) {}
hud2::FrameHost ClockHost()
{
    hud2::FrameHost h;
    h.tickMs = TickMs, h.tickMs64 = TickMs64, h.seconds = Seconds, h.typing = Typing;
    h.hotStart = HotStart, h.hotRect = HotRect, h.hotHovered = Hovered;
    return h;
}
} // namespace

// The subtitles' dialogue panel over HUD 2's published layout, as the subtitles place and publish it (modelled, not
// linked): HUD 2 publishes its context rectangle (hud2.cpp Publish: the prompts' extent from the top of their rows to
// 0.03 H under the baseline), its ship panel and its loadout with the cross (shown while their fades are above 0.01);
// the subtitles' space_position 0 (display.cpp PlaceHud2) stands the text's bottom kPanelGap (0.012 H) above the
// context's top, or with no context 0.05 H + the gap above the bottom panels' lower edge (else kLowBottom 0.056 H over the
// screen's bottom), centred, as wide as the room between the panels allows; Hud2Publish reports the text blocks' extent
// with 0.01 H round them. Returns the record HUD 2 reads the next frame.
static HudSubtitles SubsOver(const hud2::FrameState& st, float W, float H, float textW, float textH, u32 frame)
{
    const hud2::Layout& L = st.L;
    const float gap = 0.012f * H, pad = 0.01f * H;
    const bool ship = st.f.ship > 0.01f, lo = st.f.loadout > 0.01f;
    const float loX0 = std::min(L.loX0, L.consX1 > L.consX0 ? L.consX0 : L.loX0);
    const float l0 = ship ? L.shipX1 + gap : H * 0.613f;
    const float r0 = lo ? loX0 - gap : W - H * 0.564f;
    const float half = std::min(W * 0.5f - l0, r0 - W * 0.5f);
    const float room = std::max(0.0f, 2 * half - 2 * pad);
    float bottom;
    if (st.m.nCtx)
        bottom = L.ctxTop - gap;
    else
    {
        const float row = std::max(ship ? L.shipY1 : 0.0f, lo ? std::max(L.loY1, L.consY1 > L.consY0 ? L.consY1 : 0.0f) : 0.0f);
        bottom = row > 0 ? row - H * 0.05f - gap : H * (1.0f - 0.056f);
    }
    const float w = std::min(textW * W, room), h = textH * H;
    HudSubtitles s{};
    s.frame = frame;
    s.dialogue = {(W * 0.5f - w * 0.5f - pad) / W, (bottom - h - pad) / H, (W * 0.5f + w * 0.5f + pad) / W, (bottom + pad) / H};
    return s;
}

// ---------------------------------------------------------------- a hud2 timeline
static void RunHud2(const Timeline& tl, const std::string& root, bool keepSnaps, Result& out)
{
    std::string why, text, path = root + tl.stage;
    if (!Exists(path))
        path = Folder(tl.file) + tl.stage;
    auto doc = std::make_unique<hud2state::StateDoc>();
    std::vector<std::string> missing;
    if (!ReadFileText(path, text))
        return void(out.error = "the stage " + tl.stage + ": cannot read it (from the FLvibed folder or the timeline's)");
    if (!hud2state::Read(text, *doc, &why, nullptr, &missing))
        return void(out.error = "the stage " + tl.stage + " does not read: " + why);
    if (!missing.empty())
        out.cannotJudge = true, out.notes.push_back("the stage is a partial record (" + benchreplay::PartialNote(missing) +
                                                    "): run with their defaults, never a proof; record again");
    if (doc->update.phase != hud2::Phase::Live || !doc->render.drawn)
        return void(out.error = "the stage's frame was not a live, drawn frame");
    const hud2state::RenderRec& r = doc->render;
    const int W = tl.w ? tl.w : r.sw, H = tl.h ? tl.h : r.sh;
    out.w = W, out.h = H;

    benchreplay::Unbind();
    auto in = std::make_unique<hud2::FrameIn>(doc->in);
    auto draw = std::make_unique<hud2::DrawIn>(doc->draw);
    auto st = std::make_unique<hud2::FrameState>(doc->st);
    // the start's settings and members
    auto apply = [&](const std::string& name, const std::string& value, std::vector<std::string>& lines) -> bool {
        if (name.rfind("in.", 0) == 0)
            return benchreplay::SetPath(name.substr(3), value, *in, lines, why);
        if (name.rfind("st.", 0) == 0)
            return benchreplay::SetPath(name.substr(3), value, *st, lines, why);
        if (name.rfind("draw.", 0) == 0)
            return benchreplay::SetPath(name.substr(5), value, *draw, lines, why);
        std::vector<std::string> again;
        return benchreplay::ApplySet({{name, value}}, static_cast<float>(H), in->parts, lines, why) &&
               benchreplay::ApplySet({{name, value}}, static_cast<float>(H), draw->parts, again, why);
    };
    std::vector<std::string> setLines;
    for (const auto& kv : tl.set)
        if (!apply(kv.first, kv.second, setLines))
            return void(out.error = "\"set\": " + why);
    for (const std::string& l : setLines)
        out.notes.push_back("at the start: " + l);
    benchreplay::DerivePreset(*in, st->m);
    st->revealRulesOf = -1;
    if (W != r.sw || H != r.sh)
    {
        in->screenW = W, in->screenH = H, out.resized = true;
        benchreplay::ScaleCarried(*in, *st, static_cast<float>(W) / r.sw, static_cast<float>(H) / r.sh);
        out.notes.push_back("the stage was recorded at " + std::to_string(r.sw) + "x" + std::to_string(r.sh) + ", run at " +
                            std::to_string(W) + "x" + std::to_string(H) + ": its first frame is the first after a resize");
    }
    // the clock: the record's first answers, then the time stepped
    g_clock = Clock();
    const hud2state::Tape& tp = doc->update.tape;
    g_clock.ms0 = tp.tickMs.empty() ? 1000000u : tp.tickMs.front();
    g_clock.ms64 = tp.tickMs64.empty() ? 1000000ull : tp.tickMs64.front();
    g_clock.sec0 = tp.seconds.empty() ? 1000.0 : tp.seconds.front();
    g_clock.typing = !tp.typing.empty() && tp.typing.front();
    g_clock.hovered = tp.hovered.empty() ? -1 : tp.hovered.front();
    out.notes.push_back("the clock: the stage's first answers plus the time stepped (" + benchseq::Num(tl.dt) +
                        " s a frame, however long a frame takes here); typing " + (g_clock.typing ? "on" : "off") +
                        " and the hovered hotspot as recorded, all through");

    void* dev = kitlist::Device();
    kitlist::Take();
    benchreplay::KitInputs(in->parts, r.iconsReady);
    const int primePx = hud2::KitTextPx(static_cast<float>(H), st->L.k > 0 ? st->L.k : 1.0f);
    if (!hud2kit::Begin(dev, W, H, W == r.sw && H == r.sh ? r.askPx : primePx))
        return void(out.error = "the kit's Begin failed (no font)");
    if (!r.kitExtra.empty())
        hud2kit::Text(0, 0, r.kitExtra, static_cast<float>(r.askPx), 0xFFFFFFFF);
    hud2kit::End();
    kitlist::Take();

    if (tl.coupleSubs)
        out.notes.push_back("modelled: the subtitles' dialogue panel (a text block " + benchseq::Num(tl.subsTextW) + " W x " +
                            benchseq::Num(tl.subsTextH) + " H from t " + benchseq::Num(tl.subsFrom) +
                            " s) stands where the subtitles place it over HUD 2's published layout one frame later "
                            "(display.cpp PlaceHud2 space_position 0, Hud2Publish); it follows at once (the subtitles' own "
                            "ease is not modelled), and bottom_space >= 0.3 with room for 28 characters is assumed");
    const auto sched = Schedule(tl);
    const hud2::FrameHost host = ClockHost();
    std::vector<hud2kit::Drawn> items;
    bool awaySaid = false;
    u32 subsFrame = 0;
    for (int k = 0; k < tl.frames; ++k)
    {
        const double t = k * tl.dt;
        g_clock.t = t;
        benchseq::Frame frame;
        std::vector<std::string> evs;
        if (auto e = sched.find(k); e != sched.end())
            for (size_t ei : e->second)
            {
                const Event& ev = tl.events[ei];
                std::vector<std::string> lines;
                for (const auto& kv : ev.set)
                    if (!apply(kv.first, kv.second, lines))
                        return void(out.error = "the event at t " + benchseq::Num(ev.t) + ": " + why);
                if (!ev.add.empty() || !ev.expect.empty())
                    return void(out.error = "a hud2 event sets members (\"add\" and \"expect\" are a reticle timeline's)");
                evs.push_back(ev.label.empty() ? (lines.empty() ? std::string("an event") : lines.front()) : ev.label);
            }
        if (tl.coupleSubs && k > 0 && t >= tl.subsFrom - 1e-9)
        {
            if ((k - 1) * tl.dt < tl.subsFrom - 1e-9)
                evs.push_back("the subtitles' dialogue panel shows");
            const HudRect was = in->subs.rec.dialogue;
            in->subs.read = true;
            in->subs.frame = ++subsFrame + 1000;
            in->subs.rec = SubsOver(*st, static_cast<float>(W), static_cast<float>(H), tl.subsTextW, tl.subsTextH, subsFrame);
            const HudRect& now = in->subs.rec.dialogue;
            const float moved = std::max(std::max(std::fabs(now.x0 - was.x0) * W, std::fabs(now.x1 - was.x1) * W),
                                         std::max(std::fabs(now.y0 - was.y0) * H, std::fabs(now.y1 - was.y1) * H));
            if (subsFrame > 1 && moved > tl.r.stillPx)
                frame.inputs.push_back("the subtitles' panel moved " + benchseq::Num(moved) + " px (to y " + benchseq::Num(now.y0 * H) + ".." +
                                       benchseq::Num(now.y1 * H) + ")");
        }
        if (k > 0)
        {
            in->dt = static_cast<float>(tl.dt);
            hud2::StartOut so;
            const hud2::Phase ph = hud2::StepStart(host, *in, *st, so);
            if (ph != hud2::Phase::Live)
            {
                if (!awaySaid)
                    out.notes.push_back("from t " + benchseq::Num(t) + " s StepStart gave no live frame: nothing drawn there"), awaySaid = true;
                frame.t = t, frame.events = evs;
                out.frames.push_back(std::move(frame));
                continue;
            }
        }
        hud2::StepOut so;
        hud2::Step(host, *in, *st, so);
        if (static_cast<int>(st->L.W) != W || static_cast<int>(st->L.H) != H)
            hud2::Relayout(host, draw->parts, in->subs, static_cast<float>(W), static_cast<float>(H), draw->combat, *st);
        draw->combat = in->combat;
        if (keepSnaps)
        {
            auto s = std::make_unique<Snap>();
            s->draw = std::make_unique<hud2::DrawIn>(*draw);
            s->st = std::make_unique<hud2::FrameState>(*st);
            s->t = t;
            s->panel = tl.coupleSubs && in->subs.read, s->dialogue = in->subs.rec.dialogue;
            out.snaps.push_back(std::move(s));
        }
        benchreplay::KitInputs(draw->parts, r.iconsReady);
        const int px = hud2::KitTextPx(st->L.H, st->L.k);
        if (!hud2kit::Begin(dev, W, H, px))
            return void(out.error = "the kit's Begin failed at frame " + std::to_string(k));
        items.clear();
        hud2kit::Record(&items);
        hud2::Draw(host, *draw, *st);
        hud2kit::Record(nullptr);
        hud2kit::End();
        kitlist::Take();
        std::vector<std::string> inputs = std::move(frame.inputs);
        frame = FrameOf(items, t);
        frame.events = evs, frame.inputs = std::move(inputs);
        out.frames.push_back(std::move(frame));
    }
    benchreplay::Unbind();
    out.notes.push_back("what the host does between frames is not done: the model stays the stage's but for the events (the "
                        "game refreshes it from the world), the 3D views are holes, no under pass is drawn");
    out.ok = true;
}

bool DrawSnap(const Snap& s, benchreplay::Run& run, std::string& why)
{
    benchreplay::Unbind();
    run.ok = false, run.error.clear(), run.underDrawn = false, run.hot.clear();
    run.under = kitlist::Pass{}, run.over = kitlist::Pass{}, run.textures.clear();
    const int W = static_cast<int>(s.st->L.W), H = static_cast<int>(s.st->L.H);
    void* dev = kitlist::Device();
    kitlist::Take();
    benchreplay::KitInputs(s.draw->parts, true);
    if (!hud2kit::Begin(dev, W, H, hud2::KitTextPx(s.st->L.H, s.st->L.k)))
        return why = "the kit's Begin failed", false;
    run.drawPx = hud2kit::TextPx();
    g_clock.t = s.t;
    run.drawn = *s.st;
    hud2::Draw(ClockHost(), *s.draw, run.drawn);
    hud2kit::Mark("comm.end");
    std::string err;
    const bool copied = fldl::CopyOpenPass(run.over, run.textures, err);
    hud2kit::End();
    kitlist::Take();
    benchreplay::Unbind();
    if (!copied)
        return why = "the pass not copied: " + err, false;
    run.ok = true;
    return true;
}

// ---------------------------------------------------------------- a reticle timeline
namespace
{
using reticlerules::HudIn;
// HudIn's `zone` (21 Nov 2026): a build before it has no such input
template <class T> auto ZoneOf(T& in, int) -> decltype(static_cast<void>(in.zone), static_cast<bool*>(nullptr)) { return &in.zone; }
template <class T> bool* ZoneOf(T&, long) { return nullptr; }

struct Member
{
    const char* name;
    char kind; // 'b' bool, 'f' float, 'i' int, 'u' uint32, 'd' double
    size_t at;
};
#define M(n, k) {#n, k, offsetof(HudIn, n)}
const Member kMembers[] = {M(flying, 'b'), M(hull, 'f'), M(shield, 'f'), M(power, 'f'), M(speed, 'f'), M(throttle, 'f'),
                           M(boost, 'f'), M(charge, 'f'), M(chargeLeft, 'f'), M(cruiseWait, 'f'), M(shieldUp, 'b'),
                           M(kill, 'b'), M(reverse, 'b'), M(burner, 'b'), M(tail, 'b'), M(cruise, 'i'), M(missiles, 'i'),
                           M(ship, 'u'), M(shieldArch, 'u'), M(hullMax, 'f'), M(shieldMax, 'f'), M(reportSeq, 'u'),
                           M(reportAt, 'd'), M(reportSide, 'b'), M(reportBearing, 'f'), M(lane, 'b'), M(loads, 'u'), M(batteries, 'i'), M(nanobots, 'i'),
                           M(now, 'd')};
#undef M
const Member* Find(const std::string& n)
{
    for (const Member& m : kMembers)
        if (n == m.name)
            return &m;
    return nullptr;
}
double Get(const HudIn& in, const Member& m)
{
    const char* p = reinterpret_cast<const char*>(&in) + m.at;
    switch (m.kind)
    {
    case 'b': return *reinterpret_cast<const bool*>(p) ? 1 : 0;
    case 'f': return *reinterpret_cast<const float*>(p);
    case 'i': return *reinterpret_cast<const int*>(p);
    case 'u': return *reinterpret_cast<const uint32_t*>(p);
    default: return *reinterpret_cast<const double*>(p);
    }
}
void Put(HudIn& in, const Member& m, double v)
{
    char* p = reinterpret_cast<char*>(&in) + m.at;
    switch (m.kind)
    {
    case 'b': *reinterpret_cast<bool*>(p) = v != 0; break;
    case 'f': *reinterpret_cast<float*>(p) = static_cast<float>(v); break;
    case 'i': *reinterpret_cast<int*>(p) = static_cast<int>(v); break;
    case 'u': *reinterpret_cast<uint32_t*>(p) = static_cast<uint32_t>(v); break;
    default: *reinterpret_cast<double*>(p) = v; break;
    }
}
// The arch's frame as the rules' items (an arch timeline): one item per part the builder marks (reticle_view.h List::cuts:
// glass, bands, meter, bursts, surge, fall, rim, hot, charge, hub, plate) and list ("arch_<part>.<list>", kind 'S'), its
// box its triangles' box, its opacity their light - each triangle's alpha x its colour's luminance (the dark list: its
// alpha), averaged over their area, so a flash to white or a colour beat is a change of it. Each marked part is its own
// part for T5 (a tag's first word): T5 links the changes of one part's items into one run of flashes, so two parts that
// beat against each other (the failed rim dimming while the ship circle's alarm ring brightens, 3 a second each) would
// read as twice the rate if they were one part. The thrown and passing effects (bursts, surge, fall, hot, charge) move by
// design: kArchThrown, skipped by T3 / T4 as the scene's marks are, judged by T1 and T5. The texts one item each, by their
// own tags, their box a measure made without a font (0.55 em a character): a timeline judges moves and flashes, not the
// fit of a word.
const std::vector<std::string> kArchThrown = {"arch_bursts", "arch_surge", "arch_fall", "arch_hot", "arch_charge"};
std::vector<benchseq::Item> ArchItems(const reticleview::Out& o)
{
    std::vector<benchseq::Item> items;
    if (!o.drawn)
        return items;
    const char* const kLists[3] = {"dark", "light", "over"};
    const std::vector<holo::Vtx>* lists[3] = {&o.list.dark, &o.list.light, &o.list.over};
    const std::vector<reticleview::List::Cut>& cuts = o.list.cuts;
    struct Acc
    {
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        double areaSum = 0, lightSum = 0;
        std::vector<std::pair<double, double>> tris; // (light, area)
    };
    for (int l = 0; l < 3; ++l)
    {
        const std::vector<holo::Vtx>& v = *lists[l];
        auto at = [&](size_t c) { return c >= cuts.size() ? v.size() : l == 0 ? cuts[c].dark : l == 1 ? cuts[c].light : cuts[c].over; };
        std::vector<std::pair<std::string, Acc>> parts; // (in the order first marked)
        for (size_t c = 0; c <= cuts.size(); ++c) // (c 0: what came before the first mark; c: the part of cut c - 1)
        {
            const std::string name = c ? cuts[c - 1].part : "first";
            auto pi = std::find_if(parts.begin(), parts.end(), [&](const auto& p) { return p.first == name; });
            if (pi == parts.end())
                parts.push_back({name, Acc()}), pi = parts.end() - 1;
            Acc& acc = pi->second;
            float &x0 = acc.x0, &y0 = acc.y0, &x1 = acc.x1, &y1 = acc.y1;
            double &areaSum = acc.areaSum, &lightSum = acc.lightSum;
            const size_t from = c ? at(c - 1) : 0, to = std::min(v.size(), at(c));
            for (size_t i = from; i + 2 < to; i += 3)
            {
                const holo::Vtx* t[3] = {&v[i], &v[i + 1], &v[i + 2]};
                const double area = std::fabs((t[1]->x - t[0]->x) * (t[2]->y - t[0]->y) - (t[2]->x - t[0]->x) * (t[1]->y - t[0]->y)) / 2;
                double light = 0;
                for (const holo::Vtx* p : t)
                {
                    const double a = (p->col >> 24) / 255.0, r = (p->col >> 16 & 255) / 255.0, gr = (p->col >> 8 & 255) / 255.0,
                                 b = (p->col & 255) / 255.0;
                    light += a * (l == 0 ? 1.0 : 0.2126 * r + 0.7152 * gr + 0.0722 * b) / 3;
                }
                if (area < 1e-4 || light <= 0.0005)
                    continue;
                for (const holo::Vtx* p : t)
                    x0 = std::min(x0, p->x), y0 = std::min(y0, p->y), x1 = std::max(x1, p->x), y1 = std::max(y1, p->y);
                areaSum += area, lightSum += area * light, acc.tris.push_back({light, area});
            }
        }
        for (auto& p : parts)
        {
            if (p.second.areaSum <= 0)
                continue;
            // its light: the mean over the brightest quarter of its drawn area (a thin stroke's flash or a glow's peak is not
            // averaged away over the whole glass; a part lit evenly reads its own light)
            std::sort(p.second.tris.begin(), p.second.tris.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
            double area = 0, light = 0;
            for (const auto& tr : p.second.tris)
            {
                const double take = std::min(tr.second, 0.25 * p.second.areaSum - area);
                if (take <= 0)
                    break;
                area += take, light += take * tr.first;
            }
            benchseq::Item it;
            it.kind = 'S', it.tag = "arch_" + p.first + "." + kLists[l];
            it.x0 = p.second.x0, it.y0 = p.second.y0, it.x1 = p.second.x1, it.y1 = p.second.y1;
            it.alpha = static_cast<float>(std::min(1.0, area > 0 ? light / area : 0.0));
            items.push_back(std::move(it));
        }
    }
    for (const reticleview::Text& t : o.list.texts)
    {
        if (t.s.empty())
            continue;
        benchseq::Item it;
        it.kind = 'T', it.tag = t.tag ? t.tag : "", it.text = Utf8(t.s);
        const float w = 0.55f * t.size * static_cast<float>(t.s.size());
        const float x0 = t.r > 0 ? t.x + t.r * std::sin(t.angle) : t.x, y = t.r > 0 ? t.y - t.r * std::cos(t.angle) : t.y;
        it.x0 = t.align == hud2kit::Right ? x0 - w : t.align == hud2kit::Center ? x0 - w / 2 : x0;
        it.x1 = it.x0 + w, it.y0 = y - t.size / 2, it.y1 = y + t.size / 2;
        it.alpha = (t.argb >> 24) / 255.0f;
        items.push_back(std::move(it));
    }
    return items;
}
} // namespace

static void RunReticle(const Timeline& tl, bool keepSnaps, Result& out)
{
    const bool arch = tl.subject == "arch";
    reticleview::Settings aset;
    aset.pictures = arch && tl.look && tl.pictures;
    HudIn in;
    bool zoneSaid = false;
    double t0 = 1.0; // (the reticle's clock: `now`; a base may set it)
    // a name the build's input lacks: `zone` before 21 Nov 2026 is a world fact the rules did not read, said once; any
    // other unknown name fails the timeline
    auto setOne = [&](const std::string& name, double v, bool add, std::string& why) -> bool {
        if (name == "zone")
        {
            if (bool* z = ZoneOf(in, 0))
                return *z = add ? (*z || v != 0) : v != 0, true;
            if (!zoneSaid)
                out.notes.push_back("this build's reticle rules take no `zone` (HudIn has no such member, as before 21 Nov 2026): "
                                    "the world's damaging zone is not one of their inputs here"),
                    zoneSaid = true;
            return true;
        }
        if (name == "report") // a hit report: the sequence steps by v, seen now (hud2_data.cpp keeps the last one's time)
        {
            in.reportSeq += static_cast<uint32_t>(v), in.reportAt = in.now;
            return true;
        }
        if (arch && (name == "numbers" || name == "motion")) // (the arch's settings: hud_numbers, skin_motion)
        {
            int& s = name == "numbers" ? aset.numbers : aset.motion;
            return s = static_cast<int>(add ? s + v : v), true;
        }
        const Member* m = Find(name);
        if (!m)
            return why = "\"" + name + "\": not a member of reticlerules::HudIn (nor `report`, `zone`)", false;
        Put(in, *m, add ? Get(in, *m) + v : v);
        return true;
    };
    std::string why;
    for (const auto& kv : tl.base)
    {
        char* end = nullptr;
        const double v = strtod(kv.second.c_str(), &end);
        if (!end || *end)
            return void(out.error = "\"base\": " + kv.first + " is not a number");
        if (kv.first == "now")
            t0 = v;
        else if (!setOne(kv.first, v, false, why))
            return void(out.error = "\"base\": " + why);
    }
    for (const auto& kv : tl.set)
    {
        char* end = nullptr;
        const double v = strtod(kv.second.c_str(), &end);
        if (!end || *end || !setOne(kv.first, v, false, why))
            return void(out.error = "\"set\": " + (why.empty() ? kv.first + " is not a number" : why));
    }
    const auto sched = Schedule(tl);
    reticlerules::Carry c;
    const reticlerules::Mounts none{};
    reticlemodel::Model m;
    // the arch (an arch timeline): built every frame from the frame's facts at the timeline's size, with the caller's look
    // (none: the plain bands in HUD 2's colours) and no text measures (the solve's defaults: no row move); its fade 1
    auto archSt = std::make_unique<reticleview::State>();
    reticleview::Out archOut;
    const reticleview::Size archSize{static_cast<float>(tl.w), static_cast<float>(tl.h), 1, nullptr};
    int breaks = 0, charges = 0, hitFrames = 0;
    if (arch)
        out.w = tl.w, out.h = tl.h;
    struct Tally
    {
        int pass = 0, fail = 0;
        std::string firstFail;
    };
    std::map<std::string, Tally> tallies; // "<label>: <band> <want>"
    std::vector<std::string> order;
    // the eased adds under way (an event's "ease"): from the frame it fired, add x smoothstep((t - from) / ease), each frame
    // the step since the last (`done` what of it is applied), so overlapping eases and later sets compose
    struct Easing
    {
        const Event* ev;
        double from, done;
    };
    std::vector<Easing> easing;
    for (int k = 0; k < tl.frames; ++k)
    {
        const double t = k * tl.dt;
        in.now = t0 + t;
        benchseq::Frame frame;
        frame.t = t;
        std::vector<const Event*> fired;
        if (auto e = sched.find(k); e != sched.end())
            for (size_t ei : e->second)
            {
                const Event& ev = tl.events[ei];
                for (const auto& kv : ev.set)
                {
                    char* end = nullptr;
                    const double v = strtod(kv.second.c_str(), &end);
                    if (!end || *end || !setOne(kv.first, v, false, why))
                        return void(out.error = "the event at t " + benchseq::Num(ev.t) + ": " + (why.empty() ? kv.first + " is not a number" : why));
                }
                if (ev.ease > 0)
                {
                    for (const auto& kv : ev.add)
                        if (!Find(kv.first))
                            return void(out.error = "the event at t " + benchseq::Num(ev.t) + ": \"ease\" spreads an add of reticlerules::HudIn's "
                                                    "members only, not \"" + kv.first + "\"");
                    easing.push_back({&ev, t, 0.0});
                }
                else
                    for (const auto& kv : ev.add)
                        if (!setOne(kv.first, kv.second, true, why))
                            return void(out.error = "the event at t " + benchseq::Num(ev.t) + ": " + why);
                frame.events.push_back(ev.label.empty() ? "an event" : ev.label);
                fired.push_back(&ev);
            }
        for (size_t i = 0; i < easing.size();)
        {
            Easing& es = easing[i];
            const double x = std::min(1.0, std::max(0.0, (t - es.from) / es.ev->ease)), u = x * x * (3 - 2 * x);
            for (const auto& kv : es.ev->add)
                setOne(kv.first, kv.second * (u - es.done), true, why);
            es.done = u;
            if (u >= 1.0)
                easing.erase(easing.begin() + static_cast<std::ptrdiff_t>(i));
            else
                ++i;
        }
        reticlerules::Step(c, in, none, m);
        if (arch && keepSnaps)
            out.archModels.push_back(m), out.archNow.push_back(in.now);
        std::string facts;
        bool reported = false;
        for (int h = 0; h < m.nHits; ++h)
        {
            facts += std::string(facts.empty() ? "" : "; ") + (m.hits[h].band ? "hull" : "shield") + " fell " + benchseq::Num(m.hits[h].loss) +
                     ": " + (m.hits[h].reported ? "a hit" : "a drain");
            reported |= m.hits[h].reported;
        }
        for (int u = 0; u < m.nUses; ++u)
            facts += std::string(facts.empty() ? "" : "; ") + (m.uses[u].kind == 0 ? "a shield battery used" : "a nanobot used");
        std::string archGot = "none";
        if (arch)
        {
            reticleview::Build(m, tl.look, archSize, aset, {in.now}, 1, *archSt, archOut);
            frame.items = ArchItems(archOut);
            const float half = static_cast<float>(tl.dt) * 0.5f;
            archGot = archOut.brkAge <= half ? "break" : archOut.chargeAge <= half ? "charge" : "none";
            breaks += archGot == "break", charges += archGot == "charge", hitFrames += reported;
            if (archGot != "none")
                facts += std::string(facts.empty() ? "" : "; ") + "the arch's " + archGot + " begins";
        }
        out.frameFacts.push_back(facts.empty() ? "no fall" : facts);
        for (const Event* ev : fired)
            for (const auto& x : ev->expect)
            {
                if (x.first == "arch") // (an arch timeline: the arch's own event in this frame)
                {
                    if (!arch || (x.second != "break" && x.second != "charge" && x.second != "none"))
                        return void(out.error = "an event's expect \"arch\": \"break\", \"charge\" or \"none\", in an arch timeline");
                    const std::string key = (ev->label.empty() ? "an event" : ev->label) + ": the arch's " + x.second;
                    if (!tallies.count(key))
                        order.push_back(key);
                    Tally& tly = tallies[key];
                    if (archGot == x.second)
                        ++tly.pass;
                    else if (!tly.fail++)
                        tly.firstFail = "t " + benchseq::Num(t) + " s: " + archGot;
                    continue;
                }
                const int band = x.first == "shield" ? 0 : x.first == "hull" ? 1 : -1;
                if (band < 0 || (x.second != "hit" && x.second != "drain" && x.second != "none"))
                    return void(out.error = "an event's expect: \"shield\" or \"hull\": \"hit\", \"drain\" or \"none\" (an arch timeline: "
                                            "\"arch\": \"break\", \"charge\" or \"none\")");
                const reticlemodel::Hit* hit = nullptr;
                for (int h = 0; h < m.nHits; ++h)
                    if (m.hits[h].band == band)
                        hit = &m.hits[h];
                const std::string got = !hit ? "none" : hit->reported ? "hit" : "drain";
                const std::string key = (ev->label.empty() ? "an event" : ev->label) + ": the " + x.first + "'s fall " + x.second;
                if (!tallies.count(key))
                    order.push_back(key);
                Tally& tly = tallies[key];
                if (got == x.second)
                    ++tly.pass;
                else
                {
                    if (!tly.fail)
                        tly.firstFail = "t " + benchseq::Num(t) + " s: " + got;
                    ++tly.fail;
                }
            }
        out.frames.push_back(std::move(frame));
    }
    for (const std::string& k : order)
    {
        const Tally& tly = tallies[k];
        const int n = tly.pass + tly.fail;
        out.checks.push_back(std::string(tly.fail ? "FAIL " : "PASS ") + k + ": " + std::to_string(tly.pass) + " of " + std::to_string(n) +
                             " frames" + (tly.fail ? " (first wrong at " + tly.firstFail + ")" : ""));
        out.checksFailed += tly.fail ? 1 : 0;
    }
    out.notes.push_back("the reticle's facts (reticle_rules.h Step) per frame; no mounts read (no gun or launcher events); "
                        "counted over the run: " + std::to_string(c.hits) + " hits, " + std::to_string(c.drains) + " drains, " +
                        std::to_string(c.reports) + " reports");
    if (arch)
        out.notes.push_back("the arch (reticle_view.h Build, the core library in use) at " + std::to_string(tl.w) + "x" + std::to_string(tl.h) +
                            " from those facts each frame, " +
                            (tl.look ? "the look " + tl.lookName + (aset.pictures ? " with its pattern pictures" : " (its pictures off)") : std::string("no look")) +
                            ", no text measures: " + std::to_string(breaks) + " breaks, " +
                            std::to_string(charges) + " supercharges; " + std::to_string(hitFrames) + " frames with a hit; its parts by the builder's marks (timeline.cpp ArchItems), the thrown "
                            "effects (bursts, surge, fall, hot, charge) skipped by T3 / T4");
    if (order.empty() && !arch)
        out.cannotJudge = true, out.notes.push_back("no expectation: nothing judged");
    out.ok = true;
}

void RunTimeline(const Timeline& tl, const std::string& root, bool keepSnaps, Result& out)
{
    out = Result();
    out.kind = "timeline";
    if (tl.subject == "hud2")
        RunHud2(tl, root, keepSnaps, out);
    else
        RunReticle(tl, keepSnaps, out);
    if (!out.ok)
        return;
    std::set<std::string> rules = tl.rules;
    if (rules.count("none"))
        rules.clear();
    else if (rules.empty() && (tl.subject == "hud2" || tl.subject == "arch"))
        rules = {"T1", "T3", "T4", "T5"};
    benchseq::Rules r = tl.r;
    if (tl.subject == "arch")
        r.tiedTags.insert(r.tiedTags.end(), kArchThrown.begin(), kArchThrown.end());
    r.judgeFrom = tl.judgeFrom >= 0 ? tl.judgeFrom : out.resized ? 0.5 : 0.0;
    if (r.judgeFrom > 0)
        out.notes.push_back("T1 and T3 judge and T5 counts from t " + benchseq::Num(r.judgeFrom) + " s" +
                            (tl.judgeFrom < 0 ? " (drawn at another size than the stage: the first frames are the resize's settling)" : ""));
    if (!rules.empty())
        benchseq::Link(out.frames, r.visibleAlpha), benchseq::Check(out.frames, out.h, r, rules, out.findings, out.told);
    out.judged = rules;
    std::string asked;
    for (const std::string& s : rules)
        asked += (asked.empty() ? "" : " ") + s;
    out.notes.insert(out.notes.begin(), "rules asked: " + (asked.empty() ? std::string("none") : asked) + "; " +
                                            std::to_string(out.frames.size()) + " frames of " + benchseq::Num(tl.dt) + " s");
}

// ---------------------------------------------------------------- a clip
// The inputs whose change is an event in a clip: what core's frame tells HUD 2, the fight, the target, the box, the
// letterbox, the subtitles' panels (the dialogue and the comm feed: the context line yields to the feed and comes back when it
// closes, the engine's noshield clip, bench E3 audit 338_), the screen, and what the model shows that comes and goes (the
// prompts, the alert, the lit slots: nanobots, batteries, countermeasures, mines, the place line while it stands: the nav's
// lines close up when it goes, the engine's drainhit clip; the cruise's state, off / charging / cruising: the charge's number
// gives way to CRUISE ON, its cruise clip).
static std::string Discrete(const hud2state::StateDoc& d)
{
    hud2state::Writer w;
    w.Open(nullptr, '{');
    w("ctx", const_cast<hud2::Context&>(d.in.ctx));
    w.Close('}', true);
    char b[320];
    const HudRect& g = d.in.subs.rec.dialogue;
    const HudRect& f = d.in.subs.rec.chat;
    snprintf(b, sizeof b,
             " combat=%d target=%u box=%d letterbox=%d screen=%dx%d dialogue=%.3f,%.3f,%.3f,%.3f feed=%.3f,%.3f,%.3f,%.3f prompts=%d,%08x "
             "lit=%d%d%d%d place=%d cruise=%d alert=",
             d.in.combat ? 1 : 0, d.in.targetId, d.in.boxUp ? 1 : 0, d.in.letterbox ? 1 : 0, d.in.screenW, d.in.screenH, g.x0, g.y0,
             g.x1, g.y1, f.x0, f.y0, f.x1, f.y1, d.st.m.nCtx, d.st.ctxSig, d.st.m.hot[0], d.st.m.hot[1], d.st.m.hot[2], d.st.m.hot[3],
             d.st.m.placeLeft > 0 ? 1 : 0, d.st.m.cruise);
    return w.out + b + Utf8(d.st.m.alert);
}

void RunClip(const std::vector<std::string>& records, const benchseq::Rules& rules, const std::set<std::string>& asked, Result& out)
{
    out = Result();
    out.kind = "clip";
    std::string prevSig;
    double t = 0;
    auto run = std::make_unique<benchreplay::Run>();
    std::vector<hud2kit::Drawn> items;
    bool partial = false;
    for (size_t i = 0; i < records.size(); ++i)
    {
        const std::string& rec = records[i];
        std::string text, why;
        auto doc = std::make_unique<hud2state::StateDoc>();
        std::vector<std::string> missing;
        out.records.push_back(rec);
        if (!ReadFileText(rec, text) || !hud2state::Read(text, *doc, &why, nullptr, &missing))
        {
            out.frameVerdict.push_back("FAILED");
            ++out.framesFailed;
            out.notes.push_back(rec + ": does not read: " + why);
            out.frames.push_back(benchseq::Frame());
            continue;
        }
        partial = partial || !missing.empty();
        if (i == 0)
            out.w = doc->render.sw, out.h = doc->render.sh;
        run->items = &items;
        benchreplay::Replay(*doc, *run);
        std::string verdict;
        if (run->ok)
        {
            std::string list, err, gameList;
            fldl::Meta meta;
            meta.state = doc->state, meta.buildGame = doc->build, meta.priv = true, meta.inputs = doc->list.inputs;
            meta.record = rec.substr(rec.find_last_of("\\/") + 1);
            benchreplay::Verdict v;
            if (doc->list.file.empty() || !ReadFileText(Folder(rec) + doc->list.file, gameList))
                verdict = "NOT COMPARED", ++out.framesUncompared;
            else if (!fldl::ListJson(meta, run->underDrawn ? &run->under : nullptr, run->over, {}, list, err))
                verdict = "FAILED", ++out.framesFailed, out.notes.push_back(rec + ": the bench's list: " + err);
            else
            {
                benchreplay::Compare(*doc, gameList, *run, list, v, nullptr, &missing);
                verdict = v.partial ? "PARTIAL" : v.differences || v.fontDifferences ? "DIFFERS" : "EQUAL";
                if (verdict == "EQUAL")
                    ++out.framesEqual;
                else if (verdict == "DIFFERS")
                {
                    ++out.framesDiffer;
                    if (out.framesDiffer <= 3 && !v.lines.empty())
                        out.notes.push_back(rec + ": " + v.lines.front());
                }
                else
                    ++out.framesUncompared;
            }
        }
        else
        {
            // drawn leniently: a record of another code, or one kept without its tape's end
            const std::string error = run->error;
            benchreplay::VariantOut vo;
            run->items = &items;
            benchreplay::ReplayVariant(*doc, benchreplay::Overrides(), *run, vo);
            verdict = run->ok ? "LENIENT" : "FAILED";
            ++(run->ok ? out.framesUncompared : out.framesFailed);
            if (out.notes.size() < 8)
                out.notes.push_back(rec + ": not replayed exactly (" + error + ")" + (run->ok ? ": drawn leniently" : ""));
        }
        benchreplay::Unbind();
        out.frameVerdict.push_back(verdict);
        if (i > 0)
            t += doc->in.dt > 0 ? doc->in.dt : 1.0 / 60.0;
        benchseq::Frame f = run->ok ? FrameOf(items, t) : benchseq::Frame();
        f.t = t;
        const std::string sig = Discrete(*doc);
        if (i > 0 && sig != prevSig)
            f.events.push_back("an input changed");
        prevSig = sig;
        out.frames.push_back(std::move(f));
    }
    if (records.size() < 2)
        return void(out.error = "a clip needs two frames or more");
    if (partial)
        out.cannotJudge = true, out.notes.push_back("partial records (older than today's structs): never a proof; record again");
    out.notes.insert(out.notes.begin(), std::to_string(records.size()) + " frames; level 1: " + std::to_string(out.framesEqual) + " equal, " +
                                            std::to_string(out.framesDiffer) + " differ, " + std::to_string(out.framesUncompared) +
                                            " not compared, " + std::to_string(out.framesFailed) + " failed; the time from each frame's dt");
    benchseq::Link(out.frames, rules.visibleAlpha);
    benchseq::Check(out.frames, out.h, rules, asked, out.findings, out.told);
    out.judged = asked.empty() ? std::set<std::string>{"T1", "T3", "T4", "T5"} : asked; // (none asked: Check judges them all)
    out.ok = out.framesFailed == 0;
    if (!out.ok)
        out.error = std::to_string(out.framesFailed) + " frame(s) failed to replay";
}

std::vector<std::pair<std::string, std::vector<std::string>>> ClipsIn(const std::string& folder, size_t minFrames)
{
    std::map<std::string, std::map<int, std::string>> by;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((folder + "\\*.flstate.json").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            std::string n = fd.cFileName, stem = n.substr(0, n.size() - 13);
            const size_t f = stem.rfind("_f");
            if (f == std::string::npos)
                continue;
            by[stem.substr(0, f)][atoi(stem.c_str() + f + 2)] = folder + "\\" + n;
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    std::vector<std::pair<std::string, std::vector<std::string>>> out;
    for (auto& s : by)
        if (s.second.size() >= std::max<size_t>(2, minFrames))
        {
            std::vector<std::string> v;
            for (auto& kv : s.second)
                v.push_back(kv.second);
            out.push_back({s.first, v});
        }
    return out;
}

// ---------------------------------------------------------------- the report
int ExitOf(const Result& r)
{
    if (!r.ok)
        return 5;
    if (r.Red())
        return 4;
    return r.cannotJudge ? 6 : 0;
}
static std::string Verdict(const Result& r)
{
    if (!r.ok)
        return "FAILED";
    if (r.Red())
        return "RED";
    return r.cannotJudge ? "CANNOT JUDGE" : "GREEN";
}

std::string Report(const Result& r, const std::string& name)
{
    std::string o = Verdict(r) + " " + name + " (" + r.kind + ", " + std::to_string(r.frames.size()) + " frames";
    if (r.w)
        o += ", " + std::to_string(r.w) + "x" + std::to_string(r.h);
    o += "): " + std::to_string(r.findings.size()) + " finding(s), " + std::to_string(r.checksFailed) + " of " + std::to_string(r.checks.size()) +
         " check(s) failed" + (r.framesDiffer ? ", " + std::to_string(r.framesDiffer) + " frame(s) differ from the game's" : "") + "\n";
    if (!r.ok)
        o += "  error: " + r.error + "\n";
    std::map<std::string, int> perRule;
    for (const benchseq::Finding& f : r.findings)
        if (++perRule[f.rule] <= 12)
            o += "  " + f.rule + " frames " + std::to_string(f.from) + ".." + std::to_string(f.to) + ": " + f.what + "\n";
    for (const auto& kv : perRule)
        if (kv.second > 12)
            o += "  " + kv.first + ": " + std::to_string(kv.second - 12) + " more\n";
    for (const std::string& c : r.checks)
        o += "  " + c + "\n";
    if (r.judged.count("T5"))
        o += "  " + benchseq::Words(r.told) + "\n";
    for (const std::string& n : r.notes)
        o += "  note: " + n + "\n";
    return o;
}

static std::string J(const std::string& s)
{
    std::string o = hud2state::Writer::Quote(s);
    return o;
}
std::string ReportJson(const Result& r, const std::string& name, bool perFrame, const std::string& itemsOf)
{
    std::string o = "{\"name\": " + J(name) + ", \"kind\": " + J(r.kind) + ", \"verdict\": " + J(Verdict(r)) + ", \"exit\": " +
                    std::to_string(ExitOf(r)) + ", \"error\": " + J(r.error) + ", \"w\": " + std::to_string(r.w) + ", \"h\": " +
                    std::to_string(r.h) + ", \"frames\": " + std::to_string(r.frames.size()) + ",\n\"findings\": [";
    for (size_t i = 0; i < r.findings.size(); ++i)
    {
        const benchseq::Finding& f = r.findings[i];
        // the place: the item's box in the first frame of the finding that draws it (the window outlines it; null when none does)
        std::string box = "null";
        for (int k = std::max(0, f.from); k <= f.to && k < static_cast<int>(r.frames.size()) && box == "null"; ++k)
            for (const benchseq::Item& it : r.frames[static_cast<size_t>(k)].items)
                if (it.key == f.key)
                {
                    box = "[" + benchseq::Num(it.x0) + ", " + benchseq::Num(it.y0) + ", " + benchseq::Num(it.x1) + ", " + benchseq::Num(it.y1) + "]";
                    break;
                }
        o += std::string(i ? ",\n" : "\n") + "{\"rule\": " + J(f.rule) + ", \"from\": " + std::to_string(f.from) + ", \"to\": " +
             std::to_string(f.to) + ", \"key\": " + J(f.key) + ", \"what\": " + J(f.what) + ", \"box\": " + box + "}";
    }
    o += "],\n\"checks\": [";
    for (size_t i = 0; i < r.checks.size(); ++i)
        o += std::string(i ? ", " : "") + J(r.checks[i]);
    o += "],\n\"rules\": [";
    {
        bool first = true;
        for (const std::string& s : r.judged)
            if (s != "T5") // (told, not judged: "flashes")
                o += std::string(first ? "" : ", ") + "{\"rule\": " + J(s) + ", \"judged\": true}", first = false;
    }
    o += "],\n\"flashes\": [";
    for (size_t i = 0; i < r.told.size(); ++i)
        o += std::string(i ? ", " : "") + "{\"part\": " + J(r.told[i].part) + ", \"most_in_a_second\": " + std::to_string(r.told[i].most) + ", \"from\": " +
             benchseq::Num(r.told[i].from) + ", \"to\": " + benchseq::Num(r.told[i].to) + "}";
    o += "],\n\"notes\": [";
    for (size_t i = 0; i < r.notes.size(); ++i)
        o += std::string(i ? ", " : "") + J(r.notes[i]);
    o += "]";
    if (perFrame)
    {
        o += ",\n\"per_frame\": [";
        for (size_t k = 0; k < r.frames.size(); ++k)
        {
            const benchseq::Frame& f = r.frames[k];
            std::string ev;
            for (size_t i = 0; i < f.events.size(); ++i)
                ev += std::string(i ? ", " : "") + J(f.events[i]);
            o += std::string(k ? ",\n" : "\n") + "{\"t\": " + benchseq::Num(f.t) + ", \"items\": " + std::to_string(f.items.size()) +
                 ", \"events\": [" + ev + "]" + (k < r.frameVerdict.size() ? ", \"level1\": " + J(r.frameVerdict[k]) : "") +
                 (k < r.frameFacts.size() ? ", \"facts\": " + J(r.frameFacts[k]) : "");
            if (!itemsOf.empty())
            {
                std::string its;
                for (const benchseq::Item& it : f.items)
                    if (it.key.find(itemsOf) != std::string::npos)
                        its += std::string(its.empty() ? "" : ", ") + "[" + J(it.key) + ", " + benchseq::Num(it.x0) + ", " + benchseq::Num(it.y0) +
                               ", " + benchseq::Num(it.x1) + ", " + benchseq::Num(it.y1) + ", " + benchseq::Num(it.alpha) + ", " + J(it.text) + "]";
                o += ", \"drawn\": [" + its + "]";
            }
            o += "}";
        }
        o += "]";
    }
    return o + "}";
}
} // namespace benchtime
