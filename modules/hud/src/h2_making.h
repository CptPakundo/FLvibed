// HUD 2's frame made off the game's thread (h2_game.cpp draws it). A frame that is new, or whose setup changed (h2\h2_frame.h
// MadeFor: the screen, the layout, the house), makes nearly every block again - its letters rastered, its paths cut - which is
// tens of ms, seconds on a first run. The looks worker builds it (archlook.h Read), on its own copies of the model and the
// looks; the HUD shows when it is back, and the game's thread then makes only what the facts changed since.
#pragma once
#include "h2/h2_barlook.h"
#include "h2/h2_frame.h"
#include "h2/h2_input.h"
#include "h2/h2_model.h"
#include "h2/h2_pattern.h"
#include "h2_blocks.h"

#include "game/render_blocks.h"
#include "ui/hud2_kit.h" // LettersAsk

#include <atomic>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace h2game
{
using Pictures = std::vector<std::pair<int, h2::Picture>>; // (h2_pics.h Frame)
// One frame being made. What `in` points to beside these copies (the fonts, the houses, the decided looks) is never written
// again while a worker runs. They stay as long as the frame, which may keep pointers into them.
// A FLIGHT'S FRAME BEGINS WITH THE LETTERS OF EVERY SITUATION, whatever brought it here (a load, the HUD switched on in the
// middle of a fight, another house or size): they are made first, in a frame nobody sees (`before`: h2_ahead.h Every) - the one
// made while the game loaded when it fits, else the frame that stood so far, whose atlas goes on - and the frame to show is a
// new one that takes its atlas and light map.
struct Making
{
    h2::Model m;
    h2::Focus focus;
    h2::Patterns patterns;
    h2::BarLooks barLooks; // (its pictures shared, never written again)
    Pictures pictures;
    std::shared_ptr<const void> looks; // (the parts' looks, the caller's type)
    h2::FrameIn in;
    std::unique_ptr<h2::Frame> frame;  // asked: the one that stood so far (null: none); done: the one made
    std::unique_ptr<h2::Frame> before; // done: the one whose atlas and light map it took (null: none), gone from it
    std::shared_ptr<Making> ahead;     // asked: the one made while the game loaded (null: none)
    hud2kit::LettersAsk kit;           // asked: the letters the draw kit has in use, made in the frame's type too
    bool lettersOnly = false;          // (such a one itself: `m` says the screen, the house, the size and the ship alone)
    bool built = false;
    std::string why, lettersWhy;       // (lettersWhy: why the letters of every situation are not all there; "": they are)
    double ms = 0;
    std::atomic<bool> done{false}; // set last: until then only the worker touches the rest
};
// `k`, filled, asked of the worker; null: it takes none (archlook.h DoesNotWork)
std::shared_ptr<Making> Make(std::shared_ptr<Making> k);

// THE ATLAS MADE AHEAD, while the game loads (h2_game.cpp LoadStep): the letters alone (Making::lettersOnly), sent to the card
// with nothing seen; the first flight's frame takes them.
struct Ahead
{
    std::shared_ptr<Making> made;
    bool asked = false, sent = false; // (asked: once a flight, also when the worker takes none)
};
// it is back: its atlas onto the card, every run at light 0, and the blocks' stamps from there on new ones
void AheadSend(Ahead& a, renderblocks::Gpu& gpu, h2blocks::Lists& lists, void* device, int sw, int sh);
// the blocks' stamps from here on new ones, whatever the card holds under those so far (another frame's blocks)
inline void NewLists(h2blocks::Lists& lists)
{
    const uint32_t next = lists.stampNext;
    lists = h2blocks::Lists(), lists.stampNext = next;
}
} // namespace h2game
