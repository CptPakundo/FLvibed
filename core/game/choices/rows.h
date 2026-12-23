// FLvibed - the choices of HD Edition 0.8's installer, a row each (what a part's word means: table.h). From its source at tag 0.8
// (mod_options.iss: what each writes; ui.iss: names, defaults). The options page shows a row only where the install has its files.
//   choice <id> | <name> | now, room or start, and "trial", "asks", "undo" (table.h Choice) | <HD Edition's default> | <help>
//   value  <id> | <name>
//   mod    <name> | <file>   whose the choices after it are, where the install has that file (else FLvibed's own doing)
//   page   <page> | <head>   where the choices after it stand on the options page (core\ui\options_page.cpp kPages); a page's heads come in
//                            the order they are first named here
#pragma once

namespace choices
{
// (in pieces: the compiler's limit for one)
inline constexpr const char* const kRows[] = {
    // ---- the picture: how the game is drawn. First, the others hang on it
    R"(
mod HD Edition | EXE\HDEResources.dll

page performance | DISPLAY
page performance | GRAPHICS
choice renderer | Renderer | start trial asks | dxwrapper | What draws the game. If one does not start, the next start uses the last that worked.
value dxwrapper | DxWrapper, DirectX 9
value voodoo_new | dgVoodoo, DirectX 11
value voodoo_old | dgVoodoo, older version for AMD and Intel
value plain | Original, DirectX 8
value lighting | Original with the lighting fix
load d3d8.dll | EXE\d3d8_dxwrapper.dll | EXE\d3d8_dgvoodoo_new.dll | EXE\d3d8_dgvoodoo_old.dll | - | EXE\d3d8_legacy.dll
take EXE\dgVoodoo.conf | - | EXE\dgVoodoo_new.conf | EXE\dgVoodoo_old.conf | - | -
plugin~ | - | - | - | LightingBugFix.dll | -

choice antialiasing | Anti-aliasing | start trial | auto | Smooths jagged edges.
value off | Off
value 2 | 2x
value 4 | 4x
value 8 | 8x
value auto | Automatic
key! {renderer=dxwrapper} EXE\dxwrapper.ini # AntiAliasing | 0 | 2 | 4 | 8 | 1
key! {renderer=voodoo_new} EXE\dgVoodoo.conf # Antialiasing | appdriven | 2x | 4x | 8x | n/a
raw {renderer=voodoo_old} EXE\dgVoodoo.conf # 6A | 00 | 02 | 04 | 08 | n/a
bytes {renderer=plain,lighting} SwapEffect1 | 03 | 01 | 01 | 01 | n/a
bytes {renderer=plain,lighting} SwapEffect2 | 03 | 01 | 01 | 01 | n/a
bytes {renderer=plain,lighting} SwapEffect3 | 04 | 01 | 01 | 01 | n/a
bytes {renderer=plain,lighting} SwapEffect4 | 02 | 01 | 01 | 01 | n/a
bytes {renderer=plain,lighting} SwapEffect5 | 03 | 01 | 01 | 01 | n/a
bytes {renderer=plain,lighting} SwapEffect6 | 04 | 01 | 01 | 01 | n/a
bytes {renderer=plain,lighting} Samples | 00 | 02 | 04 | 08 | n/a

choice refresh_rate | Refresh rate | start trial asks | 60 | For the older dgVoodoo: your monitor's refresh rate.
value 60 | 60 Hz
value 75 | 75 Hz
value 100 | 100 Hz
value 120 | 120 Hz
value 144 | 144 Hz
value 165 | 165 Hz
value 180 | 180 Hz
value 200 | 200 Hz
value 240 | 240 Hz
value 280 | 280 Hz
value 360 | 360 Hz
raw! {renderer=voodoo_old} EXE\dgVoodoo.conf # 6E | 3C 00 | 4B 00 | 64 00 | 78 00 | 90 00 | A5 00 | B4 00 | C8 00 | F0 00 | 18 01 | 68 01

choice filter | Texture filtering | start trial | auto | Keeps slanted surfaces sharp.
value off | Off
value 2 | 2x
value 4 | 4x
value 8 | 8x
value 16 | 16x
value auto | Automatic
key! {renderer=dxwrapper} EXE\dxwrapper.ini # AnisotropicFiltering | 0 | 2 | 4 | 8 | 16 | 1
key! {renderer=voodoo_new} EXE\dgVoodoo.conf # Filtering | appdriven | 2 | 4 | 8 | 16 | n/a
raw {renderer=voodoo_old} EXE\dgVoodoo.conf # 86 | 00 | 02 | 04 | 08 | 10 | n/a
bytes {renderer=plain,lighting} FilterMag | 02 | 03 | 03 | 03 | 03 | n/a
bytes {renderer=plain,lighting} FilterMin | 02 | 03 | 03 | 03 | 03 | n/a
bytes {renderer=plain,lighting} FilterMax | 01 | 02 | 04 | 08 | 10 | n/a

page performance | POST EFFECTS
choice reshade | ReShade | start trial | on | Draws the effects below. Home opens its own menu.
value off | Off
value on | On
load {renderer=dxwrapper} d3d9.dll | - | EXE\ReShade32.dll
load {renderer=voodoo_new,voodoo_old} dxgi.dll | - | EXE\ReShade32.dll

choice saturation | Vivid colors | start | on | Stronger colors.
value off | Off
value on | On
item {reshade=on} EXE\ReShadePreset.ini # Techniques | - | Colourfulness

choice sharpening | Sharpening | start | on | A crisper picture.
value off | Off
value on | On
item {reshade=on} EXE\ReShadePreset.ini # Techniques | - | ContrastAdaptiveSharpen

choice hdr | Simulated HDR | start | off | More depth between bright and dark.
value off | Off
value on | On
item {reshade=on} EXE\ReShadePreset.ini # Techniques | - | HDR

choice bloom | Bloom | start | off | Bright lights glow.
value off | Off
value on | On
item {reshade=on} EXE\ReShadePreset.ini # Techniques | - | MagicBloom

// (a borderless window that the install has not: modules\display\src\winmode.*, which covers the monitor; HD Edition's follows the resolution)
page performance | DISPLAY
choice display_mode | Display mode | start trial asks undo | fullscreen | How the game stands on your screen. Borderless covers it as a window.
value fullscreen | Fullscreen
value windowed | Windowed
value borderless | Borderless windowed
does display borderless
was EXE\FLController.ini # Controller borderless | 0=-, 2=borderless
without EXE\HDEResources.dll, EXE\d3d8.dll | borderless
bytes DisplayStart | 01 | 00 | own 00
bytes DisplayNewWindow | CA 02 | CA 02 | own 00 00
bytes DisplayStyle | CA 02 | CA 02 | own 00 00
item?~ {reshade=on} EXE\ReShadePreset.ini # Techniques | - | Tonemap | Tonemap

// (switched on here it is core\host\focus.cpp's: the mouse goes back to Windows, and no display mode takes the focus back)
choice run_in_background | Keep running in the background | now | off | The game goes on when you switch to another window.
value off | Off
value on | On
does display keep_running
was EXE\FLController.ini # Controller run_in_background | 1=on, true=on
bytes [display_mode,run_in_background] PauseInactive | 83 FF 01 0F 94 C2 | 83 FF 01 0F 94 C2 | 83 FF 01 0F 94 C2 | own BA 01 00 00 00 90 | 83 FF 01 0F 94 C2 | own BA 01 00 00 00 90
bytes [display_mode,run_in_background] PauseStory | 74 | own EB | 74 | 74 | 74 | 74

page performance | DISTANCE
choice draw_distance | Draw distance | start | 15 | How far ships, stations and rocks are drawn in full detail.
value 1 | 1x, original
value 2 | 2x
value 3 | 3x
value 4 | 4x
value 5 | 5x
value 6 | 6x
value 7 | 7x
value 8 | 8x
value 10 | 10x
value 12 | 12x
value 15 | 15x
key! EXE\flplusplus.ini # lod_scale | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 10 | 12 | 15

choice effect_distance | Effect distance | start | 15 | How far engine glows, trails and other effects are drawn.
value 1 | 1x, original
value 2 | 2x
value 3 | 3x
value 4 | 4x
value 5 | 5x
value 6 | 6x
value 7 | 7x
value 8 | 8x
value 10 | 10x
value 12 | 12x
value 15 | 15x
key! EXE\flplusplus.ini # pbubble_scale | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 10 | 12 | 15

choice character_detail | Character detail | start | 15 | How far away people are drawn in full detail.
value 1 | 1x, original
value 2 | 2x
value 3 | 3x
value 4 | 4x
value 5 | 5x
value 6 | 6x
value 7 | 7x
value 8 | 8x
value 10 | 10x
value 12 | 12x
value 15 | 15x
key! EXE\flplusplus.ini # character_detail_scale | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 10 | 12 | 15

page performance | EFFECTS
choice reflections | Reflections | start | shiny | How shiny ships look.
value original | Original
value shiny | Shiny
value shiniest | Shiniest
swap DATA\FX\ # envmapbasic.mat | | _shiny | _shinier

choice explosions | Ship explosions | start | original | The looks of exploding ships.
value original | Original
value new | New
swap DATA\FX\ # effects_explosion.ini | | _new

choice missiles | Missile effects | start | original | The looks of missiles and torpedoes.
value original | Original
value new | New
swap DATA\FX\WEAPONS\ # br_empmissile.ale, br_missile01.ale, br_missile02.ale, ku_empmissile.ale, ku_missile01.ale, ku_missile02.ale, ku_torpedo01.ale, li_empmissile.ale, li_missile01.ale, li_missile02.ale, li_torpedo01.ale, pi_missile01.ale, pi_missile02.ale, rh_empmissile.ale, rh_missile01.ale, rh_missile02.ale | | _new

choice engine_trails | Engine trail on your ship | start | on | Your own ship leaves a trail too.
value off | Off
value on | On
key DATA\EQUIPMENT\engine_equip.ini # trail_effect_player | *_playtrail | *_trail

choice planets | Wide planet views | room | on | City and planet views cut for 16:9 screens.
value off | Off
value on | On
swap DATA\SCRIPTS\BASES\ # br_01_cityscape_hardpoint_01.thn, br_02_cityscape_hardpoint_01.thn, br_03_cityscape_hardpoint_01.thn, bw_01_cityscape_hardpoint_01.thn, bw_02_cityscape_hardpoint_01.thn, hi_01_cityscape_hardpoint_01.thn, hi_02_cityscape_hardpoint_01.thn, ku_01_cityscape_hardpoint_01.thn, ku_02_cityscape_hardpoint_01.thn, ku_03_cityscape_hardpoint_01.thn, li_01_cityscape_hardpoint_01.thn, li_02_cityscape_hardpoint_01.thn, li_03_cityscape_hardpoint_01.thn, li_04_cityscape_hardpoint_01.thn, rh_01_cityscape_hardpoint_01.thn, rh_02_cityscape_hardpoint_01.thn, rh_03_cityscape_hardpoint_01.thn | | _169
)",
    // ---- playing
    R"(
page new game | NEW GAME
choice story | Campaign | room | story | What a new game starts. A saved game keeps its own.
value story | Story
value open | Open universe
value open_pirate | Open universe, pirate
key EXE\newplayer.fl # Mission | Mission_01a | Mission_13 | Mission_13
swap DATA\MISSIONS\M13\ # m13.ini | | _opensp_normal | _opensp_pirate
text? DATA\MISSIONS\M12\m12.ini | [;Trigger] ^ nickname = m13_osp_warning | [Trigger] ^ nickname = m13_osp_warning | [Trigger] ^ nickname = m13_osp_warning
text? DATA\MISSIONS\M12\m12.ini | ;Act_ActTrig = m13_osp_warning | Act_ActTrig = m13_osp_warning | Act_ActTrig = m13_osp_warning

page general | GAMEPLAY
choice level_limits | Level limits | start | on | Off: you can buy ships and equipment above your level. A server may refuse them.
value on | On
value off | Off
bytes DealerLevelGateBuy | 74 | EB
bytes DealerLevelGateShow | 74 | EB
bytes ShipLevelGate | 74 | EB
plugin? | MPRep.dll | MPRep_no_level_reqs.dll

choice npc_shields | Enemy shields recharge | start | off | Other ships' shields recharge like yours. Makes fights harder.
value off | Off
value on | On
swap DATA\SHIPS\ # loadouts.ini | | _regen
key DATA\MISSIONS\lootprops.ini # drop_properties | 6, *, 0, 2, 1 | 0, *, 0, 2, 1

choice jump_tunnel | Jump tunnel | room | 5 | How long a jump takes.
value 10 | 10 seconds, original
value 5 | 5 seconds
value 2 | 2.5 seconds
value 0 | None
key DATA\FX\jumpeffect.ini # jump_out_tunnel_time | 7 | 3.5 | 1.75 | 0
key DATA\FX\jumpeffect.ini # jump_in_tunnel_time | 3 | 1.5 | 0.75 | 0

choice scene_skip | Skip story scenes | now | on | Esc skips a story scene.
value off | Off
value on | On
bytes SceneSkip | 8A 50 | EB 0C

page general | START AND SAVES
choice startup_movies | Startup movies | start | skip | The movies when the game starts: Microsoft, Digital Anvil and Freelancer's own.
value play | Play
value skip | Skip
was EXE\FLSubtitles.ini # Subtitles movie_skip | 1=skip
text EXE\freelancer.ini | movie_file = * | ;movie_file = *
need EXE\freelancer.ini # movie_file > DATA\ | any | -

page general | GAMEPLAY
choice console | Command console | start | on | Type commands in the chat, single player only. "help" lists them.
value off | Off
value on | On
plugin | - | console.dll

page general | START AND SAVES
choice save_folder | Separate save folder | start | off | HD Edition keeps its own saves. Your other saves are kept, but not shown.
value off | Off
value on | On
key EXE\flplusplus.ini # save_folder_name | Freelancer | FreelancerHDE
)",
    // ---- sound and words
    R"(
