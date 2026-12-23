// HUD 2's state as text (modules\hud\src\hud2_state_io.h, audit 71b B4a): every struct's Fields list is whole (each
// member listed once: its count is the compiler's, and no two listed members share a byte), a sentinel round trip (every
// member set to a value its default does not have, written, read back into a state that held other values, written again:
// the two texts equal), and the reader refuses what is not a whole state; a frame the game recorded (tests\unit\bench\, B4b)
// reads back and writes again byte for byte. FLVIBED_STATE_PINS=1 prints the pins.
#include "test.h"

#include "../../modules/hud/src/hud2_state_io.h"
#include "../../core/game/screens/model_fields.h"
#include "../../modules/hud/src/pages/page_scene.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <set>
#include <string>
#include <typeinfo>
#include <vector>

namespace
{
// Sets every listed member to a value its default does not have (a flag flipped, a number moved, text appended with the
// characters the writer must escape and encode).
struct Filler
{
    static constexpr bool kSets = true, kFills = true;
    unsigned n = 0;
    bool failed = false;

    template <class T> void Int(T& x) { x = static_cast<T>(x + static_cast<T>(1 + ++n % 50)); }
    template <class T> void Real(T& x)
    {
        T y = -x - static_cast<T>(1.5) - static_cast<T>(++n % 97);
        x = y == x ? y + 1 : y;
    }
    void operator()(const char*, bool& x) { x = !x; }
    void operator()(const char*, int& x) { Int(x); }
    void operator()(const char*, unsigned& x) { Int(x); }
    void operator()(const char*, unsigned short& x) { Int(x); }
    void operator()(const char*, long long& x) { Int(x); }
    void operator()(const char*, unsigned long long& x) { Int(x); }
    void operator()(const char*, wchar_t& x) { Int(x); }
    void operator()(const char*, float& x) { Real(x); }
    void operator()(const char*, double& x) { Real(x); }
    void operator()(const char*, std::string& x) { x += "\"\\\x01/\xC3\xA9" + std::to_string(++n); }
    void operator()(const char*, std::wstring& x) { x += L"\"\\\x01" L"\x00E9" L"\x4E2D" L"\xD83D\xDE80" + std::to_wstring(++n); } // (e-acute, a CJK sign, a rocket)
    template <class T> std::enable_if_t<std::is_enum_v<T>> operator()(const char*, T& x)
    {
        x = static_cast<T>(static_cast<std::underlying_type_t<T>>(x) + 1);
    }
    template <class T> std::enable_if_t<std::is_class_v<T> && !hud2state::kIsText<T>> operator()(const char*, T& x)
    {
        using hud2state::Fields; // (and the screens' models' lists in their own namespaces: core\game\screens\model_fields.h)
        Fields(*this, x);
    }
    template <class T, size_t N> void operator()(const char*, T (&a)[N])
    {
        for (T& e : a)
            (*this)(nullptr, e);
    }
    template <class T> void operator()(const char*, std::vector<T>& a)
    {
        if (a.empty())
            a.resize(2);
        for (T& e : a)
            (*this)(nullptr, e);
    }
    template <class T, class F> void group(const char*, T& x, F f) { f(*this, x); }
    template <class T> void note(T&) {}
    void fail(const char*, const char*) { failed = true; }
};

template <class T> struct IsVector : std::false_type
{
};
template <class E, class A> struct IsVector<std::vector<E, A>> : std::true_type
{
};

// The lists against the structs: per struct, the members listed (a fixed array counts its elements, as the compiler's
// count does) equal its member count, and no two listed members share a byte. Each struct type is checked once, from the
// first object of it met.
struct Coverage
{
    static constexpr bool kSets = false, kFills = false;
    struct Span
    {
        size_t at, size, align;
        std::string name;
    };
    struct Frame
    {
        std::string type;
        const char* base;
        size_t size, align, members, listed = 0; // members 0: not an aggregate (no count: the gaps are checked instead)
        std::vector<Span> spans;
    };
    std::vector<Frame> stack;
    std::set<std::string> checked;
    std::vector<std::string> problems;

