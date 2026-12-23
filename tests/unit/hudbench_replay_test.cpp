// The design bench's replay (tools\bench\replay.*, audit 71b B5a) over the recorded frame tests\unit\bench holds: Step and
// Draw run with no game from the record's inputs and states, every host call answered from the record's tape in call
// order; a tape one answer short, or one answer long, fails the replay loudly, whichever half and kind. Synthetic source
// (block glyphs, disc icons): the list's look is level 1's business (`flbench replay` against the game's lists, with the
// game's font: tests\game\bench_level1.ps1); this test holds the mechanics.
#include "test.h"

#include "../../tools/bench/agree.h"
#include "../../tools/bench/fldl_write.h"
#include "../../tools/bench/replay.h"

#include <algorithm>
#include <cstring>
#include <float.h>
#include <map>

namespace
{
bool Contains(const std::string& s, const char* what) { return s.find(what) != std::string::npos; }
} // namespace
static void TestAgree(); // (the end of this file: `flbench agree`)
std::vector<std::string> OlderThanRecords(std::vector<std::string> missing); // (hud2_state_test.cpp)

void Test_hudbench_replay()
{
    // the marquees' clocks moved to the bench's pass count (audit 326_ "PROOFS 4"): the latest lands on `passesNow`, the
    // distances stay the game's (so the kit's 30-pass reset rule reads them alike), a clock never drawn stays 0, an empty
    // table stays empty
    {
        hud2kit::Marquees t;
        t.clocks[1] = {2.5, 51234u};
        t.clocks[2] = {1.0, 51200u}; // 34 passes before the latest: the game starts it over, so must the bench
        t.clocks[3] = {0.5, 0u};
        benchreplay::RebaseMarquees(t, 40u);
        CHECK(t.clocks[1].seen == 40u && t.clocks[1].t0 == 2.5);
        CHECK(t.clocks[2].seen == 6u);
        CHECK(41u - t.clocks[2].seen > 30u && 41u - t.clocks[1].seen <= 30u); // (MarqueeClockOf's rule at the next pass)
        CHECK(t.clocks[3].seen == 0u);
        hud2kit::Marquees none;
        benchreplay::RebaseMarquees(none, 40u);
        CHECK(none.clocks.empty());
    }
#if defined(_M_IX86)
    // the game's x87 precision for one scope (Direct3D's CreateDevice without FPU_PRESERVE: 24 bits), the caller's after
    {
        unsigned before = 0, inside = 0, after = 0;
        _controlfp_s(&before, 0, 0);
        {
            const benchreplay::GamePrecision fpu;
            CHECK(fpu.on);
            _controlfp_s(&inside, 0, 0);
            CHECK((inside & _MCW_PC) == _PC_24);
        }
        _controlfp_s(&after, 0, 0);
        CHECK((after & _MCW_PC) == (before & _MCW_PC));
    }
#endif
    std::string why, text;
    CHECK(kitlist::Open(kitlist::Source::Synthetic, L"", why) == 0);
    // the look pictures (core\ui\hud2_kit_fldl.h PictureTexture): one box over the picture named by its key, its print the
    // size and pixels; a list that draws with one carries it in `pictures` and level 1 holds the bench's to the game's (one
    // texel changed: a difference); a triangle past the picture fails the list; a list with none writes no table (every
    // list before it reads as it did); the arch's looks print (a record's render.look_print) held to the bench's resolve
    {
        reticlelook::Tile tile;
        tile.key = "ringtex|fx\\ring.txm", tile.w = 4, tile.h = 2, tile.argb.assign(8, 0x80FFFFFFu);
        const std::string print = reticlelook::TilePrint(tile);
        {
            std::string bytes(8, '\0');
            const int32_t wh[2] = {4, 2};
            memcpy(&bytes[0], wh, 8);
            bytes.append(reinterpret_cast<const char*>(tile.argb.data()), tile.argb.size() * 4);
            char hex[24];
            snprintf(hex, sizeof hex, "%016llx", render::Fnv(bytes.data(), bytes.size()));
            CHECK(print == hex); // (the project's FNV-1a 64, its own basis)
        }
        fldl::Texture pic;
        fldl::PictureTexture(tile.key, tile.w, tile.h, print, pic);
        CHECK(pic.picture && !pic.font && pic.set == "pic:ringtex|fx\\ring.txm" && pic.print == print && pic.boxes.size() == 1 &&
              pic.boxes[0].name == pic.set && pic.boxes[0].x == 0 && pic.boxes[0].y == 0 && pic.boxes[0].w == 4 && pic.boxes[0].h == 2);
        fldl::Pass over;
        over.sw = 640, over.sh = 480;
        auto vtx = [&](fldl::Pass& p, float x, float y, float u, float v) { p.v[hud2kit::LIconBig].push_back({x, y, 0, 1, 0xFFFFFFFFu, u, v}); };
        vtx(over, 10, 10, 0, 0), vtx(over, 42, 10, 1, 0), vtx(over, 42, 26, 1, 1);
        vtx(over, 10, 10, 0, 0), vtx(over, 42, 26, 1, 1), vtx(over, 10, 26, 0, 1);
        over.tex[hud2kit::LIconBig] = &pic;
        fldl::Meta meta;
        std::string game, bench, err;
        CHECK(fldl::ListJson(meta, nullptr, over, {}, game, err));
        CHECK(Contains(game, "\"pictures\": [") && Contains(game, ("\"print\": \"" + print + "\"").c_str()) &&
              Contains(game, "\"pic:ringtex|fx\\\\ring.txm\""));
        tile.argb[3] = 0x81FFFFFFu;
        const std::string print2 = reticlelook::TilePrint(tile);
        CHECK(print2 != print);
        fldl::Texture pic2;
        fldl::PictureTexture(tile.key, tile.w, tile.h, print2, pic2);
        fldl::Pass over2 = over;
        over2.tex[hud2kit::LIconBig] = &pic2;
        CHECK(fldl::ListJson(meta, nullptr, over2, {}, bench, err));
        benchreplay::ListRead g, b;
        CHECK(benchreplay::ReadList(game, g, err) && benchreplay::ReadList(bench, b, err));
        CHECK(g.pictures.size() == 1 && g.pictures[0].first == pic.set && g.pictures[0].second == "4x2 " + print);
        CHECK(g.over.layers[hud2kit::LIconBig].tex.size() == 6 && g.over.layers[hud2kit::LIconBig].tex[0] == pic.set &&
              g.over.layers[hud2kit::LIconBig].u[1] == 1.0f && g.over.layers[hud2kit::LIconBig].v[2] == 1.0f);
        benchreplay::Verdict same, diff;
        benchreplay::ComparePrints(g, g, "", "", "", same);
        CHECK(same.differences == 0 && same.fontDifferences == 0 && same.lines.empty());
        benchreplay::ComparePrints(g, b, "", "", "", diff);
        CHECK(diff.differences == 1 && diff.fontDifferences == 0 && diff.lines.size() == 1 && Contains(diff.lines[0], "picture pic:ringtex"));
        fldl::Pass wrap = over;
        wrap.v[hud2kit::LIconBig][1].u = 2; // (a repeat drawn by wrapping: refused, a repeat is a quad of its own)
        CHECK(!fldl::ListJson(meta, nullptr, wrap, {}, bench, err) && Contains(err, "reaches past its box"));
        fldl::Pass none;
        none.sw = 640, none.sh = 480;
        CHECK(fldl::ListJson(meta, nullptr, none, {}, bench, err) && !Contains(bench, "\"pictures\"") &&
              Contains(bench, "\"sets\": [],\n\"textures\": ["));
        benchreplay::Verdict l1, l2, l3;
        benchreplay::ComparePrints(g, g, "0123456789abcdef", "0123456789abcdef", "", l1);
        CHECK(l1.differences == 0 && l1.notes.size() == 1);
        benchreplay::ComparePrints(g, g, "0123456789abcdef", "fedcba9876543210", "", l2);
        CHECK(l2.differences == 1);
        std::string lwhy;
        CHECK(kitlist::LookFor(reticlelook::Key(), lwhy) == nullptr && Contains(lwhy, "synthetic"));
        benchreplay::ComparePrints(g, g, "0123456789abcdef", "", lwhy, l3); // (the bench resolved none: never a pass)
        CHECK(l3.differences == 1 && Contains(l3.lines[0], "synthetic"));
        // a look's print: its pictures' pixels count, where the engine's fx throttle was read from does not
        reticlelook::Look la;
        la.maxFxThrottle = 0.9f, la.maxFxFrom = "the running game";
        la.tiles.push_back(tile);
        reticlelook::Look lc = la;
        lc.maxFxFrom = "EXE\\common.dll";
        CHECK(reticlelook::Print(la).size() == 16 && reticlelook::Print(la) == reticlelook::Print(lc) &&
              reticlelook::Text(la) != reticlelook::Text(lc));
        lc.tiles[0].argb[0] ^= 1u;
        CHECK(reticlelook::Print(la) != reticlelook::Print(lc));
    }
    const std::string path = g_test.fixtures + "\\..\\bench\\kbm_cruise_1280x800_f0.flstate.json";
    if (!NeedPrivateFixture(path, "the replay of a recorded frame"))
        return;
    if (FILE* f = fopen(path.c_str(), "rb"))
    {
        char buf[65536];
        for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
            text.append(buf, n);
        fclose(f);
    }
    auto doc = std::make_unique<hud2state::StateDoc>();
    // a record made before U-D (the recorded-state contract): the strict reader refuses it for the first of the facts it lacks
    std::string strict;
    CHECK(!hud2state::Read(text, *doc, &strict));
    std::vector<std::string> missing;
    CHECK(hud2state::Read(text, *doc, &why, nullptr, &missing));
    // (its name first; then "missing", or "expected here" where the record has a member since retired in its place)
    CHECK(!missing.empty() && strict.compare(0, missing[0].size() + 2, missing[0] + ": ") == 0);
    if (!why.empty())
        fprintf(stderr, "hudbench_replay: %s\n", why.c_str());
    {
        // ... and read as partial it lacks exactly the frame's two facts and what is younger than it (hud2_state_test.cpp
        // OlderThanRecords; U-D's other members and the D9 / D10 reads are optional, left out at their defaults); written again with that list it is its own text (line ends as the checkout gave them aside),
        // so the fingerprint of its draw_in and render (hud2_record.cpp WriteFrame, list.inputs) is still the one it names
        const std::vector<std::string> lacks = OlderThanRecords(missing);
        CHECK(lacks.size() == 2 && lacks[0] == "frame_in.reticle" && lacks[1] == "frame_in.threat");
        std::string file;
        for (char ch : text)
            if (ch != '\r')
                file += ch;
        while (!file.empty() && file.back() == '\n')
            file.pop_back();
        hud2state::Writer back;
        back.missing = &missing;
        back.Open(nullptr, '{');
        hud2state::Fields(back, *doc);
        back.Close('}', true);
        std::string again = back.out;
        while (!again.empty() && again.back() == '\n')
            again.pop_back();
        CHECK(again == file);
        CHECK(doc->draw.chatCaret == -1 && doc->draw.commCaption.empty() && !doc->render.st.m.tMark.angOk && !doc->render.st.m.wMarks[0].on);
        CHECK(!doc->in.reticle.flying && !doc->in.threat.flying && doc->in.parts.opt.hudArch == 0 && !doc->draw.leadsRead &&
              doc->draw.leads.empty() && !doc->st.arch.geoSet && doc->render.lookPrint.empty());
        // (the text is the file's byte for byte, so any fingerprint of its parts is too. This fixture's own list.inputs is not
        // the FNV of its draw_in and render as they read today - 92578ec3d7d803a2 named, 5fe90960392706c4 of the text, before
        // U-D as after it, the cause not known; replay.cpp Compare checks a fresh record's)
    }

    // the record as recorded: replayed, every answer used; Draw drew the K&M form (hotspots on) and its parts' mark
    auto run = std::make_unique<benchreplay::Run>();
    benchreplay::Replay(*doc, *run);
    CHECK(run->ok);
    if (!run->ok)
        fprintf(stderr, "hudbench_replay: %s\n", run->error.c_str());
    CHECK(run->hotOn == doc->render.hotOn && run->hot.size() == doc->render.hot.size());
    CHECK(!run->over.marks.empty() && std::string(run->over.marks[0].name) == "parts.end");
    CHECK(!run->over.v[hud2kit::LShape].empty());
    // Step left the state the game's Draw took (the layout's size; the transition)
    CHECK(run->stepped.L.W == doc->render.st.L.W && run->stepped.t == doc->render.st.t);

    // each kind one answer short, then one answer long, in each half: the replay fails and says which
    struct Plant
    {
        bool draw;
        int kind; // 0 tickMs, 1 tickMs64, 3 typing, 4 hovered
    };
    const Plant plants[] = {{false, 1}, {false, 3}, {true, 0}, {true, 3}, {true, 4}};
    for (const Plant& p : plants)
        for (int longer = 0; longer < 2; ++longer)
        {
            auto bad = std::make_unique<hud2state::StateDoc>(*doc);
            hud2state::Tape& t = p.draw ? bad->render.tape : bad->update.tape;
            bool had = false;
            auto edit = [&](auto& v)
            {
                had = !v.empty();
                if (!had)
                    return;
                if (longer)
                    v.push_back(v.back());
                else
                    v.pop_back();
            };
            if (p.kind == 0)
                edit(t.tickMs);
            else if (p.kind == 1)
                edit(t.tickMs64);
            else if (p.kind == 3)
                edit(t.typing);
            else
                edit(t.hovered);
            CHECK(had); // (the fixture's halves read each of these: hud2_state_test.cpp)
            benchreplay::Replay(*bad, *run);
            const char* half = p.draw ? "Draw's tape" : "Step's tape";
            CHECK(!run->ok && Contains(run->error, half) && Contains(run->error, longer ? "left over" : "ran out"));
            if (run->ok)
                fprintf(stderr, "hudbench_replay: a planted tape (%s, kind %d, %s) replayed without a failure\n", half, p.kind,
                        longer ? "long" : "short");
        }
    // a record whose Render drew nothing: refused, not replayed in part
    auto none = std::make_unique<hud2state::StateDoc>(*doc);
    none->render.drawn = false;
    benchreplay::Replay(*none, *run);
    CHECK(!run->ok && Contains(run->error, "no pass"));
    // the arch wanted (hud_arch 1 in Render's settings, flying) with no arch in the Draw state (st.arch.last -1): from the
    // build of U-D's '_arch' twins (made before the game drew the arch) a note, from any other build a difference
    CHECK(doc->render.sw == static_cast<int>(doc->render.st.L.W) && !(doc->render.st.arch.last >= 0));
    for (const char* build : {"b8161026", "4503067c", "b8161026+dirty"})
    {
        auto arch = std::make_unique<hud2state::StateDoc>(*doc);
        arch->build = build, arch->draw.parts.opt.hudArch = 1, arch->in.reticle.flying = true;
        benchreplay::Replay(*arch, *run);
        const bool before = std::string(build) == "b8161026";
        CHECK(run->archUnbuilt == before && run->archMissing == !before);
    }
    // the original again: the failures left nothing behind (the kit's marquee table and clock unbound each time)
    benchreplay::Replay(*doc, *run);
    CHECK(run->ok && !run->archUnbuilt && !run->archMissing);
    benchreplay::Unbind();

    // ---- a variant (B5a's rest)
    auto same = [](const kitlist::Pass& a, const kitlist::Pass& b)
    {
        for (int li = 0; li < hud2kit::LCount; ++li)
        {
            if (a.v[li].size() != b.v[li].size())
                return false;
            for (size_t i = 0; i < a.v[li].size(); ++i)
                if (memcmp(&a.v[li][i], &b.v[li][i], sizeof(hud2kit::Vertex)) != 0)
                    return false;
        }
        return a.sw == b.sw && a.sh == b.sh;
    };
    // (the variant draws from its own Step's state, which measured with this test's block glyphs; the replay draws from the
    // state the game's Draw took: with the game's font they are the same picture - `flbench replay --set` reports the
    // unchanged frame's level 1 and the difference -, here the variants are compared with each other)
    auto var = std::make_unique<benchreplay::Run>(), plain = std::make_unique<benchreplay::Run>();
    benchreplay::VariantOut vo;
    benchreplay::ReplayVariant(*doc, benchreplay::Overrides(), *plain, vo);
    CHECK(plain->ok && !vo.relayout && vo.lines.empty());
    // a setting set to the value it has: the same passes, bit for bit
    benchreplay::Overrides noop;
    CHECK(benchreplay::ParseSet("hud_scale=100", noop, why));
    benchreplay::ReplayVariant(*doc, noop, *var, vo);
    CHECK(var->ok && same(plain->over, var->over) && !vo.relayout);
    CHECK(vo.lines.size() == 2 && Contains(vo.lines[0], "opt.hud_scale 100 -> 100") && Contains(vo.lines[1], "rows.hud_scale"));
    // a real setting changes the picture
    benchreplay::Overrides big;
    CHECK(benchreplay::ParseSet("hud_scale=130", big, why));
    benchreplay::ReplayVariant(*doc, big, *var, vo);
    CHECK(var->ok && !same(plain->over, var->over));
    // unknown names and bad values fail before anything is drawn, saying why
    benchreplay::Overrides bad;
    CHECK(benchreplay::ParseSet("no_such_setting=1", bad, why));
    benchreplay::ReplayVariant(*doc, bad, *var, vo);
    CHECK(!var->ok && Contains(var->error, "no setting of that name"));
    benchreplay::Overrides badValue;
    CHECK(benchreplay::ParseSet("hud_scale=big", badValue, why) && !benchreplay::ParseSet("hud_scale", badValue, why));
    benchreplay::ReplayVariant(*doc, badValue, *var, vo);
    CHECK(!var->ok && Contains(var->error, "a whole number"));
    hud2::PartsIn parts;
    std::vector<std::string> lines;
    CHECK(benchreplay::ApplySet({{"hud_preset", "2"}}, 800, parts, lines, why) && parts.opt.hudPreset == 2 && parts.rows.hudPreset == 2);
    CHECK(benchreplay::ApplySet({{"hud_glow", "3"}}, 800, parts, lines, why) && !lines.empty() && Contains(lines.back(), "OUTSIDE"));
    parts.rows.hudGlow = hudrows::Values().hudGlow; // (a value the page does not offer is drawn, and said; hud_preset has no row there since ab30c44c5)
    CHECK(benchreplay::ApplySet({{"family", "playstation"}, {"rows.shield.on", "0"}}, 800, parts, lines, why) &&
          parts.family == glyphs::Family::PlayStation && !parts.rows.shield.on);
    CHECK(benchreplay::ApplySet({{"hud_size", "large"}}, 800, parts, lines, why) && parts.size.deck && parts.opt.textSize == 120);
    CHECK(!benchreplay::ApplySet({{"hud_size", "automatic"}}, 800, parts, lines, why));

    // a layout file: the preset's numbers by name; a name the tables lack, a repeat, a non-number fail
    std::vector<benchreplay::LayoutNum> nums;
    CHECK(benchreplay::ReadLayout("{\"_about\": \"a note\", \"standard.calm.context.y\": 0.85}", nums, why) && nums.size() == 1 &&
          nums[0].was == 0.915f && nums[0].value == 0.85f);
    CHECK(!benchreplay::ReadLayout("{\"standard.calm.nope.y\": 1}", nums, why) && Contains(why, "no number of that name"));
    CHECK(!benchreplay::ReadLayout("{\"standard.calm.context.y\": 1, \"standard.calm.context.y\": 2}", nums, why));
    CHECK(!benchreplay::ReadLayout("{\"standard.calm.context.y\": \"1\"}", nums, why));
    CHECK(!benchreplay::ReadLayout("{} x", nums, why));
    CHECK(Contains(benchreplay::LayoutNames(), "standard.calm.context.y = 0.915"));
    benchreplay::Overrides lay;
    CHECK(benchreplay::ReadLayout("{\"standard.calm.context.y\": 0.85}", lay.layout, why));
    benchreplay::ReplayVariant(*doc, lay, *var, vo);
    CHECK(var->ok && !same(plain->over, var->over));
    // the run's numbers end with the run: the replays after it draw the spec's again
    benchreplay::Replay(*doc, *run);
    CHECK(run->ok && run->stepped.L.W == doc->render.st.L.W);
    auto again = std::make_unique<benchreplay::Run>();
    benchreplay::ReplayVariant(*doc, noop, *again, vo);
    CHECK(again->ok && same(plain->over, again->over));

    // another size: the pass at that size, said so
    benchreplay::Overrides sized;
    sized.w = 2560, sized.h = 1600;
    benchreplay::ReplayVariant(*doc, sized, *var, vo);
    CHECK(var->ok && var->over.sw == 2560 && var->over.sh == 1600 && vo.relayout && var->stepped.L.W == 2560);
    CHECK(std::any_of(vo.notes.begin(), vo.notes.end(), [](const std::string& s) { return Contains(s, "another size"); }));

    // two lists compared as sets of vertices: the same list is the same picture; the variant's differs where it moved
    fldl::Meta meta;
    std::string la, lb, err;
    benchreplay::ReplayVariant(*doc, noop, *again, vo);
    CHECK(fldl::ListJson(meta, nullptr, again->over, {}, la, err));
    benchreplay::ReplayVariant(*doc, big, *var, vo);
    CHECK(fldl::ListJson(meta, nullptr, var->over, {}, lb, err));
    benchreplay::ListRead ra, rb;
    CHECK(benchreplay::ReadList(la, ra, err) && benchreplay::ReadList(lb, rb, err));
    std::vector<std::string> diff;
    size_t changed = 99;
    benchreplay::DiffLists(ra, ra, diff, changed);
    CHECK(changed == 0 && diff.empty());
    benchreplay::DiffLists(ra, rb, diff, changed);
    CHECK(changed > 0 && !diff.empty() && Contains(diff[0], "only before"));
    benchreplay::Unbind();
    TestAgree();
}

