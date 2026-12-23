// The type roles (plan U4, 30 Nov 2026): render::RasterizeFont's italic ask and RasterizeFaces (several faces in one atlas),
// the set names, and HUD 2's kit with a type scheme (hud2_kit.h SetTypeScheme): off = the one face as ever, a scheme its back
// end cannot build (the synthetic source, the game's) = the one face too, and switching it off again = the pass of before.
// No game, no device: Windows' own Arial answers the raster (every Windows has it).
#include "test.h"

#include "../../tools/bench/kitlist.h"

#include <algorithm>

static std::vector<hud2kit::Vertex> TextPass(const hud2kit::TypeScheme* scheme)
{
    hud2kit::SetTypeScheme(scheme);
    std::vector<hud2kit::Vertex> v;
    if (!hud2kit::Begin(kitlist::Device(), 1280, 800, 20))
        return v;
    {
        hud2kit::VoiceScope loud(hud2kit::kLoud);
        hud2kit::Text(40, 60, L"LEINENBACH 427 m", 24, 0xFFE2F0FC);
    }
    hud2kit::Text(40, 120, L"Scrambler I", 20, 0xFFE2F0FC);
    const hud2kit::OpenPass p = hud2kit::PassNow();
    for (int l = hud2kit::LTextSmall; l <= hud2kit::LTextBig; ++l)
        v.insert(v.end(), p.layers[l].v.begin(), p.layers[l].v.end());
    hud2kit::End();
    kitlist::Take();
    return v;
}

static bool SameVerts(const std::vector<hud2kit::Vertex>& a, const std::vector<hud2kit::Vertex>& b)
{
    return a.size() == b.size() && (a.empty() || memcmp(a.data(), b.data(), a.size() * sizeof a[0]) == 0);
}

// The look worn (hud2_kit.h SetLook): the named colours answered where they are drawn, a plate's fill as asked; none again: the kit's own, bit for bit
static std::vector<hud2kit::Vertex> LookPass(const hud2kit::Look* look, float fill)
{
    hud2kit::SetLook(look);
    std::vector<hud2kit::Vertex> v;
    if (!hud2kit::Begin(kitlist::Device(), 1280, 800, 20))
        return v;
    hud2kit::Plate(100, 100, 400, 200, 10, hud2kit::kTL | hud2kit::kBR, fill, hud2kit::kChrome, 0.5f);
    hud2kit::Text(120, 150, L"HOLD", 24, hud2kit::Argb(hud2kit::kChrome, 1), hud2kit::Left, 0, false);
    hud2kit::Line(120, 180, 300, 180, 2, hud2kit::Argb(0x123456, 1));
    const hud2kit::OpenPass p = hud2kit::PassNow();
    for (const int l : {static_cast<int>(hud2kit::LShape), static_cast<int>(hud2kit::LTextSmall), static_cast<int>(hud2kit::LTextBig)})
        v.insert(v.end(), p.layers[l].v.begin(), p.layers[l].v.end());
    hud2kit::End();
    kitlist::Take();
    return v;
}
static void LookWorn()
{
    std::string why;
    CHECK(kitlist::Open(kitlist::Source::Synthetic, L"", why) == 0);
    const auto has = [](const std::vector<hud2kit::Vertex>& v, u32 rgb) { return std::any_of(v.begin(), v.end(), [rgb](const hud2kit::Vertex& x) { return (x.color & 0xFFFFFF) == rgb; }); };
    const std::vector<hud2kit::Vertex> plain = LookPass(nullptr, 0.7f);
    hud2kit::Look look;
    look.ink = 0xF0E0D0, look.frame = 0xA08040, look.ground = 0x101820;
    look.outline = [](float x0, float y0, float x1, float y1, float) { return std::vector<float>{x0, y0, x1, y0, x1, y1, x0, y1}; };
    const std::vector<hud2kit::Vertex> worn = LookPass(&look, 0.7f), rim = LookPass(&look, 0.0f);
    CHECK(has(plain, hud2kit::kChrome) && has(plain, hud2kit::kGlass));
    CHECK(!has(worn, hud2kit::kChrome) && !has(worn, hud2kit::kGlass) && has(worn, look.frame) && has(worn, look.ink) && has(worn, look.ground));
    CHECK(has(worn, 0x123456));                              // (a colour of the caller's own stays)
    CHECK(!has(rim, look.ground) && has(rim, look.frame));   // (a plate asked with no fill is its line alone: the job board's holes)
    CHECK(SameVerts(plain, LookPass(nullptr, 0.7f)));
}

