// The sequence rules of the design bench (tools\bench\sequence.h; audit 321_ section 4, unit B4): each rule bites on a
// planted fault (a canary) and stays quiet on the motion HUD 2 draws by design (an ease, a fade, a faint pulse's tail).
#include "test.h"

#include "../../tools/bench/sequence.h"

namespace
{
using benchseq::Frame;
using benchseq::Item;

Item Box(const char* tag, float x0, float y0, float w, float h, float alpha = 1, char kind = 'P', const char* text = "")
{
    Item it;
    it.kind = kind, it.tag = tag, it.x0 = x0, it.y0 = y0, it.x1 = x0 + w, it.y1 = y0 + h, it.alpha = alpha, it.text = text;
    return it;
}
// n frames at 60 a second, each with a still panel and what `add` puts in
template <class F> std::vector<Frame> Frames(int n, F add)
{
    std::vector<Frame> v(static_cast<size_t>(n));
    for (int k = 0; k < n; ++k)
    {
        v[k].t = k / 60.0;
        v[k].items.push_back(Box("ship", 20, 600, 300, 150));
        add(k, v[k]);
    }
    benchseq::Link(v);
    return v;
}
int Count(const std::vector<benchseq::Finding>& f, const char* rule)
{
    int n = 0;
    for (const auto& x : f)
        n += x.rule == rule ? 1 : 0;
    return n;
}
std::vector<benchseq::Finding> Run(const std::vector<Frame>& v, const char* rule)
{
    std::vector<benchseq::Finding> out;
    std::vector<benchseq::Told> told;
    benchseq::Check(v, 800, benchseq::Rules(), {rule}, out, told);
    return out;
}
// T5's numbers; a finding of it is a fault of the check (-1 of no part)
std::vector<benchseq::Told> Flashes(const std::vector<Frame>& v)
{
    std::vector<benchseq::Finding> out;
    std::vector<benchseq::Told> told;
    benchseq::Check(v, 800, benchseq::Rules(), {"T5"}, out, told);
    if (!out.empty())
        told = {{"a finding", -1, 0, 0}};
    return told;
}
} // namespace