// `flbench agree` (tools\bench\agree.*): a made record held against the game's, member by member - every member that
// differs named under its input, the known gaps a label (never a filter), a member the game's record lacks named apart.
static void TestAgree()
{
    using namespace benchagree;
    std::map<std::string, std::string> flat;
    std::string err;
    CHECK(Flatten("{\"a\": {\"b\": [1, 2]}, \"c\": \"x\", \"e\": []}", flat, err));
    CHECK(flat.size() == 4 && flat["a.b[0]"] == "1" && flat["a.b[1]"] == "2" && flat["c"] == "\"x\"" && flat["e"] == "[]");
    CHECK(!Flatten("[1]", flat, err) && !Flatten("{", flat, err));
    CHECK(InputOf("frame_state.m.ctx[0].key") == "frame_state.m.ctx" && InputOf("frame_in.dt") == "frame_in.dt");
    CHECK(InputOf("render.st.m.hull") == "render.st.m.hull" && InputOf("frame_in.parts.opt.hud_scale") == "frame_in.parts.opt.hud_scale");
    CHECK(InputOf("render.st.parts.opt.hud_scale.x") == "render.st.parts.opt.hud_scale");
    CHECK(KindOf("frame_in.ctx.pad") == "input" && KindOf("draw_in.combat") == "input" && KindOf("frame_state.m.hull") == "input");
    CHECK(KindOf("under.back[0]") == "input" && KindOf("render.ask_px") == "input" && KindOf("update.phase") == "input");
    CHECK(KindOf("frame_state.l.lo_x0") == "carried" && KindOf("render.st.m.hull") == "carried" && KindOf("under.view_back[0].x0") == "carried");
    CHECK(KindOf("update.step.pulse") == "carried" && KindOf("render.hot[0].x1") == "carried");
    CHECK(KindOf("update.tape.tick_ms[0]") == "volatile" && KindOf("frame_in.dt") == "volatile" && KindOf("build") == "volatile");
    CHECK(GapOf("frame_state.m.ctx[0].key", true) == "keys" && GapOf("frame_state.m.ctx[0].key", false).empty());
    CHECK(GapOf("frame_in.reticle.n_guns", false) == "ship" && GapOf("render.tape.seconds[0]", false) == "tape");
    CHECK(GapOf("frame_state.m.ship_name", true).empty());
    // (U12d-prep: the wake's fades and the target form's place are the run's history, the case's own clock its age; the
    // pad states' keyboard keys are made - madeset.h's session - and no gap)
    CHECK(GapOf("frame_state.f.loadout", false) == "history" && GapOf("render.st.parts.form.shown_x", true) == "history");
    CHECK(GapOf("frame_state.parts.beat_own.phase", false) == "history" && GapOf("render.st.parts.word_phase", true) == "age");
    // (U12d-2: the beat and the effects' beat follow the breaths, which ran on through the game's whole run: history)
    CHECK(GapOf("frame_state.parts.beat", false) == "history" && GapOf("render.st.m.fx.beat", true) == "history");
    CHECK(GapOf("frame_state.parts.bl_shield.since", false) == "history" && GapOf("frame_state.parts.form.side_age", false) == "age");
    CHECK(GapOf("frame_state.m.group_btn[0].key", false).empty() && GapOf("frame_state.f.target", false).empty());
    CHECK(Alike("1", "1.00001") && !Alike("1", "1.1") && Alike("\"a\"", "\"a\"") && !Alike("\"a\"", "\"b\"") && !Alike("1", "\"1\""));

    // two records of one frame: alike in all but the members changed, which are named; the list (the picture) not a member
    auto doc = std::make_unique<hud2state::StateDoc>();
    doc->state = "pad_combat", doc->update.phase = hud2::Phase::Live;
    doc->in.ctx.pad = true, doc->st.m.hull = 0.5f;
    const std::string recorded = hud2state::Write(*doc);
    StateAgree sa;
    CHECK(Compare(recorded, recorded, sa, err) && sa.diffs.empty() && sa.notRecorded.empty());
    doc->in.ctx.pad = false, doc->st.m.hull = 0.75f, doc->build = "other", doc->list.hash = "0123";
    const std::string made = hud2state::Write(*doc);
    CHECK(Compare(made, recorded, sa, err));
    std::vector<std::string> paths;
    for (const Diff& d : sa.diffs)
        paths.push_back(d.path);
    std::sort(paths.begin(), paths.end());
    CHECK(paths == std::vector<std::string>({"build", "frame_in.ctx.pad", "frame_state.m.hull"}));
    // an array's item behind its count on both sides (n_ctx 0): an earlier state's, compared apart (`behind`, never `diffs`),
    // every such item counted (in all and per input), an equal one counted but not listed; within the count: in `diffs`
    doc->st.m.nCtx = 0, doc->st.m.ctx[0].label = L"OLD";
    const std::string behindRec = hud2state::Write(*doc);
    CHECK(Compare(behindRec, behindRec, sa, err) && sa.behindCount > 0 && sa.behind.empty() && sa.behindBy["frame_state.m.ctx"] > 0);
    doc->st.m.ctx[0].label = L"NEW";
    CHECK(Compare(hud2state::Write(*doc), behindRec, sa, err) && sa.behindCount > 0);
    CHECK(std::none_of(sa.diffs.begin(), sa.diffs.end(), [](const Diff& d) { return Contains(d.path, "m.ctx["); }));
    CHECK(std::any_of(sa.behind.begin(), sa.behind.end(), [](const Diff& d) {
        return d.path == "frame_state.m.ctx[0].label" && Contains(d.made, "NEW") && Contains(d.recorded, "OLD");
    }));
    CHECK(std::all_of(sa.behind.begin(), sa.behind.end(), [](const Diff& d) { return Contains(d.path, "m.ctx["); }));
    CHECK(sa.behindBy["frame_state.m.ctx"] > 0 && sa.behindBy["frame_state.m.ctx"] <= sa.behindCount);
    doc->st.m.nCtx = 1;
    CHECK(Compare(hud2state::Write(*doc), behindRec, sa, err));
    CHECK(std::any_of(sa.diffs.begin(), sa.diffs.end(), [](const Diff& d) { return d.path == "frame_state.m.ctx[0].label"; }));
    CHECK(std::none_of(sa.behind.begin(), sa.behind.end(), [](const Diff& d) { return d.path == "frame_state.m.ctx[0].label"; }));
    // a member the game's record lacks (written after it was made): named, not compared
    std::string older = recorded;
    const size_t at = older.find("\"view_zoom\": ");
    CHECK(at != std::string::npos);
    if (at != std::string::npos)
    {
        // (its line, `  "view_zoom": 1.5,`: a member within its object, the writer's comma after it)
        const size_t from = older.rfind('\n', at) + 1, end = older.find('\n', at);
        older.erase(from, end - from + 1);
        CHECK(Compare(recorded, older, sa, err));
        CHECK(std::find(sa.notRecorded.begin(), sa.notRecorded.end(), "frame_state.view_zoom") != sa.notRecorded.end());
        CHECK(std::none_of(sa.diffs.begin(), sa.diffs.end(), [](const Diff& d) { return d.path == "frame_state.view_zoom"; }));
    }
    CHECK(!Compare("{}", recorded, sa, err) && Contains(err, "made record"));
}
