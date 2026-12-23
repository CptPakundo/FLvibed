// Subtitle presentation: settings, timing, line breaking, speaker row, colours, and drawing
// (design and the standards behind it: docs/DISPLAY_PLAN.md).
#pragma once
#include "common.h"
#include "settings.h"

#include <string>
#include <vector>

namespace display
{
enum class Category
{
    Story,  // cutscenes, room scenes
    Comms,  // mission comms and lines addressed to the player
    Bar,    // bar / base speech
    Nn,     // Neural Net
    Chatter // ambient NPC chatter not addressed to the player
};

enum class Relation
{
    Ally,
    Neutral,
    Hostile,
    Computer,
    Player
};

struct Settings
{
    bool enabled = true;
    int size = 1;       // 0 small, 1 medium, 2 large, 3 extra large, 4 huge
    int bgOpacity = 60; // percent
    // In flight: 1 = the space HUD's panel look (user 21 Oct 2026): its violet-navy base, frame line and bevel, the
    // animated scanline sweeping down every 4 s (hud_shipinfo.cmp anim_hud_scanline + refreshtest2.tga, measured in
    // game: research\experience\runs\hud_scanline_1021); 0 = the soft navy panel. Elsewhere always the soft navy panel
    // ("when not in space, they can keep the original background").
    int bgStyle = 1;
    bool shadow = true;
    // With HUD 2 the lines are drawn in its look (core\ui\subsbox.h, HUD 2's element `subs`): bare,
    // or over its panel with this on (the maintainer, 12 Dec 17:15: "they can come without a background box or with one. The
    // default is with no background box at all")
    bool boxBehind = false;
    int textColor = 0; // 0 white, 1 yellow
    int nameMode = 0;  // 0 own row, 1 inline "Name: text", 2 off
    bool story = true, comms = true, bar = true, nn = true;
    int chatter = 0;      // 0 chat window, 1 subtitles, 2 off
    bool chatAll = false; // also copy story / mission / Neural Net lines into the chat window (history)
    // Bottom edge of the lowest row, as a fraction of the screen height from the bottom, per context:
    // bases and menus; in space above the HUD's bottom panels; in cutscenes inside the lower letterbox bar.
    // Bases: room scenes are letterboxed like cutscenes and rooms have no bottom UI, so the same low spot.
    float bottomBase = 0.025f, bottomSpace = 0.305f, bottomCutscene = 0.025f;
    float bottomMovie = 0.025f; // movies: bottom centre, inside the lower letterbox bar of the intro
    // In flight: 2 (default, user) a HUD panel at the very top centre that slides in from the top edge
    // while lines show; the maneuver bar moves to the top left for it (at the next game load; until it has moved, 1
    // applies). 1 the top third below the maneuver bar; 0 between the bottom HUD panels; 3 among the chat's lines at the left and in
    // its log (OW 2053), where HUD 2's flight HUD draws who is talking (talk.h Box::inChat); where the subtitles draw a flight line
    // themselves there is no such column: as 2 (TopAsked).
    int spacePosition = 2;
    bool TopAsked() const { return spacePosition >= 2; }
    // Narrow screens (4:3, 5:4: the room between the moved bar and the NeuroNet box holds < 26 characters a row) with
    // space_position 2 ("move the bar left ... the best compromise between keeping the subtitles at
    // the top and giving them the breathing room they need"): 1 the panel at the very top in that room; 2 the same
    // with the small font; 3 the panel just below the top HUD row at full width; 4 the bar scaled down to mirror the
    // NeuroNet box (user's idea, narrow screens only) and the panel at the very top in the wider room; 5 the tab layout
    // (user's idea): the first name in a tab at the top between bar and NeuroNet box, the rows in a body below the top
    // HUD row, wide under the bar's lower right; 0 the bar stays centred (position 1).
    int spaceNarrow = 5; // the user's pick (from the 4:3 comparison of layouts 0-5)
    float linger =
        1.0f; // seconds a line stays after its audio (0.6 until 21 Oct 2026: user, "fade away a bit too quickly")
    // seconds a line pushed out by a newer speaker (the two-speaker cap) stays on, at least until it has been up for its
    // reading minimum (0.3 s per word, at least 1.25 s, rounded up to 0.25 s) and never past its own end; 0 = at once. 1.25 ("just
    // a tiny bit more time for subtitles that get kicked away by a new one"; 1.0 before)
    float retireDelay = 1.25f;
    // letterboxed scenes (one speaker at a time): a line kicked up by the next fades at once, over 0.3 s + this (user,
    // 22 Oct 2026: 0 after the Donau cutscene, then "a tiny bit more time": 0.35, then "disappeared a tiny bit too
    // quickly": 0.6, rounded to the 250 ms steps: 0.75 - the fade then 0.5 + 0.75 = 1.25 s)
    float retireDelayCinematic = 0.75f;
    int font = 2;           // 0 the game's own fonts (DATA\FONTS: names Agency FB, text Arial Unicode MS), 1 Segoe UI,
                            // 2 HUD 2's face (Agency FB) for the text too, everywhere (issue 82; the default since 0.4.6,
                            // the maintainer: "Make 82 default")
    bool motion = true;     // lines fade in / out and the stack glides (TLOU2 / Star Wars Outlaws style); 0 = instant
    bool nnSeverity = true; // Neural Net lines coded by severity: colour + brightness pulses (danger 2, warning 1)
    bool nnReason = true;   // the Tractor Failure line carries the game's reason (core\game\tractorfail.h)
    // Letterboxed scenes (room scenes, space cutscenes; the bar is read from the game's own letterbox math, so no bars -
    // a mod, a future HDE option - means no special placement): 0 = inside the lower bar with inline names and no
    // backing (the black bar is the contrast), 1 = resting on the bar's top edge inside the picture with the name row
    // and the soft backing (Star Wars Outlaws). docs\SUBTITLE_PRACTICES.md.
    int letterboxMode = 0;
    bool cinematicSingle = true; // letterboxed scenes show one speaker at a time (a new speaker retires the previous)
    // Everywhere else (flight; S10, the maintainer 30 Oct 2026: "no stacking by default"): one speaker at a time too, by
    // the one rule of core\ui\talk.h Takes - a less important line never displaces a more important one (it goes to the
    // chat's log in full), in the same class the newer wins and the displaced line goes to the log; 0 = two stacked (the
    // Expanded choice, the stacking of before)
    bool spaceSingle = true;
    // Cutscene bars (OW 18 Nov 2026: "an option to completely remove the letterboxing altogether"): 0 = the game's
    // letterbox frames the picture to the screen's own shape (bars.h), no black bars in cutscenes, room scenes, launches
    // and docks; the scene's other signs (the letterbox amount HUD 2 and the HUD read) stay the game's
    bool cutsceneBars = true;
    // English subtitles over dubbed voices (OW 18 Nov 2026: "Off, with a setting"; unknown copy -> show): a copy whose
    // edition is a known dubbed one (edition.h) shows no spoken-line subtitles unless this is on
    bool englishOverDubbed = false;
    // 1 = a speaker hostile to the player gets the HUD contact list's red triangle before the name. Off
    // by default (keep hostility to the name colour, "without adding that triangle. It may have
    // confusing connotations"). DISPLAY_PLAN.md "Speaker colours".
    bool hostileMarker = true; // on since 0.2.0 (every feature on by default: the maintainer)
    // In flight the off-screen target arrows (current target, non-selected, waypoint, loot, player) are pushed in from
    // the screen edge, along their direction from the centre, until clear of the HUD's panels, the maneuver bar, the
    // NeuroNet box and the subtitles ("dynamically confined between the static HUD elements"); 0 =
    // where the game puts them.
    bool hudArrows = true;
    // In flight with the top panel: the game's comm window (the speaker's live head, or its generic radio-tower icon) is
    // placed in a slot at the panel's left - in the name tab on narrow screens - while the game shows it (user, 21 Oct
    // 2026: "have the portrait moved INSIDE the subtitle box"); the game's caption under it is hidden (the panel names the
    // speaker). 0 = where the game puts it (below the moved maneuver bar).
    bool commPortrait = true;
    // TEST (hidden, file only, until proven in game): the portrait held after the game closes its window is copied on the
    // graphics card into a texture of ours (render::CopyRegion), never read back - so it also shows under a Direct3D 9
    // wrapper (HD Edition's dxwrapper), where the read-back is off (it breaks every later Reset there). 0 = the read-back
    // on the system's own Direct3D 8 only, as always.
    bool portraitGpu = false;
    // In flight with the portrait in the panel: when the game closes its comm window (the voice is done), the line it
    // was opened for fades out right after the channel-closed animation (never before its reading minimum) instead of
    // lingering ("make it work like that for all space dialogue"). 0 = the usual linger.
    bool fadeWithChannel = true;
    // The word being spoken grows slightly (lines with word timings; an optional "pop", "visually
    // consistent with the game"). 0 = still text.
    bool wordPop = true;
    // Pages turn on the speaker's words (the review's forced alignment, word_times.tsv). 0 = pages spread over the time
    // on screen (the estimate), and no pop.
    bool wordTiming = true;
    // Stack fit (for 0.2.0): two or more speakers' blocks on screen shrink together, smoothly, so
    // the stack keeps about one block's height - never below this share of their size; 1 = off. At 4:3 and in letterboxed
    // story scenes (M01's Donau) a two-speaker stack covered a large part of the picture. stack_fit.h, DISPLAY_PLAN.md.
    float stackFit = 0.7f;
    // The chat log's NPC lines (a speaker named name and faction), on every screen: 1 = a header row with the name and the faction, the
    // dialogue under it at full width (kept after an in-game comparison with the column at 4:3, and the user's 16:9
    // comparison, 22 Oct 2026); 0 = the column layout (the name over the faction, the dialogue beside them). One setting
    // since the clean-logic cleanup (OW 4 Dec 21:18): chat_layout_narrow / chat_layout_wide, the same choice per screen
    // shape, both 1 by default, merged (display.cpp kMerge: a file's old keys migrate silently).
    int chatLayout = 1;
    // HUD 2's side chat (the comm feed) text size: 0 Normal, 1 Large (the 0.2.0 size). The maintainer, 2 Nov 2026, for 0.2.1:
    // the old size is Large, the default a smaller Normal, still above the vanilla chat text (chat_size.h, the measurement).
    int chatSize = 0;
    // The UI build (docs\data\UI_SPEC.json; the defaults = the spec's `def`). Story speakers' names in their own
    // colours (data\speaker_colors.tsv); 0 = every name by the speaker's relation to the player only.
    bool speakerColors = true;
    // Movies (movie.cpp): the picture fitted to the screen (aspect kept, the encoded black bars zoomed out of view);
    // subtitles over them. Whether the startup movies play is a choice of the install (core\game\choices\rows.h startup_movies).
    bool movieFit = true;
    bool movieSubtitles = true;
};

// Neural Net message severity, from the line's id (language-neutral): 0 info, 1 warning, 2 danger.
int NnSeverity(const std::string& id);
// A Neural Net line whose event HUD 2 shows itself this frame (core\ui\talk.h Box::shows): not shown too.
bool Hud2ShowsAlert(const std::string& id);
bool Hud2Cards(); // HUD 2 shows TRACTOR FAILURE and why
// The game's text for why it plays this Tractor Failure line (core\game\tractorfail.h); empty for any other line and when no unread, fresh reason exists.
std::wstring TractorWhy(const std::string& id);

Settings& Get();
void LoadSettings(const std::string& iniPath);
bool SaveSettings(const std::string& iniPath);
std::string Describe();
// Every setting with its value and help (debug `settings`; the registry core\settings.h, display.cpp kDefs).
std::string SettingsReference();
// "key value" -> applies one setting; false if unknown.
bool Set(const std::string& key, const std::string& value);
// The registry rows (kDefs) for the settings bus (core\settings_bus.h; the options page lists and changes them).
const settings::Def* Defs(size_t& count);
// A row was changed from outside (the bus): the reactions Set has (a font rebuild on font / word_pop / size).
void OnSettingApplied(const settings::Def* def);

// Shows a line now for `seconds` of audio (the reading-speed minimum is applied).
// `severity`: Neural Net lines (NnSeverity). `portrait`: a comm the game shows with its comm window (to the player, with
// a costume): the panel's portrait slot lines up with this line. `wordStarts`: when each whitespace word of `text` is
// spoken (seconds from now, forced alignment): pages turn as their first word is spoken; null = estimated.
// `cls`: the line's class (core\ui\talk.h Class: story, directed, chatter; S10) as OnComm decides it; -1 = by the category
// (story, bar: story; comms: directed; chatter: chatter).
// Null: on the stack; else why it is not shown as a subtitle (off, no text, its category off, chatter sent to the chat, a
// more important speaker holding the one place, a dubbed copy).
const char* Show(Category cat, const std::wstring& speaker, Relation rel, const std::wstring& text, float seconds,
                 int severity = 0, bool portrait = false, const std::vector<float>* wordStarts = nullptr, int cls = -1,
                 bool voiceEnglish = false);
// (`voiceEnglish`: a line whose voice is English on every copy - the HD Edition's English intro, movie.cpp - shown on a dubbed
// copy too; english_over_dubbed concerns only voices the edition dubbed)
// Spoken lines are shown at all: the subtitles on (`enabled`) and not a dubbed copy with english_over_dubbed off
// (edition.h). Every path that shows a spoken line asks it (Show, and impl.cpp's posts to HUD 2's talk box).
bool SpokenOn();
// ... and a flight line of this category goes into the chat's log too: chatter, with space_position 3 or chat_all_dialogue every one
bool Logged(Category cat);
// A dubbed copy with english_over_dubbed off: no English text of a spoken line anywhere (subtitles, the chat's copies)
bool DubbedOff();
void Clear();
void EndWithClip(); // the ship docked: a line stands to its clip's end at most
// Debug `pages`: each shown line's pages (t0-t1 from its start, word-timed or estimated, rows) and its age.
std::string PagesReport();
// A scene is over (a new bar conversation started): its dialogue lines fade out now (Neural Net lines stay).
void EndScene();
// The lines entered from now on are said by this scene script of the game's (scenes.h Now; 0: by none).
void FromScene(u32 script);
// Each frame: a line whose scene the player skipped goes at once - here and in HUD 2's box.
void EndScenes();
void Update(double dt);
// ownScene: true from Present (outside the game's scene), false from the UI pass.
void Draw(bool ownScene);
// Draws into premultiplied BGRA pixels (w x h) for a movie (movie.cpp: a child window of the game window, else a layered
// window over it). Only the blocks' rectangles are written (the caller clears the last frame's rectangles).
void DrawMovie(u32* pixels, int w, int h);
// What the last DrawMovie drew: each block's rectangle (its backing with the feather and the shadow; pixels), a key of
// everything drawn (texts, positions, opacities: unchanged = the same picture) and whether a transition runs (a fade,
// a glide: redraw at the display's rate).
struct MovieFrame
{
    std::vector<RECT> rects;  // per line: everything it drew
    std::vector<RECT> boxes;  // per line: its backing box's rectangle (drawn or not)
    std::vector<double> ids;  // per line: its id (start time) for SetMovieBox
    std::vector<float> box;   // per line: the backing drawn (0 none .. 1 full)
    unsigned long long key = 0;
    bool animating = false;
};
const MovieFrame& LastMovieFrame();
// The movie's picture in the drawing's pixels (empty: the whole frame) and whether the target blends a translucent box
// over it (the layered window: yes; the child window: no - a box is then on or off, a hard cut). A line whose box lies
// wholly outside the picture (on the letterbox bars) gets no box.
void SetMoviePicture(const RECT& picture, bool translucent);
// A line inside the picture: its box from how busy the picture under it is (0 none .. 1 the full box; movie.cpp samples
// the video). Unset = 1 (legibility first).
void SetMovieBox(double id, float target);
// a movie line inside the picture with no SetMovieBox target: 0 no box (the default), 1 the full box
void SetMovieBoxDefault(float target);
// Something to show right now.
bool Active();
void OnDeviceLost();
// In Present, before any overlay: the comm portrait's picture while it is in the panel (held when the game closes it).
void CapturePortrait();
// Puts the HUD controls the logic changed (the scaled maneuver bar) back: before the logic unloads.
void RestoreHud();
// The game has just laid the maneuver bar out (every frame in flight): rescales it for space_narrow 4.
void OnManeuverLayout();
std::string ActiveText();
// The geometry of the last frame drawn (debug `layout`): screen, font and row metrics, the placement context and
// anchor, and every block's top / height / widest row in pixels - for tests across display modes.
std::string LayoutReport();
// The flight HUD's off-screen arrows kept clear of its panels and of the subtitles (hud_arrows): a target indicator
// part about to be drawn (exe::HudDrawPart, `this` = callerEbp); true with `out` = the position to draw it at.
bool ConfineHudArrow(u32 callerEbp, const void* part, const float* pos, float* out);
// Debug `perf`: the module's CPU time per frame per entry point since the last report (and resets it).
std::string PerfReport();
// Debug `arrowtrace start | dump`: the current-target arrow's screen point per frame (game / drawn) into `file`.
std::string ArrowTrace(const std::string& arg, const std::string& file);
// Speaker colour for a relation as 0xRRGGBB (for the chat window).
u32 NameRgb(Relation r);
// A speaker's name colour as 0xRRGGBB: Trent amber, a named story character's own colour, else by relation.
u32 SpeakerRgb(const std::wstring& speaker, Relation rel);
// SpeakerRgb is a colour that identifies the character (Trent's amber, a main or side character's own; speaker_colors on):
// HUD 2's names keep it in place of the standing's colour (talk::Line::own).
bool SpeakerOwn(const std::wstring& speaker, Relation rel);
// Loads the game's own font files (DATA\FONTS\fonts.ini) for this process, once; false if none loaded.
bool GameFonts();
// HUD 2 (core\hud_bus.h; display.cpp "HUD 2"): the chat window's row width in px (the lower-left panels' width, or
// HUD 2's chat band while it shows).
float ChatRowMax(int sw, int sh);
// HUD 2's comm feed: an ambient chatter line drawn in HUD 2's chat band instead of the game's chat window (false: HUD 2
// does not show - the caller prints it to the chat window as before).
bool Hud2Feed(const std::wstring& speaker, u32 rgb, const std::wstring& text, float seconds);
// The chat ring's newest line is one FLvibed printed itself (chat::Print, right after its flush): the docked feed takes it from
// Hud2Feed, not from the ring.
void MarkOwnChatLine();
// Debug `hud2sim on|off`: publish the mock-up's HUD 2 layout on the bus (a real publisher wins).
std::string Hud2Sim(const std::string& arg);
} // namespace display
