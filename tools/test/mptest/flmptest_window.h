// TEST-ONLY: a window as another mod makes one, so what FLvibed does with such a window can be seen on a world (neither supported install
// has a mod that opens its own). Made by the game's own control factories from this DLL, so the game's control maker sees a module that is
// neither the game nor FLvibed: a top-level box, a title, a line, two buttons with their words. Its presses are counted here, by its
// own message handler, as a mod's would be. Asked for by the bench: `flbench world start <k> testmod=1` loads the DLL,
// `read <k> call flmptest.dll!TestWindow <op>` calls it on the game's thread; its presses are logged in SAVE\mptest\mptest.log.
// And an alert as another mod adds one (TestAlert, below). The addresses are Freelancer.exe 1.1's (core\flexe.h CreateIconButton,
// CreateTextControl, CreateStaticControl, VtIconButton, TargetableObjects).
namespace testwindow
{
typedef u32(__thiscall* IconButtonFn)(u32 parent, const char* name, const char* mesh, const char* mesh2, const char* sound, const char* action, const float* pos,
                                      const char* hardpoint, const float* half, int noMesh, int actionButton, int noColour, int noZ, u32 ids, u32 ids2, u32 command);
typedef u32(__thiscall* TextControlFn)(u32 parent, const char* name, const char* font, const float* pos, int, float width, float height, float scale, u32 ids, int align,
                                       int, int);
typedef u32(__fastcall* MessageFn)(u32 self, void* edx, u32 msg, u32 id, u32 param);
const u32 kIconButton = 0x5A0C90, kTextControl = 0x5A0E30, kStaticControl = 0x5A0DB0, kVtIconButton = 0x5E15F4, kTargetableObjects = 0x674B70, kMesh = 0x84;
const u32 kState = 0x6C, kMeshEntry = 0x338; // (a button without a mesh keeps garbage there: docs\game\menus.md "HUD 2 hotspots")
const int kSlots = 46, kMessage = 0xA8 / 4;
u32 g_vt[kSlots + 1], g_root, g_button[3], g_clicks[3], g_alert, g_slider;

u32& At(u32 a) { return *reinterpret_cast<u32*>(a); }
void State(u32 ctl, u32 bits) { At(ctl + kState) = (At(ctl + kState) & ~0xBu) | bits; } // 1 its update, 2 drawn, 8 the pointer's

u32 __fastcall Message(u32 self, void* edx, u32 msg, u32 id, u32 param)
{
    for (int i = 0; i < 3; ++i)
        if (id && id == g_button[i])
        {
            if (msg == 0x26 || msg == 0x27) // (a click's release, a double click's)
                ++g_clicks[i], Log("test window: button %d pressed", i);
            return 0;
        }
    return reinterpret_cast<MessageFn>(At(kVtIconButton + kMessage * 4))(self, edx, msg, id, param);
}

u32 Button(u32 parent, const char* name, const float* pos, const float* half)
{
    const u32 b = reinterpret_cast<IconButtonFn>(kIconButton)(parent, name, nullptr, nullptr, parent ? "ui_select_item" : nullptr, nullptr, pos, nullptr, half, 0, 1, 0, 0, 0, 0, 0);
    if (b)
        At(b + kMeshEntry) = 0;
    return b;
}
void Words(u32 parent, const char* name, float y, float x, const wchar_t* words)
{
    // (x, y) the middle; the last 1: the place is the text's top left corner from the start (0: the game moves it by half the size later, on some)
    const float w = 0.27f, h = 0.03f, pos[3] = {x - w / 2, y + h / 2, -1.0f};
    const u32 t = reinterpret_cast<TextControlFn>(kTextControl)(parent, name, "ButtonText", pos, 0, w, h, 1.5f, 0, 1, 0, 1);
    if (!t)
        return;
    reinterpret_cast<MessageFn>(At(At(t) + kMessage * 4))(t, nullptr, 0x1D, reinterpret_cast<u32>(words), 0);
    State(t, 3);
}

// 1 opens it (made the first time), 0 closes it, 2 how often its buttons were pressed (a byte each); 3 opens it with its
// second button named as one that leads out of it, 4 as a shop's (BuyButton1, BuyButton2, the corner one its way out), 5 with a slider beside them
extern "C" __declspec(dllexport) u32 __cdecl TestWindow(u32 op)
{
    if (op == 2)
        return g_clicks[0] | g_clicks[1] << 8 | g_clicks[2] << 16;
    if (op && !g_root)
    {
        memcpy(g_vt, reinterpret_cast<const void*>(kVtIconButton - 4), sizeof g_vt);
        g_vt[1 + kMessage] = reinterpret_cast<u32>(&Message);
        const float zero[3] = {}, half[3] = {0.05f, 0.015f, 0}, left[3] = {-0.055f, 0.345f, -1.0f}, right[3] = {0.055f, 0.345f, -1.0f};
        g_root = Button(0, "TestModWindow", zero, zero);
        if (!g_root)
            return 0;
        At(g_root) = reinterpret_cast<u32>(g_vt + 1);
        // (top middle, its buttons on the maneuver bar's: a press there lies on both)
        Words(g_root, "TestModTitle", 0.29f, 0, L"TRADE COMPUTER");
        Words(g_root, "TestModLine", 0.25f, 0, L"Sell 20 units of Gold here?");
        // (the third far off, in the bottom left corner: one box round them all would be most of the screen)
        const float corner[3] = {-0.6f, -0.36f, -1.0f};
        g_button[0] = Button(g_root, "TestModYes", left, half), g_button[1] = Button(g_root, "TestModNo", right, half);
        g_button[2] = Button(g_root, "TestModCorner", corner, half);
        Words(g_root, "TestModYesText", left[1], left[0], L"SELL");
        Words(g_root, "TestModNoText", right[1], right[0], L"LEAVE");
        for (u32 b : g_button)
            if (b)
                State(b, 0xB);
    }
    if (op == 5 && !g_slider) // (the game's ScrollControl as its factory 0x5A0EF0 makes it, no drawing given)
        g_slider = reinterpret_cast<u32(__cdecl*)(const char*, const char*, u32, u32)>(0x59DB20)("TestModSlider", "ScrollControl", g_root, 0);
    if (g_slider)
        State(g_slider, op == 5 ? 9 : 0);
    static const char* const kNamed[6][3] = {{}, {"TestModYes", "TestModNo", "TestModCorner"}, {}, {"TestModYes", "TestModClose", "TestModCorner"},
                                             {"BuyButton1", "BuyButton2", "TestModClose"}, {"BuyButton1", "BuyButton2", "TestModClose"}};
    for (int i = 0; i < 3 && op < 6 && kNamed[op][0]; ++i)
        if (g_button[i])
            strcpy_s(reinterpret_cast<char*>(g_button[i] + 0x18), 32, kNamed[op][i]);
    if (g_root)
        State(g_root, op ? 3 : 0);
    return g_root;
}

// An alert as another mod adds one: a picture beside the game's own (a child of Targetable_Objects, made as the game makes LagAlert,
// 0x4E9B2C), shown and hidden by its state bits on a change alone. 1 shows it (made the first time), 0 hides it, 2 its drawing's handle
extern "C" __declspec(dllexport) u32 __cdecl TestAlert(u32 op)
{
    typedef u32(__thiscall* StaticFn)(u32 parent, const char* name, const char* mesh, const float* pos, const char*, const float* half, int, int, int, int, int, int, int,
                                      int, int, int, const float*);
    const u32 objects = At(kTargetableObjects); // (the HUD's indicators: the control stands 0x38 in)
    if (!objects)
        return 0;
    static u32 owner = 0;
    if (owner != objects)
        g_alert = 0, owner = objects; // (the game made its HUD again: the old one went with it)
    if (op == 2)
        return g_alert ? At(g_alert + kMesh) : 0;
    if (op && !g_alert)
    {
        const float pos[3] = {0.0f, 0.12f, -0.6f}, half[3] = {0.018f, 0.018f, 0}, turned[3] = {};
        g_alert = reinterpret_cast<StaticFn>(kStaticControl)(objects + 0x38, "HUD_TestJammerAlert", "Interface\\hud\\hud_shieldgaugeicon.3db", pos, nullptr, half, 0, 0, 0, 1, 0, 0,
                                                             1, 0, 0, 0, turned);
    }
    if (g_alert)
        State(g_alert, op ? 3 : 1);
    return g_alert;
}
} // namespace testwindow
