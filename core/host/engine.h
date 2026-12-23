// FLvibed - the silent engine (TEST ONLY; the native bench's way E, audit 326_ unit E0): core\host\engine.cpp. A game started
// by the bench with FLVIBED_ENGINE=1 beside FLVIBED_TEST=1 and FLVIBED_BACKGROUND=1 never shows a window, holds between frames
// and runs one frame per step the bench asks for, changes size through the game's own SetupScreen, and reports the draw
// calls of each frame. A player's game never has these variables: every function here does nothing then.
#pragma once

namespace engine
{
bool On();                  // this process is a silent engine (read once)
bool HidesWindow(HWND h);   // a top-level window of this process, which the engine never shows
void Start();               // from focus::Start (DllMain): the bench's process, the desktop-size lift
void BeforeFrameTimer(void (*pollCommands)()); // the game's frame timer is about to run: the hold
void UiPass(bool begin);    // exe::UiRender begins / ends: the draw calls between are the interface's
void DeviceCreated(void** vtable);             // a new Direct3D 8 device: the draw-call tap
bool NullDevice(); // route 1's world started with FLVIBED_ENGINE_NULLDEV=1 and its render off: CreateDevice gives nulldev.cpp's
void Command(const char* args, char* reply, size_t len); // the `engine` verb
} // namespace engine
