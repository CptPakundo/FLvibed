// HUD 2's windows as plain facts (docs\design\plan_050.md unit 13; docs\design\base_rooms.md): a
// docked page, a menu or a pop-up is a DESCRIPTION - a tree of the pieces below - and one renderer draws them all
// (h2_window.cpp and its files, h2_winlay.h; h2_list.cpp, h2_card.cpp). An adapter fills it (the game's dealers: h2_dockfill.h; the bench: a model text);
// nothing here names a page. It says what stands where and how much of it: every length is the windows' look's
// (h2_winlook.h) or its words' (WinPaneBy), and no rule tests a screen's size. A piece a page needs is added here with the page that draws it.
// Included ONLY by h2_model.h (after Fact and Binding); this file opens no namespace of its own beyond h2's.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace h2
{
// what a word means: the renderer picks its ink (h2_winkit.h InkOf)
enum WinTone : int
{
    kToneWord = 0, // plain: the look's white
    kToneQuiet,    // a label
    kToneGood,     // better, a good price, MOUNTED
    kToneBad,      // worse, a refusal
    kToneMoney,    // a price
    kToneFocus,    // the thing in hand
    kToneFair,     // neither: a fair price, a slot of the wrong class
    kTones
};
struct WinText
{
    std::wstring s;
    int tone = kToneWord;
    int rgb = 0; // 0xRRGGBB: a colour that says who or what it is (a player's name, a channel), as the flight HUD's names have it: never mixed to white; 0 its tone's, kToneRgb that one as it is
};
constexpr int kToneRgb = -1; // WinText::rgb: the tone's own colour, not mixed to white (a state that is read by its colour: ACCEPTED)
// other words in `of`'s ink (a line of it, what of it fits)
inline WinText WordsAs(std::wstring s, const WinText& of) { return {std::move(s), of.tone, of.rgb}; }
// an action a page offers: what it says, the button it stands on, held or pressed
struct WinAct
{
    std::string id;       // the adapter's own ("buy"): handed back when it is done
    std::wstring word;    // "BUY"
    Binding key;          // the pad's button, or the key
    bool hold = false;    // HOLD comes before the button
    bool spare = false;   // a prompt line with no room for all of it leaves this one out (how to move the pad's cursor)
    Binding also;         // a second button that does the same, after the first (a question's CANCEL in hand: A and B); none else
    // a prompt about THE ROW IN HAND: said, and no place to press. On its way down to it the pointer takes other rows in hand, so with the mouse the row
    // itself is pressed, or its own sign (kMarkResets)
    bool ofRow = false;
};
enum WinMark : int
{
    kMarkLocked = 1, // it may not be had now (`sub` says why): its name dimmed
    kMarkEmpty = 2,  // a place with nothing in it (an empty hardpoint): its name quiet
    kMarkPicked = 4, // in the dealers' basket: a mark at its rail, beside the words that say so (a pick among 18 rows is seen)
    kMarkAgainst = 8, // what the card's changes are against (h2_winlook.h compareMark; WinList::versus, its word)
    kMarkChanged = 32, // not as it came: a mark of its own before `sub`, which says so (a slim list's)
    kMarkResets = 64, // (a kMarkChanged row) it can be put back as it came: in hand its mark is a sign to press for that (SlimHit kSlimReset)
    kMarkPlacing = 16 // what a place is being chosen for (the maintainer, 17 Dec 2026 19:50: "a breathing highlight"): it glows and breathes
};
// THE BREATH of what is being placed, 0 to 1 and back in kPlacingS s, `t` the model's clock (Given::t): the one rule of its row here and
// of what stands pale on the ship (h2_dock.h HandOnShip, Shown3d), so both breathe as one. Where nothing may move: steady, at its middle
constexpr float kPlacingS = 2.4f;
inline float PlacingBreath(double t, bool moves)
{
    return moves ? 0.5f - 0.5f * cosf(6.2831853f * static_cast<float>(fmod(t, static_cast<double>(kPlacingS))) / kPlacingS) : 0.5f;
}
// a cell of a row: what stands at the right end of its second
// line, the last cell at the edge, each before it to its left. A word (the dealers' price); a meter (`share` of its bar filled,
// its word before the bar: a tone is never the only word). Settable: the player may change it by `step` between `least` and
// `most` (step 0: not settable; the hand's one clamp, h2_dockhand.h CellStep)
enum WinCellKind : int
{
    kCellWord = 0,
    kCellMeter,
    // A FIELD to type in, under its row's name (h2_list.cpp PaintField): what stands in it in a box as wide as `most` letters (0: as the
    // row), over it the row's name, what it takes (`sub`) and how many of them there are ("12 / 23"). A password's dots are the filler's
    kCellField,
    // (a slim list's, WinList::slim) THE BUTTONS a thing stands on, each in its shape with how it is pressed before it; on the row in hand each
    // can be in hand (`lit`), and one more after them, "+". A VALUE between its two arrows, `most` letters wide at the most
    kCellKeys,
    // (kCellKeys: `most` over 0, as many as it can have: with those no "+")
    kCellPick,
    // (a slim list's) WHAT A SETTING STANDS ON: its word, all of a list's ending on one line; `caret` (SetForm) says what else is there. Its
    // arrows stand on the row in hand alone, their room always
    kCellSet,
    kCellKinds
};
enum SetForm : int // (a kCellSet's `caret`)
{
    kSetWords = 0, // one of some words, between its arrows
    kSetOff,       // a box beside the word: empty ...
    kSetOn,        // ... or ticked
    kSetMeter,     // a bar, `share` of it filled, its word before it
    kSetGoes,      // an action: a mark that says it goes on
    kSetStill      // the word alone
};
struct WinKeyMark
{
    Binding key;
    std::wstring how; // "HOLD", "DOUBLE TAP"; "" a press
};
struct WinCell
{
    int kind = kCellWord;
    WinText text;
    float share = 0;
    float least = 0, most = 0, step = 0;
    int rgb = 0; // a meter's fill (0xRRGGBB) in this colour (a standing's: h2_dockfill_shared.h StandingMeterRgb), 0 the frame's
    float band = 0; // a meter from -1 to 1 with thin ticks at -band, 0 and +band: where the game changes its mind about you; 0 none
    int caret = -1; // (a field's) the letters before its caret while it is typed in; under 0: not typed in
    std::vector<WinKeyMark> keys; // (kCellKeys)
    int lit = -1;                 // ... the one in hand (as many as there are: the "+"), -1 none; `asks`: it waits for a button
    bool asks = false;
    bool secret = false; // (a field's) its letters are for the screen alone: a model written as text has a star for each (h2_text.h Writer)
};
// one word as a row's cells: none where it says nothing
inline std::vector<WinCell> WordCells(const WinText& t) { return t.s.empty() ? std::vector<WinCell>{} : std::vector<WinCell>{WinCell{kCellWord, t}}; }
inline constexpr const char* kHouseBase = "base"; // (WinRow::house, Window::house: the base look said, "" being the page's own)
// a row of two lines, as the game's own dealers' are: the name alone on the first; under it what decides about it and, at
// its right end, its cells. A name longer than its line runs on into the second, before `sub`; where a row of the list would be cut so, or a carted
// one say nothing of its place, every row of it has a line more (h2_winkit.h RowsSay)
struct WinRow
{
    std::string id;       // the adapter's own
    int pic = 0;          // a picture's number in the host's one list (h2_pictures.h kPicItem); 0 none
    WinText name, sub;
    std::wstring lead;    // a word before `sub`, a dot between (a ship's class before why it may not be had): on every row of its list or on none
    std::vector<WinCell> cells;
    int marks = 0;        // WinMark
    int count = 0;        // how many of it the cart holds (a kMarkPicked row's chip); 0 none
    std::string house;    // the look its card wears (kPaneRow): "" the page's, kHouseBase the base one, else a house's id (h2_house.h)
    bool head = false;    // (a slim list's) the word over the rows after it, `sub` at its line's right end: no cell, never in hand
};
struct WinTab
{
    std::string id;
    std::wstring word;
    bool on = false;
    int group = 0;        // tabs of another group stand apart
    std::string icon;     // its button's picture, as the game names it (h2_picread.h GameIcon); "" not read: its word alone
    // its group's name, over the group's tabs with a line to its last. A window's row of tabs in named groups (WinNamed) is one line
    // whatever the screen: it shows the names that stand whole round the one that is on, and at each end how many more there are - a press
    // there goes to the next of them
    std::wstring over;
    bool waits = false; // something waits behind it (a request on GROUP): its picture lit, as the game lights the button
    // the pointer is on it: lit, as the game lights its button under the pointer; and how far its picture has turned about its upright
    // axis, degrees - the game's own spin of a bar's button under the pointer (docs\game\hud.md "The icon button ... draws through
    // 0x55AF90"; stepped by the game's rule for every screen: h2_winkit.h PointTabs)
    bool hand = false;
    float turn = 0;
    // whether the game turns its button at all (the button's own flag: a room's button stands still, an action's turns); and where the
    // game's colour pulse of a button under the pointer stands, 0 .. 1 of its round (under 0: none): its picture goes from the game's
    // normal colour 87C3E0 to its grey B9B9B9 to its far colour F5EA52 and back (h2_iconcell.h TabPulseRgb)
    bool turns = false;
    float pulse = -1;
    bool held = false;  // the pad's hand is on it: lit as under the pointer
    bool empty = false; // there is nothing behind it: quiet
};
// a table's column (WinList::cols): its head, whose press sorts by it; as wide as `chars` characters of a row's words (counted by the page over
// all its rows: the sizing rule's 3) or as its head, the first taking the width still free
struct WinCol
{
    std::string id;
    std::wstring word;
    float chars = 0;
    int sort = 0; // 1 the rows stand by it, its least first; -1 its most first; 0 not by it
};
struct WinPoint // a place on the screen, px
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool Empty() const { return !(x1 > x0 && y1 > y0); }
};
struct WinStat
{
    std::wstring label;
    WinText value, change;
    std::wstring widest; // the widest its change gets while the window stands ("": as it is): what stands beside it keeps that clear
    std::wstring aside;  // a quiet word after its label, where there is room (a card's: why a change that looks worse is better)
    std::wstring was;    // what the value was before the change: "was > value" in place of the change; "" none
    // (a card's numbers alone, h2_card.cpp WinFacts) its value is words, beside its label on so many lines at most (0: one line, no words); a
    // thin meter under the line (under 0 none); not "": its value says how many of the card's lines after it stand, then this ("5" + " OF 8"),
    // and those lines are names: never cut, on as many lines as one needs; `after` goes on a name's line (a place's kind), on all that stand
    // or, where one has no room for its own, on none
    int wrap = 0;
    float share = -1;
    std::wstring shownOf, after;
    bool head = false; // (a card's) no number: the word over the lines after it, at full ink
    bool apart = false; // (a card's) stands after the names a shownOf line counts and is none of them: not counted, a long label not wrapped as theirs
};
struct WinList
{
    std::vector<WinPoint> places; // (kPaneColumn's) where each row's plate stands
    std::string id;
    WinText title, note;  // its head: the left word and the right one
    std::vector<WinTab> tabs; // its own filters, a row under the head; tabs of words alone and no title: they ARE its head, at its size
    std::vector<WinRow> rows;
    bool pics = false;    // its rows have pictures: their words stand clear of one whether a row in it now has one or not (no panel moves)
    int focus = -1;       // the row in hand (-1 none)
    float scroll = 0;     // rows off its top (a fraction: between two rows); under 0: it follows the row in hand
    bool resting = false; // not the side in hand: dimmed, its focus kept but not lit
    std::wstring empty;   // said when it has no rows
    WinText foot, footNote; // a line under it
    // what its things come to together (YOUR SHIP's firepower): a plate of its own between its head and its rows, `sumsOf` its word, under it
    // each sum's label over its number, as large as a card's stat rows
    std::wstring sumsOf;
    int sumsRgb = 0; // (... in a colour of its own, as WinText's: a player's name)
    std::vector<WinStat> sums;
    std::wstring versus;  // what a row marked kMarkAgainst says ("VS")
    // a fixed line at its foot, over `foot`: what the cart holds and its sum, and the press that checks it out; no word: none
    WinText cart;
    WinAct cartAct;
    // not empty: A TABLE. Its heads in a line over its rows (kPartHead), each row's name in the first column and its cells in the others in
    // their order, on one line; every row as high as the most lines a name of them takes, so no name is cut. `head`: the head in hand
    // (-1: a row is)
    std::vector<WinCol> cols;
    int head = -1;
    // ONE-LINE ROWS (h2_keylist.cpp): name, `sub` after it, its cell at its right end, a section's word between them (WinRow::head). Only whole
    // rows stand; `scroll` -1 follows the row in hand with a row of lead, -2 (the mouse has the hand) with none. `alone`: the row in hand
    // waits for something, every other dimmed
    bool slim = false, alone = false;
    Binding prev, next; // the buttons that go from tab to tab, one at each end of its tabs; none: not said
    // over 0: entries that are sentences (a journal's), each row this many lines of the name's size: as many whole sentences of its name as
    // stand on them, `sub` after them or under them where that has room (it is said again on the card). 0: a row of two lines, as every other
    int nameLines = 0;
    bool valuesUp = false; // a row's cells stand on its name's line, not on its `sub`'s: for a list whose second line is the long one
};
// a slim list's piece under the pointer: its row and which of its cells (-1 the row itself; a kCellPick's and a kCellSet's arrows: 0 back, 1 on; a kCellSet's bar: 2; kSlimReset: the sign
// that puts the row back as it came), as kPartRow's index
constexpr int kSlimReset = 14;
struct SlimHit
{
    int row = 0, cell = -1;
};
constexpr int SlimIndex(int row, int cell) { return (row & 0xFFF) | (cell + 1) << 12; }
constexpr SlimHit SlimHitOf(int index) { return {index & 0xFFF, (index >> 12) - 1}; }
// a paragraph of a card's long words: wrapped on its own, a line break in it is one; a heading in the class's
// letters; its tone (kToneFocus: the one in hand, e.g. a log's current objective, never by its colour alone: its words say it)
// how the game's text has a run of it (its cards' bold, italic, underline): a sum of these, each drawn as GDI makes it from a face that has none of
// its own (docs\game\hud.md "Rich text"), no run any wider for being bold or underlined
enum WinStyle : int
{
    kStyleBold = 1,
    kStyleItalic = 2,
    kStyleUnder = 4,
};
struct WinPiece // from the letter `at` on, in WinText's `rgb` (0: the text's own ink) and in `style` (WinStyle)
{
    int at = 0, rgb = 0, style = 0;
    bool Like(const WinPiece& q) const { return rgb == q.rgb && style == q.style; }
};
struct WinPara
{
    WinText text;
    bool head = false;
    std::vector<WinPiece> pieces; // a chat line's, each in the colour it was sent in, a game text's runs; the first one first; none: all of it in the text's ink
    // (a question's words) the buttons inside it, drawn as every prompt's: the n-th stands where the text has the letter kKeyMark + n
    std::vector<Binding> keys;
};
constexpr wchar_t kKeyMark = 0xE000; // (a letter of no alphabet: the first of Unicode's for private use)
struct WinWords // paragraphs together
{
    std::vector<WinPara> paras;
};
// long words as one plain paragraph: none where it says nothing
inline std::vector<WinPara> PlainParas(const std::wstring& s) { return s.empty() ? std::vector<WinPara>{} : std::vector<WinPara>{WinPara{WinText{s, kToneWord}}}; }
struct WinCard
{
    int pic = 0;
    WinText name, kind;   // the name; its class
    WinText from;         // at the right end of the class's line: where it comes from (a setting's mod)
    WinText verb, price;  // "BUY 1"; "$500"
    WinText said;         // the one line under them: what it fits, or the refusal
    std::wstring against; // what the changes are against ("VS SCRAMBLER 1"), over their column
    std::vector<WinStat> stats;
    std::vector<WinPara> paras; // long words, wrapped, a paragraph after another
    WinText amount;      // how many the verb takes, of how many ("5 / 50"), on a line under it; "" none to choose
    float share = 0;     // that as a share of its meter
    int first = 0;       // the text's line at its top
    int parts = -1;      // how much of it stands yet, for a card sent over several frames (under 0: all): 1 the head and
                         // the verb, 2 the line that says whether it fits and the numbers' labels too, 3 the numbers, each more
                         // a line of the text (a frame's share: h2_frame.h PageBar::handSent); whole from kCardParts on
    std::vector<WinStat> purse; // over the verb (h2_winlook.h cardPurse): what the player has, and has left; a label and a value each
    std::vector<WinStat> fields; // what the thing is, each its label and value (an offer's type, difficulty, reward), on one line over the
                                 // verb where they have room, else one under the other: never in its words (the maintainer, 18 Dec 2026)
    // folded up to its first kFoldStats numbers, the words gone: what is behind the page shows under it, undimmed, from the one list to the
    // other (the maintainer, 17 Dec 2026, OW 2003: the ship). One height whatever it says, so it does not move as the hand walks
    bool folded = false;
    Binding verbKey; // the verb's button: its glyph in the verb's plate
    // its picture across its top (WinPane::pic) as a STRIP (h2_card.cpp WinStrip; the maintainer, 19 Dec 2026: "I like the picture as a
    // strip ... but I want the picture itself to have a chance to be seen in full", OW 2268 the form): the name over its foot, opened to the
    // whole picture while the pointer is on it or while picOpen (its own press, the words scrolled above their top). False: the whole
    // picture over the name. `picHint`: the key that opens and shuts it, said on the strip itself; no word: none (a pad's is in the prompts)
    bool picStrip = false, picOpen = false;
    WinAct picHint;
};
// A PAD drawn with what each of its buttons does (kPanePad, h2_padpic.cpp): over it what is in hand and what that does, under it the names in
// two columns, the pad's left half and its right
struct PadName
{
    Binding key;          // its button (glyphs.h Id)
    std::wstring word;    // what it does; "" nothing
    bool lit = false;     // what is in hand stands on it: lit on the drawing, and `hand`: on this one, its name too
    bool hand = false;
    bool down = false;    // pressed on the real pad now
    bool changed = false; // kMarkChanged's mark after its name
    bool off = false;     // not to be had here
};
constexpr int kPadSides = 2;
struct PadPic
{
    WinText title, note;       // the note at the title's right
    std::vector<WinText> said; // a sentence each
    float left = -1, share = 0; // what runs out: under 0 nothing does; `leftWord` says it, `share` of its line stands
    std::wstring leftWord;
    bool rests = false;        // the drawing and the names dimmed: they answer nothing now
    std::wstring widest;       // the longest name any button can have: the pane's width, so no name moves a panel
    std::vector<PadName> side[kPadSides];
    int family = 0;            // the pad it draws (glyphs::Family: h2_padshapes.h)
};
// THE PAD'S KEYBOARD (kPaneLetters, h2_winkeys.h and .cpp): its keys on plates in rows of `cols` columns, the one in hand in the hand's yellow. A key
// with a pad button of its own (SPACE, BACKSPACE, DONE) says it on its plate; under them the window's acts as its prompt line and, at its right
// end, `state`. It never holds what is typed: that stands in the field it types into
struct LetterKey
{
    std::wstring word;
    Binding key;  // the button that does the same wherever the hand is; none: not said
    int span = 1; // how many columns
};
struct LetterPad
{
    std::vector<LetterKey> keys; // row by row
    int cols = 10;
    int hand = -1; // the key in hand
    WinText state; // ("SHIFT LOCK")
};
constexpr int kFoldStats = 3;
constexpr int kCardParts = 32;
enum WinPaneKind : int
{
    kPaneList = 0,
    kPaneCard,
    kPaneActs, // the window's acts, each in a button plate, side by side across the pane: mouse and pad
    // a list's rows as small cards side by side along the pane's foot, the one in hand grown upward to a full card (the bar's people; the
    // maintainer, 19 Dec 2026: "Form 1"); no panel round them. A row's last cell stands at its card's right, the first at its left (an empty
    // first: `sub`); more rows than have room: the cards move sideways with the hand, a mark at each side that has more. A page with one
    // stands at the foot of the page's room
    kPaneRow,
    // A QUESTION'S BOX (a kFrameWindow whose panes are its regions, one under the other in their order: h2_winask.cpp AskLay; every
    // box that asks or says something is one of these). Its title and its words stand in the middle, as large as they need to be and no larger
    kPaneText,  // the window's words (Window::paras), wrapped at `chars` characters a line
    kPaneFacts, // the window's facts, each on a line of its own: the label left, the value right, its meter under them (WinStat::share: a time
                // running out, in words and as a line)
    // A FREE PANE of a page: nothing is drawn in it, no panel, no dark of the page's, and its box is said (kPartView, `at` this pane's): where a
    // thing of the game's stands that the page does not draw (a ship or a person in 3D, a control that cannot be read as rows). Sized as a
    // list of `lines` rows is, or by its share of the screen (WinPane::ofW, ofH), which never gives way but down to WinPane::ofLeast. One with a ground (WinPane::ground) IS
    // A PANEL: the frame, the corners, the light and the look of those beside it, by the same code (Ctx::PlacedPanel); its ground lies under
    // the game's thing (h2_game.h GroundsUnder), its frame over it; the name and the class of the card `at` stand in its head (that card's own
    // pane then has its words alone: one name, one place), and the thing has the clear room under that (kPartView's box of index 1)
    kPaneFree,
    kPanePad,// the window's pad `at` (PadPic), as high as the columns beside it; a press on a name: kPartView, its index the button's
    // A MENU'S COLUMN: its list's rows as plates, each where its place says (WinList::places: the game's own buttons), one panel round them all in a
    // kFrameWindow, none in a kFrameNone: h2_wincol.cpp
    kPaneColumn,
    // the window's keyboard `at` (LetterPad): in a kFrameWindow it stands by the field that is typed in, never over it (h2_winkeys.h
    // PlaceLetters: the last window before it with a caret in a field's row, else the last question); in a kFramePanes at Window::by
    kPaneLetters,
    kPanes
};
// a pane: a piece standing beside the others across the window. Its place as data (a docked page's PageSpec row): `col` 0, 1, ... its
// column, panes of one column top to bottom in their order. `pic` (a card): its picture across its top in a 4:3 box this wide at most
// (u: a picture is no text), its words under it (OW 2164: "Top of the text card"); 0 at its head. A list another may stand in the place
// of (the trader's BEST PRICES) names its fixed parts, counted whether the one there now has them or not, so no panel moves (OW 1984):
// `pic` over 0 its rows' pictures, `feet` its foot (1), and its cart line over it (2)
//
// THE SIZING RULE, the one every page's panels stand by (the maintainer, 19 Dec 2026, OW 2309: "quite a lot of empty space ... consider how
// to handle this"; OW 2172: "their size serves the content"; OW 2117: "No outliers, no edge cases, no special treatment"): a panel is
// sized by what it holds, in the words of the face in use, never in u (h2_winsize.cpp PlaceMeasured):
// 1 as wide as `chars` characters of what it writes in, wider only where its column's words or facts lost lines to the height (then into
// the width still free, to 90 characters of a line); 2 as high as `lines` of it; 3 both counted once
// by the page, over every row, filter and tab it can show, so that none of them moves a panel (OW 1984); 4 a list is never shorter than the
// columns beside it and grows by whole rows to the prompts, any other column ends where its content ends; 5 the columns stand as one group in
// the middle of the screen (OW 2163: "Panels centered"), their tops level; 6 what is longer scrolls, nothing shrinks; 7 too little height:
// a heading's spare line goes first, then a free pane's room where it names a least (or last of all: WinPane::last), then the facts' last lines, then a text's, then a list's rows, each down to its `fewest`; too little width: each column narrower by
// its own share, down to the least it names (WinPane::least, leastW); 8 a window whose panes name a second arrangement in more columns (WinBroad) stands in it where the screen holds every
// column at least as wide as that and as high as its `fewest` lines, else in its first; asked of the panes' own numbers, never of what they say or
// how much of it there is: by the screen, the size and the face alone; 9 a pane that names `upTo` takes the width still free, as far as
// that, numbers before words; a card of numbers that names none takes as much of it as its name needs to stand on one line, before them,
// and a name that still needs more lines has them on top of its numbers, never in place of one.
// (A row of cards is as wide as the screen and as high as its tallest card; a page's acts as high as a plate)
enum WinPaneBy : int
{
    kByRows = 0,  // a list: `lines` rows
    kByText,      // a card of long words: `lines` of them clear under its head and its `facts` lines of numbers and over its foot - `feet` lines
                  // of fields, its verb where `verb`, how many it takes where `amount` - all kept free whether the card in hand has them or not
    kByFacts      // a card of numbers: `lines` of them, and `feet` lines more kept for the words among them (WinStat::wrap)
};
// what a pane asks otherwise in its window's second arrangement (the sizing rule's 8); a thing not named: as in the first. (A pane whose
// `fewest` the page made 0, all of its lines stand: so here too; the choice asks for what is named here all the same)
struct WinBroad
{
    int col = -1;
    float chars = 0, upTo = 0;
    int lines = 0, fewest = 0;
    float ofW = 0, ofH = 0;
};
struct WinPane
{
    int kind = kPaneList;
    int at = 0;           // which of the window's lists or cards (a kPaneActs pane: none, the window's acts)
    int col = 0;
    int by = kByRows;
    float chars = 0;
    int lines = 0, fewest = 0, feet = 0;
    bool verb = false;
    WinBroad broad;
    float upTo = 0; // (characters, over its `chars`)
    int facts = 0;
    bool amount = false;
    float pic = 0;
    float ofW = 0, ofH = 0; // a free pane's clear room under its head as a share of the screen's width and height (0: by `chars`, `lines`)
    bool ground = false;    // a free pane that is a panel (kPaneFree)
    bool ship = false;      // ... and the own ship stands in it, the model itself (h2_shipcell.h kOwnShip): a panel like any other then, no thing of the game's
    float ofLeast = 0;      // (a free pane's) the least of `ofH` it may have: too little height, it gives its room first, down to this; 0: never
    int over = -1;          // this one of the window's lists stands in the pane's place for a while (BEST PRICES), as large as the pane: nothing moves; -1 none
    bool dims = false;      // (a free pane's) the page's dark goes on over it: words of ours stand there, nothing of the game's to show
    // THE LEAST IT MAY HAVE of its width where the screen is narrow: characters, or for a free pane a share of the screen's (0: none named; a free
    // pane is then never narrower)
    float least = 0, leastW = 0;
    bool last = false;    // (a free pane's) its height is given up after the words' lines, not before them
    bool heading = false; // (a card of numbers) its name is a heading of the page's own, always one line: the line kept for a second goes first, then its class's
};
// THE ONE VALUE of a page the game runs on behind (Window::runsOn, OW 2455): the most any ground of it hides of the game - the map's
// full-screen ground and a window's slide (uiskin.cpp), the scene's dim and a panel's body over it together (h2_window.cpp), Dark Mode's
// black (h2_paint.cpp Body) - as a share of the game's light. Paused, every ground is as it was (the map's 0.97, Dark Mode's 1). A row's own
// plate keeps its ground: the words stand on it
constexpr float kRunsOnGround = 0.7f;
enum WinFrame : int
{
    kFrameWindow = 0, // one panel round its words
    kFramePanes,      // each pane its own panel (a docked page: the room seen between them), no words of its own
    kFrameNone        // its words alone (a prompt lane)
};
struct Window
{
    std::string id;
    std::string shows;    // which page of its own it shows now (an options tab, a menu): another one is another page (h2_frame.cpp Turn)
    WinText title, note;
    bool dim = false;     // the scene behind it darkened (h2_winlook.h dim)
    // a pop-up: over every window before it, whatever they draw (h2_frame.h Draw::top), all of them darkened and darker still
    // under its own panel (h2_winlook.h popDim, popBody), no press reaches them (kPartGround), and a prompt lane before it is
    // not drawn: its buttons are the pop-up's now
    bool top = false;
    // ... over a scene that runs on (a pirate's demand in a fight): nothing round it is darkened, and a press beside its panel is the
    // scene's, not swallowed by kPartGround
    bool live = false;
    // ... over a thing of the game's that takes presses itself (its nav map): the whole panel says its box (kPartGround), its pieces over it
    bool solid = false;
    // a page the game runs on behind (nothing pauses it: a server's, nn_pause off, the autopilot flying): no ground of it hides more than
    // kRunsOnGround of the game, Dark Mode's black too, so the player sees danger through it (the maintainer, 21 Dec 2026, OW 2455: "if the
    // game is live, maybe we instead went them plated and partially transparent?"); its presses are the page's as ever
    bool runsOn = false;
    int frame = kFrameWindow; // (with panes: one panel round them all - its title, its panes, then its facts and its prompts at the right)
    // its place: the screen's edge or middle it stands at, across and down (0 the left or top, 1 the right or bottom, 0.5 the
    // middle), the HUD's one gap from an edge (the layout's, h2_elements.h EdgeGapPx). As large as its pieces; a window of panes:
    // its columns' group there in the room between those gaps, down to the prompt line
    float ax = 0.5f, ay = 0.5f;
    // over 0: what stands at the left of it on the screen ends here, px (the main menu's logo: h2_fronttitle.h), and it stands the HUD's one
    // gap past that where its place would run into it; with no room for it there, at its place
    float past = 0;
    // over 0: what stands over its place ends here, what stands under it begins there (px: the target's card, the weapons): between the two it stands
    float below = 0, above = 0;
    std::string under;           // not empty: it hangs below the foot of the window of this id, whatever that needs at this size
    // not empty: it stands by this box on the screen (px, handed in each frame: a room's person, a button), in place of
    // ax / ay: over it, its middle over the box's middle, else left of it, else right of it, wholly on the screen and clear of every
    // other window of the frame (the fixed panels never give way: OW 1986); none of those: where it is least over them. A window of panes
    // (kFramePanes): its one pane's panel is this very box (another program's window in our frame: h2_game.cpp ModFrames)
    WinPoint by;
    std::vector<WinPane> panes;
    std::vector<WinList> lists;
    std::vector<WinCard> cards;
    std::vector<WinTab> tabs;
    std::vector<WinStat> facts;  // label, value, change in one line (the place card's credits)
    std::vector<WinAct> acts;    // what the pad's buttons or the keys do (the prompt line)
    // the mouse's pointer, while the mouse is the device in use: the piece of this window it is on (WinSubject: its part, which
    // list or card, its index; 0 none), lit as a button is where that piece is one (the card's verb, a list's cart line); its
    // button held there
    uint32_t pointed = 0;
    bool pressing = false;
    std::string house; // (a kFrameWindow's) the look its panel wears, as WinRow::house
    std::vector<WinPara> paras; // a question's words (kPaneText)
    std::vector<WinWords> alike; // ... and what else they may say while it stands (the other device's buttons), themselves not among them: the box has room for each, so it stays as it is
    bool risk = false;          // ... whose answer can lose progress: the amber line along its top
    std::vector<PadPic> pads;   // (kPanePad)
    std::vector<LetterPad> letters; // (kPaneLetters)
    Binding prev, next;        // the buttons that go from its tab to tab, one at each end of them (as WinList's); none: not said
    int keysGroup = -1;         // ... round that group of its tabs alone (WinTab::group: the one they step), in the row's own room; -1 the row's ends
    int first = 0;              // the line of a question's words (`paras`) at their top, where the screen has no room for all of them: a bar beside them then
};