    // a member of the open struct (a stand-in local of a Fields function lies outside it: not counted)
    void Member(const char* k, const void* p, size_t size, size_t align, size_t count)
    {
        if (stack.empty())
            return;
        Frame& f = stack.back();
        const char* c = static_cast<const char*>(p);
        if (c < f.base || c + size > f.base + f.size)
            return;
        f.spans.push_back({static_cast<size_t>(c - f.base), size, align, k ? k : "[]"});
        f.listed += count;
    }
    template <class T> void Open(const std::string& type, T& x)
    {
        stack.push_back({type, reinterpret_cast<const char*>(&x), sizeof(T), alignof(T), hud2state::MemberCount<T>()});
        if (!std::is_aggregate_v<T>)
            ++nonAggregates;
    }
    template <class T> void Check(T& x)
    {
        if (!checked.insert(typeid(T).name()).second)
            return;
        Open(typeid(T).name(), x);
        using hud2state::Fields;
        Fields(*this, x);
        Close();
    }
    void Close()
    {
        Frame f = stack.back();
        stack.pop_back();
        if (f.members && f.listed != f.members)
            problems.push_back(f.type + ": " + std::to_string(f.listed) + " listed, " + std::to_string(f.members) + " members");
        std::sort(f.spans.begin(), f.spans.end(), [](const Span& a, const Span& b) { return a.at < b.at; });
        size_t end = 0; // the listed bytes so far
        for (size_t i = 0; i < f.spans.size(); ++i)
        {
            const Span& s = f.spans[i];
            if (s.at < end)
                problems.push_back(f.type + ": " + f.spans[i - 1].name + " and " + s.name + " share bytes");
            else if (!f.members && s.at > end && !(s.at - end < s.align && s.at % s.align == 0))
                problems.push_back(f.type + ": bytes " + std::to_string(end) + ".." + std::to_string(s.at) + " before " + s.name + " not listed");
            end = std::max(end, s.at + s.size);
        }
        if (!f.members && f.size - end >= f.align)
            problems.push_back(f.type + ": its last " + std::to_string(f.size - end) + " bytes not listed");
    }
    int nonAggregates = 0;
    template <class T> void Leaf(const char* k, T& x) { Member(k, &x, sizeof(T), alignof(T), 1); }
    void operator()(const char* k, bool& x) { Leaf(k, x); }
    void operator()(const char* k, int& x) { Leaf(k, x); }
    void operator()(const char* k, unsigned& x) { Leaf(k, x); }
    void operator()(const char* k, unsigned short& x) { Leaf(k, x); }
    void operator()(const char* k, long long& x) { Leaf(k, x); }
    void operator()(const char* k, unsigned long long& x) { Leaf(k, x); }
    void operator()(const char* k, wchar_t& x) { Leaf(k, x); }
    void operator()(const char* k, float& x) { Leaf(k, x); }
    void operator()(const char* k, double& x) { Leaf(k, x); }
    void operator()(const char* k, std::string& x) { Leaf(k, x); }
    void operator()(const char* k, std::wstring& x) { Leaf(k, x); }
    template <class T> std::enable_if_t<std::is_enum_v<T>> operator()(const char* k, T& x) { Leaf(k, x); }
    template <class T> std::enable_if_t<std::is_class_v<T> && !hud2state::kIsText<T>> operator()(const char* k, T& x)
    {
        Leaf(k, x);
        Check(x);
    }
    template <class T, size_t N> void operator()(const char* k, T (&a)[N])
    {
        // (an array of arrays counts every inner element, as the compiler's count does: inventoryscreen::Shown::cells)
        Member(k, &a, sizeof(a), alignof(T), N * (sizeof(T) / sizeof(std::remove_all_extents_t<T>)));
        if constexpr (IsVector<T>::value) // (an array of lists: marketscreen::Model::rows; its element type is checked)
        {
            using E = typename T::value_type;
            if constexpr (std::is_class_v<E> && !hud2state::kIsText<E>)
            {
                E e{};
                Check(e);
            }
        }
        else if constexpr (std::is_class_v<T> && !hud2state::kIsText<T>)
            Check(a[0]);
    }
    template <class T> void operator()(const char* k, std::vector<T>& a) // (a member, or a stand-in outside the struct; its element type is checked)
    {
        Leaf(k, a);
        if constexpr (std::is_class_v<T> && !hud2state::kIsText<T>)
        {
            T e = a.empty() ? T() : a[0];
            Check(e);
        }
    }
    template <class T, class F> void group(const char* k, T& x, F f)
    {
        Leaf(k, x);
        if (!checked.insert(typeid(T).name()).second)
            return;
        Open(std::string(k) + " (unnamed)", x);
        f(*this, x);
        Close();
    }
    template <class T> void note(T& x) { Leaf("(by meaning)", x); }
    void fail(const char*, const char*) {}
};

// a threat row's members that came after the first recorded traces
const char* const kLaterThreat[] = {"closing", "reach", "closing_ok", "arrived", "hit_shield", "hit_hull", "rounds", "rounds_near", "near_misses", "missiles",
                                    "since_shot", "firing_at", "ship", "hostile", "deed", "arch", "pose_ok", "vel_ok", "rot", "vel"};

// U-D's optional members (hud2_state_io.h kOptionalMembers), by the end of their paths as the leaves below name them
const char* const kUdOptional[] = {".threat.ship_vel",   ".threat.shots",        ".threat.gone",
                                   ".opt.hud_arch",    ".draw_in.leads_read", ".draw_in.leads",      ".draw_in.leads_rule_w",
                                   ".draw_in.aim_snapped", ".draw_in.aim_band", ".frame_state.arch",
                                   ".frame_state.banner", ".render.st.arch",    ".render.st.banner",
                                   ".render.look_print",  ".opt.hud_panels",   ".draw_in.px4",        ".frame_state.px4",
                                   ".render.st.px4",      ".table.first", // (px4live's: hud_panels, PX4's reads and carry; a layout's first places)
                                   ".frame_in.flight_hud",               // (the new flight HUD drawn, 17 Dec 2026)
                                   ".table.b_extra",      ".table.first_extra"}; // (a pad's extra buttons, f1767897b)

// The leaves of two parsed texts of the same shape that are equal (arrays of other lengths skipped), with their paths.
void SameLeaves(const hud2state::Json& a, const hud2state::Json& b, const std::string& path, std::vector<std::string>& out)
{
    if (a.kind != b.kind)
        return out.push_back(path + " (kind)");
    if (a.kind == hud2state::Json::Object)
    {
        // (an optional member - hud2_state_io.h kOptionalMembers: the tapes' ships, the D9 / D10 reads - is left out at its
        // default: the rest by name)
        auto find = [](const hud2state::Json& j, const std::string& k) -> const hud2state::Json* {
            for (const auto& m : j.members)
                if (m.first == k)
                    return &m.second;
            return nullptr;
        };
        auto optional = [&path](const std::string& k)
        {
            for (const char* o : {"ships", "comm_caption", "comm_rect", "chat_text", "chat_caret", "ang", "ang_ok", "w_marks", "info_tractor", "twice"})
                if (k == o)
                    return true;
            // (U-D's, by their paths: "arch" is also a threat row's member)
            const std::string p = path + "." + k;
            for (const char* o : kUdOptional)
                if (p.size() >= strlen(o) && p.compare(p.size() - strlen(o), std::string::npos, o) == 0)
                    return true;
            return false;
        };
        for (const auto& m : a.members)
            if (const hud2state::Json* o = find(b, m.first))
                SameLeaves(m.second, *o, path + "." + m.first, out);
            else if (!optional(m.first))
                return out.push_back(path + " (members)");
        for (const auto& m : b.members)
            if (!find(a, m.first) && !optional(m.first))
                return out.push_back(path + " (members)");
    }
    else if (a.kind == hud2state::Json::Array)
    {
        if (a.items.size() == b.items.size())
            for (size_t i = 0; i < a.items.size(); ++i)
                SameLeaves(a.items[i], b.items[i], path + "[" + std::to_string(i) + "]", out);
    }
    else if (a.text == b.text)
        out.push_back(path);
}

bool Parse(const std::string& text, hud2state::Json& j)
{
    hud2state::JsonParser p{text};
    return p.Value(j);
}

// `text` with the member line holding `key` taken out / changed (the writer puts one member on a line, the comma last).
std::string Without(std::string text, const std::string& key)
{
    const size_t p = text.find("\"" + key + "\": ");
    if (p == std::string::npos)
        return "";
    return text.erase(p, text.find('\n', p) + 1 - p);
}
std::string Replaced(std::string text, const std::string& from, const std::string& to)
{
    const size_t p = text.find(from);
    return p == std::string::npos ? "" : text.replace(p, from.size(), to);
}

size_t Count(const std::string& s, const std::string& what)
{
    size_t n = 0;
    for (size_t p = s.find(what); p != std::string::npos; p = s.find(what, p + 1))
        ++n;
    return n;
}
} // namespace

// What a recorded frame lacks (`missing`, the tolerant reader's list) but for the members younger than every recorded frame kept here: they stay
// partial until they are recorded again, which starts the game (6336f251a): the settings of 19 and 20 Dec 2026 (18502a1b0, 3cb7b3dad) and
// the prompts' two lanes (c04cb78c9, OW 2215). A record made since has them all: none is taken off its list.
std::vector<std::string> OlderThanRecords(std::vector<std::string> missing)
{
    static const char* const kYounger[] = {".parts.rows.energy_band", ".parts.rows.comm_hologram", ".parts.rows.hud_glow", ".m.lanes", ".m.n_lanes"};
    missing.erase(std::remove_if(missing.begin(), missing.end(),
                                 [](const std::string& s) {
                                     return std::any_of(std::begin(kYounger), std::end(kYounger), [&](const char* y) {
                                         return s.size() > strlen(y) && s.compare(s.size() - strlen(y), std::string::npos, y) == 0;
                                     });
                                 }),
                  missing.end());
    return missing;
}

