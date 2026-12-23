// HUD 2's entry in the HUD module (hud2_entry.h): its places in core's frame and passes, published between the door's Enter and Leave, its one give-back list
// and its verbs.
#include "hud2_entry.h"

#include "archlook.h"
#include "h2_livecells.h"
#include "h2_navread.h"
#include "h2_pics.h"
#include "h2_reads.h" // HelpBack
#include "h2_where.h"
#include "extras/extras.h"
#include "game/cargoscan.h"
#include "game/subtarget.h"
#include "game/equiplost.h"
#include "game/fl.h"
#include "game/hostcalls.h"
#include "game/modslots.h"
#include "game/prof.h"
#include "game/screens/maker.h"
#include "game/screens/modwindows.h"
#include "hudvis.h"
#include "hudparts_off.h"
#include "hud2.h"
#include "hud2_frame.h" // GameHudOff
#include "hud2_record.h" // PassFrame
#include "binds_screen.h"
#include "h2_ask.h"
#include "game/screens/tutorial_screen.h"
#include "h2_dock.h"
#include "h2_dockcam.h"
#include "h2_menus.h"
#include "h2_game.h"     // LbPickerDrew / LbGoalsDrew (core\ui\lbmod.h drawn), LookWorn
#include "h2_housetype.h"
#include "ui/lbmod.h"
#include "modelprobe.h"
#include "modelslot.h"
#include "npcicons.h"
#include "mapcells.h"
#include "navnew.h"
#include "navskin.h"
#include "basepage.h"
#include "chatline.h"
#include "nnpage.h"
#include "pages/page_record.h"
#include "pages/pagerun.h"
#include "nnstrip.h"
#include "skinlists.h"
#include "skinload.h"
#include "skinmenu.h"
#include "skinover.h"
#include "skinchip.h"
#include "ui/hud2_kit.h" // SetLook
#include "ui/hud_door.h"
#include "ui/hud_rows.h"
#include "h2_letters.h"
#include "ui/typeblock.h"
#include "ui/views.h"
#include "uiskin.h"
#include "uistrip.h"
#include "windowtext.h"
#include "ui/winplates.h"

#include <sstream>

