// HUD 2's dry plan (h2_frame.h Frame::plan) drawn into a picture: the bench's twin of a Direct3D 8 fixed-function back end
// (core\game\render_blocks.cpp). Per layer in order, each draw's triangles, the atlas sampled bilinear and clamped, MODULATE,
// blending SRCALPHA / ONE where the layer adds, else SRCALPHA / INVSRCALPHA, the top-left rule on shared edges, the target
// clamped after each triangle as an 8-bit one is; the wash-out pass (h2_wash.h Wash) first, by the states its method names.
#pragma once
#include "../../../modules/hud/src/h2/h2_frame.h"
#include "../../../modules/hud/src/h2/h2_modelpics.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace flight
{
struct Image
{
    int W = 0, H = 0;
    std::vector<float> px; // r g b, 0..1
};
// the host's pictures (FrameIn::pictures): what a draw with a host texture (Draw::tex) binds
using Pictures = std::vector<std::pair<int, h2::Picture>>;

// lists drawn whole, layer by layer, with their own atlas (the --label word, a study's parts) and, for the layer kLModel, the threats'
// models' texture
void ExecuteLists(const h2::Lists& l, const h2::Atlas& at, Image& im, const h2::ModelSheet* models = nullptr);
// the frame drawn over the backdrop (black when none of this size), then the title word's lists when given
std::vector<uint32_t> Render(const h2::Frame& fr, int W, int H, const std::vector<uint32_t>& back, int bw, int bh, const Pictures* host = nullptr,
                             const h2::Lists* title = nullptr, const h2::Atlas* titleAtlas = nullptr);
// The light an element gives: its own triangles of every draw, alone on black, the pixels at kLitAt or more in a channel (one
// drawn black, or at no alpha, lights none); `host` those of its host texture (the speaker's head), alone too. A panel coming or
// going draws its own triangles at a share of their light (ElementOut::light): its pixels are held to that share of kLitAt, so
// the first frame of a panel that comes in is lit and one drawn black is not, at any moment of either
constexpr float kLitAt = 0.25f;
struct Lit
{
    size_t own = 0, host = 0;
    float light = 1; // the share `own` was held to
};
Lit LitBy(const h2::Frame& fr, int element, int W, int H, const Pictures* host);
// the same element's picture alone on black, its host texture left out
Image Alone(const h2::Frame& fr, int element, int W, int H, const Pictures* host);
} // namespace flight