#define FLV_STATE_PRINT(T) printf("FLV_STATE_PIN(%s, %u, %u);\n", #T, static_cast<unsigned>(sizeof(T)), static_cast<unsigned>(hud2state::MemberCount<T>()));

void Test_hud2_state()
{
    const char* pins = getenv("FLVIBED_STATE_PINS");
    if (pins && *pins == '1')
    {
        FLV_STATE_TYPES(FLV_STATE_PRINT)
    }

    // the lists are whole: every struct reached from a state file and from the frame's answers
    {
        auto doc = std::make_unique<hud2state::StateDoc>();
        hud2::StartOut so;
        hud2::StepOut out;
        Coverage c;
        reticlemodel::Model reticle; // (the reticle's facts: no state file holds them until the bench's record line)
        threatmodel::Frame threat; // (the threat sphere's facts: a trace line, `hud2 threat trace`)
        c.Check(*doc), c.Check(so), c.Check(out), c.Check(reticle), c.Check(threat);
        for (const std::string& p : c.problems)
            fprintf(stderr, "hud2_state: %s\n", p.c_str());
        CHECK(c.problems.empty());
        // FLV_STATE_TYPES' structs (+ the two unnamed eases and tMark among them; the reticle's 6, the threat's 6; WayMark; U-D's
        // 11: LeadIn, the arch's state and its 8, the banner's; px4live's 4: Name, Reads, Seen, Carry; range1's
        // surfacerange::Range, Reads' ranges)
        CHECK(c.checked.size() == 94);
        if (c.checked.size() != 94)
            fprintf(stderr, "hud2_state: %u structs checked\n", static_cast<unsigned>(c.checked.size()));
        CHECK(c.nonAggregates == 1);   // hud2target::State alone is held by its gaps, not its count
    }

    // the threat facts' trace line: one line, read back member for member; a broken or partial line refused
    {
        threatmodel::Frame f, back;
        f.t = 12.345678901234, f.dt = 1.0f / 60, f.model.flying = true, f.model.camOk = true, f.model.camera = threatmodel::Turret;
        f.model.cam.cx = 960, f.model.shipRadius = 21.5f, f.model.scanRange = 2500, f.model.reports = 3, f.model.unpaired = 1;
        threatmodel::Threat t;
        t.id = 77, t.pos[1] = -3.25f, t.dist = 812.5f, t.hits = 2, t.firing = true;
        t.closingOk = true, t.closing = -41.5f, t.reach = 750, t.arrived = true, t.hitShield = 11.96f, t.hitHull = 0;
        t.rounds = 3, t.roundsNear = 1, t.nearMisses = 2, t.missiles = 1, t.sinceShot = 0.25f, t.firingAt = true;
        t.ship = true, t.hostile = true;
        f.model.threats.push_back(t);
        t = threatmodel::Threat();
        t.id = 78, t.missile = true, t.tti = 2.5f, t.owner = 77, t.targets = true;
        f.model.threats.push_back(t);
        const std::string line = hud2state::WriteLine(f);
        CHECK(line.find('\n') == std::string::npos && line.front() == '{' && line.back() == '}');
        std::string err;
        CHECK(hud2state::ReadLine(line, back, &err));
        CHECK(hud2state::WriteLine(back) == line);
        CHECK(back.t == f.t && back.model.threats.size() == 2 && back.model.threats[0].hits == 2 && back.model.threats[1].owner == 77);
        CHECK(back.model.camera == threatmodel::Turret && back.model.unpaired == 1);
        CHECK(back.model.threats[0].closingOk && back.model.threats[0].closing == -41.5f && back.model.threats[0].reach == 750 &&
              back.model.threats[0].arrived && !back.model.threats[1].closingOk && !back.model.threats[1].arrived);
        CHECK(back.model.threats[0].hitShield == 11.96f && back.model.threats[0].hitHull == 0 &&
              back.model.threats[1].hitShield == -1 && back.model.threats[1].hitHull == -1);
        CHECK(back.model.threats[0].rounds == 3 && back.model.threats[0].roundsNear == 1 && back.model.threats[0].nearMisses == 2 &&
              back.model.threats[0].missiles == 1 && back.model.threats[0].sinceShot == 0.25f && back.model.threats[0].firingAt &&
              back.model.threats[1].sinceShot == -1 && !back.model.threats[1].firingAt);
        CHECK(back.model.threats[0].ship && back.model.threats[0].hostile && !back.model.threats[1].ship && !back.model.threats[1].hostile);
        {
            // a line made before closing / reach / closing_ok / arrived / hit_shield / hit_hull and the "firing at us"
            // six, ship and hostile, deed and the body's six: strict, refused; with `missing`, partial, those twenty listed (the
            // hit sizes and since_shot read as unknown, -1) and written back without them
            std::string old = line;
            for (const char* k : kLaterThreat)
            {
                const std::string key = std::string(",\"") + k + "\":";
                size_t p = old.find("\"threats\":"); // (a later struct's member of the same name is not a threat row's)
                while ((p = old.find(key, p)) != std::string::npos)
                {
                    const size_t v = old.find_first_not_of(' ', p + key.size()); // (the writer's space after the colon)
                    old.erase(p, (old[v] == '[' ? old.find(']', v) + 1 : old.find_first_of(",}", v)) - p);
                }
            }
            threatmodel::Frame o;
            std::vector<std::string> lacks;
            CHECK(!hud2state::ReadLine(old, o, &err));
            CHECK(hud2state::ReadLine(old, o, &err, &lacks) && lacks.size() == std::size(kLaterThreat) && hud2state::WriteLine(o, &lacks) == old);
            o.model.threats.resize(2); // (a line not read: the checks below fail, they do not crash)
            CHECK(o.model.threats[0].hitShield == -1 && o.model.threats[0].hitHull == -1);
            CHECK(o.model.threats[0].rounds == 0 && o.model.threats[0].nearMisses == 0 && o.model.threats[0].sinceShot == -1 &&
                  !o.model.threats[0].firingAt);
            CHECK(!o.model.threats[0].closingOk && o.model.threats[0].reach == 0 && o.model.threats[0].hits == 2);
        }
        CHECK(!hud2state::ReadLine(line.substr(0, line.size() - 1), back, &err));
        const size_t at = line.find("\"unpaired\"");
        CHECK(at != std::string::npos && !hud2state::ReadLine(line.substr(0, at - 1) + "}}", back, &err)); // (a member missing)
    }
    // the traces S3's session recorded (audit 299_; git-ignored evidence: "NOT RUN" without them): every line reads and
    // writes back the same, and the session's own counts come out of them (frames, the game's reports, the lit ones). They
    // were made before Threat's later members (kLaterThreat): read as partial lines lacking only those
    {
        const auto onlyNew = [](const std::vector<std::string>& lacks)
        {
            for (const std::string& p : lacks)
            {
                const size_t dot = p.rfind('.');
                const std::string k = dot == std::string::npos ? p : p.substr(dot + 1);
                if (std::find(std::begin(kLaterThreat), std::end(kLaterThreat), k) == std::end(kLaterThreat))
                    return false;
            }
            return true;
        };
        struct Want
        {
            const char* file;
            int frames, reports, lit;
        } const kWant[] = {{"fight1080.threat.jsonl", 8612, 333, 331}, {"fight800.threat.jsonl", 4889, 174, 170},
                           {"noshield800.threat.jsonl", 2694, 43, 40}, {"gunboat800.threat.jsonl", 1588, 153, 148}};
        const std::string dir = g_test.fixtures + "\\..\\..\\..\\research\\experience\\threat_sphere\\s3_facts_20261121\\";
        for (const Want& w : kWant)
        {
            std::ifstream in(dir + w.file);
            if (!in)
            {
                ++g_test.skipped;
                printf("  hud2_state trace %s: NOT RUN (no %s%s)\n", w.file, dir.c_str(), w.file);
                continue;
            }
            int frames = 0, reports = 0, lit = 0, bad = 0;
            std::string line;
            while (std::getline(in, line))
            {
                threatmodel::Frame f;
                std::vector<std::string> lacks;
                if (!hud2state::ReadLine(line, f, nullptr, &lacks) || !onlyNew(lacks) || hud2state::WriteLine(f, &lacks) != line)
                {
                    ++bad;
                    continue;
                }
                ++frames, reports += f.model.reports;
                for (const threatmodel::Threat& t : f.model.threats)
                    lit += t.hits;
            }
            printf("  hud2_state trace %s: %d frames, %d reports, %d lit, %d bad\n", w.file, frames, reports, lit, bad);
            CHECK(bad == 0 && frames == w.frames && reports == w.reports && lit == w.lit);
        }
    }

    // the sentinel round trip
    auto def = std::make_unique<hud2state::StateDoc>();
    auto a = std::make_unique<hud2state::StateDoc>();
    Filler fa;
    hud2state::Fields(fa, *a);
    CHECK(!fa.failed && fa.n > 400);
    const std::string tDef = hud2state::Write(*def), tA = hud2state::Write(*a);
    CHECK(tA.find(hud2state::PrivateMarker()) == std::string::npos && tDef.find(hud2state::PrivateMarker()) != std::string::npos);
    {
        // every member written moved from its default (the schema is a constant)
        hud2state::Json jd, ja;
        CHECK(Parse(tDef, jd) && Parse(tA, ja));
        std::vector<std::string> same;
        SameLeaves(jd, ja, "", same);
        for (const std::string& s : same)
            if (s != ".schema")
                fprintf(stderr, "hud2_state: the filler left %s at its default\n", s.c_str());
        CHECK(same.size() == 1 && same[0] == ".schema");
    }
    auto b = std::make_unique<hud2state::StateDoc>();
    std::string err;
    CHECK(hud2state::Read(tA, *b, &err));
    if (!err.empty())
        fprintf(stderr, "hud2_state: %s\n", err.c_str());
    const std::string tB = hud2state::Write(*b);
    CHECK(tB == tA);
    CHECK(!b->priv && b->st.m.tName == a->st.m.tName && b->st.m.presetData == a->st.m.presetData);
    CHECK(b->st.parts.marquees.clocks.size() == 2 && b->st.m.adapt.compat.note == a->st.m.adapt.compat.note);
    // a state that held other values takes every member from the text
    {
        auto c = std::make_unique<hud2state::StateDoc>();
        Filler f1, f2;
        f2.n = 1000;
        hud2state::Fields(f1, *c), hud2state::Fields(f2, *c);
        CHECK(hud2state::Read(tA, *c) && hud2state::Write(*c) == tA);
        CHECK(hud2state::Read(tDef, *c) && hud2state::Write(*c) == tDef);
    }
    // a float that is not finite, and floats bit for bit
    {
        auto c = std::make_unique<hud2state::StateDoc>();
        c->st.t = std::numeric_limits<float>::quiet_NaN(), c->st.viewZoom = std::numeric_limits<float>::infinity();
        c->st.formDt = -std::numeric_limits<float>::infinity(), c->st.noticeX = 0.1f, c->st.noticeY = -0.0f;
        c->st.navEase.at = 0xFFFFFFFFFFFFFFFFull, c->st.loadoutSig = -0x7FFFFFFFFFFFFFFFll - 1;
        auto d = std::make_unique<hud2state::StateDoc>();
        CHECK(hud2state::Read(hud2state::Write(*c), *d));
        CHECK(std::isnan(d->st.t) && d->st.viewZoom > 1e38f && d->st.formDt < -1e38f && d->st.noticeX == 0.1f);
        CHECK(std::signbit(d->st.noticeY) && d->st.navEase.at == c->st.navEase.at && d->st.loadoutSig == c->st.loadoutSig);
    }

    // the reader refuses what is not a whole state, and leaves its target as it was
    const auto refused = [&](const std::string& text, const char* what, const char* reason)
    {
        auto c = std::make_unique<hud2state::StateDoc>();
        std::string why;
        const bool ok = !text.empty() && !hud2state::Read(text, *c, &why) && hud2state::Write(*c) == tDef &&
                        why.find(reason) != std::string::npos;
        if (!ok)
            fprintf(stderr, "hud2_state: %s: not refused as expected (%s)\n", what, why.c_str());
        return ok;
    };
    // (Step's state and Render's: each member twice, the edits below change Step's, the first)
    CHECK(Count(tA, "\"view_zoom\": ") == 2 && Count(tA, "\"menu_over\": ") == 2 && Count(tA, "\"measured_px\": ") == 2);
    CHECK(tA.find("\"view_zoom\": ") < tA.find("\"render\": {"));
    CHECK(refused(Without(tA, "view_zoom"), "a member missing", "frame_state.view_zoom: expected here, found \"sim\""));
    CHECK(refused(Replaced(tA, "\"view_zoom\": ", "\"zoom_view\": 1,\n\"view_zoom\": "), "an unknown member", "zoom_view"));
    CHECK(refused(Replaced(tA, "\"menu_over\": ", "\"visible\": true,\n\"menu_over\": "), "a member twice", "menu_over: expected"));
    CHECK(refused(Replaced(tA, "\"view_zoom\": ", "\"view_zoom\": \"x\",\n\"sim_was\": "), "a wrong kind", "view_zoom: not a number"));
    CHECK(refused(Replaced(tA, "\"measured_px\": ", "\"measured_px\": 99999999999,\n\"was\": "), "out of range", "out of range"));
    CHECK(refused(Replaced(tA, "\"measured_px\": ", "\"measured_px\": 1.5,\n\"was\": "), "a fraction", "not an integer"));
    CHECK(refused(Replaced(tA, "\"rad_art\": [", "\"rad_art\": [1,"), "an array longer", "an array of 3 for 2"));
    CHECK(refused(Replaced(tA, "\"view_zoom\": ", "\"view_zoom\": 1e39,\n\"was\": "), "a float past its range", "view_zoom: a number out of range"));
    CHECK(refused(Replaced(tA, "\"flstate/0\"", "\"flstate/9\""), "another schema", "not flstate/0"));
    CHECK(refused(Replaced(tA, "\"public\"", "\"open\""), "another privacy", "privacy"));
    CHECK(refused(Replaced(tA, "\"preset_data\": ", "\"preset_data\": 9,\n\"was\": "), "a preset past the table", "preset_data"));
    CHECK(refused(Replaced(tA, "\"compat_cell\": ", "\"compat_cell\": -1,\n\"was\": "), "a copy of no cell", "compat_cell"));
    // (cut at a line's end past the middle: the plain middle fell inside a string once the model grew - GitHub 84 / 85)
    CHECK(refused(tA.substr(0, tA.find('\n', tA.size() / 2)), "a cut text", "missing"));
    CHECK(refused(tA + "{}", "text after the object", "text after the object"));
    CHECK(refused(Replaced(tA, "\"t_name\": \"", "\"t_name\": \"\xC3("), "bytes that are not UTF-8", "not UTF-8")); // (a wide string: the narrow ones are kept as they are)
    CHECK(refused("[]", "not an object", "not an object"));
    // a record made before bench E3 (audit 338_) has no tape `ships`, an optional member (none = no outline source): it reads,
    // strictly and tolerantly, with no member missing and both tapes' ships empty; the member out of its place is refused
    {
        std::string old = tA;
        for (size_t p; (p = old.find("\"ships\": [")) != std::string::npos;)
        {
            const size_t comma = old.rfind(',', p);
            old.erase(comma, old.find('\n', p) - comma);
        }
        CHECK(Count(tA, "\"ships\": [") == 2 && Count(old, "\"ships\": [") == 0);
        auto c = std::make_unique<hud2state::StateDoc>();
        std::string why;
        std::vector<std::string> missing;
        CHECK(hud2state::Read(old, *c, &why));
        auto d = std::make_unique<hud2state::StateDoc>();
        CHECK(hud2state::Read(old, *d, &why, nullptr, &missing) && missing.empty());
        CHECK(c->update.tape.ships.empty() && c->render.tape.ships.empty());
        if (!why.empty())
            fprintf(stderr, "hud2_state: a record with no ships: %s\n", why.c_str());
        CHECK(refused(Replaced(tA, "\"hovered\": ", "\"ships\": [],\n\"hovered\": "), "ships out of place", "expected here"));
    }
    // the D9 / D10 reads (DrawIn comm_caption / comm_rect / chat_text / chat_caret, Model t_mark.ang / ang_ok, w_marks): optional
    // members left out at their defaults, so a record made before them reads whole (strictly, nothing missing) and one written
    // with them at their defaults is the text it was before them; set, they go and come back
    {
        static const char* const kNew[] = {"w_marks", "comm_caption", "comm_rect", "chat_text", "chat_caret", "ang", "ang_ok"};
        const auto key = [](const char* k) { return std::string("\"") + k + "\": "; };
        for (const char* k : kNew)
            CHECK(Count(tDef, key(k)) == 0);
        CHECK(Count(tA, key("comm_caption")) == 1 && Count(tA, key("chat_caret")) == 1 && Count(tA, key("w_marks")) == 2 &&
              Count(tA, key("ang_ok")) == 6);
        // tA without them: what a record made before them holds (from the comma before each member to its value's end: a
        // member last in its object takes the comma with it, one in the middle leaves the next member's)
        std::string old = tA;
        for (const char* k : kNew)
            for (size_t p; (p = old.find(key(k))) != std::string::npos;)
            {
                size_t end = p + key(k).size();
                if (old[end] == '[' || old[end] == '{')
                {
                    int depth = 0;
                    bool quoted = false;
                    for (; end < old.size(); ++end)
                    {
                        const char ch = old[end];
                        if (quoted)
                            quoted = !(ch == '"' && old[end - 1] != '\\');
                        else if (ch == '"')
                            quoted = true;
                        else
                            depth += ch == '[' || ch == '{' ? 1 : ch == ']' || ch == '}' ? -1 : 0;
                        if (!quoted && depth == 0)
                            break;
                    }
                    ++end;
                }
                else
                {
                    end = old.find('\n', p);
                    if (old[end - 1] == ',')
                        --end;
                }
                const size_t comma = old.rfind(',', p);
                old.erase(comma, end - comma);
            }
        for (const char* k : kNew)
            CHECK(Count(old, key(k)) == 0);
        auto c = std::make_unique<hud2state::StateDoc>();
        std::string why;
        std::vector<std::string> missing;
        const bool strict = hud2state::Read(old, *c, &why);
        if (!strict)
            fprintf(stderr, "hud2_state: a record before the D9 / D10 reads: %s\n", why.c_str());
        CHECK(strict && c->draw.commCaption.empty() && c->draw.chatCaret == -1 && c->draw.commRect[2] == 0);
        CHECK(!c->st.m.tMark.angOk && c->st.m.tMark.ang == 0 && !c->st.m.wMarks[0].on && !c->render.st.m.wMarks[1].on);
        CHECK(c->st.m.tMark.x == a->st.m.tMark.x && c->draw.formOn == a->draw.formOn); // (the members beside them from the text)
        CHECK(hud2state::Write(*c) == old);
        auto d = std::make_unique<hud2state::StateDoc>();
        CHECK(hud2state::Read(old, *d, &why, nullptr, &missing) && missing.empty());
        // set, each comes back
        c->draw.commCaption = L"Yates\nLiberty Police", c->draw.commRect[0] = -0.0f, c->draw.chatCaret = 0;
        c->st.m.tMark.angOk = true, c->st.m.tMark.ang = 0, c->st.m.wMarks[1].on = true;
        auto e = std::make_unique<hud2state::StateDoc>();
        const std::string tC = hud2state::Write(*c);
        CHECK(hud2state::Read(tC, *e, &why) && hud2state::Write(*e) == tC);
        CHECK(e->draw.commCaption == c->draw.commCaption && std::signbit(e->draw.commRect[0]) && e->draw.chatCaret == 0);
        CHECK(e->st.m.tMark.angOk && e->st.m.wMarks[1].on && !e->st.m.wMarks[0].on);
        // out of place: refused as any member
        CHECK(refused(Replaced(tA, "\"form_on\": ", "\"chat_caret\": 3,\n\"form_on\": "), "chat_caret out of place", "expected here"));
    }
    // U-D, the recorded-state contract: the frame's facts frame_in.reticle / frame_in.threat are required; hud_arch, the lead
    // list, the arch's / banner's states and the arch's looks print are optional, left out at their defaults (a
    // struct: while its text is a fresh one's). A record made before U-D (tA as its writer would have written it, without all
    // of them) is refused strictly; read as partial it lacks exactly the two facts, and written back with that list it is its
    // own text (so its draw_in and render, list.inputs' text, are unchanged); set, each new member goes and comes back
    {
        const char* const kUd[] = {"frame_in.parts.opt.hud_arch", "frame_in.reticle",     "frame_in.threat",
                                   "draw_in.parts.opt.hud_arch",  "draw_in.leads_read",   "draw_in.leads",
                                   "draw_in.leads_rule_w",        "draw_in.aim_snapped",  "draw_in.aim_band",
                                   "frame_state.arch",            "frame_state.banner",   "render.st.arch",
                                   "render.st.banner",            "render.look_print"};
        const std::vector<std::string> gone(std::begin(kUd), std::end(kUd));
        const auto writeWithout = [](hud2state::StateDoc& d, const std::vector<std::string>& m)
        {
            hud2state::Writer w;
            w.missing = &m;
            w.Open(nullptr, '{');
            hud2state::Fields(w, d);
            w.Close('}', true);
            return w.out + "\n";
        };
        // at their defaults none is written; filled, each is
        hud2state::Json jd, ja;
        CHECK(Parse(tDef, jd) && Parse(tA, ja));
        const auto has = [](const hud2state::Json& root, const std::string& path)
        {
            const hud2state::Json* j = &root;
            for (size_t at = 0; j && at <= path.size();)
            {
                const size_t dot = std::min(path.find('.', at), path.size());
                const std::string k = path.substr(at, dot - at);
                const hud2state::Json* next = nullptr;
                for (const auto& m : j->members)
                    if (m.first == k)
                        next = &m.second;
                j = next, at = dot + 1;
            }
            return j != nullptr;
        };
        for (const std::string& p : gone)
        {
            const bool req = p == "frame_in.reticle" || p == "frame_in.threat";
            CHECK(has(jd, p) == req && has(ja, p));
            if (has(jd, p) != req || !has(ja, p))
                fprintf(stderr, "hud2_state: U-D's %s: written at its default %d, filled %d\n", p.c_str(), has(jd, p), has(ja, p));
        }
        const std::string old = writeWithout(*a, gone);
        for (const std::string& p : gone)
        {
            hud2state::Json jo;
            CHECK(Parse(old, jo) && !has(jo, p));
        }
        auto c = std::make_unique<hud2state::StateDoc>();
        std::string why;
        CHECK(!hud2state::Read(old, *c, &why) && why == "frame_in.reticle: missing");
        std::vector<std::string> missing;
        CHECK(hud2state::Read(old, *c, &why, nullptr, &missing));
        CHECK(missing.size() == 2 && missing[0] == "frame_in.reticle" && missing[1] == "frame_in.threat");
        CHECK(writeWithout(*c, missing) == old);
        CHECK(c->in.parts.opt.hudArch == 0 && !c->draw.leadsRead && c->draw.leads.empty() && !c->st.arch.geoSet &&
              c->render.st.banner.text.empty() && c->render.lookPrint.empty());
        CHECK(c->draw.formOn == a->draw.formOn && c->st.m.tName == a->st.m.tName); // (the members beside them from the text)
        // set, each comes back (and the read arch's geometry is owed its solve: reticleview::Owed)
        c->in.parts.opt.hudArch = 1, c->draw.parts.opt.hudArch = 1;
        c->in.reticle.flying = true, c->in.reticle.batteries = 3, c->in.reticle.nUses = 1, c->in.reticle.uses[0].to = 0.75f;
        threatmodel::Threat t;
        t.id = 501, t.closingOk = true, t.closing = 12.5f, t.arrived = true;
        c->in.threat.flying = true, c->in.threat.threats.push_back(t);
        hud2::LeadIn l;
        l.id = 77, l.target = true, l.cls = 1, l.world[2] = -4.5f, l.sx = 812.25f, l.sy = -3, l.half = 18;
        c->draw.leadsRead = true, c->draw.leads.push_back(l), c->draw.leadsRuleW = 1440, c->draw.aimSnapped = true, c->draw.aimBand = 2;
        c->st.arch.flying = true, c->st.arch.last = 1234.5678901234567, c->st.arch.chargeAt = -1e9, c->st.arch.burstS[3].seed = 9;
        c->st.arch.wordLabel = L"BOOST", c->st.arch.movePrefer = 0, c->st.arch.geoMove = 36;
        c->st.arch.geoSet = true, c->st.arch.geo.ok = true, c->st.arch.geo.W = 1280, c->st.arch.geo.H = 800, c->st.arch.geo.fit = 0.726514f;
        c->render.st.banner.text = L"Go to Manhattan", c->render.st.banner.t0 = 99.25, c->render.lookPrint = "0123456789abcdef";
        const std::string tC = hud2state::Write(*c);
        auto e = std::make_unique<hud2state::StateDoc>();
        CHECK(hud2state::Read(tC, *e, &why) && hud2state::Write(*e) == tC);
        CHECK(e->in.parts.opt.hudArch == 1 && e->draw.parts.opt.hudArch == 1 && e->in.reticle.batteries == 3 &&
              e->in.reticle.uses[0].to == 0.75f && e->in.threat.threats.size() == 1 && e->in.threat.threats[0].closing == 12.5f);
        CHECK(e->draw.leads.size() == 1 && e->draw.leads[0].sx == 812.25f && e->draw.leads[0].target && e->draw.aimBand == 2);
        CHECK(e->st.arch.last == c->st.arch.last && e->st.arch.chargeAt == -1e9 && e->st.arch.burstS[3].seed == 9 &&
              e->st.arch.wordLabel == L"BOOST" && e->st.arch.geoMove == 36 && e->st.arch.geo.W == 1280 &&
              e->st.arch.geo.fit == 0.726514f && !e->st.arch.geo.ok && reticleview::Owed(e->st.arch) && !reticleview::Owed(c->st.arch));
        CHECK(e->render.st.banner.text == L"Go to Manhattan" && e->render.st.banner.t0 == 99.25 && e->render.lookPrint == c->render.lookPrint);
        CHECK(e->st.banner.text.empty() && e->render.st.arch.last == -1); // (Step's state and Render's apart)
        // a struct at rest is left out whatever its kind: a banner stepped back to a fresh one writes nothing
        e->render.st.banner = hud2banner::State();
        CHECK(Count(hud2state::Write(*e), "\"banner\": ") == 0);
        // out of place: refused as any member
        CHECK(refused(Replaced(tA, "\"form_on\": ", "\"aim_band\": 3,\n\"form_on\": "), "aim_band out of place", "expected here"));
    }
    // a record older than a member added since (bench U0, audit 276_; 0.4.8's t_arch): read as partial only when the
    // caller asks (Read's `missing`), the member at its default and named once; the bench's writer given the list leaves
    // it out again, as the record's own writer did; everything else is still refused under the same request
    {
        const auto tolerant = [&](const std::string& text, hud2state::StateDoc& c, std::vector<std::string>& missing, std::string& why)
        { return hud2state::Read(text, c, &why, nullptr, &missing); };
        auto c = std::make_unique<hud2state::StateDoc>();
        std::vector<std::string> missing;
        std::string why;
        const std::string old = Without(tA, "view_zoom"); // (Step's copy: frame_state)
        CHECK(tolerant(old, *c, missing, why) && missing.size() == 1 && missing[0] == "frame_state.view_zoom");
        if (!why.empty())
            fprintf(stderr, "hud2_state: a partial record: %s\n", why.c_str());
        CHECK(c->st.viewZoom == def->st.viewZoom && c->render.st.viewZoom == a->render.st.viewZoom);
        c->st.viewZoom = a->st.viewZoom;
        CHECK(hud2state::Write(*c) == tA); // (every other member from the text)
        c->st.viewZoom = def->st.viewZoom;
        hud2state::Writer w;
        w.missing = &missing;
        w.Open(nullptr, '{');
        hud2state::Fields(w, *c);
        w.Close('}', true);
        std::string clean = tA; // (the member's whole line out, its indent with it)
        const size_t p = clean.find("\"view_zoom\": "), from = clean.rfind('\n', p) + 1;
        clean.erase(from, clean.find('\n', p) + 1 - from);
        CHECK(w.out + "\n" == clean);
        // the strict reader still refuses it (line 321 above); the tolerant one refuses what is not an addition
        const auto refusedTolerant = [&](const std::string& text, const char* what, const char* reason)
        {
            auto d = std::make_unique<hud2state::StateDoc>();
            std::vector<std::string> m;
            std::string r;
            const bool ok = !text.empty() && !tolerant(text, *d, m, r) && r.find(reason) != std::string::npos;
            if (!ok)
                fprintf(stderr, "hud2_state: %s: not refused by the tolerant reader as expected (%s)\n", what, r.c_str());
            return ok;
        };
        CHECK(refusedTolerant(Replaced(tA, "\"menu_over\": ", "\"visible\": true,\n\"menu_over\": "), "a member twice", "menu_over: expected"));
        CHECK(refusedTolerant(Replaced(tA, "\"view_zoom\": ", "\"zoom_view\": 1,\n\"view_zoom\": "), "an unknown member", "zoom_view"));
        CHECK(refusedTolerant(Replaced(tA, "\"view_zoom\": ", "\"view_zoom\": \"x\",\n\"sim_was\": "), "a wrong kind", "view_zoom: not a number"));
        CHECK(refusedTolerant(Replaced(tA, "\"rad_art\": [", "\"rad_art\": [1,"), "an array longer", "an array of 3 for 2"));
        CHECK(refusedTolerant(Replaced(tA, "\"compat_cell\": ", "\"was\": 1,\n\"compat_cell\": "), "an unknown member before a known", "was"));
        // a whole record read tolerantly lacks nothing
        std::vector<std::string> none;
        CHECK(tolerant(tA, *c, none, why) && none.empty() && hud2state::Write(*c) == tA);
    }
    // the retired members (740aa4d9: base_pages, ui_style, skin_native of "rows") are read past where a state recorded
    // before then has them, and nowhere else; a member the list does not name is still refused there
    {
        // ("nn_pause" and "hud_glow" stand only in "rows", hud_glow its last member since 3cb7b3dad: one before, one between, one after)
        CHECK(Count(tA, "\"nn_pause\": ") == 2 && Count(tA, "\"hud_glow\": ") == 2);
        std::string old = Replaced(tA, "\"nn_pause\": ", "\"base_pages\": 1,\n\"nn_pause\": ");
        old = Replaced(old, "\"hud_glow\": ", "\"ui_style\": 1,\n\"hud_glow\": ");
        old.insert(old.find('\n', old.find("\"hud_glow\": ")), ",\n\"skin_native\": \"\"");
        auto c = std::make_unique<hud2state::StateDoc>();
        std::string why;
        CHECK(old != tA && hud2state::Read(old, *c, &why) && hud2state::Write(*c) == tA);
        if (!why.empty())
            fprintf(stderr, "hud2_state: the retired members: %s\n", why.c_str());
        // listed where they stood, and written back there by a writer given them (the bench's fingerprint check)
        std::vector<hud2state::RetiredMember> list;
        CHECK(hud2state::Read(old, *c, nullptr, &list) && list.size() == 3);
        CHECK(list.size() == 3 && list[0].before == "nn_pause" && list[1].before == "hud_glow" && list[2].before.empty());
        CHECK(list.size() == 3 && list[0].path == list[2].path && list[0].path.size() > 5 &&
              list[0].path.compare(list[0].path.size() - 5, 5, ".rows") == 0 && list[2].text == "\"\"");
        hud2state::Writer w;
        w.retired = &list;
        w.Open(nullptr, '{');
        hud2state::Fields(w, *c);
        w.Close('}', true);
        const size_t pb = w.out.find("\"base_pages\": 1,"), pn = w.out.find("\"nn_pause\": "), pu = w.out.find("\"ui_style\": 1,");
        const size_t pm = w.out.find("\"hud_glow\": "), ps = w.out.find("\"skin_native\": \"\"\n");
        CHECK(pb != std::string::npos && pb < pn && pn < pu && pu < pm && pm < ps && ps != std::string::npos);
        CHECK(Count(w.out, "\"base_pages\": ") == 1 && Count(w.out, "\"skin_native\": ") == 1);
        std::vector<hud2state::RetiredMember> again;
        CHECK(hud2state::Read(w.out + "\n", *c, nullptr, &again) && again.size() == 3 && hud2state::Write(*c) == tA);
        CHECK(refused(Replaced(tA, "\"nn_pause\": ", "\"base_pages\": {},\n\"nn_pause\": "), "a retired member as an object", "not a value"));
        CHECK(refused(Replaced(tA, "\"nn_pause\": ", "\"base_page\": 1,\n\"nn_pause\": "), "an unknown member in rows", "base_page"));
        CHECK(refused(Replaced(tA, "\"view_zoom\": ", "\"base_pages\": 1,\n\"view_zoom\": "), "a retired name elsewhere", "base_pages"));
        // the cargo demand's two answers, out of the frame since 19 Dec 2026
        const std::string asked = Replaced(tA, "\"letterbox\": ", "\"accept\": \"\",\n\"cancel\": \"\",\n\"letterbox\": ");
        CHECK(asked != tA && hud2state::Read(asked, *c, &why) && hud2state::Write(*c) == tA);
    }

    // a frame the game recorded (`hud2 bench record`, tests\game\bench_record.ps1; B4b): read back and written again, the same
    // bytes; what makes it a recorded frame (both halves, the tape, the list's fingerprints) is there
    if (NeedPrivateFixture(g_test.fixtures + "\\..\\bench", "the recorded frames' round trip"))
    {
        const std::string dir = g_test.fixtures + "\\..\\bench";
        int files = 0;
        WIN32_FIND_DATAA fd;
        const HANDLE h = FindFirstFileA((dir + "\\*.flstate.json").c_str(), &fd);
        for (BOOL more = h != INVALID_HANDLE_VALUE; more; more = FindNextFileA(h, &fd))
        {
            ++files;
            std::string text;
            if (FILE* f = fopen((dir + "\\" + fd.cFileName).c_str(), "rb"))
            {
                char buf[65536];
                for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
                    text.append(buf, n);
                fclose(f);
            }
            auto r = std::make_unique<hud2state::StateDoc>();
            std::string why;
            // (a record made before U-D lacks the frame's facts, frame_in.reticle / frame_in.threat, one made since not; but for what is
            // younger than both, OlderThanRecords, nothing else: read as partial, written back with that list it is its own text)
            std::vector<std::string> missing;
            const bool read = hud2state::Read(text, *r, &why, nullptr, &missing);
            if (!read)
                fprintf(stderr, "hud2_state: %s: %s\n", fd.cFileName, why.c_str());
            const std::vector<std::string> lacks = OlderThanRecords(missing);
            for (const std::string& s : lacks)
                if (s != "frame_in.reticle" && s != "frame_in.threat")
                    fprintf(stderr, "hud2_state: %s lacks %s\n", fd.cFileName, s.c_str());
            CHECK(read && (lacks.empty() || (lacks.size() == 2 && lacks[0] == "frame_in.reticle" && lacks[1] == "frame_in.threat")));
            hud2state::Writer w;
            w.missing = &missing;
            w.Open(nullptr, '{');
            hud2state::Fields(w, *r);
            w.Close('}', true);
            std::string file;
            for (char ch : text)
                if (ch != '\r')
                    file += ch;
            CHECK(read && w.out + "\n" == file);
            // (kbm_cruise_arch: U-D's re-record, ud_run1 - whole, hud_arch 1 in both copies, the frame's facts read in flight)
            if (strstr(fd.cFileName, "_arch_"))
                CHECK(lacks.empty() && r->in.parts.opt.hudArch == 1 && r->draw.parts.opt.hudArch == 1 && r->in.reticle.flying &&
                      r->in.reticle.hull > 0 && r->in.threat.flying && r->draw.leadsRead && !r->st.arch.geoSet);
            else
                CHECK(lacks.size() == 2); // (kbm_cruise: made before U-D)
            CHECK(r->priv && !r->build.empty() && r->render.drawn && r->update.phase == hud2::Phase::Live);
            // (the layout's eases read tickMs64 in Step; the parts' pulses tickMs in Draw; both read typing)
            CHECK(!r->update.tape.tickMs64.empty() && !r->update.tape.typing.empty() && !r->render.tape.tickMs.empty());
            CHECK(r->render.st.L.H == static_cast<float>(r->render.sh) && r->render.drawPx > 0 && r->render.iconsReady);
            CHECK(r->list.over.size() == 6 && !r->list.sets.empty() && r->list.hash.size() == 16 && r->list.inputs.size() == 16);
        }
        if (h != INVALID_HANDLE_VALUE)
            FindClose(h);
        CHECK(files >= 1);
    }
}

