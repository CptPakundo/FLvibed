// The layout sweep of the docked and NeuroNet pages (offline unit A U4; the audit's 157A plan): every page's view
// (modules\hud\src\pages\*\*_view.cpp, linked into the unit build) drawn from a core\game\screens\*_model.h fixture in the frame the
// game gives it (pages\page_kit.h Bounds, no strip read) over 15 screen sizes x HUD Small / Normal / Large x pad / mouse. The
// fixtures hold the longest words the test install has (build\bench\texts.tsv, `flbench texts --install`; none = NOT RUN, a
// failure, unless FLVIBED_SWEEP_BUILTIN=1 asks for the built-in words) in the game's fonts. Each frame's drawn items go through
// hud2_sweep.h with the deck's margin (0.05 of the screen's height); the ground (page_kit.h Ground) is every page's backdrop and is
// left out. Every finding's key (page, rule, owners, size, preset, form) must be in tests\unit\layout_sweep_baseline.txt ("page " lines)
// and every such line must still be found: the baseline only shrinks (FLVIBED_SWEEP_WRITE=1 rewrites the page lines).
// Not covered: the shells' parts (nnpage.cpp, basepage.cpp: INFO's left column, the strip), the game's own text and 3D shown
// through the holes (their places are the game's), the death page's buttons (the game's art places them), TextClipped (records
// nothing: INFO's body, the news ticker).
#include "../../core/game/deckmode.h"
#include "../../core/game/hudsize.h"
#include "../../modules/hud/src/hud2_frame.h"
#include "../../modules/hud/src/hud2_sweep.h"
#include "../../modules/hud/src/pages/mp/chatline_page.h"
#include "../../modules/hud/src/pages/page_kit.h"
#include "../../modules/hud/src/skinkit.h"
#include "../../core/game/screens/board_model.h"
#include "../../core/game/screens/inventory_model.h"
#include "../../core/game/screens/market_model.h"
#include "../../core/game/screens/mpchat_model.h"
#include "../../core/game/screens/mlog_model.h"
#include "../../core/game/screens/nnhelp_model.h"
#include "../../core/game/screens/prices_model.h"
#include "../../core/game/screens/repair_model.h"
#include "../../core/game/screens/shiptrade_model.h"
#include "../../core/game/screens/status_model.h"
#include "../../modules/hud/src/h2/h2_typefaces.h"
#include "../../tools/bench/kitlist.h"

#include "test.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>

// the views (each declared in its page's header; declared here so the test needs nothing of the runtime)
#define FLV_VIEW(ns) namespace ns { void View(const page::ViewIn&, const void*, page::PageState&, page::ViewOut&); }
FLV_VIEW(infopage) FLV_VIEW(mlogpage) FLV_VIEW(deathpage) FLV_VIEW(statuspage) FLV_VIEW(inventorypage) FLV_VIEW(pricespage)
FLV_VIEW(repairpage) FLV_VIEW(shiptradepage) FLV_VIEW(marketpage) FLV_VIEW(boardpage) FLV_VIEW(chatwinpage)
#undef FLV_VIEW

namespace
{
std::wstring WidenP(const std::string& s)
{
    std::wstring w;
    for (size_t i = 0; i < s.size();)
    {
        unsigned c = static_cast<unsigned char>(s[i]);
        const int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        c &= n == 1 ? 0x7F : n == 2 ? 0x1F : n == 3 ? 0x0F : 0x07;
        for (int k = 1; k < n && i + k < s.size(); ++k)
            c = (c << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        w += static_cast<wchar_t>(c);
        i += n;
    }
    return w;
}
// The longest text of each kind (rank 1) in texts.tsv; empty when the file is missing (as navmap_sweep_test.cpp reads it).
std::map<std::string, std::wstring> LongestP(const std::string& path)
{
    std::map<std::string, std::wstring> out;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line))
    {
        if (line.empty() || line[0] == '#')
            continue;
        std::istringstream s(line);
        std::string kind, rank, em, ids, text;
        std::getline(s, kind, '\t'), std::getline(s, rank, '\t'), std::getline(s, em, '\t'), std::getline(s, ids, '\t'), std::getline(s, text);
        if (rank == "1")
            out[kind] = WidenP(text);
    }
    return out;
}

struct SizeP
{
    int w, h;
};
const SizeP kSizesP[15] = {{800, 600},   {1024, 768},  {1280, 720},  {1280, 800},  {1280, 1024}, {1366, 768},  {1600, 900},  {1920, 1080},
                           {1920, 1200}, {2048, 1536}, {2560, 1080}, {2560, 1440}, {3440, 1440}, {3840, 1600}, {3840, 2160}};
const char* PresetNameP(int p) { return p == hudsize::Small ? "S" : p == hudsize::Large ? "L" : "N"; }

// The words the fixtures fill in: the longest of each kind, or a built-in stand-in.
struct Words
{
    std::wstring system, base, faction, ship, good, label, prose;
};

