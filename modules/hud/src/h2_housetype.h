// HUD 2's house typefaces in the game (the maintainer's card of 9 Dec 2026, "Ship them with the mod"): once, at HUD 2's first
// frame, the files FLvibed ships in EXE\FLvibed\typefaces\ (modules\hud\data\typefaces\ and tools\bench\type_scheme.tsv, by
// tools\test\deploy.ps1, the package and the Setup) are read: each font file listed in typefaces.tsv whose size and SHA-256
// equal its row is loaded for the game only (AddFontResourceEx FR_PRIVATE: never installed in Windows, gone with the process);
// a house's type counts only when, for each of its five voices' faces, every listed file of that family loaded so and GDI then
// answers the face by name
// (a variable file's named instances need Windows 10 1709: on an older Windows or Wine that house draws the base face).
// Fails closed: no folder, a list or a scheme that does not read, a file missing or changed - those faces are not loaded,
// their houses draw the base face, and one log line says what was loaded and why not.
// The houses themselves are read from EXE\FLvibed\houses\ (h2_game.cpp Houses); a house row's type key is looked up here.
#pragma once
#include "h2/h2_typefaces.h"
#include "ui/hud2_kit.h" // TypeVoice

#include <string>

namespace h2housetype
{
// a usable type by its key (a house's Look::type); null: none, or not loaded ("" and BASE are the base face, not a type here)
const h2::TypeFaction* Type(const char* key);
// a voice's face as GDI takes it (the scheme's UTF-8)
std::wstring FaceW(const h2::TypeStyle& s);
// a type's Body as the draw kit asks for it (hud2_kit.h Look); "" and one that is not loaded: the base face as HUD 2's renderer draws it
hud2kit::TypeVoice KitFace(const char* key);
} // namespace h2housetype
