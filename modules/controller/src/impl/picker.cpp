// The target picker: a pad-native list of objects by category with native target preview, input and drawing.
#include "picker.h"

#include "game/hudsize.h"
#include "game/events.h"
#include "game/aim.h"
#include "game/contactlist.h"
#include "ui/views.h"
#include "ui/flightmodal.h"
#include "ui/ease.h"
#include "host.h"
#include "log.h"

#include <algorithm>
#include <sstream>

// (ASCII only: the build reads the sources as cp1252, so non-ASCII text goes in as \u escapes)
namespace picker
{
using namespace flightmodal;

enum Cat
{
    Threats,
    Mission,
    Navigation,
    Ships,
    Loot,
    CatCount
};
static const wchar_t* kCatNames[CatCount] = {L"THREATS", L"MISSION", L"NAVIGATION", L"SHIPS", L"LOOT"};

struct Row
{
    u32 id = 0;
    bool waypoint = false; // the mission waypoint (the HUD's "Mission Waypoint": space::SelectFirstWaypoint selects it)
    bool attacker = false; // a ship with the player targeted
    float nav[3] = {};     // the waypoint row: the objective's navmarker
    std::wstring name;
    float dist = 0;
    u32 colour = kWhite;           // the HUD's attitude colour
    const wchar_t* action = L""; // what A would start on it (ATTACK / DOCK / GOTO, the game's word / TRACTOR)
};

static bool g_open = false;
static int g_cat = Threats;
static int g_focus = 0;
static int g_scroll = 0;
static std::vector<Row> g_rows[CatCount];
static float g_rebuildIn = 0;
static u32 g_prevTarget = 0; // the player's target when the picker opened (B restores it)
static u32 g_previewed = 0;  // the row last selected as a preview (0 none; ~0u the waypoint)
static Edges g_edges;
static int g_lastVisible = 0;
constexpr int kVisible = 7;

static const Row* Focused()
{
    const std::vector<Row>& rows = g_rows[g_cat];
    return g_focus >= 0 && g_focus < static_cast<int>(rows.size()) ? &rows[g_focus] : nullptr;
}

// Selects a row's object natively (the game's own USER_SET_TARGET path, filter-independent) - the preview the target
// box follows, and the selection A keeps.
static void Select(const Row& r)
{
    bool ok;
    if (r.waypoint)
        // the player's list first; a mission navmarker outside it (M01 "Fly to Waypoint": the list was
        // empty, "select 0 refused") becomes the player's waypoint at the marker, as the nav map would set it
        ok = space::SelectFirstWaypoint() != 0 || space::SetWaypoint(r.nav) != 0;
    else
        ok = space::SetTarget(r.id);
    views::ApNoteSelect(false); // (a preview, not the player's pick yet: the autopilot's fight does not take it as an order)
    g_previewed = r.waypoint ? ~0u : r.id;
    if (!ok)
        events::Push("picker: select %u refused", r.id);
}

static void Preview()
{
    const Row* r = Focused();
    if (!r)
        return;
    const u32 want = r->waypoint ? ~0u : r->id;
    if (want == g_previewed || (!r->waypoint && fl::TargetId() == r->id))
    {
        g_previewed = want;
        return;
    }
    Select(*r);
}

static void KeepVisible();
// (`fresh`: as it opens)
static void Rebuild(bool fresh = false)
{
    const Row* f = Focused();
    const u32 keepId = f ? (f->waypoint ? ~0u : f->id) : 0;
    for (std::vector<Row>& v : g_rows)
        v.clear();
    const std::vector<space::Contact> all = space::Contacts();
    u32 mids[32];
    const int mn = views::ApMissionObjects(mids, 32, all);
    for (const space::Contact& c : all)
    {
        if (c.health == 0 || !c.id)
            continue; // destroyed
        Row r;
        r.id = c.id;
        r.dist = c.distance;
        r.name = ContactName(c);
        const bool mission = std::find(mids, mids + mn, c.id) != mids + mn;
        if (c.type & space::kLoot)
        {
            r.action = L"TRACTOR";
            g_rows[Loot].push_back(r);
            if (mission)
                g_rows[Mission].push_back(r);
            continue;
        }
        if (c.ship)
        {
            const bool hostile = (c.attitudeAsked && attitude::Hostile(c.attitude)) || c.preHostile;
            r.colour = AttitudeColour(c.attitude, c.attitudeAsked);
            r.attacker = c.targetsPlayer;
            r.action = hostile ? L"ATTACK" : L"GOTO";
            g_rows[hostile ? Threats : Ships].push_back(r);
            if (mission)
                g_rows[Mission].push_back(r);
            continue;
        }
        // solars: the faction's attitude (a server call: only for what is near enough to matter)
        float att = 0;
        const bool known = c.distance < 20000 && space::AttitudeToPlayer(c.id, att);
        r.colour = AttitudeColour(att, known);
        const bool hostile = known && attitude::Hostile(att);
        const bool named = r.name[0] != L'#'; // nameless solars (platform parts, buoys) are not navigation
        if (Dockable(c))
        {
            // every base, ring, gate and hole of the system; lane rings only near by (a system has ~100: the far ones
            // are the nav map's business, "rows large and few")
            r.action = L"DOCK";
            if (!(c.type & space::kTradelaneRing) || c.distance < 20000)
                g_rows[Navigation].push_back(r);
        }
        else if (hostile && c.distance < 8000 && c.targetable)
        {
            r.action = L"ATTACK"; // a weapons platform, a hostile depot
            g_rows[Threats].push_back(r);
        }
        else if (c.targetable && named && ((c.type & space::kPlanet) || c.distance < 10000))
        {
            r.action = L"GOTO";
            g_rows[Navigation].push_back(r);
        }
        if (mission)
        {
            if (!*r.action)
                r.action = L"GOTO";
            g_rows[Mission].push_back(r);
        }
    }
    // the objective's navmarker (the HUD's Mission Waypoint) heads the MISSION category
    ObjectiveStep step = {};
    fl::Kinematics k;
    if (HostObjectiveNow(&step) && step.hasNav && fl::PlayerKinematics(k) &&
        (!step.navSystem || step.navSystem == fl::PlayerSystem()))
    {
        Row r;
        r.waypoint = true;
        r.name = L"MISSION WAYPOINT";
        r.nav[0] = step.nav[0], r.nav[1] = step.nav[1], r.nav[2] = step.nav[2];
        const float d[3] = {step.nav[0] - k.pos[0], step.nav[1] - k.pos[1], step.nav[2] - k.pos[2]};
        r.dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        r.action = L"GOTO";
        r.colour = kHud;
        g_rows[Mission].insert(g_rows[Mission].begin(), r);
    }
    // each category in the order of the game's own list, as HUD 2's target list beside it; what that lacks (a base far off) after it, as it
    // stood here, the new ones nearest first (Contacts), so no row trades places by a metre
    static std::vector<u32> order, stood;
    contactlist::Rows(order);
    if (fresh)
        stood.clear();
    for (const space::Contact& c : all)
        if (c.id && std::find(stood.begin(), stood.end(), c.id) == stood.end())
            stood.push_back(c.id);
    const auto place = [&](const Row& r) {
        return contactlist::Place(order, r.id, static_cast<u32>(std::find(stood.begin(), stood.end(), r.id) - stood.begin()));
    };
    for (std::vector<Row>& v : g_rows)
        std::stable_sort(v.begin(), v.end(), [&](const Row& a, const Row& b) { return a.waypoint != b.waypoint ? a.waypoint : place(a) < place(b); });
    // the focus stays on its object
    const std::vector<Row>& rows = g_rows[g_cat];
    if (keepId)
        for (size_t i = 0; i < rows.size(); ++i)
            if ((rows[i].waypoint ? ~0u : rows[i].id) == keepId)
                g_focus = static_cast<int>(i);
    g_focus = std::clamp(g_focus, 0, std::max(0, static_cast<int>(rows.size()) - 1));
    KeepVisible(); // (the row in hand goes with its ship)
    g_rebuildIn = 0.5f;
}

static void KeepVisible()
{
    if (g_focus < g_scroll)
        g_scroll = g_focus;
    if (g_focus >= g_scroll + kVisible)
        g_scroll = g_focus - kVisible + 1;
    g_scroll = std::clamp(g_scroll, 0, std::max(0, static_cast<int>(g_rows[g_cat].size()) - kVisible));
}

static void MoveFocus(int dir)
{
    const int n = static_cast<int>(g_rows[g_cat].size());
    if (n == 0)
        return;
    g_focus = ((g_focus + dir) % n + n) % n;
    KeepVisible();
    Preview();
}

static void SwitchCat(int dir)
{
    // the next category with rows (an empty one is skipped unless all are)
    for (int tries = 0; tries < CatCount; ++tries)
    {
        g_cat = ((g_cat + dir) % CatCount + CatCount) % CatCount;
        if (!g_rows[g_cat].empty())
            break;
    }
    g_focus = 0;
    g_scroll = 0;
    // the current target leads if it is in this category
    const u32 tid = fl::TargetId();
    for (size_t i = 0; i < g_rows[g_cat].size(); ++i)
        if (g_rows[g_cat][i].id == tid && tid)
            g_focus = static_cast<int>(i);
    KeepVisible();
    Preview();
}

void Open()
{
    if (g_open)
        return;
    g_open = true;
    g_edges.Reset();
    g_prevTarget = fl::TargetId();
    g_previewed = 0;
    g_focus = g_scroll = 0;
    Rebuild(true);
    // relevance: THREATS whenever there are any; else the current target's category; else the first with rows
    g_cat = Threats;
    int startCat = g_rows[Threats].empty() ? -1 : Threats;
    for (int c = 0; c < CatCount && startCat < 0; ++c)
        for (const Row& r : g_rows[c])
            if (r.id == g_prevTarget && g_prevTarget)
                startCat = c;
    if (startCat < 0)
        for (int c = 0; c < CatCount; ++c)
            if (!g_rows[c].empty())
            {
                startCat = c;
                break;
            }
    g_cat = std::max(0, startCat);
    for (size_t i = 0; i < g_rows[g_cat].size(); ++i)
        if (g_rows[g_cat][i].id == g_prevTarget && g_prevTarget)
            g_focus = static_cast<int>(i);
    KeepVisible();
    Preview();
    int total = 0;
    for (const std::vector<Row>& v : g_rows)
        total += static_cast<int>(v.size());
    events::Push("picker open cat=%ls rows=%d prev=%u", kCatNames[g_cat], total, g_prevTarget);
}

void Close(bool keep)
{
    if (!g_open)
        return;
    g_open = false;
    const u32 now = fl::TargetId();
    if (!keep && now != g_prevTarget)
    {
        if (g_prevTarget)
        {
            if (!space::SetTarget(g_prevTarget))
                Tap(fl::USER_CLEAR_TARGET); // the old target is gone: nothing selected, as before the picker
        }
        else
            Tap(fl::USER_CLEAR_TARGET);
    }
    // kept: the confirmed row is the selection again (an autopilot fight writes its own target over a preview, so the
    // confirm would else mark the fight's target as the player's pick - and a fight adopts that as an order); a row
    // gone meanwhile is no pick
    bool pick = keep;
    if (keep && g_previewed && g_previewed != ~0u && now != g_previewed)
        pick = space::SetTarget(g_previewed);
    views::ApNoteSelect(pick); // (kept: the player's pick - a fight adopts a hostile one; restored: no pick)
    events::Push("picker close %s target=%u prev=%u", keep ? "keep" : "restore", fl::TargetId(), g_prevTarget);
}

bool IsOpen() { return g_open; }

void Update(float dt, const bool down[glyphs::kAllCount])
{
    if (!g_open)
        return;
    if (!fl::PlayerIObj())
    {
        Close(true);
        return;
    }
    g_rebuildIn -= dt;
    if (g_rebuildIn <= 0)
        Rebuild();
    g_edges.Update(dt, down);
    const bool* p = g_edges.pressed;
    if (p[glyphs::B])
    {
        Close(false);
        return;
    }
    if (p[glyphs::A])
    {
        Close(true);
        return;
    }
    // X: the autopilot's order on the focused row (views::ApOrderToggle, the one ORDER / CLEAR verb of every
    // device: what fits it; X on the ordered row clears it). By the row's own id, so it reaches past a fight's own
    // selection (the autopilot writes its target into the game's selection every frame of a fight).
    if (p[glyphs::X] && views::ApPresent())
    {
        const Row* r = Focused();
        if (r && !r->waypoint && r->id)
        {
            const u32 id = r->id;
            Close(true);
            views::ApOrderToggle(id, "pad picker");
            return;
        }
    }
    if (p[glyphs::LB])
        SwitchCat(-1);
    if (p[glyphs::RB])
        SwitchCat(+1);
    if (p[glyphs::DU])
        MoveFocus(-1);
    if (p[glyphs::DD])
        MoveFocus(+1);
    if (p[glyphs::DL])
        SwitchCat(-1);
    if (p[glyphs::DR])
        SwitchCat(+1);
}

void Render(void* device)
{
    g_lastVisible = 0;
    if (!g_open || lbmod::HudDrewPicker()) // (HUD 2 drew it last frame with an LB look: this one stands down, unit 11)
        return;
    Screen s;
    if (!BeginScreen(device, s))
        return;
    const float H = s.H, W = s.W, ts = s.ts;
    const uikit::Fonts& f = *s.f;
    // the prompt bar first: the panel keeps above it
    std::vector<Prompt> prompts = {{GlyphToken(glyphs::LB) + GlyphToken(glyphs::RB) + L" CATEGORY"},
                                   {GlyphToken(glyphs::DU) + GlyphToken(glyphs::DD) + L" ROW"},
                                   {GlyphToken(glyphs::A) + L" TARGET"},
                                   {GlyphToken(glyphs::B) + L" KEEP OLD"}};
    if (const Row* r = Focused(); r && !r->waypoint && r->id) // (the order: X, its word what it would do with the row)
        if (const wchar_t* word = views::ApOrderHint(r->id).word)
            prompts.push_back({GlyphToken(glyphs::X) + L" " + word});
    const float barTop = PromptBar(s, prompts, "flight.picker");
    // the panel: right-middle, where the legend sits (padhud steps aside while a modal is open)
    const float pitch = H * 0.036f * ts, headH = H * 0.048f * ts, catsH = f.body.lineHeight * 1.4f;
    const float pad = H * 0.012f, gap = H * 0.012f;
    // Sized to its content (0.2.1 round 4, hud2_flight.md 2; the maintainer: "only as big as the content they display"): the
    // width the header, the category strip and the widest row of EVERY category need (switching categories never
    // resizes it), the rows the fullest category shows (floor 3, at most kVisible); the old 0.42 H x ts / 0.45 W and
    // kVisible rows are the maxima. Eased as HUD 2's panels (hud2_layout.h EaseContent: grows fast, shrinks gently past
    // the hysteresis); anchored to the right edge and the screen's middle as before. Snaps at an open and a new screen.
    const float wMax = std::min(H * 0.42f * ts, W * 0.45f);
    float nameColW = 0, distColW = 0, actColW = 0, stripW = 0;
    size_t most = 0;
    render::SetFont(f.label);
    const float distMin = static_cast<float>(render::TextWidth(f.label, L"00.0 KM"));
    for (int c = 0; c < CatCount; ++c)
    {
        most = std::max(most, g_rows[c].size());
        for (const Row& r : g_rows[c])
        {
            nameColW = std::max(nameColW, static_cast<float>(render::TextWidth(f.label, r.attacker ? L"! " + r.name : r.name)));
            distColW = std::max(distColW, static_cast<float>(render::TextWidth(f.label, Dist(r.dist))));
            actColW = std::max(actColW, static_cast<float>(render::TextWidth(f.label, r.action)));
        }
    }
    distColW = std::max(distColW, distMin);
    render::SetFont(f.body);
    for (int c = 0; c < CatCount; ++c)
    {
        wchar_t b[40];
        swprintf_s(b, L"%ls %u", kCatNames[c], static_cast<unsigned>(g_rows[c].size()));
        stripW += static_cast<float>(render::TextWidth(f.body, b)) + gap;
    }
    stripW -= gap;
    const float rowsW = pad * 1.6f + nameColW + gap + distColW + gap * 1.5f + actColW + pad * 1.6f +
                        (most > static_cast<size_t>(kVisible) ? pad : 0.0f); // (the scroll arrows' column)
    const float wantW = std::max({rowsW, stripW + pad * 2, H * 0.24f * ts});
    const int shownRows = std::max(3, std::min(static_cast<int>(most), kVisible));
    const float wantH = headH + catsH + shownRows * pitch + pad * 2.5f;
    static float ew = 0, eh = 0, hWas = 0;
    static ULONGLONG at = 0;
    const ULONGLONG nowMs = flclock::WallMs64();
    if (H != hWas || !at || nowMs - at > 500) // (a new screen or a fresh open: snap)
        ew = eh = 0, hWas = H;
    const float edt = at ? std::min(0.25f, (nowMs - at) / 1000.0f) : 0.0f;
    at = nowMs;
    // (0.2.1 round 5: the category strip neither scrolls nor wraps - it ran past both edges at the 0.42 H x ts cap,
    // r5_picker frame - so it is the width's floor up to the screen's 0.45 W; the rows then use that room too)
    ew = uiease::EaseContent(ew, std::min(W * 0.45f, std::max(stripW + pad * 2, std::min(wMax, wantW))), edt,
                                 uiease::kContentHyst * H);
    eh = uiease::EaseContent(eh, wantH, edt, uiease::kContentHyst * H);
    const float w = ew, h = eh;
    const float x1 = W - W * 0.02f, x0 = x1 - w;
    float y0 = H * 0.5f - h * 0.5f;
    if (y0 + h > barTop - H * 0.01f)
        y0 = barTop - H * 0.01f - h;
    const double now = flclock::WallMs64() / 1000.0;
    uidraw::HudPanel(x0, y0, w, h, 0.92f, H, now);
    Stands(x0, y0, x1, y0 + h);
    // the header: LB  <CATEGORY n>  RB
    float y = y0 + pad;
    const std::vector<Row>& rows = g_rows[g_cat];
    render::SetFont(f.title);
    wchar_t head[64];
    swprintf_s(head, L"%ls  %u", kCatNames[g_cat], static_cast<unsigned>(rows.size()));
    const float gh = hudsize::SignH(H);
    glyphs::Draw(glyphs::LB, x0 + pad + glyphs::Width(glyphs::LB, gh) * 0.5f, y + headH * 0.5f, gh, 0.9f);
    glyphs::Draw(glyphs::RB, x1 - pad - glyphs::Width(glyphs::RB, gh) * 0.5f, y + headH * 0.5f, gh, 0.9f);
    const float hw = static_cast<float>(render::TextWidth(f.title, head));
    uidraw::TextShadow(x0 + (w - hw) * 0.5f, y + (headH - f.title.lineHeight) * 0.5f, head, Argb(kHud, 0.95f),
                       std::max(1.0f, H * 0.001f));
    y += headH;
    // the category strip: every category's name, the current one lit, with its count
    render::SetFont(f.body);
    {
        float total = 0;
        std::wstring names[CatCount];
        for (int c = 0; c < CatCount; ++c)
        {
            wchar_t b[40];
            swprintf_s(b, L"%ls %u", kCatNames[c], static_cast<unsigned>(g_rows[c].size()));
            names[c] = b;
            total += static_cast<float>(render::TextWidth(f.body, names[c])) + gap;
        }
        float x = x0 + (w - (total - gap)) * 0.5f;
        for (int c = 0; c < CatCount; ++c)
        {
            render::Text(x, y + (catsH - f.body.lineHeight) * 0.5f, names[c],
                         Argb(c == g_cat ? kSelected : (g_rows[c].empty() ? kGrey : kDim), 0.95f));
            x += static_cast<float>(render::TextWidth(f.body, names[c])) + gap;
        }
    }
    y += catsH + pad * 0.5f;
    // the rows
    render::SetFont(f.label);
    // the columns: the action right-aligned at the right, the distance right-aligned left of the widest action, the name
    // in the rest (cut only where the panel is at its maximum)
    const float actR = x1 - pad * 1.6f - (most > static_cast<size_t>(kVisible) ? pad : 0.0f), distR = actR - actColW - gap * 1.5f,
                nameX = x0 + pad * 1.6f;
    if (rows.empty())
    {
        const std::wstring none = L"NOTHING HERE";
        render::Text(x0 + (w - render::TextWidth(f.label, none)) * 0.5f, y + pitch * 2, none, Argb(kGrey, 0.95f));
    }
    const int n = static_cast<int>(rows.size());
    for (int i = g_scroll, vi = 0; i < n && vi < kVisible; ++i, ++vi)
    {
        const Row& r = rows[i];
        const float ry = y + vi * pitch;
        if (i == g_focus)
            uidraw::FocusFrame(x0 + pad * 0.7f, ry, w - pad * 1.4f, pitch, H, Argb(uidraw::kFrame & 0xFFFFFF, 0.9f));
        const float ty = ry + (pitch - f.label.lineHeight) * 0.5f;
        std::wstring name = r.attacker ? L"! " + r.name : r.name;
        name = Fit(f.label, name, distR - distColW - gap - nameX);
        uidraw::TextShadow(nameX, ty, name, Argb(r.colour, 0.95f), std::max(1.0f, H * 0.001f));
        const std::wstring d = Dist(r.dist);
        render::Text(distR - render::TextWidth(f.label, d), ty, d, Argb(kWhite, 0.9f));
        const std::wstring a = r.action;
        render::Text(actR - render::TextWidth(f.label, a), ty, a, Argb(i == g_focus ? kHud : kDim, 0.95f));
        ++g_lastVisible;
    }
    if (n > kVisible) // the scroll arrows at the right edge, as the game's lists have them
    {
        const float ax = x1 - pad * 0.9f, a = H * 0.009f;
        uidraw::Triangle(ax, y + a, a, 0, g_scroll > 0 ? uidraw::kText : uidraw::kDisabled);
        uidraw::Triangle(ax, y + shownRows * pitch - a, a, 1, g_scroll + kVisible < n ? uidraw::kText : uidraw::kDisabled);
    }
    render::End(false);
}

bool Snapshot(lbmod::PickerView& out)
{
    static_assert(CatCount == lbmod::kPickerCats, "the picker's categories");
    out.open = g_open;
    if (!g_open)
        return out.rows.clear(), false;
    out.cat = g_cat, out.focus = g_focus, out.first = g_scroll;
    const std::vector<Row>& rows = g_rows[g_cat];
    out.total = static_cast<int>(rows.size());
    for (int c = 0; c < CatCount; ++c)
        out.counts[c] = static_cast<int>(g_rows[c].size());
    out.rows.clear();
    for (int i = g_scroll; i < static_cast<int>(rows.size()) && i < g_scroll + kVisible; ++i)
    {
        const Row& r = rows[static_cast<size_t>(i)];
        lbmod::PickRow p;
        p.id = r.waypoint ? 0 : r.id, p.waypoint = r.waypoint, p.attacker = r.attacker;
        p.name = r.name, p.verb = r.action, p.range = r.dist;
        p.attitude = r.colour == kHostile ? 1 : r.colour == kFriendly ? 2 : 0; // (the HUD's attitude colour, flightmodal.h AttitudeColour)
        out.rows.push_back(p);
    }
    return true;
}

std::string Command(std::istream& in)
{
    std::string what;
    in >> what;
    if (what == "open")
        Open();
    else if (what == "close")
        Close(true);
    else if (what == "a")
        Close(true);
    else if (what == "b")
        Close(false);
    else if (what == "up")
        MoveFocus(-1);
    else if (what == "down")
        MoveFocus(+1);
    else if (what == "next")
        SwitchCat(+1);
    else if (what == "prev")
        SwitchCat(-1);
    else if (what == "cat")
    {
        std::string c;
        in >> c;
        for (int i = 0; i < CatCount; ++i)
            if (_stricmp(text::Utf8(kCatNames[i]).c_str(), c.c_str()) == 0)
            {
                g_cat = i;
                g_focus = g_scroll = 0;
                KeepVisible();
                Preview();
            }
    }
    else if (what != "state" && !what.empty())
        return "picker: open | close | a | b | up | down | next | prev | cat <name> | state";
    std::ostringstream o;
    o << "picker open=" << g_open << " cat=" << text::Utf8(kCatNames[g_cat]) << " focus=" << g_focus
      << " scroll=" << g_scroll << " prev=" << g_prevTarget << " previewed=" << g_previewed
      << " target=" << fl::TargetId() << " drawn=" << g_lastVisible << "\n";
    for (int c = 0; c < CatCount; ++c)
    {
        o << text::Utf8(kCatNames[c]) << " " << g_rows[c].size() << ":";
        for (size_t i = 0; i < g_rows[c].size(); ++i)
        {
            const Row& r = g_rows[c][i];
            o << (c == g_cat && static_cast<int>(i) == g_focus ? "\n > " : "\n   ") << (r.waypoint ? 0u : r.id) << " "
              << text::Utf8(r.name) << " " << text::Utf8(Dist(r.dist)) << " " << text::Utf8(r.action)
              << (r.attacker ? " attacker" : "")
              << (r.colour == kHostile ? " hostile" : r.colour == kFriendly ? " friendly" : "");
        }
        o << "\n";
    }
    return o.str();
}
} // namespace picker
