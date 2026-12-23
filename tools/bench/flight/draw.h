// The one way a picture of the flight HUD is made on the bench: a Scene (scene.h: what it shows) and a Host (what the install
// gives it) into a frame (Draw), judged against the decisions (Judged), painted (Paint). `flbench core` and the decisions'
// check of every stored model (decisions.cpp) both go through here.
#pragma once
#include "host.h"
#include "raster.h"
#include "scene.h"
#include "space.h"

#include "../../../modules/hud/src/arch_dress.h"
#include "../../../modules/hud/src/h2/h2_barlook.h"
#include "../../../modules/hud/src/h2/h2_frame.h"
#include "../../../modules/hud/src/h2/h2_input.h"
#include "../../../modules/hud/src/h2/h2_pattern.h"
#include "../../../modules/hud/src/h2/h2_sense.h"

#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace flight
{
// What the install gives a scene (h2_frame.h FrameIn, as the game's host fills it): the type and the roles' voices, the houses
// and the dress, the install's pictures, the equipment's patterns. The type and the houses are read once a run (host.h). Not
// copied: `in` points into it and into the scene, which both outlive every frame built of them
class Host
{
  public:
    // 0, else flbench core's exit code and `why`. `s` read (ReadScene)
    int Open(const std::string& install, const Scene& s, std::string& why);
    // a frame as the game shows it once its worker answered: built, the target's wire view made as its card asks for it
    // (h2_wire.h), built again with it. Without a target that has a shape: Frame::Build
    bool Build(h2::Frame& fr, const h2::Model& m, const h2::FrameIn& with, std::string& why) const;
    std::string WireSaid() const; // the view's line for the report: its model, its lines, what it took ("" none made)

    h2::FrameIn in;
    h2::FontSource fonts;
    h2::PictureList pictures; // the install's, then --picture's stand-ins over them
    std::string said;         // the report's lines: what was handed over, what did not read

    Host() = default;
    Host(const Host&) = delete;
    Host& operator=(const Host&) = delete;

  private:
    bool Voices(const Scene& s, std::string& why);
    bool HostPictures(const Scene& s, std::string& why);
    bool Equipment(const Scene& s, std::string& why);
    bool MotifTry(const Scene& s, std::string& why);

    h2::Look look;
    h2::SenseLook sense; // (the game's: its look is code, always handed in)
    h2::Patterns patterns;
    h2::BarLooks barLooks;
    archdress::Motif motifs[3]; // the shield's band, the hull's, the throttle
    std::string rolesSaid, picsSaid, equipSaid, patternsSaid;
    struct Wires; // (the target's: the last view made, what for, the models read)
    std::shared_ptr<Wires> wires;
};

// a scene's frame at its moment, the frames before it built in turn (--before's, the stand-in's since its edge, a timeline's),
// then the pad's commands over it
struct Drawn
{
    h2::Frame frame;
    h2::ModelPics models; // the threats' own models, its frame's (handed in with a sphere)
    h2::Model model; // as drawn: this screen, this moment
    h2::Focus focus;
    int W = 0, H = 0;
    double ms = 0;               // the frames up to the moment (report-only)
    unsigned long long news = 0; // their allocations
    std::string said;            // the report's lines on the pad and the stand-in
};
int Draw(const Scene& s, const Host& host, int W, int H, Drawn& d, std::string& why); // 0, else flbench core's exit code and `why`

// The decisions (tools\bench\decided_map.h): each element drawn with the decisions that approved it, then where every row of
// elements_map.tsv and core_map.tsv stands in this frame. `problems`: the rows the frame contradicts, named ("" none): also
// those of a look not handed in, unless the game's frame lacks it too (decided_map.h NotHanded) or --without names it, a
// frame with no decided element in it, unless its model says that it draws nothing (Scene::nothing), and an element drawn, or
// the head in it, with no pixel lit (raster.h LitBy; `light` false: not judged, that is each element drawn once more).
// Presence and light: not the colours, nor the place
struct Verdict
{
    std::string lines, problems;
    std::vector<std::string> drawn; // the elements drawn that a decision approved
    // the others of the renderer's elements, not in this frame: but those waiting for a look left out, and one that only keeps
    // its room (an @element line of elements_map.tsv) and has it; and the decisions' rows that are not in this scene
    std::vector<std::string> unseen;
    Space space; // what the parts cover of the screen (space.h)
};
Verdict Judged(const Scene& s, const Host& host, const Drawn& d, bool light = true);

// `flbench core --decisions <folder>` (decisions.cpp): every scene of the folder's scenes.tsv judged, a line each. `asked`: the
// command line's options of a scene, each with its value. 0, else flbench core's exit code (2: the list and the models stored
// there are not the same, a model; 5: a frame contradicts a decision or lacks what its scene must show) and `why`
int Decisions(const std::string& folder, const std::string& install, const std::vector<std::pair<int, int>>& sizes, const std::vector<std::string>& asked,
              std::string& why);

// what lies behind the HUD: black (empty), or the reference picture when it has this size
struct Behind
{
    std::vector<uint32_t> px;
    int W = 0, H = 0;
};
bool BehindOf(const Scene& s, int W, int H, Behind& b); // false: a reference of another size (black)

struct Title // the title word's own lists (--label)
{
    h2::Lists lists;
    h2::Atlas atlas;
};
std::vector<uint32_t> Paint(const Host& host, const h2::Frame& fr, int W, int H, const Behind& behind, const Title* title = nullptr);
// a part of a picture W px wide: x0, y0 to x1, y1 (inside it)
std::vector<uint32_t> CutOut(const std::vector<uint32_t>& px, int W, int x0, int y0, int x1, int y1);
} // namespace flight
