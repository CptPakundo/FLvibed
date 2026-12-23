// modules\hud\src\h2\h2_comm.* and the edges kind's head element (pure): a texel of the head's picture in both forms as drawn
// (HeadTexel, premultiplied); the head alone at its place, one host draw after the inks; the bust's opening a prefix of its
// host list, nothing made again; nobody speaking: not shown; a broken picture set: no head, said.
#include "../../modules/hud/src/h2/h2_comm.h"
#include "../../modules/hud/src/h2/h2_edges.h"
#include "../../modules/hud/src/h2/h2_frame.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/reticle_view.h"

#include "h2_layout_fixture.h"
#include "test.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r);
}

namespace
{
bool Solve(float W, float H, reticleview::Geometry& g)
{
    reticleview::Size s;
    s.W = W, s.H = H, s.fit = 1;
    return reticleview::Solve(s, false, g);
}

bool ReadFile(const std::string& path, std::string& text)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") || !f)
        return false;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        text.append(buf, n);
    fclose(f);
    return true;
}

struct Host // the plan's draws of host textures
{
    size_t verts = 0, draws = 0;
    int layer = -1;
};
Host HostOf(const h2::Frame& fr)
{
    Host h;
    for (const h2::Draw& d : fr.plan)
        if (d.tex)
            ++h.draws, h.verts += d.count, h.layer = d.layer;
    return h;
}
} // namespace

