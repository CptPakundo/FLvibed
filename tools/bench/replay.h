// FLvibed design bench - a recorded frame of HUD 2's flight HUD run again with no game (audit 71b B5a): the record
// (`hud2 bench record`, modules\hud\src\hud2_record.cpp: flstate/0, modules\hud\src\hud2_state_io.h StateDoc) gives
// Step and Draw (modules\hud\src\hud2_frame.h) their inputs and the state they took, a bench-side FrameHost answers
// every host call from the record's tape (strictly in call order per kind: a tape that runs out or is left over fails
// the replay), the kit's list back end (kitlist.h) catches the under and over passes, and fldl::ListJson writes them as
// the game wrote its list. Level 1 (the design's section 5) then compares the bench's list with the game's list beside
// the record, by content (vertex counts per layer and mark, texture names, colours, positions within 0.01 px) and by the
// record's fingerprints (each layer's kitdump hash, each font set's print), and Step's results with what the game's
// Draw took. What the bench does not draw (the holes) is named, never counted as a difference.
//
// The frame, in the game's order: Step from the state Step took (the record's `frame_state`, after the host's model
// refresh) with Update's tape; the under pass from the record's `under` (the view backings); Draw from the state the
// game's Draw took (`render.st`: after Render's relayout and the target's projection, both host work) with Draw's tape,
// into a pass opened as the game opened it (`render`: the back buffer's size, the text size asked). The comm caption
// the game draws after the mark `parts.end` is the game's window text: a hole.
#pragma once
#include "../../modules/hud/src/hud2_state_io.h"
#include "drawcost.h"
#include "kitlist.h"

#include <string>
#include <vector>

