// `flbench core`'s report lines on a frame as a whole (its elements' own: h2_frame.h Frame::Report).
#pragma once
#include "../../../modules/hud/src/h2/h2_frame.h"
#include "../../../modules/hud/src/h2/h2_house.h"

#include <string>

namespace flight
{
// the whole-HUD look's line (h2_hudlook.h; the hudlook lane's pictures): the situation the frames wear and the heats, the
// lit outlines drawn (panels, plates, chips, button faces: Painter::outlines, per element), and the share of the screen
// the shown boxes cover (their union, the arch apart; the screen-wide kinds - navigation line, middle, travel - left out)
std::string HudLine(const h2::Frame& fr, int W, int H);
// the draws by layer (the kept runs, the live draw, a host texture's draw): the report's plan line
std::string PlanLine(const h2::Frame& fr);
// the house's type scale and its smallest text beside the base's ("" the base)
std::string HouseTypeLine(const h2::Frame& fr, const h2::HouseSet* houses, const std::string& house, const h2::FontSource& fonts);
} // namespace flight
