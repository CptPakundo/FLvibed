// The INFO page: in space who flies in this system, the places found, the ships near, the zone's or the target's words; docked who keeps
// an office here, what the base sells, its card (h2_dockstate.h; what is drawn: h2_dockfill_info.h; the game's own words for it:
// core\game\screens\nnhelp_screen.h Compose).
#include "h2_dockstate.h"

#include "h2/h2_kinds.h" // Dist
#include "game/gamedata.h"
#include "game/hudinfo.h"
#include "game/screens/places_screen.h"
#include "game/screens/status_rules.h"

namespace h2dock
{
namespace
{
constexpr u32 kAgainMs = 2000; // the lists are read again so often: the places and the ships, how far they are
constexpr int kShipRows = 12;  // the ships near have this many rows, however many there are: they come and go, the panel stands
// The market's headings of a docked card (InfoMarket 0x476080) and the line of one with nothing in it; which list each goes to
constexpr u32 kShipsSold = 0x669, kGoodsSold = 0x668, kGoodsWanted = 0x667, kGearSold = 0x66A, kNothing = 0x67B;

void Factions(InfoList& l, const std::vector<gamedata::Faction>& all)
{
    float whole = 0;
    for (const gamedata::Faction& f : all)
        whole += f.weight;
    l.rows.clear();
    for (const gamedata::Faction& f : all)
    {
        h2::WinRow r;
        float v = f.standing;
        gamedata::Standing(f.nick, v);
        const statusrules::Band b = statusrules::BandOf(v);
        const float part = whole > 0 ? 100 * f.weight / whole : 0;
        r.id = f.nick, r.name.s = text::Ids(f.nameIds);
        if (r.name.s.empty())
            continue;
        r.cells = {h2::WinCell{h2::kCellWord, {statusrules::BandWord(b), ToneOfBand(b)}},
                   h2::WinCell{h2::kCellWord, {part < 0.5f ? L"< 1 %" : std::to_wstring(lroundf(part)) + L" %", h2::kToneWord}}};
        l.rows.push_back(r);
    }
}
void Near(InfoPage& p)
{
    std::vector<screens::Place> places, ships;
    screens::ReadPlaces(places, ships);
    p.lists[kInfoPlaces].rows.clear(), p.lists[kInfoNear].rows.clear();
    for (const screens::Place& q : places)
    {
        h2::WinRow r;
        r.id = std::to_string(p.lists[kInfoPlaces].rows.size()), r.name.s = q.name, r.sub = {q.what, h2::kToneQuiet}, r.cells = h2::WordCells({h2::Dist(q.distance), h2::kToneWord});
        p.lists[kInfoPlaces].rows.push_back(r);
    }
    for (const screens::Place& q : ships)
    {
        h2::WinRow r;
        const statusrules::Band b = statusrules::BandOf(q.attitude);
        r.id = std::to_string(p.lists[kInfoNear].rows.size()), r.name = {q.name, ToneOfBand(b)};
        r.cells = {h2::WinCell{h2::kCellWord, {q.what, h2::kToneQuiet}}, h2::WinCell{h2::kCellWord, {h2::Dist(q.distance), h2::kToneWord}}};
        p.lists[kInfoNear].rows.push_back(r);
    }
}
// The space card's first line, "<System> System, <sector>": the sector
std::wstring SectorOf(const infobody::Body& b)
{
    const std::wstring line = b.paras.empty() ? std::wstring() : b.paras[0].Text(), mid = text::Ids(1377);
    const size_t at = mid.empty() ? std::wstring::npos : line.find(mid);
    return at == std::wstring::npos ? std::wstring() : str::Upper(Bare(line.substr(at + mid.size())));
}
// docked: the base's services and its card, the market's sections into their lists
void BaseWords(InfoPage& p, const infobody::Body& body, const Words& w)
{
    const gamedata::BaseFacts& b = gamedata::Base(fl::PlayerBase());
    h2::WinCard& k = p.card;
    k = h2::WinCard();
    const std::wstring system = str::Upper(baseinfo::SystemName());
    k.name = {baseinfo::BaseName(), h2::kToneWord}, k.kind = {w[kWBase] + (system.empty() ? L"" : dockdetail::kDot + w[kWSystem] + L" " + system), h2::kToneQuiet};
    if (const std::wstring offers = screens::Offers(b); !offers.empty())
        k.stats.push_back({w[kWServices], {offers, h2::kToneWord}}), k.stats.back().wrap = 2;
    if (b.offersMax > 0)
        k.stats.push_back({w[kWJobOffers], {b.offersMin == b.offersMax ? std::to_wstring(b.offersMax) : std::to_wstring(b.offersMin) + L" - " + std::to_wstring(b.offersMax), h2::kToneWord}});
    static const struct
    {
        u32 head;
        int list, cell; // (cell: of the market's two prices, what it sells and what it buys)
    } kSections[] = {{kShipsSold, kInfoPlaces, -1}, {kGoodsSold, kInfoNear, 0}, {kGoodsWanted, kInfoNear, 1}, {kGearSold, kInfoGear, -1}};
    const std::wstring nothing = Bare(text::InfoCard(kNothing));
    int in = -1;
    bool gap = false;
    for (size_t i = 1; i < body.paras.size(); ++i) // (the first line is the base's and the system's names)
    {
        const inforules::Para& q = body.paras[i];
        const std::wstring line = Bare(q.Text());
        // (a heading is told by its words alone: these cards may be plain strings, under no heading style; its section lasts as long as its
        // items' lines, which start with a space, and blank ones)
        inforules::MarketItem m;
        const bool item = in >= 0 && inforules::MarketItemOf(q, m);
        if (!item && !line.empty())
        {
            in = -1;
            for (int s = 0; s < 4; ++s)
                if (Bare(text::InfoCard(kSections[s].head)) == line)
                    in = s, p.lists[kSections[s].list].stands = true;
        }
        if (in < 0)
        {
            Add(k.paras, q, gap);
            continue;
        }
        InfoList& l = p.lists[kSections[in].list];
        if (!item || m.name == nothing || line == nothing)
            continue;
        h2::WinRow r;
        r.id = std::to_string(l.rows.size()), r.name.s = m.name;
        if (kSections[in].cell >= 0)
            r.cells.resize(2), r.cells[static_cast<size_t>(kSections[in].cell)].text = {m.price, h2::kToneMoney};
        l.rows.push_back(r);
    }
}
// in space: the target's words, with none the zone's
void SpaceWords(InfoPage& p, const infobody::Body& body)
{
    h2::WinCard& k = p.card;
    k = h2::WinCard();
    size_t from = 0;
    if (body.kase == infobody::Case::Target)
        k.name = {body.title, h2::kToneWord};
    else if (body.kase == infobody::Case::Space)
    {
        for (from = 1; from < body.paras.size() && Bare(body.paras[from].Text()).empty();)
            ++from;
        if (from < body.paras.size())
            k.name = {Bare(body.paras[from].Text()), h2::kToneWord}, ++from;
    }
    bool gap = false;
    for (size_t i = from; i < body.paras.size(); ++i)
        Add(k.paras, body.paras[i], gap);
}
} // namespace

std::vector<h2::WinPara> CardWords(const std::vector<inforules::Para>& paras)
{
    std::vector<h2::WinPara> out;
    bool gap = false;
    for (const inforules::Para& q : paras)
    {
        const std::wstring line = Bare(q.Text());
        bool head = false; // (the market's headings, told by their words: BaseWords)
        for (const u32 ids : {kShipsSold, kGoodsSold, kGoodsWanted, kGearSold})
            head = head || (!line.empty() && Bare(text::InfoCard(ids)) == line);
        if (!head)
            Add(out, q, gap);
        else
            out.push_back(h2::WinPara{h2::WinText{str::Upper(line), h2::kToneQuiet}, true}), gap = true;
    }
    return out;
}

void SectorInto(Facts& f)
{
    if (fl::PlayerBase())
        return g.sectorDue = 0, void();
    if (const u32 now = flclock::WallMs(); !g.sectorDue || static_cast<int>(now - g.sectorDue) >= 0)
        g.sectorDue = (now + kAgainMs) | 1, g.sector = SectorOf(infobody::Compose(0));
    const std::wstring end = dockdetail::kDot + g.sector;
    if (!g.sector.empty() && !(f.place.size() >= end.size() && f.place.compare(f.place.size() - end.size(), end.size(), end) == 0))
        f.place += f.place.empty() ? g.sector : end;
}
// (the lists as last drawn: left to right, top to bottom in a column; the row at each one's top; which has the hand, and where in it)
void ListsRead()
{
    Facts& f = g.facts;
    InfoPage& p = f.info;
    std::vector<std::pair<float, int>> at;
    for (int i = 0; i < kInfoLists; ++i)
        if (h2game::Box b; p.lists[i].stands && h2game::WindowBox(h2::kPartList, i, -1, b))
            at.push_back({roundf(b.x0) * 10000 + b.y0, i}), p.lists[i].top = static_cast<int>(h2::WinHitOf(b.subject).index);
    std::sort(at.begin(), at.end());
    p.order.clear();
    for (const auto& q : at)
        p.order.push_back(q.second);
    const int n = static_cast<int>(p.lists[g.info.list].rows.size());
    p.hand = g.info.list, f.row = n ? g.info.m.row = RowIn(g.info.m.row, n) : -1, f.textFirst = g.info.m.text;
}
void OpenInfo()
{
    g.info = InfoHand(), g.infoWords = infobody::Model(), g.infoDue = 0;
    g.info.m.was = ~0u; // (a shoulder still held from the page before steps no second window)
    Untried(g.infoUntried, "the INFO page (it reads what the game's window composes)");
    Log("hud2 dock: the INFO page is open");
}
MendAsk InfoStepOf(const Ins& in, float dt)
{
    g.info.m.text = TextKept(g.info.m.text);
    MendAsk a = InfoStep(g.info, g.facts, g.windows, in, dt);
    if (const int map = a.map ? MapTab() : -1; map >= 0)
        a.room.ask = kAskRoom, a.room.index = map, Log("hud2 dock: INFO: SHOW ON MAP");
    return a;
}
bool InfoRead(const MendAsk&)
{
    Facts& f = g.facts;
    InfoPage& p = f.info;
    const bool first = !g.infoDue;
    const u32 now = flclock::WallMs();
    p.docked = fl::PlayerBase() != 0, f.server = space::Multiplayer();
    ReadPlace(f, kInfo);
    // (the words: at the open and for another target, as the game's window takes them)
    const bool words = first || infobody::Target() != g.infoOf;
    const bool fresh = words && infobody::Read(g.infoWords);
    g.infoOf = infobody::Target();
    if (first || static_cast<int>(now - g.infoDue) >= 0)
    {
        g.infoDue = (now + kAgainMs) | 1;
        p.lists[kInfoFactions].stands = true;
        Factions(p.lists[kInfoFactions], p.docked ? gamedata::Base(fl::PlayerBase()).factions : gamedata::System(fl::PlayerSystem()).factions);
        if (!p.docked)
            Near(p), p.lists[kInfoPlaces].stands = p.lists[kInfoNear].stands = true;
    }
    if (fresh && p.docked)
        BaseWords(p, g.infoWords.body, *f.words);
    else if (fresh)
        SpaceWords(p, g.infoWords.body);
    if (first)
    {
        for (InfoList& l : p.lists)
            l.most = std::max(1, static_cast<int>(l.rows.size()));
        p.lists[kInfoNear].most = p.docked ? p.lists[kInfoNear].most : kShipRows;
        // (in space they stand where there are words now, or where the world runs on and the next zone or target may bring them)
        p.words = p.docked || !p.card.name.s.empty() || !p.card.paras.empty() || g.live;
    }
    ListsRead();
    f.goalMap = MapTab() >= 0;
    return true;
}
void InfoSaid(std::string& s)
{
    const Facts& f = g.facts;
    const InfoPage& p = f.info;
    s += TitleSaid(g.page) + " docked=" + std::to_string(p.docked ? 1 : 0) + " place=[" + text::Utf8(f.place) + "] hand=" + std::to_string(p.hand) + " row=" + std::to_string(f.row) + " order=";
    for (const int i : p.order)
        s += std::to_string(i);
    for (int i = 0; i < kInfoLists; ++i)
    {
        const InfoList& l = p.lists[i];
        if (!l.stands)
            continue;
        s += " list" + std::to_string(i) + "=" + std::to_string(l.rows.size()) + "/" + std::to_string(l.most) + "@" + std::to_string(l.top);
        for (size_t r = 0; r < l.rows.size() && r < 4; ++r)
        {
            s += " [" + text::Utf8(l.rows[r].name.s) + (l.rows[r].sub.s.empty() ? "" : "|" + text::Utf8(l.rows[r].sub.s));
            for (const h2::WinCell& c : l.rows[r].cells)
                s += "|" + text::Utf8(c.text.s);
            s += "]";
        }
    }
    s += " words=" + std::to_string(p.words ? 1 : 0) + " card=[" + text::Utf8(p.card.name.s) + "|" + text::Utf8(p.card.kind.s);
    for (const h2::WinStat& st : p.card.stats)
        s += "|" + text::Utf8(st.label) + "=" + text::Utf8(st.value.s);
    for (const h2::WinPara& q : p.card.paras)
        s += "|" + text::Utf8(FirstLine(q.text.s)).substr(0, 60);
    s += "]";
}
} // namespace h2dock
