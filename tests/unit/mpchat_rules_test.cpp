// core\game\screens\mpchat_rules.h (pure): the multiplayer chat log (the game's store [0x66DA60], each entry as BinaryRDLWriter writes
// it) and the CHAT / GROUP tabs' presses (multiplayer only, on the box's button).
#include "../../core/game/screens/mpchat_rules.h"
#include "../../core/game/deckmode.h"
#include "../../modules/hud/src/pages/mp/chatline_page.h"

#include "test.h"

#include <vector>

namespace
{
void Put32(std::vector<unsigned char>& b, unsigned v)
{
    for (int i = 0; i < 4; ++i)
        b.push_back(static_cast<unsigned char>(v >> (8 * i)));
}
void Record(std::vector<unsigned char>& b, unsigned type, const std::vector<unsigned char>& body)
{
    Put32(b, type), Put32(b, static_cast<unsigned>(body.size()));
    b.insert(b.end(), body.begin(), body.end());
}
std::vector<unsigned char> Text(const wchar_t* s)
{
    std::vector<unsigned char> o;
    for (; *s; ++s)
        o.push_back(static_cast<unsigned char>(*s & 0xFF)), o.push_back(static_cast<unsigned char>(*s >> 8));
    o.push_back(0), o.push_back(0);
    return o;
}
} // namespace