// what stands under a point of a window: the subject of its hit boxes (h2_actions.h ActionKind::Window), a smaller piece's box
// over the larger's
enum WinPart : int
{
    kPartList = 1, // anywhere on a list's pane; its index: the row at the list's top
    kPartRow,
    kPartFilter,   // a list's own tab
    kPartCard,     // anywhere on a card's pane
    kPartVerb,
    kPartAmount,
    kPartText,     // its words; its index: the line at their top
    kPartTab,      // the window's own tab
    kPartAct,      // a prompt
    kPartGround,   // a pop-up: anywhere past its pieces, the screen round it too
    kPartView,     // what a folded card leaves free (WinCard::folded), a free pane (kPaneFree): the scene's, no piece of the page; of one
                   // with a ground (WinPane::ground) index 0 is the panel's box, 1 the clear room in it under its head
    kPartCart,     // a list's CHECKOUT (WinList::cartAct): presses its act
    kPartTrack,    // a card's words' position bar, in bands top to bottom: its index the text's line at the top a press there gives
    kPartPic,      // a card's picture as a strip (WinCard::picStrip): the pointer on it opens it
    kPartHead      // a table's column head (WinList::cols): sorts by it. The last number WinSubject's four bits hold
};
struct WinHit
{
    int window = 0, part = 0;
    int at = 0;    // which of the window's lists or cards
    int index = 0; // the row, the tab, the prompt
};
// A LIST'S POSITION BAR, held and dragged by the mouse (the maintainer, 21 Dec 2026: "laughably small and I couldn't even hold it with the
// mouse"): a kPartTrack too, its `at` the list's + kBarList (a card's stay under that), in two boxes - its lane, from the rows' plates to
// the panel's edge, `index` the last row that can stand at the list's top, and over it the handle, that index with kBarHandle
constexpr int kBarList = 8, kBarHandle = 1 << 19;
constexpr bool IsListBar(const WinHit& h) { return h.part == kPartTrack && h.at >= kBarList; }
// (a box of words too long for the screen says how many lines of them stand: a kPartText of this `at` under the words' own, its index their count)
constexpr int kTextShown = 8;
struct WinSpan
{
    float from = 0, to = 0;
};
// where a bar's handle stands between y0 and y1: `shown` of `all` stand from `first` on, `last` the last that can; as long as their share,
// at least `least`; at either end of the way exactly at the lane's
inline WinSpan BarHandleAt(float y0, float y1, float first, float shown, float all, float last, float least)
{
    const float h = y1 - y0, len = std::min(h, std::max(all > 0 ? h * shown / all : h, least));
    const float at = y0 + (h - len) * (last > 0 ? std::min(1.0f, std::max(0.0f, first / last)) : 0.0f);
    return {at, at + len};
}
// ... and the row a list is to stand at with its handle's top drawn to `top`, the handle `len` long
inline int BarRowAt(float y0, float y1, float len, float top, int last)
{
    const float way = y1 - y0 - len;
    return way > 0 ? static_cast<int>(lroundf(std::min(1.0f, std::max(0.0f, (top - y0) / way)) * static_cast<float>(last))) : 0;
}
// ... held while the mouse's button stays down and every frame of it is seen: after a frame that was not, nobody knows that it did
struct BarHold
{
    bool on = false;
    uint32_t seen = 0; // the frame it was last asked in
    bool Now(uint32_t frame) const { return on && frame - seen <= 1; }
    bool Step(uint32_t frame, bool down) { return on = Now(frame) && down, seen = frame, on; }
};
// THE WHEEL in a list of settings: one that has a position bar (`bar`) goes under it, whatever the pointer is on, so no setting changes while the
// player scrolls; in one that has none it changes the bar under the pointer (`onBar`), else the hand walks
enum class WheelDoes
{
    Scroll,
    Change,
    Walk
};
constexpr WheelDoes WheelIn(bool bar, bool onBar) { return bar ? WheelDoes::Scroll : onBar ? WheelDoes::Change : WheelDoes::Walk; }
// A SETTING'S BAR (kSetMeter), kSetBarU long (u): its handle, kSetHandleU wide, stands whole inside it at zero and at full, and its middle
// says the value; the share a pointer at `x` asks for on a bar from x0 to x1
constexpr float kSetBarU = 220, kSetHandleU = 12;
inline float SetHandleMid(float x0, float x1, float share) { return x0 + (x1 - x0) * (kSetHandleU / 2 + std::min(1.0f, std::max(0.0f, share)) * (kSetBarU - kSetHandleU)) / kSetBarU; }
inline float SetShareAt(float x0, float x1, float x)
{
    const float in = (x1 - x0) * kSetHandleU / 2 / kSetBarU, way = x1 - x0 - 2 * in;
    return way > 0 ? std::min(1.0f, std::max(0.0f, (x - x0 - in) / way)) : 0.0f;
}
constexpr uint32_t WinSubject(const WinHit& h)
{
    return static_cast<uint32_t>(h.window & 15) << 28 | static_cast<uint32_t>(h.part & 15) << 24 | static_cast<uint32_t>(h.at & 15) << 20 | static_cast<uint32_t>(h.index & 0xFFFFF);
}
constexpr WinHit WinHitOf(uint32_t s) { return {static_cast<int>(s >> 28), static_cast<int>(s >> 24 & 15), static_cast<int>(s >> 20 & 15), static_cast<int>(s & 0xFFFFF)}; }

