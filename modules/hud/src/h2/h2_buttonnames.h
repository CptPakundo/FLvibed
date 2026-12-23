// HUD 2's ONE table of the names under the game's button pictures (the maintainer, 12 Dec 19:22: the game's icons back, "with
// the name in a small row just under the icon"): a row a button - the game's control, its hint string (resources.dll's id: the
// full words, for the hover help; 0 none) and the short name drawn under the icon: the game's own where it is short (GOTO,
// SHIPS, LOOT), ours where its words run long ("Nav Map / Mission Log": MAP). Every place that names one of these buttons reads
// it here: the old skin's maneuver row (hud2_click_draw.cpp), the contact list's filters (h2_model.h kFilterWords: the new HUD's
// tabs, hud2_impl.h kListFilters), the map's
// chips (navskin.cpp), the Neural Net's tabs (tests\unit\nntabs_test.cpp), the new HUD's icon cells (h2_kit.h IconCell), the pad's
// MAP prompt (the Hub: USER_NAV_MAP, what NNNavmapButton opens; hud2_data.cpp, hud2_simfill.h; the old skin's padhud.cpp is
// the controller module's and keeps its own word).
// The game's paths of their pictures are facts the adapter hands in, not names (h2_picread.h GameIcon). Part of HUD 2's game-free
// core: no game header, no mutable static.
#pragma once
#include <cstdint>

