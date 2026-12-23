// The weapons box where its room runs out (modules\hud\src\h2\h2_panels_weapons.cpp CloseUp): a name of one word longer than the box, a mod's or a
// translation's, breaks inside itself and its row grows by those lines - the rows keep no room over them that serves nothing.
#include "../../modules/hud/src/h2/h2_frame.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/reticle_view.h"

#include "h2_layout_fixture.h"
#include "test.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r);
}

void Test_h2_weapons()
{
    using namespace h2;
    std::string why;
    std::ifstream file(g_test.fixtures + "\\hud2core\\fight.txt", std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    Model m;
    CHECK(h2text::Read(text.str(), m, why));
    m.given.W = 1280, m.given.H = 1024, m.given.hudSize = 2;
    m.weapons.guns.resize(8);
    for (Gun& g : m.weapons.guns)
        g.name.Set(L"Gun"), g.group.Set(1);
    m.weapons.launchers.clear();
    FrameIn in;
    FontSource fonts;
    fonts.raster = h2test::BoxFace;
    in.fonts = &fonts, in.look = &BaseLook(), in.layout = &ShippedLayout();
    in.archSolve = [](float W, float H, reticleview::Geometry& g) {
        reticleview::Size s;
        s.W = W, s.H = H, s.fit = 1;
        return reticleview::Solve(s, false, g);
    };
    float was = 0;
    for (int letters = 4; letters <= 48; ++letters) // (a letter more grows the box by a line at the most: 26 px of letters at this size)
    {
        m.weapons.guns[3].name.Set(std::wstring(static_cast<size_t>(letters), L'W')), m.given.t += 10;
        Frame f;
        CHECK(f.Build(m, in, why));
        const ElementOut* e = f.Find("weapons");
        CHECK(e && e->shown && e->ok);
        const float high = e ? e->y1 - e->y0 : 0;
        if (was > 0 && high > was + 40)
            printf("  a name of %d letters: the box %.0f px high, %.0f with one less\n", letters, high, was);
        CHECK(!(was > 0) || high <= was + 40);
        was = high;
    }
}
