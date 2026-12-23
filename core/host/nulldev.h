// FLvibed - the null Direct3D 8 device (TEST ONLY; route 1's world, plan 3 unit R1-3): core\host\nulldev.cpp. A world the bench
// starts with FLVIBED_ENGINE_NULLDEV=1 (and its render off) gets this device from the router's CreateDevice instead of the install's
// chain: no GPU work at all. A player's game never has the variable: nothing here runs then.
#pragma once

namespace nulldev
{
// The device for IDirect3D8::CreateDevice(adapter, type, wnd, flags, pp): `d3d` is the install's real IDirect3D8 (caps, display
// modes and format checks are its answers, so the game takes the paths it takes on this PC). D3D_OK and *out, or a failure code.
HRESULT Create(void* d3d, UINT adapter, DWORD type, HWND wnd, DWORD flags, void* pp, void** out);
bool Is(const void* device);
// one line: objects alive, bytes held for locks, the calls per interface and slot (`engine world`)
void Report(std::string& o);
} // namespace nulldev
