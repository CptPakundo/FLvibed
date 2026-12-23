// `flbench core`'s studies of a frame as drawn, one file each: a panel's content against its outline (insets.cpp), the edge
// arrow turned once round (arrow_sweep.cpp). Bench-only: nothing here is HUD 2's.
#pragma once
#include "raster.h"

#include "../../../modules/hud/src/h2/h2_frame.h"
#include "../../../modules/hud/src/h2/h2_travel.h"

#include <cstdint>
#include <string>
#include <vector>

namespace flight
{
struct Box // px
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};

// (`undone`: what was asked and not done, added to, "<what>; ": the run fails with it)

// ---- insets.cpp: the report's lines; `maskPng` the ink's picture ("" none)
std::string Insets(const h2::Frame& fr, int W, int H, const h2::FontSource& fonts, const Pictures* host, const std::string& maskPng, std::string& undone);
// the area a box and a placed element share (px2): the element's box, or its circle (the arch's outline for placing)
double SharedArea(const Box& a, const h2::ElementOut& e);

// ---- arrow_sweep.cpp: its frames into `dir`, the report; `look` the travel element's (its rule, its arrow's sizes); `placed`
// the frames in which the arrow had a place (none: the sweep checked nothing, the run fails)
std::string EdgeArrowSweepFrames(const h2::TravelLook& look, int& placed,const h2::Frame& fr, const std::vector<uint32_t>& base, int W, int H, int n, const std::wstring& name,
                                 const std::wstring& range, bool hostile, const h2::FontSource& fonts, float u, float b, float captionY, Box title,
                                 const std::string& dir, std::string& undone);

// ---- subtitle_study.cpp: the subtitles in HUD 2's look, a DESIGN STUDY (the maintainer's card of 12 Dec, OW 1832; not in the
// game): the lines, their rows, pages and times as the subtitles module laid them out in a world (`spec`), drawn over the frame
// with HUD 2's type, light and motion, `box` false bare, true in the house's panel; frames f0000.png.. into `dir`; the report
std::string SubtitleStudyFrames(const std::string& spec, bool box, const h2::Frame& fr, const std::vector<uint32_t>& base, int W, int H,
                                const h2::FontSource& fonts, float b, const std::string& dir, int& frames, std::string& undone);

// ---- icon_study.cpp: the game's button pictures over their names as HUD 2's icon cells (h2\h2_iconcell.h), a DESIGN STUDY
// (the maintainer, 12 Dec 19:22 and 22:42; the mode bar and the pad's LB items draw them, the Neural Net's five not yet): its picture
// over the frame (`base`) into `dir`; the report
std::string IconStudyPictures(const std::string& dir, const h2::Frame& fr, const h2::Model& m, const h2::FrameIn& in, const std::vector<uint32_t>& base, int W, int H,
                              const h2::FontSource& fonts, std::string& undone);

// ---- models_sheet.cpp: `flbench models`, an install's models drawn small (h2_modelcell.h); its exit code
int ModelsMain(int argc, char** argv);
// ---- icons_report.cpp: `flbench icons`, the game's button pictures as HUD 2's one reader reads them (h2_picread.h GameIcon)
int IconsMain(int argc, char** argv);
} // namespace flight
