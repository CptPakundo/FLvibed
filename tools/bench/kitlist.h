// FLvibed design bench - the draw kit's list back end: core\ui\hud2_kit_backend.h for a program with no game and no
// device. The kit (core\ui\hud2_kit.cpp, unchanged) builds its six vertex lists as in the game; here End's Submit copies
// them into a recorded pass instead of drawing them, the fonts are rasterised by core\game\fontraster (the game's own
// GDI path) into images kept in memory, and the icons come from the install's flat icon file
// (core\game\flicons_decode). fldl_write.* turns the recorded passes into display lists (FORMAT.md).
//
// Two sources, chosen once by Open:
//   - an install: the game's label face resolved from <install>\DATA by gamefont::LoadFrom, as the game resolves it; a
//     face that would fall back to Windows' Segoe UI is refused (the bench never draws with a face the game would not
//     use);
//   - synthetic: block glyphs and disc icons made up here, no font file, no game art, no real metrics: the unit test and
//     the replayer's check run on these, and their lists are public.
// The host reads the kit still makes (the pad's glyph family and glyph_look) are this program's inputs (Inputs).
#pragma once
#include "common.h"
#include "game/flicons.h"
#include "game/screens/reticle_look.h"
#include "ui/glyphs.h"
#include "ui/hud2_kit.h"
#include "ui/hud2_kit_backend.h"
#include "ui/hud2_kit_fldl.h"

#include <memory>
#include <string>
#include <vector>

namespace kitlist
{
// One texture the kit can name: a font's atlas, an icon atlas or a look picture, as the game would upload it (its description the list
// writer's, core\ui\hud2_kit_fldl.h; a font set's name gets .2, .3, ... for a later build of the same face, px and weight).
using Box = fldl::Box;
struct Texture : fldl::Texture
{
    std::vector<u32> argb; // w x h, 0xAARRGGBB top-down, the bytes the game uploads (fontraster::AtlasArgb)
    int fonts = 0;         // a font atlas: the kit's fonts holding it now (BuildFont 1, BuildFaces n; backend::FreeFont one less)
};

// One pass as End submitted it.
using Pass = fldl::Pass;

struct Inputs
{
    glyphs::Family family = glyphs::Family::Xbox; // the pad family the game would have detected
    int glyphLook = 0;                            // the glyph_look setting (0 automatic, 1 coloured, 2 HUD 2's)
    bool icons = true; // the icon atlas stands (the game's flicons::Ready): off, every Icon fails and the parts draw shapes
};

enum class Source
{
    Install,
    Synthetic
};
// Opens the source. Install: `install` is the game's folder (holding DATA and EXE). Returns 0, or 2 with `why` set when
// the install is refused (no fonts.ini, the label face would be the fallback, no flat icon sheet).
int Open(Source source, const std::wstring& install, std::string& why);
Source Current();
Inputs& In();
// The open install's files by their path under its folder, as the game's workers read them (null: the synthetic source).
const reticlelook::Files* Files();

// The passes submitted since the last Take, moved out.
std::vector<Pass> Take();
// Every texture made so far (kept alive for the whole run: a recorded pass names them by pointer).
const std::vector<std::unique_ptr<Texture>>& Textures();
// Frees the pixels of every font atlas no font holds any more (backend::FreeFont let it go: the kit rebuilt that set at
// another size or with a new character); the entry stays (its set's name still taken, Describe still answers), only its
// argb goes. For a long run that writes no list or atlas and reads no texture's pixels: `flbench sweep`, after each case
// (U12d: every build kept its pixels for the whole run, ~1 MB a case: 1.6 GB over 50 records, and over 114 the 32-bit
// process ended at 1.8 GB). Never called by a command that writes an atlas (fldl_write WriteAtlas reads every texture's
// pixels). Returns the bytes freed.
size_t DropLetGoPixels();
// The device handle the kit's Begin takes (no device: any pointer that is not null and stays the same).
void* Device();

// The flown ship's looks (core\game\screens\reticle_look.h) for `key`, resolved from the open install's own files as the
// game's arch resolves them (its [Data] tables read once, its .ale files and libraries kept; alefx::Rules at their defaults,
// HUD 2's identity colours, as tools\research\reticle_looks.cpp), kept per key for the run. Each of its pictures (Look::tiles)
// becomes a texture the kit's back end describes (a look picture, fldl::PictureTexture), its pixels kept. Null with `why`
// set for the synthetic source (no game data) or an install whose EXE\freelancer.ini names no [Data] file.
const reticlelook::Look* LookFor(const reticlelook::Key& key, std::string& why);
// The two bands alone of another ship (reticlelook::ResolveBands: its shield generator's id, its or a station's archetype's id), as the
// game's host resolves what a bar wears (archlook.h Worn); kept per key for the run, no texture made. Null with `why`: as LookFor.
const reticlelook::Look* BandsFor(uint32_t shield, uint32_t hull, std::string& why);
// The texture of picture `tile` of a look LookFor gave (null: no such picture).
const Texture* PictureOf(const reticlelook::Look& look, int tile);

// A look asked for by name (the bench studio's U1a: the arch's design pictures): `look` one of the design rounds' five shield
// looks A..E (LookNames: each a shield effect the install's generators name first in their shield_hit_effects; the
// generator taken is the first such by nickname), `ship` / `shield` an archetype's nickname (its id the game's
// flhash::CreateId). `shield` and `look` name the same thing: not both.
struct LookAsk
{
    std::string look, ship, shield;
    bool Any() const { return !look.empty() || !ship.empty() || !shield.empty(); }
};
// The five looks: {letter, the shield effect, what the design rounds call it} (personas_r2 houses README section 3).
struct LookName
{
    const char* letter;
    const char* effect;
    const char* about;
};
const std::vector<LookName>& LookNames();
// The look for `ask` through LookFor. Fails closed: null with `why` when the install has no such ship or generator, no
// generator with that effect, or the asked band does not resolve (its reticlelook::WhyName); `said` one line of what was
// resolved (the generator taken, the ship, each band's tone and picture or its fallback) for the picture's report.
const reticlelook::Look* LookAsked(const LookAsk& ask, std::string& said, std::string& why);
// One more of the open install's pictures appended to `look` (a copy the caller owns: reticlelook::TileFrom - texture
// `tex` of library `lib`, DATA-relative), traced as every tile; its index, or -1 with `why`.
int TileInto(reticlelook::Look& look, const std::string& lib, const std::string& tex, std::string& why);
// Every picture the open install's equipment gives the arch's cells (`flbench motifs`): each [ShieldGenerator]'s shield
// band picture and each [Ship]'s hull band picture, resolved as the game resolves the flown ship's (reticlelook::Resolve),
// the same picture kept once; `shields` / `ships` how many use it, `first` the first of them by nickname.
struct MotifPicture
{
    reticlelook::Tile tile;
    int shields = 0, ships = 0;
    std::string first;
};
bool MotifPictures(std::vector<MotifPicture>& out, std::string& why);
} // namespace kitlist
