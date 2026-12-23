// The INVENTORY page: what the player has, the own ship and its figures (h2_dockread.h ReadHold, ReadHoldCard; what is drawn:
// h2_dockfill_inv.h), and what a press does: MOUNT and UNMOUNT docked (dealers.h Mount), JETTISON in space after the question box asked
// and how many (dealers.h Jettison), COMPARE (gamedata::TagCompare, one tag with the equipment dealer's), BEST PRICES.
#include "h2_dockstate.h"

#include "game/gamedata.h"
#include "game/screens/mount_rules.h"

namespace h2dock
{
namespace
{
constexpr u32 kAgainMs = 500;   // read again so often, and at once when what is held changed
constexpr int kAnswerMs = 3000; // a JETTISON or a MOUNT that was sent is waited for so long, at the most (the world runs then)

uint64_t StampOf() // what the player has, what is mounted where and how sound it is
{
    uint64_t h = 1469598103934665603ull;
    auto add = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    for (const dealers::Desc& d : dealers::Held())
    {
        add(d.id), add(d.arch), add(static_cast<uint64_t>(d.count)), add(d.mounted ? 1 : 0), add(static_cast<uint64_t>(lroundf(d.health * 100)));
        for (const char c : d.hp)
            add(static_cast<uint8_t>(c));
    }
    return h;
}
const Good* InHand()
{
    const std::vector<Good>& l = g.facts.goods[kYours];
    return g.facts.row >= 0 && g.facts.row < static_cast<int>(l.size()) ? &l[static_cast<size_t>(g.facts.row)] : nullptr;
}
std::string KeyOfHand() // the row in hand, whatever it stands on now
{
    const Good* const in = InHand();
    return !in ? "" : in->id.empty() ? "hp " + in->hp : in->id;
}
// what a press came to, on the card in hand until the hand moves or the next press ("" nothing to say)
void Tell(const std::wstring& line) { g.said = line, g.holdSaidOf.clear(), g.holdCard.clear(); }
// Y: which and how many in the one question box; JETTISON there leaves them for the page's next read, which sends them
void AskThrow(const Good& in)
{
    const Words& w = *g.facts.words;
    h2ask::Own q;
    q.id = kThrowAsk, q.title = w[kWJettison] + L"?", q.line = in.name;
    q.many = std::make_shared<int>(1), q.most = in.count, q.manyWord = w[kWAmount], q.ofWord = w[kWOf];
    q.answers = {{w[kWJettison], [id = g.facts.hold.id, n = q.many] { g.holdThrow = id, g.holdThrowN = *n; }}, {w[kWCancel], {}}};
    q.first = q.esc = 1;
    const bool asked = h2ask::Ask(std::move(q));
    Tell(asked ? std::wstring() : w[kWNotThrown]);
    Log("hud2 dock: JETTISON on item %d (x%d): %s", g.facts.hold.id, in.count, asked ? "asked" : "no question box can stand now, nothing sent");
}
void Mount()
{
    const int id = g.facts.hold.id;
    const bool on = !g.facts.hold.off;
    g.holdDue = 0;
    const dealers::Change c = dealers::Mount(static_cast<u16>(id), on);
    if (c.refusal == mountrules::kMay)
        g.holdSentAt = flclock::WallMs() | 1;
    // (a refusal of its place or the hold's room the game's line speaks; said on the card too)
    Tell(c.refusal == mountrules::kNoPlace ? (*g.facts.words)[kWNoPlace] : c.refusal == mountrules::kNoRoom ? (*g.facts.words)[kWNoRoom] : std::wstring());
}
} // namespace

const char* HoldMissing() { return dealers::Ready() ? nullptr : "a symbol of the player's list is missing"; }
void OpenHold()
{
    const int filter = g.back ? g.holdHand.filter : 0;
    g.holdHand = HoldHand(), g.holdHand.filter = filter, g.holdStamp = 0, g.holdDue = 0, g.holdCard.clear(), g.holdSaidOf.clear(), g.holdTag = g.holdThrow = 0, g.holdSentAt = 0;
    g.holdHand.m.was = ~0u; // (a key held as the page opens presses nothing until it is let go)
    Untried(g.holdUntried, "the INVENTORY page (MOUNT and JETTISON go out as the game's window sends them)");
    Log("hud2 dock: the INVENTORY page is open");
}
bool HoldWaits() { return g.holdSentAt != 0; }
MendAsk HoldStepOf(const Ins& in, float dt)
{
    g.holdHand.m.text = TextKept(g.holdHand.m.text);
    return HoldStep(g.holdHand, g.facts, g.windows, in, dt);
}
bool HoldRead(const MendAsk& a)
{
    Facts& f = g.facts;
    const u32 now = flclock::WallMs();
    ReadPlace(f, kInventory);
    f.server = space::Multiplayer();
    if (a.mount && f.hold.id && !g.holdSentAt) // (sent and not yet answered: the list still says what it said, a second press would send it again)
        Mount();
    if (a.compare)
        if (const Good* const in = InHand())
            for (const dealers::Desc& d : dealers::Held())
                if (std::to_string(d.id) == in->id)
                    g.holdTag = f.hold.tagged ? 0 : d.id, gamedata::TagCompare(f.hold.tagged ? 0 : d.arch), g.holdCard.clear();
    if (a.jettison && !g.holdSentAt)
        if (const Good* const in = InHand())
            AskThrow(*in);
    const uint64_t stamp = StampOf();
    if (g.holdThrow) // (agreed: sent now, on a frame the world may take it)
    {
        std::string why;
        const int id = g.holdThrow;
        g.holdThrow = 0;
        if (g.paused)
            hostcalls::WorldCommand();
        if (dealers::Jettison(static_cast<u16>(id), g.holdThrowN, why))
            g.holdSentAt = now | 1;
        else
            Tell((*f.words)[kWNotThrown]), Log("hud2 dock: JETTISON on item %d x%d not sent: %s", id, g.holdThrowN, why.c_str());
    }
    else if (const int ms = std::max(0, static_cast<int>(now - g.holdSentAt)); g.holdSentAt && (stamp != g.holdStamp || ms > kAnswerMs))
        Log("hud2 dock: the answer to what was sent %s after %d ms", stamp != g.holdStamp ? "came" : "did NOT come", ms), g.holdSentAt = 0;
    const int filter = g.holdHand.filter;
    const bool other = f.filters.empty() || filter >= static_cast<int>(f.filters.size()) || !f.filters[static_cast<size_t>(filter)].on;
    if (other || stamp != g.holdStamp || static_cast<int>(now - g.holdDue) >= 0)
    {
        const bool fresh = other || stamp != g.holdStamp;
        const std::vector<Good>& had = f.goods[kYours];
        const Good was = !other && !had.empty() ? had[static_cast<size_t>(RowIn(g.holdHand.m.row, static_cast<int>(had.size())))] : Good();
        g.holdStamp = stamp, g.holdDue = (now + kAgainMs) | 1;
        ReadHold(f, filter);
        const std::vector<Good>& l = f.goods[kYours];
        if (fresh)
            g.holdCard.clear();
        if (!was.id.empty()) // (what was in hand stays in hand wherever it stands now)
            for (size_t i = 0; i < l.size(); ++i)
                if (l[i].id == was.id)
                    g.holdHand.m.row = static_cast<int>(i);
    }
    const int n = static_cast<int>(f.goods[kYours].size());
    f.row = n ? g.holdHand.m.row = RowIn(g.holdHand.m.row, n) : -1, f.textFirst = g.holdHand.m.text;
    f.prices = g.holdHand.prices;
    if (const std::string key = std::to_string(filter) + (f.prices ? "p " : " ") + KeyOfHand(); key != g.holdCard)
    {
        if (!g.holdSaidOf.empty() && g.holdSaidOf != key) // (another in hand)
            g.said.clear(), g.holdSaidOf.clear();
        g.holdCard = key, ReadHoldCard(f, g.holdTag);
        if (!g.said.empty())
            f.card.said = {g.said, h2::kToneFair}, g.holdSaidOf = key;
    }
    f.priceTop = g.holdHand.priceTop, f.priceRows = 0;
    const int all = static_cast<int>(f.quotes.size()), top = static_cast<int>(f.priceTop);
    for (h2game::Box b; dockdetail::PricesUp(f) && top + f.priceRows < all && h2game::WindowBox(h2::kPartRow, 1, top + f.priceRows, b);)
        ++f.priceRows;
    f.priceRows = f.priceRows ? f.priceRows : all;
    return true;
}
void HoldSaid(std::string& s)
{
    const Facts& f = g.facts;
    const HoldPage& h = f.hold;
    s += TitleSaid(kInventory) + " filter=" + std::to_string(g.holdHand.filter) + " row=" + std::to_string(f.row) + " docked=" + std::to_string(h.docked ? 1 : 0) + " ship=[" + text::Utf8(h.ship) + "|" + text::Utf8(h.kind) + "]";
    for (const h2::WinStat& q : h.figures)
        s += "[" + text::Utf8(q.label) + "=" + text::Utf8(q.value.s) + "]";
    s += " id=" + std::to_string(h.id) + " mounts=" + std::to_string(h.mounts) + (h.off ? "off" : "") + " throws=" + std::to_string(h.throws) + " tags=" + std::to_string(h.tags) + (h.tagged ? "on" : "") + " waits=" + std::to_string(g.holdSentAt ? 1 : 0) +
         " prices=" + std::to_string(f.prices) + "/" + std::to_string(f.quotes.size()) + " rows=" + std::to_string(f.goods[kYours].size());
    for (const Good& q : f.goods[kYours])
        s += " [" + (q.id.empty() ? "hp " + q.hp : q.id) + " " + text::Utf8(q.name) + (q.count > 1 ? " x" + std::to_string(q.count) : "") + (q.mounted ? " on " + q.hp : "") + "|" + text::Utf8(q.cls) + "|" + text::Utf8(q.figures) +
             (std::find(f.against.begin(), f.against.end(), q.id) != f.against.end() && !q.id.empty() ? "|VS" : "") + "]";
    s += " card=[" + text::Utf8(f.card.name.s) + "|" + text::Utf8(f.card.kind.s) + "|" + text::Utf8(f.card.said.s) + "|" + text::Utf8(f.card.against);
    for (const h2::WinStat& q : f.card.stats)
        s += "|" + text::Utf8(q.label) + "=" + text::Utf8(q.value.s) + (q.change.s.empty() ? "" : " " + text::Utf8(q.change.s));
    s += "]";
}
} // namespace h2dock
