// FLvibed - the interface fit's sites in Freelancer.exe (v1.1 code; HD Edition 0.7.1's exe is the same code at these
// addresses). Data only, for interfacefit.cpp; the rules are interfacefit_rules.h.
//
// These are operands, not functions: the same lists Jason Hood's JFLP and HUD Shift patch (their sources: research\tools\
// adoxa\jflpsrc\jflp.c 1.27, research\repos\HudShift\HudShift.ini with HD Edition's DATA\INTERFACE\HudShift.ini), so they are
// kept here as a table instead of core\flexe.h symbols. Each one is verified in the live code before anything is written:
// a width read's opcode bytes and its operand (the address of exe::ScreenW), a position's value as vanilla 1.1 ships it
// (read 18 Nov 2026 from instance vanilla11c's Freelancer.exe). A site that does not match fails closed: the width reads all
// or none, a HUD group whole or not at all.
#pragma once
#include <cstdint>

namespace interfacefit
{
// A read of the screen's width (`[0x610850]` or `push 0x610850`): the 32-bit operand at `va`, the opcode's last two bytes
// before it. JFLP's ADDR_FONT0..9, ADDR_TICKER, ADDR_XHAIR1/2 and ADDR_NAVMAP; not its five mouse reads (the cursor's speed,
// which FLvibed's own cursor follows too: unchanged).
struct WidthSite
{
    uint32_t va;
    uint8_t op[2];
};
constexpr WidthSite kWidthSites[] = {
    {0x412E8D, {0x8B, 0x2D}}, // the text's shadow offset
    {0x415C27, {0x00, 0x68}}, {0x415CC7, {0x8B, 0x1D}}, {0x415DB4, {0x52, 0x68}}, // the fonts' size (0x415C26 .. 0x41739D)
    {0x416137, {0x00, 0x68}}, {0x41615A, {0x8B, 0x0D}}, {0x4161FE, {0x8B, 0x0D}}, {0x41637F, {0x8B, 0x15}},
    {0x4165C1, {0x00, 0x68}}, {0x416663, {0x00, 0xA1}}, {0x41678A, {0x8B, 0x0D}},
    {0x416871, {0x00, 0x68}}, {0x416913, {0x00, 0xA1}}, {0x416A3A, {0x8B, 0x0D}},
    {0x416B41, {0x00, 0x68}}, {0x416BE3, {0x00, 0xA1}}, {0x416D0A, {0x8B, 0x0D}},
    {0x416E11, {0x00, 0x68}}, {0x416E96, {0x00, 0xA1}}, {0x416EAE, {0xF8, 0x68}},
    {0x417131, {0x00, 0x68}}, {0x4171B6, {0x00, 0xA1}}, {0x4171CE, {0xF8, 0x68}},
    {0x417301, {0x00, 0x68}}, {0x417386, {0x00, 0xA1}}, {0x41739E, {0xF8, 0x68}},
    {0x4D34FC, {0xDB, 0x05}}, {0x4D37D8, {0xDB, 0x05}}, // the contact list's clip
    {0x4A5CBE, {0xDB, 0x05}},                           // the news ticker
    {0x4F2121, {0xDB, 0x05}}, {0x4F2143, {0xDB, 0x05}}, // the crosshair
    {0x499A3C, {0xFF, 0xA1}},                           // the nav map's picture size
};

// The UI camera's angle: `push 0x41D9BA5E` (27.216) at 0x59D5FC in its build 0x59D5A0, the float at +1.
constexpr uint32_t kFovPush = 0x59D5FC;
constexpr uint32_t kFovBits = 0x41D9BA5Eu;
// The nav map's camera angle: `fld [0x67DC90]` (the UI camera's +0x98) at 0x495B88; JFLP points it at the 4:3 angle.
constexpr uint32_t kNavFovLoad = 0x495B88;
constexpr uint32_t kUiCameraFovOffset = 0x98;
// The gauges' bar width, a double (0.125).
constexpr uint32_t kBarWidth = 0x5D7E58;

// A HUD Shift position: an x in interface units at `va` (a float immediate or data, or one of the main menu's two doubles),
// moved by side x dx x scale. `group`: the items that move together (HUD Shift's [Group]s with location left or right;
// its top / bottom-only groups do not move sideways). `original`: vanilla 1.1's value.
struct ShiftSite
{
    uint32_t va;
    uint8_t group;
    int8_t side; // -1 left, +1 right
    bool isDouble;
    float scale;
    float original;
};
// 0 the main menu's buttons and their slide-in, 1 the version text, 2 the Neural Net buttons (top right), 3 the arrival text,
// 4 the comm window, 5 / 6 the left / right alerts, 7 / 8 the chat output (normal / trading), 9 the contact list (bottom
// left), 10 the weapon list (bottom right)
constexpr int kShiftGroups = 11;
constexpr ShiftSite kShiftSites[] = {
    {0x5E28C8, 0, -1, true, 1.000f, -0.4550f},  {0x566652, 0, -1, false, 1.000f, -0.4550f}, {0x5667B2, 0, -1, false, 1.000f, -0.4550f},
    {0x574671, 0, -1, false, 1.000f, -0.3300f}, {0x5E28D0, 0, +1, true, 1.000f, 0.4550f},   {0x56DDA5, 1, +1, false, 1.000f, 0.3200f},
    {0x574862, 1, +1, false, 1.000f, 0.3200f},  {0x45B95D, 2, +1, false, 1.000f, 0.4030f},  {0x45B9B5, 2, +1, false, 1.000f, 0.3620f},
    {0x45BA2B, 2, +1, false, 1.250f, 0.4560f},  {0x45BA5E, 2, +1, false, 1.250f, 0.4560f},  {0x45BAD9, 2, +1, false, 1.250f, 0.4560f},
    {0x45BB24, 2, +1, false, 1.250f, 0.5040f},  {0x45BB86, 2, +1, false, 1.250f, 0.5040f},  {0x45BBFF, 2, +1, false, 1.250f, 0.5040f},
    {0x45BC56, 2, +1, false, 1.250f, 0.4080f},  {0x45BCAC, 2, +1, false, 1.250f, 0.4080f},  {0x4BCDC7, 2, +1, false, 1.250f, 0.4080f},
    {0x4BCEE7, 2, +1, false, 1.250f, 0.4080f},  {0x45BD25, 2, +1, false, 1.250f, 0.4080f},  {0x45BD93, 2, +1, false, 1.250f, 0.5520f},
    {0x45BDD2, 2, +1, false, 1.250f, 0.5520f},  {0x45BE4B, 2, +1, false, 1.250f, 0.5520f},  {0x45BEC5, 2, +1, false, 1.250f, 0.6000f},
    {0x45BEE8, 2, +1, false, 1.250f, 0.6000f},  {0x45BF71, 2, +1, false, 1.250f, 0.6000f},  {0x45BFF5, 2, +1, false, 1.250f, 0.3600f},
    {0x45C028, 2, +1, false, 1.250f, 0.3600f},  {0x45C0A1, 2, +1, false, 1.250f, 0.3600f},  {0x45C0F0, 2, +1, false, 1.250f, 0.3120f},
    {0x45C14E, 2, +1, false, 1.250f, 0.3120f},  {0x45C1C7, 2, +1, false, 1.250f, 0.3120f},  {0x45AC02, 3, -1, false, 1.000f, -0.4500f},
    {0x4CB7DB, 4, -1, false, 1.000f, -0.5100f}, {0x4CD798, 4, -1, false, 2.392f, -1.0680f}, {0x4CD862, 4, -1, false, 0.362f, -0.1617f},
    {0x4E9A02, 5, -1, false, 0.600f, -0.1260f}, {0x4E9B70, 5, -1, false, 0.600f, -0.1260f}, {0x4E9908, 6, +1, false, 0.600f, 0.1260f},
    {0x4E9ACE, 6, +1, false, 0.600f, 0.1260f},  {0x5CEEC4, 7, -1, false, 1.000f, -0.5100f}, {0x5CEED4, 8, -1, false, 1.000f, -0.2750f},
    {0x4E0F63, 9, -1, false, 0.910f, -0.3405f}, {0x4E1548, 9, -1, false, 1.500f, -0.3860f}, {0x4CFB69, 9, -1, false, 1.000f, -0.2670f},
    {0x4CFB92, 9, -1, false, 1.000f, -0.3230f}, {0x4E098D, 9, -1, false, 1.000f, -0.2960f}, {0x4E0A80, 9, -1, false, 1.000f, -0.3870f},
    {0x4E0FE7, 9, -1, false, 1.000f, -0.4105f}, {0x4E10FF, 9, -1, false, 1.000f, -0.4880f}, {0x4E1145, 9, -1, false, 1.000f, -0.4880f},
    {0x4E1180, 9, -1, false, 1.000f, -0.4880f}, {0x4E11E2, 9, -1, false, 1.000f, -0.4880f}, {0x4E1247, 9, -1, false, 1.000f, -0.2620f},
    {0x4E12B4, 9, -1, false, 1.000f, -0.2620f}, {0x4E175C, 9, -1, false, 1.000f, -0.4900f}, {0x4E12EF, 9, -1, false, 1.000f, -0.4110f},
    {0x4E1394, 9, -1, false, 1.000f, -0.4110f}, {0x4E1401, 9, -1, false, 1.000f, -0.4450f}, {0x4E143E, 9, -1, false, 1.000f, -0.4450f},
    {0x4E14DB, 9, -1, false, 1.000f, -0.2020f}, {0x4E158E, 9, -1, false, 1.000f, -0.3430f}, {0x4E1622, 9, -1, false, 1.000f, -0.3770f},
    {0x4E168F, 9, -1, false, 1.000f, -0.4790f}, {0x4E16D9, 9, -1, false, 1.000f, -0.2780f}, {0x4E3046, 9, -1, false, 1.000f, -0.3750f},
    {0x4E3076, 9, -1, false, 1.000f, -0.4790f}, {0x4E308E, 9, -1, false, 1.000f, -0.4790f}, {0x4E30BE, 9, -1, false, 1.000f, -0.4110f},
    {0x4E30D6, 9, -1, false, 1.000f, -0.4110f}, {0x4E3106, 9, -1, false, 1.000f, -0.4110f}, {0x4E311E, 9, -1, false, 1.000f, -0.4110f},
    {0x4E314E, 9, -1, false, 1.000f, -0.4450f}, {0x4E3166, 9, -1, false, 1.000f, -0.4450f}, {0x4E318C, 9, -1, false, 1.000f, -0.4450f},
    {0x4E31A4, 9, -1, false, 1.000f, -0.4450f}, {0x4E31DE, 9, -1, false, 1.000f, -0.3430f}, {0x4E31F6, 9, -1, false, 1.000f, -0.3430f},
    {0x4E3226, 9, -1, false, 1.000f, -0.3770f}, {0x4E323E, 9, -1, false, 1.000f, -0.3770f}, {0x4E326E, 9, -1, false, 1.000f, -0.4105f},
    {0x4E3286, 9, -1, false, 1.000f, -0.4105f}, {0x4E3442, 9, -1, false, 1.000f, -0.4020f}, {0x4E34B3, 9, -1, false, 1.000f, -0.4650f},
    {0x4E34DF, 9, -1, false, 1.000f, -0.3970f}, {0x4E350B, 9, -1, false, 1.000f, -0.3970f}, {0x4E3537, 9, -1, false, 1.000f, -0.4310f},
    {0x4E3563, 9, -1, false, 1.000f, -0.4310f}, {0x4E3592, 9, -1, false, 1.000f, -0.2950f}, {0x4E35C1, 9, -1, false, 1.000f, -0.3290f},
    {0x4E35E9, 9, -1, false, 1.000f, -0.3630f}, {0x4E3792, 9, -1, false, 1.000f, -0.3790f}, {0x4E37F0, 9, -1, false, 1.000f, -0.3750f},
    {0x4E39A0, 9, -1, false, 1.000f, -0.4790f}, {0x4E39B8, 9, -1, false, 1.000f, -0.4790f}, {0x4E39E5, 9, -1, false, 1.000f, -0.4110f},
    {0x4E39FD, 9, -1, false, 1.000f, -0.4110f}, {0x4E3A2A, 9, -1, false, 1.000f, -0.4110f}, {0x4E3A42, 9, -1, false, 1.000f, -0.4110f},
    {0x4E3A6F, 9, -1, false, 1.000f, -0.4450f}, {0x4E3A87, 9, -1, false, 1.000f, -0.4450f}, {0x4E3AA4, 9, -1, false, 1.000f, -0.4450f},
    {0x4E3ABC, 9, -1, false, 1.000f, -0.4450f}, {0x4E3AFC, 9, -1, false, 1.000f, -0.3430f}, {0x4E3B14, 9, -1, false, 1.000f, -0.3430f},
    {0x4E3B44, 9, -1, false, 1.000f, -0.3770f}, {0x4E3B5C, 9, -1, false, 1.000f, -0.3770f}, {0x4E3B8C, 9, -1, false, 1.000f, -0.4105f},
    {0x4E3BA4, 9, -1, false, 1.000f, -0.4105f}, {0x4DA9A1, 10, +1, false, 0.910f, 0.3387f}, {0x4DAD15, 10, +1, false, 1.500f, 0.3830f},
    {0x4DA233, 10, +1, false, 1.000f, 0.2950f}, {0x4DA2FA, 10, +1, false, 1.000f, 0.4180f}, {0x4DAA25, 10, +1, false, 1.000f, 0.4101f},
    {0x4DAB80, 10, +1, false, 1.000f, 0.2700f}, {0x4DABF4, 10, +1, false, 1.000f, 0.2880f}, {0x4DAC2F, 10, +1, false, 1.000f, 0.4580f},
    {0x4DAD85, 10, +1, false, 1.000f, 0.3410f}, {0x4DADD5, 10, +1, false, 1.000f, 0.3470f}, {0x4DAE23, 10, +1, false, 1.000f, 0.3970f},
    {0x4DAEA8, 10, +1, false, 1.000f, 0.4040f}, {0x4DAEFC, 10, +1, false, 1.000f, 0.4900f}, {0x4DCD56, 10, +1, false, 1.000f, 0.3710f},
    {0x4DCD86, 10, +1, false, 1.000f, 0.4101f}, {0x4DCD9E, 10, +1, false, 1.000f, 0.4101f}, {0x4DCDCE, 10, +1, false, 1.000f, 0.3410f},
    {0x4DCDE6, 10, +1, false, 1.000f, 0.3410f}, {0x4DCE16, 10, +1, false, 1.000f, 0.3470f}, {0x4DCE2E, 10, +1, false, 1.000f, 0.3470f},
    {0x4DCE5E, 10, +1, false, 1.000f, 0.3970f}, {0x4DCE76, 10, +1, false, 1.000f, 0.3970f}, {0x4DCE9C, 10, +1, false, 1.000f, 0.4040f},
    {0x4DCEB4, 10, +1, false, 1.000f, 0.4040f}, {0x4DD049, 10, +1, false, 1.000f, 0.4000f}, {0x4DD0C4, 10, +1, false, 1.000f, 0.3000f},
    {0x4DD0F3, 10, +1, false, 1.000f, 0.3060f}, {0x4DD122, 10, +1, false, 1.000f, 0.3570f}, {0x4DD151, 10, +1, false, 1.000f, 0.3650f},
    {0x4DD21C, 10, +1, false, 1.000f, 0.3760f}, {0x4DD287, 10, +1, false, 1.000f, 0.3710f}, {0x4DD373, 10, +1, false, 1.000f, 0.3410f},
    {0x4DD38B, 10, +1, false, 1.000f, 0.3410f}, {0x4DD3A8, 10, +1, false, 1.000f, 0.3470f}, {0x4DD3C0, 10, +1, false, 1.000f, 0.3470f},
    {0x4DD403, 10, +1, false, 1.000f, 0.3970f}, {0x4DD41B, 10, +1, false, 1.000f, 0.3970f}, {0x4DD44B, 10, +1, false, 1.000f, 0.4040f},
    {0x4DD463, 10, +1, false, 1.000f, 0.4040f}, {0x4DD493, 10, +1, false, 1.000f, 0.4101f}, {0x4DD4AB, 10, +1, false, 1.000f, 0.4101f},
};
} // namespace interfacefit