void Test_bench_sequence()
{
    // ---- quiet: a still frame, an ease, a fade in, a faint pulse that comes and goes
    {
        auto v = Frames(300, [](int k, Frame& f) {
            const float x = 400 + 300 * (1 - std::exp(-k / 20.0f)); // an ease to 700 (at most 15 px a frame)
            f.items.push_back(Box("card", x, 100, 200, 80));
            f.items.push_back(Box("alert", 500, 300, 200, 60, std::min(1.0f, k / 30.0f))); // a fade in over half a second
            if (k % 40 < 2)
                f.items.push_back(Box("ring.shield", 600, 500, 40, 40, 0.05f, 'A')); // a faint pulse's tail, two frames
        });
        CHECK(Run(v, "T1").empty());
        CHECK(Run(v, "T3").empty());
        CHECK(Run(v, "T4").empty());
        CHECK(Flashes(v).empty());
    }
    // ---- T1 canary: a panel shown for one frame, and one for two (each fully opaque); three frames are not judged
    {
        auto v = Frames(60, [](int k, Frame& f) {
            if (k == 10)
                f.items.push_back(Box("tooltip", 100, 100, 300, 40, 1, 'T', "Launch into Space"));
            if (k == 20 || k == 21)
                f.items.push_back(Box("card", 500, 100, 200, 80));
            if (k >= 30 && k <= 32)
                f.items.push_back(Box("nav", 800, 100, 200, 80));
        });
        const auto f = Run(v, "T1");
        CHECK(Count(f, "T1") == 2);
        bool tooltip = false, card = false;
        for (const auto& x : f)
            tooltip = tooltip || (x.from == 10 && x.to == 10 && x.what.find("Launch into Space") != std::string::npos),
            card = card || (x.from == 20 && x.to == 21);
        CHECK(tooltip && card);
    }
    // ---- T3 canary: a prompt hops 200 px and stays; the same hop with an event that frame is no fault; a slide is none
    {
        auto v = Frames(120, [](int k, Frame& f) {
            f.items.push_back(Box("context", k < 50 ? 300.0f : 500.0f, 700, 120, 40, 1, 'T', "TURRET"));
            f.items.push_back(Box("target.form", 900, 100 + k * 25.0f, 100, 20, 1, 'S')); // slides 25 px every frame
        });
        auto f = Run(v, "T3");
        CHECK(Count(f, "T3") == 1 && f[0].from == 49 && f[0].to == 50);
        v[50].events.push_back("a prompt came");
        CHECK(Run(v, "T3").empty());
        v[50].events.clear(), v[50].inputs.push_back("the subtitles' panel moved");
        CHECK(Run(v, "T3").empty());
    }
    // ---- T4 canary: after the event a prompt flips between two rows every frame (audit 263_'s loop): never settles, two
    // layouts; the same flip that stops within the settle window settles
    {
        auto flip = [](int stopAt) {
            return Frames(400, [stopAt](int k, Frame& f) {
                const bool up = k > 30 && k < stopAt && k % 2;
                f.items.push_back(Box("context", 1300, up ? 848.0f : 1082.0f, 90, 32, 1, 'T', "TURRET"));
                if (k == 30)
                    f.events.push_back("the subtitles' panel shows");
            });
        };
        auto v = flip(400);
        auto f = Run(v, "T4");
        CHECK(Count(f, "T4") == 1 && f[0].what.find("2 distinct layouts") != std::string::npos);
        // the panel's own moves (inputs) do not cut the stretch
        for (int k = 31; k < 400; ++k)
            v[k].inputs.push_back("the subtitles' panel moved");
        CHECK(Count(Run(v, "T4"), "T4") == 1);
        CHECK(Run(flip(120), "T4").empty());
        // an animation after the window that ends and stays still (the targeting display's late slide) settles
        auto late = Frames(400, [](int k, Frame& f) {
            f.items.push_back(Box("target.form", 900, k < 200 ? 100.0f : k < 206 ? 100.0f + (k - 199) * 10.0f : 160.0f, 100, 20, 1, 'S'));
        });
        CHECK(Run(late, "T4").empty());
        // an item tied to the scene (the target's mark) moves with the world: never judged
        auto w = Frames(400, [](int k, Frame& f) { f.items.push_back(Box("target.mark", 600 + 100 * std::sin(k * 0.1f), 400, 30, 30, 1, 'S')); });
        CHECK(Run(w, "T4").empty() && Run(w, "T3").empty());
        // the ring's marks at a world bearing (the last hit's side: the engine's drainhit clip, bench E3) hop from side to side as
        // hits come from elsewhere: tied to the scene too; the ring's own meters are not
        auto hop = [](const char* tag) {
            return Frames(400, [tag](int k, Frame& f) { f.items.push_back(Box(tag, (k / 30) % 2 ? 737.0f : 524.0f, 384, 40, 8, 1, 'S')); });
        };
        CHECK(Run(hop("ring.hit"), "T3").empty() && Run(hop("ring.hit"), "T4").empty());
        CHECK(Run(hop("ring.tail"), "T3").empty() && Run(hop("ring.missiles"), "T3").empty());
        CHECK(Count(Run(hop("ring.shield"), "T3"), "T3") > 0);
        // a readout counting (the target card's distance, right-aligned: its left edge follows the digits' width) stays in its
        // place; the same readout drifting down a pixel a frame does not
        auto count = [](float drift) {
            return Frames(400, [drift](int k, Frame& f) {
                const std::string d = std::to_string(1000 - k * 3) + " m";
                const float w = 9.0f * static_cast<float>(d.size());
                f.items.push_back(Box("target.card", 600 - w, 300 + drift * k, w, 18, 1, 'T', d.c_str()));
            });
        };
        CHECK(Run(count(0), "T4").empty());
        CHECK(Count(Run(count(1), "T4"), "T4") == 1);
    }
    // ---- T5 tells how fast each part flashes and finds nothing, whatever the number (no limit: OW 2357): a card on 6 frames and
    // off 6 flashes 5 times a second, on 2 and off 2 15 times, whatever its size; two parts each their own number, the fastest first
    {
        auto blink = [](std::vector<std::pair<const char*, int>> of) {
            return Frames(180, [=](int k, Frame& f) {
                float y = 100;
                for (const auto& [tag, half] : of)
                    if (y += 60; (k / half) % 2 == 0)
                        f.items.push_back(Box(tag, 300, y, 40, 20));
            });
        };
        const auto five = Flashes(blink({{"alert", 6}}));
        CHECK(five.size() == 1 && five[0].part == "alert" && five[0].most == 5);
        const auto two = Flashes(blink({{"alert", 10}, {"arch_rim", 2}}));
        CHECK(two.size() == 2 && two[0].part == "arch_rim" && two[0].most == 15 && two[1].part == "alert" && two[1].most == 3);
    }
    // ---- Link: two plates of one part keep their tracks however their drawing order changes; a fainter copy takes none
    {
        std::vector<Frame> v(2);
        v[0].items = {Box("loadout", 100, 100, 50, 50), Box("loadout", 400, 100, 50, 50)};
        v[1].items = {Box("loadout", 401, 100, 50, 50), Box("loadout", 100, 100, 50, 50), Box("loadout", 100, 300, 50, 50, 0.01f)};
        benchseq::Link(v);
        CHECK(v[1].items[1].key == v[0].items[0].key && v[1].items[0].key == v[0].items[1].key);
        CHECK(v[1].items[2].key.find('~') != std::string::npos);
        // a label's words are part of what it is: TURRET never takes REVERSE's track
        std::vector<Frame> p(2);
        p[0].items = {Box("context", 100, 700, 90, 30, 1, 'T', "REVERSE")};
        p[1].items = {Box("context", 100, 700, 90, 30, 1, 'T', "TURRET")};
        benchseq::Link(p);
        CHECK(p[0].items[0].key != p[1].items[0].key);
    }
}