page audio | SOUND AND VOICES
choice voices | More pilot voices | start | on | More voices for the pilots you meet. Off where HD Edition's setup had put them in: five factions keep one of them.
value off | Off
value on | On
add DATA\MISSIONS\faction_prop.ini # voice = pilot_f_mil_m01 | - | voice = pilot_f_mil_m01a ^ voice = pilot_f_mil_m01b
add DATA\MISSIONS\faction_prop.ini # voice = pilot_f_mil_m02 | - | voice = pilot_f_mil_m02a ^ voice = pilot_f_mil_m02b
add DATA\MISSIONS\faction_prop.ini # voice = pilot_f_leg_f01a | - | voice = pilot_f_leg_f01b
add DATA\MISSIONS\faction_prop.ini # voice = pilot_f_leg_m01 | - | voice = pilot_f_leg_m01b
add DATA\MISSIONS\faction_prop.ini # voice = pilot_f_ill_m01 | - | voice = pilot_f_ill_m01b
add DATA\MISSIONS\faction_prop.ini # voice = pilot_f_ill_m02 | - | voice = pilot_f_ill_m02a ^ voice = pilot_f_ill_m02b
add?~ DATA\MISSIONS\faction_prop.ini # voice = pilot_f_leg_f01 ^ mc_costume = * | - | voice = pilot_f_leg_f01a ^ voice = pilot_f_leg_f01b
add?~ DATA\MISSIONS\faction_prop.ini # voice = pilot_f_leg_m01b ^ voice = pilot_f_leg_f01a | - | voice = pilot_f_leg_f01

