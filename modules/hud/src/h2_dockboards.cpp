// The JOB BOARD's and the NEWS's pages: the store's rows, their icons and pictures, ACCEPT and the server's answer (h2_dockstate.h;
// what is drawn: h2_dockfill_base.h DescribeNotices; the store: core\game\screens\board_screen.h).
#include "h2_dockstate.h"

#include "h2_ask.h"
#include "h2_pics.h"
#include "h2_reads.h" // HudSec
#include "safemem.h"
#include "game/room.h"
#include "game/screens/board_screen.h"

namespace h2dock
{
namespace
{
// The JOB BOARD and the NEWS: the store (boardscreen), its pictures' names from the exe
int NoticeMode() { return g.page == kJobBoard ? boardscreen::kJobs : boardscreen::kNews; }
const char* NoticesMissing(int mode)
{
    // (only the store itself: without it the page has nothing to show but its fault line; any other part missing: the page stands with
    // that part empty and names it, NoticeLacks)
    (void)mode;
    if (!exe::RoomInfoOwner.ok() || !exe::FmtStrFormat.ok() || !exe::PlayerBase.ok())
        return "a symbol of the board's store is missing";
    return nullptr;
}
// the parts the game's data did not give, in plain words ("" none); ACCEPT's answer chained here, at the open (not the first press)
std::wstring NoticeLacks(int mode)
{
    std::vector<std::wstring> parts;
    if (!boardscreen::IconPath(mode, 0))
        parts.push_back(L"the rows' icons");
    if (!boardscreen::IconWord(mode, 0) && !boardscreen::IconWord(mode, 1))
        parts.push_back(L"the icons' words");
    if (!boardscreen::TextureLibrary(mode) || !boardscreen::PictureCallFound(mode))
        parts.push_back(L"the pictures");
    if (!exe::RevealText.ok() || !exe::KnowledgeMap.ok())
        parts.push_back(L"the map's knowledge from these texts");
    if (!exe::BoardOpensHere.ok())
        parts.push_back(L"where the game would open no board");
    if (mode == boardscreen::kJobs)
    {
        std::string why;
        if (!exe::ServerIface.ok() || !exe::OwnClientId.ok() || !boardscreen::InstallRecv(why))
        {
            if (why.empty())
                why = "the server's interface";
            parts.push_back(L"ACCEPT (" + std::wstring(why.begin(), why.end()) + L")"); // (our own words: ASCII)
        }
    }
    std::wstring s;
    for (const std::wstring& p : parts)
        s += (s.empty() ? L"" : L", ") + p;
    if (!s.empty())
        Log("hud2 dock: the %s page stands without: %s", mode == boardscreen::kJobs ? "job board's" : "news's", text::Utf8(s).c_str());
    return s;
}
} // namespace
// The JOB BOARD and the NEWS as tabs of one list, where the room has both doors (its hotspots' kinds are the doors' own: h2_dockfacts.h
// Spec, 3 and 2) and the other's door would open it now (WhyNotHere); one only: none, the page stands alone as before. Each tab its
// window's title and how many it holds
namespace
{
void ReadBeside(Facts& f, bool jobs)
{
    if (bool nothing = false; WhyNotHere(jobs ? kNewsPage : kJobBoard, nothing))
        return f.filters.clear();
    if (!f.filters.empty())
    {
        f.filters[0].word = (*f.words)[kWTitleJobs] + L" " + std::to_wstring(boardscreen::Offers().size());
        f.filters[1].word = (*f.words)[kWTitleNews] + L" " + std::to_wstring(boardscreen::News().size());
        return;
    }
    bool door[2] = {};
    for (const room::Hotspot& h : room::Hotspots())
        for (const int i : {0, 1})
            door[i] = door[i] || (h.ctl && static_cast<int>(h.behaviour) == Spec(i ? kNewsPage : kJobBoard).kind);
    if (!door[0] || !door[1])
        return;
    f.filters.resize(2);
    f.filters[0].id = "jobs", f.filters[0].on = jobs, f.filters[1].id = "news", f.filters[1].on = !jobs;
    ReadBeside(f, jobs);
}
} // namespace
const char* JobsMissing() { return NoticesMissing(boardscreen::kJobs); }
const char* NewsMissing() { return NoticesMissing(boardscreen::kNews); }
void OpenNotices()
{
    if (!g.back)
        g.noticeHand = LogHand();
    g.noticeHand.m.was = ~0u, g.revealed = g.picked = 0, g.noticesOf.clear();
    g.answerFrom = boardscreen::LastAnswer().seq;
    g.facts.lacks = NoticeLacks(g.page == kJobBoard ? boardscreen::kJobs : boardscreen::kNews), g.facts.refused = g.facts.notSent = false;
    Untried(g.noticeUntried, g.page == kJobBoard ? "the job board's page (it reads, reveals and accepts as the game's window does)" : "the news's page (it reads and reveals as the game's window does)");
    Log("hud2 dock: the %s page is open", g.page == kJobBoard ? "job board's" : "news's");
}
// The JOB BOARD's and the NEWS's frame: the store's rows (read again when they change: the offers are drawn anew at a load, an
// accepted one leaves), their icons and pictures by the exe's own names, the row in hand revealed as the window reveals at each
// selection, ACCEPT by the board's one request and its answer (accepted: the board closes, as the window does; refused: MISSION
// REJECTED and the server's reason until another row is taken)
MendAsk NoticeStepOf(const Ins& in, float dt) { return g.noticeHand.text = TextKept(g.noticeHand.text), NoticeStep(g.noticeHand, g.facts, g.windows, in, dt); }
namespace
{
// An offer's terms out of its text, as fields of their own (the maintainer, 18 Dec 2026: "the job type, difficulty and reward as their
// own data fields"): the piece of its text that holds them (boardscreen::OfferTerms, IDS 0x50002) formatted by the game itself, each
// of its lines a label and a value at its first ':' - the install's own words and numbers, a mod's string too - and that piece taken
// out of the text where it stands once. Anything else (no piece, a line with no ':', the piece not found whole in the text): no
// terms, the text whole as the window's - nothing is lost. The LOG's entry of an accepted offer is the same text: the same reader
} // namespace
bool TermsApart(uintptr_t fs, std::wstring& text, std::vector<std::pair<std::wstring, std::wstring>>& out)
{
    auto trim = [](std::wstring s) {
        while (!s.empty() && iswspace(s.back()))
            s.pop_back();
        size_t a = 0;
        while (a < s.size() && iswspace(s[a]))
            ++a;
        return s.substr(a);
    };
    std::wstring t;
    const uintptr_t piece = boardscreen::OfferTerms(fs);
    const size_t at = piece && boardscreen::Formatted(piece, t) && !t.empty() ? text.find(t) : std::wstring::npos;
    std::vector<std::pair<std::wstring, std::wstring>> terms;
    for (size_t from = 0; at != std::wstring::npos && text.find(t, at + 1) == std::wstring::npos && from <= t.size();)
    {
        const size_t end = std::min(t.find(L'\n', from), t.size());
        const std::wstring line = trim(t.substr(from, end - from));
        from = end + 1;
        if (line.empty())
            continue;
        const size_t colon = line.find(L':');
        const std::wstring label = colon == std::wstring::npos ? std::wstring() : trim(line.substr(0, colon)), value = colon == std::wstring::npos ? std::wstring() : trim(line.substr(colon + 1));
        if (label.empty() || value.empty())
        {
            terms.clear();
            break;
        }
        terms.push_back({str::Upper(label), text::Prices(value)});
    }
    if (terms.empty())
        return false;
    text.erase(at, t.size());
    while (at < text.size() && (text[at] == L'\n' || text[at] == L'\r') && (at == 0 || text[at - 1] == L'\n'))
        text.erase(at, 1); // (no empty line left where it stood)
    return out = std::move(terms), true;
}
namespace
{
std::string TermsSaid(const Notice& n) // (the fields as the card shows them, and the text's first words after them)
{
    std::string s;
    for (const auto& [label, value] : n.terms)
        s += " | " + text::Utf8(label) + "=" + text::Utf8(value);
    return n.terms.empty() ? s : s + " | text=" + text::Utf8(n.text.substr(0, 24));
}
// ACCEPT asks first, in the one question box (h2_ask.h): CONFIRM leaves the offer's id for the page's next read, which sends it. A box
// HUD 2 cannot show agrees to nothing
void AskJob(const Notice& n)
{
    const Words& w = *g.facts.words;
    const std::wstring what = (n.word.empty() ? FirstLine(n.title) : n.word) + (n.reward.empty() ? L"" : L" \u00b7 " + n.reward);
    const bool asked = h2ask::Ask({kJobAsk, w[kWAcceptAsk], what, {{w[kWConfirm], [id = n.id] { g.jobAgreed = id; }}, {w[kWCancel], {}}}, 0, 1, false});
    Log("hud2 dock: ACCEPT on [%s]: %s", n.id.c_str(), asked ? "asked" : "no question box can stand now, nothing sent");
}
} // namespace
bool NoticesRead(const MendAsk& a)
{
    Facts& f = g.facts;
    // (the tab beside it: the other's own door, as the room's button asks it - its gate, its missing parts, its fault; refused: this one
    // stands on. Read in the same frame: no frame without a page)
    // (... and it stands as the one before did: the pad's next frame is still a page's, so the button held down goes on being held)
    if (a.beside)
        Door(kAtNavService, Spec(g.page == kJobBoard ? kNewsPage : kJobBoard).kind), g.stands = g.page != kNoPage;
    if (g.page != kJobBoard && g.page != kNewsPage)
        return false;
    if (f.fault)
        return false;
    ReadPlace(f, g.page); // (first: the page's words with it, read at the open's first frame)
    if (!f.words)
        return false;
    const int mode = NoticeMode();
    const bool jobs = mode == boardscreen::kJobs;
    ReadBeside(f, jobs);
    // (the answer first: an accepted offer has left the store by now, and the window closes without revealing the next one)
    bool answered = false;
    if (jobs)
    {
        const boardscreen::Answer& an = boardscreen::LastAnswer();
        if (an.seq != g.answerFrom && !boardscreen::Waiting())
        {
            g.answerFrom = an.seq, answered = true;
            Log("hud2 dock: the job board's answer: %s", an.accepted == 1 ? "accepted: the page closes, as the window does" : "refused");
            if (an.accepted == 1)
                return uisound::Play(uisound::kSwish), Close("a job accepted (the window closes itself, 0x48D440)"), false;
            f.refused = true, f.notSent = false, f.refusal = an.text;
        }
    }
    f.sending = jobs && boardscreen::Waiting();
    const std::vector<uintptr_t> rows = jobs && boardscreen::TestEmptying() ? std::vector<uintptr_t>() : jobs ? boardscreen::Offers() : boardscreen::News();
    Listed(f, f.filters.empty() ? rows.size() : std::max(boardscreen::Offers().size(), boardscreen::News().size())); // (the larger of its tabs)
    // (an offer is its serial, +8: what ACCEPT sends; another offer may come to stand at the same address)
    std::vector<uintptr_t> stamp = rows;
    const auto serial = [](uintptr_t p) {
        u32 v = 0;
        safemem::Read(p + boardscreen::kOfferSerial, &v, 4);
        return v;
    };
    for (size_t i = 0; jobs && i < rows.size(); ++i)
        stamp.push_back(serial(rows[i]));
    if (stamp != g.noticesOf)
    {
        g.noticesOf = std::move(stamp);
        f.notices.clear();
        bool unformatted = false; // (a text that did not format: read again next frame, never a blank title kept)
        auto fmt = [&unformatted](uintptr_t fs) {
            std::wstring s;
            unformatted |= !boardscreen::Formatted(fs, s);
            return s;
        };
        const char* const lib = g.testPicLib.empty() ? boardscreen::TextureLibrary(mode) : g.testPicLib.c_str(); // (TEST `piclib`)
        for (const uintptr_t p : rows)
        {
            Notice n;
            char id[16];
            sprintf_s(id, "%08X", jobs ? serial(p) : static_cast<unsigned>(p));
            n.id = id;
            u32 kind = 0;
            safemem::Read(p + (jobs ? boardscreen::kOfferType : boardscreen::kStoryCategory), &kind, 4);
            n.icon = h2pics::File(boardscreen::IconPath(mode, kind));
            if (const u32 w = boardscreen::IconWord(mode, kind))
                n.word = text::Ids(w);
            n.title = fmt(p + (jobs ? boardscreen::kOfferTitle : boardscreen::kStoryHead));
            n.text = fmt(p + (jobs ? boardscreen::kOfferText : boardscreen::kStoryBody));
            if (jobs)
            {
                int reward = 0;
                safemem::Read(p + boardscreen::kOfferReward, &reward, 4);
                n.dest = fmt(p + boardscreen::kOfferDest), n.reward = text::Prices(boardscreen::Reward(reward));
                static bool said = false;
                if (!TermsApart(p + boardscreen::kOfferText, n.text, n.terms) && !said) // (said once)
                    said = true, Log("hud2 dock: an offer's terms were not found apart in its text: its text stands whole");
                n.text = text::Prices(n.text);
            }
            if (boardscreen::PictureName(mode, p, n.picName))
            {
                if (!g.testPicName.empty())
                    n.picName = g.testPicName;
                n.picLib = lib ? lib : "";
                n.pic = h2pics::Texture(lib, n.picName.c_str());
            }
            f.notices.push_back(std::move(n));
        }
        if (unformatted)
            g.noticesOf.clear();
        f.ticker = jobs ? std::wstring() : boardscreen::Ticker(); // (the window builds it once, at its opening)
    }
    // (the ticker: one line crawling a letter each kTickerLetterS, a pure function of the HUD's clock, whatever the HUD's motion -
    // the maintainer, OW 2165: "calm HUD motion does not affect it"; the rate SlideFit's, lane tight; the window's crawl 50 px a s)
    constexpr double kTickerLetterS = 0.25;
    f.tickerFirst = !jobs && !f.ticker.empty() ? static_cast<int>(static_cast<long long>(hud2::HudSec() / kTickerLetterS) % static_cast<long long>(f.ticker.size())) : -1;
    const bool complete = jobs ? boardscreen::OffersComplete() : boardscreen::NewsComplete();
    f.noticeEmpty = !complete ? (*f.words)[kWWaiting] : jobs ? text::Ids(boardscreen::EmptyIds()) : (*f.words)[kWEmpty];
    const int n = static_cast<int>(f.notices.size());
    LogHand& h = g.noticeHand;
    h.m.row = n ? RowIn(h.m.row, n) : 0;
    h2game::Box strip; // (its strip as last drawn: a picture read, so one that opens)
    f.picOpens = !jobs && h2game::WindowBox(h2::kPartPic, 0, -1, strip);
    f.picPointed = f.picOpens && g.pointed.part == h2::kPartPic;
    if (!f.picOpens)
        h.text = std::max(0, h.text);
    f.row = n ? h.m.row : -1, f.textFirst = h.text;
    // (the reveal: the row in hand when the page opens and at each selection, as the window's; the same row again reveals nothing new)
    const uintptr_t sel = f.row >= 0 ? rows[static_cast<size_t>(f.row)] : 0;
    // (nothing revealed while an answer is awaited; a refusal stands until another row is taken)
    if (sel != g.picked && !answered) // (another row taken: the refusal it stood under goes)
        g.picked = sel, f.refused = f.notSent = false;
    if (answered)
        g.picked = g.revealed = sel;
    else if (sel && sel != g.revealed && !f.sending && boardscreen::Reveal(mode, sel) >= 0) // (marked only when the call ran)
        g.revealed = sel;
    // (the picture's frame: an animated library entry plays its frame rects at its FPS, as the game's library does; one frame)
    for (Notice& m : f.notices)
        if (!m.picName.empty() && h2pics::TextureFrames(m.picLib.c_str(), m.picName.c_str(), m.picFrames, m.picFps) && m.picFrames > 1)
        {
            const int k = static_cast<int>(static_cast<long long>(hud2::HudSec() * static_cast<double>(m.picFps)) % m.picFrames);
            m.pic = h2pics::TextureFrame(m.picLib.c_str(), m.picName.c_str(), k);
        }
    if (jobs && a.accept && sel && !f.sending)
        AskJob(f.notices[static_cast<size_t>(f.row)]);
    // (CONFIRM: the offer asked about, if it is still the row in hand)
    const std::string agreed = std::move(g.jobAgreed);
    g.jobAgreed.clear();
    if (jobs && sel && !f.sending && !agreed.empty() && f.notices[static_cast<size_t>(f.row)].id == agreed)
    {
        std::string why;
        const int r = boardscreen::Accept(sel, why);
        Log("hud2 dock: ACCEPT on row %d: %s", f.row, why.c_str());
        f.sending = boardscreen::Waiting();
        f.refused = f.notSent = r != 0 && r != 2; // (not sent: said on the page in plain words, not only in the log; sent: the last refusal is past)
        if (f.refused)
            f.refusal = std::wstring(why.begin(), why.end());
    }
    return true;
}
void NoticesSaid(std::string& s)
{
    const Facts& f = g.facts;
    s += TitleSaid(g.page) + " row=" + std::to_string(f.row) + " textFirst=" + std::to_string(f.textFirst) + " notices=" + std::to_string(f.notices.size()) + " tabs=" + std::to_string(f.filters.size()) + " empty=[" + text::Utf8(f.noticeEmpty) + "]" +
         " sending=" + std::to_string(f.sending ? 1 : 0) + " refused=" + std::to_string(f.refused ? 1 : 0) + (f.refused ? " refusal=[" + text::Utf8(f.refusal) + "]" : "") +
         (f.lacks.empty() ? "" : " lacks=[" + text::Utf8(f.lacks) + "]") + (f.notSent ? " notSent=1" : "") +
         (f.ticker.empty() ? "" : " tickerFirst=" + std::to_string(f.tickerFirst) + " ticker=[" + text::Utf8(f.ticker) + "]");
    for (const Notice& n : f.notices)
        s += " [" + n.id + " icon=" + std::to_string(n.icon) + " pic=" + std::to_string(n.pic) + ":" + n.picName + (n.picFrames > 1 ? " frames=" + std::to_string(n.picFrames) : "") + (n.word.empty() ? "" : " word=" + text::Utf8(n.word)) + " " + text::Utf8(FirstLine(n.title)).substr(0, 48) +
             (n.dest.empty() ? "" : " | " + text::Utf8(FirstLine(n.dest)).substr(0, 40)) + (n.reward.empty() ? "" : " | " + text::Utf8(n.reward)) + TermsSaid(n) + "]";
}
} // namespace h2dock
