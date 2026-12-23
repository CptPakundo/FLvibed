// The shipped layout (modules\hud\data\looks\layout.tsv, h2_elements.h Layout) for the tests that build a HUD 2 frame: a frame
// has no places without it (FrameIn::layout; WP2 step 4, 12 Dec 2026), as in the game. Read once; a refusal is said and
// leaves it empty, so every frame of those tests refuses with "no layout"
#pragma once
#include "../../modules/hud/src/h2/h2_elements.h"
#include "test.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

// a look's file as it ships ("" when it does not read)
inline std::string ShippedLookText(const char* name)
{
    std::ifstream f(g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\looks\\" + name + ".tsv", std::ios::binary);
    std::ostringstream text;
    text << f.rdbuf();
    return f ? text.str() : std::string();
}
inline std::string ShippedLayoutText() { return ShippedLookText("layout"); }
inline const h2::Layout& ShippedLayout()
{
    static const h2::Layout* layout = [] {
        auto* l = new h2::Layout();
        std::string why;
        if (!h2::ReadLook(ShippedLayoutText(), "", *l, why))
            fprintf(stderr, "modules\\hud\\data\\looks\\layout.tsv: %s\n", why.c_str());
        return l;
    }();
    return *layout;
}