choice callsign | Call sign | start | player 1 1-1 | What others call you in single player.
value player 1 1-1 | Freelancer Alpha 1-1
value li_n 2 2-5 | Navy Beta 2-5
value br_p 8 3-4 | Bretonia Police Iota 3-4
value rh_n 5 11-6 | Military Epsilon 11-6
value ku_n 22 4-9 | Naval Forces Matsu 4-9
value gd_im 14 18-6 | IMG Red 18-6
value co_kt 29 7-3 | Kishiro Yanagi 7-3
value fc_ou 10 9-12 | Outcasts Lambda 9-12
value fc_bd 17 16-13 | Dragons Green 16-13
value co_os 13 8-0 | Spa and Cruise Omega 8-0
value co_khc 6 11-17 | Daumann Zeta 11-17
value co_be 4 5-7 | Bowex Delta 5-7
value fc_or 11 0-0 | Order Omicron 0-0
value li_lsf 3 6-9 | LSF Gamma 6-9
value fc_lh 9 4-20 | Hacker Kappa 4-20
key EXE\freelancer.ini # DLL | callsign.dll, player 1 1-1 | callsign.dll, li_n 2 2-5 | callsign.dll, br_p 8 3-4 | callsign.dll, rh_n 5 11-6 | callsign.dll, ku_n 22 4-9 | callsign.dll, gd_im 14 18-6 | callsign.dll, co_kt 29 7-3 | callsign.dll, fc_ou 10 9-12 | callsign.dll, fc_bd 17 16-13 | callsign.dll, co_os 13 8-0 | callsign.dll, co_khc 6 11-17 | callsign.dll, co_be 4 5-7 | callsign.dll, fc_or 11 0-0 | callsign.dll, li_lsf 3 6-9 | callsign.dll, fc_lh 9 4-20

