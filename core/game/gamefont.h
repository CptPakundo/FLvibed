// FLvibed - the game's own fonts, resolved once per module part so FLvibed's text shares the game's typefaces: the label
// face (Agency FB in every known build: HUD labels, the objective banner, the Options screen's rows) and the body face
// (Arial Unicode MS: lists, tooltips, infocards; the widest character coverage). Moved out of modules\subtitles\src\impl\
// display.cpp on 25 Oct 2026 (the UI build) so the options page and the pad HUD share it; one instance for the whole
// logic (core\game).
//
// Resolution (fix-text, 25 Oct 2026; the vanilla 1.1 run found Segoe UI everywhere): the faces' names come from the
// game's DATA\FONTS\fonts.ini [TrueType] (nickname HudSmall = the label face, ListText = the body face; the names above
// when absent), the file read as text (HDE) or binary BINI (vanilla); the game's font files - fonts.ini [FontFiles] path = ...
// - loaded for this process only (FR_PRIVATE), as the game itself loads them (HDE ships the TTFs there); then each face:
//   - when it appeared with those files: the game's files';
//   - else the sourcing hook decides, when one is set and its setting is on (core\game\fontsource.h, in the game's logic;
//     hud_font_source 1..3, 3 the default since 18 Dec 2026), in the maintainer's order of 4 Dec 2026: the running install's DATA\FONTS, the other Freelancer
//     installs, Windows' installed fonts and the PC's font files, then the pinned downloads; nothing found: the fallback;
//   - else (no hook - the bench links none -, or its setting 0: the hook answers kSourcerOff) as before the hook: the same face installed in
//     Windows (vanilla's installer puts Agency FB into Windows\Fonts, its DATA\FONTS has none; counted the game's files' when
//     they loaded too), else the fallback, Segoe UI.
// One log line names the source of each face.
#pragma once
#include "common.h"

#include <string>

namespace gamefont
{
// Resolves the faces once; true when the label face resolved (game files or Windows), false = the Segoe UI fallback.
// The game's DATA folder is found from the running exe (...\EXE\..\DATA\).
bool Load();
// The same resolution from a DATA folder given explicitly (`dataDir` ends in a backslash: "<install>\DATA\"), each
// call anew - a program with no game, such as the design bench, loads the font files of the install it was given. Load
// calls it once with the game's own folder.
bool LoadFrom(const std::wstring& dataDir);
// The label face (Agency FB when it resolves, else Segoe UI) and its weight the game's labels read best with.
const wchar_t* LabelFace();
int LabelWeight();
// The body face (Arial Unicode MS when it resolves, else Segoe UI).
const wchar_t* TextFace();
int TextWeight();
// Where a face came from: 1 the game's DATA\FONTS files, 2 Windows' installed fonts, 3..6 the sourcing hook's (fontsrc::Source:
// another install, a PC font file, HD Edition's GitHub copy, font.download's copy), 0 the fallback.
int LabelSource();
int TextSource();
// The sourcing hook: asked with the DATA folder and every face that did not appear with the game's own font files; its
// fontsrc::Source (0: nothing found, the fallback), or kSourcerOff while sourcing is off (gamefont then answers as before the hook).
// SetSourcer returns the hook it replaces (null: none).
constexpr int kSourcerOff = -1;
using Sourcer = int (*)(const std::wstring& dataDir, const std::wstring& face);
Sourcer SetSourcer(Sourcer s);
// The next Load resolves anew (the unit tests, after a LoadFrom of their own).
void Forget();
} // namespace gamefont
