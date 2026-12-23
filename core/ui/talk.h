// FLvibed - who is talking, for HUD 2's own drawing of it (the side chat, the spoken line, the Neural Net's line; the
// one-speaker rule S10, docs\design\subtitles.md). The Subtitles module posts each flight line here while the HUD module
// says HUD 2 draws them (`box.core`; the Neural Net's: `box.nnCore`, into `nn`); HUD 2 reads the box (h2_talkfill.h) and
// draws it (h2_edges.cpp). Else nothing is posted and the subtitles draw. One object (`inline`); game-free, unit-tested.
// THE BOX HAS THE ONE CLOCK of its lines (Box::Now): what posts, ends or reads a line gives no time of its own, so none can be stamped on
// another clock than it is read on (wall time beside the voices' clock, which stands through a pause: gameclock.h SpeechSec).
#pragma once
#include "clock.h"

#include <cstdint>
#include <string>
#include <vector>

namespace talk
{
// the game's three classes (S10): a story line and a line spoken TO the player (the game opens its comm portrait) take the
// top slot; radio chatter goes to the side chat; typed text and console replies (no voice) to the side chat too
enum Class : int
{
    kStory = 0,
    kDirected,
    kChatter,
    kTyped, // (the game's chat log's lines, posted by the HUD module: Arrive)
};
// the speaker's standing toward the player (the game's three)
enum Rel : int
{
    kNeutral = 0,
    kFriendly,
    kHostile,
    kYou,    // the player's own typed line (no mark)
    kPlayer, // another player
};
struct Line
{
    uint32_t serial = 0;  // 1, 2, ... in the order posted
    uint32_t from = 0;    // the speaker's object (0: none known)
    std::wstring name;    // as the game names the speaker (a ship's pilot, a station's name, a story character's)
    std::wstring faction; // its faction's short name ("" none)
    int rel = kNeutral;
    uint32_t rgb = 0xFFFFFF; // the character's own colour as the subtitles give it today (Trent amber, story characters' own)
    uint32_t ink = 0;        // its words' colour, a typed line's channel's as the game's own chat shows it (0: the chat's white)
    int cls = kChatter;
    std::wstring text;
    double start = 0; // when it entered (Box::Now)
    float live = 0;   // seconds it is live: its clip and the built tail (display.cpp: the clip + 1 s, 0.3 s a word, 1.25 s at least)
    bool portrait = false; // the game opens its comm window for it
    bool own = false;      // `rgb` identifies the character (the subtitles' speaker table: Trent, the main and side casts)
    float voice = -1;      // seconds its voice sounds (-1: as long as it is live)
    uint32_t scene = 0;    // the game's scene script that says it (modules\subtitles\src\impl\scenes.h); 0: none
    std::wstring starts;   // when each of its words is said (Starts below; "": not known)
    bool net = false;      // the Neural Net's, on a page that has no panel of its: it waits for its turn (Box::waits), `severity` as Said's
    int severity = 0;
    bool lent = false;     // the subtitles' own, there while a page stands: they alone end it or take it back (display.cpp Lent), Clear leaves it
    bool past = false;     // said to its end at the top: in the side chat's history alone
};
// the side chat's messages kept: its history. More than its 8 rows ever show (edges.tsv chat_lines), so that what a new line
// pushes out over the top is still there on its way, and a message or two that no longer stand come back as rows open - also
// with lines said at the top between them, which stand in the history alone
constexpr size_t kKept = 16;
// a line's word starts in one text (ms from its start, commas between; -1 a word not placed), `gone` seconds of it over
inline std::wstring Starts(const std::vector<float>& s, float gone = 0)
{
    std::wstring out;
    for (const float t : s)
    {
        const float left = t < 0 ? -1 : t > gone ? (t - gone) * 1000 + 0.5f : 0;
        out += (out.empty() ? L"" : L",") + std::to_wstring(static_cast<int>(left));
    }
    return out;
}
// a Neural Net line for HUD 2's Neural Net panel (his 12 Dec: one at a time)
struct Said
{
    uint32_t serial = 0;
    std::wstring text;
    int severity = 0; // 0 info, 1 warning, 2 danger (NnSeverity)
    double start = 0;
    float live = 0;
};
// what HUD 2 shows itself of an event this frame (hud2.cpp ShowsNow): its Neural Net line is not shown too (display.cpp
// Hud2ShowsAlert)
enum Shows : uint32_t
{
    kShowsShield = 1u << 0,    // shield failing / down: the arch's plate
    kShowsHull = 1u << 1,      // hull critical: the arch's plate
    kShowsMissile = 1u << 2,   // missile homing: the threat sphere
    kShowsDisrupted = 1u << 3, // cruise disrupted: the arch's word slot
    kShowsTractor = 1u << 4,   // TRACTOR FAILURE and why: a notice
    kShowsRadiation = 1u << 5, // the panel's RADIATION row, drawn
    kShowsTractorActive = 1u << 6, // the panel's info row's TRACTOR ACTIVE, drawn
    kShowsShieldDown = 1u << 7,    // the arch's SHIELDS DOWN, drawn
};
struct Box
{
    explicit Box(double (*c)()) : reads(c) {}
    double (*reads)(); // (another one: a test's own box, and a held clock, h2_reads.cpp ClockPin)
    double Now() const { return reads(); }
    bool core = false;  // HUD 2's renderer draws them this frame (the subtitles post instead of drawing)
    bool nnCore = false; // ... and its Neural Net panel the Neural Net's line
    bool page = false;   // HUD 2 draws a docked or a Neural Net page: the top's one speaker alone, in the same drawer (h2_reads.cpp); the
                         // Neural Net's lines too, each in its turn (`waits`)
    uint32_t shows = 0;  // Shows
    bool inChat = false; // the player has the spoken lines among the chat's (space_position 3): the top slot takes none
    uint32_t serial = 0;
    bool hasTop = false;
    Line top;               // the top slot's one speaker
    std::vector<Line> waits; // the Neural Net's lines a page has not shown yet, the next first (Next)
    std::vector<Line> side; // the side chat, oldest first
    bool hasNn = false;
    Said nn;
};
inline Box box{flclock::SpeechSec};

// a character's identifying colour by its name (speaker_colors.tsv; display.cpp SpeakerOwn), set by the Subtitles module
// while it runs; HUD 2 asks it for every name it shows (the owner, 9 Dec: "their identifying colors are kept"). False: none.
// `hostile`: the side it stands on (a colour for each side).
inline bool (*ownColour)(const std::wstring& name, bool hostile, uint32_t& rgb) = nullptr;

// the built reading time (display.cpp's tail): the clip + 1 s, at least 0.3 s a word, at least 1.25 s
inline float LiveSec(float clip, const std::wstring& text)
{
    int words = 0;
    bool in = false;
    for (wchar_t ch : text)
    {
        const bool sp = ch == L' ' || ch == L'\t' || ch == L'\n';
        words += !sp && !in;
        in = !sp;
    }
    float s = clip + 1.0f;
    if (s < 0.3f * static_cast<float>(words))
        s = 0.3f * static_cast<float>(words);
    return s < 1.25f ? 1.25f : s;
}
// had `text`, standing `gone` seconds, its reading time: a Neural Net line that did is never shown a second time
inline bool WasRead(const std::wstring& text, double gone) { return gone >= LiveSec(0, text); }
inline bool Live(const Line& l, double now) { return now < l.start + l.live; }
inline bool Voiced(const Line& l, double now) { return now < l.start + (l.voice >= 0 ? l.voice : l.live); }
// into the side chat, at its foot: in the order said, no line touched by a later one (the maintainer, 21 Dec 2026: "an actual,
// modern scrolling chat"; until then a speaker's new line replaced their older one where that stood), the oldest going past kKept
inline void ToSide(Box& b, const Line& l)
{
    b.side.push_back(l);
    while (b.side.size() > kKept)
        b.side.erase(b.side.begin());
}
// a line said to its end at the top, into the history in the order said: there whole when the player looks back, never in the chat
// as it stands (its reading time was at the top); a typed one that came while no chat stood, too (Arrive)
inline void ToPast(Box& b, Line l)
{
    l.past = true;
    if (const float gone = static_cast<float>(b.Now() - l.start); l.live > gone)
        l.live = gone;
    size_t at = b.side.size();
    while (at > 0 && b.side[at - 1].start > l.start)
        --at;
    b.side.insert(b.side.begin() + static_cast<std::ptrdiff_t>(at), l);
    while (b.side.size() > kKept)
        b.side.erase(b.side.begin());
}
// A TYPED LINE (another player's, the server's, the player's own as the server sends it back, a console's answer: modules\hud\src\
// h2_chatfeed.h). The game's own chat window shows a line for 10 s (docs\game\multiplayer.md: the feed's snapshot): here it is live 4 s at the
// least, and the chat stands 6 s after its last line (edges.tsv quiet_s)
constexpr double kWindowSec = 10;
inline float TypedSec(const std::wstring& text)
{
    const float s = LiveSec(0, text);
    return s < 4.0f ? 4.0f : s;
}
// it came `ago` seconds ago and the chat stands now: at its foot, seen from now on; one the game's window would show no more, into the history
// alone
inline void Arrive(Box& b, Line l, double ago)
{
    l.serial = ++b.serial;
    const bool late = ago >= kWindowSec;
    l.start = b.Now() - (late ? ago : 0);
    late ? ToPast(b, l) : ToSide(b, l);
}
// S10's one rule for a place that holds one speaker (HUD 2's top slot here; the subtitles' own panel in flight and in
// letterboxed scenes, display.cpp Insert): may a new line of class `incoming` take it from a live line of class `shown`?
// Never from a more important one (a lower class); in the same class or a less important one the newer wins (in sync with
// the voice), and the line it displaces goes to the chat's log in full. S10's rules as built (18 Dec 2026): (1) one name,
// one portrait, at most two text rows (the pages' rule; three in HUD 2's drawer, h2_edges_talk.cpp kPageRows); (2) the class from OnComm (subtitles impl.cpp): story (DX_ / scene
// ids) > directed (the game opens a portrait) > chatter; the game's own voices_*.ini Priority and constants.ini
// COMM_CONFLICT_PRIORITY_CUTOFF = -3 are not read; (3) a lower class goes to the log, never replaces; (4) same class: the newer
// wins, the old one fades in place - in the subtitles' panel to the log only while its voice plays or before it was
// readable (a line already read just goes); (6) the same speaker replaces in place. Not built: (5) the displaced line coming
// back while its voice plays on; (7) the portrait following the shown block (the game's comm window, unchecked).
inline bool Takes(int incoming, int shown) { return incoming <= shown; }

// a line posted now (S10): a top-class line takes the top slot unless a higher-class line is live there (then it goes
// to the side chat in full, at once); in the same class (or a lower one) the newer wins and the older, still live, fades
// into the side chat - at its foot, a line said now, for the time it had left; the same speaker going on replaces a line said to its
// end (rule 6: nobody was cut off), which goes into the history as every line does that was done at the top (ToPast); every other
// class goes to the side chat. Returns whose words were not said out at the top
enum Gave : int
{
    kNobody = 0,
    kTheNew,
    kTheOld,
};
// The Neural Net's line leaves the top: what it had was no reading time yet - it waits again, the next, whole; else it was read
inline void NetLeaves(Box& b)
{
    if (Live(b.top, b.Now()) && !WasRead(b.top.text, b.Now() - b.top.start))
        b.waits.insert(b.waits.begin(), b.top);
    b.hasTop = false, b.top = Line();
}
inline Gave Post(Box& b, Line l)
{
    const double now = b.Now();
    l.serial = ++b.serial;
    l.start = now;
    if (l.net) // (it takes the place from no one, and no newer one of its own takes it from it: said later, never unread. One waiting says it once)
    {
        if (b.hasTop && b.top.net && b.top.text == l.text && Live(b.top, now))
            return kNobody;
        for (const Line& w : b.waits)
            if (w.text == l.text)
                return kNobody;
        return b.waits.push_back(l), kNobody;
    }
    if (l.cls > kDirected || (b.inChat && !b.page))
        return ToSide(b, l), b.page ? kTheNew : kNobody; // (no side chat stands on a page)
    if (b.hasTop && b.top.net) // (a speaker is heard now: the Neural Net's line gives way to every one)
        NetLeaves(b);
    Gave gave = kNobody;
    if (b.hasTop)
    {
        const bool live = Live(b.top, now);
        if (live && !Takes(l.cls, b.top.cls))
            return ToSide(b, l), kTheNew;
        if (!live || (b.top.name == l.name && !Voiced(b.top, now)))
            ToPast(b, b.top);
        else
        {
            Line old = b.top;
            const float gone = static_cast<float>(now - old.start);
            old.start = now, old.live -= gone, old.voice = old.voice >= 0 ? (old.voice > gone ? old.voice - gone : 0) : -1;
            ToSide(b, old), gave = kTheOld;
        }
    }
    b.top = l, b.hasTop = true;
    return gave;
}
// A LINE OF THE SUBTITLES' THAT GOES OVER TO HUD 2'S PANEL (a scene ends, skipped or not, while somebody speaks): what becomes of it this frame.
// `seen`: it stood on the screen; `core`: HUD 2 draws who speaks now; `held`: its first frame of the flight is on its way (subsbox::Board::held);
// `gone`: seconds since it began to go over (< 0: it has not); `out`: how long its light takes to go
enum class Over
{
    kStays, // as it stands, or on its way out
    kGoes,  // it begins to go
    kThere, // the panel has it from here
    kBack   // no panel came: the subtitles' again
};
inline Over GoesOver(bool seen, bool core, bool held, double gone, double out)
{
    if (gone >= 0)
        return gone < out ? Over::kStays : core ? Over::kThere : held ? Over::kStays : Over::kBack; // (dark, it waits for the panel)
    return !core && !held ? Over::kStays : seen ? Over::kGoes : core ? Over::kThere : Over::kStays;
}
// ... into the box, `since` seconds after it began to go: what was said meanwhile keeps the place, as if this one had been there before it
inline void PostOver(Box& b, Line l, double since)
{
    const double now = b.Now();
    if (!b.hasTop || b.top.net || !Live(b.top, now) || b.top.start < now - since || !Takes(b.top.cls, l.cls)) // (one that could not have taken it from this one)
    {
        Post(b, l);
        return;
    }
    l.serial = ++b.serial, l.start = now;
    b.top.name == l.name && !Voiced(l, now) ? ToPast(b, l) : ToSide(b, l); // (as Post leaves the one it takes the place of)
}
// the lines of scenes that are gone: `ends(scene)` says whether what is being said in that scene goes at once (scenes.h EndsLine) -
// never a line that was done, which the history keeps
template <class Ends> void EndScenes(Box& b, Ends&& ends)
{
    const double now = b.Now();
    auto goes = [&](const Line& l) { return l.scene && (Live(l, now) || Voiced(l, now)) && ends(l.scene); };
    if (b.hasTop && goes(b.top))
        b.hasTop = false, b.top = Line();
    for (size_t i = 0; i < b.side.size();)
        if (goes(b.side[i]))
            b.side.erase(b.side.begin() + static_cast<std::ptrdiff_t>(i));
        else
            ++i;
}
// a Neural Net line replaces the one before: the game starts a voice only when the last ended (audio.md "The Neural Net queue's step")
inline void PostNn(Box& b, Said s)
{
    s.serial = ++b.serial;
    s.start = b.Now();
    b.nn = s, b.hasNn = true;
}
// each frame: the Neural Net's lines that wait, each for its whole time - at the top of a page once whoever speaks there is done, else in its
// own panel (`nnCore`) once that has said the one before. With neither they wait for whoever takes them (display.cpp TakeBack)
inline void Next(Box& b)
{
    const double now = b.Now();
    if (!b.page && b.hasTop && b.top.net)
        NetLeaves(b);
    if (b.waits.empty())
        return;
    if (b.page && !(b.hasTop && Live(b.top, now)))
    {
        if (b.hasTop && !b.top.net)
            ToPast(b, b.top);
        b.top = b.waits.front(), b.top.start = now, b.hasTop = true;
        b.waits.erase(b.waits.begin());
    }
    else if (!b.page && b.nnCore && !(b.hasNn && now < b.nn.start + b.nn.live))
    {
        Said s;
        s.text = b.waits.front().text, s.severity = b.waits.front().severity, s.live = b.waits.front().live;
        b.waits.erase(b.waits.begin()), PostNn(b, s);
    }
}
// the live line of that serial out of the box, for the subtitles to go on with; false: not there, or said to its end (into the history; the
// Neural Net's: read)
inline bool TakeOut(Box& b, uint32_t serial, Line& out)
{
    for (size_t i = 0; i < b.waits.size(); ++i)
        if (b.waits[i].serial == serial)
            return out = b.waits[i], b.waits.erase(b.waits.begin() + static_cast<std::ptrdiff_t>(i)), true;
    if (!b.hasTop || b.top.serial != serial)
        return false;
    const bool live = Live(b.top, b.Now()) && !(b.top.net && WasRead(b.top.text, b.Now() - b.top.start));
    if (live)
        out = b.top;
    else if (!b.top.net)
        ToPast(b, b.top);
    b.hasTop = false, b.top = Line();
    return live;
}
// the line of that serial, wherever it is in its life, gone without a trace
inline void Drop(Box& b, uint32_t serial)
{
    for (size_t i = b.waits.size(); i-- > 0;)
        if (b.waits[i].serial == serial)
            b.waits.erase(b.waits.begin() + static_cast<std::ptrdiff_t>(i));
    if (b.hasTop && b.top.serial == serial)
        b.hasTop = false, b.top = Line();
}
// a speaker's line of that serial ends now, or with its voice: its drawer shuts by its own time, the history keeps it (the Neural Net's stands
// its time: it is there to be read)
inline void End(Box& b, uint32_t serial, bool withVoice)
{
    if (!b.hasTop || b.top.serial != serial || b.top.net || !Live(b.top, b.Now()))
        return;
    const float gone = static_cast<float>(b.Now() - b.top.start), voice = withVoice && b.top.voice > gone ? b.top.voice : gone;
    b.top.live = voice < b.top.live ? voice : b.top.live;
}
// the Neural Net panel's own line (what waits for a page or for that panel stays)
inline void ClearPanelNn(Box& b) { b.hasNn = false, b.nn = Said(); }
inline void ClearNn(Box& b)
{
    ClearPanelNn(b), b.waits.clear();
    if (b.hasTop && b.top.net)
        b.hasTop = false, b.top = Line();
}
inline void Clear(Box& b) // (not `nn`: ClearNn; nor a line the subtitles lent: HUD 2 going off, they go on with it)
{
    if (!b.top.lent)
        b.hasTop = false, b.top = Line();
    b.side.clear();
}
} // namespace talk
