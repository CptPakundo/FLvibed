// FLvibed's native buttons (the host's core, docs\design\autopilot.md "The autopilot button on the maneuver bar" and settings.md 3.1, the UI build record, private): the maneuver bar's fifth
// button, and the FLVIBED page button of the game's Options screen with its page switch.
// Both are the game's own controls, created through its factories (core\flexe.h CreateIconButton / CreateTextControl) and parented to the game's windows, so hit test, hover, click sound and the click-vs-fire
// arbitration are the game's; their clicks reach the controller logic through ImplApi v3 OnUiButton (main.cpp
// UiButtonClicked), their state comes from the logic through HostApi v18 SetUiButton. Everything fails closed: an
// unresolved symbol or an unexpected window layout creates nothing and logs which button stays off.
#pragma once
#include "common.h"

#include <string>

namespace uibtn
{
// The detours (after exe::ResolveAll): NN_Preferences' InitElements and message handlers at the host's start, the bar's
// frame sizer and message handler when its module starts.
void Install();
void InstallBar();
// The game has laid the maneuver bar out (the router's event): the bar button goes beside the game's.
void AfterManeuverLayout(u32 part);
// Once per frame, before the logic runs: validates the tracked controls against the game's control list (a HUD or
// window rebuilt by the game destroyed ours with it), so no dangling pointer is used this frame.
void OnFrame();
// At the start of the game's UI pass (before any control is drawn): keeps the game's page hidden while FLvibed's page
// shows (the game re-shows its labels every frame).
void BeforeUiDraw();
// Debug `uibtn mesh <path>`: the bar button's mesh name for the next HUD build (a probe for a shipped .3db; empty = none).
void SetBarMesh(const char* path);
// HostApi v18
void SetUiButton(int id, bool shown, bool lit, bool enabled, bool drawn);
bool UiButtonRect(int id, float* cx, float* cy, float* hw, float* hh);
// HostApi v22: HUD 2's hotspots (invisible icon buttons in a host-created top-level box; uibtn.cpp "HUD 2's hotspots").
int SetHudHotspots(const HudHotspot* spots, int count);
int HudHotspotHovered();
int OptionsPageState();
bool ShowOptionsPage(bool on);
// Debug (the host's `uibtn` command): the buttons' state, controls and the last placement.
std::string Status();
// Debug: a click on one of our buttons by id, through the same path as the game's release (test aid).
bool DebugClick(int id);
} // namespace uibtn