choice audio_rows | More volume settings | now | off | Adds interface and ambience volume to this page.
value off | Off
value on | On
bytes InterfaceVolume | 38 | 83
bytes AmbienceVolume | 39 | 84
text DATA\INTERFACE\optlist.ini | ;option = 1411, 2454, 50, true, false | option = 1411, 2454, 50, true, false
text DATA\INTERFACE\optlist.ini | ;option = 1412, 2455, 50, true, false | option = 1412, 2455, 50, true, false
even 583 # 538 | yes | -
even 584 # 539 | yes | -

choice background_sound | Sound in the background | start | off | Keeps the sound on while another window is in front.
value off | Off
value on | On
bytes SoundFocusBuffers | 00 | 80
bytes SoundFocusStream | 00 | 80

page general | LANGUAGE
choice english | English text and voice fixes | start | on | Corrected English text and voices. Off also removes HD Edition's added names.
value off | Off
value on | On
swap EXE\ # resources.dll, serverresources.dll, offerbriberesources.dll, nameresources.dll, misctextinfo2.dll, misctext.dll, infocards.dll, equipresources.dll | | _tsr
swap DATA\AUDIO\ # nnvoice.utf, pilot_f_ill_m02.utf, pilot_f_ill_m02a.utf, pilot_f_ill_m02b.utf, pilot_f_leg_m01.utf | | _eng
swap? DATA\MOVIES\ # fl_intro.wmv | | _en_hd
bytes? GoodsStandingText | 1C 06 00 00 | 1E 00 07 00
bytes? ShipStandingText | 1C 06 00 00 | 1E 00 07 00
key DATA\EQUIPMENT\select_equip.ini # ids_name | 1083 | 458812
plugin | - | Zone.dll
plugin | - | Territory.dll
plugin | - | ranks.dll

