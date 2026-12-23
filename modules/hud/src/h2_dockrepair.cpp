// The repair page: the rows by the repair window's rule, the ticks, REPAIR asked once (h2_dockstate.h; what is drawn:
// h2_dockfill_base.h DescribeRepair; the rule: core\game\dealers.h Mends).
#include "h2_dockstate.h"

#include "h2_pics.h"

namespace h2dock
{
namespace
{
constexpr u32 kMendWaitMs = 5000; // a REPAIR sent waits so long at most for the server's cash answer before another may be sent
} // namespace
const char* RepairMissing() { return dealers::MendReady() ? nullptr : "a symbol of the repair rule is missing"; }
void OpenRepair() // (the repair window's rule, dealers::Mends)
{
    if (!g.back) // (a REPAIR sent and not yet answered stays so across a close and an open: never sent twice)
        g.mend = MendHand();
    g.mend.pop = kPopNone, g.mend.was = ~0u, g.mendCard.clear();
    Untried(g.mendUntried, "the repair page (it sends as the game's window does)", "OW 2030");
    Log("hud2 dock: the repair page is open");
}
namespace
{
// The repair page's frame: the rows read by the window's rule (dealers::Mends; again while REPAIR's answers arrive), the hand's
// ticks on them, its press; REPAIR only after the pop-up's CONFIRM, with DoRepair's own sends
std::string MendId(const dealers::Mend& m) { return m.kind == 0 ? "hull" : (m.kind == 1 ? "g" : "i") + std::to_string(m.id); }
// the repair's game calls behind a guard (the game's bad memory: refused, never a crash; Safe's rule): the rows read, the REPAIR sent
void MendsInto(std::vector<dealers::Mend>* out) { *out = dealers::Mends(); }
bool MendsGuarded(std::vector<dealers::Mend>* out)
{
    __try
    {
        return MendsInto(out), true;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return false;
    }
}
void RepairInto(const std::vector<dealers::Mend>* ticked, int* sent) { *sent = dealers::Repair(*ticked); }
bool RepairGuarded(const std::vector<dealers::Mend>* ticked, int* sent)
{
    __try
    {
        return RepairInto(ticked, sent), true;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return false;
    }
}
// false: the rows did not read (a fault): the last ones stand
bool ReadMends()
{
    std::vector<dealers::Mend> mends;
    if (!MendsGuarded(&mends))
        return false;
    g.facts.mends.clear();
    const std::vector<dealers::Desc> held = dealers::Held();
    for (const dealers::Mend& m : mends)
    {
        MendRow r;
        r.id = MendId(m);
        r.name = text::Ids(m.ids), r.health = m.health, r.cost = m.cost, r.ticked = !Left(g.mend, r.id);
        if (r.hull = m.kind == 0; m.kind != 2) // (the hull's and a part's basis: their hit points, dealers.h Mend)
            r.whole = m.basis;
        for (const dealers::Desc& d : held)
            if (m.kind == 2 && d.id == m.id)
                r.arch = d.arch, r.mounted = d.mounted, r.pic = h2pics::Item(d.arch);
        g.facts.mends.push_back(r);
    }
    Listed(g.facts, mends.size());
    return true;
}
} // namespace
MendAsk RepairStep(const Ins& in, float dt) { return g.mend.text = TextKept(g.mend.text), MendStep(g.mend, g.facts, g.windows, in, dt); }
bool RepairRead(const MendAsk& asked)
{
    MendAsk a = asked;
    g.facts.ship.credits = baseinfo::Credits();
    // (a REPAIR sent waits for the server's answer - its cash - before another is sent: a second CONFIRM in the latency would
    // charge twice. Answered when the credits move; given up after kMendWaitMs, said)
    const u32 now = flclock::WallMs();
    if (g.mendSentAt && g.facts.ship.credits != g.mendCredits)
        g.mendSentAt = 0, g.said.clear();
    else if (g.mendSentAt && now - g.mendSentAt > kMendWaitMs)
        g.mendSentAt = 0, g.said.clear(), Log("hud2 dock: REPAIR: no answer of the server's in %u ms (credits unchanged): another may be sent", kMendWaitMs);
    if (a.repair && g.mendSentAt)
        a.repair = false, Log("hud2 dock: REPAIR asked again before the server answered the first: not sent");
    if (a.repair)
    {
        std::vector<dealers::Mend> all, ticked;
        int sent = -1;
        if (!MendsGuarded(&all))
            return Log("FATAL: hud2 dock: a bad read as REPAIR was confirmed (its rows): nothing sent; the page stands with its fault line"), Faulted(kWFaultPress), false;
        for (const dealers::Mend& m : all)
            if (!Left(g.mend, MendId(m)))
                ticked.push_back(m);
        if (!RepairGuarded(&ticked, &sent)) // (dealers::Repair sends the cash last: a fault before it charged nothing)
            return Log("FATAL: hud2 dock: a bad read as REPAIR was sent; the page stands with its fault line"), Faulted(kWFaultPress), false;
        Log("hud2 dock: REPAIR confirmed: %s (credits %lld before)", sent < 0 ? "nothing sent" : ("sent, " + std::to_string(sent)).c_str(), g.facts.ship.credits);
        if (sent > 0)
            g.mendSentAt = now | 1, g.mendCredits = g.facts.ship.credits;
        g.mend.left.clear();
    }
    g.facts.sending = g.mendSentAt != 0; // (said on the page, with no REPAIR to press meanwhile: h2_dockfacts.h MayRepair)
    ReadPlace(g.facts, kRepair);
    if (!ReadMends() && !ReadFaulted("the repair rows")) // (each frame: the server's answers - its cash, its hull, its lists - land in their own frames)
        return false;
    g.facts.row = g.facts.mends.empty() ? -1 : RowIn(g.mend.row, static_cast<int>(g.facts.mends.size()));
    g.facts.pop = g.mend.pop, g.facts.textFirst = g.mend.text;
    // (the card read again as the row in hand or its health changes, not each frame)
    const MendRow* const in = g.facts.row >= 0 ? &g.facts.mends[static_cast<size_t>(g.facts.row)] : nullptr;
    const std::string key = in ? in->id + "|" + std::to_string(in->health) : std::string("none");
    if (key != g.mendCard)
        ReadMendCard(g.facts, in), g.mendCard = key;
    return true;
}
void RepairSaid(std::string& s)
{
    s += " mendRow=" + std::to_string(g.mend.row) + " mendPop=" + std::to_string(g.mend.pop) + " total=" + std::to_string(MendTotal(g.facts));
    for (const MendRow& m : g.facts.mends)
        s += " [" + m.id + " " + text::Utf8(m.name) + " " + std::to_string(m.cost) + " " + std::to_string(lroundf(m.health * 1000.0f)) + "/1000" + (m.ticked ? " TICKED" : " LEFT") + "]";
    s += TitleSaid(kRepair) + " acts="; // (the prompts' words and the pop-up's, for the press drive's repair row)
    for (const h2::Window& w : g.windows)
        for (const auto& a : w.acts)
            s += w.id == "prompts" || w.id == "pop" ? "[" + text::Utf8(a.word) + "]" : "";
}
} // namespace h2dock
