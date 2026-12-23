// The navigation line's facts from the game (h2\h2_model.h NavLine): the one place that reads for it. The way itself is
// core\game\navway.h's, the autopilot's own plan as points.
// Two steps, apart: Step, in the frame's update and off the draw path, gathers what the way is planned from at its own pace
// (the bodies and the ship's abilities a few times a second, the lane when the waypoint changes); Read, in the draw, moves the line's
// beginning in the world with the ship as this picture has it (navway::Track, the route itself laid on a worker), puts the line in
// front of this frame's camera and asks what stands in front of it.
#pragma once
#include "h2/h2_travel.h"
#include "h2_gamefill.h"

#include <string>

namespace h2nav
{
// the frame's update, in flight with the travel look standing (`look`: where the line begins, how it glides; null: the line's
// state forgotten)
void Step(const h2::TravelLook* look, double t);
// the line at the clock `t`, into x.nav (empty when none is planned)
void Read(double t, h2gamefill::Reads& x);
// `hud2 core nav`: what the line is made of, its costs, and what a record measured (asking starts one, over two minutes after the
// last time asked); `reset`: its counts start again after
std::string Say(bool reset = false);
// HUD 2 off: the line and its waiting route let go; module shutdown: the routes' worker ended (a route took 11-25 ms
// measured, 94 at the most: laid off the game's thread)
void Drop();
void Shutdown();
} // namespace h2nav
