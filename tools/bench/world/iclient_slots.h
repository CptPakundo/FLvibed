// FLvibed - the rules world's IClient: the 126 slots Server.dll calls on its client, by name and argument dwords (bench R1-1).
// The order and the arguments are Freelancer-Decomp's src\include\rpc_iclient.h; every count was checked against the
// `RET n` of retail RPCLocal.dll's own Client vtable (.rdata 0x06DB3978, HDE 0.7.1): 126 of 126 equal (the lane's scratch\r1\
// table.txt with slots.py / slots2.py / slots3.py; the twelve first-pass mismatches were the scanner's: the bodies' own RET n
// all agree). Every slot is a thiscall: `this` in ECX, the callee pops `dw` dwords. Non-void: 10 Startup bool, 16 Update int,
// 18 / 19 unsigned, 20 double (in ST0). IChatClient has one slot of 4 dwords (RPCLocal's RET 0x10).
#pragma once

namespace worldclient
{
struct SlotDef
{
    const char* name;
    unsigned char dw; // argument dwords the slot pops
};

inline constexpr SlotDef kSlots[] = {
    {"SendCommonFireWeapon", 2},                   // 0
    {"SendCommonActivateEquip", 2},                // 1
    {"SendCommonActivateCruise", 2},               // 2
    {"SendCommonActivateThrusters", 2},            // 3
    {"SendCommonSetTarget", 2},                    // 4
    {"SendCommonTractorObjects", 2},               // 5
    {"SendCommonGoTradeLane", 2},                  // 6
    {"SendCommonStopTradeLane", 4},                // 7
    {"SendCommonJettisonCargo", 2},                // 8
    {"PushToClient", 2},                           // 9
    {"Startup", 2},                                // 10 bool
    {"OnConnect", 1},                              // 11
    {"SendServerLoginResponse", 2},                // 12 (client, const u8& status)
    {"SendServerCharacterInfo", 2},                // 13
    {"SendServerCharSelectVerified", 2},           // 14
    {"Shutdown", 0},                               // 15
    {"Update", 0},                                 // 16 int
    {"DisconnectClient", 1},                       // 17
    {"GetSendQSize", 1},                           // 18 unsigned
    {"GetSendQBytes", 1},                          // 19 unsigned
    {"GetLinkSaturation", 1},                      // 20 double
    {"SendServerSetShipArch", 2},                  // 21
    {"SendServerSetHullStatus", 2},                // 22
    {"SendServerSetCollisionGroups", 2},           // 23
    {"SendServerSetEquipment", 2},                 // 24
    {"SendServerSetCargo", 2},                     // 25
    {"SendServerSetAddItem", 3},                   // 26 (client, int result, const EquipDesc&)
    {"SendServerSetRemoveItem", 4},                // 27
    {"SendServerSetStartRoom", 3},                 // 28 (client, base, room)
    {"SendServerGFDestroyCharacter", 3},           // 29
    {"SendServerGFUpdateChar", 3},                 // 30
    {"SendServerGFCompleteCharList", 2},           // 31
    {"SendServerGFScriptBehavior", 3},             // 32
    {"SendServerGFDestroyScriptBehavior", 3},      // 33
    {"SendServerGFCompleteScriptBehaviorList", 2}, // 34
    {"SendServerGFUpdateAmbientScript", 3},        // 35
    {"SendServerGFDestroyAmbientScript", 3},       // 36
    {"SendServerGFCompleteAmbientScriptList", 2},  // 37
    {"SendServerGFDestroyMissionComputer", 3},     // 38
    {"SendServerGFUpdateMissionComputer", 3},      // 39
    {"SendServerGFCompleteMissionComputerList", 2}, // 40
    {"SendServerGFMissionVendorAcceptance", 3},    // 41
    {"SendServerGFMissionVendorWhyEmpty", 2},      // 42
    {"SendServerGFDestroyNewsBroadcast", 3},       // 43
    {"SendServerGFUpdateNewsBroadcast", 3},        // 44
    {"SendServerGFCompleteNewsBroadcastList", 2},  // 45
    {"SendServerCreateSolar", 2},                  // 46
    {"SendServerCreateShip", 2},                   // 47
    {"SendServerCreateLoot", 2},                   // 48
    {"SendServerCreateMine", 2},                   // 49
    {"SendServerCreateGuided", 2},                 // 50
    {"SendServerCreateCounter", 2},                // 51
    {"SendServerExplodeAsteroidMine", 2},          // 52
    {"SendServerSetGuidedTarget", 4},              // 53
    {"SendCommonUpdateObject", 2},                 // 54
    {"SendServerDestroyObject", 2},                // 55
    {"SendServerActivateObject", 2},               // 56
    {"SendServerSystemSwitchOut", 2},              // 57
    {"SendServerSystemSwitchIn", 2},               // 58
    {"SendServerLand", 2},                         // 59
    {"SendServerLaunch", 2},                       // 60
    {"SendServerRequestCreateShipResp", 3},        // 61
    {"SendServerRequestSpaceScript", 2},           // 62
    {"SendServerDamageObject", 3},                 // 63
    {"SendServerItemTractored", 2},                // 64
    {"SendServerUseItem", 2},                      // 65
    {"SendServerSetReputation", 2},                // 66
    {"SendServerAdjustAttitude", 2},               // 67
    {"SendServerSendComm", 23},                    // 68 (two Costume values by value)
    {"SendServerSendNNMessage", 2},                // 69
    {"SendServerSetMissionMessage", 2},            // 70
    {"SendServerReplaceMissionObjective", 2},      // 71
    {"SendServerSetMissionObjectives", 2},         // 72
    {"SendServerSetMissionObjectiveState", 2},     // 73
    {"SendServerMissionSaveA", 2},                 // 74
    {"SendServerMarkObj", 3},                      // 75
    {"SendServerCfgInterfaceNotification", 2},     // 76
    {"SendServerSetCash", 2},                      // 77 (const unsigned& client, int cash)
    {"SendServerSetNumKills", 2},                  // 78
    {"SendServerSetMissionSuccesses", 2},          // 79
    {"SendServerSetMissionFailures", 2},           // 80
    {"SendServerLoadHint", 2},                     // 81
    {"SendServerSetGroupFeelings", 2},             // 82
    {"SendServerRequestReturned", 5},              // 83
    {"SendServerRepairObject", 2},                 // 84
    {"SendServerRemoteObjectCargoUpdate", 4},      // 85
    {"SendServerObjectCargoUpdate", 3},            // 86
    {"SendServerBurnFuse", 2},                     // 87
    {"SendServerSetCamera", 2},                    // 88
    {"SendServerRevertCamera", 1},                 // 89
    {"SendServerSetStoryCue", 2},                  // 90
    {"SendCommonSetWeaponGroup", 3},               // 91
    {"SendCommonSetVisitedState", 3},              // 92
    {"SendCommonRequestBestPath", 3},              // 93
    {"SendCommonRequestPlayerStats", 3},           // 94
    {"SendCommonPopUpDialog", 4},                  // 95
    {"SendCommonRequestGroupPositions", 3},        // 96
    {"SendCommonSetMissionLog", 3},                // 97
    {"SendCommonSetInterfaceState", 3},            // 98
    {"SendCommonRequestRankLevel", 3},             // 99
    {"SendServerSetDirective", 2},                 // 100
    {"SendCommonPlayerTradeInitiateTrade", 2},     // 101
    {"SendCommonPlayerTradeTerminateTrade", 2},    // 102
    {"SendCommonPlayerTradeAcceptTrade", 3},       // 103
    {"SendCommonPlayerTradeSetTradeMoney", 3},     // 104
    {"SendCommonPlayerTradeAddTradeEquip", 3},     // 105
    {"SendCommonPlayerTradeDelTradeEquip", 3},     // 106
    {"SendCommonPlayerTradeRequestTrade", 2},      // 107
    {"SendCommonPlayerTradeStopTradeRequest", 2},  // 108
    {"SendServerScanNotify", 3},                   // 109
    {"SendServerPlayerListAdd", 4},                // 110
    {"SendServerPlayerListRemove", 2},             // 111
    {"SendServerPlayerListClear", 1},              // 112
    {"SendServerMiscObjUpdateObjectGroup", 3},     // 113
    {"SendServerMiscObjUpdateMission", 3},         // 114
    {"SendServerMiscObjUpdateMotd", 2},            // 115
    {"SendServerMiscObjUpdateAffiliation", 3},     // 116
    {"SendServerMiscObjUpdateRank", 3},            // 117
    {"SendServerMiscObjUpdatePlayerGroup", 3},     // 118
    {"SendServerMiscObjUpdateSystem", 3},          // 119
    {"SendServerMiscObjUpdateFormation", 2},       // 120
    {"SendServerFormationUpdate", 3},              // 121
    {"SendServerSetMusic", 7},                     // 122
    {"SendServerCancelMusic", 1},                  // 123
    {"SendServerPlaySoundEffect", 2},              // 124
    {"DumpPacketStats", 1},                        // 125
};
constexpr unsigned kSlotCount = sizeof(kSlots) / sizeof(kSlots[0]);
static_assert(kSlotCount == 126, "IClient has 126 slots");

enum : unsigned
{
    kStartup = 10,
    kLoginResponse = 12,
    kCharacterInfo = 13,
    kCharSelectVerified = 14,
    kUpdate = 16,
    kSendQSize = 18,
    kSendQBytes = 19,
    kLinkSaturation = 20,
    kSetAddItem = 26,
    kSetStartRoom = 28,
    kSetCash = 77,
    kChatSlot = 126, // IChatClient's one slot (4 dwords), numbered after the client's
};
} // namespace worldclient
