// The recorded kit passes (`hud2 bench passes`, modules\hud\src\hud2_record.*; hud2_state_io.h PassDoc, flpass/0) and the bench's
// draw of them against a game's frame (tools\bench\classic\hud2_native.* PassTexture, PassCommands, MatchPasses; audit 326_
// "HUD 2 MENUS"), with no game and no device: a pass the kit makes (synthetic source: block glyphs, disc icons) taken as the
// game's recorder takes it, written and read back the same, made into the bench's commands whose vertices are the pass's bytes
// and whose textures the bench builds again (a character met during the pass itself left out of its atlas, as the game's kit
// leaves it until the next Begin), and found among a frame's draws: every layer once, a still pass found again, a kit draw no
// pass holds named. The classic drawer's sources compile in tests\unit\bench_rich_test.cpp's translation unit (classic_all.cpp).
#include "test.h"

#include "../../modules/hud/src/hud2_record.h"
#include "../../tools/bench/classic/hud2_native.h"
#include "../../tools/bench/kitlist.h"

#include <cstring>

void Test_bench_hud2_passes()
{
    std::string why;
    CHECK(kitlist::Open(kitlist::Source::Synthetic, L"", why) == 0);
    void* dev = kitlist::Device();
    // a character no other test draws (Runic): met in this pass, so the pass's atlas lacks it and the kit adds it after
    const wchar_t kNew = L'\x16A0';
    const bool fresh = hud2kit::AddedChars().find(kNew) == std::wstring::npos;
    CHECK(hud2kit::Begin(dev, 1280, 800, 20));
    hud2kit::Rect(100, 100, 300, 40, 0xC0102030);
    hud2kit::Text(110, 120, std::wstring(L"PAUSED ") + kNew, 20, 0xFFFFFFFF);
    hud2kit::Text(110, 200, L"RESUME", 30, 0xFFE0E0E0);
    hud2kit::Icon(flicons::Cruise, 600, 400, 64, 0xFF00FF00);
    fldl::Pass p;
    std::vector<std::unique_ptr<fldl::Texture>> descs;
    CHECK(fldl::CopyOpenPass(p, descs, why));
    hud2state::PassDoc d;
    d.build = "test", d.name = "pause", d.frame = 2, d.pass = 1, d.sw = p.sw, d.sh = p.sh, d.textPx = hud2kit::TextPx();
    d.keepDestAlpha = p.keepDestAlpha, d.icons = true, d.extra = hud2kit::AddedChars();
    hud2rec::PassLayersOf(p, nullptr, d.layers);
    hud2kit::End();
    kitlist::Take();
    CHECK(d.layers.size() >= 3); // shapes, an icon, text
    for (const hud2state::PassLayer& l : d.layers)
        CHECK(l.verts.size() == l.count * sizeof(hud2kit::Vertex) * 2);

    // the file: written, read back, written the same; a wrong schema refused
    const std::string text = hud2state::WriteAs(d);
    hud2state::PassDoc r;
    CHECK(hud2state::ReadAs(text, r, &why));
    CHECK(hud2state::WriteAs(r) == text);
    {
        std::string bad = text;
        bad.replace(bad.find("flpass/0"), 8, "flpass/9");
        hud2state::PassDoc x;
        CHECK(!hud2state::ReadAs(bad, x, &why));
    }
    {
        std::vector<unsigned char> b;
        CHECK(hud2state::BytesOf("00ff7A", b) && b.size() == 3 && b[1] == 0xFF && b[2] == 0x7A);
        CHECK(!hud2state::BytesOf("0", b) && !hud2state::BytesOf("0g", b));
    }

    // the bench's commands: the pass's own bytes, in the kit's layer order, each with a texture of the bench's
    std::vector<classic::DrawCmd> cmds;
    std::vector<size_t> layerOf;
    CHECK(classic::PassCommands(r, true, false, cmds, layerOf, why));
    CHECK(cmds.size() == r.layers.size() && layerOf.size() == cmds.size());
    for (const classic::DrawCmd& c : cmds)
        CHECK(!c.rs.count(181)); // no supersampling wrapper: Submit leaves ADAPTIVETESS_Y alone
    {
        std::vector<classic::DrawCmd> sc;
        std::vector<size_t> sof;
        CHECK(classic::PassCommands(r, true, true, sc, sof, why) && sc.size() == cmds.size());
        for (const classic::DrawCmd& c : sc)
            CHECK(c.rs.count(181) && c.rs.at(181) == 0u); // the wrapper supersamples: Submit sets 'SSAA' off for its layers
    }
    for (size_t k = 0; k < cmds.size() && k < layerOf.size(); ++k)
    {
        const hud2state::PassLayer& l = r.layers[layerOf[k]];
        const std::vector<hud2kit::Vertex>& v = p.v[l.layer];
        CHECK(cmds[k].verts.size() == v.size() * sizeof(hud2kit::Vertex) && !memcmp(cmds[k].verts.data(), v.data(), cmds[k].verts.size()));
        CHECK(cmds[k].st[0].tex != nullptr);
    }
    // a font set built again by the bench (no reuse): with the new character (the kit's characters at the pass's end) the
    // raster differs; without it (as the pass's atlas was built) it equals the game's
    for (const hud2state::PassLayer& l : r.layers)
        if (l.tex.font)
        {
            const kitlist::Texture* t = classic::PassTexture(l.tex, r.extra, false, why);
            CHECK(t && t->print == l.tex.print);
            if (fresh)
                CHECK(r.extra.find(kNew) != std::wstring::npos); // (the kit took it in during the pass)
            hud2state::PassTex wrong = l.tex;
            wrong.print += "x";
            CHECK(!classic::PassTexture(wrong, r.extra, false, why) && !why.empty());
            break;
        }

    // a frame's draws: the game's own (another format), the pass's layers, another kit draw no pass holds
    classic::DrawCmd game;
    game.fvf = 0x142, game.stride = 24, game.verts.assign(72, 1), game.prims = 1;
    std::vector<classic::DrawCmd> frame{game};
    for (const classic::DrawCmd& c : cmds)
        frame.push_back(c);
    std::vector<classic::PassAt> found;
    std::vector<size_t> uncovered;
    classic::MatchPasses({r}, frame, found, uncovered);
    CHECK(found.size() == cmds.size() && uncovered.empty());
    for (size_t k = 0; k < found.size(); ++k)
        CHECK(found[k].draw == k + 1 && found[k].layer == k);
    // the same pass twice in one frame (written once: a still pass) is found twice; a moved vertex is no pass's
    for (const classic::DrawCmd& c : cmds)
        frame.push_back(c);
    classic::DrawCmd moved = cmds[0];
    moved.verts[0] ^= 1;
    frame.push_back(moved);
    classic::MatchPasses({r}, frame, found, uncovered);
    CHECK(found.size() == 2 * cmds.size());
    CHECK(uncovered.size() == 1 && !uncovered.empty() && uncovered[0] == frame.size() - 1);
    // core's immediate drawer (render::End, kind "render"): a font batch drawn with render.cpp's states, built by the bench
    // from the game's own characters (one build, its fingerprint the game's); an image batch named, no command
    {
        render::Font f;
        const std::wstring chars = L"FLVIBED ";
        CHECK(hud2kit::backend::BuildFont(f, hud2kit::backend::LabelFace(), 23, 400, chars));
        const kitlist::Texture* ft = static_cast<const kitlist::Texture*>(f.texture);
        CHECK(ft && ft->chars == chars);
        hud2state::PassDoc rd;
        rd.kind = "render", rd.sw = 1280, rd.sh = 800;
        hud2kit::Vertex v[6] = {};
        for (int i = 0; i < 6; ++i)
            v[i] = {10.0f + i, 20.0f + i, 0, 1, 0xC0000000u, 0.1f, 0.2f};
        for (int k = 0; k < 2; ++k)
        {
            hud2state::PassLayer l;
            l.layer = k, l.count = 6, l.additive = k == 1, l.linear = k == 1;
            l.verts = hud2state::HexOf(v, sizeof v);
            if (k == 0)
            {
                l.tex.font = true, l.tex.set = ft->set, l.tex.w = ft->w, l.tex.h = ft->h, l.tex.face = ft->face, l.tex.px = 23;
                l.tex.weight = 400, l.tex.print = ft->print, l.tex.chars = chars;
            }
            else
                l.tex.set = "image";
            rd.layers.push_back(l);
        }
        const kitlist::Texture* again = classic::PassTexture(rd.layers[0].tex, L"", false, why);
        CHECK(again && again != ft && again->print == ft->print);
        std::vector<classic::DrawCmd> rc;
        std::vector<size_t> rof;
        CHECK(classic::PassCommands(rd, true, true, rc, rof, why));
        CHECK(rc.size() == 1 && rof.size() == 1 && rof[0] == 0);
        CHECK(rc.empty() || !rc[0].rs.count(181)); // render.cpp End does not touch ADAPTIVETESS_Y, supersampled or not
        if (rc.size() == 1)
        {
            CHECK(rc[0].rs[20] == 6u && rc[0].st[0].tss[16] == 1u && rc[0].st[0].tss[17] == 1u && rc[0].st[0].tss[1] == 4u);
            CHECK(rc[0].verts.size() == sizeof v && !memcmp(rc[0].verts.data(), v, sizeof v));
        }
        rd.layers[0].additive = rd.layers[0].linear = true;
        rc.clear(), rof.clear();
        CHECK(classic::PassCommands(rd, true, false, rc, rof, why) && rc.size() == 1);
        if (rc.size() == 1)
            CHECK(rc[0].rs[20] == 2u && rc[0].st[0].tss[16] == 2u);
        rd.kind = "other";
        CHECK(!classic::PassCommands(rd, true, false, rc, rof, why));
    }
    // a pass whose layers stand out of order is not found (each layer after the last)
    std::vector<classic::DrawCmd> reversed{game};
    for (size_t k = cmds.size(); k-- > 0;)
        reversed.push_back(cmds[k]);
    classic::MatchPasses({r}, reversed, found, uncovered);
    CHECK(cmds.size() < 2 || (found.empty() && uncovered.size() == cmds.size()));
}
