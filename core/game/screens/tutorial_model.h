// FLvibed - what the story's tutorial boxes say, pure (the maintainer, 22 Dec 2026, OWNER_WORDS 22:14-22:17: the keys the player has
// bound, the controller's buttons while it is in use, the places things have on the HUD that stands, all of it live). The words are data:
// modules\hud\data\tutorial.tsv, a box known by the fingerprint of the game's own words (Hash), and what of those is still true comes out of
// the box itself ({own:...}, {tail:...}): no sentence of the game's stands in the repository
// (the test holds the table to it), and another edition's box is one more fingerprint on its line. A box the table does not know - a mod's,
// another language's - goes through the general rule: a default key named as a key becomes the player's own, everything else stays word for word (General).
// The file's lines, tab apart:
//   say <name> <words>            a phrase the code puts in: a place, HOLD, what stands for an action with no key (kPhrases)
//   box <ids> <fingerprints>      a box: the game's text id (for the reader), its editions' fingerprints, comma apart
//   line <when> <words>           a paragraph of it (none: a blank line), said while every word of <when> holds ("-": always):
//                                 keys, pad, hud2, classic, docked, flight, lever, bound:<action>, toggles:<action> (one press on, one off), held:<action> (held down,
//                                 or a trigger at its full pull), and of a part (ui\hudspot.h Seen)
//                                 shown: rests: closed: off: open: (shown or rests), each with ! for not; "else" first: only where no line of
//                                 its chain was said
// Marks in the words: {USER_CRUISE} the command's key, or the button that does it; {act:context} a pad's own action (presets.h ActionName);
// {press:...} the same as a verb ("press [A]", "hold [B]"), {Press:...} at a sentence's head, {does:...} the
// button itself before a verb ("[Y] (held down) selects"), the game's "key" or "click" after any of them gone where it is none; {pad:LB}, {menu:A} a pad's button whatever is
// bound (the menus': confirm_button), {key:LMB} a key or a mouse's button likewise; {at:targets} where that part of the HUD stands ("at the
// bottom left"), {to:targets} the way there; [ {at:targets} of your screen] words that go with the place: none known, none of them;
// {own:3} the box's own third paragraph (blank lines not counted, a sentence broken by hand whole again: unbroken.h), {own:-1} its last,
// {own:1.2} the second sentence of its first, {own:1.2/3:7} of that the words from the third to the seventh, counted from 0, the end left out
// (none: to its end; below 0: from the back), a list's sign no word of it; {tail:3} what a list's line says from its dash on. One the box does not
// have: the whole box goes through the general rule.
// Every mark is held to the table by Parse, so a slip refuses the file, never a sentence. Test: tests\unit\tutorial_test.cpp.
#pragma once
#include "ui/bindings.h"
#include "ui/hudspot.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace tutorial
{
// A piece of a paragraph: words, or one thing to press (a pad's button, glyphs.h Id, or a key's name as its cap says it)
struct Bit
{
    std::wstring text;
    int glyph = -1;
    std::wstring key;
    bool Press() const { return glyph >= 0 || !key.empty(); }
};
inline bool operator==(const Bit& a, const Bit& b) { return a.text == b.text && a.glyph == b.glyph && a.key == b.key; }
using Line = std::vector<Bit>;

// ---- what is true for the player now, handed in (tutorial_screen.cpp: the game's; the test's own)
using hudspot::Seen;
using Part = hudspot::Spot;
struct Press // how an action is reached
{
    int layer = -1; // held with it: the layer's button; -1: none
    int glyph = -1;
    int how = 0;    // presets::Find's slot: 0 a tap, 1 held, 2 twice; kPulled
    bool toggles = false; // one press starts it, the next stops it (presets.h Feel): nothing to hold down
    std::wstring pick; // with the layer's button held it is chosen by this word (the action wheel); "" it has a button
    std::wstring key;
};
constexpr int kPulled = 3; // a trigger that is half of the throttle lever: at its full pull (presets.h Lever)
struct World
{
    bool pad = false, hud2 = false, docked = false;
    bool lever = false; // the triggers are the throttle (presets::Lever)
    // the way to an action or a command by its name, on the pad or on the keyboard; false: nothing is bound to it there
    std::function<bool(const std::string& name, bool pad, Press& out)> way;
    std::function<Part(const std::string& name)> part;
    // the command whose key this is by the install's own key map, before the player's (a virtual key, 1 shift 4 control 0x10 alt); "" none
    std::function<std::string(int vk, unsigned mods)> command;
    std::function<int(int glyph)> menu; // confirm_button's exchange (glyphs::Menu)
};

struct Row
{
    std::vector<std::string> when;
    bool chained = false; // "else"
    std::wstring text;
};
struct Box
{
    std::string ids;
    std::vector<uint64_t> prints;
    std::vector<Row> rows;
};
struct Book
{
    std::vector<Box> boxes;
    std::map<std::string, std::wstring> say;
    std::string error; // "" it stands; else the line and why, and nothing else is in it
};
Book Parse(const std::string& utf8);

// The fingerprint of a text: its letters without any blank or line's end, so a sentence broken by hand elsewhere is the same one
uint64_t Hash(const std::wstring& words);
const Box* Find(const Book& b, const std::wstring& words);

// What the box says now, a paragraph a line; false: the book has no such box (or not these paragraphs), and General is what it says
bool Say(const Book& b, const std::wstring& words, const World& w, std::vector<Line>& out);
void General(const Book& b, const std::wstring& words, const World& w, std::vector<Line>& out);
// ... as words alone, for a window that draws no pictures: a button by its name in this pad family (glyphs::FamilyName, lower case)
std::wstring Plain(const Book& b, const Line& l, const std::string& family);
// The place of a point on the screen by its thirds: "bottom_left"
std::string PlaceOf(float x, float y);
// The pad's way to an action or a command (World::way) in the layout flown. `docked`: a room's own buttons for what those do; `layerRuns`: HUD 2
// carries the layer's hints (lbmod::ChordSetNow), else its button held is the action wheel, whose plates have the words
bool PadWay(const bindings::Layout& l, bool docked, bool layerRuns, const std::string& name, Press& out);
} // namespace tutorial
