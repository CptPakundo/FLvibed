// FLvibed - the mission message box's reads and actions (missionbox_screen.h).
#include "missionbox_screen.h"

#include "parked.h"
#include "game/nnwin.h"
#include "game/room.h"
#include "flexe.h"
#include "safemem.h"
#include "hook.h"
#include "ui/ui.h"
#include "ui/winplates.h"

#include <windows.h>

namespace missionboxscreen
{
bool IsBox(u32 root)
{
    // (the same class makes the cargo demand's drop-cargo form and the death / mission-failed dialog: the popup is the box that
    // shows one of its own answers; by the button shown and its window, as the pad finds it: baseinfo's lookup is the docked screens')
    if (!root || IsDropForm(root))
        return false;
    for (const int b : {missionbox::Ok, missionbox::Yes, missionbox::No, missionbox::Later})
        if (screens::InWindow(uiclick::FindVisible(missionbox::kButtonName[b]), root))
            return true;
    return false;
}

unsigned Shown()
{
    unsigned m = 0;
    for (int i = 0; i < missionbox::kButtons; ++i)
        if (uiclick::FindVisible(missionbox::kButtonName[i]))
            m |= 1u << i;
    return m;
}

bool Answer(int b)
{
    // (every answer closes the box: the window's own button pressed by parked's one borrowed click)
    const char* n = missionbox::Name(b);
    return n && screens::PressClose(n);
}

// ---- the drop-cargo form
bool IsDropForm(u32 root)
{
    u32 vt = 0;
    return root && winplates::R32(root, vt) && exe::VtMissionMessage.is(vt) && winplates::Child(root, "DropCargoButton") &&
           winplates::Child(root, "DCCancelButton");
}

bool DropFormUp()
{
    for (const uintptr_t r : ui::VisibleRoots())
        if (IsDropForm(static_cast<u32>(r)))
            return true;
    return false;
}

// The box's words: it keeps them as a FmtStr and shows them in a rich text, which has no reader; the game's own formatter
// makes the same text.
static bool FormatBox(wchar_t* out, int max)
{
    if (!exe::FmtStrFormat.ok() || !exe::MissionMessageFmt.ok() || max < 2)
        return false;
    out[0] = 0;
    __try
    {
        hk::Call<int(__fastcall*)(const void*, void*, wchar_t*, int)>(exe::FmtStrFormat, reinterpret_cast<const void*>(exe::MissionMessageFmt.get()), nullptr, out, max - 1);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
    out[max - 1] = 0;
    return out[0] != 0;
}

bool ReadText(std::wstring& out)
{
    static wchar_t text[0x1000]; // (the game's own buffer's length)
    // (a text that is a whole infocard - a mod's - is read from the control, which parses it: dialog_screen.cpp)
    return FormatBox(text, 0x1000) && !(out = text).empty() && out.find(L"<RDL") == std::wstring::npos;
}

bool ReadDrop(u32 root, missionbox::Drop& d)
{
    // the demanding ship's name over the game's words, DROP CARGO and CANCEL as the game words them (its X is the same as CANCEL)
    const auto word = [&](const char* name, std::wstring& out) { return winplates::TextOf(winplates::Child(root, name), out); };
    wchar_t demand[512];
    if (!IsDropForm(root) || !FormatBox(demand, 512) || !word("DropCargoText", d.acceptText) || !word("DCCancelText", d.cancelText))
        return false;
    d.text = demand;
    (void)word("MissionMessageTitle", d.title);
    float t = -1;
    d.elapsed = safemem::Read(root + missionbox::kDropElapsedAt, &t, sizeof(t)) && t >= 0 && t <= missionbox::kDropSeconds ? t : -1;
    return true;
}

std::string Open(u32 buttons, u32 caption, u32 text)
{
    if (nnwin::Multiplayer())
        return "uiskin popup: single player only (the box is the server's to open)";
    HMODULE server = GetModuleHandleA("server.dll"), common = GetModuleHandleA("common.dll");
    if (!server || !common || !exe::OwnClientId.ok())
        return "uiskin popup: server.dll / common.dll not loaded";
    // (FmtStr is a struct in one header set, a class in another: both manglings)
    auto pop = reinterpret_cast<int(__cdecl*)(u32, const void*, const void*, u32)>(GetProcAddress(server, "?PopUpDialog@Player@pub@@YAHIABUFmtStr@@0I@Z"));
    if (!pop)
        pop = reinterpret_cast<int(__cdecl*)(u32, const void*, const void*, u32)>(GetProcAddress(server, "?PopUpDialog@Player@pub@@YAHIABVFmtStr@@0I@Z"));
    auto ctor = reinterpret_cast<void(__thiscall*)(void*, u32, const void*)>(GetProcAddress(common, "??0FmtStr@@QAE@IPBUVal@0@@Z"));
    auto dtor = reinterpret_cast<void(__thiscall*)(void*)>(GetProcAddress(common, "??1FmtStr@@QAE@XZ"));
    if (!pop || !ctor || !dtor)
        return "uiskin popup: an export is missing";
    u32 client = 0;
    safemem::Read(exe::OwnClientId.get(), &client, 4);
    alignas(8) unsigned char c[0x40] = {}, m[0x40] = {};
    ctor(c, caption, nullptr);
    ctor(m, text, nullptr);
    const int r = pop(client, c, m, buttons);
    dtor(c), dtor(m);
    return "uiskin popup: buttons " + std::to_string(buttons) + " caption " + std::to_string(caption) + " text " + std::to_string(text) +
           " returned " + std::to_string(r);
}
} // namespace missionboxscreen
