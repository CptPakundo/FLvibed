// FLvibed design bench - a saved source redrawn in seconds (audit 321_ section 6, unit B6): `flbench serve` watches every
// file the bench is built from and, when one is saved:
//   * a file only HUD 2's core library is built from (core_api.h: the five sources and the headers only they include):
//     the library's changed sources are compiled again with the compiler's environment build.cmd recorded (no vcvarsall),
//     linked against the program's exports into build\bench\hot\<run>_<n>\, loaded (benchcore::Use, which refuses one
//     whose structs differ) and the window redraws;
//   * a file the program is built from too (a header both include, ui_meta.h, the bench's own sources): the whole bench is
//     built again (tools\build\buildlock.ps1 bench) and the server hands over to the new program on the same port (the launcher,
//     app\bench_app.ps1, starts it; the window carries on).
//   * a look file (modules\hud\data\looks\) or a draft over them (tools\bench\drafts\<name>\, the live editor: WP2 step 3):
//     data, read at each picture - nothing built; /api/hot's "data" counts these saves and the window draws again.
// What it did and how long each step took is the window's (/api/hot) and `flbench hot`'s (one rebuild from the command
// line, the same steps: Main below). Nothing here runs in the game.
#pragma once
#include <string>
#include <vector>

namespace benchhot
{
// Arms the watcher for the bench built from `root` (the FLvibed folder): build\bench\core\recipe.txt, env.txt and the
// objects' dependency lists, as build.cmd bench wrote them. False and the reason when the build left no recipe (an older
// build: the window then says reloads are off).
bool Arm(const std::string& root, std::string& why);
bool Armed();
// One step, from the server's loop (cheap: a look at the change notifications, the build's process): starts a build when
// a watched file changed and settled, loads what it built. True when the core in use changed in this step.
bool Poll();
// A full build finished: the server should end so the launcher starts the new program (exit with RestartCode()).
bool WantsRestart();
constexpr int RestartCode() { return 75; }
// The next draw after a reload ends: the time from the save to the picture is recorded.
void PictureDone();
// The watcher's state for the window: {"armed", "gen", "data", "state", "changed", "message", "log", the times in ms}.
std::string StatusJson();
// Build the core library again from its sources now, as a save would (/api/rebuild with full=0), or the whole bench (full).
void Request(bool full);

// Since hotcore (9 Dec 2026) the library holds HUD 2's new renderer too: every .cpp of the recipe's glob folders
// (modules\hud\src\h2\: a new element file joins with no recipe edit, a deleted one leaves) and its bench side
// (core\h2_lib.cpp: `flbench core`, the Live place). A reload that loaded is made the bench's own (its objects, header lists
// and the library into build\bench\, the recipe written again), so a command started after it draws with what was saved.
//
// Refresh: the library brought up to its sources once per process, before the first draw of a command (core_proxy.cpp
// Current; FLBENCH_HOT=0 skips it) and at the server's start: each source whose object is older than a file it is built from
// (or that has none) compiled again, linked, loaded and checked (benchcore::Use) and made the bench's. One at a time per
// build folder (a named lock: a second command waits, then finds it fresh). 0 up to date (or no recipe: nothing to compare),
// 1 built (`said` the times), 3 a saved file the program is built from too, or a library on other structs (the whole bench:
// tools\build\buildlock.ps1 bench), 5 it did not build or load (`said` the compiler's errors).
int Refresh(const std::string& root, std::string& said);
// `flbench hot [--check]`: Refresh from the command line (the times printed; exit 0 built or up to date, 3, 5 as above);
// --check lists what is stale and builds nothing (exit 0 none, 1 some, 3 some only the whole bench can take).
int Main(int argc, char** argv);
} // namespace benchhot
