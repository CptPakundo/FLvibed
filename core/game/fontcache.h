// FLvibed - a face's raster (core\game\fontraster.h RasterizeFont) built once and kept (plan_050 row P, the speed agent: HUD 2's
// new renderer's first frame built every size of its label face through GDI, 100-700 ms in the game, the bench's 30-60 ms
// for 9 sizes; a screen or HUD size change built them all again). Kept in memory for the process and, when the host names a
// folder, on disk: one file a face, size, weight, slant and character set, holding the raster's metrics and its glyphs'
// boxes (the coverage outside them is 0, as RasterizeFont packs it), so a later start reads it in place of GDI.
// The answer is always RasterizeFont's own, byte for byte, or none: a file is used only when it reads whole (its length and
// checksum), names the same ask, and was written for the same font and system - the face's 'head' table and data size as
// GDI holds them now, the Windows build, the font smoothing settings - and, once a face a process, a probe ('8' and '?'
// rasterised by GDI now) equals the file's glyphs; anything else is rasterised by GDI and written again. Writing is
// best-effort (a read-only folder: no file, said once in the log). Hosts: HUD 2's new renderer in the game
// (modules\hud\src\h2_game.cpp, the game's folder) and on the bench (tools\bench\flight\host.cpp); tests\unit\fontcache_test.cpp.
#pragma once
#include "letters.h"

#include <string>

namespace fontcache
{
struct Counts
{
    unsigned memory = 0, disk = 0, gdi = 0, stored = 0, refused = 0; // answers from each; files written; files not used
};
// RasterizeFont(out, face, px, weight, chars, italic, smoothSmall true)'s answer, from memory, `dir`'s file (empty: no disk) or GDI
bool Rasterize(render::Raster& out, const wchar_t* face, int px, int weight, const std::wstring& chars, bool italic, const std::wstring& dir);
// THE LETTERS a text asks of a face past those (letters.h: in the face itself, or in the one that stands in for it): what `words`
// need, and every one made before for this ask, into `out` (`words` empty: those alone, and no file is looked for that is not
// there). They grow by use and are kept so - in memory, and in one file a face, size, weight and slant beside the rasters', written
// again as it grows by a sixteenth and used only while the same faces stand in (letters::Faces). kLettersMost at most, the first met
// then forgotten (said once in the log). False: GDI does not give the face.
constexpr size_t kLettersMost = 4096;
bool Letters(letters::Set& out, const wchar_t* face, int px, int weight, bool italic, const std::vector<std::wstring>& words, const std::wstring& dir);
// the folder of a game's files: FLvibed_fontcache beside the DLL (empty: no disk)
const std::wstring& Folder();
Counts Now();
void Forget(); // the memory and the probes forgotten (a test; the bench's cold measure)
} // namespace fontcache