// The screens' models that the page views draw (core\game\screens\model_fields.h, audit 296_ RF1): every list whole against
// its struct, and each model's sentinel round trip through the scene's writer and reader (every member moved from its
// default, written, read into a model that held other values, written again: the two texts equal).
namespace
{
template <class T> void ModelTrip(const char* name)
{
    auto def = std::make_unique<T>();
    auto a = std::make_unique<T>();
    Filler fa;
    Fields(fa, *a);
    CHECK(!fa.failed && fa.n > 0);
    const std::string tDef = hud2state::WriteAs(*def), tA = hud2state::WriteAs(*a);
    hud2state::Json jd, ja;
    CHECK(Parse(tDef, jd) && Parse(tA, ja));
    std::vector<std::string> same;
    SameLeaves(jd, ja, "", same);
    same.erase(std::remove(same.begin(), same.end(), std::string(".head.schema")), same.end()); // (a scene's schema is a constant)
    for (const std::string& s : same)
        fprintf(stderr, "page_models: %s: the filler left %s at its default\n", name, s.c_str());
    CHECK(same.empty());
    auto b = std::make_unique<T>();
    Filler fb;
    fb.n = 1000;
    Fields(fb, *b);
    std::string err;
    CHECK(hud2state::ReadAs(tA, *b, &err));
    if (!err.empty())
        fprintf(stderr, "page_models: %s: %s\n", name, err.c_str());
    CHECK(hud2state::WriteAs(*b) == tA);
}
} // namespace

