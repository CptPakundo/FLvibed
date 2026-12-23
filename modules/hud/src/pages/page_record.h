// FLvibed - the pages' scene recorder (audit 296_ RF2; the test verb `page scene`): a HUD 2 page view's frame as the design bench
// draws it again (page_scene.h: the scene, flpage/0, and beside it the view's slice of the pass, fldl/0). Host code, outside the
// game-free core: it copies what pagerun::Draw hands the view and takes the kit's pass around the view's call. Off (the default)
// pagerun::Draw tests one flag per frame and nothing of this file runs; on, the view draws exactly as without it (the kit's clock
// answers as it would, its recorder only adds records) and only the writing costs time.
#pragma once
#include "page_view.h"

#include <iosfwd>
#include <string>

namespace pagerec
{
extern bool g_on; // a recording is armed: pagerun::Draw's one test per frame
inline bool On() { return g_on; }

// `page scene <n> <folder> [<name>]`: the next n frames of the standing page (1..200); `page scene auto <folder> [<name>]`: as the
// pages stand, a scene of each page, mode, form and screen size when it has stood 0.5 s, again every 3 s while it stands, at most
// 3 of each; `page scene off`; bare: the state. Files <name>_<page>[_m<mode>]_<W>x<H>_<pad|kbm>_<k>.flpage.json and .fldl.json.
// `page scene take <folder> <stem> [walk=<w> step=<s> run=<r> target=<t> save=<f>]` (bench U4, audit 306_: the walks' form): the
// standing page's next view as <stem>.flpage.json + .fldl.json, the walk's fields in the scene's head beside the game's (build,
// its source state, the exe's size and hash, the time, the schema ids); answered at once "no view (<page>)" when the standing
// page (`standing`: pagerun's open page with a view, null none) records no scene; the bare state's take= says pending, written,
// skipped (the keyboard lane shared with the chat line), failed or none. A take records only the surface it named (another
// view drawn in the same frame is not taken for it). What a take names: `page=<id>` when that surface drew in this frame or the
// last (Stands, Frame) or is the standing page; else a Modal surface that drew so (a dialog), else the standing page, else a
// Surface that did (the full-screen nav map's furniture). A Named surface (the NeuroNet strip) is taken only by its page=.
std::string Command(std::istream& in, const char* standing);
// Around the standing page's view in pagerun::Draw: what it is given (after its Prepare), then what it gave back.
void Before(const char* page, const page::ViewIn& in, const void* model, const page::PageState& state);
void After(const page::ViewOut& out);
// A surface outside pagerun's open page drew this frame under `id` (a WithModel id, page_scene.h; a literal): what a take names
// (Command). Recorder off or on, one store per frame.
enum class Rank
{
    Named,   // taken only when the take names it (page=): the strip beside the page
    Surface, // taken when no page stands: the nav map's furniture
    Modal,   // taken over any page: a dialog
};
void Stands(const char* id, Rank rank);
// Once a frame, from HUD 2's skin's frame (hud2_entry.cpp): the frames Stands counts in.
void Frame();
// A take armed for the surface `id`: the surfaces outside pagerun's open page record only then (the counted and auto forms
// stay the open page's: one view a frame, as they count).
bool Wants(const char* id);
// Between the view and After: the model again (a surface whose model gains what the drawing answered: the nav map's click box).
void Amend(const void* model);
} // namespace pagerec