choice cyrillic | Cyrillic font and chat | start | off | For Russian text, on screen and typed in the chat.
value off | Off
value on | On
key DATA\FONTS\fonts.ini # font | Agency FB | Agency FB Cyrillic
key DATA\FONTS\rich_fonts.ini # font | *, Agency FB, * | *, Agency FB Cyrillic, *
text DATA\FONTS\fonts.ini | path = FONTS/AGENCYR.ttf | ;path = FONTS/AGENCYR.ttf
text DATA\FONTS\fonts.ini | ;path = FONTS/AGENCYR_CR.ttf | path = FONTS/AGENCYR_CR.ttf
plugin | - | cyrillic_chat.dll
)",
    // ---- the game's own flight display and windows (what FLvibed draws itself does not change with them)
    R"(
page hud | ORIGINAL HUD
choice wide_hud | Wide flight display (original HUD) | start | on | Shows pictures of your ship and your target, on 16:9 and wider screens.
value off | Off
value on | On
plugin | - | HudFacility.dll
plugin | - | HudTarget.dll
plugin | - | HudStatus.dll
key DATA\INTERFACE\HudShift.ini # position | 4e0a80, -0.3630, 4e0a94, -0.3025 | 4e0a80, -0.1245, 4e0a94, -0.2935
key DATA\INTERFACE\HudShift.ini # position | 4e10ff, -0.4820, 4e1107, -0.2000 | 4e10ff, -0.2430, 4e1107, -0.2030
key DATA\INTERFACE\HudShift.ini # position | 4e1145, -0.4820, 4e1158, -0.2000 | 4e1145, -0.2430, 4e1158, -0.2030
key DATA\INTERFACE\HudShift.ini # position | 4e1180, -0.4820, 4e1188, -0.2180 | 4e1180, -0.2430, 4e1188, -0.2210
key DATA\INTERFACE\HudShift.ini # position | 4e11e2, -0.4820, 4e11f0, -0.2180 | 4e11e2, -0.2430, 4e11f0, -0.2210
key DATA\INTERFACE\HudShift.ini # position | 4e175c, -0.4940, 4e1764, -0.3610 | 4e175c, -0.2550, 4e1764, -0.3610
key DATA\INTERFACE\HudShift.ini # position | 4da2fa, 0.4180, 4da30e, -0.2900 | 4da2fa, 0.1765, 4da30e, -0.3025
key DATA\INTERFACE\HudShift.ini # position | 4e14db, -0.2020, 4e14e3, -0.3700 | 4e14db, -0.0180, 4e14e3, -0.3700
text DATA\INTERFACE\keymap.ini | ids_name = 458757 ^ ids_info = 2409 | ids_name = 458791 ^ ids_info = 458792
bytes TargetScreenText | FF 05 00 00 | 26 00 07 00

choice weapon_groups | Weapon group buttons (original HUD) | start | on | Three weapon group buttons on the ship panel.
value off | Off
value on | On
plugin | - | HudWeaponGroups.dll

choice target_top | Target seen from above (original HUD) | start | off | Shows your target from above.
value off | Off
value on | On
bytes TargetFromAbove | 00 | 01

choice dark_hud | Dark windows (original windows) | start | off | A dark look for the original HUD and windows.
value off | Off
value on | On
swap DATA\INTERFACE\BASESIDE\ # city_maneuvertab1.cmp, city_maneuvertab2.cmp, city_maneuvertab3.cmp | | _darkhud
swap DATA\INTERFACE\HUD\ # hud_guagewindow.cmp, hud_maneuverbox1.cmp, hud_maneuverbox2.cmp, hud_maneuverbox3.cmp, hud_maneuverbox4.cmp, hud_maneuverbox5.cmp, hud_maneuverbox6.cmp, hud_maneuverbox7.cmp, hud_maneuverbox8.cmp, hud_maneuverbox9.cmp, hud_nnbox4.cmp, hud_nnbox5.cmp, hud_nnbox6.cmp, hud_nnbox7.cmp, hud_numberboxes.cmp, hud_shipinfo_min.cmp, hud_shipinfo_min.3db, hud_steeringarrow.3db, hud_target_min.cmp | | _darkhud
swap [wide_hud,dark_hud] DATA\INTERFACE\HUD\ # hud_shipinfo.cmp, hud_target.cmp | | _darkhud | _adv_wide_hud | _adv_wide_hud_darkhud
swap DATA\INTERFACE\INTRO\ # OBJECTS | | _darkhud
swap DATA\INTERFACE\LOADSAVE\ # front_button.cmp, front_infowindow.cmp, ls_background.cmp | | _darkhud
swap DATA\INTERFACE\MULTIPLAYER\CHAT\ # chat_chat_textbox.cmp | | _darkhud
swap DATA\INTERFACE\MULTIPLAYER\TRADE\ # trade_background.cmp, trade_backgroundold.cmp | | _darkhud
swap DATA\INTERFACE\NEURONET\CHAT\ # chat.txm, chat_background.cmp | | _darkhud
swap DATA\INTERFACE\NEURONET\INVENTORY\ # char_infowindow.cmp, front_button.cmp, front_options_box.cmp, front_options_box2.cmp, front_shortoptions_box.cmp, front_shortoptions_box2.cmp, hlp_window.cmp, inv_biginforcard.cmp, inv_biginforcard_center.cmp, partitionline.3db, repair_bakgrnd.cmp | | _darkhud
swap DATA\INTERFACE\NEURONET\NAVMAP\NEWNAVMAP\ # navmap_background.cmp, nav_info.cmp, nav_navmap_left.cmp, nav_navmap_right.cmp, nav_selector.3db, nav_selectorhand.cmp, nav_zoomin.cmp, nav_zoomout.cmp | | _darkhud
swap DATA\INTERFACE\NEURONET\NEWSVENDOR\ # news_background.cmp, news_headlineframe.3db, news_headlineicon.3db, news_textframe.3db, news_videowindow.3db | | _darkhud
swap DATA\INTERFACE\NEURONET\OPTIONS\ # alt-f4window.cmp, escapewindow.3db, escapewindow2.cmp, gameoverwindow.cmp, missionfailed.cmp | | _darkhud
swap DATA\INTERFACE\NEURONET\ # errorexplanation.cmp | | _darkhud
swap DATA\INTERFACE\TEXTOFFER\ # conversationoffer.cmp | | _darkhud