namespace hud2entry
{
// The draw kit (core\ui\hud2_kit.h SetLook) in the look HUD 2 wears; `on` false: its own again
static void WearLook(bool on, const h2game::WornLook& k)
{
    if (!on)
        return hud2kit::SetLook(nullptr);
    hud2kit::Look w;
    w.face = h2housetype::KitFace(k.type.c_str()), w.scale = k.scale;
    w.ink = k.white, w.frame = k.frame, w.ground = k.ground, w.line = k.line, w.outline = h2game::PlateOutline;
    hud2kit::SetLook(&w);
}

// HUD 2's frame. A Neural Net tab open or on its way (nnstrip::Wanted: the game's window manager holds one, the scrim and the page's cover stand) is a
// window over the flight, also where the frame's mode reads flight: between two tabs (the old window's close, the new one's open) and on a first open no
// window root is shown yet, and the reticle's ring and mark faded in over the cover and stood on the next page's first frames (issue 62's gap).
static void Flight(float dt, const views::HudContext& c)
{
    if (c.space && nnstrip::Wanted())
    {
        views::HudContext window = c;
        window.space = false, window.spaceUi = true;
        hud2::Update(dt, window);
        return;
    }
    hud2::Update(dt, c);
}

static void Skin(float dt, bool padOwns, bool enabled, bool docked)
{
    const hudrows::Values& h = hudrows::g;
    pagerec::Frame(); // (the frames a take's surfaces stand in: page_record.h)
    // HUD 2's look over the menus and rooms comes with HUD 2 (ui_style 0, the game's own menus inside HUD 2, retired 13 Nov 2026: audit 113_); the
    // classic HUD's frames never reach here, but a frame of a leave can
    const bool skin = h.hudStyle != 0;
    uiskin::Context sc;
    sc.skin = skin;
    sc.pad = padOwns;
    sc.enabled = enabled;
    {
        perf::Scope ps("hud.uiskinUpdate");
        uiskin::Update(dt, sc);
    }
    skinmenu::Frame(dt);
    h2binds::Update(dt, views::DevicePad()); // (the options page has the pad while it stands, so `padOwns` says nothing here)
    h2menus::Update(dt, padOwns); // (before the question over it: the press that answers that one is none of the menu's)
    h2ask::Update(dt, padOwns);
    nnstrip::Update(dt, padOwns);
    {
        perf::Scope ps("hud.nnpage");
        nnpage::Update(dt, padOwns);
    }
    {
        perf::Scope ps("hud.basepage");
        basepage::Update(dt, padOwns);
    }
    {
        perf::Scope ps("hud.uistrip");
        uistrip::Update(dt, enabled && skin && docked);
    }
    {
        perf::Scope ps("hud2.core.dockUpdate");
        h2dock::Update(dt, padOwns);
    }
    {
        perf::Scope ps("hud2.core.dockcam");
        h2dockcam::Update(dt, padOwns); // (after the page, which says the hardpoint in hand)
    }
    skinlists::Frame(enabled && skin); // the save lists: the rows that fit their panel at HUD 2's text size
    if (skin)
        mapcells::Background(docked); // the player's system's map cells started as the player enters it (GitHub 95 option B)
    winplates::SetMapOver(enabled && skin && navnew::Grown());
    // a NeuroNet page places the game's card through it whatever window_text says: with it off the card stood at the game's place, its title and X over the
    // page and the faction names gone (Shockwave's Steam Deck, 7 Nov 2026)
    perf::Scope ps("hud.windowtext");
    windowtext::Frame((h.windowText || pagerun::Standing()) && enabled && skin);
    h2game::WornLook worn; // (the look the last frame drew)
    const bool look = h2game::LookWorn(worn) && enabled && skin;
    windowtext::ModLetters(look, worn.type.c_str(), worn.white);
    if (look || !(enabled && skin)) // (no frame for a moment, as in a load: what it wore)
        WearLook(look, worn);
}

static bool UnderBegin(void* device, bool flying)
{
    hud2rec::PassFrame(); // (the pass recorder's frames: `hud2 bench passes`, a test verb; off, one test)
    const bool menuOver = flying && uiskin::ModalOpen();
    // The game's option 10 off hides HUD 2 (docs\game\ui.md "The option table"): HD Edition's HUDless key writes it (the cues, the pad's layer and
    // the subtitles then stay, as on the classic HUD), and so does FLvibed's hud_hidden (core\game\hudhold.h: there the cues and the
    // pad's layer go too, the subtitles stay). HUD 2's own lines stay in both (hud2.cpp RowsOnly). The
    // returned menuOver is the modal menu's alone
    hud2::SetMenuOver(menuOver, hud2::GameHudOff(flying, flying ? fl::GameOption(10) : -1));
    // the native HUD switch and the game's 3D views in HUD 2's windows: before the UI pass draws the controls (any mode: restores)
    {
        prof::Scope pf("under.hud2", prof::kPart); // (the HUD 2 profile's parts, core\game\prof.h)
        hud2::RenderUnderHud(device);
    }
    basepage::Claim(); // (a docked window that showed in this frame's update: the page's from this frame, not the next)
    windowtext::ApplyCuts();
    nnpage::Under(); // (after the game's update, before its UI pass: what the game shows again each frame)
    chatline::Under(); // (the open chat line's box off the screen before the pass draws it: HUD 2's line stands for it)
    modwindows::HideAlerts(h2game::NnModsDrew()); // (a mod's alerts HUD 2 drew: the game's drawing of them)
    uiskin::TipUnder(); // (the same for the room character's name card)
    h2dockcam::Under(device); // (the wire and the considered item on the ship in the room, over the room just drawn)
    modelprobe::Ask();  // the model probe's squares (a test verb; nothing unless it was asked)
    modelslot::Pass();  // the 3D models the pages and the probe asked for, under the UI (nothing when none was)
    return menuOver;
}

// The under pass's end: the skin's glass (the extras' shield cue follows it, through the door).
static void UnderEnd(void* device)
{
    prof::Scope pf("under.glass", prof::kPart);
    uiskin::RenderUnder(device);
}

// The overlay: HUD 2's panels (the extras' cues come first, through the door; the flight modals draw over it).
static void Overlay(void* device) { hud2::Render(device); }

static const std::vector<views::HudRect>* StripDrawn() { return &uistrip::Drawn(); }
// The skin's marks over the game's UI; true while a Neural Net window slides to HUD 2's page, which brings its own prompts (h2_dock.h Slides)
static bool DrawOver(void* device) { return uiskin::DrawOver(device), h2dock::Slides(); }

// Before the prompt lane: the docked overlay, then the dialogs over the game's UI, the lane staying above them
static void Strip(void* device)
{
    uiskin::GiveWordIconsBack(); // (first after the game's UI pass: the docked icons were hidden for that pass alone)
    modwindows::GiveAlertsBack(); // (the same)
    // (HUD 2's own docked page has the place card, the rooms' words and the tabs in it: the strip and the map's words get
    // nothing to draw on that frame, which also clears the strip's rectangles, the prompt lane's and tooltips' keep-outs)
    // (the map's page stands over the map's own marks and names, drawn first)
    uiskin::DrawMapCanvas(device);
    h2dock::Picture(device); // (what a page that closes stood over, without the page)
    // (the older docked look - the strip, the card, the room's words, the older map's words - never with HUD 2's pages on, on any frame:
    // h2dock::Owns, OW 2469. Its draws below are only the menu pages' over the map, as on a frame a page
    // or the head of a slide stands they get nothing: one frame of the older strip stood as the map opened, remnant 2, OW 2428)
    const bool older = !h2dock::Owns();
    void* const old = hud2::DockPass(device) || h2dock::Slides() || hud2::DockStands() ? nullptr : device;
    {
        prof::Scope pf("strip.uistrip", prof::kPart); // (the HUD 2 profile's parts, core\game\prof.h)
        uistrip::Draw(old, older);
    }
    {
        prof::Scope pf("strip.map", prof::kPart);
        uiskin::DrawMap(old);
    }
    // (the subtitles in HUD 2's look where no pass of it drew them: bases and cutscenes; and a question, so after the older pages, which lie
    // under it)
    hud2::SubsPass(device);
    typeblock::MarkOverPage(h2dock::Types());
    if ((h2menus::HoldsPad() || h2dock::Types()) && views::device.DrawOver) // (what a menu of ours, or the CHAT page, opened stands over it)
        views::device.DrawOver();
    if (h2menus::HoldsPad() && views::mouseStart.Draw)
        views::mouseStart.Draw();
    {
        prof::Scope pf("strip.chat", prof::kPart);
        chatline::Draw(device, uiskin::PadOwns()); // (the chat line in flight and docked; a modal over it stays on top)
    }
    prof::Scope pf("strip.modal", prof::kPart);
    uiskin::DrawModal(device);
}

// Last of the overlay
static void Top(void* device)
{
    uiskin::GiveHelpBack(); // (after the game's UI pass: its hover help was hidden for that pass alone)
    hud2::HelpBack();       // (the same in flight: the new flight HUD's tooltip)
    skinover::Draw(device, uiskin::On(), uiskin::PadOwns());
    if (skinload::Between())
        skinload::Draw();
}

// The pad's hand-off to a page: the NeuroNet's and the docked windows' (nnpage.cpp), or a dealer's with no window under it (h2_dock.h).
static bool PageOn() { return h2dock::Shown() || nnpage::On(); }
// (-1: the page draws its own prompts, so no lane for it: the ship dealer's, whose game window stands under it; the map's, before and after it too)
static int PagePrompts(views::PagePrompt* out, int max) { return h2dock::Shown() || (!nnpage::On() && h2dock::HasMap()) ? -1 : nnpage::Prompts(out, max); }
static unsigned PagePad(unsigned pressed, unsigned held, float dt)
{
    if (h2dock::Shown())
        return h2dock::PagePad(pressed, held);
    return nnpage::Pad(pressed, held, dt);
}

// One click box: the strip and the map's chips hold it while a NeuroNet window stands, HUD 2's keyboard form otherwise.
static void Hotspot(int slot)
{
    if (!skinchip::OnClick(slot))
        hud2::OnHotspot(slot);
}

// HUD 2 selected (the door's Enter, core\ui\hud_door.h): its places in core's frame and the idle cursor's feed (a load's frames come through the door: LoadDraw).
// The door enters
// on the first frame hud_style is not 0 and leaves on the first frame it is: in between nothing of this runs on the classic HUD.
static int g_leaveFrames = 0;
static bool DrawsQuestion() { return h2ask::Pad(false, false, false) != views::kQuestionNone; }
static void Enter()
{
    using modslots::kHud;
#define G(fn) modslots::Guard<kHud, fn>::Call
    // (no dialog's verbs for the pad's lane: a question carries its answers' buttons itself, h2_ask.h)
    views::SkinView v = {};
    v.On = G(uiskin::On);
    views::skin = v;
    views::hud = {G(hud2::TargetCardAnchor), G(hud2::BottomPanelsTop), G(uistrip::StripRight), G(uistrip::StripBottom), G(hud2::Active), G(hud2::RingRadius),
                  G(hud2::CycleListFilter), G(hud2::LockNotice), G(hud2::NoteAction), G(Hotspot), G(uistrip::Active), G(StripDrawn), G(DrawOver), G(Flight),
                  G(Skin), G(UnderBegin), G(UnderEnd), G(Overlay), G(Strip), G(Top), G(nnstrip::Rect),
                  G(navskin::Chips), G(navskin::ChipPress), G(navskin::ChipStep), G(navskin::ChipFocus), G(navskin::ListOpen),
                  G(PageOn), G(PagePrompts), G(PagePad), G(h2ask::Pad), G(hud2::WorldDone),
                  G(h2binds::Open), G(h2binds::IsOpen), G(h2binds::Close), G(h2menus::HoldsPad)};
    // HUD 2 decides when the flight HUD rests, so when the idle cursor may hide (the extras' Cursor); guarded and counted as the views are
    extras::SetCursorFeed({G(hud2::CursorIdleEligible), G(hud2::NoteCursorHidden), G(nnstrip::Wanted)});
    // (the old picker / goal panel stand down; LB held is the modifier while the new flight HUD carries its hints: unit 11)
    lbmod::drawn = {G(h2game::LbPickerDrew), G(h2game::LbGoalsDrew), G(h2game::LbChordSet), G(h2game::LbGoalBoxes)};
    padboxes::hud = {G(h2letters::May), G(h2letters::Drew), G(h2letters::GroupsMay), G(h2game::GroupsDrew)}; // (the pad's keyboard and groups' editor: the older two stand down)
    tutorialscreen::hud2 = {G(h2where::PartAt), G(DrawsQuestion)}; // (the story's boxes: where its parts stand, and that it draws them)
#undef G
    g_leaveFrames = 0;
    basepage::Arrive();
}

// Its places withdrawn: every view answers as with the module off.
static void Withdraw()
{
    views::skin = {};
    views::hud = {};
    extras::SetCursorFeed({});
    lbmod::drawn = {};
    padboxes::hud = {};
    tutorialscreen::hud2 = {};
}

// The one give-back list: HUD 2 leaving (Leave), the module's stop (Shutdown) and a fault (Fault), so the three cannot drift apart. Phase 0 touches no heap (a
// fault's first step): the game's panels, the cursor, the click box. Phase 1 the rest, in the order the frame gave it back while HUD 2's
// entries still ran under the classic HUD: the pages and the strip, then windowtext's rows (while the windows' controls still stand: a base page's close
// comes after, basepage::Leave), the skin's art and glass, the cursor set, the flight HUD's own state. The draw kit is core's (coreframe Stop and
// OnDeviceLost).
static void GiveBack(int phase)
{
    if (phase == 0)
    {
        hudvis::GiveBack();
        hudvis::SetLeadCrossesOff(false), hudvis::SetMarksOff(false); // (the game's lead crosses and small boxes back)
        hostcalls::CursorHide(hostcalls::kCursorHideSkin, false);
        hostcalls::CursorHide(hostcalls::kCursorHideMiddle, false); // (HUD 2's middle: hud2.cpp MiddleNative; the crosses above)
        if (hostcalls::g.SetHudHotspots)
            hostcalls::g.SetHudHotspots(nullptr, 0);
        if (hostcalls::g.SetDoor) // (the game's windows are its own again: h2dock)
            hostcalls::g.SetDoor(nullptr);
        return;
    }
    h2binds::Close();          // the bindings screen, nothing kept: the door's own close finds no view any more, and it would stand again at the next Enter
    h2menus::Drop();           // the options screen closed, its changes kept: the game's window has its FLVIBED button again
    h2dock::GiveBack();
    h2dockcam::GiveBack();
    extras::SetCursorFeed({});
    modelslot::Release("hud2 gives back"); // the 3D models' holders back to the engine (the classic HUD draws none)
    npcicons::Shutdown();      // the outline worker joined, the ships' atlas freed, the kit's source cleared (built again at HUD 2's next ask)
    skinload::Ended();         // the load screen's word back
    skinlists::GiveBack();     // an open save list's box, rows and bar as the game made them
    skinmenu::Drop();          // a CONTINUE not yet at the game's load screen
    chatline::GiveBack();      // an open chat line's box back at the game's place
    nnstrip::Shutdown();
    nnpage::Shutdown();        // INFO's window back (the page runtime's park: pagerun::Shutdown)
    uistrip::Update(0, false); // windowtext's parked refusal back, the skin's items gone
    uistrip::Shutdown();
    winplates::SetMapOver(false);
    windowtext::Frame(false);  // every text's own font, box and name; game_text_size's table stays until the game reads it again
    windowtext::ModLetters(false, "", 0); // (a mod's words back in its own lettering)
    navnew::Shutdown();
    mapcells::Drop();          // the influence cells dropped, their work cancelled, never waited for (computed again at the map's next ask)
    archlook::Drop();          // the arch's looks dropped, a resolve running never waited for (asked again at the arch's next frame)
    h2nav::Drop();             // the navigation line, a route being laid never waited for
    uiskin::Shutdown();        // the windows' art and colours back, the skin off (winplates::g_on)
    skinover::Shutdown();      // the game's cursor back
    WearLook(false, {});       // the kit's own look: what draws with it over the classic HUD
    hud2::GiveBack();          // the game's panels and chat, the click box, a layout with no HUD 2 on the bus, the comm window, its own state
}

// The door's Leave, once a frame until true: the list on the first frame; a base page standing over its dealer closes its window on a later one, after
// windowtext gave the window's rows back (audit 95_). A window that never stops sliding gives it up after 4 s, the page forgotten.
static bool Leave()
{
    const bool first = g_leaveFrames++ == 0;
    if (first)
    {
        Withdraw();
        GiveBack(0);
        GiveBack(1);
    }
    if (!basepage::Leave(first) && g_leaveFrames < 240)
        return false;
    basepage::Shutdown();
    g_leaveFrames = 0;
    return true;
}

// A load frame while HUD 2 is selected (the door decides per frame of the load: the maintainer's decision 63): HUD 2's loading screen, or the game's own with
// HUD 2's word given back.
static void LoadDraw(bool hud2)
{
    if (hud2)
        skinload::Draw(), h2game::LoadStep();
    else
        skinload::Ended();
}

void Attach()
{
    using modslots::kHud;
    huddoor::Register({modslots::Guard<kHud, Enter>::Call, modslots::Guard<kHud, Leave>::Call, modslots::Guard<kHud, LoadDraw>::Call,
                       modslots::Guard<kHud, hud2::SizeSameAs>::Call, modslots::Guard<kHud, skinload::Before>::Call,
                       modslots::Guard<kHud, skinload::Over>::Call, modslots::Guard<kHud, h2game::LooksOffered>::Call});
    maker::Watch(true); // (before a mod makes its first window)
}

void Detach()
{
    huddoor::Register({});
    Withdraw();
}

// Render.cpp's D3D textures go with the logic: every owner frees its own, and the game's panels, windows and colours go back. (A base page's window stays
// where the page put it: a close pressed at the stop has no frame after it to settle in.)
void Shutdown()
{
    // First: the map cells' worker joined, its code goes with the logic (a fault's stop comes here too: modslots.h Shutdown); before
    // the list, so a fault in it cannot skip the join. GiveBack's mapcells::Drop then finds nothing left.
    mapcells::Shutdown();
    archlook::Shutdown(); // (the arch's looks worker joined: its code goes with the logic too)
    h2nav::Shutdown();    // (the navigation line's)
    h2pics::Shutdown();   // (after the join: that worker read its pictures)
    h2live::Shutdown();   // (the live ships' lamps likewise, with their textures)
    modelslot::Shutdown(); // the 3D models' holders back to the engine, its lights out of the engine's list (before the logic unloads)
    GiveBack(0);
    GiveBack(1);
    modwindows::GiveAlertsBack();
    basepage::Shutdown();
    hudvis::StopHooks(); // (code of this logic: pass-throughs from here on)
    equiplost::Stop(); // (likewise: the lost parts' lines)
    cargoscan::Stop(); // (likewise: the player's scan's goods)
    subtarget::Stop(); // (likewise: the target panel's part steppers)
    maker::Watch(false); // (likewise: who made a control)
    // S2's switches off, as a new logic starts them: the release build's reload keeps this logic's statics (found in game 28 Nov 2026: hats and
    // arrows still nulled after a release reload; a dev reload loads a fresh copy)
    hudvis::SetPartsOff(0), hudvis::SetChatHideTyping(false);
}

// A fault: the same list, phase by phase (modslots.h Fault); its views went at the fault (Detach).
void Fault(int phase)
{
    GiveBack(phase);
    if (phase == 1)
        basepage::Shutdown();
}

// The only caller of S2's switches (built, off by default): each on|off, then the state (leads: read only, HUD 2's middle owns it: hud2.cpp
// MiddleNative). They apply while HUD 2 hides the panels. HUD 2 leaving or a fault gives every one of them back.
static std::string HudOffVerb(std::istream& in)
{
    if (!TestSwitch())
        return "hudoff: the test switch is off";
    std::string what, v;
    in >> what >> v;
    const bool on = v == "on" || v == "1";
    if (!v.empty())
    {
        const u32 parts = hudvis::PartsOff();
        if (what == "hats")
            hudvis::SetPartsOff(on ? parts | partsoff::kHats : parts & ~static_cast<u32>(partsoff::kHats));
        else if (what == "arrows")
            hudvis::SetPartsOff(on ? parts | partsoff::kArrows : parts & ~static_cast<u32>(partsoff::kArrows));
        else if (what == "chat")
            hudvis::SetChatHideTyping(on);
        else
            return "hudoff [hats|arrows|chat on|off]";
    }
    std::ostringstream o;
    const u32 parts = hudvis::PartsOff();
    o << "hudoff hats=" << ((parts & partsoff::kHats) ? 1 : 0) << " arrows=" << ((parts & partsoff::kArrows) ? 1 : 0)
      << " leads=" << (hudvis::LeadCrossesOff() ? 1 : 0) << " marks=" << (hudvis::MarksOff() ? 1 : 0) << " chat=" << (hudvis::ChatHideTyping() ? 1 : 0) << " hud2_hides=" << hudvis::Hidden();
    return o.str();
}

bool Command(const std::string& op, std::istream& in, std::string& reply)
{
    // ---- HUD 2 (the HUD2 track): hud2 on|off|auto|state|sim <combat|travel|cruise|dock|lane|off>
    if (op == "hud2")
        reply = hud2::Command(in);
    // ---- Extended HUD 2 (the SKIN track): uiskin state | windows | restore | rescan
    else if (op == "uiskin")
        reply = uiskin::Command(in);
    else if (op == "hudoff") // S2's hide switches, TEST ONLY (hudvis.h SetPartsOff / SetChatHideTyping): hudoff [hats|arrows|chat on|off]
        reply = HudOffVerb(in);
    else if (op == "chatline") // the chat line's shell (audit 185_ U5): chatline - open, parked, the recipient's steps
        reply = chatline::Status();
    else if (op == "uistrip") // Extended HUD 2's docked overlay (the STRIP track): uistrip [state] | data | research ... | hover <i>
        reply = uistrip::Command(in);
    else if (op == "nnstrip") // the strip of words on the NeuroNet windows: nnstrip [state] | go <tab> | step <dir> | close | slide <seconds>
        reply = nnstrip::Command(in);
    else if (op == "nnpage") // the NeuroNet's full-screen pages: nnpage [state] | press <button>
        reply = nnpage::Command(in);
    else if (op == "page") // the page runtime (audit 70b F2a): page [state] | model | game | press <button>
        reply = pagerun::Command(in);
    else if (op == "modelprobe") // the model probe (audit R3b): modelprobe [state] | on [file] [x y] [size] [count] | off | set <k> <v>
        reply = modelprobe::Command(in);
    else if (op == "npcicons") // the NPC icons (GitHub 84 + 85): npcicons [state] - outlines, bakes, their cost
        reply = npcicons::Command(in);
    else if (op == "basepage") // the docked windows' pages: basepage [state] | press <button> | card | probe
        reply = basepage::Command(in);
    else if (op == "navskin") // the map's frame and words: navskin [state] | native on|off | press <id>
        reply = navskin::Command(in);
    else if (op == "navnew") // the new map, off until its checks pass: navnew [state] | on | off
        reply = navnew::Command(in);
    else
        return false;
    return true;
}

// (typing, a press is the text's: no page of HUD 2's hears it, whichever stands. A release always goes through: a key held as the field opened
// is let go for the page too. The chat line's Tab is the typed line's own. The save page's name is typed beside its list of saves: its window and
// a question over it hear every key and leave the text its own)
bool Key(int vk, bool down, bool textField)
{
    const bool typed = textField && down, menu = h2menus::Stands();
    if (chatline::Key(vk, down) || ((!typed || menu) && (h2ask::Key(vk, down) || h2binds::Key(vk, down))))
        return true;
    return menu ? h2menus::Key(vk, down) : !typed && (h2menus::Key(vk, down) || h2dock::Key(vk, down));
}

bool GameTextVerb(const std::string& what, int pct, std::string& reply)
{
    if (what == "window")
        reply = windowtext::Status();
    else if (what == "modwords") // gametext modwords: a mod's window's words in our face (windowtext.h ModLetters)
        reply = windowtext::ModLettersReport();
    else if (what == "frame") // gametext frame 0|1: NN_Inventory on the one frame (R8), until probe 18 clears it
    {
        windowtext::SetInventoryFrame(pct != 0);
        reply = windowtext::Status();
    }
    else if (what == "cardfail") // TEST ONLY, gametext cardfail 0|1: the cards' camera read fails, as on an exe whose signature is not found (audit 302_)
    {
        windowtext::SetCardReadFail(pct != 0);
        reply = pct != 0 ? "cardfail on: the cards' camera read fails" : "cardfail off";
    }
    else if (what == "texts")
        reply = windowtext::Texts();
    else if (what == "bar")
        reply = winplates::BarReport();
    else if (what == "fit")
        reply = winplates::FitReport() + windowtext::Overflows();
    else
        return false;
    return true;
}
} // namespace hud2entry
