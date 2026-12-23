// The letters a face lacks, drawn by the first face that holds them (letters.h says which and why).
#include "letters.h"

#include "gamefont.h"
#include "str.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <unordered_map>

namespace letters
{
const Holds* Set::Of(wchar_t c) const
{
    for (const Holds& h : holds)
        if (h.c == c)
            return &h;
    return nullptr;
}
const Glyph* Set::Of(wchar_t c, u8 face) const
{
    for (const Glyph& g : glyphs)
        if (g.c == c && g.face == face)
            return &g;
    return nullptr;
}
void Set::Take(const Set& more)
{
    for (const Holds& h : more.holds)
        if (const Holds* const was = Of(h.c); !was)
            holds.push_back(h);
        else if (h.asked > was->asked)
            holds[static_cast<size_t>(was - holds.data())] = h;
    for (const Glyph& g : more.glyphs)
        if (!Of(g.c, g.face))
            glyphs.push_back(g);
}

namespace
{
// Windows' own faces, in the order asked; `codePage`: the PC's that puts it first (its forms of the Chinese signs are that country's)
constexpr struct
{
    const wchar_t* name;
    UINT codePage;
} kWindows[] = {
    {L"Yu Gothic", 932},
    {L"Microsoft YaHei", 936},
    {L"Malgun Gothic", 949},
    {L"Microsoft JhengHei", 950},
    {L"Segoe UI", 0},
    {L"Tahoma", 0},
    {L"MS Gothic", 0},
    {L"SimSun", 0},
    {L"Gulim", 0},
    {L"MingLiU", 0},
    {L"Nirmala UI", 0},
    {L"Leelawadee UI", 0},
    {L"Microsoft Sans Serif", 0},
    {L"Segoe UI Symbol", 0},
};

// one face as GDI holds it, measured upright: its capitals' height and how thick their strokes are, the measure two faces are matched
// by - a file's own weight says 100 for every weight of a type whose weights are in one file
struct Info
{
    bool there = false;
    float cap = 0;  // of its em
    float stem = 0; // the capital I's width, of a capital's height
};
constexpr float kBoldStem = 0.14f; // (from here on a face is matched by a bold one: Agency FB's bold 0.149, its regular 0.089)
constexpr int kEm = 1024;
// (a square sign is drawn to its em's whole height, over a capital and under its line: at this for its capitals it stands a tenth taller
// than ours, within a row's lines)
constexpr float kSquareCap = 0.8f;
struct Open // (the face selected at kEm)
{
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT font = nullptr;
    HGDIOBJ was = nullptr;
    const Face& face;
    explicit Open(const Face& f) : face(f)
    {
        font = CreateFontW(-kEm, 0, 0, 0, f.weight, f.italic ? TRUE : 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS,
                           CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, f.name.c_str());
        wchar_t got[LF_FACESIZE] = {};
        if (dc && font && (was = SelectObject(dc, font)) != nullptr)
            GetTextFaceW(dc, LF_FACESIZE, got);
        if (f.name.empty() || _wcsicmp(got, f.name.c_str()) != 0) // (GDI gives another for a name it does not hold)
            Close();
    }
    ~Open() { Close(); }
    Open(const Open&) = delete;
    Open& operator=(const Open&) = delete;
    void Close()
    {
        if (was)
            SelectObject(dc, was), was = nullptr;
        if (font)
            DeleteObject(font), font = nullptr;
        if (dc)
            DeleteDC(dc), dc = nullptr;
    }
    bool Holds(wchar_t c) const
    {
        WORD at = 0xFFFF;
        const auto in = [c](const std::vector<std::pair<wchar_t, wchar_t>>& ranges)
        { return std::any_of(ranges.begin(), ranges.end(), [c](const auto& r) { return c >= r.first && c <= r.second; }); };
        const bool used = !in(face.barred) && (c < 0x0100 || face.gives.empty() || in(face.gives));
        return used && dc && GetGlyphIndicesW(dc, &c, 1, &at, GGI_MARK_NONEXISTING_GLYPHS) == 1 && at != 0xFFFF;
    }
};
std::mutex g_lock;
std::map<std::wstring, Info> g_info;
std::map<std::string, std::unordered_map<wchar_t, Holds>> g_known; // by Faces: what was asked of them once, at whatever size
Scripts g_scripts = nullptr;

Info InfoOf(const Face& f)
{
    const std::wstring key = f.name + L"\n" + std::to_wstring(f.weight);
    {
        const std::lock_guard<std::mutex> hold(g_lock);
        if (const auto at = g_info.find(key); at != g_info.end())
            return at->second;
    }
    Info i;
    const Face upright{f.name, f.weight, false, {}, {}};
    if (const Open o(upright); o.dc)
    {
        i.there = true;
        GLYPHMETRICS h = {}, stroke = {};
        const MAT2 one = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
        if (o.Holds(L'H') && o.Holds(L'I') && GetGlyphOutlineW(o.dc, L'H', GGO_METRICS, &h, 0, nullptr, &one) != GDI_ERROR &&
            GetGlyphOutlineW(o.dc, L'I', GGO_METRICS, &stroke, 0, nullptr, &one) != GDI_ERROR && h.gmBlackBoxY > 0)
            i.cap = static_cast<float>(h.gmBlackBoxY) / kEm, i.stem = static_cast<float>(stroke.gmBlackBoxX) / static_cast<float>(h.gmBlackBoxY);
    }
    const std::lock_guard<std::mutex> hold(g_lock);
    return g_info[key] = i;
}

// the faces in their order, [0] the asked one (a place whose face the PC lacks keeps its number: a letter's `faces` counts by it)
std::vector<Face> Chain(const Face& own)
{
    std::vector<Face> out = {own};
    const Info me = InfoOf(own);
    Scripts ask = nullptr;
    {
        const std::lock_guard<std::mutex> hold(g_lock);
        ask = g_scripts;
    }
    const std::vector<Type> types = ask ? ask() : std::vector<Type>();
    for (const Type& type : types)
        if (std::find(type.names.begin(), type.names.end(), own.name) != type.names.end())
            out[kOwn].barred = type.barred;
    for (const Type& type : types)
    {
        if (type.faces.empty())
            continue;
        const Face* best = nullptr;
        float least = 0;
        for (const Face& f : type.faces)
        {
            const Info i = InfoOf(f);
            const float off = fabsf(i.stem - me.stem) + (f.italic != own.italic ? 1.0f : 0.0f);
            if (i.there && (!best || off < least))
                best = &f, least = off;
        }
        out.push_back(best ? *best : Face());
        out.back().barred = type.barred;
    }
    const auto as = [&](const wchar_t* name)
    { return Face{name, me.stem >= kBoldStem ? FW_BOLD : FW_NORMAL, own.italic, {}, {}}; };
    out.push_back(as(gamefont::TextFace()));
    const UINT page = GetACP();
    for (const bool first : {true, false})
        for (const auto& w : kWindows)
            if ((w.codePage == page) == first && static_cast<int>(out.size()) < kFacesMost)
                out.push_back(as(w.name));
    return out;
}

// the box of a character no face holds: a capital's height, a thin line
Glyph BoxOf(wchar_t c, int px, float cap, int ascent)
{
    Glyph o;
    o.c = c, o.face = kBox;
    const int h = std::max(5, static_cast<int>(lroundf(static_cast<float>(px) * (cap > 0 ? cap : 0.7f)))),
              w = std::max(4, h * 3 / 5);
    const int line = std::max(1, px / 18), side = std::max(1, px / 14);
    o.g.w = w, o.g.h = h, o.g.ox = side, o.g.oy = ascent - h, o.g.advance = w + 2 * side;
    o.a.assign(static_cast<size_t>(w) * h, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (x < line || y < line || x >= w - line || y >= h - line)
                o.a[static_cast<size_t>(y) * w + x] = 255;
    return o;
}
} // namespace

void SetScripts(Scripts s)
{
    const std::lock_guard<std::mutex> hold(g_lock);
    g_scripts = s;
}

std::string Faces(const Face& own)
{
    std::string o;
    for (const Face& f : Chain(own))
    {
        o += str::Narrow(f.name) + "/" + std::to_string(f.weight) + (f.italic ? "i" : "");
        for (const auto* ranges : {&f.gives, &f.barred})
        {
            o += ranges == &f.barred ? " not" : "";
            for (const auto& r : *ranges)
                o += " " + std::to_string(r.first) + "-" + std::to_string(r.second);
        }
        o += "\n";
    }
    return o;
}

bool Make(const Face& own, int px, const std::vector<std::wstring>& words, const Set& have, Set& out)
{
    out = Set();
    const Info me = InfoOf(own);
    if (!me.there || px < 4)
        return false;
    const std::vector<Face> chain = Chain(own);
    // each word's letters by the face they are drawn in: the faces asked in their order, until one holds it whole
    std::vector<std::unique_ptr<Open>> open(chain.size());
    std::vector<std::wstring> want(chain.size());
    std::wstring none;
    const std::string sig = Faces(own);
    for (const std::wstring& w : words)
    {
        for (const wchar_t c : w)
            if (!out.Of(c))
            {
                Holds h{c, Silent(c) ? kAllAsked : u8(0), Silent(c) ? ~0u : 0u};
                if (const Holds* const was = have.Of(c))
                    h = *was;
                const std::lock_guard<std::mutex> hold(g_lock);
                const auto& known = g_known[sig];
                if (const auto at = known.find(c); at != known.end() && at->second.asked > h.asked)
                    h = at->second;
                out.holds.push_back(h);
            }
        std::vector<const Holds*> of;
        for (const wchar_t c : w)
            of.push_back(out.Of(c));
        std::vector<u8> face(w.size(), kOwn);
        for (size_t f = 0; !FacesOf(of.data(), of.size(), face.data()); ++f)
            for (Holds& h : out.holds)
                if (h.asked != kAllAsked && h.asked == f && w.find(h.c) != std::wstring::npos)
                {
                    if (!open[f])
                        open[f] = std::make_unique<Open>(chain[f]);
                    h.faces |= open[f]->Holds(h.c) ? 1u << f : 0u;
                    h.asked = f + 1 == chain.size() || (h.c > 0xFF && !Beyond(h.c)) ? kAllAsked : static_cast<u8>(f + 1);
                }
        for (size_t i = 0; i < w.size(); ++i)
        {
            std::wstring& to = face[i] == kBox ? none : want[face[i]];
            if (!have.Of(w[i], face[i]) && !(face[i] == kOwn && w[i] < 0x0100) && to.find(w[i]) == std::wstring::npos)
                to += w[i];
        }
        // (and that face's gap between two words, as wide as its letters ask)
        if (const u8 f = face.empty() ? kOwn : face[0]; f != kOwn && f != kBox && !have.Of(L' ', f) && want[f].find(L' ') == std::wstring::npos)
            want[f] += L' ';
    }
    open.clear();
    {
        const std::lock_guard<std::mutex> hold(g_lock);
        for (const Holds& h : out.holds)
            if (Holds& at = g_known[sig][h.c]; h.asked > at.asked)
                at = h;
    }
    int ascent = 0;
    {
        render::Raster r;
        if (!render::RasterizeFont(r, own.name.c_str(), px, own.weight, std::wstring(), own.italic, true))
            return false;
        ascent = r.ascent;
    }
    for (size_t f = 0; f < chain.size(); ++f)
    {
        if (want[f].empty())
            continue;
        const Info i = InfoOf(chain[f]);
        std::wstring all[2]; // (the square signs apart)
        for (const wchar_t c : want[f])
            if (Silent(c))
            {
                Glyph o;
                o.c = c, o.face = static_cast<u8>(f);
                out.glyphs.push_back(std::move(o));
            }
            else
                all[glyphset::Square(c)] += c;
        for (const bool square : {false, true})
        {
            const std::wstring& shown = all[square];
            const float cap = square ? kSquareCap : i.cap;
            const int em = f == kOwn || !(cap > 0) || !(me.cap > 0)
                               ? px
                               : std::max(4, static_cast<int>(lroundf(static_cast<float>(px) * me.cap / cap)));
            render::Raster r;
            if (!shown.empty() &&
                !render::RasterizeFont(r, chain[f].name.c_str(), em, chain[f].weight, shown, chain[f].italic, true))
                r = render::Raster(); // (GDI gives none after all: boxes, below)
            for (const wchar_t c : shown)
            {
                Glyph o = BoxOf(c, px, me.cap, ascent);
                for (const render::RasterGlyph& g : r.glyphs)
                    if (g.c == c)
                    {
                        o.g = g.g, o.g.u0 = o.g.v0 = o.g.u1 = o.g.v1 = 0;
                        o.g.oy += ascent - r.ascent; // (on the asked face's baseline)
                        o.a.resize(static_cast<size_t>(g.g.w) * g.g.h);
                        for (int y = 0; y < g.g.h; ++y)
                            std::copy_n(r.coverage.begin() + static_cast<std::ptrdiff_t>(g.y + y) * r.texW + g.x, g.g.w,
                                        o.a.begin() + static_cast<std::ptrdiff_t>(y) * g.g.w);
                    }
                o.face = static_cast<u8>(f);
                out.glyphs.push_back(std::move(o));
            }
        }
    }
    for (const wchar_t c : none)
        out.glyphs.push_back(BoxOf(c, px, me.cap, ascent));
    return true;
}

namespace
{
// the glyphs' quick table and count as they now stand (fontraster.h Font::flat)
void Flat(render::Font& f)
{
    for (const auto& g : f.glyphs)
        if (static_cast<unsigned>(g.first) < f.flat.size())
            f.flat[g.first] = g.second, f.flatHas[g.first] = 1;
    f.flatOf = f.glyphs.size();
}
} // namespace

Grown Into(render::Font& f, const Set& made, const std::wstring* asked)
{
    Grown o;
    std::vector<const Glyph*> take;
    constexpr size_t kStart = 512; // (the letters a new font starts with: the last ones met)
    for (size_t i = made.glyphs.size(); i-- > 0 && (asked || take.size() < kStart);)
    {
        const Glyph& g = made.glyphs[i];
        const Holds* const h = made.Of(g.c);
        u8 face = kBox;
        if (!h || !FacesOf(&h, 1, &face) || face != g.face || f.glyphs.count(g.c) || (asked && asked->find(g.c) == std::wstring::npos))
            continue; // (a letter for itself: the first face that holds it)
        if (!Beyond(g.c) && g.face != kOwn) // (a typographic mark the face lacks: a plain one stands for it)
            continue;
        take.push_back(&g);
    }
    std::reverse(take.begin(), take.end());
    if (take.empty() || f.texW <= 0 || f.texH <= 0)
        return o;
    const int least = f.letterRow;
    const auto empty = [&] {
        for (size_t i = f.own; i < f.chars.size(); ++i)
            f.glyphs.erase(f.chars[i]);
        f.chars.resize(f.own), f.asks.clear(), f.sent = 0;
        std::fill(f.coverage.begin() + static_cast<std::ptrdiff_t>(least) * f.texW, f.coverage.end(), u8(0));
        f.shelfX = 1, f.shelfY = least, f.shelfH = 0;
        o.put.clear(), o.emptied = true;
    };
    if (f.chars.size() - f.own + take.size() > kFontMost)
        empty();
    for (size_t i = 0; i < take.size(); ++i)
    {
        const Glyph& g = *take[i];
        const int w = g.g.w, h = g.g.h;
        if (w + 2 > f.texW)
            continue;
        if (f.shelfX + w + 1 > f.texW)
            f.shelfY += f.shelfH + 2, f.shelfX = 1, f.shelfH = 0;
        if (f.shelfY + h + 1 > f.texH)
        {
            int high = f.texH;
            while (high < f.shelfY + h + 1)
                high *= 2;
            if (high > 4096)
            {
                if (o.emptied) // (it holds no more)
                    break;
                empty(), i = static_cast<size_t>(-1);
                continue;
            }
            const float k = static_cast<float>(f.texH) / static_cast<float>(high);
            for (auto& at : f.glyphs)
                at.second.v0 *= k, at.second.v1 *= k;
            f.whiteV *= k, f.texH = high, o.taller = true;
            f.coverage.resize(static_cast<size_t>(f.texW) * high, 0);
        }
        render::RasterGlyph at{g.c, g.g, f.shelfX, f.shelfY};
        at.g.u0 = static_cast<float>(at.x) / static_cast<float>(f.texW), at.g.u1 = static_cast<float>(at.x + w) / static_cast<float>(f.texW);
        at.g.v0 = static_cast<float>(at.y) / static_cast<float>(f.texH), at.g.v1 = static_cast<float>(at.y + h) / static_cast<float>(f.texH);
        for (int y = 0; y < h; ++y)
            std::copy_n(g.a.begin() + static_cast<std::ptrdiff_t>(y) * w, w, f.coverage.begin() + static_cast<std::ptrdiff_t>(at.y + y) * f.texW + at.x);
        f.shelfX += w + 2, f.shelfH = std::max(f.shelfH, h);
        f.glyphs[g.c] = at.g, f.chars += g.c;
        o.put.push_back(at);
    }
    Flat(f), ++f.grown;
    return o;
}
} // namespace letters
