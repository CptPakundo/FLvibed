// The bench's table of the game's button pictures: each button the game draws as a picture, by the path its own code names
// (Freelancer.exe's fixed names, as read in the decompilation research\repos\Freelancer-Decomp and the exe's strings; the
// research table .flvibed\lane_scratch\icons\inventory.tsv, 12 Dec 2026), or the ini that names it. In the game a button's path
// is a fact the adapter hands in (the live control's, or the ini the game reads); this table only gives the bench's scenes and
// `flbench icons` the same paths. Paths under the install's folder, as h2_picread.h GameIcon takes them. Only the paths no
// other place holds: the mode bar's are the install's hud.ini [Maneuvers] (and h2_picread.h kAutopilotIcon), the warnings' and
// the contact filters' h2_picread.h EachFixedPicture, the dealer filters' core\game\screens\market_model.h kFilterPicture.
#pragma once

namespace flight
{
struct IconRow
{
    const char* place;
    const char* control; // the game's control (or ours)
    const char* path;
};
constexpr IconRow kIconRows[] = {
    {"mode bar", "ManeuverCruiseButton", "DATA\\interface\\HUD\\hud_mnvrwarp.3db"},
    {"target list", "SwitchToContactList", "DATA\\interface\\hud\\HUD_contactlist.3db"},
    {"NeuroNet", "NNMissionLogButton", "DATA\\interface\\NeuroNet\\icons\\NN_storystar.3db"},
    {"NeuroNet", "NNNavmapButton", "DATA\\interface\\NeuroNet\\icons\\NN_Map.3db"},
    {"NeuroNet", "NNInventoryButton", "DATA\\interface\\NeuroNet\\icons\\NN_Inventory.3db"},
    {"NeuroNet", "NNPlayerInfoButton", "DATA\\interface\\NeuroNet\\icons\\NN_PlayerStatus.3db"},
    {"NeuroNet", "NNHelpButton", "DATA\\interface\\NeuroNet\\icons\\NN_info.3db"},
    {"NeuroNet", "NNChatButton", "DATA\\interface\\NeuroNet\\icons\\NN_Chat.3db"},
    {"NeuroNet", "NNGroupButton", "DATA\\interface\\NeuroNet\\icons\\NN_request.3db"},
    {"windows", "Inventory_Close", "DATA\\Interface\\NeuroNet\\Inventory\\x.3db"},
    {"nav map", "NavMapPhysicalFilter", "DATA\\Interface\\NeuroNet\\NavMap\\NewNavMap\\NAV_filter_physical.3db"},
    {"nav map", "NavMapPoliticalFilter", "DATA\\Interface\\NeuroNet\\NavMap\\NewNavMap\\NAV_filter_political.3db"},
    {"nav map", "NavMapPatrolFilter", "DATA\\Interface\\NeuroNet\\NavMap\\NewNavMap\\NAV_patrol.3db"},
    {"nav map", "NavMapmineableFilter", "DATA\\Interface\\NeuroNet\\NavMap\\NewNavMap\\NAV_minablezonefilter.3db"},
    {"nav map", "NavMapMissionFilter", "DATA\\Interface\\NeuroNet\\NavMap\\NewNavMap\\NAV_filter_missions.3db"},
    {"nav map", "NavMapBaseListFilter", "DATA\\Interface\\NeuroNet\\NavMap\\NewNavMap\\NAV_knownbases.3db"},
    {"nav map", "NavMapLegendFilter", "DATA\\Interface\\NeuroNet\\NavMap\\NewNavMap\\NAV_legendtoggle.3db"},
    {"nav map", "NavMapLabelButton", "DATA\\Interface\\NeuroNet\\NavMap\\NewNavMap\\NAV_labels.3db"},
    {"nav map", "NavMapAllFilter", "DATA\\Interface\\NeuroNet\\NavMap\\NewNavMap\\NAV_allzonefilter.3db"},
    {"nav map", "NavMapHostileFilter", "DATA\\Interface\\NeuroNet\\NavMap\\NewNavMap\\NAV_hostilezonefilter.3db"},
    {"nav map", "NavMapFriendlyFilter", "DATA\\Interface\\NeuroNet\\NavMap\\NewNavMap\\NAV_friendlyzonefilter.3db"},
    {"nav map", "NavMapUniverseButton", "DATA\\Interface\\NeuroNet\\NavMap\\NewNavMap\\NAV_universebutton.3db"},
    {"nav map", "NavMapShipButton", "DATA\\Interface\\neuronet\\inventory\\gotoship.3db"},
    {"nav map", "NavMapInZoom", "DATA\\Interface\\NeuroNet\\NavMap\\NewNavMap\\NAV_zoomin.cmp"},
    {"target actions (pad LB)", "TargetScanButton", "DATA\\interface\\hud\\HUD_scanshipinactive.3db"},
    {"target actions (pad LB)", "TargetCommButton", "DATA\\interface\\hud\\HUD_communication.3db"},
    {"target actions (pad LB)", "Formation", "DATA\\interface\\HUD\\HUD_formation.3db"},
};
} // namespace flight
