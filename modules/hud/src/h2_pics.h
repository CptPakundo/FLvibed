// HUD 2's pictures in the game: its one list (h2\h2_pictures.h), filled here alone from the install the game runs from, so a
// mod's pictures are the ones shown. The files are read and made off the game's thread (archlook.h Read), each once a
// session; until a picture is there, and where none comes, its place draws what it draws without one. Game thread only.
#pragma once
#include "common.h"
#include "h2/h2_model.h"
#include "h2/h2_modelpics.h"
#include "h2/h2_pictures.h"
#include "h2/h2_shipwire.h"
#include "h2/h2_wire.h"

#include <memory>
#include <string>
#include <vector>

namespace h2pics
{
// The frame's pictures (FrameIn::pictures): what was read since taken in; the outline of the ship flown asked for (its archetype
// id; 0: none).
const std::vector<std::pair<int, h2::Picture>>* Frame(uint32_t ship);
// A picture asked for is still with the worker (it answers every one; a worker that takes none: not waited for): the HUD's
// first frame waits for them (h2_game.cpp Draw). As of the last Frame.
bool Waiting();
// The store of the threats' own models (FrameIn::models, of the frame the game's thread builds): what the worker baked since taken in,
// its next job handed to it. Each frame, with what the device drawn on allows (h2::ModelPics::Device; a refusal said once in the log).
h2::ModelPics* Models(int most, const char* refused);
// The id of an item's own picture (its good's item_icon), for whatever shows it - a docked page's row and its
// card: one id a file, read at the first ask, there from a later frame on. 0: the item is no good or names no picture.
int Item(u32 arch);
// The same for a model file the exe names (its path under DATA: the job board's and the news's row icons),
// and for a texture of a texture library by its name (their large picture: h2_picread.h Texture; a name the library lacks
// draws the material's white, as the game's). 0: nothing named, or the slot is full.
int File(const char* file);
int Texture(const char* lib, const char* name);
// The picture of one of the game's cursors by its name (DATA\mouse.ini, a mod's too: its [Cursor]'s first shape, that [Shape]'s piece of
// the [Texture] over it): what a person in a room offers, as the game's own mouse shows it there. 0: no such cursor
int Cursor(const char* name);
// An animated library entry (Frame count / Frame rects / FPS): its frames and rate once its read found them (false before, or
// not animated), and the id of its frame k (one frame: the child texture cut to the frame's rectangle; each frame its own id)
bool TextureFrames(const char* lib, const char* name, int& count, float& fps);
int TextureFrame(const char* lib, const char* name, int frame);
// The item the i-th supply is now (kPicSupply's order: nanobots, batteries, countermeasures, mines): its picture stands
// in that slot; another item (another dropper mounted) takes its place. Cheap to say each frame.
void Supply(int i, u32 arch);
// The ship of the save in hand, its own model as a card's picture (h2\h2_shipcard.h) `side` px wide as it is shown: its one place (kPicSaved),
// another ship's gone at once, the last few kept to come back to. `ask` false: not asked for yet (a row walked past). 0: no picture of it - none named, or the install has no
// such ship or none that can be drawn (once asked: said in the log)
int SavedShip(u32 arch, int side, bool ask);
// The held target's wire view (h2\h2_wire.h). WireNow: the last one the worker made (FrameIn::wire; a worker that takes none:
// "none of it" for `target`, so the card stands without the view). WireFor: what this frame's card wants; asked of the worker
// when it is not what the last one was made for - while it works, the card keeps the last one, and the ask after it is the newest.
// The worker has one job at a time for these, the threats' models (Models), the target list's icons (Shapes) and the live ships'
// lines (Lines) together.
const h2::WireShot* WireNow(uint32_t target);
void WireFor(const h2::WireAsk& ask);
// The target list's icons (h2\h2_pictures.h kPicShape): the outline of each listed contact's own ship or solar, once a session; where
// its model gives none, the mark of its kind. Each frame that stands; they are among Frame's pictures when they are made.
void Shapes(const h2::Model& m);
// The buttons' pictures: the fixed ones (h2_picread.h EachFixedPicture) and those the model names (h2_pictures.h EachIconPath),
// each read once by the game's rule (h2_picread.h GameIcon) on the worker. Each frame that stands, so the HUD's first frame waits
// for none of them (the game's montage, its sheets): a place draws what it draws without one until its picture comes
void Icons(const h2::Model& m);
// The lines of an archetype's model for the wire over the live ship (h2\h2_shipwire.h); null: being read (asked for at the first
// call); it may have none (ShipLines::why). Keep what it gives for as long as it is used
std::shared_ptr<const h2::ShipLines> Lines(shipshape::Kind kind, u32 arch);
// A model about to be saved (`hud2 model`): the files of the item pictures it names written into it (h2::ArtFile).
void Note(h2::Model& m);
// The module's stop, after archlook::Shutdown (its worker writes here): everything forgotten.
void Shutdown();
// Two lines for `hud2 core status`: the pictures there, and what each file not read said; the models.
std::string Status();
} // namespace h2pics
