// The Live place's model side (plan_050 unit 6; split from live.h, hotcore 9 Dec 2026): HUD 2's model (modules\hud\src\h2\
// h2_model.h) read from its text (h2_text.h), its facts listed, its picture drawn as `flbench core` draws it (tools\bench\h2core.cpp
// LivePicture). In HUD 2's reloadable library only (tools\bench\core\h2_lib.cpp), so the bench program includes no header of the
// renderer and a save of one reloads the library instead of building the whole bench; the program reaches these through
// live.h's ModelJson and ModelText (tools\bench\core\core_proxy.cpp: the library's table, core_api.h).
#pragma once
#include "live.h"
#include "../../modules/hud/src/h2/h2_text.h"

namespace benchlive
{
struct Fact
{
    std::string path;
    char k = 'u';  // 'v' a value, 'n' none, 'u' unknown
    std::string v; // the value as the text writes it (strings quoted)
};
struct Model
{
    h2::Model m;
    std::vector<Fact> facts;
    int known = 0, none = 0, unknown = 0;
    std::string head; // the text's first comment lines (the game's frame, the save)
    std::string text; // the text as its source gave it (the picture's: the command draws a file's text, not this model written again)
};

// The text into the model (the bench adapter) and its facts in the field lists' order. `game`: the game side's text, which
// must end with its own "# end lines=<n>" counting its fact lines (a cut reply or a half file refused).
inline bool Read(const std::string& text, bool game, Model& out, std::string& why)
{
    out = Model();
    if (game)
    {
        const size_t e = text.rfind("# end lines=");
        size_t lines = 0;
        std::istringstream in(text.substr(0, e == std::string::npos ? 0 : e));
        for (std::string l; std::getline(in, l);)
        {
            const size_t a = l.find_first_not_of(" \t\r");
            lines += a != std::string::npos && l[a] != '#';
        }
        if (e == std::string::npos || strtoul(text.c_str() + e + 12, nullptr, 10) != lines)
            return why = e == std::string::npos ? "the game's model text has no end line (cut short)" : "the game's model text is not whole (its end line counts other lines)", false;
    }
    if (!h2text::Read(text, out.m, why))
        return false;
    out.text = text;
    {
        std::istringstream in(text);
        for (std::string l; std::getline(in, l) && !l.empty() && l[0] == '#';)
        {
            if (l.back() == '\r')
                l.pop_back();
            const size_t a = l.find_first_not_of("# ");
            out.head += (a == std::string::npos ? std::string() : l.substr(a)) + "\n";
        }
    }
    std::map<std::string, std::string> written; // every fact not unknown, as the writer writes it
    {
        std::istringstream in(h2text::Write(out.m));
        for (std::string l; std::getline(in, l);)
        {
            const size_t eq = l.find(" = ");
            if (eq != std::string::npos)
                written[l.substr(0, eq)] = l.substr(eq + 3);
        }
    }
    h2text::Walk(out.m, [&](const std::string& path, h2::Known& k) {
        Fact f;
        f.path = path;
        f.k = k == h2::Known::Value ? 'v' : k == h2::Known::None ? 'n' : 'u';
        if (f.k == 'v')
            f.v = written[path], ++out.known;
        else if (f.k == 'n')
            f.v = "none", ++out.none;
        else
            ++out.unknown;
        out.facts.push_back(f);
    });
    return true;
}

// The model as text (for agents): its text as h2_text.h writes it, then every unknown fact named.
inline std::string AsText(const Model& md)
{
    h2::Model copy = md.m;
    std::string o = "# HUD 2's model (h2_text.h): " + std::to_string(md.known) + " values, " + std::to_string(md.none) + " none, " +
                    std::to_string(md.unknown) + " unknown\n";
    if (!md.head.empty())
    {
        std::istringstream in(md.head);
        for (std::string l; std::getline(in, l);)
            o += "# " + l + "\n";
    }
    o += h2text::Write(copy);
    o += "# unknown (" + std::to_string(md.unknown) + "):";
    for (const Fact& f : md.facts)
        if (f.k == 'u')
            o += " " + f.path;
    return o + "\n";
}
} // namespace benchlive
namespace benchh2
{
// h2core.cpp (in the same library): the model's text drawn at its own screen as `flbench core` draws it with `install`, a PNG;
// the report
bool LivePicture(const std::string& text, const std::string& install, std::string& png, std::string& report, std::string& why);
}
namespace benchlive
{
// The picture's hook: the flight HUD as `flbench core` draws a model file (tools\bench\h2core.cpp LivePicture: every part in its
// shipped look, the install's type and pictures) draws the model's `text` as its source gave it, at its own screen, black
// behind; a model it refuses: said why. The answer names the picture's key; `havePic` the key of the picture the asker holds:
// the same picture is not sent again ("same": true, no png).
inline std::string Picture(const std::string& text, const std::string& install, const std::string& havePic = std::string())
{
    std::string png, report, why;
    if (!benchh2::LivePicture(text, install, png, report, why))
        return "{\"drawn\": false, \"why\": " + Esc("HUD 2's new renderer refused the model: " + why) + "}";
    const std::string key = Key(png);
    if (!havePic.empty() && havePic == key)
        return "{\"drawn\": true, \"same\": true, \"key\": \"" + key + "\", \"report\": " + Esc(report) + "}";
    return "{\"drawn\": true, \"key\": \"" + key + "\", \"png\": \"data:image/png;base64," + Base64(png) + "\", \"report\": " + Esc(report) + "}";
}

inline std::string AsJson(const Model& md, const std::string& install, const std::string& havePic = std::string())
{
    const h2::Given& g = md.m.given;
    std::string o = "{\"ok\": true, \"head\": " + Esc(md.head) + ", \"given\": {\"scene\": " + std::to_string(g.scene) + ", \"w\": " +
                    std::to_string(g.W) + ", \"h\": " + std::to_string(g.H) + ", \"t\": " + h2text::Num(g.t) + "}, \"known\": " +
                    std::to_string(md.known) + ", \"none\": " + std::to_string(md.none) + ", \"unknown\": " + std::to_string(md.unknown) +
                    ", \"picture\": " + Picture(md.text, install, havePic) +", \"facts\": [";
    for (size_t i = 0; i < md.facts.size(); ++i)
        o += std::string(i ? ", " : "") + "[" + Esc(md.facts[i].path) + ", \"" + md.facts[i].k + "\", " + Esc(md.facts[i].v) + "]";
    return o + "]}";
}
} // namespace benchlive
