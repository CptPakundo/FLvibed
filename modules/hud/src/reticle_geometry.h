// The numbers the arch's solve is made of (reticle_view.cpp Solve and its helpers): the one geometry both the arch there and
// the flight HUD's arch (h2\h2_arch.cpp) are drawn on. A number that shapes the solve lives here, the arch's light and
// motion stay in reticle_view.cpp: the bench's Design place offers this file's constants as the arch's knobs. Lengths are
// fractions of the screen height H unless they say pixels.
#pragma once
#include "ui/tune.h"

namespace reticleview
{
// ---- the path (arch_a / arch_b, 19f's S3): an arc of one circle, its crown kArchB over the bottom edge (plus the crown
// solve's raise), meeting it kArchA each side of the middle; a squeezed arch gives up width first (its crown by fit ^ kFitH)
FLV_TUNE_F(kArchA, 0.3192f);
FLV_TUNE_F(kArchB, 0.0842f);
FLV_TUNE_F(kFitH, 0.5f);
// ---- across (each narrows with the arch's size)
FLV_TUNE_F(kShieldW, 0.015f);
FLV_TUNE_F(kHullW, 0.013f);
FLV_TUNE_F(kEnergyW, 0.010f);
FLV_TUNE_F(kGap, 0.0055f);   // between two bands (at least 3 px)
FLV_TUNE_F(kPad, 0.009f);    // the glass past the outermost band (at least 4 px)
FLV_TUNE_F(kCellGap, 0.12f); // the cut between two cells, of a cell
FLV_TUNE_F(kThick, 1.5f);    // arch_t: the cells this much thicker, inward, the crown raised by the solve
FLV_TUNE_F(kRimW, 0.0018f);  // the glass's rim (at least 1.5 px)
// ---- the ship circle at the crown (hub 1, hug19 1): its radius, its keep (+ 0.004 H, at least 3 px), the shield ring's outer edge
FLV_TUNE_F(kHubR, 0.0315f);
FLV_TUNE_F(kHubKeep, 0.004f);
FLV_TUNE_F(kHugR, 0.0285f);
// ---- the inner meter (its cells the hull band's half, over meter_span of its span, leaning by the chevron)
FLV_TUNE_F(kMeterW, 0.0095f);
FLV_TUNE_F(kMeterWide, 1.6f);
FLV_TUNE_F(kMeterIn, 0.006f);
FLV_TUNE_F(kMeterSpan, 0.75f);
FLV_TUNE_F(kChevron, 0.55f);
// ---- the row (row18, thr19 2, room19f): its baseline, the labels' size (at least 14 px), the moved row's keep (room19e_keep
// + room19g_ink px)
FLV_TUNE_F(kRowBase, 0.010f);
FLV_TUNE_F(kLabel, 0.024f);
FLV_TUNE_F(kMoveKeep, 0.004f);
FLV_TUNE_F(kMoveInk, 1.0f);
} // namespace reticleview