namespace h2
{
enum ButtonName : int
{
    // the maneuver row (hud.ini [Maneuvers]; the autopilot ours)
    kBnFreeFlight = 0,
    kBnGoto,
    kBnDock,
    kBnFormation,
    kBnAutopilot,
    // the contact list's filters (HUD_ContactList's buttons, Freelancer.exe 0x4CF930..0x4CFAE3)
    kBnImportant,
    kBnShips,
    kBnStations,
    kBnLoot,
    kBnAll,
    // the Neural Net's buttons (NN_MainButton's roots), in the game's order
    kBnLog,
    kBnMap,
    kBnInventory,
    kBnStatus,
    kBnInfo,
    kBnChat,
    kBnGroup,
    // the nav map's (NN_NavMap)
    kBnNavShip,
    kBnNavUniverse,
    kBnNavContinue,
    kBnNavAbortMission,
    kBnNavSetWaypoint,
    kBnNavBestPath,
    kBnNavZoomIn,
    kBnNavZoomOut,
    kBnNavClearWaypoint,
    kBnNavClearAll,
    kBnNavSelect,
    kBnNavJumpGate,
    kBnNavPhysical,
    kBnNavPolitical,
    kBnNavPatrols,
    kBnNavMining,
    kBnNavBases,
    kBnNavLegend,
    kBnNavMission,
    kBnNavLabels,
    kBnNavAll,
    kBnNavFriendly,
    kBnNavHostile,
    kBnNavOpenSystem, // (the zoom-in button's in the universe view: it opens the system picked)
    kBnNavZoom,       // (the pad's triggers' zoom: the map's both zoom buttons, a dealer's ship: shiptrade_page.cpp)
    kButtonNames
};
struct ButtonNameRow
{
    ButtonName id;       // its own place in the table
    const char* control; // the game's control (its name in the game's window tree; ours: FLvibed's)
    uint32_t ids;        // its hint string, the game's full words (0 none)
    const wchar_t* name; // the short name under its icon
};
// (ids: research table .flvibed\lane_scratch\icons\inventory.tsv, from the decompilation and the exe's strings)
constexpr ButtonNameRow kButtonNameRows[] = {
    {kBnFreeFlight, "ManeuverButton (FreeFlight)", 1254, L"FREE FLIGHT"},
    {kBnGoto, "ManeuverButton (Goto)", 3051, L"GOTO"},
    {kBnDock, "ManeuverButton (Dock)", 993, L"DOCK"},
    {kBnFormation, "ManeuverButton (Formation)", 995, L"FORMATION"},
    {kBnAutopilot, "FLvibed's autopilot button", 0, L"AUTOPILOT"},
    {kBnImportant, "ImportantFilterButton", 1571, L"IMPORTANT"},
    {kBnShips, "ShipsFilterButton", 1276, L"SHIPS"},
    {kBnStations, "SolarFilterButton", 1277, L"SOLARS"}, // (the game's own word, ids 1277 "Solars": the maintainer 18 Dec, option E, OW 2116)
    {kBnLoot, "LootFilterButton", 1312, L"LOOT"},
    {kBnAll, "AllFilterButton", 1572, L"ALL"},
    {kBnLog, "NNMissionLogButton", 1057, L"LOG"},
    {kBnMap, "NNNavmapButton", 1020, L"MAP"},
    {kBnInventory, "NNInventoryButton", 1005, L"INVENTORY"},
    {kBnStatus, "NNPlayerInfoButton", 1375, L"STATUS"},
    {kBnInfo, "NNHelpButton", 1392, L"INFO"},
    {kBnChat, "NNChatButton", 1077, L"CHAT"},
    {kBnGroup, "NNGroupButton", 1376, L"GROUP"},
    {kBnNavShip, "NavMapShipButton", 1246, L"SYSTEM"},
    {kBnNavUniverse, "NavMapUniverseButton", 8604, L"SIRIUS"},
    {kBnNavContinue, "NavMapContinueButton", 0, L"CONTINUE"},
    {kBnNavAbortMission, "NavMapAbortMissionButton", 0, L"ABORT MISSION"},
    {kBnNavSetWaypoint, "NavMapSetWaypointButton", 0, L"SET WAYPOINT"},
    {kBnNavBestPath, "NavMapBestPathButton", 0, L"BEST PATH"},
    {kBnNavZoomIn, "NavMapInZoom", 0, L"ZOOM IN"},
    {kBnNavZoomOut, "NavMapOutZoom", 0, L"ZOOM OUT"},
    {kBnNavClearWaypoint, "NavMapClearWaypointButton", 0, L"CLEAR"},
    {kBnNavClearAll, "NavMapClearAllWaypointsButton", 0, L"CLEAR ALL"},
    {kBnNavSelect, "NavMapSelectObjectButton", 0, L"SELECT"},
    {kBnNavJumpGate, "NavMapJumpGateButton", 0, L"JUMP GATE"},
    {kBnNavPhysical, "NavMapPhysicalFilter", 1235, L"PHYSICAL"},
    {kBnNavPolitical, "NavMapPoliticalFilter", 1236, L"POLITICAL"},
    {kBnNavPatrols, "NavMapPatrolFilter", 1313, L"PATROLS"},
    {kBnNavMining, "NavMapmineableFilter", 1359, L"MINING"},
    {kBnNavBases, "NavMapBaseListFilter", 967, L"BASES"},
    {kBnNavLegend, "NavMapLegendFilter", 1358, L"LEGEND"},
    {kBnNavMission, "NavMapMissionFilter", 1314, L"MISSION"},
    {kBnNavLabels, "NavMapLabelButton", 1046, L"LABELS"},
    {kBnNavAll, "NavMapAllFilter", 1369, L"ALL"},
    {kBnNavFriendly, "NavMapFriendlyFilter", 1371, L"FRIENDLY"},
    {kBnNavHostile, "NavMapHostileFilter", 1370, L"HOSTILE"},
    {kBnNavOpenSystem, "NavMapInZoom (universe view)", 0, L"OPEN SYSTEM"},
    {kBnNavZoom, "NavMapInZoom / NavMapOutZoom (the pad's triggers)", 0, L"ZOOM"},
};
// FLvibed's own button's picture (the autopilot's, installed beside the game's EXE: core\host\uibtn.cpp), as h2_picread.h
// GameIcon takes a path
constexpr const char* kAutopilotIcon = "EXE\\FLvibed\\autopilot.3db";
static_assert(sizeof(kButtonNameRows) / sizeof(kButtonNameRows[0]) == kButtonNames, "a row for every button name");
constexpr bool ButtonRowsInOrder()
{
    for (int i = 0; i < kButtonNames; ++i)
        if (kButtonNameRows[i].id != i)
            return false;
    return true;
}
static_assert(ButtonRowsInOrder(), "each row in its own place");
constexpr const ButtonNameRow& ButtonNameOf(ButtonName b) { return kButtonNameRows[b]; }
constexpr const wchar_t* ButtonWord(ButtonName b) { return kButtonNameRows[b].name; }
// the Neural Net's tab `i` in core\game\nntabs.h kTabs' order (LOG, MAP, INVENTORY, STATUS, INFO, CHAT, GROUP: the rows kBnLog on;
// tests\unit\nntabs_test.cpp holds the two orders together); null past them
constexpr int kNnTabNames = kBnGroup - kBnLog + 1;
constexpr const wchar_t* NnTabWord(int i) { return i >= 0 && i < kNnTabNames ? ButtonWord(static_cast<ButtonName>(kBnLog + i)) : nullptr; }
} // namespace h2
