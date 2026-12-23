// FLvibed - the multiplayer front end's server list, account screen (audit 185_ U1), character select (U2) and character create (U3) as
// pages of the HUD 2
// page framework: what each
// window holds and what the game's rules say about it now, as plain values. The game's windows stay where they are and do the work: their
// look is today's (the skin's page rule, modules\hud\src\uiskin.cpp PageRule; the server list's rows: the game's table), their controls
// stay built and hit-testable, and every choice is their own (core\game\screens\mpsession_screen.cpp). Filled by mpsession_screen.cpp;
// nothing here calls the game.
#pragma once
#include "common.h"
#include "mpsession_rules.h"

namespace mpsession
{
struct ServerModel
{
    u32 root = 0;                                      // the server list
    u32 table = 0;                                     // +0xC4 ServerTable
    mpsessionrules::ServerState state;
    u32 button[mpsessionrules::kServerButtons] = {};   // Connect +0xB8, MainMenu +0xBC, SetFilter +0xC0, Refresh +0xD4
    u32 id[mpsessionrules::kServerButtons] = {};       // each button's id +0x4A4 (what its click sends the screen)
};

struct AccountModel
{
    u32 root = 0;                                      // the account screen
    u32 edit = 0;                                      // +0xE0 AccountID (the key's text: mpsession_screen.h AccountLetters alone)
    mpsessionrules::AccountState state;
    u32 button[mpsessionrules::kAccountButtons] = {};  // SelectServer +0xE4, Back +0xE8
    u32 id[mpsessionrules::kAccountButtons] = {};
};

struct CharModel
{
    u32 root = 0;                                   // the character select
    u32 table = 0;                                  // +0x2B8 CharacterTable
    u32 motd = 0, details = 0;                      // +0x2E8 MOTD, +0x2E4 ServerDetails (the server's texts: shown or not; no text read)
    bool motdShown = false, detailsShown = false;
    int result = 0;                                 // +0x5F4 what the leaving chose (1 load, 2 new character, -1 back, -2 main menu)
    mpsessionrules::CharState state;
    u32 button[mpsessionrules::kCharButtons] = {};  // LoadCharacter +0x2C0, NewCharacter +0x2C4, DeleteCharacter +0x2C8, Back +0x2CC, MainMenu +0x2D0
    u32 id[mpsessionrules::kCharButtons] = {};
};

struct CreateModel
{
    u32 root = 0;                                     // the character create
    u32 edit = 0;                                     // +0x110 CharacterName (its text is typed through the text entry page)
    u32 figure = 0, desc = 0;                         // +0x104 BaseCostume (the body in 3D), +0x114 StartingDesc
    int result = 0;                                   // +0xE4 what the leaving chose (1 the create's answer 1, 2 any other but 4, -1 back)
    mpsessionrules::CreateState state;
    u32 button[mpsessionrules::kCreateButtons] = {};  // SelectShip +0x10C, Back +0x108
    u32 id[mpsessionrules::kCreateButtons] = {};
};
} // namespace mpsession
