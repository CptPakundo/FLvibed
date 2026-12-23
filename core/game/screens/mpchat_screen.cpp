// The multiplayer chat log and the CHAT / GROUP tabs: mpchat_screen.h. The game's side: docs\game\multiplayer.md "The chat log's store
// and its writers, the CHAT and GROUP tabs" (the store [0x66DA60] and every writer read 18 Nov 2026, audit 185_ U4).
#include "mpchat_screen.h"
#include "mpchat_own.h"

#include "flexe.h"
#include "log.h"
#include "game/nnwin.h"
#include "game/room.h"
#include "game/space.h"
#include "game/screens/places_screen.h"
#include "game/screens/text_screen.h"
#include "ui/ui.h"
#include "ui/winplates.h"

#include <algorithm>
#include <type_traits>
#include <vector>

namespace mpchat
{
// Common.dll's own writer of a display list (the INFO page's route too, core\game\screens\nnhelp_screen.cpp): an entry's nodes as
// records, an RDLRefNode written as the list it refers to.
struct Writer
{
    void(__thiscall* make)(void*) = nullptr;                          // BinaryRDLWriter::BinaryRDLWriter
    bool(__thiscall* write)(void*, const void*, char*, u32, u32&) = nullptr; // BinaryRDLWriter::write_buffer
};
static const Writer& W()
{
    static const Writer w = []
    {
        Writer r;
        if (const HMODULE c = GetModuleHandleA("common.dll"))
        {
            r.make = reinterpret_cast<decltype(r.make)>(GetProcAddress(c, "??0BinaryRDLWriter@@QAE@XZ"));
            r.write = reinterpret_cast<decltype(r.write)>(GetProcAddress(c, "?write_buffer@BinaryRDLWriter@@UAE_NABVRenderDisplayList@@PADIAAI@Z"));
        }
        return r;
    }();
    return w;
}
// The entry's display list as records into `out`; the bytes written (all of them when it fits: `whole`), 0 on a fault.
static u32 WriteEntry(u32 entry, char* out, u32 cap, bool& whole)
{
    whole = false;
    __try
    {
        void* writer[4] = {};
        W().make(writer);
        u32 written = 0;
        whole = W().write(writer, reinterpret_cast<const void*>(static_cast<uintptr_t>(entry)), out, cap, written);
        return written <= cap ? written : 0;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) // (an entry freed under the read)
    {
        return 0;
    }
}

// A display list's text and pieces (the same writer as the log's entries; `rdl` a RenderDisplayList's address).
static bool RdlParts(u32 rdl, mpchatrules::LineParts& p)
{
    static std::vector<char> buf(4 * 1024);
    p = mpchatrules::LineParts();
    if (!rdl || !W().make || !W().write)
        return false;
    bool whole = false;
    const u32 n = WriteEntry(rdl, buf.data(), static_cast<u32>(buf.size()), whole);
    p = mpchatrules::ParseLine(reinterpret_cast<const unsigned char*>(buf.data()), n);
    return whole && p.whole;
}

// A registered text style's colour (Common.dll StyleCollection::get_style: a find, an unknown id gives an empty list), its first TRA
// record's, once per id.
static bool StyleRgb(unsigned style, u32& rgb)
{
    struct Known
    {
        unsigned style;
        bool ok;
        u32 rgb;
    };
    static std::vector<Known> known;
    for (const Known& k : known)
        if (k.style == style)
            return rgb = k.rgb, k.ok;
    typedef void*(__cdecl * GetStyle)(unsigned short);
    static const GetStyle get = []
    {
        const HMODULE c = GetModuleHandleA("common.dll");
        return c ? reinterpret_cast<GetStyle>(GetProcAddress(c, "?get_style@StyleCollection@@SAAAVRenderDisplayList@@G@Z")) : nullptr;
    }();
    Known k = {style, false, 0};
    mpchatrules::LineParts p;
    if (get && RdlParts(static_cast<u32>(reinterpret_cast<uintptr_t>(get(static_cast<unsigned short>(style)))), p) && p.hasTra)
        k.ok = mpchatrules::TraRgb(p.tra, p.traMask, k.rgb);
    known.push_back(k);
    return rgb = k.rgb, k.ok;
}

u32 SystemRgb()
{
    constexpr unsigned kStyleSystem = 0xD801;
    u32 rgb = 0;
    return StyleRgb(kStyleSystem, rgb) ? rgb : 0;
}

// The pieces of a line in the game's colours: a piece's TRA when it applies the colour, else its style's.
static void Pieces(const mpchatrules::LineParts& p, std::vector<LogLine::Piece>& out)
{
    out.clear();
    for (const mpchatrules::Seg& s : p.segs)
    {
        LogLine::Piece c;
        c.at = s.at;
        c.coloured = (s.hasTra && mpchatrules::TraRgb(s.tra, s.traMask, c.rgb)) || (s.style && StyleRgb(s.style, c.rgb));
        out.push_back(c);
    }
}

// An entry's text, styles and pieces into the line (its stamp the caller's).
static void ReadEntry(u32 entry, LogLine& l)
{
    static std::vector<char> buf(16 * 1024);
    bool whole = false;
    const u32 n = WriteEntry(entry, buf.data(), static_cast<u32>(buf.size()), whole);
    const mpchatrules::LineParts p = mpchatrules::ParseLine(reinterpret_cast<const unsigned char*>(buf.data()), n);
    l.text = p.text, l.style = p.style, l.tra = p.tra, l.traMask = p.traMask, l.hasTra = p.hasTra, l.whole = whole && p.whole;
    Pieces(p, l.pieces);
}

bool testAlone = false;

bool ReadLog(LogModel& m)
{
    using namespace mpchatrules;
    using winplates::R32;
    m = LogModel();
    m.multiplayer = space::Multiplayer() || testAlone;
    if (!m.multiplayer)
        return false;
    u32 store = 0, sentinel = 0, active = 0, pooled = 0;
    if (!exe::ChatLog.ok() || !W().make || !W().write)
        m.why = "the chat log's store or Common.dll's writer not resolved";
    else if (!R32(static_cast<u32>(exe::ChatLog.get()), store) || !store)
        m.why = "no chat log store";
    else if (!R32(store + kStoreActive, sentinel) || !sentinel || !R32(store + kStoreCount, active) || !R32(store + kStoreFreeCount, pooled) ||
             !R32(store + kStoreHistoryGen, m.generation) || !StoreSane(active, pooled))
        m.why = "the store's counts do not read";
    if (*m.why)
        return true;
    m.store = store, m.capacity = active + pooled;
    u32 node = 0;
    R32(sentinel, node);
    for (int i = 0; node && node != sentinel && i < kMaxLines; ++i)
    {
        u32 entry = 0, next = 0;
        LogLine& l = m.lines[m.count];
        if (!R32(node + 8, entry) || !entry || !R32(entry + kEntryStamp, l.stamp) || !R32(node, next))
            break;
        ReadEntry(entry, l);
        ++m.count;
        node = next;
    }
    // walked whole: back at the sentinel with as many lines as the store counts (else a list that moved under the walk: fail closed)
    m.read = node == sentinel && static_cast<u32>(m.count) == active;
    if (!m.read)
        m.why = "the store's list did not walk whole";
    return true;
}

// ---- the log's new lines (HUD 2's side chat)
static mpchatrules::EntryKey g_last;             // the last line News read
static std::vector<mpchatrules::EntryKey> g_own; // the lines FLvibed wrote since then

// The store's active list and its last entry (none: an empty log). False: not read.
static bool Tail(u32& sentinel, mpchatrules::EntryKey& last)
{
    using namespace mpchatrules;
    using winplates::R32;
    u32 store = 0, node = 0, entry = 0, stamp = 0;
    last = EntryKey();
    if (!exe::ChatLog.ok() || !R32(static_cast<u32>(exe::ChatLog.get()), store) || !store || !R32(store + kStoreActive, sentinel) || !sentinel ||
        !R32(sentinel + 4, node) || !node)
        return false;
    if (node == sentinel)
        return true;
    if (!R32(node + 8, entry) || !entry || !R32(entry + kEntryStamp, stamp))
        return false;
    return last.entry = entry, last.stamp = stamp, true;
}
mpchatrules::EntryKey LastLine()
{
    u32 sentinel = 0;
    mpchatrules::EntryKey last;
    return Tail(sentinel, last) ? last : mpchatrules::EntryKey();
}
void MarkOwn(const mpchatrules::EntryKey& before)
{
    const mpchatrules::EntryKey last = LastLine();
    if (!last.entry || last == before)
        return;
    if (g_own.size() >= static_cast<size_t>(mpchatrules::kMaxLines)) // (nobody reads the news now)
        g_own.erase(g_own.begin());
    g_own.push_back(last);
}
void ForgetShown()
{
    using namespace mpchatrules;
    using winplates::R32;
    u32 sentinel = 0, node = 0;
    EntryKey last;
    if (nnwin::Multiplayer() || !Tail(sentinel, last) || !last.entry || !R32(sentinel, node))
        return;
    for (int i = 0; node && node != sentinel && i < kMaxLines; ++i)
    {
        EntryKey k;
        if (!R32(node + 8, k.entry) || !k.entry || !R32(k.entry + kEntryStamp, k.stamp) || !R32(node, node))
            return;
        const u32 old = k.stamp - std::min(k.stamp, 2 * kFeedShowsMs);
        if (!winplates::W32(k.entry + kEntryStamp, old))
            return;
        for (EntryKey& own : g_own) // (known by the stamp too: News still tells them)
            if (own == k)
                own.stamp = old;
        if (g_last == k)
            g_last.stamp = old;
    }
}
bool News(std::vector<LogLine>& out, bool& emptied)
{
    using namespace mpchatrules;
    using winplates::R32;
    out.clear(), emptied = false;
    u32 sentinel = 0, node = 0;
    EntryKey last;
    if (!W().make || !W().write || !Tail(sentinel, last) || last == g_last)
        return false;
    static std::vector<EntryKey> keys;
    keys.clear();
    if (!R32(sentinel, node))
        return false;
    while (node && node != sentinel && keys.size() < static_cast<size_t>(kMaxLines))
    {
        EntryKey k;
        if (!R32(node + 8, k.entry) || !k.entry || !R32(k.entry + kEntryStamp, k.stamp) || !R32(node, node))
            return false;
        keys.push_back(k);
    }
    if (node != sentinel)
        return false;
    emptied = Emptied(keys, g_last);
    for (size_t i = FirstNew(keys, g_last); i < keys.size(); ++i)
        if (std::find(g_own.begin(), g_own.end(), keys[i]) == g_own.end())
        {
            out.emplace_back();
            out.back().stamp = keys[i].stamp;
            ReadEntry(keys[i].entry, out.back());
        }
    g_last = last, g_own.clear();
    return !out.empty();
}

// ---- the chat line (audit 185_ U5)
std::wstring NameOf(u32 id)
{
    u32 table = 0;
    if (!exe::ChatChannels.ok() || !exe::ChatNameOf.ok() || !winplates::R32(static_cast<u32>(exe::ChatChannels.get()), table) || !table)
        return std::wstring();
    mpchatrules::LineParts p;
    const u32 rdl = hk::Call<u32(__cdecl*)(u32)>(exe::ChatNameOf, id);
    if (!RdlParts(rdl, p))
        return std::wstring();
    while (!p.text.empty() && (p.text.back() == L'\n' || p.text.back() == L' '))
        p.text.pop_back(); // (a channel's name ends in its paragraph: "System Channel" + PARA, seen in game 18 Nov 2026)
    return p.text;
}

u32 Line() { return static_cast<u32>(ui::FindControl("CTID")); }

bool ReadLine(LineModel& m)
{
    using namespace mpchatrules;
    using winplates::R32;
    m = LineModel();
    mpchatrules::LineState& s = m.state;
    s.multiplayer = space::Multiplayer() || testAlone;
    const u32 line = Line();
    textscreen::Model e;
    if (!line || !textscreen::ReadEdit(line, e))
        return false; // (no line, or not the text edit it is read as: not taken for the line)
    u8 st = 0;
    u32 table = 0;
    if (!winplates::R8(line + kLineState, st) || !R32(line + kLineTable, table) || !R32(line + kLineTarget, s.target))
        return false;
    m.line = line;
    s.open = true, s.shown = (st & 2) != 0, s.active = (st & 1) != 0, s.table = table != 0;
    m.text = e.text, m.caret = e.state.caret, m.chars = e.state.chars, m.maxChars = e.state.maxChars;
    LineParts p;
    if (RdlParts(line + kLinePrefix, p))
        m.word = WordOfPrefix(p.text);
    return true;
}

template <int kAction>
static int LineMayAction(const void* model, int)
{
    return mpchatrules::CycleMay(static_cast<const LineModel*>(model)->state);
}
// The game's own Up / Down on the line (0x45F7EE / 0x45F803: the cycle, then the rebuild), stepped on past the console (rule
// kCycleSteps); should it still stand there, the system channel as the CHAT window's row select sets it (0x45EAF0).
template <int kAction>
static bool LineCycle(u32 line, int)
{
    hk::Sym& step = kAction == mpchatrules::kNextRecipient ? exe::ChatNextTarget : exe::ChatPrevTarget;
    if (!step.ok() || !exe::TextEditRebuild.ok() || !exe::ChatSetTarget.ok())
        return false;
    u32 target = 0;
    for (int i = 0; i < mpchatrules::kCycleSteps; ++i)
    {
        hk::Call<void(__thiscall*)(u32)>(step, line);
        if (!winplates::R32(line + mpchatrules::kLineTarget, target) || target != mpchatrules::kConsole)
            break;
    }
    if (target == mpchatrules::kConsole)
    {
        const u32 system = mpchatrules::kSystem;
        hk::Call<void(__thiscall*)(u32, const u32*)>(exe::ChatSetTarget, line, &system);
    }
    hk::Call<void(__thiscall*)(u32)>(exe::TextEditRebuild, line);
    return true;
}

#define LINE_ACTION(id, name)                                                                                                          \
    {id, name, nullptr, nullptr, LineMayAction<id>, nullptr, LineCycle<id>, nullptr, screens::Route::Borrowed, screens::Route::Borrowed, \
     nullptr, false, screens::Answer::Now, 0, nullptr, nullptr}
const screens::ActionDesc kLineActions[] = {
    LINE_ACTION(mpchatrules::kNextRecipient, "next"),
    LINE_ACTION(mpchatrules::kPrevRecipient, "prev"),
};
const int kLineActionCount = sizeof(kLineActions) / sizeof(kLineActions[0]);
#undef LINE_ACTION

// One table press through the runner (its May, then the call on `root`).
static bool Run(const screens::ActionDesc* table, int n, int action, const void* model, u32 root, int arg, const char** why)
{
    const screens::ActionDesc* a = nullptr;
    for (int i = 0; i < n; ++i)
        if (table[i].id == action)
            a = &table[i];
    *why = "no such action";
    if (!a)
        return false;
    screens::Runner runner;
    screens::RunEnv env;
    env.multiplayer = space::Multiplayer(), env.root = root;
    const screens::Outcome o = runner.Run(*a, model, arg, env);
    *why = o.result == screens::Result::Done      ? ""
           : o.result == screens::Result::Refused ? mpchatrules::RefusalName(o.reason)
           : o.result == screens::Result::Failed  ? "the game's call was not resolved"
                                                  : "no route";
    return o.result == screens::Result::Done;
}

bool CycleRecipient(int action, const char** why)
{
    LineModel m;
    ReadLine(m);
    return Run(kLineActions, kLineActionCount, action, &m, m.line, 0, why);
}

u32 Recipient()
{
    LineModel line;
    u32 to = 0;
    if (ReadLine(line) && line.state.shown)
        return line.state.target;
    return exe::ChatInputTarget.ok() && winplates::R32(static_cast<u32>(exe::ChatInputTarget.get()), to) ? to : 0;
}
static int LineCaught(const char* what, unsigned long code)
{
    if (code != EXCEPTION_ACCESS_VIOLATION)
        return EXCEPTION_CONTINUE_SEARCH;
    Log("FATAL: mpchat: a bad access in %s", what);
    return EXCEPTION_EXECUTE_HANDLER;
}
static bool PutRecipient(u32 line, u32 id)
{
    __try
    {
        Mem<u32>(exe::ChatInputTarget) = id;
        if (line)
            hk::Call<void(__thiscall*)(u32, const u32*)>(exe::ChatSetTarget, line, &id), hk::Call<void(__thiscall*)(u32)>(exe::TextEditRebuild, line);
        return true;
    }
    __except (LineCaught("the chat line's recipient", GetExceptionCode()))
    {
        return false;
    }
}
static bool CallOpen()
{
    __try
    {
        hk::Call<void(__cdecl*)(bool)>(exe::ChatInputOpen, true);
        return true;
    }
    __except (LineCaught("the chat line's opening", GetExceptionCode()))
    {
        return false;
    }
}
bool SetRecipient(u32 id)
{
    if (!id || !exe::ChatInputTarget.ok() || !exe::ChatSetTarget.ok() || !exe::TextEditRebuild.ok())
        return false;
    LineModel line;
    return PutRecipient(ReadLine(line) ? line.line : 0, id);
}
bool OpenLine() { return (space::Multiplayer() || testAlone) && exe::ChatInputOpen.ok() && CallOpen(); }

// ---- the CHAT window (audit 185_ U5)
static bool ReadRows(u32 list, std::vector<ChatRow>& rows)
{
    using winplates::R32;
    const int n = uiclick::TableRows(list);
    u32 recs = 0;
    if (n < 0 || (n > 0 && !R32(list + 0x4C4, recs)))
        return false;
    for (int r = 0; r < n && static_cast<int>(rows.size()) < mpchatrules::kMaxRows; ++r)
    {
        u8 f[2] = {};
        u32 data = 0, id = 0;
        const u32 rec = recs + 12 * static_cast<u32>(r);
        if (!winplates::RBytes(rec, f, 2) || !R32(rec + 8, data) || !data || !R32(data + 8, id))
            continue; // (a row with no payload: the private list's header)
        bool seen = false;
        for (const ChatRow& c : rows)
            seen |= c.id == id; // (the private list's two rows per player: the first one)
        if (seen || id == mpchatrules::kConsole)
            continue;
        ChatRow c;
        c.id = id, c.list = list, c.gameRow = r, c.selectable = f[0] && f[1], c.channel = !mpchatrules::IsPlayer(id);
        c.name = NameOf(id);
        rows.push_back(c);
    }
    return true;
}

bool ReadWindow(WindowModel& m, u32 root)
{
    const int first = m.logFirst;
    const screens::List keep = m.list;
    m = WindowModel();
    m.list = keep, m.logFirst = first; // (the page's focus and scroll outlive a read)
    if (!root || !IsClass(root))
        return false;
    m.root = root;
    LineModel line;
    if (ReadLine(line))
        m.recipient = line.state.target;
    else if (exe::ChatInputTarget.ok())
        winplates::R32(static_cast<u32>(exe::ChatInputTarget.get()), m.recipient);
    m.recipientName = NameOf(m.recipient);
    m.system = screens::ReadHere().system;
    const u32 broadcast = static_cast<u32>(ui::FindControl("BroadcastList")), players = static_cast<u32>(ui::FindControl("PrivateList"));
    std::vector<ChatRow> all;
    if (!broadcast || !players || !ReadRows(broadcast, all) || !ReadRows(players, all))
        m.why = "the window's lists do not read";
    else
    {
        m.read = true;
        for (const ChatRow& c : all)
            if (!c.channel || c.selectable) // (the maintainer, 18 Nov 2026: GROUP while in a group - the game's row is selectable only then)
                m.rows.push_back(c);
        for (const ChatRow& c : m.rows)
            m.players += c.channel ? 0 : 1;
    }
    m.list.count = static_cast<int>(m.rows.size());
    m.list.Fit();
    ReadLog(m.log);
    std::vector<std::wstring> names;
    for (const ChatRow& c : m.rows)
        if (!c.channel && !c.name.empty())
            names.push_back(c.name);
    for (int i = 0; i < m.log.count; ++i)
        m.log.lines[i].nameLen = mpchatrules::NameLength(m.log.lines[i].text, names.data(), static_cast<int>(names.size()));
    return true;
}

const hk::Sym* const kWindowClass = &exe::VtChatWindow;
bool IsClass(u32 root)
{
    u32 vt = 0;
    return exe::VtChatWindow.ok() && winplates::R32(root, vt) && exe::VtChatWindow.is(vt);
}

static int SelectMay(const void* model, int row)
{
    const WindowModel& m = *static_cast<const WindowModel*>(model);
    if (!m.root || !m.read)
        return mpchatrules::kNoWindow;
    if (row < 0 || row >= static_cast<int>(m.rows.size()))
        return mpchatrules::kNoRow;
    return m.rows[row].selectable ? 0 : mpchatrules::kRowOff;
}
// The list's own press of the row (its 0x300D to the window: 0x467FFF makes the row's id the recipient), no activate. The row is
// looked up again by its id in the list as it stands now (a list re-filled since the read).
static bool SelectRow(u32 root, int row)
{
    WindowModel m;
    if (!ReadWindow(m, root) || row < 0 || row >= static_cast<int>(m.rows.size()))
        return false;
    const ChatRow& c = m.rows[row];
    return uiclick::SelectTableRow(c.list, c.gameRow, false);
}
const screens::ActionDesc kWindowActions[] = {
    {mpchatrules::kSelectRecipient, "recipient", nullptr, nullptr, SelectMay, nullptr, SelectRow, nullptr, screens::Route::Off,
     screens::Route::Borrowed, nullptr, false, screens::Answer::Now, 0, nullptr, nullptr},
};
const int kWindowActionCount = sizeof(kWindowActions) / sizeof(kWindowActions[0]);

bool SelectRecipient(const WindowModel& m, int row, const char** why)
{
    return Run(kWindowActions, kWindowActionCount, mpchatrules::kSelectRecipient, &m, m.root, row, why);
}

bool ReadTabs(TabsModel& m)
{
    mpchatrules::TabState& s = m.state;
    s = mpchatrules::TabState();
    s.multiplayer = nnwin::Multiplayer();
    s.open = nnwin::OpenCommand(), s.held = nnwin::Held();
    for (int a : {mpchatrules::kChatTab, mpchatrules::kGroupTab})
        s.button[mpchatrules::TabIndex(a)] = nnwin::BoxButton(mpchatrules::TabCommand(a));
    return true;
}

template <int kAction>
static int TabMayAction(const void* model, int)
{
    return mpchatrules::TabMay(static_cast<const TabsModel*>(model)->state, kAction);
}
// The box's command, as the strip's word and the room's word always sent it: from the strip only the open window's switch (no window
// open: nothing, false); from the room's words the button's own command when no window is open.
template <int kAction>
static bool TabCommand(u32, int from)
{
    const int cmd = mpchatrules::TabCommand(kAction);
    if (nnwin::Go(cmd))
        return true;
    if (from != mpchatrules::kFromRoom)
        return false;
    nnwin::Press(cmd);
    return true;
}

#define TAB_ACTION(id, name)                                                                                                            \
    {id, name, nullptr, nullptr, TabMayAction<id>, nullptr, TabCommand<id>, nullptr, screens::Route::Off, screens::Route::Borrowed, \
     nullptr, false, screens::Answer::Now, 0, nullptr, nullptr}
const screens::ActionDesc kTabActions[] = {
    TAB_ACTION(mpchatrules::kChatTab, "chat"),
    TAB_ACTION(mpchatrules::kGroupTab, "group"),
};
const int kTabActionCount = sizeof(kTabActions) / sizeof(kTabActions[0]);
#undef TAB_ACTION

bool PressTab(int action, int from, const char** why)
{
    const screens::ActionDesc* a = nullptr;
    for (int i = 0; i < kTabActionCount; ++i)
        if (kTabActions[i].id == action)
            a = &kTabActions[i];
    *why = "no such action";
    if (!a)
        return false;
    TabsModel m;
    ReadTabs(m);
    screens::Runner runner;
    screens::RunEnv env;
    env.multiplayer = m.state.multiplayer, env.root = m.state.button[mpchatrules::TabIndex(action)];
    const screens::Outcome o = runner.Run(*a, &m, from, env);
    if (o.result == screens::Result::Done)
    {
        *why = "";
        return true;
    }
    *why = o.result == screens::Result::Refused ? mpchatrules::RefusalName(o.reason)
           : o.result == screens::Result::Failed ? "no window open"
                                                 : "the box's button not found";
    return false;
}
} // namespace mpchat