choice icons | Icons | start | original | The icons of the original windows, the goods and the mouse pointer.
value original | Original in high resolution
value alternative | Alternative
value flat | Flat
swap DATA\SCREENS\ # cursor.txm | | _alt | _flaticons
swap DATA\INTERFACE\ # buttontextures.txm | | _alt | _flaticons
swap DATA\INTERFACE\BASESIDE\ # bar.3db, cityscape.3db, commod_trader.3db, deck.3db, equipment_dealer.3db, equiproomarrow.3db, frontdesk.3db, mission_vendor.3db, news_vendor.3db, repair.3db, salesman.3db, ship_dealer.3db, take_off.3db | | _alt | _flaticons
swap DATA\INTERFACE\HUD\ # hud_loot_bw.3db, hud_missilealert.3db, hud_shipinfo_button.3db, hud_shiptarget.3db, hud_trailalert.3db | | _alt | _flaticons
swap DATA\INTERFACE\NEURONET\ # ICONS | | _alt | _flaticons
swap DATA\INTERFACE\NEURONET\INVENTORY\ # ammo.3db, cargobay.3db, commodities.3db, equipmenticon.3db, inv_dump.3db, weaponsicon.3db | | _alt | _flaticons
swap DATA\INTERFACE\NEURONET\NAVMAP\NEWNAVMAP\ # nav_universebutton.3db | | _alt | _flaticons
swap DATA\INTERFACE\HUD\ # hud_damagebottom.3db, hud_damageleft.3db, hud_damageright.3db, hud_damagetop.3db, hud_grouprequest.3db, hud_infocard.3db, hud_trade.3db | | = | _flaticons
swap DATA\INTERFACE\NEURONET\INVENTORY\ # question.3db | | = | _flaticons
swap DATA\INTERFACE\NEURONET\NAVMAP\NEWNAVMAP\ # nav_allzonefilter.3db, nav_filter_physical.3db, nav_filter_political.3db, nav_friendlyzonefilter.3db, nav_hostilezonefilter.3db, nav_knownbases.3db, nav_labels.3db, nav_legendtoggle.3db, nav_minablezonefilter.3db, nav_patrol.3db | | = | _flaticons
swap DATA\INTERFACE\HUD\ # hud_radiationalert.3db | | _alt | =
key [wide_hud,icons] DATA\INTERFACE\HudShift.ini # position | 4e1247, -0.2650, 4e124f, -0.2680 | = | 4e1247, -0.2620, 4e124f, -0.2680 | 4e1247, -0.0595, 4e124f, -0.2780 | 4e1247, -0.0595, 4e124f, -0.2780 | 4e1247, -0.0565, 4e124f, -0.2780
key [wide_hud,icons] DATA\INTERFACE\HudShift.ini # position | 4e12b4, -0.2650, 4e12bc, -0.2990 | = | 4e12b4, -0.2610, 4e12bc, -0.2990 | 4e12b4, -0.0595, 4e12bc, -0.3090 | 4e12b4, -0.0595, 4e12bc, -0.3090 | 4e12b4, -0.0555, 4e12bc, -0.3090

