// A question of the game's as a window (docs\design\hud2_skin.md 6.2; h2\h2_winask.cpp draws it): one row a box (kSays) - its words and its
// look; which it is, the answer the focus starts on and the one Esc gives are core's, for both HUDs (core\game\screens\question_rules.h). What
// a class of the game's calls its controls is one row in core\game\screens\dialog_screen.cpp, and a window that is in neither is drawn all the
// same, from its controls alone (h2_menus_caught.cpp). Pure (no game include): the
// facts in, h2\h2_window.h's description out, so every box that asks has one look and one place to change it. Who reads the game's
// box and presses its buttons: h2_ask.cpp.
// The keys, one rule for all of them (the maintainer, 14 Nov and 19 Dec 2026): the arrows and the D-pad move a focus that is seen, Enter and A
// give the answer in focus, Esc and B the one that changes nothing, a click the one it is on.
#pragma once
#include "game/screens/question_rules.h"
#include "game/screens/tutorial_model.h"
#include "h2/h2_model.h" // (the window's description and its buttons' names)

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <string>
#include <string_view>
#include <vector>

namespace h2askfill
{
constexpr const char* kId = "ask";
constexpr int kAnswersMost = 4;
// A question of ours that HUD 2 did not draw is answered as Esc would: nobody could answer it, and what it asks about goes on. One with a
// single answer only tells something, and what nobody saw is not read: no answer is given, its asker still has it to say
constexpr bool EscAnswersUndrawn(int answers) { return answers > 1; }

// ---- the boxes: which is which, the answer the focus starts on and the one Esc gives (question_rules.h); here what HUD 2 says and shows of each
using namespace questionrules;
struct BoxSays
{
    int box;
    const wchar_t* title;                // null: the game's own words
    const wchar_t* line;                 // under it, only what is lost; null: the save's name (kDelete), else none
    const wchar_t* words[kAnswersMost];  // its answers, a word or two each (the maintainer, 20 Dec 2026, OW 2358); null: the game's
    bool risk;                           // progress can be lost: the amber line; red stays with hostility
    bool live;                           // the world runs on under it
};
inline constexpr BoxSays kSays[] = {
    {kQuit, L"QUIT TO MAIN MENU?", L"Unsaved progress will be lost.", {L"QUIT", L"CANCEL"}, true, false},
    {kDelete, L"DELETE SAVE?", nullptr, {L"DELETE", L"CANCEL"}, true, false},
    {kOverwrite, L"OVERWRITE SAVE?", nullptr, {L"OVERWRITE", L"CANCEL"}, true, false},
    {kLeave, L"LEAVE SERVER?", nullptr, {L"LEAVE", L"CANCEL"}, false, false},
    {kExitMenu, L"EXIT GAME?", nullptr, {L"EXIT", L"CANCEL"}, false, false},
    {kExitGame, L"EXIT GAME?", L"Unsaved progress will be lost.", {L"EXIT", L"CANCEL"}, true, false},
    {kPassword, L"SERVER PASSWORD", L"Capital and small letters count.", {L"CONNECT", L"CANCEL"}, false, false},
    {kMission, nullptr, nullptr, {}, false, true},
    {kDemand, nullptr, nullptr, {}, false, true},
};
// A box with no row says the game's own words
inline const BoxSays& SaysOf(int box)
{
    static constexpr BoxSays kPlain = {-1, nullptr, nullptr, {}, false, false};
    for (const BoxSays& s : kSays)
        if (s.box == box)
            return s;
    return kPlain;
}
// ---- the question that stands
struct Answer
{
    std::string id;    // the game's own button
    std::wstring word;
    int pad = -1;      // the pad button that gives it wherever the focus is (glyphs.h Id): a box over a flight, whose D-pad is the ship's
    h2::Binding key, also; // what its plate shows (Keys)
};
struct Question
{
    std::wstring title;
    std::vector<h2::WinText> who; // who asks, a line each over the words
    std::vector<std::wstring> paras;
    // what is said in place of `paras` for the player who reads it (the story's tutorial boxes: core\game\screens\tutorial_screen.h), what else it
    // said or may say while the box stands (Window::alike). `paras` stay what the box is (Asked): another key bound asks nothing new
    std::vector<h2::WinPara> words;
    std::vector<h2::WinWords> alike;
    std::vector<std::pair<std::wstring, std::wstring>> terms; // what an offer says of itself, a name and a value each (TermsApart)
    std::vector<Answer> answers; // in the order they stand, the first at the left
    float left = -1, whole = 0;  // the seconds it still waits, of how many (below 0: it waits for ever)
    bool live = false, risk = false;
    int lit = -1, esc = -1;      // the answer in focus, the one Esc gives; -1 none
    int many = 0, most = 0;      // how many, of how many (h2_ask.h Own::many); `most` up to 1: not asked
    std::wstring manyWord, ofWord;
    int typed = -1;              // the letters in its field, each shown as a star; below 0: it has none
    bool high = false;           // at the screen's top: the on-screen keyboard takes its lower half
    int first = 0;               // the line of its words at their top, where the screen has no room for all of them
    h2::Binding read;    // ... what turns them, said while it does: the pad's right stick, Page Down
};
// The pad's way to the letters: one answer more, before the box's own, which opens the on-screen keyboard
constexpr const char *kTypes = "type", *kReads = "read"; // (the second: no answer, what turns long words; after the answers)
inline void AddTypes(Question& q)
{
    Answer a;
    a.id = kTypes, a.word = L"TYPE";
    q.answers.insert(q.answers.begin(), a), q.lit = 0, q.esc += q.esc >= 0, q.high = true;
}
// What the box asks, as one text: its title, its words, its answers. The game puts another question into the box that stands (the bar's
// information, once accepted, becomes its answer in the same window): another text is another box to the player, whose presses begin anew.
// Not in it: what changes while one question stands - the time left, the letters typed, how many, the focus, who asks (read a moment later)
inline std::wstring Asked(const Question& q)
{
    std::wstring s = q.title;
    for (const std::wstring& p : q.paras)
        s += L'\n' + p;
    for (const auto& [name, value] : q.terms)
        s += L'\n' + name + L'\t' + value;
    for (const Answer& a : q.answers)
        s += L'\v' + std::wstring(a.id.begin(), a.id.end()) + L'\t' + a.word;
    return s;
}
// An offer's terms out of its words: its first lines of the form "Difficulty : 1", each a short name and a figure round its only ':'
// (the install's own words). The first line of another form ends them; with nothing but such lines they stay words
inline void TermsApart(Question& q)
{
    constexpr size_t kMost = 24;
    const auto trim = [](std::wstring s) {
        while (!s.empty() && s.back() == L' ')
            s.pop_back();
        s.erase(0, std::min(s.size(), s.find_first_not_of(L' ')));
        return s;
    };
    size_t n = 0;
    std::vector<std::pair<std::wstring, std::wstring>> terms;
    for (; n < q.paras.size(); ++n)
    {
        const std::wstring& s = q.paras[n];
        const size_t colon = s.find(L':');
        if (colon == std::wstring::npos || s.find(L':', colon + 1) != std::wstring::npos)
            break;
        const std::wstring name = trim(s.substr(0, colon)), value = trim(s.substr(colon + 1));
        const size_t figure = value.find_first_of(L"0123456789");
        if (name.empty() || figure > 1 || name.size() > kMost || value.size() > kMost) // (a value is a figure, with a currency's sign before it at most: "He said: go to ..." is a sentence)
            break;
        terms.push_back({name, value});
    }
    if (terms.empty() || n == q.paras.size())
        return;
    while (n + 1 < q.paras.size() && q.paras[n].empty())
        ++n;
    q.terms = std::move(terms), q.paras.erase(q.paras.begin(), q.paras.begin() + static_cast<std::ptrdiff_t>(n));
}
// The line at the top of long words for their bar held at `y`: `bands` of them from its `top` to its `foot`, the last at the foot and past it
inline int LineAt(float y, float top, float foot, int bands) { return foot > top && bands > 0 ? std::clamp(static_cast<int>((y - top) / (foot - top) * static_cast<float>(bands)), 0, bands - 1) : 0; }
// The number after `by` steps; a large one goes on by more at a time
inline int StepMany(int many, int most, int by) { return std::clamp(many + by * std::max(1, most / 100), 1, std::max(1, most)); }
// Its row's words and focus laid over what the game's box says (title, paras, the answers' words already in `q`); `name`: the save's, if read
inline void Dress(Question& q, int box, const std::wstring& name)
{
    constexpr size_t kTitleMost = 48; // the game's own one line as the title; a longer one is read, not shouted
    const BoxSays& r = SaysOf(box);
    if (r.title)
        q.title = r.title, q.paras = r.line ? std::vector<std::wstring>{r.line} : !name.empty() ? std::vector<std::wstring>{name} : std::vector<std::wstring>();
    else if (q.title.empty() && q.paras.size() == 1 && q.paras[0].size() <= kTitleMost)
        q.title = q.paras[0], q.paras.clear();
    const int n = static_cast<int>(q.answers.size());
    for (int i = 0; i < n && i < kAnswersMost; ++i)
        if (r.words[i])
            q.answers[static_cast<size_t>(i)].word = r.words[i];
    std::vector<const char*> buttons;
    for (const Answer& o : q.answers)
        buttons.push_back(o.id.c_str());
    const Hands h = HandsOf(box, buttons);
    q.lit = h.first, q.esc = h.esc, q.risk = r.risk, q.live = r.live;
}

// ---- the answers' buttons
enum class Step
{
    Left,
    Right,
    Up,
    Down
};
// The focus after an arrow: left and right to their ends, up and down round them all (of two: the other one, as they stand in one row)
inline int StepFocus(int lit, int n, Step s)
{
    if (n <= 0)
        return -1;
    const int i = std::clamp(lit, 0, n - 1);
    return s == Step::Left ? std::max(0, i - 1) : s == Step::Right ? std::min(n - 1, i + 1) : (i + (s == Step::Up ? n - 1 : 1)) % n;
}
struct Marks // the buttons' names for the device in use
{
    bool pad = false;
    int a = 0, b = 0, x = 0; // glyphs.h
    std::wstring enter, esc;
};
// What each answer's plate shows, one rule for every box (the maintainer, 20 Dec 2026, OW 2428: "I saw the abort mission prompt confirm with...
// dpad left?"): only the buttons that give it - A (Enter) on the answer in hand, B (Esc) on the one that changes nothing, both on that one
// while it is in hand, X on the middle one of three (Third). What only moves the hand, the D-pad, is no answer's sign: an answer no button gives now shows none. A box whose
// answers have pad buttons of their own shows those
inline void Keys(Question& q, const Marks& k)
{
    const bool own = std::any_of(q.answers.begin(), q.answers.end(), [](const Answer& a) { return a.pad >= 0; });
    for (int i = 0; i < static_cast<int>(q.answers.size()); ++i)
    {
        Answer& a = q.answers[static_cast<size_t>(i)];
        a.key = a.also = h2::Binding();
        for (h2::Binding* b : {&a.key, &a.also})
            b->glyph.SetNone(), b->key.SetNone();
        if (k.pad && own)
        {
            if (a.pad >= 0)
                a.key.glyph.Set(a.pad);
            continue;
        }
        const bool gives[] = {i == q.lit, i == q.esc, k.pad && i == Third(q.answers.size(), q.esc)};
        const int glyph[] = {k.a, k.b, k.x};
        const std::wstring key[] = {k.enter, k.esc, L""};
        h2::Binding* at = &a.key;
        for (int b = 0; b < 3; ++b)
            if (gives[b])
                (k.pad ? at->glyph.Set(glyph[b]) : at->key.Set(key[b])), at = &a.also;
    }
    if (k.pad && own)
        q.lit = -1; // (no focus the D-pad could move)
}

// ---- the tutorial's words
// A box's lines as paragraphs, the buttons among their letters (WinPara::keys)
inline std::vector<h2::WinPara> WordsOf(const std::vector<tutorial::Line>& lines)
{
    std::vector<h2::WinPara> out;
    for (const tutorial::Line& l : lines)
    {
        h2::WinPara p;
        for (const tutorial::Bit& b : l)
        {
            if (!b.Press())
            {
                p.text.s += b.text;
                continue;
            }
            h2::Binding k;
            k.glyph.SetNone(), k.key.SetNone();
            b.glyph >= 0 ? k.glyph.Set(b.glyph) : k.key.Set(b.key);
            p.text.s += static_cast<wchar_t>(h2::kKeyMark + p.keys.size()), p.keys.push_back(k);
        }
        out.push_back(std::move(p));
    }
    return out;
}

// ---- as a window
// (a second that has begun counts whole: 20 at its first moment, 1 in its last, never 0 while it can still be answered)
inline std::wstring Seconds(float s)
{
    const int n = std::max(1, static_cast<int>(std::ceil(s)));
    return std::to_wstring(n) + (n == 1 ? L" SECOND" : L" SECONDS");
}
// `own`: which of the windows drawn it is (what a piece under the mouse is told by: h2::WinSubject)
inline h2::Window Describe(const Question& q, int own)
{
    h2::Window w;
    w.id = kId, w.title.s = q.title, w.top = true, w.live = q.live, w.risk = q.risk, w.first = q.first;
    if (q.high)
        w.ay = 0;
    for (const h2::WinText& t : q.who)
        w.paras.push_back({t, false});
    if (!q.who.empty() && !q.paras.empty()) // (a line clear between who asks and what is asked)
        w.paras.push_back({{L"", h2::kToneWord}, false});
    if (q.words.empty())
        for (const std::wstring& s : q.paras)
            w.paras.push_back({{s, h2::kToneWord}, false});
    w.paras.insert(w.paras.end(), q.words.begin(), q.words.end()), w.alike = q.alike;
    auto pane = [&](int kind) {
        h2::WinPane p;
        p.kind = kind, w.panes.push_back(p);
    };
    if (!w.paras.empty() || q.answers.empty()) // (one pane at the least: its frame is the window's own, h2_winask.cpp Asks)
        pane(h2::kPaneText);
    for (const auto& [name, value] : q.terms)
    {
        h2::WinStat t;
        t.label = name, t.value = {value, h2::kToneWord}, t.share = -1;
        w.facts.push_back(t);
    }
    if (!q.terms.empty())
        pane(h2::kPaneFacts);
    if (q.left >= 0 && q.whole > 0)
    {
        h2::WinStat t;
        t.label = L"TIME LEFT", t.value.s = Seconds(std::min(q.left, q.whole)), t.widest = Seconds(q.whole);
        t.share = std::min(1.0f, q.left / q.whole);
        w.facts.push_back(t), pane(h2::kPaneFacts);
    }
    if (q.most > 1)
    {
        h2::WinStat t;
        const std::wstring of = L"  " + q.ofWord + L" " + std::to_wstring(q.most);
        t.label = q.manyWord, t.value = {std::to_wstring(q.many) + of, h2::kToneWord}, t.widest = std::to_wstring(q.most) + of;
        t.share = static_cast<float>(q.many) / static_cast<float>(q.most);
        w.facts.push_back(t), pane(h2::kPaneFacts);
    }
    if (q.typed >= 0)
    {
        constexpr int kStars = 24; // (the last of a longer one; the box as wide from the first letter on)
        h2::WinStat t;
        t.label = L"PASSWORD", t.value = {std::wstring(static_cast<size_t>(std::min(q.typed, kStars)), L'*') + L"_", h2::kToneWord}, t.widest = std::wstring(kStars, L'*') + L"_";
        w.facts.push_back(t), pane(h2::kPaneFacts);
    }
    for (const Answer& a : q.answers)
        w.acts.push_back({a.id, a.word, a.key, false, false, a.also});
    if (q.read.glyph.Has() || q.read.key.Has())
        w.acts.push_back({kReads, L"SCROLL", q.read, false});
    if (!w.acts.empty())
        pane(h2::kPaneActs);
    if (q.lit >= 0 && q.lit < static_cast<int>(q.answers.size()))
        w.pointed = h2::WinSubject({own, h2::kPartAct, 0, q.lit});
    return w;
}
} // namespace h2askfill