screens::CompareBlock Compare(const Words& w)
{
    screens::CompareBlock b;
    b.ok = true, b.head = L"VS " + pagekit::Upper(w.good), b.slot = L"CLASS 10 GUN", b.headRgb = hud2kit::kChrome, b.versus = true;
    for (const wchar_t* l : {L"Hull damage", L"Shield damage", L"Refire rate", L"Range", L"Energy use"})
        b.rows.push_back({l, L"12,345.6 / S", L"+1,234.5", hud2kit::kFriend});
    return b;
}

// One page in one state: its name in the keys and how it draws (the model lives in the closure).
struct PageCase
{
    const char* name;
    std::function<void(const page::ViewIn&, page::PageState&, page::ViewOut&)> draw;
};

std::vector<PageCase> Cases(const Words& w)
{
    std::vector<PageCase> c;
    {
        auto m = std::make_shared<infobody::Model>();
        m->body.kase = infobody::Case::Target, m->body.title = pagekit::Upper(w.base);
        inforules::Para head, body;
        head.runs.push_back({pagekit::Upper(w.faction), 0, true});
        body.runs.push_back({w.prose, 0, false});
        m->body.paras = {head, body, body};
        c.push_back({"info", [m](const page::ViewIn& in, page::PageState& st, page::ViewOut& o) { infopage::View(in, m.get(), st, o); }});
    }
    {
        auto m = std::make_shared<mlogscreen::Model>();
        m->objective = w.prose, m->mission = true, m->timer = 599, m->here = {false, w.system, w.base}, m->ship = w.ship;
        for (int i = 0; i < 12; ++i)
            m->places.push_back({w.base, w.label, 123456.7f, 0});
        c.push_back({"log", [m](const page::ViewIn& in, page::PageState& st, page::ViewOut& o) { mlogpage::View(in, m.get(), st, o); }});
    }
    {
        auto m = std::make_shared<mlogscreen::DeathModel>(); // (the buttons stand where the game's art has them: not swept)
        c.push_back({"death", [m](const page::ViewIn& in, page::PageState& st, page::ViewOut& o) { deathpage::View(in, m.get(), st, o); }});
    }
    {
        auto m = std::make_shared<statusscreen::Model>();
        statusscreen::Focus* fo = &m->focus; // (the model holds its view's copy of the page's one Focus)
        const wchar_t* heads[statusscreen::kStats] = {L"Rank", L"Worth", L"Next level", L"Ships destroyed", L"Missions completed", L"Total time",
                                                      L"Systems visited", L"Bases visited", L"Jump holes found", L"Fighters killed", L"Freighters killed",
                                                      L"Transports killed", L"Capital ships killed"};
        for (int i = 0; i < statusscreen::kStats; ++i)
            fo->head[i] = heads[i], m->stat[i] = L"123,456,789";
        for (int i = 0; i < 40; ++i)
            m->reps.push_back({static_cast<u32>(i + 1), i, -0.95f + 0.05f * i, w.faction});
        m->shown = m->reps, fo->list.count = static_cast<int>(m->shown.size());
        c.push_back({"status", [m](const page::ViewIn& in, page::PageState& st, page::ViewOut& o) { statuspage::View(in, m.get(), st, o); }});
    }
    {
        auto m = std::make_shared<inventoryscreen::Model>();
        inventoryscreen::Shown* k = &m->shown; // (the model holds its view's copy of the page's kept state)
        for (int i = 0; i < 12; ++i)
        {
            inventoryscreen::Item it;
            it.row = i, it.arch = i + 1, it.name = w.good, it.mounted = i % 2 == 0, it.health = 0.5f, it.count = 9999;
            k->items.push_back(it);
            m->gunLine.push_back(L"HULL 1234/S  SHIELD 1234/S  RANGE 1234 M");
        }
        k->list.count = static_cast<int>(k->items.size());
        const wchar_t* filters[5] = {L"WEAPONS", L"DEFENSIVE", L"COMMODITIES", L"EQUIPMENT", L"ALL"};
        for (int i = 0; i < 5; ++i)
            k->filterWord[i] = filters[i];
        k->load = {12, 12345, 12345, 12345};
        m->root = 1, m->visible = true, m->ship = pagekit::Upper(w.ship), m->inSpace = false;
        m->facts = {true, 12345, 1234, 99, 99, 10, 10, 2, 0};
        m->compare = true, m->block = Compare(w), m->canTag = true, m->canMount = true, m->jetButton = true, m->trade = true;
        m->credits = 999999999, m->cargo = true, m->used = 1234, m->cap = 1234;
        c.push_back({"inventory", [m](const page::ViewIn& in, page::PageState& st, page::ViewOut& o) { inventorypage::View(in, m.get(), st, o); }});
    }
    {
        auto m = std::make_shared<pricesscreen::Model>();
        for (int i = 0; i < 30; ++i)
            m->quotes.push_back({999999 - i, i % 2 == 0, L"SELLS", w.base, w.system});
        m->title = pagekit::Upper(w.good), m->colBase = L"BASE", m->colSystem = L"SYSTEM", m->colBuySell = L"BUY/SELL", m->colPrice = L"PRICE";
        m->here = w.base, m->docked = true, m->cargo = true, m->cap = 1234, m->list.count = static_cast<int>(m->quotes.size());
        c.push_back({"prices", [m](const page::ViewIn& in, page::PageState& st, page::ViewOut& o) { pricespage::View(in, m.get(), st, o); }});
    }
    {
        auto m = std::make_shared<repairscreen::Model>();
        for (int i = 0; i < repairscreen::kRows; ++i)
        {
            repairscreen::Row r;
            r.slot = i, r.ticked = i % 2 == 0, r.health = 0.25f, r.arch = i + 1, r.price = 9999999, r.name = w.good;
            m->rows.push_back(r);
        }
        m->total = 99999999, m->credits = 999999999, m->canMend = true, m->shipName = w.ship, m->shipOk = true, m->shipHull = L"12,345";
        m->compare = Compare(w), m->cardText = w.prose;
        c.push_back({"repair", [m](const page::ViewIn& in, page::PageState& st, page::ViewOut& o) { repairpage::View(in, m.get(), st, o); }});
    }
    {
        auto m = std::make_shared<shiptradescreen::Model>();
        for (int i = 0; i < 3; ++i)
            m->offers.push_back({99999999, i, 38, w.ship, L"VERY HEAVY FIGHTER"});
        m->sel = 0, m->credits = 999999999, m->budget = 999999999, m->own = w.ship, m->canBuy = true, m->need = w.prose, m->compare = true;
        m->cardText = w.prose;
        const wchar_t* labels[shiptradescreen::Model::kStats] = {L"Armor", L"Cargo space", L"Gun mounts", L"Turret mounts", L"Max gun class",
                                                                 L"Max shield class", L"Nanobots", L"Shield batteries", L"Cruise speed"};
        for (int i = 0; i < shiptradescreen::Model::kStats; ++i)
            m->stats[i].label = labels[i], m->stats[i].mine = L"12,345", m->stats[i].diff = L"+12,345", m->stats[i].verdict = shiptradescreen::kBetter;
        m->nStats = shiptradescreen::Model::kStats;
        c.push_back({"ships", [m](const page::ViewIn& in, page::PageState& st, page::ViewOut& o) { shiptradepage::View(in, m.get(), st, o); }});
    }
    for (int mode : {marketscreen::kCommodity, marketscreen::kEquipment, marketscreen::kFinal})
    {
        auto m = std::make_shared<marketscreen::Model>();
        m->mode = mode, m->side = marketscreen::kYours;
        for (int s = 0; s < 2; ++s)
        {
            for (int i = 0; i < 12; ++i)
            {
                marketscreen::Row r;
                r.arch = i + 1, r.row = i, r.count = 9999, r.mounted = s == 0 && i % 2 == 0, r.health = 0.5f, r.deal = marketscreen::kDealGood;
                r.name = w.good, r.slot = L"CLASS 10 GUN", r.price = L"$9,999,999", r.priceRead = r.priceFresh = true, r.need = L"NEEDS LEVEL 38";
                m->rows[s].push_back(r);
            }
            m->list[s].count = static_cast<int>(m->rows[s].size());
        }
        // the dealer's filters as the test install shows them: the game's hint words cut to their first word, a word over 8
        // letters to its short form (market_screen.cpp Read), so these are its longest (the inventory's words above are not cut)
        const wchar_t* filters[5] = {L"WEAPONS", L"AMMO", L"EXTERNAL", L"INTERNAL", L"GOODS"};
        for (int i = 0; i < 5; ++i)
            m->filterWord[i] = filters[i];
        m->cargoRead = true, m->used = 1234, m->cap = 1234, m->guns = 12, m->hull = m->shield = m->energy = 12345;
        m->selected = true, m->canTrade = true, m->slider = true, m->priceText = L"$9,999,999", m->totalText = L"$99,999,999,999";
        m->qty = 9999, m->most = 9999, m->errorHelp = w.prose, m->need = L"NEEDS LEVEL 38", m->yours = w.good, m->canTag = true;
        m->compare = true, m->block = Compare(w), m->volume = 99, m->basePrice = 9999999, m->fits.assign(3, w.good);
        m->shipNet = 999999999, m->tradeIn = 99999999, m->canBuyFinal = true, m->back = true, m->routes = true, m->why = w.prose;
        m->cardText = w.prose;
        const char* name = mode == marketscreen::kCommodity ? "market_commodity" : mode == marketscreen::kEquipment ? "market_equipment" : "market_final";
        c.push_back({name, [m](const page::ViewIn& in, page::PageState& st, page::ViewOut& o) { marketpage::View(in, m.get(), st, o); }});
    }
    for (int mode : {boardscreen::kJobs, boardscreen::kNews})
    {
        auto m = std::make_shared<boardscreen::Model>();
        m->mode = mode, m->sel = 0, m->accept = true;
        for (boardscreen::Row& r : m->rows)
            r.box = true, r.type = L"DESTROY INSTALLATION", r.reward = L"$9,999,999", r.dest = w.base, r.title = w.system, r.difficulty = 99, r.headline = w.label;
        m->jobTotal = 9, m->jobRows = 5, m->reward = L"$9,999,999", m->dest = w.base, m->title = w.system, m->headline = w.label;
        m->tickerText = w.prose, m->ticker = 0;
        c.push_back({mode == boardscreen::kJobs ? "jobs" : "news", [m](const page::ViewIn& in, page::PageState& st, page::ViewOut& o) { boardpage::View(in, m.get(), st, o); }});
    }
    {
        // the CHAT page (multiplayer): a full log (players' lines in the name column, a long system line), both channels, players
        auto m = std::make_shared<mpchat::WindowModel>();
        m->read = true, m->recipient = mpchatrules::kSystem, m->recipientName = L"System Channel", m->system = w.system, m->players = 30;
        m->rows.push_back({mpchatrules::kSystem, 1, 0, true, true, L"System Channel"});
        m->rows.push_back({2, 1, 1, true, true, L"Group Channel"});
        for (int i = 0; i < 30; ++i)
            m->rows.push_back({static_cast<u32>(0x100 + i), 2, i, i != 0, false, w.ship + std::to_wstring(i)});
        m->log.multiplayer = m->log.read = true, m->log.count = 40;
        for (int i = 0; i < 40; ++i)
        {
            mpchat::LogLine& l = m->log.lines[i];
            l.text = i % 3 ? w.ship + L": " + w.prose : w.prose;
            l.nameLen = i % 3 ? static_cast<unsigned>(w.ship.size()) : 0;
        }
        c.push_back({"chat", [m](const page::ViewIn& in, page::PageState& st, page::ViewOut& o) { chatwinpage::View(in, m.get(), st, o); }});
    }
    return c;
}
} // namespace