choice small_text | Small text fix (original windows) | start | off | Brings back text that is missing in the original windows on large screens.
value off | Off
value 1440 | For 2560x1440 and 1920x1200
value 2160 | For 3840x2160 (4K)
value 2880 | For 5120x2880 (5K)
value 2160w | For 4K on Wine
text DATA\FONTS\fonts.ini | nickname = NavMap1600 ^ font = * ^ fixed_height = 0.015 | nickname = NavMap1600 ^ font = * ^ fixed_height = 0.025 | nickname = NavMap1600 ^ font = * ^ fixed_height = 0.025 | nickname = NavMap1600 ^ font = * ^ fixed_height = 0.025 | nickname = NavMap1600 ^ font = * ^ fixed_height = 0.025
text DATA\FONTS\fonts.ini | nickname = HudSmall ^ font = * ^ fixed_height = 0.03 | nickname = HudSmall ^ font = * ^ fixed_height = 0.03 | nickname = HudSmall ^ font = * ^ fixed_height = 0.029 | nickname = HudSmall ^ font = * ^ fixed_height = 0.02 | nickname = HudSmall ^ font = * ^ fixed_height = 0.024
text DATA\FONTS\fonts.ini | nickname = Normal ^ font = * ^ fixed_height = 0.035 | nickname = Normal ^ font = * ^ fixed_height = 0.035 | nickname = Normal ^ font = * ^ fixed_height = 0.029 | nickname = Normal ^ font = * ^ fixed_height = 0.02 | nickname = Normal ^ font = * ^ fixed_height = 0.024

choice map_background | Map background (original map) | start | original | The background of the original map.
value original | Original in high resolution
value alternative | Alternative
swap DATA\INTERFACE\NEURONET\NAVMAP\NEWNAVMAP\ # nav_prettymap.3db | | _custom

page general | START AND SAVES
choice start_picture | Loading picture | start | 1920x1080 | The picture shown while the game starts.
value original | 4:3, 1280x960, original
value 1280x720 | 16:9, 1280x720
value 1440x1080 | 4:3, 1440x1080
value 1920x1080 | 16:9, 1920x1080
value 1920x1440 | 4:3, 1920x1440
value 2560x1440 | 16:9, 2560x1440
value 2880x2160 | 4:3, 2880x2160
value 3840x2160 | 16:9, 3840x2160
value none | None
swap DATA\INTERFACE\INTRO\IMAGES\ # startupscreen_1280.tga | | _1280x720 | _1440x1080 | _1920x1080 | _1920x1440 | _2560x1440 | _2880x2160 | _3840x2160 | -

choice logo | Main menu logo | start | 1920x1080 | The FREELANCER logo in the main menu.
value original | 4:3, 800x600, original
value 960x720 | 4:3, 960x720
value 1280x720 | 16:9, 1280x720
value 1440x1080 | 4:3, 1440x1080
value 1920x1080 | 16:9, 1920x1080
value 1920x1440 | 4:3, 1920x1440
value 2560x1440 | 16:9, 2560x1440
value 2880x2160 | 4:3, 2880x2160
value 3840x2160 | 16:9, 3840x2160
value none | None
swap DATA\INTERFACE\INTRO\IMAGES\ # front_freelancerlogo.tga | | _960x720 | _1280x720 | _1440x1080 | _1920x1080 | _1920x1440 | _2560x1440 | _2880x2160 | _3840x2160 | -
)",
};

inline std::string RowsText()
{
    std::string all;
    for (const char* const piece : kRows)
        all += piece;
    return all;
}

