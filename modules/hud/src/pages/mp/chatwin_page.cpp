// FLvibed - the CHAT page's description (audit 185_ U5): it stands over the game's ChatControl (the CHAT tab's window, multiplayer only),
// which stays where it stands under the page's ground (Park::Hosted); its model is core's (core\game\screens\mpchat_screen.cpp
// ReadWindow: the log, the rows, the recipient). Its input is its own (page.h PageInput): the D-pad walks the rows, A is the focused
// row's select (the window's own, SelectRecipient), the right stick and the wheel scroll the log; a click on a row is its select.
#include "chatwin_page.h"

#include "../pagelist.h"
#include "../pagerun.h"
#include "game/screens/mpchat_screen.h"
#include "ui/glyphs.h"

#include <new>

namespace chatwinpage
{
using mpchat::WindowModel;

static void Init(void* m) { new (m) WindowModel(); }
static void Done(void* m) { static_cast<WindowModel*>(m)->~WindowModel(); }
// The log and the rows four times a second (the store's lines, the window's lists: no event tells their change), at once on the open.
static bool Read(void* model, u32 root)
{
    WindowModel& m = *static_cast<WindowModel*>(model);
    const unsigned long long now = flclock::WallMs64();
    if (m.root == root && m.readDue && now < m.readDue)
        return false;
    const bool first = m.root != root;
    mpchat::ReadWindow(m, root);
    m.readDue = (now + 250) | 1;
    if (first) // the focus starts on the recipient's row
        for (size_t i = 0; i < m.rows.size(); ++i)
            if (m.rows[i].id == m.recipient)
                m.list.sel = static_cast<int>(i), m.list.Fit();
    return true;
}
static uint64_t Stamp() { return flclock::WallMs64() / 250; }
static void Visit(const void* model, page::FieldVisitor& v)
{
    const WindowModel& m = *static_cast<const WindowModel*>(model);
    v.Field("read", m.read);
    v.Field("rows", static_cast<double>(m.rows.size()));
    v.Field("players", m.players);
    v.Field("sel", m.list.sel);
    v.Field("recipient", m.recipient);
    v.Field("logLines", m.log.count);
    v.Text("recipientName", m.recipientName.c_str());
}

static void Select(WindowModel& m, int row)
{
    const char* why = "";
    if (mpchat::SelectRecipient(m, row, &why))
        m.readDue = 0; // (read again next frame: the recipient changed)
}

static int Prompts(const void* model, views::PagePrompt* out, int max)
{
    using namespace glyphs;
    const WindowModel& m = *static_cast<const WindowModel*>(model);
    int n = 0;
    auto add = [&](int id, const wchar_t* word, int id2 = -1)
    {
        if (n < max)
            out[n++] = {id, id2, word, false};
    };
    if (m.rows.size() > 1)
        add(DU, L"RECIPIENT", DD);
    const int s = m.list.sel;
    if (s >= 0 && s < static_cast<int>(m.rows.size()) && m.rows[s].selectable && m.rows[s].id != m.recipient)
        add(A, L"SEND TO");
    return n;
}

static int g_rsWas = 0;
static unsigned Pad(void* model, unsigned pressed, unsigned held, float)
{
    WindowModel& m = *static_cast<WindowModel*>(model);
    if (pressed & XINPUT_GAMEPAD_DPAD_UP)
        m.list.Step(-1);
    if (pressed & XINPUT_GAMEPAD_DPAD_DOWN)
        m.list.Step(1);
    if (pressed & XINPUT_GAMEPAD_A)
        Select(m, m.list.sel);
    // the right stick scrolls the log a line a push (up: back in time)
    const int rs = (held & views::kPagePadRsUp) ? 1 : (held & views::kPagePadRsDown) ? -1 : 0;
    if (rs && rs != g_rsWas)
        m.logFirst = std::max(0, m.logFirst + rs); // (the view clamps it to the log)
    g_rsWas = rs;
    return XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN | XINPUT_GAMEPAD_A;
}

static void Wheel(void* model, int notches)
{
    WindowModel& m = *static_cast<WindowModel*>(model);
    if (notches)
        m.logFirst = std::max(0, m.logFirst + notches); // (up: back in time; the view clamps it to the log)
}

static void Hit(void* model, int action, int arg, bool)
{
    WindowModel& m = *static_cast<WindowModel*>(model);
    if (action == mpchat::kHitRow)
        m.list.sel = arg, m.list.Fit(), Select(m, arg);
}

static const page::PageInput kInput = {Prompts, Pad, Wheel, Hit, nullptr};

const page::PageDesc kChat = {
    {kId, "mp", page::Kind::Page, {mpchat::kWindowClass, mpchat::kWindowName, nullptr, nullptr}, page::Park::Hosted, page::Pause::None, nullptr, 0,
     nullptr, 0, mpchat::kWindowActions, mpchat::kWindowActionCount, nullptr, nullptr, 0, &kInput},
    {sizeof(WindowModel), Init, Read, Stamp, Visit, nullptr, 0, Done},
    View,
};
PAGE_REGISTER(kChat);
} // namespace chatwinpage
