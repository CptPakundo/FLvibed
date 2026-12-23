// The head of who speaks to the player (decided.tsv comm.talkinghead, comm.look.*: OW 1274, 1277, 1338): one painter of it,
// used by the spoken line's box (its left end) and by the head alone where no line is drawn (both the edges kind's,
// h2_edges.h kEdgeSpoken, kEdgeHead), in one of two forms, the look's choice (looks\edges.tsv `set head_form`):
//   game   "C1": the head and the plate behind it in the game's own colours, only the outline round them HoloHUD's
//   light  "B2": a free bust of light, medium, no box: the base's calm blue whatever the situation or the house (the picture
//          he approved), scan rows, its foot and its sides fading out, a soft emitter under it, blended over its own
//          silhouette so it reads over a bright scene
// The picture is a texture the HOST owns, made anew each frame (the game has the game draw it: modules\hud\src\h2_head.cpp; the bench
// hands a still): never in the atlas. Its quads are the element's host list (h2_frame.h ElementOut::host), one draw after
// the inks. Every host texture is PREMULTIPLIED (its colour already times its alpha; drawn ONE / INVSRCALPHA), in the form
// h2_headform.h HeadTexel says, so the two forms are one path to every back end.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_elements.h"
#include "h2_headform.h"

#include <cstdint>
#include <string>

namespace h2
{
struct Comm;
struct Ctx;
struct LifeNow;
class Painter;
// a soft oval at (cx, cy), radii rx ry, in family `fam`: alpha `a` out to `core` of its radii, a x 0.4 half way from there to
// the rim, 0 at the rim (no outline, no box); `n` sides. The head's emitter, the subtitles' spoken word (h2_subs.cpp)
void SoftOval(Painter& p, float cx, float cy, float rx, float ry, int fam, float a, float core, int n, std::vector<V>& into);
// the room under the head its form asks (the emitter), px
float HeadRoom(const HeadLook& k, float u);
// The light left of what goes out at the top of the screen `since` seconds ago (built: the subtitles' slide, kTalkOutS, even;
// at once when nothing may move: the light's moment, h2_life.h LifeNow::moves): the spoken line after its time, and the head
// after the game closed its window ("Fade out first": OW 10 Dec; HeadLight, 1 while it stands, 0: no head is shown). The
// game's fill keeps a closed window's head for kTalkOutS whatever the motion; the elements hide one whose light is 0
constexpr float kTalkOutS = 0.25f;
float TalkOut(float since, const LifeNow& life);
// The light of a line said `age` seconds ago as it comes (the side chat's and the spoken line's, h2_edges.cpp LightOf): up over
// kTalkInS, at once when nothing may move
constexpr float kTalkInS = 0.125f;
float TalkIn(float age, const LifeNow& life);
float HeadLight(const Comm& c, const LifeNow& life); // (in a line's drawer; the head alone goes by its element's, h2_elements.h FadeRow)
// WHOSE THE FACE IS: the game's window goes on with a voice whose words another speaker's line has taken the place of (his own has no face: a
// station's). A face belongs to its line, so it goes with it, and does not come back alone once the other's words are over: only with a line that
// has one, or as the game opens its window anew. No line known (the subtitles off): the face alone, as the game shows it
struct HeadOwner
{
    bool lost = false;
    // the face of the line now said (Comm::face), the one before it, and whether what stands may still be that one's
    uint32_t face = 0, last = 0;
    bool waits = false, lined = false; // (`lined`: `face` is a line's, not one that stood with none)
    std::wstring who, text;
    // `now`: whose face the game's window shows. A face and its line come in either order, some frames apart: one that comes while another's
    // line is still said waits for its own words (the last one's stands as it was), and one that was there before the line gives way to the next
    bool Shows(bool stands, const ChatLine* line, uint32_t now);
};
// the rows of a head `side` px high that stand now (the light form's opening), by the raster's period; -1: all
int HeadRows(const HeadLook& k, const Comm& c, const LifeNow& life, float side, int period);
// the head `side` px square at (x0, y0) at a light `a`: into its element's lists and host list (the kept block's paint)
void PaintHead(Ctx& c, const HeadLook& k, int picture, float x0, float y0, float side, float a);
// how much of its host list is drawn this frame: `rows` of HeadRows (each paint: nothing made again)
void OpenHead(Ctx& c, float y0, int rows);
} // namespace h2