void Test_mpchat_rules()
{
    using namespace mpchatrules;
    // the store's counts: HDE 0.7.1's 127, vanilla's 32; anything beyond the model's room fails closed
    CHECK(StoreSane(0, 127) && StoreSane(5, 122) && StoreSane(32, 0));
    CHECK(!StoreSane(300, 0) && !StoreSane(0, 300) && !StoreSane(200, 100));
    // "New player: FLvChat" as the writer gives it: the prefix's STYLE 0x3EA8 and card text (the RDLRefNode written inline), the name
    std::vector<unsigned char> b;
    Record(b, 6, {0xA8, 0x3E});
    Record(b, 2, Text(L"New player: "));
    Record(b, 2, Text(L"FLvChat"));
    LineParts p = ParseLine(b.data(), static_cast<unsigned>(b.size()));
    CHECK(p.text == L"New player: FLvChat" && p.style == 0x3EA8 && !p.hasTra && p.records == 3 && p.whole);
    // a received line: TRA (colour, mask) first, then its text; a paragraph break inside reads "\n"
    b.clear();
    std::vector<unsigned char> tra;
    Put32(tra, 0x00FF0000u), Put32(tra, 0xFFFFFF00u);
    Record(b, 1, tra);
    Record(b, 2, Text(L"FLvChat: abc"));
    Record(b, 5, {});
    Record(b, 6, {0x12, 0x5C});
    Record(b, 6, {0x34, 0x12}); // only the first style counts
    p = ParseLine(b.data(), static_cast<unsigned>(b.size()));
    CHECK(p.hasTra && p.tra == 0x00FF0000u && p.traMask == 0xFFFFFF00u && p.text == L"FLvChat: abc\n" && p.style == 0x5C12 && p.whole);
    // cut short (the writer's buffer full, or a record broken off): what was whole is kept, the line marked
    p = ParseLine(b.data(), static_cast<unsigned>(b.size()) - 1);
    CHECK(!p.whole && p.text == L"FLvChat: abc\n" && p.style == 0x5C12);
    p = ParseLine(b.data(), 20);
    CHECK(!p.whole && p.hasTra && p.text.empty());
    CHECK(ParseLine(nullptr, 0).text.empty() && ParseLine(nullptr, 0).whole);
    // a record whose length runs past the end stops the read
    b.clear();
    Put32(b, 2), Put32(b, 1000);
    CHECK(!ParseLine(b.data(), static_cast<unsigned>(b.size())).whole);
    // the tabs
    CHECK(TabCommand(kChatTab) == 0x68 && TabCommand(kGroupTab) == 0x69 && TabCommand(7) == 0);
    CHECK(ActionOfCommand(0x68) == kChatTab && ActionOfCommand(0x69) == kGroupTab && ActionOfCommand(0x66) == 0);
    TabState s;
    CHECK(TabMay(s, kChatTab) == kNotMultiplayer);
    CHECK(TabMay(s, 99) == kNoAction);
    s.multiplayer = true;
    CHECK(TabMay(s, kChatTab) == kNoButton);
    s.button[0] = 0x1000;
    CHECK(TabMay(s, kChatTab) == kOk);
    CHECK(TabMay(s, kGroupTab) == kNoButton);
    s.button[1] = 0x2000;
    CHECK(TabMay(s, kGroupTab) == kOk);
    s.open = 0x68; // the open window's own tab: allowed (the press only cancels a hold, as the strip's word always did)
    CHECK(TabMay(s, kChatTab) == kOk);
    CHECK(RefusalName(kOk)[0] == 0 && RefusalName(kNotMultiplayer)[0] != 0);
    CHECK(TabIndex(kChatTab) == 0 && TabIndex(kGroupTab) == 1 && TabIndex(0) == -1);

    // ---- audit 185_ U5: a line's pieces and colours, the sender's name, the chat line's recipient
    // the pieces: each TEXT record with the TRA / STYLE in force before it
    b.clear();
    std::vector<unsigned char> red, white;
    Put32(red, 0x1D1DBF01u), Put32(red, 0xFFFFFFFFu);
    Put32(white, 0xFFFFFF00u), Put32(white, 0xFFFFFFFFu);
    Record(b, 1, red);
    Record(b, 2, Text(L"Juni: "));
    Record(b, 1, white);
    Record(b, 2, Text(L"On my way."));
    p = ParseLine(b.data(), static_cast<unsigned>(b.size()));
    CHECK(p.segs.size() == 2 && p.segs[0].at == 0 && p.segs[0].tra == 0x1D1DBF01u && p.segs[1].at == 6 && p.segs[1].tra == 0xFFFFFF00u);
    CHECK(p.tra == 0x1D1DBF01u); // (the first TRA stays the line's)
    unsigned rgb = 0;
    CHECK(TraRgb(0x1D1DBF01u, 0xFFFFFFFFu, rgb) && rgb == 0xBF1D1Du);   // the system lines' red (style 0x3EA8)
    CHECK(TraRgb(0x00FF0090u, 0xFFFFFFFFu, rgb) && rgb == 0x00FF00u);   // FLHook's banner, green
    CHECK(TraRgb(0xE0C38700u, 0xFFFFFF00u, rgb) && rgb == 0x87C3E0u);   // the system channel's blue
    CHECK(!TraRgb(0xFFFFFF00u, 0x000000FFu, rgb));                      // a mask that leaves the colour: none
    // a style piece: no TRA, the style in force
    b.clear();
    Record(b, 6, {0xA8, 0x3E});
    Record(b, 2, Text(L"New player:"));
    Record(b, 2, Text(L" FLvChat"));
    p = ParseLine(b.data(), static_cast<unsigned>(b.size()));
    CHECK(p.segs.size() == 2 && !p.segs[1].hasTra && p.segs[1].style == 0x3EA8 && p.segs[1].at == 11);
    // the sender's name: a known player's name and ": " at the start, the longest; every other line whole
    const std::wstring names[] = {L"King", L"Kingsley", L"FLvChat"};
    CHECK(NameLength(L"FLvChat: abc", names, 3) == 7);
    CHECK(NameLength(L"Kingsley: hi", names, 3) == 8);
    CHECK(NameLength(L"King: hi", names, 3) == 4);
    CHECK(NameLength(L"New player: FLvChat", names, 3) == 0);
    CHECK(NameLength(L"FLvChat:abc", names, 3) == 0);
    CHECK(NameLength(L"FLvChat", names, 3) == 0);
    CHECK(NameLength(L"To get a list of available commands", names, 0) == 0);
    // who said a line and what, in which colour (SaidOf): the server's own form (the name a white piece, the words in the channel's colour), its
    // player known or gone since; FLHook's relay (one piece: the known name alone tells it); the system's lines, whole in their colour
    struct Ink
    {
        unsigned at, rgb;
        bool coloured;
    };
    const std::vector<Ink> wire = {{0, 0xFFFFFF, true}, {6, 0x87C3E0, true}};
    for (const unsigned known : {4u, 0u})
    {
        const mpchatrules::Said s = SaidOf(L"King: hold  the\ngate \n", wire, known);
        CHECK(s.name == L"King" && s.words == L"hold the gate" && s.coloured && s.rgb == 0x87C3E0);
    }
    const mpchatrules::Said relay = SaidOf(L"FLvChat: abc", std::vector<Ink>{{0, 0xFFFFFF, true}}, 7), whole = SaidOf(L"Server: abc", std::vector<Ink>{{0, 0x00FF00, true}}, 0);
    CHECK(relay.name == L"FLvChat" && relay.words == L"abc" && whole.name.empty() && whole.words == L"Server: abc" && whole.rgb == 0x00FF00);
    const mpchatrules::Said joined = SaidOf(L"New player: FLvChat", std::vector<Ink>{{0, 0xBF1D1D, true}, {12, 0xBF1D1D, true}}, 0);
    CHECK(joined.name.empty() && joined.words == L"New player: FLvChat" && joined.rgb == 0xBF1D1D);
    CHECK(SaidOf(L"", std::vector<Ink>{}, 0).words.empty() && SaidOf(L"King: ", wire, 4).words.empty() && !SaidOf(L"abc", std::vector<Ink>{}, 0).coloured);
    CHECK(SaidOf(std::wstring(40, L'a') + L": b", std::vector<Ink>{{0, 1, true}, {42, 2, true}}, 0).name.empty()); // (longer than a name)
    // what is new in the log: after the last line read; all of it when that one is gone (a session's end), an entry back under a later stamp too
    const std::vector<EntryKey> log = {{10, 1000}, {20, 1000}, {30, 2000}};
    CHECK(FirstNew(log, {10, 1000}) == 1 && FirstNew(log, {30, 2000}) == 3 && FirstNew(log, {30, 1000}) == 0 && FirstNew(log, {}) == 0 && FirstNew({}, {10, 1000}) == 0);
    // ... the log emptied: a line was read and is not there now, whether others came since or not; never at the first read
    CHECK(Emptied({}, {10, 1000}) && Emptied(log, {30, 1000}) && !Emptied(log, {30, 2000}) && !Emptied(log, {10, 1000}) && !Emptied(log, {}) && !Emptied({}, {}));
    // a line's least age by the game's stamp, its second's start: none for one just taken, wherever in the second, nor without its clock
    CHECK(AgoSec(30000, 30000) == 0 && AgoSec(30999, 30000) == 0 && AgoSec(41999, 30000) == 11 && AgoSec(0, 30000) == 0);
    // the recipient's word from the line's prefix
    CHECK(WordOfPrefix(L" System->") == L"System" && WordOfPrefix(L" Console->") == L"Console" && WordOfPrefix(L" ????->") == L"????");
    CHECK(WordOfPrefix(L"Juni Wu->") == L"Juni Wu" && WordOfPrefix(L"") == L"" && WordOfPrefix(L"->") == L"");
    CHECK(WordOfPrefix(L" System\x2013>") == L"System" && WordOfPrefix(L" A>") == L"A>");
    CHECK(IsPlayer(5) && !IsPlayer(kConsole) && !IsPlayer(kSystem) && !IsPlayer(kGroup));
    // the recipient's steps: the open, active line in multiplayer with its channel table only
    LineState ls;
    CHECK(CycleMay(ls) == kNoLine);
    ls.open = true;
    CHECK(CycleMay(ls) == kNoLine); // (made, but closed: hidden)
    ls.shown = true;
    CHECK(CycleMay(ls) == kLineInactive);
    ls.active = true;
    CHECK(CycleMay(ls) == kLineSingle);
    ls.multiplayer = true;
    CHECK(CycleMay(ls) == kLineNoTable);
    ls.table = true;
    CHECK(CycleMay(ls) == 0);
    CHECK(RefusalName(kLineSingle)[0] != 0 && RefusalName(kRowOff)[0] != 0);
    // the chat line's plate (chatline_page.h PlaceOf): the sheet's place with no page or map (1280x800: 38..726 x 660..746, the pad's
    // 690..746); over one, in the prompt lane: its foot on the lane's, under the pages' content box (0.865 H) and their lowest part
    // (0.889 H), from the side margin, the keyboard's to the right margin, the pad's no further than the screen's middle
    auto near = [](float a, float b) { return a - b < 0.01f && b - a < 0.01f; };
    const chatlinepage::Place sheet = chatlinepage::PlaceOf(1280, 800, false, false, 0.05f, 0.95f);
    CHECK(near(sheet.x0, 38) && near(sheet.x1, 726) && near(sheet.y0, 660) && near(sheet.y1, 746));
    CHECK(near(chatlinepage::PlaceOf(1280, 800, true, false, 0.05f, 0.95f).y0, 690));
    for (int deck = 0; deck < 2; ++deck)
        for (int pad = 0; pad < 2; ++pad)
            for (const float W : {800.0f, 1280.0f, 3840.0f})
            {
                deckmode::g_on = deck != 0;
                const float H = W == 3840 ? 2160.0f : W == 800 ? 600.0f : 800.0f;
                const chatlinepage::Place lp = chatlinepage::PlaceOf(W, H, pad != 0, true, deckmode::SideW(), deckmode::LaneBottomH());
                CHECK(near(lp.y1, deckmode::LaneBottomH() * H) && near(lp.y1 - lp.y0, chatlinepage::kLaneRowH * H) && lp.y0 > 0.895f * H);
                CHECK(near(lp.x0, deckmode::SideW() * W) && lp.x1 > lp.x0 + 0.4f * H);
                CHECK(pad ? lp.x1 <= W / 2 && lp.x1 <= lp.x0 + 0.86f * H + 0.01f : near(lp.x1, W - deckmode::SideW() * W));
            }
    deckmode::g_on = false;
}
