// The four pads as they are (the maintainer, 20 Dec 2026: the drawing matches "the actual controller itself", "the size, scale and position of the
// buttons" too): front views measured off the makers' own drawings, one table a family, for the pane of a pad (h2_padpic.cpp).
// Xbox Wireless Controller (Series): US D909,483 FIG. 2, its trigger FIG. 3. DualSense: US D958,891 FIG. 3 and 4. Switch Pro Controller: Steam's
// picture of it, held against US D819,641. Steam Deck: Valve's own vector drawing; where its L2 / R2 stand sideways is not measured.
// All in shares of the pad's width, x right, y down from the triggers' top; an edge is its left half's, the right is its mirror. One thing is not
// as the front view has it: the triggers, hidden behind the bumpers there, stand lifted over them, in their own size, shape and place across.
// Made by the measuring script (binds\b2\pads\pads.py emit): change the numbers there. Part of HUD 2's game-free core.
#pragma once
#include "h2_paint.h"

namespace h2
{
struct PadEdge
{
    const P* p = nullptr;
    int n = 0;
};
struct PadBit // a part with no binding of its own (the guide button, a track pad): a rounded box, turned by `tilt` degrees on the left half
{
    P at, half;
    float round = 0, tilt = 0;
};
struct PadForm
{
    float tall; // its height
    PadEdge top, foot, trigTop, trigFoot, bumpTop, bumpFoot;
    P stick[2];
    float stickR, capR;
    P cross;
    float crossR, arm, dish; // half its span; half an arm's width, a share of that; the dish round it (0: none)
    bool keys;               // four keys of their own (DualSense)
    P face[4];               // A B X Y, by place (glyphs.h)
    float faceR;
    P mid[2]; // View, Menu
    P midHalf;
    float tilt;               // the middle buttons', degrees, the right one's
    PadEdge touchTop, touchFoot; // the touch pad: View is its click
    PadBit bit[5];
};
#define EDGE(a) {a, static_cast<int>(sizeof(a) / sizeof(a[0]))}
// clang-format off
constexpr P kXboxTop[] = {{0.5000f, 0.1081f}, {0.3643f, 0.1085f}, {0.3291f, 0.1094f}, {0.3115f, 0.1103f}, {0.2938f, 0.1116f}, {0.2762f, 0.1133f}, {0.2586f, 0.1164f}, {0.2410f, 0.1200f}, {0.2233f, 0.1239f}, {0.2057f, 0.1296f}, {0.1881f, 0.1358f}, {0.1705f, 0.1437f}, {0.1529f, 0.1543f}, {0.1419f, 0.1622f}, {0.1344f, 0.1702f}, {0.1106f, 0.2244f}, {0.0789f, 0.3050f}, {0.0700f, 0.3266f}, {0.0458f, 0.3970f}, {0.0207f, 0.4816f}, {0.0088f, 0.5327f}, {0.0031f, 0.5662f}, {0.0000f, 0.6014f}};
constexpr P kXboxFoot[] = {{0.0000f, 0.6014f}, {0.0004f, 0.6288f}, {0.0031f, 0.6543f}, {0.0132f, 0.6794f}, {0.0238f, 0.6970f}, {0.0383f, 0.7147f}, {0.0537f, 0.7266f}, {0.0674f, 0.7340f}, {0.0903f, 0.7424f}, {0.0987f, 0.7433f}, {0.1101f, 0.7402f}, {0.1383f, 0.7200f}, {0.1749f, 0.6865f}, {0.2388f, 0.6208f}, {0.2714f, 0.5931f}, {0.2885f, 0.5821f}, {0.2987f, 0.5781f}, {0.3176f, 0.5737f}, {0.3366f, 0.5719f}, {0.5000f, 0.5719f}};
constexpr P kXboxTrigTop[] = {{0.1427f, 0.0945f}, {0.1454f, 0.0712f}, {0.1554f, 0.0513f}, {0.1820f, 0.0246f}, {0.1900f, 0.0093f}, {0.1980f, 0.0027f}, {0.2086f, 0.0000f}, {0.2353f, 0.0000f}, {0.2452f, 0.0040f}, {0.2572f, 0.0160f}, {0.2685f, 0.0293f}, {0.2785f, 0.0333f}, {0.2865f, 0.0426f}};
constexpr P kXboxTrigFoot[] = {{0.1427f, 0.0945f}, {0.1487f, 0.0998f}, {0.1554f, 0.1005f}, {0.1753f, 0.0978f}, {0.1953f, 0.0932f}, {0.2319f, 0.0819f}, {0.2632f, 0.0679f}, {0.2772f, 0.0546f}, {0.2865f, 0.0426f}};
constexpr P kXboxBumpTop[] = {{0.1493f, 0.1561f}, {0.1546f, 0.1415f}, {0.1705f, 0.1239f}, {0.1881f, 0.1094f}, {0.2057f, 0.0970f}, {0.2233f, 0.0909f}, {0.2410f, 0.0847f}, {0.2586f, 0.0812f}, {0.2762f, 0.0790f}, {0.2938f, 0.0781f}, {0.3115f, 0.0790f}, {0.3225f, 0.0825f}, {0.3291f, 0.0869f}, {0.3401f, 0.0988f}, {0.3467f, 0.1010f}};
constexpr P kXboxBumpFoot[] = {{0.1493f, 0.1561f}, {0.1705f, 0.1437f}, {0.1881f, 0.1358f}, {0.2057f, 0.1296f}, {0.2233f, 0.1239f}, {0.2410f, 0.1200f}, {0.2586f, 0.1164f}, {0.2762f, 0.1133f}, {0.2938f, 0.1116f}, {0.3115f, 0.1103f}, {0.3291f, 0.1094f}, {0.3467f, 0.1089f}};
constexpr P kPlayStationTop[] = {{0.5000f, 0.0926f}, {0.4188f, 0.0943f}, {0.3845f, 0.0960f}, {0.3502f, 0.0982f}, {0.3330f, 0.1003f}, {0.2988f, 0.1042f}, {0.2816f, 0.1067f}, {0.2559f, 0.1093f}, {0.2302f, 0.1119f}, {0.2130f, 0.1145f}, {0.1959f, 0.1175f}, {0.1787f, 0.1209f}, {0.1616f, 0.1248f}, {0.1444f, 0.1278f}, {0.1273f, 0.1303f}, {0.1110f, 0.1346f}, {0.1059f, 0.1410f}, {0.0793f, 0.1993f}, {0.0579f, 0.2593f}, {0.0454f, 0.2971f}, {0.0347f, 0.3344f}, {0.0253f, 0.3729f}, {0.0146f, 0.4197f}, {0.0073f, 0.4647f}, {0.0021f, 0.5028f}, {0.0000f, 0.5384f}};
constexpr P kPlayStationFoot[] = {{0.0000f, 0.5384f}, {0.0000f, 0.5800f}, {0.0047f, 0.6301f}, {0.0094f, 0.6554f}, {0.0176f, 0.6811f}, {0.0270f, 0.6983f}, {0.0403f, 0.7154f}, {0.0574f, 0.7287f}, {0.0686f, 0.7334f}, {0.0896f, 0.7351f}, {0.1277f, 0.7420f}, {0.1350f, 0.7450f}, {0.1397f, 0.7411f}, {0.1457f, 0.7326f}, {0.1565f, 0.7133f}, {0.1723f, 0.6768f}, {0.1856f, 0.6468f}, {0.2002f, 0.6112f}, {0.2147f, 0.5718f}, {0.2250f, 0.5487f}, {0.2357f, 0.5354f}, {0.2482f, 0.5234f}, {0.2645f, 0.5135f}, {0.2773f, 0.5088f}, {0.2945f, 0.5062f}, {0.3129f, 0.5075f}, {0.3262f, 0.5105f}, {0.3446f, 0.5122f}, {0.5000f, 0.5114f}};
constexpr P kPlayStationTrigTop[] = {{0.1388f, 0.0486f}, {0.1427f, 0.0272f}, {0.1491f, 0.0142f}, {0.1608f, 0.0078f}, {0.1835f, 0.0019f}, {0.2094f, 0.0000f}, {0.2353f, 0.0026f}, {0.2573f, 0.0084f}, {0.2605f, 0.0207f}, {0.2618f, 0.0402f}};
constexpr P kPlayStationTrigFoot[] = {{0.1388f, 0.0486f}, {0.1446f, 0.0589f}, {0.1576f, 0.0693f}, {0.1770f, 0.0758f}, {0.1997f, 0.0784f}, {0.2223f, 0.0771f}, {0.2418f, 0.0706f}, {0.2534f, 0.0615f}, {0.2599f, 0.0512f}, {0.2618f, 0.0402f}};
constexpr P kPlayStationBumpTop[] = {{0.1264f, 0.1308f}, {0.1286f, 0.1119f}, {0.1444f, 0.1007f}, {0.1616f, 0.0930f}, {0.1787f, 0.0879f}, {0.1959f, 0.0853f}, {0.2130f, 0.0836f}, {0.2302f, 0.0840f}, {0.2473f, 0.0862f}, {0.2563f, 0.0887f}, {0.2585f, 0.1089f}};
constexpr P kPlayStationBumpFoot[] = {{0.1264f, 0.1308f}, {0.1444f, 0.1278f}, {0.1616f, 0.1248f}, {0.1787f, 0.1209f}, {0.1959f, 0.1175f}, {0.2130f, 0.1145f}, {0.2302f, 0.1119f}, {0.2585f, 0.1089f}};
constexpr P kPlayStationTouchTop[] = {{0.5000f, 0.0924f}, {0.4425f, 0.0934f}, {0.3778f, 0.0970f}, {0.3324f, 0.1002f}, {0.3162f, 0.1028f}, {0.3085f, 0.1080f}, {0.3052f, 0.1157f}, {0.3046f, 0.1267f}};
constexpr P kPlayStationTouchFoot[] = {{0.3046f, 0.1267f}, {0.3124f, 0.1708f}, {0.3227f, 0.2194f}, {0.3324f, 0.2647f}, {0.3383f, 0.2809f}, {0.3486f, 0.2938f}, {0.3635f, 0.3023f}, {0.3810f, 0.3052f}, {0.5000f, 0.3052f}};
constexpr P kNintendoTop[] = {{0.5000f, 0.0884f}, {0.4000f, 0.0894f}, {0.3236f, 0.0924f}, {0.3075f, 0.0944f}, {0.2915f, 0.0964f}, {0.2593f, 0.1024f}, {0.2271f, 0.1095f}, {0.1950f, 0.1175f}, {0.1628f, 0.1286f}, {0.1467f, 0.1356f}, {0.1307f, 0.1436f}, {0.1146f, 0.1527f}, {0.1015f, 0.1647f}, {0.0844f, 0.1798f}, {0.0784f, 0.1939f}, {0.0503f, 0.2954f}, {0.0302f, 0.3858f}, {0.0121f, 0.4964f}, {0.0020f, 0.5989f}, {0.0000f, 0.6632f}};
constexpr P kNintendoFoot[] = {{0.0000f, 0.6632f}, {0.0060f, 0.7054f}, {0.0111f, 0.7205f}, {0.0221f, 0.7406f}, {0.0372f, 0.7567f}, {0.0462f, 0.7627f}, {0.0593f, 0.7688f}, {0.0754f, 0.7728f}, {0.0985f, 0.7728f}, {0.1216f, 0.7668f}, {0.1407f, 0.7567f}, {0.1618f, 0.7356f}, {0.1839f, 0.6904f}, {0.2151f, 0.6331f}, {0.2372f, 0.5979f}, {0.2513f, 0.5798f}, {0.2603f, 0.5718f}, {0.2663f, 0.5698f}, {0.3156f, 0.5668f}, {0.4161f, 0.5668f}, {0.5000f, 0.5688f}};
constexpr P kNintendoTrigTop[] = {{0.1061f, 0.0841f}, {0.1237f, 0.0664f}, {0.1531f, 0.0312f}, {0.2002f, 0.0106f}, {0.2707f, 0.0000f}, {0.3060f, 0.0100f}, {0.3148f, 0.0147f}};
constexpr P kNintendoTrigFoot[] = {{0.1061f, 0.0841f}, {0.1708f, 0.0811f}, {0.2648f, 0.0676f}, {0.2942f, 0.0359f}, {0.3148f, 0.0147f}};
constexpr P kNintendoBumpTop[] = {{0.1106f, 0.1557f}, {0.1176f, 0.1366f}, {0.1246f, 0.1265f}, {0.1347f, 0.1165f}, {0.1518f, 0.1044f}, {0.1749f, 0.0934f}, {0.2030f, 0.0843f}, {0.2322f, 0.0783f}, {0.2643f, 0.0743f}, {0.3005f, 0.0723f}, {0.3256f, 0.0863f}, {0.3337f, 0.0914f}};
constexpr P kNintendoBumpFoot[] = {{0.1106f, 0.1557f}, {0.1307f, 0.1436f}, {0.1467f, 0.1356f}, {0.1628f, 0.1286f}, {0.1950f, 0.1175f}, {0.2271f, 0.1095f}, {0.2593f, 0.1024f}, {0.2915f, 0.0964f}, {0.3337f, 0.0914f}};
constexpr P kSteamTop[] = {{0.5000f, 0.0650f}, {0.0709f, 0.0650f}, {0.0481f, 0.0689f}, {0.0302f, 0.0783f}, {0.0156f, 0.0917f}, {0.0056f, 0.1096f}, {0.0009f, 0.1252f}, {0.0000f, 0.1359f}};
constexpr P kSteamFoot[] = {{0.0000f, 0.3539f}, {0.0022f, 0.3733f}, {0.0101f, 0.3979f}, {0.0257f, 0.4225f}, {0.0481f, 0.4415f}, {0.0749f, 0.4531f}, {0.1028f, 0.4565f}, {0.5000f, 0.4565f}};
constexpr P kSteamTrigTop[] = {{0.0369f, 0.0573f}, {0.0450f, 0.0175f}, {0.0713f, 0.0000f}, {0.1039f, 0.0018f}, {0.1247f, 0.0338f}};
constexpr P kSteamTrigFoot[] = {{0.0369f, 0.0573f}, {0.1247f, 0.0338f}};
constexpr P kSteamBumpTop[] = {{0.0129f, 0.0944f}, {0.0212f, 0.0794f}, {0.0369f, 0.0671f}, {0.0570f, 0.0579f}, {0.0778f, 0.0548f}, {0.1484f, 0.0548f}, {0.1524f, 0.0588f}};
constexpr P kSteamBumpFoot[] = {{0.0129f, 0.0944f}, {0.0257f, 0.0810f}, {0.0436f, 0.0707f}, {0.0615f, 0.0655f}, {0.0709f, 0.0649f}, {0.1524f, 0.0649f}};
constexpr PadForm kPadForms[] = { // (by glyphs::Family)
    {0.7433f, EDGE(kXboxTop), EDGE(kXboxFoot), EDGE(kXboxTrigTop), EDGE(kXboxTrigFoot), EDGE(kXboxBumpTop), EDGE(kXboxBumpFoot),
     {{0.2492f, 0.2796f}, {0.6286f, 0.4294f}}, 0.0706f, 0.0413f, {0.3720f, 0.4407f}, 0.0712f, 0.346f, 0.0825f, false,
     {{0.7525f, 0.3455f}, {0.8194f, 0.2790f}, {0.6859f, 0.2790f}, {0.7525f, 0.2131f}}, 0.0339f, {{0.4290f, 0.2796f}, {0.5717f, 0.2796f}}, {0.0206f, 0.0206f}, 0.0f, {}, {}, {{{0.5000f, 0.1791f}, {0.0369f, 0.0369f}, 0.0369f, 0.0f}, {{0.5000f, 0.3342f}, {0.0273f, 0.0156f}, 0.0156f, 0.0f}}},
    {0.7450f, EDGE(kPlayStationTop), EDGE(kPlayStationFoot), EDGE(kPlayStationTrigTop), EDGE(kPlayStationTrigFoot), EDGE(kPlayStationBumpTop), EDGE(kPlayStationBumpFoot),
     {{0.3434f, 0.4075f}, {0.6563f, 0.4075f}}, 0.0635f, 0.0343f, {0.1945f, 0.2731f}, 0.0861f, 0.370f, 0.0000f, true,
     {{0.8052f, 0.3450f}, {0.8771f, 0.2728f}, {0.7333f, 0.2728f}, {0.8052f, 0.2006f}}, 0.0327f, {{0.5000f, 0.1986f}, {0.7288f, 0.1659f}}, {0.0117f, 0.0233f}, 8.0f, EDGE(kPlayStationTouchTop), EDGE(kPlayStationTouchFoot), {{{0.2709f, 0.1659f}, {0.0117f, 0.0233f}, 0.0117f, -8.0f}, {{0.5000f, 0.4596f}, {0.0266f, 0.0071f}, 0.0052f, 0.0f}}},
    {0.7728f, EDGE(kNintendoTop), EDGE(kNintendoFoot), EDGE(kNintendoTrigTop), EDGE(kNintendoTrigFoot), EDGE(kNintendoBumpTop), EDGE(kNintendoBumpFoot),
     {{0.2221f, 0.2833f}, {0.6322f, 0.4220f}}, 0.0573f, 0.0402f, {0.3457f, 0.4220f}, 0.0683f, 0.265f, 0.0000f, false,
     {{0.7648f, 0.3467f}, {0.8432f, 0.2833f}, {0.6864f, 0.2833f}, {0.7648f, 0.2150f}}, 0.0352f, {{0.3769f, 0.2059f}, {0.6231f, 0.2059f}}, {0.0201f, 0.0201f}, 0.0f, {}, {}, {{{0.5709f, 0.2833f}, {0.0291f, 0.0291f}, 0.0291f, 0.0f}, {{0.4281f, 0.2833f}, {0.0181f, 0.0181f}, 0.0050f, 0.0f}}},
    {0.4565f, EDGE(kSteamTop), EDGE(kSteamFoot), EDGE(kSteamTrigTop), EDGE(kSteamTrigFoot), EDGE(kSteamBumpTop), EDGE(kSteamBumpFoot),
     {{0.1540f, 0.1442f}, {0.8435f, 0.1442f}}, 0.0272f, 0.0196f, {0.0581f, 0.1279f}, 0.0344f, 0.270f, 0.0000f, false,
     {{0.9394f, 0.1538f}, {0.9687f, 0.1248f}, {0.9097f, 0.1248f}, {0.9383f, 0.0959f}}, 0.0120f, {{0.1169f, 0.0906f}, {0.8840f, 0.0906f}}, {0.0172f, 0.0078f}, 0.0f, {}, {}, {{{0.4984f, 0.2604f}, {0.2671f, 0.1665f}, 0.0000f, 0.0f}, {{0.1448f, 0.2560f}, {0.0534f, 0.0534f}, 0.0145f, 0.0f}, {{0.8540f, 0.2560f}, {0.0534f, 0.0534f}, 0.0145f, 0.0f}, {{0.1719f, 0.3411f}, {0.0264f, 0.0105f}, 0.0105f, 0.0f}, {{0.8270f, 0.3411f}, {0.0264f, 0.0105f}, 0.0105f, 0.0f}}},
};
// clang-format on
#undef EDGE
} // namespace h2