// The pages in every house's typeface (hud2_kit.h SetLook: in the game this kit's words stand in the type HUD 2 wears): what the base
// face does not run into - a word cut, two parts over each other, something outside - no house's may. Keys as the sweep's (`found`: the base's)
static void HousesP(const std::string& root, const std::vector<PageCase>& cases, const std::set<std::string>& found)
{
    std::vector<std::wstring> loaded;
    WIN32_FIND_DATAW fd = {};
    const std::wstring dir = WidenP(root + "\\modules\\hud\\data\\typefaces\\");
    if (HANDLE h = FindFirstFileW((dir + L"*.ttf").c_str(), &fd); h != INVALID_HANDLE_VALUE)
    {
        do
            if (AddFontResourceExW((dir + fd.cFileName).c_str(), FR_PRIVATE, nullptr) > 0)
                loaded.push_back(dir + fd.cFileName);
        while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    std::ifstream in(root + "\\tools\\bench\\type_scheme.tsv", std::ios::binary);
    h2::TypeScheme types;
    std::string why;
    CHECK(!loaded.empty() && h2::TypeSchemeRead(std::string(std::istreambuf_iterator<char>(in), {}), "type_scheme.tsv", types, why));
    const auto capital = [](const std::wstring& face, int weight) { // (as h2_paint.cpp Atlas::TypeScale reads it)
        render::Raster r;
        if (render::RasterizeFont(r, face.c_str(), 64, weight, L"H"))
            for (const render::RasterGlyph& g : r.glyphs)
                if (g.c == L'H')
                    return static_cast<float>(g.g.h);
        return 0.0f;
    };
    const float base = capital(hud2kit::backend::LabelFace(), 700);
    int faces = 0, fresh = 0;
    float widest = 0;
    std::string widestName;
    std::vector<hud2kit::Drawn> rec;
    for (const h2::TypeFaction& t : types.factions)
    {
        if (t.key == "BASE")
            continue;
        hud2kit::Look look;
        look.face = {WidenP(t.v[h2::kBody].face), t.v[h2::kBody].weight, t.v[h2::kBody].italic};
        const float own = capital(look.face.face, look.face.weight);
        look.scale = own > 0 && base > 0 ? std::max(0.5f, std::min(2.0f, t.share / 100.0f * base / own)) : 1;
        hud2kit::SetLook(&look);
        for (const SizeP& z : {SizeP{800, 600}, SizeP{1024, 768}, SizeP{1280, 800}, SizeP{1920, 1080}, SizeP{2560, 1080}, SizeP{3840, 2160}})
            for (const int preset : {int(hudsize::Normal), int(hudsize::Large)})
                for (const PageCase& pc : cases)
                    for (int pad = 0; pad < 2; ++pad)
                    {
                        const float W = static_cast<float>(z.w), H = static_cast<float>(z.h);
                        hudsize::Apply(preset, H, 100);
                        const pagekit::Frame f = pagekit::Bounds(W, H, deckmode::SideW(), nullptr);
                        page::ViewIn vi{W, H, f.left, f.right, f.top, f.bottom};
                        vi.titleY = f.titleY, vi.pageTop = 0.165f * H, vi.pad = pad != 0;
                        vi.laneY = deckmode::LaneTopH() * H, vi.laneH = (deckmode::LaneBottomH() - deckmode::LaneTopH()) * H;
                        vi.laneMid = (deckmode::LaneTopH() + deckmode::LaneBottomH()) / 2 * H;
                        page::PageState st;
                        page::ViewOut out;
                        CHECK(hud2kit::Begin(kitlist::Device(), z.w, z.h, hud2::KitTextPx(H, hudsize::g_baseK)) && hud2kit::SchemeOn());
                        if (const float w = hud2kit::TextWidth(L"The quick brown fox jumps over the lazy dog", 0.026f * H); z.h == 1080 && z.w == 1920 && w > widest)
                            widest = w, widestName = t.key;
                        CHECK(hud2kit::TextFloor() * look.scale >= textfit::kMinPx - 0.01f); // (no house's text under 14 px after its scale, OW 1278: five fell under it at 800x600)
                        skinkit::SetScreen(W, H);
                        rec.clear(), hud2kit::Record(&rec);
                        pc.draw(vi, st, out);
                        hud2kit::Record(nullptr);
                        hud2kit::End();
                        kitlist::Take();
                        hud2sweep::Frame fr;
                        fr.W = W, fr.H = H, fr.margin = std::min(deckmode::SideW() * W, deckmode::EdgeH() * H);
                        for (const hud2kit::Drawn& d : rec)
                            if (hud2sweep::OwnerOf(d.tag ? d.tag : "") != "ground")
                                fr.items.push_back(hud2sweep::FromDrawn(d));
                        for (const hud2sweep::Finding& x : hud2sweep::Check(fr).findings)
                        {
                            char at[64];
                            snprintf(at, sizeof at, " @%dx%d %s %s", z.w, z.h, PresetNameP(preset), pad ? "pad" : "mouse");
                            const std::string key = std::string(pc.name) + " " + (x.warn ? "WARN " : "FAIL ") + hud2sweep::RuleName(x.rule) + " " + x.what + at;
                            if (!x.warn && !found.count(key))
                                ++fresh, printf("  pages sweep HOUSE %s: %s | %ls\n", t.key.c_str(), key.c_str(), fr.items[static_cast<size_t>(x.a)].text.substr(0, 60).c_str());
                        }
                    }
        ++faces;
        kitlist::DropLetGoPixels();
    }
    hud2kit::SetLook(nullptr);
    for (const std::wstring& p : loaded)
        RemoveFontResourceExW(p.c_str(), FR_PRIVATE, nullptr);
    printf("  pages sweep: %d house typefaces (the widest: %s), %d findings the base face has not\n", faces, widestName.c_str(), fresh);
    CHECK(faces == 12);
    CHECK(fresh == 0);
}

void Test_pages_sweep()
{
    const std::string root = g_test.fixtures + "\\..\\..\\..";
    const std::map<std::string, std::wstring> texts = LongestP(root + "\\build\\bench\\texts.tsv");
    const char* bi = getenv("FLVIBED_SWEEP_BUILTIN");
    const char* full = getenv("FLVIBED_SWEEP_FULL"); // the gate net: the built-in opt-in never applies, texts.tsv is required
    const bool builtin = bi && *bi == '1' && !(full && *full == '1');
    if (g_test.install.empty())
    {
        ++g_test.skipped;
        printf("  pages sweep: NOT RUN (no test install)\n");
        return;
    }
    if (texts.empty() && !builtin)
    {
        ++g_test.failures; // NOT RUN is a failure (fail closed), as the map's sweep
        fprintf(stderr, "%s(%d): NOT RUN: no build\\bench\\texts.tsv: run `flbench texts --install <test install>` (or FLVIBED_SWEEP_BUILTIN=1)\n", __FILE__, __LINE__);
        printf("  pages sweep: NOT RUN (no build\\bench\\texts.tsv)\n");
        return;
    }
    if (texts.empty())
        printf("  pages sweep: BUILT-IN FIXTURES (FLVIBED_SWEEP_BUILTIN=1: the baseline's stale check is off)\n");
    std::string why;
    if (kitlist::Open(kitlist::Source::Install, WidenP(g_test.install), why) != 0)
    {
        printf("  pages sweep: NOT RUN (the install's fonts: %s)\n", why.c_str());
        return;
    }
    auto text = [&](const char* kind, const wchar_t* fallback) { const auto it = texts.find(kind); return it != texts.end() ? it->second : std::wstring(fallback); };
    Words w;
    w.system = text("system", L"New York"), w.base = text("base", L"Planet Manhattan"), w.faction = text("faction", L"Liberty Navy");
    w.ship = text("ship", L"Defender"), w.good = text("good", L"Light Fighter Shield"), w.label = text("resources", L"Mission Rejected");
    w.prose = text("resources_prose", L"Destroy the outpost and return to the base for your reward.");
    const std::vector<PageCase> cases = Cases(w);
    const auto t0 = std::chrono::steady_clock::now();
    std::set<std::string> found;
    int frames = 0, lineFrames = 0, lineFindings = 0;
    std::vector<hud2kit::Drawn> rec;
    mpchat::LineModel typed; // (the open line: a player's name as the recipient, the longest prose typed)
    typed.line = 1, typed.state.open = typed.state.shown = typed.state.multiplayer = typed.state.table = true;
    typed.word = w.ship + L"12345", typed.text = w.prose + L" " + w.prose, typed.maxChars = typed.chars = 127, typed.caret = static_cast<int>(typed.text.size());
    for (const SizeP& z : kSizesP)
        for (int preset : {int(hudsize::Small), int(hudsize::Normal), int(hudsize::Large)})
            for (const PageCase& pc : cases)
                for (int pad = 0; pad < 2; ++pad)
                {
                    const float W = static_cast<float>(z.w), H = static_cast<float>(z.h);
                    hudsize::Apply(preset, H, 100);
                    const pagekit::Frame f = pagekit::Bounds(W, H, deckmode::SideW(), nullptr);
                    page::ViewIn in{W, H, f.left, f.right, f.top, f.bottom};
                    in.titleY = f.titleY, in.pageTop = 0.165f * H, in.pad = pad != 0; // (basepage.cpp PageTop with no strip read)
                    in.laneY = deckmode::LaneTopH() * H, in.laneH = (deckmode::LaneBottomH() - deckmode::LaneTopH()) * H;
                    in.laneMid = (deckmode::LaneTopH() + deckmode::LaneBottomH()) / 2 * H;
                    page::PageState st;
                    page::ViewOut out;
                    CHECK(hud2kit::Begin(kitlist::Device(), z.w, z.h, hud2::KitTextPx(H, hudsize::g_baseK)));
                    skinkit::SetScreen(W, H);
                    rec.clear(), hud2kit::Record(&rec);
                    pc.draw(in, st, out);
                    hud2kit::Record(nullptr);
                    hud2kit::End();
                    kitlist::Take();
                    ++frames;
                    // FLVIBED_SWEEP_DUMP=<file>: every drawn item of every frame as a TSV row (page, size, preset, form, tag, box; one
                    // "frame" row with the content box first), to read where the pages leave room (the chat line's place, audit 185_ U5)
                    if (const char* dump = getenv("FLVIBED_SWEEP_DUMP"); dump && *dump)
                    {
                        static std::ofstream d;
                        if (!d.is_open())
                            d.open(dump, std::ios::binary);
                        const std::string at = std::string(pc.name) + "\t" + std::to_string(z.w) + "\t" + std::to_string(z.h) + "\t" + PresetNameP(preset) + "\t" + (pad ? "pad" : "mouse");
                        char b[160];
                        snprintf(b, sizeof b, "\tframe\t%.1f\t%.1f\t%.1f\t%.1f\t1\n", f.left, f.top, f.right, f.bottom);
                        d << at << b;
                        for (const hud2kit::Drawn& x : rec)
                        {
                            snprintf(b, sizeof b, "\t%s\t%.1f\t%.1f\t%.1f\t%.1f\t%.2f\n", x.tag ? x.tag : "", x.x0, x.y0, x.x1, x.y1, x.alpha);
                            d << at << b;
                        }
                        d.flush();
                    }
                    hud2sweep::Frame fr;
                    fr.W = W, fr.H = H, fr.margin = std::min(deckmode::SideW() * W, deckmode::EdgeH() * H);
                    for (const hud2kit::Drawn& d : rec)
                        if (hud2sweep::OwnerOf(d.tag ? d.tag : "") != "ground")
                            fr.items.push_back(hud2sweep::FromDrawn(d));
                    const hud2sweep::Result r = hud2sweep::Check(fr);
                    for (const hud2sweep::Finding& x : r.findings)
                    {
                        char at[64];
                        snprintf(at, sizeof at, " @%dx%d %s %s", z.w, z.h, PresetNameP(preset), pad ? "pad" : "mouse");
                        // FLVIBED_SWEEP_SHOW=<W>x<H>: each finding at that size with its boxes and the item's text (to read one before fixing it)
                        if (const char* show = getenv("FLVIBED_SWEEP_SHOW"); show && std::string(show) == std::to_string(z.w) + "x" + std::to_string(z.h))
                        {
                            hud2sweep::Result one;
                            one.findings.push_back(x);
                            const std::wstring& t = fr.items[x.a].text;
                            const std::wstring tb = x.b >= 0 ? fr.items[x.b].text : std::wstring(); // (an overlap's second item)
                            printf("  pages sweep SHOW %s%s: %s | %ls | %ls\n", pc.name, at, hud2sweep::Format(one).c_str(), t.substr(0, 60).c_str(), tb.substr(0, 60).c_str());
                        }
                        found.insert(std::string(pc.name) + " " + (x.warn ? "WARN " : "FAIL ") + hud2sweep::RuleName(x.rule) + " " + x.what + at);
                    }
                    // The chat line open over the page (audit 185_ U5 STATE 5): the page as it draws then (in.laneTaken: its mouse hints in
                    // the lane step aside) and the line in the lane (chatline_page.h PlaceOf, the shell's numbers). Nothing of the line may
                    // touch anything of the page, nor stand in the shell's top (the strip, the docked words: everything above the content
                    // box) or outside the screen; the pad's pills keep off the plate by their own rule (promptbar.cpp, the plate a keep-out).
                    // audit 185_ U5 STATE 6 ("Keep the hints, find room"): on the keyboard the page's hints share the lane with the line
                    // (page_kit.h LaneRow, core\game\promptfit.h Share): every hint of the closed frame still drawn, none smaller, no overflow;
                    // on the NeuroNet's pages the line ends left of the strip's CLOSE (nnstrip.cpp CloseLeft), drawn here too.
                    int closedLane = 0;
                    float closedSmall = 1e9f;
                    for (const hud2kit::Drawn& d : rec)
                        if (hud2sweep::OwnerOf(d.tag ? d.tag : "") == "lane")
                            ++closedLane, closedSmall = d.kind == 'T' ? std::min(closedSmall, d.size) : closedSmall;
                    {
                        const std::string nm = pc.name;
                        const bool neuronet = nm == "info" || nm == "log" || nm == "death" || nm == "status" || nm == "inventory" || nm == "chat";
                        page::PageState st2;
                        page::ViewOut out2;
                        CHECK(hud2kit::Begin(kitlist::Device(), z.w, z.h, hud2::KitTextPx(H, hudsize::g_baseK)));
                        skinkit::SetScreen(W, H);
                        const float closeW = hud2kit::TextWidth(L"CLOSE", navlayout::kWordH * H) + 2 * navlayout::kStripPad * H;
                        const float right = neuronet ? W * (1 - deckmode::SideW()) - closeW - 0.02f * H : f.right;
                        rec.clear(), hud2kit::Record(&rec);
                        if (!pad)
                        {
                            in.share.on = true, in.share.left = f.left, in.share.right = right, in.share.drawn = &rec;
                            in.share.need = chatlinepage::Need(&typed, H, false, true), in.share.needMin = chatlinepage::Need(&typed, H, false, false);
                            in.share.needLeast = chatlinepage::Need(&typed, H, false, false, true);
                            in.share.lineTop = deckmode::LaneBottomH() * H - chatlinepage::kLaneRowH * H;
                        }
                        pc.draw(in, st2, out2);
                        in.share = page::ViewIn::LaneShare();
                        if (neuronet && !pad)
                        {
                            hud2kit::RecordTag("strip.close");
                            skinchip::Chip({right + 0.02f * H, deckmode::LaneTopH() * H, W * (1 - deckmode::SideW()), deckmode::LaneBottomH() * H}, L"CLOSE", navlayout::kWordH * H, skinchip::Look::Plain);
                        }
                        page::ViewOut::LinePlan plan;
                        if (!pad)
                        {
                            page::ViewIn::LaneShare sh;
                            sh.left = f.left, sh.right = right, sh.need = chatlinepage::Need(&typed, H, false, true), sh.needMin = chatlinepage::Need(&typed, H, false, false);
                            sh.needLeast = chatlinepage::Need(&typed, H, false, false, true);
                            plan = out2.line.set ? out2.line : pagekit::LaneAlone(sh);
                            if (plan.step == promptfit::kShareOverflow) // (the lane overflows: no room for the hints and the line)
                            {
                                ++lineFindings;
                                printf("  pages sweep CHAT LINE %s @%dx%d %s mouse: the lane overflows\n", pc.name, z.w, z.h, PresetNameP(preset));
                                found.insert(std::string(pc.name) + " FAIL chatline the lane overflows @" + std::to_string(z.w) + "x" + std::to_string(z.h) + " " + PresetNameP(preset) + " mouse");
                            }
                        }
                        const chatlinepage::Place p = pad ? chatlinepage::PlaceOf(W, H, true, true, deckmode::SideW(), deckmode::LaneBottomH())
                                                          : chatlinepage::LaneSpan(plan.x0, right, H, deckmode::LaneBottomH());
                        page::ViewIn li{W, H, p.x0, p.x1, p.y0, p.y1};
                        li.pad = pad != 0, li.laneTaken = true, li.share.words = pad || plan.words, li.share.least = !pad && plan.least;
                        page::PageState ls;
                        page::ViewOut lo;
                        chatlinepage::View(li, &typed, ls, lo);
                        hud2kit::Record(nullptr);
                        hud2kit::End();
                        kitlist::Take();
                        hud2sweep::Frame lf;
                        lf.W = W, lf.H = H;
                        lf.keeps.push_back({"shell", {0, 0, W, f.top}});
                        bool any = false;
                        int openLane = 0;
                        float openSmall = 1e9f;
                        for (const hud2kit::Drawn& d : rec)
                        {
                            const std::string owner = hud2sweep::OwnerOf(d.tag ? d.tag : "");
                            if (owner != "ground")
                                lf.items.push_back(hud2sweep::FromDrawn(d)), any |= owner == "chatline";
                            if (owner == "lane")
                                ++openLane, openSmall = d.kind == 'T' ? std::min(openSmall, d.size) : openSmall;
                        }
                        CHECK(any);
                        ++lineFrames;
                        // (none at any size: audit 185_ U5 STATE 7 brought the 4:3 and 5:4 screens' to none, Share step 5, so a finding
                        // fails here and is never a baseline key)
                        auto report = [&](const std::string& what)
                        {
                            ++lineFindings;
                            printf("  pages sweep CHAT LINE %s @%dx%d %s %s: %s\n", pc.name, z.w, z.h, PresetNameP(preset), pad ? "pad" : "mouse", what.c_str());
                            found.insert(std::string(pc.name) + " FAIL chatline " + what + " @" + std::to_string(z.w) + "x" + std::to_string(z.h) + " " + PresetNameP(preset) + (pad ? " pad" : " mouse"));
                        };
                        if (openLane != closedLane)
                            report("the lane's hints: " + std::to_string(openLane) + " drawn with the line open, " + std::to_string(closedLane) + " closed");
                        if (openSmall < closedSmall - 0.01f)
                            report("a lane hint drawn smaller with the line open");
                        // the line and the strip's CLOSE against everything; the lane's hints against the page only where the closed frame had
                        // no such finding (a moved hint's new overlap)
                        int laneClosed = 0, laneOpen = 0;
                        auto laneIn = [](const hud2sweep::Frame& fx, const hud2sweep::Finding& x)
                        { return (x.a >= 0 && hud2sweep::OwnerOf(fx.items[x.a].tag) == "lane") || (x.b >= 0 && hud2sweep::OwnerOf(fx.items[x.b].tag) == "lane"); };
                        for (const hud2sweep::Finding& x : r.findings)
                            laneClosed += laneIn(fr, x) && !x.warn;
                        for (const hud2sweep::Finding& x : hud2sweep::Check(lf).findings)
                        {
                            const auto ownerAt = [&](int i) { return i >= 0 ? hud2sweep::OwnerOf(lf.items[i].tag) : std::string(); };
                            const bool mine = ownerAt(x.a) == "chatline" || ownerAt(x.b) == "chatline" || ownerAt(x.a) == "strip" || ownerAt(x.b) == "strip";
                            if (mine)
                                report(x.what);
                            else if (laneIn(lf, x) && !x.warn && ++laneOpen > laneClosed)
                                report("a lane hint: " + x.what);
                        }
                    }
                }
    printf("  pages sweep: the chat line in the lane over every page: %d frames, %d findings (every size)\n", lineFrames, lineFindings);
    HousesP(root, cases, found);
    CHECK(lineFrames > 0);
    CHECK(lineFindings == 0);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    const std::string path = root + "\\tests\\unit\\layout_sweep_baseline.txt";
    if (const char* wr = getenv("FLVIBED_SWEEP_WRITE"); wr && *wr == '1')
    {
        std::vector<std::string> keep; // (the other sweeps' lines stay)
        {
            std::ifstream b(path);
            std::string line;
            while (std::getline(b, line))
                if (line.rfind("page ", 0) != 0)
                    keep.push_back(line);
        }
        std::ofstream o(path, std::ios::binary);
        for (const std::string& l : keep)
            o << l << "\n";
        for (const std::string& k : found)
            o << "page " << k << "\n";
    }
    std::set<std::string> known;
    {
        std::ifstream b(path);
        std::string line;
        while (std::getline(b, line))
            if (line.rfind("page ", 0) == 0)
                known.insert(line.substr(5));
    }
    int fresh = 0, stale = 0;
    for (const std::string& k : found)
        if (!known.count(k))
            ++fresh, printf("  pages sweep NEW: %s\n", k.c_str());
    for (const std::string& k : known)
        if (!found.count(k) && !texts.empty())
            ++stale, printf("  pages sweep FIXED (remove from the baseline): %s\n", k.c_str());
    printf("  pages sweep: %zu pages, %d frames, %zu finding keys (%zu in the baseline), %d new, %d fixed, %.0f ms\n", cases.size(), frames, found.size(), known.size(), fresh, stale, ms);
    CHECK(frames > 0);
    CHECK(fresh == 0);
    CHECK(stale == 0);
}
