// FLvibed - hostile / neutral / friendly: the game's own band, asked here by everything that shows or acts on it.
// The game has one number, +-0.6, at every place that matters (code read 9 Dec 2026; docs\game\combat.md "Hostile, neutral,
// friendly"): the HUD's colours, the client's own tests, the enemy keys and the NPC pilots' choice of whom to fight. An attitude is one way: the object's towards the player. No includes: host-free code uses it.
#pragma once

namespace attitude
{
enum class Stand : int // (exe::AttitudeBand's own answers)
{
    Hostile = -1,
    Neutral = 0,
    Friendly = 1
};
constexpr float kBand = 0.6f; // (for a page that shows the line itself; a question asks Of, Hostile or Friendly)
constexpr Stand Of(float att) // (no number: neutral, as the game's)
{
    return att <= -kBand ? Stand::Hostile : att >= kBand ? Stand::Friendly : Stand::Neutral;
}
constexpr bool Hostile(float att) { return Of(att) == Stand::Hostile; }
constexpr bool Friendly(float att) { return Of(att) == Stand::Friendly; }
} // namespace attitude
