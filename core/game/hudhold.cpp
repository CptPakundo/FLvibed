// hud_hidden's hold: hudhold.h.
#include "game/hudhold.h"

#include "flexe.h"
#include "game/aimlead.h"
#include "game/commwin.h"
#include "game/fl.h"
#include "game/hudhide.h"
#include "game/nnwin.h"
#include "ui/hud_rows.h"
#include "ui/options_page.h"
#include "ui/ui.h"

#include <sstream>

namespace hudhold
{
static hudhide::Found g_found;
static bool g_held = false;
static bool g_free = false;              // (for Status)
static ui::DrawHide g_chat, g_comm, g_target; // what this UI pass hides
static uintptr_t g_chatWas = 0, g_commWas = 0, g_targetWas = 0; // what the last one hid (for Status)

void Frame(bool free)
{
    g_free = free;
    const bool pauseKnown = exe::GamePaused.ok();
    const bool hold = hudhide::Hold({hudrows::hudHidden, free, nnwin::NoWindow(), exe::GameOptions.ok(), pauseKnown, pauseKnown && fl::GamePaused(),
                                     options_page::IsOpen()});
    g_held = hudhide::Apply(
        hudhide::Step(g_held, hold), g_found, [](int o) { return Mem<int>(exe::GameOptions, o * 4); },
        [](int o, int v) { Mem<int>(exe::GameOptions, o * 4) = v; });
}

bool Held() { return g_held; }

static void ShowAll()
{
    ui::HideDraw("MsgWin", false, g_chat);
    ui::HideDraw("LowEndCommButton", false, g_comm);
    ui::HideDraw("TargetCloseButton", false, g_target);
}

// The game works out where the guns aim in its HUD's own draw (0x4F2220, called at 0x4EC5EE), which option 10 at 0 leaves out: the aim
// stood where it was when the HUD went, whatever the cursor did. So while the HUD is held it is worked out here, the ships and the camera
// standing as they did in that draw (docs\game\hud.md "When the list is filled"). 0x4F2220 is not called itself: it walks the lead list
// and the camera's pick, which only that draw fills, with the marks it draws (aimlead.h CursorPoint)
static void Aim()
{
    float at[3];
    const uintptr_t hud = exe::TargetableObjects.ok() ? Mem<uintptr_t>(exe::TargetableObjects) : 0;
    if (!hud || !fl::PlayerIObj() || !aimlead::CursorPoint(at))
        return;
    __try
    {
        memcpy(reinterpret_cast<void*>(hud + exe::kHudAimPoint), at, sizeof at);
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
    }
}

void BeforeUi()
{
    ShowAll(); // (an overlay that did not run)
    // the comm window (HUD_Receiver: the speaker's head or its icon, the outline, the caption) is the root over its icon's button
    ui::HideDraw("MsgWin", hudhide::HidesChat(g_held, g_held && ui::ChatInputShown()), g_chat);
    ui::HideDraw("LowEndCommButton", hudhide::HidesComm(g_held, commwin::HeldBy(commwin::Who::Subtitles)), g_comm);
    ui::HideDraw("TargetCloseButton", hudhide::HidesTarget(g_held), g_target); // (HUD_Target, by a button it always has)
    g_chatWas = g_chat.ctl, g_commWas = g_comm.ctl, g_targetWas = g_target.ctl;
    if (g_held)
        Aim();
}

void AfterUi() { ShowAll(); }

void GiveBack() { Frame(false), ShowAll(); }

std::string Status()
{
    const u32 recv = commwin::Receiver();
    std::ostringstream o;
    o << "hudhidden setting=" << hudrows::hudHidden << " held=" << g_held << " free=" << g_free << " nowindow=" << nnwin::NoWindow() << std::hex
      << " chathid=" << g_chatWas << " commhid=" << g_commWas << " targethid=" << g_targetWas << " receiver=" << recv << std::dec << " comm=" << commwin::IsOpen(recv)
      << " head=" << commwin::HeadStands(recv) << " subtitles=" << commwin::HeldBy(commwin::Who::Subtitles);
    for (const int opt : hudhide::kOptions)
        o << " opt" << opt << "=" << fl::GameOption(opt);
    return o.str();
}
} // namespace hudhold
