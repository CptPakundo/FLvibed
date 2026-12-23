// What HUD 2's renderer takes from its host (h2_frame.h FrameIn), as the bench gives it: the type (the install's label face
// through GDI, the houses' faces by the type scheme), the houses and their arch dresses, the arch's solve, the install's pictures.
// Each but the last is read once and kept; what did not read is said, for the report.
#pragma once
#include "../../../modules/hud/src/arch_dress.h"
#include "../../../modules/hud/src/h2/h2_frame.h"
#include "../../../modules/hud/src/h2/h2_house.h"
#include "../../../modules/hud/src/h2/h2_modelpics.h"
#include "../../../modules/hud/src/h2/h2_pictures.h"
#include "../../../modules/hud/src/reticle_view.h"

#include <cstdint>
#include <string>
#include <vector>

namespace h2picread
{
struct ModelStore;
}

namespace flight
{
// the type scheme (tools\bench\type_scheme.tsv) and the houses' faces, opened once: `ok` the scheme reads
struct TypesRead
{
    bool ok = false;
    std::string said;
};
const TypesRead& OpenTypes();
bool RoleVoice(const char* role, int& voice);   // the scheme's voice for a type role (h2_paint.h kRoleNames); false: not in it
int VoiceNamed(const std::string& voice);       // Body, Quiet, Loud, Italic, Wide: h2_paint.h's number; -1 none of them
h2::FontSource Fonts();                         // the type as the renderer asks it (the types opened before)
void FontsCold(bool files);                     // the rasters forgotten, as at a start; `files` false: their files unused too (h2time.h)

const h2::HouseSet& Houses(std::string& said);                                // tools\bench\houses\*.json
const archdress::Dress* DressOf(const std::string& house, std::string& said); // its row's file in tools\bench\dresses\; none: HUD 2's own cells

bool ArchSolve(float W, float H, reticleview::Geometry& g);                              // FrameIn::archSolve
bool ArchSolveAt(float W, float H, float fit, bool band, reticleview::Geometry& g);      // FrameIn::archSolveAt (h2_arch12.h): a size, its energy band

// The install's pictures into the one list (h2_pictures.h), read as the game reads them (h2_picread.h): the fixed ones,
// the outline of `ship` (0: none, the arch says so), the item pictures a saved model names (`art`); a supply it names none
// for: its kind's good's; the target list's icons: the marks and the outline of each of `contacts` that names its archetype; the
// buttons' pictures the model names (h2_pictures.h EachIconPath: h2_picread.h GameIcon), each path once. `said`: each that did
// not read, and why
void InstallPictures(const std::string& install, uint32_t ship, const std::vector<h2::ArtFile>& art, const std::vector<h2::Contact>& contacts, const h2::Model& model,
                     h2::PictureList& list, std::string& said);
// The install's models, read as the game's worker reads them, each once a run (h2_picread.h; the one install a run opens: kitlist.h)
h2picread::ModelStore& InstallModels();
// The threats' models asked of a store since, baked by the game's worker's reader (h2_picread.h ModelJob) there and then; how many
int BakeModels(h2::ModelPics& store);
} // namespace flight