void Test_type_scheme()
{
    LookWorn();
    // one face through RasterizeFaces = RasterizeFont, bit for bit (the refactor's one path)
    const std::wstring chars = L"HIMx0123%";
    render::Raster one, atlas;
    CHECK(render::RasterizeFont(one, L"Arial", 24, 700, chars));
    const render::FaceAsk ask1 = {L"Arial", 24, 700, false};
    std::vector<render::Raster> parts;
    CHECK(render::RasterizeFaces(parts, atlas, &ask1, 1, chars));
    CHECK(parts.size() == 1 && atlas.coverage == one.coverage && atlas.texW == one.texW && atlas.texH == one.texH);
    CHECK(parts.size() == 1 && parts[0].glyphs.size() == one.glyphs.size() && parts[0].ascent == one.ascent);
    for (size_t i = 0; parts.size() == 1 && i < one.glyphs.size() && i < parts[0].glyphs.size(); ++i)
        CHECK(parts[0].glyphs[i].c == one.glyphs[i].c && parts[0].glyphs[i].x == one.glyphs[i].x && parts[0].glyphs[i].y == one.glyphs[i].y &&
              parts[0].glyphs[i].g.advance == one.glyphs[i].g.advance && parts[0].glyphs[i].g.u0 == one.glyphs[i].g.u0);

    // the italic ask: GDI's slant (Arial Bold Italic, or its own shear) leans the I: its ink box grows wider than the upright's
    render::Raster up, it;
    CHECK(render::RasterizeFont(up, L"Arial", 48, 700, L"I"));
    CHECK(render::RasterizeFont(it, L"Arial", 48, 700, L"I", true));
    CHECK(!up.glyphs.empty() && !it.glyphs.empty() && it.glyphs[0].g.w > up.glyphs[0].g.w + 4);

    // two faces in one atlas: each part's glyphs inside it, no two boxes overlapping
    const render::FaceAsk two[2] = {{L"Arial", 24, 400, false}, {L"Arial", 30, 700, true}};
    CHECK(render::RasterizeFaces(parts, atlas, two, 2, chars));
    CHECK(parts.size() == 2 && parts[0].texW == atlas.texW && parts[1].texH == atlas.texH);
    std::vector<render::RasterGlyph> all;
    for (const render::Raster& p : parts)
        all.insert(all.end(), p.glyphs.begin(), p.glyphs.end());
    bool apart = true;
    for (size_t i = 0; i < all.size(); ++i)
        for (size_t j = i + 1; j < all.size(); ++j)
        {
            const render::RasterGlyph &a = all[i], &b = all[j];
            if (a.g.w && b.g.w && a.x < b.x + b.g.w && b.x < a.x + a.g.w && a.y < b.y + b.g.h && b.y < a.y + a.g.h)
                apart = false;
        }
    CHECK(apart);
    CHECK(atlas.texH > 0 && atlas.coverage.size() == static_cast<size_t>(atlas.texW) * atlas.texH);

    // set names and prints: an upright set's as ever, an italic one marked
    CHECK(fldl::SetName(L"Agency FB", 21, 700) == "AgencyFB-21-700");
    CHECK(fldl::SetName(L"Agency FB", 21, 700, true) == "AgencyFB-21-700-i");
    render::Font f;
    f.face = L"Agency FB", f.px = 21, f.weight = 700;
    CHECK(render::FontPrint(f, 0).find(" italic=") == std::string::npos);
    f.italic = true;
    CHECK(render::FontPrint(f, 0).find("weight=700 italic=1 ") != std::string::npos);

    // the kit: no scheme = the one face; a scheme the synthetic source cannot build = the same pass (fails closed, SchemeOn
    // false); off again = the same pass
    std::string why;
    CHECK(kitlist::Open(kitlist::Source::Synthetic, L"", why) == 0);
    const std::vector<hud2kit::Vertex> plain = TextPass(nullptr);
    CHECK(!plain.empty() && !hud2kit::SchemeOn());
    hud2kit::TypeScheme s;
    s.voice[hud2kit::kBody].face = L"Arial", s.voice[hud2kit::kBody].weight = 600;
    s.voice[hud2kit::kLoud].face = L"Arial", s.voice[hud2kit::kLoud].weight = 800;
    s.scale = 0.9f;
    const std::vector<hud2kit::Vertex> refused = TextPass(&s);
    CHECK(!hud2kit::SchemeOn());
    CHECK(SameVerts(plain, refused));
    const std::vector<hud2kit::Vertex> again = TextPass(nullptr);
    CHECK(SameVerts(plain, again));
    CHECK(hud2kit::VoiceNow() == hud2kit::kBody); // (VoiceScope restored it)
    hud2kit::SetTypeScheme(nullptr);

    // The ladder (the maintainer, 30 Nov: "Keep the steps, lift all"): per screen size one lift, the smallest role (after the
    // faction's scale) on the legibility floor, every role x the same factor - the mock-up's steps kept, none under the floor.
    // Through the kit's own arithmetic (hud2kit::Lift, SchemeEm: Scaled and MinLayout are those). Sizes: PX4's role sizes at
    // 1080 lines (r4.py make_scene: 17 the key chip and the supply label, up to 35 the speed), at 480 / 768 / 800 / 1080 / 2160.
    const float steps[] = {17, 20, 21, 22, 23, 24, 25, 25.92f, 26, 27, 31, 35};
    const int lines[] = {480, 768, 800, 1080, 2160};
    const float scales[] = {0.75f, 0.82f, 0.9f, 1.0f, 1.11f, 1.25f};
    for (int H : lines)
        for (float scale : scales)
        {
            const float minPx = textfit::MinSize(static_cast<float>(H)), u = H / 1080.0f;
            const float lift = hud2kit::Lift(minPx, steps[0] * u * scale), k = scale * lift;
            CHECK(lift >= 1);
            float em[sizeof steps / sizeof steps[0]];
            for (size_t i = 0; i < sizeof steps / sizeof steps[0]; ++i)
            {
                em[i] = hud2kit::SchemeEm(steps[i] * u, minPx, k);
                CHECK(em[i] >= minPx * (1 - 1e-6f)); // (never under the floor)
                CHECK(fabsf(em[i] / em[0] - steps[i] / steps[0]) < 1e-4f); // (the steps' ratios kept)
            }
            CHECK(fabsf(em[0] - minPx) < 1e-3f); // (the smallest on the floor: every size here has its smallest under it)
        }
    // two roles both under the floor at 768 lines keep their ratio (each alone clamped up to the floor flattened them)
    {
        const float minPx = textfit::MinSize(768), u = 768 / 1080.0f, k = 0.82f * hud2kit::Lift(minPx, 17 * u * 0.82f);
        CHECK(17 * u * 0.82f < minPx && 20 * u * 0.82f < minPx);
        CHECK(fabsf(hud2kit::SchemeEm(20 * u, minPx, k) / hud2kit::SchemeEm(17 * u, minPx, k) - 20.0f / 17) < 1e-4f);
    }
    // the smallest already at or over the floor: no lift (1), and a text under the smallest is still never under the floor
    CHECK(hud2kit::Lift(textfit::MinSize(1080), 30) == 1.0f && hud2kit::Lift(textfit::MinSize(1080), 0) == 1.0f);
    CHECK(hud2kit::SchemeEm(5, textfit::MinSize(1080), 1.2f) >= textfit::MinSize(1080) * (1 - 1e-6f));
    CHECK(hud2kit::LayoutFloor(0, 0.82f) == 0); // (Mark's: no floor)

    // a ladder asked of a scheme the source refuses = the one face's pass, bit for bit (fails closed)
    s.smallest = 17 / 1080.0f;
    CHECK(SameVerts(plain, TextPass(&s)) && !hud2kit::SchemeOn());
    CHECK(SameVerts(plain, TextPass(nullptr)));
}
