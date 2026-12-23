// What the story's tutorial boxes say (tutorial_model.h): the file read, the marks resolved, the general rule. Pure.
#include "tutorial_model.h"

#include "unbroken.h"
#include "ui/glyphs.h" // (the buttons' names alone: FromName)
#include "ui/lbmod.h"
#include "ui/presets.h"
#include "str.h"

#include <algorithm>
#include <cwctype>

namespace tutorial
{
namespace
{
bool KnownPart(const std::string& name) { return hudspot::PartOf(name.c_str()) != nullptr; }
// Every phrase the code asks for by its name: a file without one is refused
constexpr const char* kPhrases[] = {"hold", "twice", "press", "and", "choose", "in", "pull", "pulled", "pulled.verb", "held", "doubled", "clicked", "unset.keys", "unset.pad", "missing.keys", "missing.pad", "set.keys", "set.pad", "gone",
                                    "at.top_left", "at.top", "at.top_right", "at.left", "at.middle", "at.right", "at.bottom_left", "at.bottom",
                                    "at.bottom_right", "to.top_left", "to.top", "to.top_right", "to.left", "to.middle", "to.right", "to.bottom_left",
                                    "to.bottom", "to.bottom_right"};
constexpr const char* kStates[] = {"keys", "pad", "hud2", "classic", "docked", "flight", "lever"};
constexpr const char* kAsks[] = {"shown", "rests", "closed", "off", "open", "bound", "held", "toggles"};

std::wstring Wide(const std::string& s) // UTF-8; a byte that is none ends it
{
    std::wstring out;
    for (size_t i = 0; i < s.size();)
    {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const int n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : 0;
        if (!n || i + static_cast<size_t>(n) > s.size())
            return L"";
        unsigned v = n == 1 ? c : n == 2 ? c & 0x1Fu : c & 0x0Fu;
        for (int k = 1; k < n; ++k)
            v = v << 6 | (static_cast<unsigned char>(s[i + static_cast<size_t>(k)]) & 0x3Fu);
        out += static_cast<wchar_t>(v), i += static_cast<size_t>(n);
    }
    return out;
}
std::string Narrow(const std::wstring& s)
{
    std::string o;
    for (const wchar_t c : s)
        o += c < 0x80 ? static_cast<char>(c) : '?';
    return o;
}
std::vector<std::string> Split(const std::string& s, char at)
{
    std::vector<std::string> out(1);
    for (const char c : s)
        c == at ? void(out.emplace_back()) : void(out.back() += c);
    return out;
}
bool IsCommand(const std::string& s) { return s.rfind("USER_", 0) == 0 && s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") == std::string::npos; }
bool IsAction(const std::string& s) { return IsCommand(s) || presets::ActionFromName(s.c_str()) != presets::Action::None; }

struct Mark
{
    std::string kind, name; // "act", "press", "Press", "does", "pad", "menu", "key", "at", "to", "own", "tail"
    int para = 0, sentence = 0; // (own, tail)
    bool cut = false;           // ... only its words from `from` to `to`
    int from = 0, to = 0;
    bool toEnd = true;
};
bool ReadMark(const std::wstring& in, Mark& m)
{
    const std::string s = Narrow(in);
    const size_t colon = s.find(':');
    m = colon == std::string::npos ? Mark{"act", s} : Mark{s.substr(0, colon), s.substr(colon + 1)};
    if (m.kind == "act" || m.kind == "press" || m.kind == "Press" || m.kind == "does")
        return IsAction(m.name);
    if (m.kind == "pad" || m.kind == "menu")
        return glyphs::FromName(m.name.c_str()) != glyphs::COUNT;
    if (m.kind == "own")
    {
        const size_t slash = m.name.find('/'), dot = m.name.substr(0, slash).find('.');
        m.para = atoi(m.name.c_str()), m.sentence = dot == std::string::npos ? 0 : atoi(m.name.c_str() + dot + 1);
        if (slash != std::string::npos)
        {
            const size_t until = m.name.find(':', slash);
            if (until == std::string::npos)
                return false;
            m.cut = true, m.from = atoi(m.name.c_str() + slash + 1), m.toEnd = until + 1 == m.name.size(), m.to = m.toEnd ? 0 : atoi(m.name.c_str() + until + 1);
        }
        return m.para != 0 && (dot == std::string::npos || m.sentence > 0);
    }
    if (m.kind == "tail")
        return (m.para = atoi(m.name.c_str())) > 0;
    return m.kind == "at" || m.kind == "to" ? KnownPart(m.name) : m.kind == "key" && !m.name.empty();
}
// Each piece of a text with marks: words(them) or mark(it). False: a brace that is no mark
template <class F, class M> bool Walk(const std::wstring& s, F words, M mark)
{
    for (size_t at = 0; at < s.size();)
    {
        const size_t open = s.find_first_of(L"{}", at);
        if (open != at)
            words(s.substr(at, open == std::wstring::npos ? open : open - at));
        if (open == std::wstring::npos)
            break;
        const size_t close = s.find(L'}', open);
        Mark m;
        if (s[open] != L'{' || close == std::wstring::npos || !ReadMark(s.substr(open + 1, close - open - 1), m))
            return false;
        mark(m), at = close + 1;
    }
    return true;
}
bool Paired(const std::wstring& s) // ("[" and "]", one pair after the other)
{
    bool open = false;
    for (const wchar_t c : s)
        if (c == L'[' || c == L']')
        {
            if (open == (c == L'['))
                return false;
            open = !open;
        }
    return !open;
}
bool GoodWhen(std::string c)
{
    if (!c.empty() && c[0] == '!')
        c.erase(0, 1);
    const size_t colon = c.find(':');
    if (colon == std::string::npos)
        return std::any_of(std::begin(kStates), std::end(kStates), [&](const char* s) { return c == s; });
    const std::string ask = c.substr(0, colon), of = c.substr(colon + 1);
    return std::any_of(std::begin(kAsks), std::end(kAsks), [&](const char* s) { return ask == s; }) && (ask == "bound" || ask == "held" || ask == "toggles" ? IsAction(of) : KnownPart(of));
}

const std::wstring& Phrase(const Book& b, const std::string& name)
{
    static const std::wstring none;
    const auto it = b.say.find(name);
    return it == b.say.end() ? none : it->second;
}
void Words(Line& l, const std::wstring& s)
{
    if (s.empty())
        return;
    if (!l.empty() && !l.back().Press())
        l.back().text += s;
    else
        l.push_back({s, -1, L""});
}
constexpr const wchar_t* kStay = L"\xA0"; // (a blank no line breaks at)
void Button(Line& l, int glyph, const std::wstring& key)
{
    if (!l.empty() && !l.back().Press() && l.back().text.size() > 1 && l.back().text.back() == L' ') // (it never begins a line alone: it stays by the word before it)
        l.back().text.back() = kStay[0];
    Bit b;
    b.glyph = glyph, b.key = glyph >= 0 ? std::wstring() : key;
    l.push_back(b);
}
bool At(const std::wstring& s, size_t at, const wchar_t* word) // (letters of either case)
{
    for (; *word; ++word, ++at)
        if (at >= s.size() || towlower(s[at]) != towlower(*word))
            return false;
    return true;
}
// The next piece is a paragraph's first (after a list's sign): it begins with a capital
bool Heads(const Line& l) { return l.empty() || (l.size() == 1 && !l[0].Press() && l[0].text == L"\x2022 "); }

// What stands behind a press: the words a key or a mouse button was named with in the game's own sentence, which its picture replaces, and
// whether the sentence after a missing one wants a colon
struct After
{
    bool open = false, key = false, click = false, colon = false; // (key, click: that word is dropped)
};
bool Letter(wchar_t c) { return iswalnum(c) != 0; }
// "act" how to do it, at a list's head or before a dash; "press" that as a verb; "does" the button itself, before a verb of its own
After SayPress(const Book& b, const World& w, const Mark& m, Line& out)
{
    const bool verb = m.kind == "press" || m.kind == "Press", noun = m.kind == "does", head = Heads(out);
    Press p;
    Line l;
    After after;
    after.open = true;
    if (!w.way || !w.way(m.name, w.pad, p))
    {
        // (none: said for where it stands - in place of a verb, in brackets, else as a line's own head)
        const std::wstring last = !out.empty() && !out.back().Press() ? out.back().text : std::wstring();
        const size_t bracket = last.find_last_of(L"()");
        const bool inside = !verb && bracket != std::wstring::npos && last[bracket] == L'(';
        Words(l, Phrase(b, std::string(verb ? "set" : inside ? "missing" : "unset") + (w.pad ? ".pad" : ".keys")));
        if (!verb && !inside && !head && !l.empty())
            l[0].text[0] = static_cast<wchar_t>(towlower(l[0].text[0]));
        after.key = after.click = true, after.colon = !verb && !inside;
    }
    else
    {
        // (a stick's click shows as the stick does, which is also pushed: "press (R) in")
        const bool click = p.glyph == glyphs::L3 || p.glyph == glyphs::R3, mouse = p.key.size() > 2 && p.key.compare(p.key.size() - 2, 2, L"MB") == 0;
        const std::wstring how = noun                ? std::wstring()
                                 : p.how == 1        ? Phrase(b, "hold")
                                 : p.how == 2        ? Phrase(b, "twice")
                                 : p.how == kPulled  ? (verb ? Phrase(b, "pull") : std::wstring())
                                 : verb || click     ? Phrase(b, "press")
                                                     : std::wstring();
        if (p.layer >= 0)
        {
            if (!noun)
                Words(l, Phrase(b, "hold") + kStay);
            Button(l, p.layer, L"");
            Words(l, verb ? L" " + Phrase(b, "and") + L" " : std::wstring(kStay) + L"+" + kStay);
        }
        if (!p.pick.empty())
            Words(l, verb ? Phrase(b, "choose") + L" " + p.pick : p.pick);
        else
        {
            if (!how.empty())
                Words(l, how + kStay);
            Button(l, p.glyph, p.key);
            if (p.how == kPulled)
                Words(l, L" " + Phrase(b, verb ? "pulled.verb" : "pulled"));
            else if (noun && (p.how || click))
                Words(l, L" " + Phrase(b, p.how == 1 ? "held" : p.how == 2 ? "doubled" : "clicked"));
            else if (click && p.how != 2)
                Words(l, kStay + Phrase(b, "in"));
        }
        after.key = p.glyph >= 0 || p.layer >= 0 || mouse, after.click = !mouse;
    }
    if ((m.kind == "Press" || head) && !l.empty() && !l[0].text.empty())
        str::Capitalize(l[0].text);
    for (const Bit& x : l)
        x.Press() ? Button(out, x.glyph, x.key) : Words(out, x.text);
    return after;
}
bool Goes(const std::wstring& s, size_t at, const wchar_t* word) // (that word whole)
{
    const size_t end = at + wcslen(word);
    return At(s, at, word) && (end >= s.size() || !Letter(s[end]));
}
// ... and the words that follow it (blanks alone: it is still the next ones')
void SayAfter(After& after, std::wstring s, Line& out)
{
    const size_t at = s.find_first_not_of(L' ');
    if (after.open && at != std::wstring::npos)
    {
        for (const auto& [word, drop] : {std::pair<const wchar_t*, bool>{L"key", after.key}, {L"click", after.click}})
            if (drop && Goes(s, at, word))
            {
                s.erase(at, wcslen(word)), s.erase(at, at < s.size() && s[at] == L' ');
                break;
            }
        if (after.colon && at < s.size() && Letter(s[at]) && !Goes(s, at, L"or") && !Goes(s, at, L"and"))
        {
            if (!at && !out.empty() && !out.back().text.empty() && out.back().text.back() == L' ')
                out.back().text.insert(out.back().text.size() - 1, 1, L':');
            else
                s.insert(0, 1, L':');
        }
        after = After();
    }
    Words(out, s);
}
// A box's own paragraphs, those that say something, a list's sign at their head the one of ours, one blank between two words
std::vector<std::wstring> OwnOf(const std::wstring& words)
{
    std::vector<std::wstring> out;
    for (std::wstring& s : screens::Unbroken(screens::LinesOf(words)))
        if (!s.empty())
        {
            if (s.size() > 1 && s[0] == L'+' && s[1] == L' ')
                s[0] = L'\x2022';
            s.erase(std::unique(s.begin(), s.end(), [](wchar_t a, wchar_t b) { return a == L' ' && b == L' '; }), s.end());
            out.push_back(std::move(s));
        }
    return out;
}
// What a list's line says from its dash on; vanilla 1.1 broke one line before it, so its next paragraph is that
bool Tail(const std::vector<std::wstring>& own, int para, std::wstring& out)
{
    for (size_t i = static_cast<size_t>(para) - 1, last = i + 1; i <= last && i < own.size(); ++i)
        for (const wchar_t dash : {L'\x2013', L'\x2014', L'-'})
        {
            const std::wstring sign = {L' ', dash, L' '}, s = L" " + own[i];
            if (const size_t at = s.find(sign); at != std::wstring::npos && (i < last || at == 0))
                return out = s.substr(at + 1), out.size() > 2;
        }
    return false;
}
// The words `from` to `to` of `s` (tutorial_model.h), a list's sign none of them, a stop after the last one gone; false: not so many
bool Cut(const Mark& m, std::wstring& s)
{
    std::vector<std::pair<size_t, size_t>> words; // (each: where it begins, how long it is)
    for (size_t at = s.rfind(L"\x2022 ", 0) == 0 ? 2 : 0; at < s.size();)
    {
        const size_t end = std::min(s.size(), s.find(L' ', at));
        if (end > at)
            words.push_back({at, end - at});
        at = end + 1;
    }
    const int n = static_cast<int>(words.size()), from = m.from < 0 ? n + m.from : m.from, to = m.toEnd ? n : m.to < 0 ? n + m.to : m.to;
    if (from < 0 || from >= to || to > n)
        return false;
    const auto [at, len] = words[static_cast<size_t>(to) - 1];
    const size_t first = words[static_cast<size_t>(from)].first;
    s = s.substr(first, at + len - first);
    while (!m.toEnd && !s.empty() && wcschr(L",;.", s.back()))
        s.pop_back();
    return !s.empty();
}
// ... what a mark takes of them; false: the box has no such one
bool Own(const std::vector<std::wstring>& own, const Mark& m, std::wstring& out)
{
    if (m.kind == "tail")
        return Tail(own, m.para, out);
    const int n = static_cast<int>(own.size()), i = m.para > 0 ? m.para - 1 : n + m.para;
    if (i < 0 || i >= n)
        return false;
    out = own[static_cast<size_t>(i)];
    if (!m.sentence)
        return !m.cut || Cut(m, out);
    size_t from = 0;
    for (int k = 1;; ++k)
    {
        size_t end = out.find(L". ", from);
        const bool last = end == std::wstring::npos;
        end = last ? out.size() : end + 1;
        if (k == m.sentence)
            return out = out.substr(from, end - from), !out.empty() && (!m.cut || Cut(m, out));
        if (last)
            return false;
        from = out.find_first_not_of(L' ', end);
        if (from == std::wstring::npos)
            return false;
    }
}
Line Resolve(const Book& b, const std::wstring& text, const std::vector<std::wstring>& own, const World& w, bool& ok)
{
    Line out, before; // (`before`: as it stood where "[" begins words that go with a place)
    bool lost = false;
    After after;
    (void)Walk(
        text,
        [&](const std::wstring& s) {
            for (size_t at = 0; at < s.size();)
            {
                const size_t end = std::min(s.size(), s.find_first_of(L"[]", at));
                if (end > at)
                    SayAfter(after, s.substr(at, end - at), out);
                if (end < s.size() && s[end] == L'[')
                    before = out, lost = false;
                else if (end < s.size() && lost)
                    out = before;
                at = end + 1;
            }
        },
        [&](const Mark& m) {
            if (m.kind == "own" || m.kind == "tail")
            {
                std::wstring is;
                ok = Own(own, m, is) && ok, SayAfter(after, is, out);
            }
            else if (m.kind == "at" || m.kind == "to")
            {
                const Part p = w.part ? w.part(m.name) : Part();
                if (p.placed && p.seen != Seen::None)
                    Words(out, Phrase(b, m.kind + "." + PlaceOf(p.x, p.y)));
                else if (lost = true; !out.empty() && !out.back().text.empty() && out.back().text.back() == L' ') // (no place to say: nor the blank before it)
                    out.back().text.pop_back();
            }
            else if (m.kind == "key")
                Button(out, -1, Wide(m.name));
            else if (m.kind == "pad" || m.kind == "menu")
            {
                const int id = glyphs::FromName(m.name.c_str());
                Button(out, m.kind == "menu" && w.menu ? w.menu(id) : id, L"");
            }
            else
                after = SayPress(b, w, m, out);
        });
    out.erase(std::remove_if(out.begin(), out.end(), [](const Bit& x) { return !x.Press() && x.text.empty(); }), out.end());
    return out;
}
bool Holds(const std::string& cond, const World& w)
{
    const bool no = cond[0] == '!';
    const std::string c = cond.substr(no ? 1 : 0);
    const size_t colon = c.find(':');
    bool is = false;
    if (colon == std::string::npos)
        is = c == "keys" ? !w.pad : c == "pad" ? w.pad : c == "hud2" ? w.hud2 : c == "classic" ? !w.hud2 : c == "docked" ? w.docked : c == "flight" ? !w.docked : w.lever;
    else if (const std::string ask = c.substr(0, colon), of = c.substr(colon + 1); ask == "bound" || ask == "held" || ask == "toggles")
    {
        Press p;
        is = w.way && w.way(of, w.pad, p) && (ask == "bound" || (ask == "toggles" ? p.toggles : p.how == 1 || p.how == kPulled));
    }
    else
    {
        const Part p = w.part ? w.part(of) : Part();
        is = ask == "open" ? p.seen >= Seen::Rests : p.seen == (ask == "shown" ? Seen::Shown : ask == "rests" ? Seen::Rests : ask == "closed" ? Seen::Closed : Seen::None);
    }
    return is != no;
}

// ---- the general rule
constexpr struct
{
    const wchar_t* word;
    int vk;
} kNamedKeys[] = {{L"spacebar", 0x20}, {L"space bar", 0x20}, {L"tab", 0x09}, {L"enter", 0x0D}, {L"backspace", 0x08}, {L"escape", 0x1B}, {L"esc", 0x1B}};
// A key's name at `at`: how long it is, the key and what is held with it; 0: none. A letter alone is one only as a capital, and "A" and "I",
// words of their own, never are
size_t KeyAt(const std::wstring& s, size_t at, int& vk, unsigned& mods)
{
    const size_t from = at;
    mods = 0;
    if (at && Letter(s[at - 1]))
        return 0;
    for (const auto& [word, bit] : {std::pair<const wchar_t*, unsigned>{L"shift", 1u}, {L"ctrl", 4u}, {L"control", 4u}, {L"alt", 0x10u}})
        if (const size_t n = wcslen(word); At(s, at, word) && at + n + 1 < s.size() && (s[at + n] == L'-' || s[at + n] == L'+'))
            mods |= bit, at += n + 1;
    size_t end = 0;
    for (const auto& k : kNamedKeys)
        if (!end && At(s, at, k.word))
            vk = k.vk, end = at + wcslen(k.word);
    if (!end && at < s.size() && s[at] == L'F' && at + 1 < s.size() && s[at + 1] >= L'1' && s[at + 1] <= L'9')
    {
        int n = s[at + 1] - L'0';
        end = at + 2;
        if (end < s.size() && s[end] >= L'0' && s[end] <= L'9')
            n = 10 * n + (s[end++] - L'0');
        if (n > 12)
            return 0;
        vk = 0x70 + n - 1;
    }
    if (!end && at < s.size() && s[at] >= L'A' && s[at] <= L'Z' && (mods || (s[at] != L'A' && s[at] != L'I')))
        vk = s[at], end = at + 1;
    return end && (end == s.size() || !Letter(s[end])) ? end - from : 0;
}
// ... and that the sentence means a key by it: "N key", "press F1", "default key F8", "default key is F6", or a list's line that begins with it
// ("+ Shift-W or ...", "B - ..."): anywhere else a letter is a letter
bool MeansKey(const std::wstring& s, size_t at, size_t n)
{
    const size_t end = at + n;
    if (At(s, end, L" key") && !(end + 4 < s.size() && Letter(s[end + 4]) && towlower(s[end + 4]) != L's'))
        return true;
    for (const wchar_t* before : {L"press ", L"pressing ", L"default key ", L"default key is ", L"default key: "})
        if (const size_t k = wcslen(before); at >= k && At(s, at - k, before) && (at == k || !Letter(s[at - k - 1])))
            return true;
    size_t head = 0;
    while (head < at && !Letter(s[head]) && s[head] != L'(')
        ++head;
    return head == at && at > 0 && (At(s, end, L" or ") || At(s, end, L" - ") || At(s, end, L" \x2013 ") || At(s, end, L" \x2014 "));
}
} // namespace

bool PadWay(const bindings::Layout& l, bool docked, bool layerRuns, const std::string& name, Press& out)
{
    using presets::Action;
    out = {};
    std::vector<Action> does; // (the closest first; a button may have the game's command itself: bindings.h)
    if (IsCommand(name))
    {
        for (int i = 0; presets::ActionOf(name.c_str(), i) != Action::None; ++i)
            does.push_back(presets::ActionOf(name.c_str(), i));
        does.push_back(bindings::KeyCommand(name));
    }
    else
        does.push_back(presets::ActionFromName(name.c_str()));
    if (does[0] == Action::Fire)
        does.push_back(Action::FireGroup1); // (one trigger a group: weapon_groups)
    if (docked && (does[0] == Action::Hub || does[0] == Action::Pause)) // (a room's buttons are nobody's to bind)
        return out.glyph = does[0] == Action::Hub ? glyphs::VIEW : glyphs::MENU, true;
    const presets::Table& flight = l.binds[bindings::Flight].table;
    glyphs::Id b = glyphs::COUNT, with = glyphs::COUNT;
    for (const Action a : does)
        if (int how = 0; a != Action::None && presets::Find(flight, a, b, how))
        {
            // (the triggers as the lever: what else they have runs at their full pull, whatever its slot)
            const bool pulled = presets::Lever(flight) && (b == glyphs::RT || b == glyphs::LT) && a != Action::Throttle;
            return out.glyph = b, out.how = pulled ? kPulled : how, out.toggles = presets::CanToggle(a) && l.toggle[static_cast<int>(a)], true;
        }
    if (int how = 0; !presets::Find(flight, Action::ActionWheel, with, how))
        return false;
    for (const Action a : does)
        if (int how = 0; a != Action::None && presets::Find(l.binds[bindings::Layer].table, a, b, how) && b != with)
        {
            out.layer = with;
            if (layerRuns)
                return out.glyph = b, out.how = how, true;
            const lbmod::ActRow* const row = lbmod::RowOf(a);
            return row && (out.pick = row->word, true);
        }
    return false;
}

std::string PlaceOf(float x, float y)
{
    static const char* const kAt[3][3] = {{"top_left", "top", "top_right"}, {"left", "middle", "right"}, {"bottom_left", "bottom", "bottom_right"}};
    const auto third = [](float v) { return v < 1.0f / 3 ? 0 : v > 2.0f / 3 ? 2 : 1; };
    return kAt[third(y)][third(x)];
}

uint64_t Hash(const std::wstring& words)
{
    uint64_t h = 0xCBF29CE484222325ull;
    for (const wchar_t c : words)
    {
        if (c <= 0x20 || c == 0xA0 || (c >= 0x2000 && c <= 0x200B) || c == 0x3000)
            continue;
        for (const unsigned b : {static_cast<unsigned>(c) & 0xFFu, static_cast<unsigned>(c) >> 8 & 0xFFu})
            h = (h ^ b) * 0x100000001B3ull;
    }
    return h;
}

Book Parse(const std::string& utf8)
{
    Book b;
    int n = 0;
    const auto refuse = [&](const std::string& why) {
        Book none;
        none.error = "line " + std::to_string(n) + ": " + why;
        return none;
    };
    size_t at = utf8.rfind("\xEF\xBB\xBF", 0) == 0 ? 3 : 0;
    while (at < utf8.size())
    {
        const size_t end = std::min(utf8.size(), utf8.find('\n', at));
        std::string line = utf8.substr(at, end - at);
        at = end + 1, ++n;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> f = Split(line, '\t');
        f.resize(3);
        const std::wstring words = Wide(f[2]);
        if (words.empty() && !f[2].empty())
            return refuse("not UTF-8");
        if (f[0] == "say")
        {
            if (words.empty() || !b.say.emplace(f[1], words).second)
                return refuse("a phrase with no words, or said twice: " + f[1]);
        }
        else if (f[0] == "box")
        {
            Box x;
            x.ids = f[1];
            for (const std::string& p : Split(f[2], ','))
            {
                if (p.size() != 16 || p.find_first_not_of("0123456789abcdef") != std::string::npos)
                    return refuse("no fingerprint: " + p);
                const uint64_t print = std::stoull(p, nullptr, 16);
                for (const Box& o : b.boxes)
                    if (std::find(o.prints.begin(), o.prints.end(), print) != o.prints.end())
                        return refuse("a fingerprint twice: " + p);
                x.prints.push_back(print);
            }
            b.boxes.push_back(x);
        }
        else if (f[0] == "line")
        {
            Row r;
            if (b.boxes.empty())
                return refuse("a line before its box");
            for (const std::string& c : Split(f[1], ' '))
            {
                if (c == "else" && r.when.empty() && !b.boxes.back().rows.empty())
                    r.chained = true;
                else if (c != "-" && !GoodWhen(c))
                    return refuse("no such condition: " + c);
                else if (c != "-")
                    r.when.push_back(c);
            }
            r.text = words;
            if ((!Walk(words, [](const std::wstring&) {}, [](const Mark&) {}) || !Paired(words)))
                return refuse("a mark nobody knows");
            b.boxes.back().rows.push_back(r);
        }
        else
            return refuse("neither say, box nor line");
    }
    for (const char* p : kPhrases)
        if (b.say.find(p) == b.say.end())
            return refuse(std::string("no phrase ") + p);
    return b;
}

const Box* Find(const Book& b, const std::wstring& words)
{
    const uint64_t h = Hash(words);
    for (const Box& x : b.boxes)
        if (std::find(x.prints.begin(), x.prints.end(), h) != x.prints.end())
            return &x;
    return nullptr;
}

bool Say(const Book& b, const std::wstring& words, const World& w, std::vector<Line>& out)
{
    out.clear();
    const Box* const x = Find(b, words);
    if (!x)
        return false;
    const std::vector<std::wstring> own = OwnOf(words);
    bool said = false, ok = true; // (`said`: a line of the chain that runs)
    for (const Row& r : x->rows)
    {
        if (!r.chained)
            said = false;
        if (said || !std::all_of(r.when.begin(), r.when.end(), [&](const std::string& c) { return Holds(c, w); }))
            continue;
        said = true, out.push_back(Resolve(b, r.text, own, w, ok));
    }
    while (!out.empty() && out.back().empty())
        out.pop_back();
    return ok && !out.empty();
}

void General(const Book& b, const std::wstring& words, const World& w, std::vector<Line>& out)
{
    out.clear();
    for (const std::wstring& s : screens::Unbroken(screens::LinesOf(words)))
    {
        Line l;
        size_t done = 0;
        for (size_t at = 0; at < s.size(); ++at)
        {
            int vk = 0;
            unsigned mods = 0;
            const size_t n = KeyAt(s, at, vk, mods);
            if (!n || !MeansKey(s, at, n))
                continue;
            const std::string command = w.command ? w.command(vk, mods) : std::string();
            Press p;
            if (command.empty() || !w.way)
                continue;
            Words(l, s.substr(done, at - done)), done = at + n;
            if ((w.pad && w.way(command, true, p) && p.pick.empty()) || w.way(command, false, p)) // (no button of the pad's does it: its key still does)
            {
                World now = w;
                now.pad = p.glyph >= 0;
                if (SayPress(b, now, Mark{"does", command}, l).key && At(s, done, L" key") && !(done + 4 < s.size() && Letter(s[done + 4]))) // (a button is no key)
                    done += 4;
            }
            else // (on no key any more: the game's own words, and that they hold no more)
            {
                if (At(s, done, L" key"))
                    done += 4;
                Words(l, s.substr(at, done - at) + L" " + Phrase(b, "gone"));
            }
            at = done - 1;
        }
        Words(l, s.substr(done));
        out.push_back(l);
    }
}

std::wstring Plain(const Book& b, const Line& l, const std::string& family)
{
    std::wstring s;
    for (const Bit& x : l)
    {
        if (!x.Press())
        {
            const std::wstring button = L" button";
            if (Goes(x.text, 0, L" click") && s.size() > button.size() && s.compare(s.size() - button.size(), button.size(), button) == 0) // ("left mouse click")
                s.erase(s.size() - button.size());
            for (const wchar_t c : x.text)
                s += c == 0xA0 ? L' ' : c;
            continue;
        }
        const std::string name = x.glyph >= 0 ? std::string("pad.") + glyphs::Name(static_cast<glyphs::Id>(x.glyph)) : "key." + Narrow(x.key);
        const std::wstring& own = Phrase(b, name + "." + family);
        const std::wstring& any = own.empty() ? Phrase(b, name) : own;
        const bool head = s.empty() || s == L"\x2022 ";
        s += !any.empty() ? any : x.glyph >= 0 ? Wide(glyphs::Name(static_cast<glyphs::Id>(x.glyph))) : x.key;
        if (head) // (a paragraph's first letter)
        {
            const size_t at = s.size() > 2 && s[0] == L'\x2022' ? 2 : 0;
            std::wstring words = s.substr(at);
            str::Capitalize(words), s.replace(at, std::wstring::npos, words);
        }
    }
    return s;
}
} // namespace tutorial
