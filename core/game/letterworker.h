// FLvibed - the worker that makes letters (letters.h), for whoever draws them: HUD 2's renderer (modules\hud\src\h2_game.cpp) and the
// draw layer's fonts (render.h TakeLetters). A worker of its own: Windows can take seconds to open a face for the first time, and no
// other thread - the game's, the looks worker's, which HUD 2's frames wait for - stands still for that. It starts with the first
// letter asked: a player who meets none has no thread.
#pragma once
#include <atomic>
#include <functional>

namespace letterworker
{
// a job into its line; false: not run (it cannot start, or a job before faulted)
bool Run(std::function<void()> job);
// A caller on a thread that may wait a little (the looks worker, making a page's first frame: better whole than quick) has so many ms
// from Allow on in all; Hold waits for a job's end within them. True: it is done
void Allow(unsigned ms);
bool Hold(const std::atomic<bool>& done);
void Stop(); // the jobs not begun forgotten, the thread joined (idempotent; the next Run starts it again)
} // namespace letterworker