#define FLV_MODEL_PRINT(T) printf("FLV_FIELDS_PIN(%s, %u, %u);\n", #T, static_cast<unsigned>(sizeof(T)), static_cast<unsigned>(fields::MemberCount<T>()));
#define FLV_MODEL_CHECK(T)                                                                                                     \
    {                                                                                                                          \
        auto x = std::make_unique<T>();                                                                                        \
        c.Check(*x);                                                                                                           \
    }

void Test_page_models()
{
    const char* pins = getenv("FLVIBED_STATE_PINS");
    // the pages' scenes' own structs (modules\hud\src\pages\page_scene.h)
#define FLV_SCENE_TYPES(X)                                                                                                     \
    X(page::Holes) X(page::ViewIn::LaneShare) X(page::ViewIn::Sent) X(page::ViewIn) X(page::PageState) X(page::Hit)            \
    X(pagescene::Item) X(pagescene::Hole) X(pagescene::Kit) X(pagescene::Out) X(pagescene::Head)
    // the nav map's furniture as a scene (modules\hud\src\navmap_record.h)
#define FLV_NAV_TYPES(X) X(navlayout::Rect) X(navscene::ChipRec) X(navscene::RouteRow) X(navscene::SceneState) X(navscene::Record) X(nnstrip::StripScene)
    if (pins && *pins == '1')
    {
        FLV_MODEL_TYPES(FLV_MODEL_PRINT)
        FLV_SCENE_TYPES(FLV_MODEL_PRINT)
        FLV_NAV_TYPES(FLV_MODEL_PRINT)
    }
    Coverage c;
    FLV_MODEL_TYPES(FLV_MODEL_CHECK)
    FLV_SCENE_TYPES(FLV_MODEL_CHECK)
    FLV_NAV_TYPES(FLV_MODEL_CHECK)
    for (const std::string& p : c.problems)
        fprintf(stderr, "page_models: %s\n", p.c_str());
    CHECK(c.problems.empty());
    CHECK(c.checked.size() == 33 + 11 + 6 + 2); // FLV_MODEL_TYPES' structs (the question boxes' three went with their pages, 8358327e9, the bar's offer's too), FLV_SCENE_TYPES', FLV_NAV_TYPES' (+ the marquee entry and its clock)
    CHECK(c.nonAggregates == 0);
    ModelTrip<pagescene::Scene<inventoryscreen::Model>>("scene");
    ModelTrip<boardscreen::Model>("board");
    ModelTrip<infobody::Model>("info");
    ModelTrip<mlogscreen::Model>("log");
    ModelTrip<mlogscreen::DeathModel>("death");
    ModelTrip<inventoryscreen::Model>("inventory");
    ModelTrip<marketscreen::Model>("market");
    ModelTrip<pricesscreen::Model>("prices");
    ModelTrip<repairscreen::Model>("repair");
    ModelTrip<shiptradescreen::Model>("shiptrade");
    ModelTrip<statusscreen::Model>("status");
    ModelTrip<navscene::Record>("navmap");
    ModelTrip<nnstrip::StripScene>("nnstrip");
}
