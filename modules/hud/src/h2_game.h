// HUD 2's flight HUD in the game (HUD2CORE, plan_050 unit 5): h2_reads.cpp fills the
// model each frame and hud2.cpp hands it here; the renderer (h2\h2_frame.h) builds the frame and its plan is drawn
// with the game's device through core\game\render_blocks.h (kept blocks in MANAGED buffers, the changed words sent, the
// renderer's atlas a MANAGED texture). Input facts leave as actions through h2\h2_input.h: a press (the keyboard form's
// hotspots: the list's rows recorded as hud2_click.cpp's row slots, their subjects captured when recorded; the TEST verb's
// point) or a pad command (the TEST verb; no pad button is bound to it), performed here - "target this" = space::SetTarget,
// answered done or refused. Nothing here hides the game's HUD (hudvis.h stays the adapter's, hud2.cpp).
#pragma once
#include "game/render_blocks.h" // (Cut)
#include "h2/h2_actions.h"
#include "h2/h2_model.h"
#include "h2/h2_sense.h"
#include "ui/hudspot.h"
#include "ui/lbmod.h" // (GoalBox)
#include "ui/hud_door.h" // (Look)

#include <string>

namespace h2
{
struct TravelLook;
}
namespace h2game
{
// One frame drawn (inside the game's scene): false and why when the model is refused, nothing is shown or the device refused
// this frame; false too while the looks worker makes the first one, or one for another screen, house or layout (h2_game.cpp
// Making): nothing is drawn until it is there
bool Draw(void* device, int sw, int sh, const h2::Model& m, std::string& why);
// A page or a menu was drawn in the frame before and may still be on its way out: its pass draws on, with none, until it is gone
bool WindowsLeave();
// They are gone at once: what they stood over went in the dark (a room, a base), and their way out would light it up again
void WindowsGone();
// The in-world list on the world pass's return, before this frame's Draw (hud2.cpp WorldDone): the
// threat sphere's hoops of the frame drawn last, posed for this frame's camera and tested against the world's depth, so the own
// ship's hull hides their far half (OW 1894; h2_sphere.cpp SphereWorld, render_blocks.h DrawWorld). False, nothing drawn: this
// frame's Draw draws them over the ship (`hud2 core status` says why; the log once where the hook or the depth is missing)
bool WorldPass(void* device);
// A load's frame (hud2_entry.cpp LoadDraw; a docked one, AheadStep alone: h2_dockdoor.cpp Ahead): the worker reads what the first flown frame needs - the
// parts' looks, the houses and their typefaces, the install's tables and the ship's house - so that it stands with the flight
void LoadStep();
void AheadStep();
// The boxes of one kind of the last frame drawn (a target's: the list's rows; a maneuver's: its row's), in drawing order (at
// most `max`): their pixels and subjects; captured for Click
struct Box
{
    float x0, y0, x1, y1;
    uint32_t subject;
};
int Boxes(h2::ActionKind kind, Box* out, int max);
// The next frame is in the making (a new size of the screen: up to two seconds), and not for so long that its maker counts as stuck
bool Waits();
// A window's piece under a point (px) of the last frame drawn (h2\h2_window.h WinPart); false: none there
bool WindowAt(float x, float y, h2::WinHit& out);
// THE POINTER AT REST, one rule for every screen (the docked pages' presses and lights, every tab row's PointTabs): with the pad in use and
// no pad cursor shown, the pointer points at nothing (every press is the row's in hand). `g_padCursor`: the pad's cursor is shown on a
// page - it points, A is its click - written by the page that shows it (h2_dockinput.cpp PagePad, h2_dockmap.cpp)
inline bool g_padCursor = false;
inline bool PointerRests(bool pad) { return pad && !g_padCursor; }
// ... and what the pointer is on now: the window's piece under the mouse on the last frame drawn (WindowAt), none if nothing is there
h2::WinHit PointedNow();
// ... the box of such a piece of the list or card `at`, its own `index` (-1: the first), of the window `window` (-1: the first that has it);
// its subject says the rest
bool WindowBox(int part, int at, int index, Box& out, int window = -1);
// The panels of the windows drawn in the last frame (px; at most `max`): each list and card of a window of panes, the whole of a Window::solid,
// what can be pressed of any other
int WindowPanels(Box* out, int max);
// The pixels one unit of the windows had in the last frame drawn (h2_elements.h UnitFor); 0: none was
float WindowUnit();
// The light the window with this part had in the last frame drawn, 0 none (what the game draws into a pane waits for its panel)
float WindowLight(int part, int at, int index);
// The ground of each free pane that is a panel (h2\h2_window.h WinPane::ground) of the last frame drawn, for the pass under the game's own 3D:
// its outline in its look's shape, n points as x, y (px), and its window's light (it comes in with its panel). `mods`: those of ModFrames alone
void Grounds(void (*draw)(const float* xy, int n, float light), bool mods = false);
// A MOD'S OWN WINDOW BESIDE OURS (core\game\screens\modwindows.h Panels). Its controls are the game's, drawn after our ground (Grounds) and
// before our pages. So each panel of one that takes presses is a window of the model, last of them, whose outline alone is drawn; and the
// frame is cut away inside it (ModCuts), where a window of ours is drawn. No row left for one: cut away without the outline.
// Then, the last step of every frame's windows, every tab row under the pointer by the one rule (h2\h2_winkit.h PointTabs).
void ModFrames(h2::Model& m);
// A mod's button's plate, in the look the last frame drew (OW 2454 "Our plates"): its frame family's two ends, its ground (Look::dark, or
// Dark Mode's black groundRgb), a key chip's fill share (Look::chipFill), its line's share (Dark Mode's thin edge, else whole). False: no
// frame of ours stands round a mod's window now (as Grounds' mods), so no plate: the mod's own drawing alone
struct ModPlateInk
{
    uint32_t frame = 0, frame2 = 0, ground = 0;
    float fill = 0, line = 1;
    bool dark = false;
    // the one plate (h2\h2_plate.h): the windows' look's accents (1: drawn over today's plate, 0: today's plate alone), the unit and the
    // white (h2_game.cpp ModPlateLook); the edge of the one in hand, its colour and how wide (h2_winkit.h WinPlateFor, PlateEdgePx)
    int plate = 0;
    float u = 1;
    uint32_t white = 0, inkDark = 0, hand = 0;
    float handEdge = 1, glow = 1; // (... and the player's glow, Look::glowK)
};
// TEST ONLY (`hud2 core dock plate <n> [kind <k>]`, h2_docktest.cpp): the one plate's accents over the look file's, for a picture
// (a before / after pair: 0 today's plate alone, 1 with the accents); under 0: the look file's number
inline int g_testPlate = -1;
inline int g_testPlateKind = -1; // (`plate <n> kind <k>`: a caught window's controls drawn as that kind whatever they say: the fallback's picture)
bool ModPlateLook(ModPlateInk& out);
// What the look the last frame drew gives to what HUD 2 does not draw itself (a mod's words, windowtext.h ModLetters; the draw kit's tags,
// names and lines over the map and the pages, skinkit.h Wear): its type's key ("" the base face) and how large that type stands for the base's
// size (h2::Atlas::TypeScale), its word colour, and its small plate (the tooltip's: h2\h2_edges.cpp kEdgeTip) - its line's colour and share, its
// ground. False: none drawn yet
struct WornLook
{
    std::string type;
    float scale = 1, line = 1;
    uint32_t white = 0, frame = 0, ground = 0;
};
bool LookWorn(WornLook& out);
// ... and that plate's outline round a box, in the unit `u`: n points as x, y (px); none before the first frame
std::vector<float> PlateOutline(float x0, float y0, float x1, float y1, float u);
std::vector<renderblocks::Cut> ModCuts(); // (px, the outlines as the last Build has them; without one the whole panel)
// The last built frame's box of the element of `kind` (h2\h2_elements.h ElKind) as SHARES of its screen (x of W, y of H),
// when it was shown; false: not shown, not built, or no frame yet. For the HUD bus (hud2.cpp Publish):
// the subtitles' chat and dialogue keep off what it draws
bool ElementShare(int kind, Box& out);
// ... of one element by its row's id (h2_elements.cpp): the speedrun timer keeps under the top right column
bool RowShare(const char* row, Box& out);
// The layout's one gap (px) between an element and the screen's edges, on a screen H high (layout.tsv edge_gap); false: no layout read
bool EdgeGap(float H, float& gap);
// ... where it stands for who tells the player of it (h2_where.cpp): in calm too, closed or with nothing in it now. False: no such element in the
// last frame drawn; `out` None: the player turned it off
bool SpotOf(const char* row, hudspot::Spot& out);
// ... whether the last Draw's frame had no room for it (h2\h2_frame.h ElementOut::noRoom); false: shown, hidden for another reason,
// or that Draw was refused
bool NoRoom(const char* row);
// ... where what stands on that element stands (h2\h2_frame.h ElementOut::base), shown or not: the chat band over the list
bool BaseShare(const char* row, Box& out);
// ... whether the pointer stood on it in calm (h2\h2_frame.h ElementOut::hovered)
bool Hovered(const char* row);
// A click on box k of the last Boxes of `kind`: its captured subject through the boundary; a line saying the answer
std::string Click(const h2::Model& m, h2::ActionKind kind, int k);
// Input facts handed in (the TEST verb): each action made and its answer, a line each
std::string Input(const h2::Model& m, const h2::InputEvents& ev);

// ---- the looks and what stands (every approved part, no switch of its own)
// The parts whose look is data: the approved look of each, shipped in EXE\FLvibed\looks\ (modules\hud\data\looks\*.tsv, the
// look each h2 header names as its default), read once each time HUD 2 goes on. A file missing or refused leaves that part
// off - nothing of it drawn, its game piece back - said in the log and by `hud2 core status`. Not data: the whole-HUD look
// (h2_hudlook.h), the data-unknown stand-in (h2_standin.h), the meters' patterns, the key chips' shapes, the
// weapons box (h2_panels_weapons.cpp), the sensor-range cue (h2_sense.h). (The edge room is the layout's since 12 Dec 2026:
// layout.tsv `set <key> edge_gap`, h2_elements.h EdgeGapPx.)
enum Part
{
    kPartMiddle, // the cursor, the crosshair block, the lead marks (h2_middle.h)
    kPartTravel, // the target's stack, the edge arrows, the navigation line (h2_travel.h)
    kPartLb,     // the pad's LB layer, ENEMIES NEARBY, the picker, the goal panel (h2_lb.h)
    kPartEdges,  // the Neural Net panel, warnings, notices, prompts, side chat, spoken line (h2_edges.h)
    kPartArch,   // the arch's state slot, cruise seconds and DISRUPTED, ITEM LOST, the sweep (h2_arch12.h)
    kPartSphere, // the threat sphere (h2_sphere.h); stands only with the edges' look too (its warnings' beat)
    kPartWindows, // the docked pages, the menus, the pop-ups (h2_winlook.h)
    kPartItems,   // the items' pictures (h2_itemlook.h); off: none is drawn, a supply says its word
    kPartShips,   // the live ships' pictures (h2_shipcell.h); off: none is made
    kPartDamage,  // how a part that takes damage looks (h2_damage.h); off: its health in per cent alone, a destroyed one red and crossed out at once
    kPartLayout,  // where every element stands (h2_elements.h Layout); off: no part stands - the new HUD stays off, the game's
                  // own HUD stays (StoodDown), the status says the line
    kParts
};
// `part`'s look is read (-1: a part with none) and the element `row` (h2_elements.cpp's id; null: none asked) is not off. An
// element that fails kFaultFrames shown frames running is off until the HUD is given back: logged once, said by the status,
// not tried again meanwhile; the others go on drawing. The adapter gives its game piece back (hud2.cpp kCarried).
bool Stands(int part, const char* row);
const h2::TravelLook& TravelLookOn(); // the travel look worn (asked only while its part stands: Stands)
constexpr const char* kHeadDraw = "head"; // ... no element: the game's draw of the speaker's head (h2_head.h), off the same way
constexpr const char* kManRead = "maneuver bar"; // ... the read of the game's maneuver bar (h2_manfill.h), off the same way
void ReadNote(const char* name, bool ok, const std::string& why); // (one frame's answer of such a read)
// The whole frame refused that long (the model, the device), or the layout file read and refused or missing, or without the
// look of the key the game draws (kPartLayout; h2_game.cpp kLayoutKey):
// every game piece back until a frame draws again
bool StoodDown();
// The last Draw drew the middle's cursor (its look read, its element shown and not failed, the aim's place known): the adapter
// hides the game's own cursor and lead crosses only then (hud2.cpp MiddleNative; fails closed: false on any refusal)
bool MiddleDrew();
// The last Draw drew the travel element (it stands with nothing to mark too): the adapter hides the game's bracket, words, hats, arrows
// and small boxes only then (hud2.cpp RenderUnderHud); false on any refusal, so they come back the frame after ours do not draw; under a menu
// the last flight frame's answer stands
bool TravelDrew();
// The last Draw drew the box the player types into: the chat line's own view stands down only then (hud2.cpp TakeTyped)
bool TypingDrew();
// The next Draw shows every element as it stands: nothing fades in or out, no box glides (the HUD hidden or shown again)
void AtOnce();
// what the last Draw drew that says an event a Neural Net line says too (hud2.cpp ShowsNow): the Neural Net panel's
// RADIATION row, TRACTOR ACTIVE in its info row, the arch's SHIELDS DOWN (h2_arch.cpp ArchDrewDown)
bool NnRadiationDrew();
bool TractorActiveDrew();
int NnModsDrew(); // its rows of mods' own alerts; asked once a frame, 0 from then on until the next Draw (no Draw: none)
bool ShieldsDownDrew();
// The last Draw drew the subtitles (the element `subs` shown and not failed): the adapter tells the Subtitles module only then
// (core\ui\subsbox.h Drew; fails closed: false on any refusal, and the module draws its own look)
bool SubsDrew();
// The last Draw had its frame built (made for its model's place, screen and house: the next one draws without waiting for
// the worker), whether or not anything was shown
bool Standing();
// ... and the device took it: what WindowBox tells is on the screen now, not the frame before's while this one is in the making
bool OnScreen();
// the last Draw drew the pad's picker / goal panel (published as core\ui\lbmod.h drawn: the old ones stand down), and the
// chord set the LB layer carries hints for (lbmod::ChordSetNow: the maintainer's map, 9 Dec; 0: the layer is off, the wheel)
bool LbPickerDrew();
bool LbGoalsDrew();
bool GroupsDrew(); // (the weapon groups' editor, in the weapons box's drawer: core\ui\padboxes.h)
int LbGoalBoxes(lbmod::GoalBox* out, int max); // (where the mouse can press that panel: lbmod::HudGoalBoxes)
int LbChordSet();

// ---- TEST ONLY (the verbs: hud2.cpp Command lists them all)
// `hud2 core look <middle|travel|lb|edges|arch|sphere|windows|items|ships|damage|layout> <file.tsv> [key] | default`: a part in another look than the shipped one
// (a design picture), and back
std::string SetLook(const std::string& part, const std::string& file, const std::string& key);
// `hud2 core fail <row,row...> | off`: those elements fail from the next frame on (the rule of Stands, seen); off: all tried again
std::string StageFail(const std::string& rows);
// `hud2 core facts <file> | off`: facts laid over the model each flight frame (h2\h2_text.h Overlay); "": how it stands
std::string SetFacts(const std::string& file);
std::string HudNowReply(bool reset);                       // the whole-HUD look's colours of the last frame (reset: its clock forgets)
std::string StageHit(float share, int band, bool placed);  // one fall staged into the next frame (placed: its attacker known)
std::string SetSitRule(float fightHold, float threatHold); // the situation rule's holds (h2_situation.h SitRule)
std::string StageDisrupt(float seconds);                   // a cruise disruption's run-down staged on the arch
// `hud2 sense state|forget`: the sensor-range rule's carry and cue; the known set emptied (a staged arrival tells again;
// never an event of its own)
std::string SenseSay(const std::string& verb);

// The house the frame wears (the given's house; h2\h2_shiphouse.h), set in `m` after its fill each frame: the setting
// hud_house (coreframe::opts.hudHouse) over the automatic pick, which the looks worker (archlook.h ShipHouse) makes from the
// flown ship's nickname once per ship, asked with the patterns' key. The pick is kept by the ship's archetype id for the
// session (a give-back keeps it: no flip to the base and back); until the worker first answers for a ship, and for a
// setting that is not auto, nothing is asked. `hud2 core status` says the house and why.
// `baseOwner`: a docked page's, the reputation group that owns the base: that faction's house in place of the ship's
// (archlook.h FactionHouse; "": the base's owner not known, the base look)
void HouseFill(h2::Model& m, const std::string* baseOwner = nullptr);
// The looks the setting can name, for its row in the options (views.h SkinView): every house file read, by the name the installed game has for it
// (h2_house.h HouseRow::gameName), else by its own; none before the worker has read them (they are asked for here)
void LooksOffered(std::vector<huddoor::Look>& out);
// ... the same pick for one thing of a page that wears a look of its own (the bar's people, each in its faction's: the maintainer, 19 Dec
// 2026, OW 2269): the house of `group` (a reputation group's nickname, lower case), or of the player's `ship` where `group` is null; "" the base
std::string HouseOf(uint32_t ship, const std::string* group);
// HUD 2's own rules over the frame's facts (h2\h2_rules.h, the bench's one call too): the situation (calm, danger, combat),
// something good and each warning's time held, their carry kept here (Forget); set in `m` after its fill each frame (the
// staged facts laid over it first and standing), before the sensor cue and HouseFill. `hud2 core status` says the situation and why.
void RulesFill(h2::Model& m);
// The sensor-range cue (h2\h2_sense.h, decided 9 Dec 11:34: the bare list row and the bracket).
// What this frame's reads need: true on the rule's beat (every object, SenseStep's set); else only the cue's subject
// (`subject`, 0 none: nothing) - its place for the bracket
bool SenseWants(double t, uint32_t& subject);
// one frame of the sensor-range rule from the adapter's reads (`in`), after RulesFill: the cue into m.sense (what
// the list shows of it in calm: h2\h2_sense.h, the calm layer)
void SenseFill(h2::Model& m, const h2::SenseIn& in);
// The situation's and the sensor rule's carries forgotten (a give-back); `flight`: the flight is over (a base, a menu, a load;
// h2_reads.cpp CoreForget), each warning's start and the frame kept aside under a page too
void Forget(bool flight = false);
// ... the flight is over by a load: the frame that stands, if it is a flight's, is made anew before the next one's first (all its elements keep over frames goes)
void FlightLoaded();
// `hud2 core status`: the last frame's elements, its cost, the device's counts, the boxes and the last answers
std::string Status();
// `hud2 core trace <frames> [models] | status | save <file.tsv>` (TEST ONLY, default off): the next frames' cost lines - each
// step's us, the thread's own us in them (own_us: less than core_us where the PC ran something else), the font rasters, and what the frame made (the bench's frame line, tools\bench\h2time.h kFrameHeader: sent,
// lookups, the atlas's repaints and height, the device's layouts, block writes and uploads, the blocks made) - and with
// `models` each frame's model as text (h2\h2_text.h; `flbench core --time --replay` steps through them); save writes the
// lines and <file>_models.txt (a trace not run out stops there: what it holds is written). Off (no frames asked) nothing
// is stamped or kept
std::string Trace(const std::string& verb, const std::string& arg);
// The frame and the device's resources given back: released when `device` is still the one they were made on, else forgotten
void GiveBack(void* device);
} // namespace h2game