namespace benchreplay
{
// What one replay of one record made.
struct Run
{
    bool ok = false;           // Step and Draw ran and each used its tape exactly
    std::string error;         // the first reason it did not (a tape that ran out or was left over, a pass not opened)
    hud2::StepOut stepOut;     // what Step asked of its host
    hud2::FrameState stepped;  // the state after Step (the game's Draw took this one, unless Render re-laid out)
    hud2::FrameState drawn;    // the state after Draw (started from the record's render.st)
    bool underDrawn = false;
    kitlist::Pass under, over; // the passes copied before their End, as the game's recorder copies them (an empty pass too)
    std::vector<std::unique_ptr<fldl::Texture>> textures; // their textures' descriptions
    int hotOn = -1;            // the hotspot sink's start (as the record's render.hotOn)
    std::vector<hud2state::HotRect> hot;
    int drawPx = 0;            // the kit's text size after Begin's floor
    // the kit's ship outlines drawn into the over pass (hud2kit::ShipIcon / ShipIconRows: their layer is not in the lists,
    // the outline the game's bake of the ship's model, which the bench has not got: a hole), vertices
    size_t shipVertices = 0;
    // the arch's looks, for a record that names the game's (render.look_print): the bench's own resolve of the frame's
    // look key from the install (kitlist::LookFor), its reticlelook::Print, or why there is none
    std::string lookPrint, lookWhy;
    // the arch wanted (hud_arch 1, flying) but the record's Draw state holds none built (st.arch.last -1), the bench building
    // none either (hud2_frame.h ArchBuild): archUnbuilt for a record of a build made before the game drew the arch (a note;
    // replay.cpp BeforeArch, by the record's build stamp), archMissing for any other (a difference)
    bool archUnbuilt = false, archMissing = false;
    // measures (shown, never judged; allocount.h): the heap allocations inside Step and inside Draw, and the kit's glyph lookups
    // inside Draw with the fonts' map finds among them (hud2_kit.h GlyphLookups)
    unsigned long long allocStep = 0, allocDraw = 0, glyphsDraw = 0, mapFindsDraw = 0;
    // set by the caller: the kit's recorder (hud2_kit.h Record) on while Draw runs, its items here (the sequences' rules)
    std::vector<hud2kit::Drawn>* items = nullptr;
    // set by the caller (flbench cost's budgets; ReplayVariant only): Draw's over pass cut at every RecordTag (hud2_kit_backend.h
    // SetTagSink: the tag, the layers' counts and the glyph lookups then) with `cutEnd` the pass when Draw returned
    std::vector<benchcost::Cut>* cuts = nullptr;
    benchcost::Cut cutEnd;
    // set by the caller (ReplayVariant only): the arch built as the game's ArchPass builds it before Draw (hud_arch 1, flying,
    // at the record's clock: hud2.cpp ArchPass, replay.cpp Replay), on a copy of the state so Draw is as without it; its three
    // lists here (`archBuilt`), its texts' kit pass in `archTexts` with their glyph lookups; `archSettled`: the record holds
    // no arch built (made before the game drew it), so the bench settled one from the frame's facts at a fixed clock
    reticleview::Out* arch = nullptr;
    bool archBuilt = false, archSettled = false;
    kitlist::Pass archTexts;
    unsigned long long glyphsArch = 0;
};
// The x87 precision the game's frame runs under, for one scope (audit 326_ "PROOFS 4"): Direct3D's CreateDevice without
// D3DCREATE_FPU_PRESERVE (the game's behaviour flags, dacom.ini [RenderPipeline]: 0x40) sets the x87 to 24-bit precision,
// and the 32-bit build still adds some floats on the x87 (a float a call returns, in ST(0), added before it is stored):
// `cx += Text(...) + gap` in DrawContext rounded each step to a float in the game and once at the end in the bench (its
// 53-bit default), 1 ulp apart at 4K (HD Editions, 624 vertices of the context prompts' glyph). Replay and ReplayVariant
// hold it while the frame runs; the page scenes' replay too (plugins\hud2_pages.cpp). Restored at the scope's end; a no-op
// outside 32-bit x86.
struct GamePrecision
{
    GamePrecision();
    ~GamePrecision();
    GamePrecision(const GamePrecision&) = delete;
    GamePrecision& operator=(const GamePrecision&) = delete;
    unsigned old = 0;
    bool on = false;
};
// The marquees' clocks counted from the bench's passes (audit 326_ "PROOFS 4"). A clock's `seen` is the game kit's pass
// count + 1 when its text was last drawn, and the kit starts a text over when `passes + 1 - seen > 30` (u32:
// core\ui\hud2_kit.cpp MarqueeClockOf). A record keeps the game's `seen` (thousands of passes in) but not the game's pass
// count; the bench's own count was a few passes, the difference wrapped, every recorded clock read as "drawn more than 30
// passes ago" and every scrolling text restarted at its start (vanilla 1024x768: the target's class "FIGHTER LV1"
// scrolled in the game's list, not in the bench's; 1920x1440: a text fading in after its reset drawn at full alpha).
// The table is moved so its latest `seen` is `passesNow` (a text the pass just ended drew; the distances between the
// clocks are the game's); Replay holds the bench's count over 30 first, so no moved clock lands on 0 ("never drawn")
// while the game's still runs. What the record cannot say (passes the game ran after its latest text) may leave a clock
// at the 30-pass edge on the other side of it: level 1 then names the text that differs (fails closed). Pure.
void RebaseMarquees(hud2kit::Marquees& table, unsigned passesNow);
// Replays a record that is read (the kit's source opened: kitlist::Open). `run` must stay where it is while used: the
// parts' binding points into it until the next replay.
void Replay(const hud2state::StateDoc& doc, Run& run);
// Unbinds the kit's marquee table and clock from the last replay's state and empties the kit's own table, so the next
// replay starts as a game's first frame would (Replay calls it first; call it before `run` goes away).
void Unbind();

// A display list as level 1 reads it: per pass and layer the vertices (x, y, colour, u, v; u v relative to the box
// sampled) and each vertex's texture by name, a glyph's set named by what makes it (face, px, weight, fingerprint), so a
// game list's `AgencyFB-21-700` and the bench's `AgencyFB-21-700.2` of the same raster read alike.
struct ListLayer
{
    std::vector<float> x, y, u, v;
    std::vector<unsigned> color;
    std::vector<std::string> tex;
};
struct ListPass
{
    bool writeAlpha = false;
    ListLayer layers[hud2kit::LCount];
    std::vector<std::pair<std::string, std::vector<unsigned>>> marks; // name, six counts
};
struct ListRead
{
    int w = 0, h = 0;
    ListPass under, over;
    std::vector<std::pair<std::string, std::string>> sets; // name, "face px weight print"
    std::vector<std::pair<std::string, std::string>> pictures; // the look pictures: name (pic:<key>), "<w>x<h> <print>"
};
bool ReadList(const std::string& text, ListRead& out, std::string& error);

// Level 1's verdict on one record.
struct Verdict
{
    int differences = 0;              // list content, hotspots, Step's results (each counted once per item)
    int fontDifferences = 0;          // a font set's fingerprint not the game's (the raster differs: exit 3)
    std::vector<std::string> lines;   // the differences, the first few of each kind
    std::vector<std::string> holes;   // what the bench does not draw, named with its reason
    std::vector<std::string> notes;   // what was compared and how (exact, within tolerance)
    bool exactOver = false, exactUnder = false; // the layers' fingerprints equal the record's (bit for bit)
    float maxMove = 0;                // the largest position difference met (px)
    // A partial record (members added since it was made: hud2state::Read's `missing`): compared all the same, never
    // judged equal - its verdict is PARTIAL ("cannot judge"), whatever the comparison found
    bool partial = false;
};
// Compares a replay with the record and the game's list (its text). `benchList` the bench's list of the same frame;
// `retired` the members the reader read past in the record (hud2state::Read), written back for its inputs' fingerprint;
// `missing` the members it lacks (left out of that fingerprint as the record's writer left them; the verdict partial).
void Compare(const hud2state::StateDoc& doc, const std::string& gameListText, const Run& run, const std::string& benchList,
             Verdict& out, const std::vector<hud2state::RetiredMember>* retired = nullptr,
             const std::vector<std::string>* missing = nullptr);
// The textures' fingerprints apart from the vertices (Compare's): each font set the bench drew with against the game's set
// of the same face, px and weight (a fontDifference), each look picture against the game's of the same name (its size and
// pixels: a difference), and the arch's looks (`gameLook` a record's render.look_print, "" none) against the bench's resolve
// (Run::lookPrint, or why it has none: a difference, never a pass).
void ComparePrints(const ListRead& game, const ListRead& bench, const std::string& gameLook, const std::string& benchLook,
                   const std::string& benchLookWhy, Verdict& out);
// "not recorded: frame_state.m.t_arch, ..." (the first few, then how many more): what makes a record partial.
std::string PartialNote(const std::vector<std::string>& missing);

// ---------------------------------------------------------------- a variant (B5a's rest): the recorded state drawn
// with settings, preset numbers or the back buffer's size changed. The tape is then answered leniently (the changed code
// may ask the clocks more or less often: past its end the last answer, the rest left), and the list is a design picture,
// not a replay: level 1 does not judge it. With no override the replay above runs, unchanged.

// One number of a layout preset's table (core\ui_meta.h kNums_<preset>, from UI_SPEC.json "hud2_presets") changed for
// the run: named "<preset>.<context>.<element>.<key>", e.g. "standard.calm.card.w".
struct LayoutNum
{
    std::string name;
    int preset = 0, index = 0; // the preset (hud_preset) and the number's place in its table
    float value = 0, was = 0;
};
struct Overrides
{
    std::vector<std::pair<std::string, std::string>> set; // --set name=value, in the order given
    std::vector<LayoutNum> layout;                        // --layout <file>
    int w = 0, h = 0;                                     // --size WxH (0: the record's)
    // the host's answers for a state no record holds (the chat line open): typing
    // (hud2_frame.h FrameHost::typing; -1 the tape's, else 0 / 1 every ask, the tape's answers left) and the pad's typing
    // block up (FrameHost::typeBlock, the game's hud2.cpp GameTypeBlock; never taped: false the bench's default, no hook)
    int typing = -1;
    bool typeBlock = false;
    bool Any() const { return !set.empty() || !layout.empty() || w > 0 || typing >= 0 || typeBlock; }
};
// "name=value" into `o.set` (the name checked when it is applied). False: not of that form. A name starting `in.`, `draw.`
// or `st.` sets that member of the frame's input, pass input or carried state (SetPath below: any field of the state, audit
// 321_ B5's editor; `st.` after the record's state is taken and scaled, again before Draw, so it holds for the frame drawn);
// any other name is a setting (ApplySet).
bool ParseSet(const std::string& arg, Overrides& o, std::string& why);
inline bool IsMember(const std::string& name)
{
    return name.rfind("in.", 0) == 0 || name.rfind("st.", 0) == 0 || name.rfind("draw.", 0) == 0;
}
// A layout file: one JSON object, "<preset>.<context>.<element>.<key>": number. Every name must be a number of the
// preset's table (a name it lacks fails: the code would never read it). False with the reason.
bool ReadLayout(const std::string& text, std::vector<LayoutNum>& out, std::string& why);
// Every preset number, one "name = value" per line (`flbench layout-names`).
std::string LayoutNames();
// The settings `set` written into a frame's copies (hud2_frame.h PartsIn, names as a record writes them:
// hud2_state_io.h). A name is a member's path or its end ("hud_scale" sets opt.hud_scale and rows.hud_scale; "rows.shield.on"
// one); `hud_size` = small / normal / large (1-3) resolves hud_size as the game's frame does (core\game\hudsize.h) at the
// height `H`. `lines` says what changed (and a value outside the options page's range). False: an unknown name, a bad value.
bool ApplySet(const std::vector<std::pair<std::string, std::string>>& set, float H, hud2::PartsIn& p,
              std::vector<std::string>& lines, std::string& why);

// Every setting a frame's copies carry that ApplySet can change (the design bench's window lists them: `flbench serve`):
// `name` the shortest name that sets them (a name several copies share, e.g. "hud_scale" for opt.hud_scale and
// rows.hud_scale, when they hold one value; else the full path), its value as text, its kind (bool, int, float, enum,
// text), and from the options page's row of that name (core\ui_meta.h) its label and range or choices.
struct SettingInfo
{
    std::string name, value, kind, label;
    bool range = false;                                     // min / max / step from the options page (the member's units)
    double min = 0, max = 0, step = 0;
    std::vector<std::pair<std::string, std::string>> options; // a picker's: the value to set, its word
    int copies = 1;
};
void SettingList(const hud2::PartsIn& p, std::vector<SettingInfo>& out);

// What a variant replay made beside Run's: its size, what it changed, what cannot be true of it, the 3D views' places.
struct VariantOut
{
    int w = 0, h = 0;
    bool relayout = false;          // drawn at another size than recorded
    std::vector<std::string> lines; // what was changed
    std::vector<std::string> notes; // what cannot be true of the picture (named, never hidden)
    hud2::StepOut views;            // the 3D views asked for (holes in the picture)
};
// Replays `doc` as a variant (Overrides::Any). `run.ok` false and `run.error` on an override that cannot apply.
void ReplayVariant(const hud2state::StateDoc& doc, const Overrides& o, Run& run, VariantOut& out);

// ---------------------------------------------------------------- what the sequences (timeline.h) share with a variant
// The host reads the kit makes for a pass (the text floor, the pad family and glyph_look, the icon atlas standing).
void KitInputs(const hud2::PartsIn& p, bool icons);
// The preset and the controller setup as StepStart derives them (a variant starts after StepStart).
void DerivePreset(const hud2::FrameIn& in, hud2::Model& m);
// The values a record carries in its own pixels, scaled to another size (the first frame after a resize).
void ScaleCarried(hud2::FrameIn& in, hud2::FrameState& st, float sx, float sy);
// One member set by its name (the path hud2_state_io.h writes, or its end: as ApplySet's) in a frame's input, carried
// state or pass input. `lines` says what changed. False: no member of that name, or a value of the wrong kind.
bool SetPath(const std::string& name, const std::string& value, hud2::FrameIn& x, std::vector<std::string>& lines, std::string& why);
bool SetPath(const std::string& name, const std::string& value, hud2::FrameState& x, std::vector<std::string>& lines, std::string& why);
bool SetPath(const std::string& name, const std::string& value, hud2::DrawIn& x, std::vector<std::string>& lines, std::string& why);

// Two lists of the same frame compared as sets of vertices (place to 0.01 px, colour, texture): per pass and layer how
// many are only in one of them, and the box they lie in. Lines empty: the same picture.
void DiffLists(const ListRead& before, const ListRead& after, std::vector<std::string>& lines, size_t& changed);
} // namespace benchreplay
