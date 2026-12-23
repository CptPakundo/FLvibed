// HUD 2 drawn through the classic drawer (audit 326_ unit C6, results 341_; critic 327_ M6: "no one picture yet"). HUD 2's
// kit passes - the lists the replayer already draws bit for bit as the game's (replay.h, level 1) - become the drawer's commands
// (cmd.h) exactly as the game's kit submits them (core\ui\hud2_kit_d3d8.cpp Submit: one DrawPrimitiveUP per non-empty layer,
// its states, the layer's texture as the bytes the game uploads), and are drawn through the install's own Direct3D 8 chain with
// the game's interface between the under and the over pass, in the game's order. The picture this makes is the bench's truth
// for HUD 2; the window's WebGL view (web\gl.js) stays a fast preview. Pure data here: no device header.
#pragma once
#include "cmd.h"

#include <cstdint>
#include <string>
#include <vector>

namespace fldl
{
struct Pass;
}
namespace holopanel
{
struct Out;
}
namespace hud2state
{
struct PassDoc;
struct PassTex;
}
namespace kitlist
{
struct Texture;
}

namespace classic
{
// ---- recorded kit passes (`hud2 bench passes`, modules\hud\src\hud2_record.h; hud2_state_io.h PassDoc, flpass/0; audit 326_
// "HUD 2 MENUS"): any pass of the game's draw kit - Extended HUD 2's skin over the front end, the windows, the pause menu, the
// strip, the dialogs, the prompts - drawn again through the bench's kit back end.
// The bench's own texture for a recorded layer's: an icon atlas by its set and size; a font set the bench builds (the install's
// face, the pass's px and weight, glyphset::Base and the characters the atlases had gained - all of them, or fewer when the pass
// met a character after its fonts were built: the atlas gains it at the next Begin) whose fingerprint block (the glyphs and
// the atlas bytes' hash) equals the game's. `reuse`: a texture the bench made before may answer. Null with `why`: none equals.
const kitlist::Texture* PassTexture(const hud2state::PassTex& t, const std::wstring& extra, bool reuse, std::string& why);
// A recorded pass as drawer commands: each layer with a texture one command (Hud2Commands' states, the vertices the record's
// bytes, the bench's texture), `layerOf` its index in d.layers; the ship-outline layer (the game's bake: no bench texture) gets
// none. False with `why`: a layer's bytes do not read, or no bench texture equals the game's. `ssaaOff`: as Hud2Commands' (the
// replayed frame's wrapper supersamples); a kit pass only (core's immediate drawer does not touch ADAPTIVETESS_Y).
bool PassCommands(const hud2state::PassDoc& d, bool reuse, bool ssaaOff, std::vector<DrawCmd>& out, std::vector<size_t>& layerOf,
                  std::string& why);
// Where recorded passes stand in a capture's draws: every layer of a pass one of the kit-format draws (XYZRHW | DIFFUSE | TEX1
// triangle lists, no index: only FLvibed's kit draws so in the game's frame - none at hud_style 0, 326_ "HUD 2 MENUS"), its
// bytes equal, the layers in the pass's order, each draw taken once; a pass found again (a still pass written once) is taken
// again. `uncovered`: the kit-format draws no pass holds (the frame cannot be judged whole).
struct PassAt
{
    size_t doc = 0, layer = 0, draw = 0;
};
void MatchPasses(const std::vector<hud2state::PassDoc>& docs, const std::vector<DrawCmd>& draws, std::vector<PassAt>& found,
                 std::vector<size_t>& uncovered);

// One kit pass as drawer commands, appended to `out`: each non-empty layer one command with Submit's states and its texture
// from the bench's kit (kitlist.h: the font atlas or icon sheet as the game uploads it, A8R8G8B8, one level). `tag` names the
// pass ("hud2.under", "hud2.over"); each command's tag adds the layer. False with `error` for a layer whose texture the kit
// did not make (fails closed: nothing appended). `ssaaOff`: the device supersamples (the wrapper's transparency supersampling,
// Wrapper::transparencySupersampling), so Submit's ADAPTIVETESS_Y 0 is in each command (hud2_kit_d3d8.cpp Submit sets it
// only where the device reads 'SSAA').
bool Hud2Commands(const fldl::Pass& pass, const std::string& tag, bool ssaaOff, std::vector<DrawCmd>& out, std::string& error);

// The window's native picture (serve.cpp): HUD 2's passes alone over a flat backdrop (0x00RRGGBB) at the passes' size, through
// the chain folder given (a copy of the install's d3d8 chain; "" the system's d3d8.dll). The game's interface is not in it
// (no capture at that size): said in `info`. False with `info` the reason.
bool Hud2Picture(const fldl::Pass* under, const fldl::Pass& over, uint32_t clear, const std::string& chainDir, const std::string& install,
                 std::vector<uint32_t>& bgra, int& w, int& h, std::string& info);

// `flbench classic hud2 ...` (hud2_native.cpp's head)
int Hud2Main(int argc, char** argv);
// The card's first use of a texture (341_): `draws` once, then the backdrop `clear` filled again by an opaque quad, into `out`:
// put before a picture's draws so each texture is drawn a second time (`classic replay --warm`, the HUD 2 pictures)
void WarmUp(const std::vector<DrawCmd>& draws, u32 clear, int w, int h, std::vector<DrawCmd>& out);
} // namespace classic