// The places of the bytes: the code round each, the place itself and every absolute address as "??". Found once in the file of both
// HD Edition 0.8 and the original 1.1 (19 Dec 2026). What FLvibed's code reads too stands in core\flexe.h (DealerLevelGateBuy, ...Show,
// DisplayStart) and is asked there by name.
struct NamedPlace
{
    const char* name;
    const char* module;
    int off;
    const char* sig;
};
inline constexpr NamedPlace kPlaces[] = {
    {"ShipLevelGate", "Freelancer.exe", 14, "C4 05 7A 14 DD D8 FF 15 ?? ?? ?? ?? 84 C0 ?? ?? C7 06 01 00 00 00 EB 13 D8 9B F8 03"}, // the same test for a ship
    {"GoodsStandingText", "Freelancer.exe", 14, "CE E8 ?? ?? ?? ?? E9 EA 00 00 00 6A 00 68 ?? ?? ?? ?? 8B CE E8 ?? ?? ?? ?? E9"}, // string id: better terms needed (goods)
    {"ShipStandingText", "Freelancer.exe", 14, "24 14 E9 12 FC FF FF 83 F8 02 53 75 3F 68 ?? ?? ?? ?? 6A 1E 8B 8E A0 03 00 00 8B 01 FF 90 A8 00"}, // the same (ships)
    {"DisplayNewWindow", "Freelancer.exe", 6, "55 56 57 68 00 00 ?? ?? 52 50 6A 00 FF 15"}, // the window's style as it is made (the high word)
    {"DisplayStyle", "Freelancer.exe", 8, "C3 8B 74 24 24 68 00 00 ?? ?? 6A F0 56 FF 15"}, // ... and at every display setup (exe::WindowedStyle)
    {"PauseInactive", "Freelancer.exe", 6, "33 C0 5D C2 10 00 ?? ?? ?? ?? ?? ?? 88 15 ?? ?? ?? ?? FF 15 ?? ?? ?? ?? 84 C0 A0"}, // WM_ACTIVATEAPP: active or not, or always active
    {"PauseStory", "Freelancer.exe", 13, "FF 15 ?? ?? ?? ?? 84 C0 A0 ?? ?? ?? ?? ?? 1F 8A 0D ?? ?? ?? ?? 84 C9 74 0A 8A 0D"}, // ... a single player game inactive stops its frames (exe::FramesRun)
    {"InterfaceVolume", "Freelancer.exe", 14, "CE 8B 44 24 14 D9 5E 14 50 FF 52 04 81 FD ?? 05 00 00 75 49 68 83 05 00 00 E8"}, // the slider's option id
    {"AmbienceVolume", "Freelancer.exe", 14, "14 51 8B CE FF 50 04 E9 F1 00 00 00 81 FD ?? 05 00 00 75 49 68 84 05 00 00 E8"},
    {"SceneSkip", "Freelancer.exe", 14, "D2 3B CE 74 38 8B 41 08 80 78 06 00 74 1A ?? ?? 2D 84 D2 74 11 8A 50 15 84 D2 74 0A C6"}, // Esc's test in a story scene
    {"TargetScreenText", "Freelancer.exe", 14, "5D 00 8B CE E8 ?? ?? ?? ?? 6A 58 6A 00 68 ?? ?? ?? ?? 6A 00 6A 00 6A 01 6A 00 8D 54 24 50 52 6A"}, // string id of the target button
    {"TargetFromAbove", "Freelancer.exe", 14, "00 00 01 00 00 00 0C 00 00 00 ?? ?? ?? ?? ?? 00 00 00 01 00 00 00 0D 00 00 00 ?? ?? ?? ??"}, // the option's first value
    {"SoundFocusBuffers", "SoundManager.dll", 1, "90 ?? 04 00 2C ?? ?? ?? ?? 00 00 00 7B 30 30 30"}, // the buffers' flags: heard without the focus
    {"SoundFocusStream", "SoundStreamer.dll", 14, "1C 14 00 00 00 89 6C 24 2C C7 44 24 20 C0 ?? 01 00 74 08 8B 08 50 FF 51 08 89 1F 8B 84"},
    {"FilterMag", "RP8.dll", 14, "85 7C FE FF FF 10 00 00 00 6A 01 6A 00 6A ?? 68 ?? ?? ?? ?? 6A 10 8D 8D 68 FE FF FF E8"}, // the texture stage states at the start
    {"FilterMin", "RP8.dll", 14, "85 64 FE FF FF 11 00 00 00 6A 01 6A 00 6A ?? 68 ?? ?? ?? ?? 6A 11 8D 8D 50 FE FF FF E8"},
    {"FilterMax", "RP8.dll", 14, "85 04 FE FF FF 15 00 00 00 6A 01 6A 00 6A ?? 68 ?? ?? ?? ?? 6A 15 8D 8D F0 FD FF FF E8"},
    {"SwapEffect1", "RP8.dll", 14, "FE FF 83 BD 0C DE FE FF 00 74 09 C7 45 94 ?? 00 00 00 EB 19 8B 45 10 83 78 1C 00 75 09"}, // the device's swap effect, six ways to it
    {"SwapEffect2", "RP8.dll", 14, "EB 19 8B 45 10 83 78 1C 00 75 09 C7 45 94 ?? 00 00 00 EB 07 C7 45 94 ?? 00 00 00 E9 A5"},
    {"SwapEffect3", "RP8.dll", 14, "75 09 C7 45 94 ?? 00 00 00 EB 07 C7 45 94 ?? 00 00 00 E9 A5 00 00 00 C7 45 8C 00 00 00"},
    {"SwapEffect4", "RP8.dll", 14, "55 10 8B 42 20 83 E8 01 89 45 A4 C7 45 94 ?? 00 00 00 EB 19 8B 4D 10 83 79 1C 00 75 09"},
    {"SwapEffect5", "RP8.dll", 14, "EB 19 8B 4D 10 83 79 1C 00 75 09 C7 45 94 ?? 00 00 00 EB 07 C7 45 94 ?? 00 00 00 8B 55"},
    {"SwapEffect6", "RP8.dll", 14, "75 09 C7 45 94 ?? 00 00 00 EB 07 C7 45 94 ?? 00 00 00 8B 55 10 8B 42 1C 89 85 A4 BD FE"},
    {"Samples", "RP8.dll", 14, "45 90 89 45 C8 8B 4D A4 89 4D CC C7 45 D0 ?? 00 00 00 8B 55 94 89 55 D4 8B 45 0C 89 45"},
};
} // namespace choices
