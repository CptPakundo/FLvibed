// The game's question boxes drawn by HUD 2: h2_ask.h. The reads are the game's boxes' (dialog_screen.cpp Read, missionbox_screen.cpp
// ReadDrop), every answer a press of the box's own button, so its handler does what it always did. One answerer: Give. The controller
// (modules\controller\src\impl\padmenus.cpp) reads A and B on the boxes it knows and hands them in (Pad); the rest - the focus, a click,
// the keys, and the pad on the error, the wait and a question of FLvibed's own (h2_ask.h Own) - is read here.
#include "h2_ask.h"

#include "dimouse.h"
#include "flexe.h"
#include "game/gamekeys.h"
#include "game/coreframe.h"
#include "game/fl.h"
#include "game/gamemode.h"
#include "game/hostcalls.h"
#include "game/screens/dialog_screen.h"
#include "game/screens/missionbox_screen.h"
#include "game/screens/modwindows.h"
#include "game/screens/mpchars_screen.h"
#include "game/screens/offer_screen.h"
#include "game/screens/screen_rules.h"
#include "game/screens/tutorial_screen.h"
#include "game/screens/unbroken.h"
#include "game/session.h"
#include "h2_askfill.h"
#include "h2_game.h"
#include "h2_savetext.h"
#include "hud2.h"
#include "hud2_click.h"
#include "hud2_impl.h"
#include "log.h"
#include "pages/page.h"
#include "pages/page_view.h"
#include "pages/pageinput.h"
#include "pages/pagelist.h"
#include "pages/sight.h"
#include "skinchip.h"
#include "ui/glyphs.h"
#include "ui/hud_door.h"
#include "ui/uikit.h"
#include "str.h"
#include "ui/views.h"
#include "ui/winplates.h"
#include "uiskin.h"