template <class V> void Fields(V& v, WinText& x) { v("s", x.s), v("tone", x.tone), v("rgb", x.rgb); }
template <class V> void Fields(V& v, WinAct& x) { v("id", x.id), v("word", x.word), v("key", x.key), v("hold", x.hold), v("spare", x.spare), v("also", x.also), v("of_row", x.ofRow); }
template <class V> void Fields(V& v, WinKeyMark& x) { v("key", x.key), v("how", x.how); }
template <class V> void Fields(V& v, WinCell& x)
{
    v("kind", x.kind), v("text", x.text), v("share", x.share), v("least", x.least), v("most", x.most), v("step", x.step), v("rgb", x.rgb), v("band", x.band), v("caret", x.caret), v("keys", x.keys),
        v("lit", x.lit), v("asks", x.asks), v("secret", x.secret);
}
template <class V> void Fields(V& v, PadName& x) { v("key", x.key), v("word", x.word), v("lit", x.lit), v("hand", x.hand), v("down", x.down), v("changed", x.changed), v("off", x.off); }
template <class V> void Fields(V& v, PadPic& x)
{
    v("title", x.title), v("note", x.note), v("said", x.said), v("left", x.left), v("share", x.share), v("left_word", x.leftWord), v("rests", x.rests), v("widest", x.widest), v("left_side", x.side[0]),
        v("right_side", x.side[1]), v("family", x.family);
}
template <class V> void Fields(V& v, LetterKey& x) { v("word", x.word), v("key", x.key), v("span", x.span); }
template <class V> void Fields(V& v, LetterPad& x) { v("keys", x.keys), v("cols", x.cols), v("hand", x.hand), v("state", x.state); }
template <class V> void Fields(V& v, WinCol& x) { v("id", x.id), v("word", x.word), v("chars", x.chars), v("sort", x.sort); }
template <class V> void Fields(V& v, WinRow& x)
{
    v("id", x.id), v("pic", x.pic), v("name", x.name), v("sub", x.sub), v("lead", x.lead), v("cells", x.cells), v("marks", x.marks), v("count", x.count), v("house", x.house),
        v("head", x.head);
}
template <class V> void Fields(V& v, WinList& x)
{
    v("places", x.places), v("id", x.id), v("title", x.title), v("note", x.note), v("tabs", x.tabs), v("rows", x.rows), v("pics", x.pics), v("focus", x.focus), v("scroll", x.scroll),
        v("resting", x.resting), v("empty", x.empty), v("foot", x.foot), v("foot_note", x.footNote), v("versus", x.versus), v("cart", x.cart), v("cart_act", x.cartAct), v("cols", x.cols),
        v("head", x.head), v("slim", x.slim), v("alone", x.alone), v("prev", x.prev), v("next", x.next), v("name_lines", x.nameLines), v("sums_of", x.sumsOf), v("sums_rgb", x.sumsRgb), v("sums", x.sums), v("values_up", x.valuesUp);
}
template <class V> void Fields(V& v, WinStat& x)
{
    v("label", x.label), v("value", x.value), v("change", x.change), v("widest", x.widest), v("aside", x.aside), v("was", x.was), v("wrap", x.wrap), v("share", x.share),
        v("shown_of", x.shownOf), v("after", x.after), v("head", x.head), v("apart", x.apart);
}
template <class V> void Fields(V& v, WinPiece& x) { v("at", x.at), v("rgb", x.rgb), v("style", x.style); }
template <class V> void Fields(V& v, WinWords& x) { v("paras", x.paras); }
template <class V> void Fields(V& v, WinPara& x) { v("text", x.text), v("head", x.head), v("pieces", x.pieces), v("keys", x.keys); }
template <class V> void Fields(V& v, WinCard& x)
{
    v("pic", x.pic), v("name", x.name), v("kind", x.kind), v("verb", x.verb), v("price", x.price), v("said", x.said), v("against", x.against), v("stats", x.stats),
        v("paras", x.paras), v("amount", x.amount), v("share", x.share), v("first", x.first), v("parts", x.parts), v("purse", x.purse), v("fields", x.fields), v("folded", x.folded), v("verb_key", x.verbKey),
        v("pic_strip", x.picStrip), v("pic_open", x.picOpen), v("pic_hint", x.picHint), v("from", x.from);
}
template <class V> void Fields(V& v, WinTab& x) { v("id", x.id), v("word", x.word), v("on", x.on), v("group", x.group), v("icon", x.icon), v("over", x.over), v("waits", x.waits), v("hand", x.hand), v("turn", x.turn), v("turns", x.turns), v("pulse", x.pulse), v("held", x.held), v("empty", x.empty); }
template <class V> void Fields(V& v, WinBroad& x) { v("col", x.col), v("chars", x.chars), v("up_to", x.upTo), v("lines", x.lines), v("fewest", x.fewest), v("of_w", x.ofW), v("of_h", x.ofH); }
template <class V> void Fields(V& v, WinPane& x)
{
    v("kind", x.kind), v("at", x.at), v("col", x.col), v("by", x.by), v("chars", x.chars), v("lines", x.lines), v("fewest", x.fewest), v("feet", x.feet);
    v("verb", x.verb), v("broad", x.broad), v("up_to", x.upTo), v("facts", x.facts), v("amount", x.amount), v("pic", x.pic), v("of_w", x.ofW), v("of_h", x.ofH), v("ground", x.ground), v("ship", x.ship), v("of_least", x.ofLeast), v("over", x.over), v("dims", x.dims), v("least", x.least), v("least_w", x.leastW), v("last", x.last), v("heading", x.heading);
}
template <class V> void Fields(V& v, WinPoint& x) { v("x0", x.x0), v("y0", x.y0), v("x1", x.x1), v("y1", x.y1); }
template <class V> void Fields(V& v, Window& x)
{
    v("id", x.id), v("title", x.title), v("note", x.note), v("dim", x.dim), v("top", x.top), v("frame", x.frame), v("ax", x.ax), v("ay", x.ay), v("under", x.under),
        v("by", x.by), v("panes", x.panes), v("lists", x.lists), v("cards", x.cards), v("tabs", x.tabs), v("facts", x.facts), v("acts", x.acts),
        v("pointed", x.pointed), v("pressing", x.pressing), v("house", x.house), v("live", x.live), v("solid", x.solid), v("runs_on", x.runsOn), v("paras", x.paras), v("alike", x.alike), v("risk", x.risk), v("pads", x.pads), v("letters", x.letters), v("prev", x.prev), v("next", x.next), v("keys_group", x.keysGroup), v("past", x.past), v("below", x.below), v("above", x.above), v("first", x.first), v("shows", x.shows);
}
static_assert(fields::MemberCount<WinText>() == 3, "h2::WinText changed: update its Fields list and this pin");
static_assert(fields::MemberCount<WinAct>() == 7, "h2::WinAct changed");
static_assert(fields::MemberCount<WinKeyMark>() == 2, "h2::WinKeyMark changed");
static_assert(fields::MemberCount<WinCell>() == 13, "h2::WinCell changed");
static_assert(fields::MemberCount<PadName>() == 7, "h2::PadName changed");
static_assert(fields::MemberCount<WinCol>() == 4, "h2::WinCol changed");
static_assert(fields::MemberCount<WinRow>() == 10, "h2::WinRow changed");
static_assert(fields::MemberCount<WinList>() == 27, "h2::WinList changed");
static_assert(fields::MemberCount<WinStat>() == 12, "h2::WinStat changed");
static_assert(fields::MemberCount<WinWords>() == 1, "h2::WinWords changed");
static_assert(fields::MemberCount<WinPara>() == 4, "h2::WinPara changed");
static_assert(fields::MemberCount<WinCard>() == 21, "h2::WinCard changed");
static_assert(fields::MemberCount<WinTab>() == 13, "h2::WinTab changed");
static_assert(fields::MemberCount<WinBroad>() == 7, "h2::WinBroad changed");
static_assert(fields::MemberCount<WinPane>() == 25, "h2::WinPane changed");
static_assert(fields::MemberCount<WinPoint>() == 4, "h2::WinPoint changed");
static_assert(fields::MemberCount<LetterKey>() == 3, "h2::LetterKey changed");
static_assert(fields::MemberCount<LetterPad>() == 4, "h2::LetterPad changed");
static_assert(fields::MemberCount<Window>() == 35, "h2::Window changed");
} // namespace h2