void Test_h2_comm()
{
    { // a face goes with its line: King's while the station answers over his voice, and after it
        h2::HeadOwner o;
        h2::ChatLine king, station;
        king.portrait.Set(true), station.portrait.Set(false);
        CHECK(!o.Shows(false, nullptr, 0) && o.Shows(true, &king, 1) && !o.Shows(true, &station, 1) && !o.Shows(true, nullptr, 1));
        CHECK(o.Shows(true, &king, 1) && !o.Shows(true, &station, 1) && !o.Shows(false, &station, 1) && o.Shows(true, nullptr, 1));
    }
    { // a face and its words come in either order, some frames apart: never one's face over another's words
        const auto line = [](const wchar_t* who, const wchar_t* text) {
            h2::ChatLine l;
            l.who.Set(who), l.text.Set(text), l.age.Set(0), l.live.Set(3), l.portrait.Set(true);
            return l;
        };
        const h2::ChatLine king = line(L"King", L"a"), juni = line(L"Juni", L"b"), more = line(L"Juni", L"c"), beta = line(L"Beta", L"d");
        h2::ChatLine over = beta;
        over.age.Set(3);
        h2::HeadOwner o;
        CHECK(o.Shows(true, &king, 1) && !o.Shows(true, &king, 2) && o.face == 1 && o.Shows(true, &juni, 2) && o.face == 2);      // (the face first)
        CHECK(o.Shows(true, &more, 2) && !o.Shows(true, &more, 3) && o.Shows(true, &beta, 2) && o.Shows(true, &beta, 3) && o.face == 3); // (the words first)
        CHECK(!o.Shows(true, &beta, 4) && !o.Shows(false, &beta, 4) && !o.Shows(true, &beta, 4) && o.Shows(true, &over, 4) && o.face == 4); // (his line over: whoever stands)
        CHECK(o.Shows(true, &juni, 4) && !o.Shows(true, &juni, 5)); // (one that stood before his own line)
    }
    // ---- a texel as drawn
    h2::HeadLook game, light;
    light.form = h2::kHeadLight;
    CHECK(h2::HeadTexel(game, 0xFF204060u) == 0xFF204060u && h2::HeadTexel(game, 0x00FFFFFFu) == 0);
    CHECK(h2::HeadTexel(light, 0x00FFFFFFu) == 0);
    CHECK(h2::HeadTexel(light, 0xFF000000u) == 0xB3000000u); // (the dark silhouette: core 0.7 of it)
    CHECK(h2::HeadTexel(light, 0xFF00FF00u) == 0xFFFFFFFFu);
    CHECK((h2::HeadTexel(light, 0xFF402010u) & 0xFF) == 0x8D); // (64 x the gain, 2.2: 140.8)

    // ---- the head alone (no line drawn)
    const std::string dir = g_test.fixtures + "\\hud2core\\";
    std::string fight, comm, why;
    CHECK(ReadFile(dir + "fight.txt", fight) && ReadFile(dir + "comm.txt", comm));
    h2::Model m;
    CHECK(h2text::Read(fight + "\n" + comm, m, why) && m.comm.head.Has() && m.comm.head.v == 100);
    h2::FontSource src;
    src.raster = h2test::BoxFace;
    for (const bool bust : {false, true})
    {
        h2::EdgesLook k;
        k.head.form = bust ? h2::kHeadLight : h2::kHeadGame;
        h2::FrameIn in;
        in.fonts = &src, in.look = &h2::BaseLook(), in.archSolve = Solve, in.edges = &k, in.layout = &ShippedLayout();
        h2::Frame fr;
        CHECK(fr.Build(m, in, why));
        const h2::ElementOut* e = fr.Find("comm");
        CHECK(e && e->shown && e->ok && e->unknown.empty());
        if (!e || !e->shown)
            continue;
        const Host all = HostOf(fr);
        CHECK(all.draws == 1 && all.layer == h2::kLInk && all.verts == e->host.size() && all.verts > 0);
        const float b = static_cast<float>(m.given.H) / 1080.0f;
        CHECK(fabsf((e->x0 + e->x1) / 2 - static_cast<float>(m.given.W) / 2) < 1.5f && fabsf(e->y0 - 18 * b) < 1.5f); // (alone: the top centre, OW 2156)
        // the opening: the bust's rows from the top down, the framed head whole; no block made again
        h2::Model o = m;
        o.comm.t.Set(0.1f);
        CHECK(fr.Build(o, in, why));
        const Host part = HostOf(fr);
        CHECK(bust ? part.verts > 0 && part.verts < all.verts : part.verts == all.verts);
        CHECK(fr.cost.blockBytes == 0);
        // another one's face: the last one goes first, then it comes, never both, and nothing of it cut
        o.comm.face.Set(7), o.comm.t.Set(5);
        bool built = true;
        for (int i = 0; i < 40 && built; ++i)
            o.given.t += 1 / 60.0, built = fr.Build(o, in, why);
        CHECK(built && fr.Find("comm")->grow.lit[2] == 1);
        o.comm.face.Set(8);
        for (int i = 0, went = 0, came = 0; i < 40 && built; ++i)
        {
            o.given.t += 1 / 60.0, built = fr.Build(o, in, why);
            const h2::ElementOut& h = *fr.Find("comm");
            CHECK(h.grow.lit[2] * h.grow.lit[4] == 0 && (h.hostGone > 0) == (h.grow.lit[4] > 0));
            went += h.hostGone > 0, came += h.grow.lit[2] > 0;
            CHECK(i < 39 || (went > 10 && came > 10 && h.grow.lit[2] == 1));
        }
        // nobody speaks: nothing of it
        o.comm.head.SetNone(), o.comm.t.SetNone(), o.given.t += 0.5; // (past h2::kDrawerOut)
        CHECK(fr.Build(o, in, why));
        CHECK(HostOf(fr).draws == 0 && fr.Find("comm") && !fr.Find("comm")->shown);
        // its picture's set broken: no head, and said
        h2::Look bad = h2::BaseLook();
        bad.pic[bust ? h2::kPicPortrait : h2::kPicOwn].lit = NAN;
        in.look = &bad;
        h2::Frame fb;
        CHECK(fb.Build(m, in, why));
        e = fb.Find("comm");
        CHECK(HostOf(fb).draws == 0 && e && e->unknown.size() == 1 && e->unknown[0] == "comm.head");
    }
}