#include <windows.h>

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace h2ask
{
namespace
{
using namespace winplates;
using screens::kDeafMs;
// Asked for so long and never drawn: the game's box again. (A place's first frame of HUD 2 is made by its worker, a few tenths of a second: the
// game's box is not shown for that moment)
constexpr float kMissS = 1.5f;
struct State
{
    u32 root = 0; // the box that stands
    ULONGLONG since = 0, mouseSince = 0;
    int frames = 0;
    bool drew = false, hot = false;
    bool fresh = false;       // ... drawn since the last Update: a pass that stopped leaves no box standing as drawn (Missed)
    int lit = -1, hover = -1; // the answer in focus, the one the mouse is on
    float plate[4] = {};
    h2game::Box at[h2askfill::kAnswersMost] = {};
    h2askfill::Question q; // as drawn last
    std::wstring asked;    // ... what it asks (h2askfill::Asked)
    int box = -1, own = 0; // (its row; which of the windows drawn it is)
    u32 refused = 0;      // a box HUD 2 could not draw: the game's own until it closes
    bool mouseFree = false; // the mouse's button was let go since the box stands: one held as it came is no press of it
    std::vector<int> stale; // ... the keys that answer, down as it came: likewise
    std::vector<int> held; // the keys whose press was taken: their releases too
    // a tutorial's words as last asked (tutorialscreen::Said::seq), and what they have said and may say since the box stands (h2askfill::Question)
    u32 told = 0;
    std::vector<std::vector<tutorial::Line>> tells;
    std::vector<h2::WinPara> words;
    std::vector<h2::WinWords> alike;
    u32 mouse = 0;         // the mouse's buttons and place last frame
    float mx = -1, my = -1;
    void* pad = nullptr;   // this box's own reader of the pad (core\ui\views.h DeviceView)
    bool dir[4] = {};
    pageinput::RepeatState walk; // ... the number's (Own::many)
    // words the screen has no room for: their line at the top, their bar as last drawn (how many lines it can put there; 0: none), held by the
    // mouse; the right stick's repeat; the real wheel kept from the flight
    int first = 0, bands = 0;
    h2game::Box track = {}, turns = {}; // (and the plate that turns them)
    bool drag = false, wheel = false, stick[2] = {};
    pageinput::RepeatState read;
} g;
struct OwnState // ours (h2_ask.h Own), under a root of its own that is no window's address: another number for each one asked
{
    Own q;
    u32 root = 0; // 0 none
    ULONGLONG since = 0;
} g_own;
std::vector<std::string> g_unread; // told and never drawn (Missed): Ask takes them no more, so HUD 2 does not try again and again
float OwnLeft() { return g_own.q.seconds - static_cast<float>(flclock::WallMs64() - g_own.since) / 1000; }
// The box that stands and is not drawn, whatever the reason (no pass asked for it, or one could not draw it): since when. Update's, so it
// runs where no pass does
struct Undrawn
{
    u32 root = 0;
    float s = 0;
} g_undrawn;
enum TestMode : int // TEST ONLY `uiskin ask nodraw|undrawn|draw`
{
    kTestNone = 0,
    kTestNoDraw, // HUD 2 says it can draw no box
    kTestUndrawn // ... or that it can, and then draws none
};
int g_test = kTestNone;
constexpr u32 kOwnRoots = 0xFFFF; // (no memory of a process is under 64 KB)
bool IsOwn(u32 root) { return root && root == g_own.root; }
bool Up(u32 root) { return IsOwn(root) || (root > kOwnRoots && Shown(root)); }
bool HeldOut(u32 root) { return IsOwn(root) || (root > kOwnRoots && sight::Out(root)); }

bool Flying()
{
    const gamemode::Mode m = gamemode::Detect(nullptr, nullptr);
    return m == gamemode::Mode::Space || m == gamemode::Mode::SpaceUi;
}
// HUD 2 can draw a box now: in a flight that runs on, the flight HUD's own frame; anywhere else - under a page of the Neural Net's in flight
// too, whose frame carries the box (hud2.cpp DockFrame) while the flight HUD stands aside - its pass over the screen
bool Draws()
{
    if (g_test == kTestNoDraw)
        return false;
    if (Flying() && !hud2::ModalUp() && !hud2::DockStands())
        return hud2::WindowsStand();
    return uiskin::On() && huddoor::FlightHud() && !h2game::StoodDown() && h2game::Stands(h2game::kPartWindows, "window0");
}
bool Ours(u32 root)
{
    u32 vt = 0;
    if (!root || !R32(root, vt))
        return false;
    return !exe::VtMissionMessage.is(vt) || missionboxscreen::IsDropForm(root) || missionboxscreen::IsBox(root);
}
bool IsBox(int fam) { return fam == kFamPopup || dialogscreen::IsDialog(fam); }
bool Takes(u32 root) { return root != g.refused && Ours(root) && Draws(); }

u32 Standing()
{
    // (the registry's, by the shown bit: ui::VisibleRoots asks for the drawn one too, which a window out of sight is without in the pass; the last
    // opened first: a question over another is the one to answer)
    for (size_t i = g_wins.size(); i-- > 0;)
        if (const Win& w = g_wins[i]; IsBox(w.fam) && Valid(w.root, w.vt) && Shown(w.root) && sight::Out(w.root) && Ours(w.root))
            return w.root;
    return g_own.root;
}
bool IsDown(int vk) { return vk > 0 && (GetAsyncKeyState(vk) & 0x8000) != 0; }
// A question begins: not drawn yet, its focus where its row says, and nothing held as it came - a key, the pad's button, the mouse's - is a press of it
void Begin(u32 root)
{
    g.root = root, g.since = flclock::WallMs64(), g.frames = 0, g.lit = g.hover = -1, g.drew = false, g.first = g.bands = 0, g.drag = false;
    g.asked.clear(), g.told = 0, g.tells.clear();
    g.mouseFree = false, g.stale = g.held;
    for (const int vk : {VK_RETURN, VK_ESCAPE, gamekeys::Vk(fl::USER_ENTER, VK_RETURN), gamekeys::Vk(fl::USER_CANCEL, VK_ESCAPE)})
        if (IsDown(vk))
            g.stale.push_back(vk);
}
// `root` is the box that stands now (0 none): another one than before begins, and so does the same one closed and opened again (another
// question in the same one: Frame)
bool Follow(u32 root)
{
    if (root != g.root)
        Begin(root);
    if (g.refused && !std::any_of(g_wins.begin(), g_wins.end(), [](const Win& w) { return w.root == g.refused && Shown(w.root); }))
        g.refused = 0;
    return root != 0;
}
// Ours answered: gone first, then what the answer does (it may ask the next)
void AnswerOwn(int i)
{
    const std::function<void()> does = g_own.q.answers[static_cast<size_t>(i)].does;
    g_own.root = 0, g_own.q = Own();
    (void)Follow(0);
    if (does)
        does();
}
// The game's box is the game's again until it closes: seen (its claim, below, asks Takes), and answered by its own ways in
void Refuse(u32 root, const char* why)
{
    Log("hud2: the game's question box left to the game (%s)", why);
    g.refused = root, g.drew = false;
}
// A box that HUD 2 asked for or stands for and does not draw in kMissS: ours answered as Esc would, the game's refused
void Missed(u32 stands, float dt)
{
    const bool drawn = stands == g.root && g.drew && g.fresh;
    g.fresh = false;
    if (stands != g_undrawn.root || drawn)
        g_undrawn = {stands, 0};
    else if (stands)
        g_undrawn.s += std::min(dt, 0.1f); // (one long frame, a load's, is no second and a half of frames)
    if (g_undrawn.s <= kMissS)
        return;
    g_undrawn = {};
    if (!IsOwn(stands))
        return Refuse(stands, "HUD 2 did not draw it");
    const bool esc = h2askfill::EscAnswersUndrawn(static_cast<int>(g_own.q.answers.size()));
    Log("hud2: our question \"%s\" not drawn: %s", g_own.q.id.c_str(), esc ? "answered as Esc would" : "not read, not asked again until the next start");
    if (esc)
        return AnswerOwn(g_own.q.esc);
    g_unread.push_back(g_own.q.id);
    Withdraw(std::string(g_own.q.id));
}

// The box's words, its time and its answers, dressed by its row
bool Read(u32 root, h2askfill::Question& q, int& box)
{
    std::wstring name;
    if (IsOwn(root))
    {
        box = h2askfill::kOwn, q = h2askfill::Question();
        q.title = g_own.q.title, q.risk = g_own.q.risk, q.lit = g_own.q.first, q.esc = g_own.q.esc;
        if (!g_own.q.line.empty())
            q.paras = {g_own.q.line};
        if (g_own.q.seconds > 0)
            q.left = std::max(0.0f, OwnLeft()), q.whole = g_own.q.seconds;
        if (g_own.q.many)
            q.many = *g_own.q.many, q.most = g_own.q.most, q.manyWord = g_own.q.manyWord, q.ofWord = g_own.q.ofWord;
        for (const Choice& c : g_own.q.answers)
        {
            h2askfill::Answer o;
            o.id = "own" + std::to_string(q.answers.size()), o.word = c.word;
            q.answers.push_back(o);
        }
        return true;
    }
    if (missionboxscreen::IsDropForm(root))
    {
        missionbox::Drop d;
        if (!missionboxscreen::ReadDrop(root, d))
            return false;
        box = h2askfill::kDemand, q.title = d.title, q.paras = {d.text};
        if (d.elapsed >= 0)
            q.left = std::max(0.0f, missionbox::kDropSeconds - d.elapsed), q.whole = missionbox::kDropSeconds;
        q.answers.resize(2);
        q.answers[0].id = missionbox::Name(missionbox::DropCargo), q.answers[0].word = d.acceptText;
        q.answers[1].id = missionbox::Name(missionbox::DropCancel), q.answers[1].word = d.cancelText;
    }
    else
    {
        dialogscreen::Box b;
        if (!dialogscreen::Read(b, root) || b.answers.size() > h2askfill::kAnswersMost - (b.edit ? 1u : 0u)) // (a field's: AddTypes)
            return false;
        q.title = b.title, q.paras = b.paras, q.typed = b.edit ? b.typed : -1;
        for (const dialogscreen::Answer& a : b.answers)
        {
            h2askfill::Answer o;
            o.id = a.button, o.word = a.word.empty() ? L"BACK" : a.word; // (the prompt's X: back to the menu it came from)
            o.word = str::Upper(o.word);
            q.answers.push_back(o);
        }
        box = h2askfill::BoxOf(kFamilies[b.fam].label, b.paras.empty() ? std::wstring() : b.paras[0], b.edit, session::MainMenuVisible(), &name);
        if (box < 0)
            return false;
        if (box == h2askfill::kMission || box == h2askfill::kOffer)
            q.paras = screens::Unbroken(q.paras);
        if (box == h2askfill::kOffer)
        {
            const offerscreen::Giver who = offerscreen::Who();
            if (!who.name.empty())
                q.who.push_back({who.name, h2::kToneWord});
            if (!who.faction.empty())
                q.who.push_back({who.faction, who.attitude > 0 ? h2::kToneGood : who.attitude == -1 ? h2::kToneBad : h2::kToneQuiet});
            if (q.answers.size() > 1) // (a decision's: what it is worth stands by the answers)
                h2askfill::TermsApart(q);
        }
    }
    h2askfill::Dress(q, box, name);
    if (q.live) // (the controller's on the game's own box: the same rule)
    {
        std::vector<const char*> buttons;
        for (const h2askfill::Answer& o : q.answers)
            buttons.push_back(o.id.c_str());
        const h2askfill::PadHands h = h2askfill::PadHandsOf(box, buttons);
        for (int i = 0; i < static_cast<int>(q.answers.size()); ++i)
            q.answers[static_cast<size_t>(i)].pad = i == h.a ? glyphs::Menu(glyphs::A) : i == h.b ? glyphs::Menu(glyphs::B) : i == h.x ? glyphs::X : -1;
    }
    if (u32 over = 0, vt = 0; box == h2askfill::kDelete && R32(root + 4, over) && over && R32(over, vt) && exe::VtMpCharSelect.is(vt)) // (the same question over a server's characters)
    {
        q.title = L"DELETE CHARACTER?";
        mpchars::List l; // (the window's own selection: the one its answer deletes; names may be alike, so also what tells them apart)
        if (mpchars::Read(l, over))
            for (const mpchars::Character& c : l.all)
                if (c.id == l.pick && c.name == name)
                    q.paras.push_back(savetext::Join(L"RANK " + std::to_wstring(c.rank), c.ship));
    }
    return true;
}
h2askfill::Marks MarksOf(bool pad)
{
    h2askfill::Marks k;
    k.pad = pad, k.a = glyphs::Menu(glyphs::A), k.b = glyphs::Menu(glyphs::B), k.x = glyphs::X;
    k.enter = gamekeys::Word(fl::USER_ENTER, VK_RETURN), k.esc = gamekeys::Word(fl::USER_CANCEL, VK_ESCAPE);
    return k;
}
int Count() { return static_cast<int>(g.q.answers.size()); }
// Ours stands drawn and asks how many
bool AsksMany() { return IsOwn(g.root) && g.drew && g_own.q.many && g_own.q.most > 1; }
void StepOwn(int by) { *g_own.q.many = h2askfill::StepMany(*g_own.q.many, g_own.q.most, by); }
// Its words are longer than the screen has room for (they have a bar then): turned by `lines` from the one the last frame drew at their top, so
// a turn past their end takes no turns back
bool Reads() { return g.root && g.drew && g.bands > 1; }
// ... a page of them: as many as stand, less one to read on from
int PageLines()
{
    h2game::Box b;
    return h2game::WindowBox(h2::kPartText, h2::kTextShown, -1, b, g.own) ? std::max(1, h2::WinHitOf(b.subject).index - 1) : 1;
}
void ReadOn(int lines)
{
    if (h2game::Box b; lines && Reads() && h2game::WindowBox(h2::kPartText, 0, -1, b, g.own))
        g.first = std::clamp(h2::WinHitOf(b.subject).index + lines, 0, g.bands - 1);
}
// The answer `i` given, the one rule of every way in (a click in the flight, one over a page or a menu, a key, the pad): its box is drawn and
// has stood kDeafMs, so a press that was on its way as it came answers nothing; and it still asks what was drawn, so none answers another unread
bool Give(int i)
{
    if (i < 0 || i >= Count() || !g.root || !g.drew || !Up(g.root) || flclock::WallMs64() - g.since < kDeafMs)
        return false;
    h2askfill::Question now;
    if (int box = -1; !Read(g.root, now, box) || h2askfill::Asked(now) != g.asked)
        return false;
    if (IsOwn(g.root))
    {
        Log("hud2: our question \"%s\" answered: %s", g_own.q.id.c_str(), uikit::Narrow(g_own.q.answers[static_cast<size_t>(i)].word).c_str());
        return AnswerOwn(i), true;
    }
    if (g.q.answers[static_cast<size_t>(i)].id == h2askfill::kTypes) // (closed again, the focus stands on the box's first answer)
        return views::device.OpenKeyboard && (views::device.OpenKeyboard(), g.lit = i + 1, true);
    const bool ok = dialogscreen::Press(g.root,g.q.answers[static_cast<size_t>(i)].id.c_str());
    Log("hud2: the question's answer %s %s", g.q.answers[static_cast<size_t>(i)].id.c_str(), ok ? "given" : "not given: its button is not shown");
    return ok;
}
// The pad's A and B on it are read here, not handed in by the controller, which does not know it (an own question over a menu it knows)
bool ReadHere(int box) { return box == h2askfill::kError || box == h2askfill::kWait || box == h2askfill::kOwn; }
} // namespace

bool Typing() { return g.root && g.q.typed >= 0 && views::device.OskOpen && views::device.OskOpen(); }
bool Due() { return Standing() != 0; }
bool Left()
{
    return std::any_of(g_wins.begin(), g_wins.end(), [](const Win& w) {
        return IsBox(w.fam) && Valid(w.root, w.vt) && Shown(w.root) && !Takes(w.root); // (Pad's rule)
    });
}
bool Demand() // (by the shown bit, as Standing: out of sight while HUD 2 draws it)
{
    return std::any_of(g_wins.begin(), g_wins.end(), [](const Win& w) {
        return w.fam == kFamPopup && Valid(w.root, w.vt) && Shown(w.root) && missionboxscreen::IsDropForm(w.root);
    });
}

bool Ask(Own q)
{
    static u32 last = 0;
    static std::vector<std::string> said; // (an asker may try each frame: once for each reason, until one is asked)
    const int n = static_cast<int>(q.answers.size());
    const char* const why = g_own.root ? "another stands"
                            : n < 1 || n > h2askfill::kAnswersMost || q.title.empty() ? "it has no title or no answers"
                            : std::find(g_unread.begin(), g_unread.end(), q.id) != g_unread.end() ? "HUD 2 did not draw it before"
                            : !Draws() ? "HUD 2 cannot draw one now" : nullptr;
    if (why)
    {
        if (const std::string now = q.id + ": " + why; std::find(said.begin(), said.end(), now) == said.end())
            Log("hud2: our question \"%s\" not asked (%s)", q.id.c_str(), why), said.push_back(now);
        return false;
    }
    said.clear();
    q.first = q.first < 0 ? n - 1 : std::min(q.first, n - 1), q.esc = q.esc < 0 ? n - 1 : std::min(q.esc, n - 1);
    g_own.q = std::move(q), g_own.root = last = last % kOwnRoots + 1, g_own.since = flclock::WallMs64();
    return true;
}
void Turn(int down)
{
    if (down && AsksMany())
        StepOwn(-down);
    else
        ReadOn(down);
}
void Withdraw(const std::string& id)
{
    if (!g_own.root || g_own.q.id != id)
        return;
    const bool up = IsOwn(g.root);
    g_own.root = 0, g_own.q = Own();
    if (up)
        (void)Follow(0);
}
bool OwnStands(const std::string& id) { return g_own.root && IsOwn(Standing()) && (id.empty() || id == g_own.q.id); }

void Frame(h2::Model& m, bool pad)
{
    const auto mine = [](const h2::Window& w) { return w.id == h2askfill::kId; };
    m.windows.erase(std::remove_if(m.windows.begin(), m.windows.end(), mine), m.windows.end());
    const u32 root = Standing();
    if (!Follow(root))
        return;
    h2askfill::Question q;
    int box = -1;
    if (!Read(root, q, box))
        return Refuse(root, "its words cannot be read");
    if (std::wstring asked = h2askfill::Asked(q); asked != g.asked) // (another question in the box that stands, as the information the bar sold)
    {
        if (g.frames)
            Begin(root);
        g.asked = std::move(asked);
    }
    if (box == h2askfill::kMission && !q.paras.empty()) // (the story's: the keys and buttons, the HUD's places as they are now)
        if (const tutorialscreen::Said* const said = tutorialscreen::Now(pad))
        {
            constexpr size_t kTellsMost = 6;
            if (said->seq != g.told)
            {
                g.told = said->seq, g.words = h2askfill::WordsOf(said->lines), g.alike.clear();
                for (const std::vector<tutorial::Line>* other : {&said->lines, &said->other})
                    if (!other->empty() && g.tells.size() < kTellsMost && std::find(g.tells.begin(), g.tells.end(), *other) == g.tells.end())
                        g.tells.push_back(*other);
                for (const std::vector<tutorial::Line>& other : g.tells)
                    if (other != said->lines)
                        g.alike.push_back({h2askfill::WordsOf(other)});
            }
            q.words = g.words, q.alike = g.alike;
        }
    if (pad && q.typed >= 0 && views::device.OpenKeyboard)
        h2askfill::AddTypes(q);
    // (one answer more or less with the device in hand, TYPE: the focus starts anew)
    if (g.lit < 0 || box != g.box || q.answers.size() != g.q.answers.size())
        g.lit = q.lit;
    g.box = box, ++g.frames, q.lit = g.lit, q.first = g.first;
    h2askfill::Keys(q, MarksOf(pad));
    g.q = q;
    if (!pad && g.hover >= 0 && g.hover < Count()) // (lit under the mouse: the focus follows it but over a flight, where Enter never gives what a mouse that steers ran over)
        q.lit = g.hover;
    if (Typing()) // (the buttons are the keyboard's, which says so itself)
    {
        q.lit = -1;
        for (h2askfill::Answer& a : q.answers)
            a.key.glyph.SetNone(), a.key.key.SetNone();
    }
    m.input.device.Set(pad ? h2::kDevicePad : h2::kDeviceKeys), m.input.family.Set(static_cast<int>(glyphs::Current())); // (a menu's frame has read no ship: no device either)
    if (Reads() && !Typing()) // (words past their room: what turns them)
        pad ? q.read.glyph.Set(glyphs::RS) : q.read.key.Set(gamekeys::Word(-1, VK_NEXT));
    g.own = static_cast<int>(m.windows.size());
    m.windows.push_back(h2askfill::Describe(q, g.own));
    if (views::device.SetPrompts && !Typing()) // (its answers carry their buttons: no lane says them a second time)
        views::device.SetPrompts("ask", nullptr, 0, false, 20);
}

void Drawn(bool hot)
{
    if (!g.root || !HeldOut(g.root) || g.refused == g.root)
        return void(g.drew = false);
    if (!g.drew && !h2game::OnScreen()) // (its first frame is still in the making: the boxes below would be the last one's)
        return;
    h2game::Box plate;
    g.hot = hot, g.drew = h2game::WindowBox(h2::kPartGround, 0, -1, plate, g.own); // (its plate; the whole screen where nothing runs on under it)
    for (int i = 0; i < Count(); ++i)
        g.drew = h2game::WindowBox(h2::kPartAct, 0, i, g.at[i], g.own) && g.drew;
    if (g_test == kTestUndrawn)
        g.drew = false;
    g.fresh = g.drew;
    if (!g.drew) // (how long: Missed)
        return;
    g.plate[0] = plate.x0, g.plate[1] = plate.y0, g.plate[2] = plate.x1, g.plate[3] = plate.y1;
    for (int i = 0; hot && i < Count(); ++i)
        hud2::HostHotRect(hud2::kHotAsk + i, g.at[i].x0, g.at[i].y0, g.at[i].x1, g.at[i].y1);
    g.bands = 0; // (its words' bar: one band a line it can put at their top)
    for (h2game::Box b; h2game::WindowBox(h2::kPartTrack, 0, g.bands, b, g.own); ++g.bands)
        g.bands ? void(g.track.y1 = b.y1) : void(g.track = b);
    if (!h2game::WindowBox(h2::kPartAct, 0, Count(), g.turns, g.own))
        g.turns = {};
    if (hot && g.bands) // (a press on either fires no gun)
        hud2::HostHotRect(hud2::kHotWindow + hud2::kHotWindowCount - 1, g.track.x0, g.track.y0, g.track.x1, g.track.y1),
            hud2::HostHotRect(hud2::kHotWindow + hud2::kHotWindowCount - 2, g.turns.x0, g.turns.y0, g.turns.x1, g.turns.y1);
}

void Update(float dt, bool pad)
{
    const u32 buttons = (fl::MouseButtons() & 1u) | (dimouse::ButtonDown(0) ? 1u : 0u), went = buttons & ~g.mouse;
    const float x = static_cast<float>(fl::MouseX()), y = static_cast<float>(fl::MouseY());
    const bool moved = x != g.mx || y != g.my;
    g.mouse = buttons, g.mx = x, g.my = y;
    const u32 stands = Standing();
    if (stands != g.root || g.refused)
        (void)Follow(stands == g.root ? stands : 0); // (a new one is Frame's to take up)
    Missed(stands, dt);
    if (g_own.root && g_own.q.seconds > 0 && OwnLeft() <= 0)
    {
        Log("hud2: our question \"%s\" had no answer in %.0f s", g_own.q.id.c_str(), g_own.q.seconds);
        return AnswerOwn(g_own.q.esc);
    }
    // (long words: the wheel turns them, over a flight that runs on while the mouse is on the box, the ship's again beside it)
    const bool wheel = Reads() && (!g.hot || Over(x, y));
    if (wheel)
        hostcalls::g_wheelReadAt = coreframe::g_frame;
    if (wheel && hostcalls::g.RealMouseWheel)
        Turn(-hostcalls::g.RealMouseWheel());
    if (const bool hold = wheel && g.hot; hold != g.wheel && hostcalls::g.HoldRealWheel)
        hostcalls::g.HoldRealWheel(hold), g.wheel = hold;
    if (!g.root)
        return;
    if (!g.mouseFree && !buttons)
        g.mouseFree = true, g.mouseSince = g.frames > 1 ? flclock::WallMs64() : g.since;
    g.stale.erase(std::remove_if(g.stale.begin(), g.stale.end(), [](int vk) { return !IsDown(vk) && std::find(g.held.begin(), g.held.end(), vk) == g.held.end(); }), g.stale.end());
    if (Holds()) // (what lies under it gets no click)
    {
        if (!g.q.live)
            skinchip::HotBegin();
        (void)skinchip::Hot({g.plate[0], g.plate[1], g.plate[2], g.plate[3]}, [](int) {}, 0);
    }
    // (their bar pressed: held till the button is let go, wherever the mouse goes meanwhile)
    g.drag = (buttons & 1) && Reads() && (g.drag || (went && x >= g.track.x0 && x < g.track.x1 && y >= g.track.y0 && y < g.track.y1));
    if ((went & 1) && Reads() && x >= g.turns.x0 && x < g.turns.x1 && y >= g.turns.y0 && y < g.turns.y1) // (at their end round to the first line)
    {
        h2game::Box at;
        const bool last = h2game::WindowBox(h2::kPartText, 0, -1, at, g.own) && h2::WinHitOf(at.subject).index >= g.bands - 1;
        last ? void(g.first = 0) : ReadOn(PageLines());
    }
    if (g.drag)
        g.first = h2askfill::LineAt(y, g.track.y0, g.track.y1, g.bands);
    if (!pad)
    {
        g.hover = -1;
        for (int i = 0; g.drew && i < Count() && !modwindows::Takes(x, y); ++i) // (a mod's window there: the press is its own)
            if (g.hot ? hud2::HostHotHovered() == hud2::kHotAsk + i : x >= g.at[i].x0 && x < g.at[i].x1 && y >= g.at[i].y0 && y < g.at[i].y1)
                g.hover = i;
        if (g.hover >= 0 && moved && !g.q.live)
            g.lit = g.hover;
        if (went && g.hover >= 0 && !g.hot)
            (void)Click(g.hover);
        return;
    }
    if (!g.pad && views::device.NewPad)
        g.pad = views::device.NewPad();
    if (!g.pad || !views::device.Poll)
        return;
    uikit::PadRead p;
    views::device.Poll(g.pad, dt, p);
    if (Typing()) // (it has the pad until it closes)
        return;
    uikit::Input::PadExtra extra = {};
    if (Reads() && views::device.Extra) // (the right stick turns long words, as a card's)
        views::device.Extra(g.pad, extra);
    const bool stick[2] = {extra.ry < -0.5f, extra.ry > 0.5f}; // (down, up)
    ReadOn(pageinput::ScrollLines(pageinput::kInfoTextRepeat, g.read, stick[0] && !g.stick[0], stick[1] && !g.stick[1], stick[0], stick[1], dt));
    std::copy(stick, stick + 2, g.stick);
    const bool many = AsksMany();
    if (many) // (up and down, held: on as a list's walk)
        if (const int by = (p.dir[0] && !g.dir[0]) - (p.dir[1] && !g.dir[1]) + pageinput::Step(pageinput::kListRepeat, g.walk, p.dir[0] != p.dir[1], dt) * (p.dir[0] ? 1 : -1))
            StepOwn(by);
    for (int d = 0; d < 4; ++d)
        if (const bool edge = p.dir[d] && !g.dir[d]; g.dir[d] = p.dir[d], edge && g.frames > 1 && !g.q.live && !(many && d < 2))
            g.lit = h2askfill::StepFocus(g.lit, Count(), d == 0 ? h2askfill::Step::Up : d == 1 ? h2askfill::Step::Down : d == 2 ? h2askfill::Step::Left : h2askfill::Step::Right);
    if (ReadHere(g.box) && (p.accept || p.back))
        (void)Give(p.accept ? g.lit : g.q.esc);
}

int Pad(bool accept, bool back, bool third)
{
    const u32 root = Standing();
    if (!root || !(IsOwn(root) || Takes(root))) // (refused, or HUD 2 can draw none now: the game's own box, answered by the controller's own way)
        return views::kQuestionNone;
    if (third && !accept && !back && root == g.root)
        (void)Give(h2askfill::Third(g.q.answers.size(), g.q.esc));
    else if ((accept || back) && root == g.root && !ReadHere(g.box))
        (void)Give(back && !accept ? g.q.esc : g.q.live ? 0 : g.lit); // (over a flight A is the first answer's own: PadHandsOf)
    u32 vt = 0;
    return !IsOwn(root) && R32(root, vt) && exe::VtMissionMessage.is(vt) ? views::kQuestionPresses : views::kQuestionAll;
}

bool Holds() { return g.root && g.drew && !g.hot; }
bool Stands() { return g.root && HeldOut(g.root) && (g.drew || g.frames <= 2); }
bool Plate(float rect[4]) { return g.root && g.drew && HeldOut(g.root) && (std::copy(g.plate, g.plate + 4, rect), true); }
bool Over(float x, float y)
{
    float r[4];
    return Plate(r) && x >= r[0] && x < r[2] && y >= r[1] && y < r[3];
}
// (the mouse's: its button, held as the box came, let go first and deaf from there - the letting go may itself be read as a click)
bool Click(int i) { return g.mouseFree && flclock::WallMs64() - g.mouseSince >= kDeafMs && Give(i); }

bool Key(int vk, bool down)
{
    const auto held = std::find(g.held.begin(), g.held.end(), vk);
    if (!down)
        return held != g.held.end() && (g.held.erase(held), true);
    if (!g.root || !g.drew || !Count() || !Up(g.root)) // (a key whose press was the box's stays its until let go: held on into the next question, not drawn yet, its repeats are not the game's)
        return held != g.held.end();
    const bool types = g.q.typed >= 0; // (a field's box: a letter is the field's, whatever the player has bound to it)
    const bool enter = vk == VK_RETURN || (!types && vk == gamekeys::Vk(fl::USER_ENTER, VK_RETURN)), esc = vk == VK_ESCAPE || (!types && vk == gamekeys::Vk(fl::USER_CANCEL, VK_ESCAPE));
    const bool arrow = vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN;
    // (over a flight that runs on, a key that flies the ship stays the ship's: the arrows slide it in the game's own key map. Page Up and Down turn
    // words that run past their room whatever else they do: nothing else on the keys can)
    const bool many = AsksMany(), more = many && (vk == VK_UP || vk == VK_ADD || vk == VK_OEM_PLUS), less = many && (vk == VK_DOWN || vk == VK_SUBTRACT || vk == VK_OEM_MINUS);
    const bool page = Reads() && (vk == VK_PRIOR || vk == VK_NEXT); // (long words: Page Up and Down, a held one's repeats go on)
    if (!enter && !esc && !more && !less && !page && (!arrow || (g.hot && gamekeys::Used(vk))))
        return false;
    const bool first = held == g.held.end(); // (else its repeat while it is held)
    if (first)
        g.held.push_back(vk);
    if (more || less) // (a held key's repeats go on)
        StepOwn(more ? 1 : -1);
    else if (page)
        ReadOn(vk == VK_NEXT ? PageLines() : -PageLines());
    else if (arrow)
        g.lit = h2askfill::StepFocus(g.lit, Count(), vk == VK_LEFT ? h2askfill::Step::Left : vk == VK_RIGHT ? h2askfill::Step::Right : vk == VK_UP ? h2askfill::Step::Up : h2askfill::Step::Down);
    else if (first && std::find(g.stale.begin(), g.stale.end(), vk) == g.stale.end()) // (an answer is a press, never a key held on)
        (void)Give(enter ? g.lit : g.q.esc);
    return true;
}

std::string Status(const std::string& test)
{
    if (test == "nodraw" || test == "undrawn" || test == "draw")
        g_test = test == "nodraw" ? kTestNoDraw : test == "undrawn" ? kTestUndrawn : kTestNone;
    std::ostringstream o;
    if (g_test)
        o << "TEST " << (g_test == kTestNoDraw ? "nodraw " : "undrawn ");
    o << "ask: box=" << (g.root ? g.box : -1) << " drew=" << g.drew << " lit=" << g.lit << " hover=" << g.hover << " hot=" << g.hot << " refused=" << (g.refused != 0)
      << " own=" << (g_own.root ? g_own.q.id : "-") << " mouse=" << (g.mouse ? "down" : "up") << (g.mouseFree ? "" : ",held since before the box");
    if (g.root && g.bands)
        o << " words from line " << g.first << " of " << g.bands << ", bar " << lroundf(g.track.x0) << " " << lroundf(g.track.y0) << " " << lroundf(g.track.x1) << " " << lroundf(g.track.y1);
    for (int i = 0; g.root && i < Count(); ++i)
        o << " [" << g.q.answers[static_cast<size_t>(i)].id << " " << lroundf(g.at[i].x0) << " " << lroundf(g.at[i].y0) << " " << lroundf(g.at[i].x1) << " " << lroundf(g.at[i].y1) << "]";
    return o.str();
}

// ---- the claim: a box out of sight while HUD 2 stands for it (pagerun.h Ground), every class of them (dialog_screen.cpp's table and the mission
// message box). Its answers and its draw are above, so the page itself holds nothing
static void Init(void*) {}
static bool ReadNothing(void*, u32) { return true; }
static void Visit(const void*, page::FieldVisitor& v)
{
    v.Field("stands", Stands());
    v.Field("box", g.root ? g.box : -1);
    v.Field("lit", g.lit);
}
static void View(const page::ViewIn&, const void*, page::PageState&, page::ViewOut& out) { out.used = 0; }
static bool Claims(u32 root)
{
    return std::any_of(g_wins.begin(), g_wins.end(), [&](const Win& w) { return w.root == root && IsBox(w.fam); }) && Takes(root);
}
static const page::DialogDesc kAskClaim = {
    {"ask", "menus", page::Kind::Dialog, {nullptr, "", Claims, nullptr}, page::Park::Sight, page::Pause::None, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, nullptr, 0, nullptr},
    {sizeof(int), Init, ReadNothing, nullptr, Visit, nullptr, 0, nullptr},
    View,
    page::Opener::Callback,
    false,
};
PAGE_REGISTER(kAskClaim);
} // namespace h2ask
