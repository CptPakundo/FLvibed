// The native bench's text: the game's font fit, measuring, GDI string pages and their screen quads (text.h says what and
// where each step was read; audit 334_). Every GDI call is the game's own, in the game's order, so the pixels are what GDI
// gives the game on this machine.
#include "text.h"
#include "runtime.h" // (PluginLoads)
#include "../safefmt.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace classic
{
namespace
{
std::string TLower(std::string s)
{
    for (char& c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string TTrim(std::string s)
{
    s.erase(0, s.find_first_not_of(" \t"));
    s.erase(s.find_last_not_of(" \t\r\n") + 1);
    return s;
}
// [section] key = value lines of an ini as the game's INI_Reader reads them (';' starts a comment)
struct IniLine
{
    std::string section, key, value;
};
std::vector<IniLine> ReadIni(const std::string& path, bool& ok)
{
    std::vector<IniLine> out;
    std::ifstream f(path);
    ok = static_cast<bool>(f);
    {
        // a binary ini (BINI: vanilla 1.1's fonts.ini, rich_fonts.ini, ...) decoded by core\game\ini.cpp into the same lines
        char magic[4] = {};
        std::ifstream b(path, std::ios::binary);
        if (b.read(magic, 4) && !memcmp(magic, "BINI", 4))
        {
            for (const ini::Section& s : ini::Read(path))
            {
                out.push_back({s.type, "", ""});
                for (const auto& kv : s.kv)
                    out.push_back({s.type, kv.first, kv.second});
            }
            return out;
        }
    }
    std::string line, section;
    while (std::getline(f, line))
    {
        line = TTrim(line.substr(0, line.find(';')));
        if (line.empty())
            continue;
        if (line[0] == '[')
        {
            section = TLower(TTrim(line.substr(1, line.find(']') - 1)));
            out.push_back({section, "", ""});
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        out.push_back({section, TLower(TTrim(line.substr(0, eq))), TTrim(line.substr(eq + 1))});
    }
    return out;
}
// The game loads `dll` (lower case): on one of its routes, found where it looks, its own needs found (runtime.cpp PluginLoads;
// it was "listed in dacom.ini [Libraries]" until 23 Nov 2026, which counted a listed DLL the game cannot find)
bool DacomLoads(const std::string& root, const char* dll) { return PluginLoads(root, dll); }

// FLvibed's own interface fit makes the font code read H x 4 / 3 too (audit 326_ "PROOFS 4"; modules\display\src\interfacefit.*:
// where no other plugin fits the interface - JFLP, HUD Shift, FLUF: their sites differ and it yields - it redirects the
// game's width reads, the fonts' size among them (interfacefit_sites.h 0x415C27 ..), to H x 4 / 3 on a screen wider than 4:3).
// Vanilla 1.1 at 1280x800 with FLvibed: ItemName lfHeight 25, SubHeader 28, PageHeader 35 in every captured line (the width's
// fit gives 28, 33, 43). It runs when FLvibed.dll loads and its display module is on (EXE\FLvibed.ini [Modules] display;
// absent = on: core\ui_meta.h mod_display's default).
bool FlvibedFitsFonts(const std::string& root, int w, int h)
{
    if (!(w > 0 && h > 0 && static_cast<long long>(w) * 3 > static_cast<long long>(h) * 4)) // (interfacefit_rules.h Wider)
        return false;
    if (!DacomLoads(root, "flvibed.dll") || DacomLoads(root, "hudshift.dll") || DacomLoads(root, "fluf.dll"))
        return false;
    bool ok = false;
    for (const IniLine& l : ReadIni(root + "\\EXE\\FLvibed.ini", ok))
        if (l.section == "modules" && l.key == "display")
            return atoi(l.value.c_str()) != 0;
    return true;
}

const wchar_t kSentence[] = L"In the beginning the Earth was without form and void."; // 0x415A80, 0x415E40

// A power of two covering x (0x412CC0): x itself when it is one (0 too), else from 128 when x > 64, from 1 otherwise
u32 Pow2(u32 x)
{
    if ((x & (x - 1)) == 0)
        return x;
    u32 r = x > 0x40 ? 0x80 : 1;
    while (r < x)
        r <<= 1;
    return r;
}

// One edge pair cut to [lo, hi] with its texture coordinate (0x404670): 0 when nothing is left
int Clip1D(float& e0, float& e1, float& a0, float& a1, float lo, float hi, float span)
{
    if (e1 < lo || static_cast<double>(e0) >= static_cast<double>(hi))
        return 0;
    int r = 1;
    const double dLo = static_cast<double>(lo) - e0;
    if (dLo > 0)
    {
        r = -1;
        e0 = static_cast<float>(dLo + e0);
        a0 = static_cast<float>((static_cast<double>(a1) - a0) * (dLo / span) + a0);
    }
    const double dHi = static_cast<double>(hi) - e1;
    if (!(dHi < 0))
        return r;
    e1 = static_cast<float>(dHi + e1);
    a1 = static_cast<float>((static_cast<double>(a1) - a0) * (dHi / span) + a1);
    return -1;
}

void PutVert(std::vector<u8>& v, float x, float y, u32 colour, float u, float t)
{
    const float f[4] = {x, y, 1.0f, 1.0f};
    const u32 spec = 0;
    const size_t at = v.size();
    v.resize(at + 32);
    memcpy(&v[at], f, 16);
    memcpy(&v[at + 16], &colour, 4);
    memcpy(&v[at + 20], &spec, 4);
    memcpy(&v[at + 24], &u, 4);
    memcpy(&v[at + 28], &t, 4);
}
} // namespace

bool OpenFonts(const std::string& root, FontSet& out)
{
    out = FontSet();
    out.root = root;
    // freelancer.ini [Data] fonts (relative to DATA)
    bool ok = false;
    std::string rel = "fonts\\fonts.ini";
    for (const IniLine& l : ReadIni(root + "\\EXE\\freelancer.ini", ok))
        if (l.section == "data" && l.key == "fonts")
            rel = l.value;
    const std::string path = root + "\\DATA\\" + rel;
    const std::vector<IniLine> ini = ReadIni(path, ok);
    if (!ok)
        return out.error = path + " missing", false;
    const bool plugin = DacomLoads(root, "flplusplus.dll");
    FontDef cur;
    bool inTT = false;
    auto flush = [&]() {
        if (inTT)
            out.defs.push_back(cur);
        cur = FontDef();
        inTT = false;
    };
    for (const IniLine& l : ini)
    {
        if (l.key.empty())
        {
            flush();
            inTT = l.section == "truetype";
            continue;
        }
        if (l.section == "fontfiles" && l.key == "path" && plugin)
        {
            // flplusplus.dll: AddFontResourceEx(DATA\<path>, FR_PRIVATE) (research\repos\flplusplus fontresource.cpp)
            const std::string file = root + "\\DATA\\" + l.value;
            if (AddFontResourceExA(file.c_str(), FR_PRIVATE, nullptr))
                out.registered.push_back(l.value);
        }
        if (!inTT)
            continue;
        if (l.key == "nickname")
            cur.nick = l.value;
        else if (l.key == "font")
            cur.face = l.value;
        else if (l.key == "fixed_height")
            cur.fixedHeight = static_cast<float>(atof(l.value.c_str()));
    }
    flush();
    // the scratch's side: 0x412670 MOV EAX, imm32 (56 8B F1 B8 imm32): the immediate read from the install's exe
    u32 head = 0, imm = 0;
    if (!ExeDword(root, 0x412670, head) || head != 0xB8F18B56u || !ExeDword(root, 0x412674, imm) || imm == 0 || imm > 4096)
        return out.error = "Freelancer.exe 0x412670: not the GDI scratch's MOV EAX, imm32 (another build: cannot read the text cap)", false;
    out.cap = static_cast<int>(imm);
    const std::string b = benchfmt::Fmt("%zu fonts from %s; %zu font files registered (%s); text scratch %d x %d (Freelancer.exe 0x412674)", out.defs.size(),
                                        rel.c_str(), out.registered.size(), plugin ? "flplusplus.dll" : "no plugin registers [FontFiles]: the system's fonts", out.cap,
                                        out.cap);
    out.how = b;
    return true;
}

TextScreen TextScreenOf(const std::string& root, int w, int h)
{
    TextScreen s;
    s.w = w, s.h = h;
    if (DacomLoads(root, "jflp.dll"))
        s.fontWidth = h * 4 / 3, s.how = "jflp.dll: the font code reads H x 4 / 3 = " + std::to_string(s.fontWidth);
    else if (FlvibedFitsFonts(root, w, h))
        s.fontWidth = h * 4 / 3, s.how = "FLvibed's interface fit: the font code reads H x 4 / 3 = " + std::to_string(s.fontWidth);
    else
        s.fontWidth = w, s.how = "the font code reads the width " + std::to_string(w);
    return s;
}

const FontDef* FindFont(const FontSet& fs, const std::string& nick)
{
    for (const FontDef& d : fs.defs)
        if (_stricmp(d.nick.c_str(), nick.c_str()) == 0)
            return &d;
    return nullptr;
}

// ---------------------------------------------------------------- the font (0x415A80 Init, 0x415EA0 Realize)
GameFont::GameFont(const FontDef& def, const TextScreen& screen)
{
    LOGFONTA& lf = *reinterpret_cast<LOGFONTA*>(lf_);
    static_assert(sizeof(LOGFONTA) == sizeof(lf_), "LOGFONTA");
    memset(&lf, 0, sizeof lf);
    lf.lfWeight = 400;                 // fonts.ini fonts are never bold (0x417A2B: the descriptor's flags 0)
    lf.lfCharSet = DEFAULT_CHARSET;    // 1
    lf.lfOutPrecision = OUT_TT_PRECIS; // 4
    lf.lfQuality = ANTIALIASED_QUALITY; // 4
    strncpy_s(lf.lfFaceName, def.face.c_str(), 31);
    dc_ = CreateCompatibleDC(nullptr);
    if (def.fixedHeight == 0)
    {
        Realize(0); // no fit (0x416110 returns 0): realised at floor(0 + 0 x H + 0.5) = 0, GDI's default height
        return;
    }
    // the fit (Init's inlined 0x416110): the sentence's width at round(fixed x 600) as a share of 800
    Realize(static_cast<int>(floor(static_cast<double>(def.fixedHeight) * 600.0 + 0.5)));
    int w0 = 0, h0 = 0;
    Measure(kSentence, w0, h0);
    const float target = static_cast<float>(static_cast<double>(static_cast<u32>(w0)) * static_cast<double>(0.00125f));
    const int start = static_cast<int>(floor(static_cast<double>(screen.h) * def.fixedHeight + 0.5));
    Realize(start); // 0x415E40 realises the height, then measures
    double r = Ratio(kSentence, screen.fontWidth);
    const int step = r <= target ? 1 : -1;
    int delta = 0;
    if (fabs(r - target) > 0.001)
        for (;;)
        {
            if (static_cast<u32>(lineHeight()) > static_cast<u32>(start + delta))
                break;
            Realize(start + step + delta);
            r = Ratio(kSentence, screen.fontWidth);
            if (step > 0)
            {
                if (r > target)
                    break;
                delta += step;
            }
            else
            {
                delta += step;
                if (r <= target || start + delta < 5)
                    break;
            }
            if (!(fabs(r - target) > 0.001))
                break;
        }
    delta_ = delta;
    const float base = static_cast<float>(def.fixedHeight * static_cast<float>(screen.h));
    Realize(static_cast<int>(floor(static_cast<double>(delta) + static_cast<double>(base) + 0.5)));
}

GameFont::~GameFont()
{
    if (font_)
        DeleteObject(static_cast<HFONT>(font_));
    if (dc_)
        DeleteDC(static_cast<HDC>(dc_));
}

bool GameFont::Realize(int height)
{
    if (font_)
    {
        if (realized_ == height || height == tmHeight_) // 0x415EB0: the asked height or the realised cell height: kept
            return true;
        DeleteObject(static_cast<HFONT>(font_));
        font_ = nullptr;
    }
    LOGFONTA& lf = *reinterpret_cast<LOGFONTA*>(lf_);
    lf.lfHeight = height;
    font_ = CreateFontIndirectA(&lf);
    if (!font_)
        return false;
    realized_ = height;
    SelectObject(static_cast<HDC>(dc_), static_cast<HFONT>(font_));
    TEXTMETRICA tm{};
    GetTextMetricsA(static_cast<HDC>(dc_), &tm);
    tmHeight_ = tm.tmHeight;
    return true;
}

int GameFont::lineHeight() const
{
    return font_ ? tmHeight_ : 0;
}

double GameFont::Ratio(const wchar_t* s, int width)
{
    int w = 0, h = 0;
    Measure(s, w, h);
    return static_cast<double>(static_cast<u32>(w)) / static_cast<double>(width);
}

void GameFont::Measure(const std::wstring& s, int& w, int& h) const
{
    w = h = 0;
    if (s.empty() || !font_)
        return;
    HDC dc = static_cast<HDC>(dc_);
    HGDIOBJ prev = SelectObject(dc, static_cast<HFONT>(font_));
    SIZE sz{};
    // 0x415F60: GetTextExtentPointW on every Windows past 4 (the per-glyph GetCharWidthW sum is for Windows 9x only)
    if (GetTextExtentPointW(dc, s.c_str(), static_cast<int>(s.size()), &sz))
        w = sz.cx, h = sz.cy;
    SelectObject(dc, prev);
}

float GameFont::Advance(wchar_t c) const
{
    if (!font_)
        return 0;
    HDC dc = static_cast<HDC>(dc_);
    HGDIOBJ prev = SelectObject(dc, static_cast<HFONT>(font_));
    INT w = 0;
    GetCharWidthW(dc, static_cast<UINT>(c), static_cast<UINT>(c), &w); // the result is not checked (0x416EF9)
    SelectObject(dc, prev);
    return static_cast<float>(w);
}

int GameFont::Probe(int width, const std::wstring& s) const
{
    if (!font_)
        return 0;
    HDC dc = static_cast<HDC>(dc_);
    HGDIOBJ prev = SelectObject(dc, static_cast<HFONT>(font_));
    const u32 limit = static_cast<u32>(width);
    u32 sum = 0;
    int n = 0;
    for (size_t i = 0; i < s.size() && sum < limit; ++i) // unsigned compares, as 0x417428
    {
        INT w = 0;
        GetCharWidthW(dc, static_cast<UINT>(s[i]), static_cast<UINT>(s[i]), &w);
        if (static_cast<u32>(w) + sum > limit)
            break;
        sum += static_cast<u32>(w);
        ++n;
    }
    SelectObject(dc, prev);
    return n;
}

std::vector<TextLine> LayoutText(const GameFont& f, const std::wstring& text, const float box[4], unsigned hAlign, unsigned vAlign,
                                 bool multiLine, int maxLines)
{
    std::vector<TextLine> lines;
    if (text.empty() || !f.ok())
        return lines;
    const int key = static_cast<int>(box[2]); // the wrap key: the box's width truncated (0x4143D9)
    if (multiLine)
    {
        // the greedy wrap (0x418180): chunks up to a space / tab / line break, each character's advance summed while the
        // sum stays within what is left of the width; a chunk that overflows after the first goes to the next line
        const int cap = maxLines < 0x400 ? maxLines : 0x400;
        const float wrap = static_cast<float>(static_cast<double>(static_cast<u32>(key)));
        int remain = static_cast<int>(text.size());
        size_t cursor = 0;
        int count = 0;
        while (remain > 0)
        {
            std::wstring buf;
            bool first = true, done = false;
            float left = wrap;
            const int before = remain;
            while (!done)
            {
                int taken = 0, kind = -1;
                float acc = 0;
                bool hit = false;
                do
                {
                    const wchar_t ch = cursor + taken < text.size() ? text[cursor + taken] : L'\0';
                    const float adv = f.Advance(ch);
                    if (ch == L'\0')
                    {
                        kind = 2;
                        break;
                    }
                    if (ch == L'\r' || ch == L'\n')
                        kind = 1, hit = true;
                    else if (ch == L' ' || ch == L'\t')
                        kind = 0, hit = true;
                    else if (!(static_cast<double>(acc) + adv <= static_cast<double>(left)))
                    {
                        kind = 3;
                        break;
                    }
                    ++taken;
                    acc = static_cast<float>(static_cast<double>(adv) + acc);
                } while (!hit);
                if (first || kind != 3)
                {
                    for (int k = 0; k < taken; ++k, ++cursor)
                        if (text[cursor] != L'\r' && text[cursor] != L'\n')
                            buf += text[cursor];
                    left = static_cast<float>(static_cast<double>(left) - acc);
                    remain -= taken;
                }
                if (kind != 0)
                    done = true;
                first = false;
            }
            if (count < cap)
            {
                TextLine l;
                l.text = buf;
                while (l.text.size() > 1 && l.text.back() == L' ') // trailing spaces cut, never below one character (0x415682)
                    l.text.pop_back();
                lines.push_back(l);
                ++count;
            }
            if (remain == before)
                break; // no character fits the width: the game's loop would not end here; the bench stops (named in 334_)
        }
    }
    else if (f.Probe(key, text) > 0)
    {
        TextLine l;
        l.text = text;
        lines.push_back(l);
    }
    for (size_t i = 0; i < lines.size(); ++i)
    {
        TextLine& l = lines[i];
        f.Measure(l.text, l.w, l.h);
        const double y = static_cast<double>(static_cast<u32>(l.h * static_cast<int>(i))) + box[1]; // line i at y + h x i
        l.x = hAlign == 1   ? static_cast<float>((static_cast<double>(box[2]) - static_cast<u32>(l.w)) * 0.5 + box[0])
              : hAlign == 2 ? static_cast<float>(static_cast<double>(box[2]) + box[0] - l.w)
                            : box[0];
        const float yl = static_cast<float>(y);
        l.y = vAlign == 1   ? static_cast<float>((static_cast<double>(box[3]) - static_cast<u32>(l.h)) * 0.5 + yl)
              : vAlign == 2 ? static_cast<float>(static_cast<double>(box[3]) + yl - l.h)
                            : yl;
    }
    return lines;
}

// ---------------------------------------------------------------- the scratch (0x412670) and the pages (0x4127D0)
TextScratch::TextScratch(int cap) : cap_(cap)
{
    const size_t bits = static_cast<size_t>(cap) * cap * 2;
    block_ = static_cast<unsigned char*>(malloc(0x28 + bits));
    if (!block_)
        return;
    memset(block_, 0, 0x28);
    BITMAPINFOHEADER& hd = *reinterpret_cast<BITMAPINFOHEADER*>(block_);
    hd.biSize = sizeof(BITMAPINFOHEADER);
    hd.biWidth = cap;
    hd.biHeight = -cap;
    hd.biPlanes = 1;
    hd.biBitCount = 16;
    hd.biCompression = BI_RGB;
    hd.biSizeImage = static_cast<DWORD>(bits);
    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, cap, cap);
    GetDIBits(dc, bmp, 0, 1, nullptr, reinterpret_cast<BITMAPINFO*>(block_), DIB_RGB_COLORS);
    ReleaseDC(nullptr, screen);
    prev_ = SelectObject(dc, bmp);
    SetTextAlign(dc, TA_LEFT | TA_TOP);
    SetBkColor(dc, RGB(0, 0, 0));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    dc_ = dc, bmp_ = bmp;
}

TextScratch::~TextScratch()
{
    if (dc_)
    {
        SelectObject(static_cast<HDC>(dc_), static_cast<HGDIOBJ>(prev_));
        DeleteObject(static_cast<HBITMAP>(bmp_));
        DeleteDC(static_cast<HDC>(dc_));
    }
    free(block_);
}

bool TextScratch::Rasterize(const GameFont& f, const std::wstring& s, TextImage& img, bool pow2Check)
{
    img = TextImage();
    if (!dc_ || !block_ || !f.ok())
        return img.error = "no GDI scratch or no font", false;
    f.Measure(s, img.w, img.h);
    if (img.w <= 0 || img.h <= 0)
        return img.error = "nothing to draw (an empty extent)", false;
    if (pow2Check && (Pow2(static_cast<u32>(img.w)) > static_cast<u32>(cap_) || Pow2(static_cast<u32>(img.h)) > static_cast<u32>(cap_)))
        return img.error = "the extent rounded up passes the text cap: the game draws nothing (0x41281F)", false;
    HDC dc = static_cast<HDC>(dc_);
    HGDIOBJ prevFont = SelectObject(dc, static_cast<HFONT>(f.hfont()));
    const u16* src = reinterpret_cast<const u16*>(block_ + 0x28);
    bool good = true;
    for (int leftH = img.h; leftH > 0; leftH -= cap_)
    {
        const int tileH = leftH >= cap_ ? cap_ : leftH;
        std::vector<TextPage> row;
        for (int leftW = img.w; leftW > 0; leftW -= cap_)
        {
            const int tileW = leftW < cap_ ? leftW : cap_;
            TextPage pg;
            pg.srcX = img.w - leftW, pg.srcY = img.h - leftH, pg.usedW = tileW, pg.usedH = tileH;
            auto t = std::make_shared<Texture>();
            t->w = Pow2(static_cast<u32>(tileW)), t->h = Pow2(static_cast<u32>(tileH)), t->format = 25; // D3DFMT_A1R5G5B5
            t->levels.assign(1, std::vector<u8>(static_cast<size_t>(t->w) * t->h * 2, 0));
            RECT clip = {0, 0, tileW, tileH};
            if (!ExtTextOutW(dc, -pg.srcX, -pg.srcY, ETO_OPAQUE, &clip, s.c_str(), static_cast<UINT>(wcslen(s.c_str())), nullptr))
            {
                good = false;
                img.error = "ExtTextOutW failed";
            }
            else
            {
                SelectObject(dc, static_cast<HGDIOBJ>(prev_));
                GetDIBits(dc, static_cast<HBITMAP>(bmp_), 0, static_cast<UINT>(cap_), block_ + 0x28, reinterpret_cast<BITMAPINFO*>(block_),
                          DIB_RGB_COLORS);
                SelectObject(dc, static_cast<HBITMAP>(bmp_));
                u16* dst = reinterpret_cast<u16*>(t->levels[0].data());
                for (int y = 0; y < tileH; ++y)
                    for (int x = 0; x < tileW; ++x)
                    {
                        const u16 p = src[static_cast<size_t>(y) * cap_ + x];
                        dst[static_cast<size_t>(y) * t->w + x] = static_cast<u16>(p ? (p | 0x8000) : 0);
                    }
            }
            pg.tex = t;
            row.push_back(pg);
        }
        img.rows.push_back(row);
    }
    SelectObject(dc, prevFont);
    return good;
}

std::string UsedHash(const Texture& t, int usedW, int usedH)
{
    u64 h = 0xcbf29ce484222325ull;
    if (t.levels.empty() || t.format != 25 || usedW > static_cast<int>(t.w) || usedH > static_cast<int>(t.h))
        return "none";
    const std::vector<u8>& l = t.levels[0];
    for (int y = 0; y < usedH; ++y)
        for (int x = 0; x < usedW * 2; ++x)
            h = (h ^ l[static_cast<size_t>(y) * t.w * 2 + x]) * 0x100000001b3ull;
    char b[20];
    sprintf_s(b, "%016llx", static_cast<unsigned long long>(h));
    return b;
}

// ---------------------------------------------------------------- the paint (0x412E50)
namespace
{
// A text draw's command: the text pass's states (docs\game\rendering.md: text 0x403EA0, runs 0x4042C0): the interface pass's
// context with lighting off, vertex colour on, clipping off, z writes off; blend per run; stage 0 MODULATE(texture,
// diffuse), CLAMP, MIN / MAG POINT (0x417F10), the frame's stage-0 mip filter. Pretransformed quads: XYZRHW | DIFFUSE |
// SPECULAR | TEX1.
DrawCmd TextCmd(const std::shared_ptr<Texture>& tex, int blend, const TextScreen& screen, const std::map<int, u32>& installRs, u32 stage0Mip,
                const std::string& tag)
{
    static const std::map<int, u32> kTextPass = {
        {7, 0},   {8, 3},   {9, 2},           {14, 0},  {15, 1},  {16, 1},  {22, 1},  {23, 8},  {24, 0},          {25, 5},
        {26, 0},  {28, 0},  {29, 0},          {34, 0},  {35, 0},  {47, 0},  {52, 0},  {60, 0},  {128, 0}, {136, 0},         {137, 0},
        {139, 0xFFFFFFFF},  {140, 0},         {141, 1}, {142, 0}, {143, 0}, {145, 1}, {146, 2}, {147, 2},         {148, 0},
        {151, 0}, {152, 0}, {161, 1},         {162, 0xFFFFFFFF},  {168, 0xF},         {171, 1}};
    DrawCmd d;
    d.tag = tag;
    d.prim = 4, d.fvf = 0x1C4, d.stride = 32;
    d.rs = kTextPass;
    for (const auto& r : installRs)
        if (r.first == 15 || r.first == 24 || r.first == 25) // the install's alpha test (rp8 [RenderPipeline])
            d.rs[r.first] = r.second;
    d.rs[27] = blend ? 1 : 0;           // ALPHABLENDENABLE
    d.rs[19] = blend == 1 ? 2u : 5u;    // SRCBLEND ONE / SRCALPHA
    d.rs[20] = blend == 1 ? 2u : 6u;    // DESTBLEND ONE / INVSRCALPHA
    d.st[0].tss = {{1, 4}, {2, 2}, {3, 0}, {4, 4}, {5, 2}, {6, 0}, {11, 0}, {13, 3}, {14, 3}, {16, 1}, {17, 1}, {18, stage0Mip}, {24, 0}};
    d.st[0].tex = tex;
    d.stages = 1;
    d.vp[2] = static_cast<u32>(screen.w), d.vp[3] = static_cast<u32>(screen.h);
    return d;
}
void AddQuad(DrawCmd& d, float x0, float y0, float x1, float y1, u32 colour, float u0, float v0, float u1, float v1)
{
    const u16 n = static_cast<u16>(d.verts.size() / 32);
    PutVert(d.verts, x0, y0, colour, u0, v0);
    PutVert(d.verts, x0, y1, colour, u0, v1);
    PutVert(d.verts, x1, y1, colour, u1, v1);
    PutVert(d.verts, x1, y0, colour, u1, v0);
    static const u16 kQuad[6] = {0, 1, 2, 0, 2, 3};
    for (u16 k : kQuad)
        d.idx.push_back(static_cast<u16>(n + k));
    d.prims = static_cast<u32>(d.idx.size() / 3);
}
} // namespace

void PaintText(const TextImage& img, const TextPaint& p, const TextScreen& screen, const std::map<int, u32>& installRs, u32 stage0Mip,
               std::vector<DrawCmd>& out)
{
    const float scale = screen.fontWidth > 800 ? 2.0f : 1.0f; // 0x412E8B: [0x610850] > 0x320 (jflp: H x 4 / 3)
    const float ox = static_cast<float>(floor(static_cast<double>(p.x))), oy0 = static_cast<float>(floor(static_cast<double>(p.y)));
    float ox2 = ox;
    int clipL = 0, clipR = screen.w - 1;
    const int tl = static_cast<int>(floor(static_cast<double>(p.trimLeft))), tr = static_cast<int>(floor(static_cast<double>(p.trimRight)));
    if (tr > 0 || tl > 0)
    {
        const double shifted = static_cast<double>(ox) - tl;
        clipR = static_cast<int>(static_cast<double>(static_cast<u32>(img.w)) + shifted - tr);
        clipR = clipR < 0 ? 0 : clipR > screen.w - 1 ? screen.w - 1 : clipR;
        if (tl > 0)
        {
            clipL = static_cast<int>(ox);
            ox2 = static_cast<float>(shifted);
            clipL = clipL < 0 ? 0 : clipL;
        }
    }
    const float cl = static_cast<float>(clipL), cr = static_cast<float>(clipR), bottom = static_cast<float>(screen.h - 1);
    for (const auto& row : img.rows)
        for (const TextPage& pg : row)
        {
            const float x0 = static_cast<float>(static_cast<double>(static_cast<u32>(pg.srcX)) + ox2 - 0.5);
            const float y0 = static_cast<float>(static_cast<double>(static_cast<u32>(pg.srcY)) + oy0 - 0.5);
            float u0 = 0, v0 = 0;
            float u1 = static_cast<float>(static_cast<double>(pg.usedW) / static_cast<double>(static_cast<int>(pg.tex->w)));
            float v1 = static_cast<float>(static_cast<double>(pg.usedH) / static_cast<double>(static_cast<int>(pg.tex->h)));
            float cx0 = x0, cy0 = y0;
            float x1 = static_cast<float>(static_cast<double>(pg.usedW) + x0), y1 = static_cast<float>(static_cast<double>(pg.usedH) + y0);
            float sx0 = static_cast<float>(static_cast<double>(x0) + scale), sy0 = static_cast<float>(static_cast<double>(y0) + scale);
            float sx1 = static_cast<float>(static_cast<double>(x1) + scale), sy1 = static_cast<float>(static_cast<double>(y1) + scale);
            if (!Clip1D(cx0, x1, u0, u1, cl, cr, static_cast<float>(static_cast<double>(x1) - x0 + 1.0)))
                continue;
            if (!Clip1D(cy0, y1, v0, v1, 0, bottom, static_cast<float>(static_cast<double>(y1) - cy0 + 1.0)))
                return;
            DrawCmd d = TextCmd(pg.tex, p.blend, screen, installRs, stage0Mip, p.tag);
            if (p.shadow)
            {
                float su0 = 0, sv0 = 0, su1 = static_cast<float>(static_cast<double>(pg.usedW) / static_cast<int>(pg.tex->w));
                float sv1 = static_cast<float>(static_cast<double>(pg.usedH) / static_cast<int>(pg.tex->h));
                if (Clip1D(sx0, sx1, su0, su1, cl, cr, static_cast<float>(static_cast<double>(sx1) - sx0 + 1.0)) &&
                    Clip1D(sy0, sy1, sv0, sv1, 0, bottom, static_cast<float>(static_cast<double>(sy1) - sy0 + 1.0)))
                    AddQuad(d, sx0, sy0, sx1, sy1, p.shadowColour, su0, sv0, su1, sv1);
            }
            AddQuad(d, cx0, cy0, x1, y1, p.tint, u0, v0, u1, v1);
            out.push_back(std::move(d));
        }
}

// ---------------------------------------------------------------- the number faces (0x413710, 0x414070, 0x4137A0)
namespace
{
const char kNumberGlyphs[] = "-.0123456789MK%/"; // the strip's text (0x414070's string; 16 glyphs, the terminator 17th)
}

bool BuildNumberFace(TextScratch& scratch, const GameFont& f, NumberFace& face)
{
    face = NumberFace();
    std::wstring strip;
    for (const char* c = kNumberGlyphs; *c; ++c)
        strip += static_cast<wchar_t>(*c);
    if (!scratch.Rasterize(f, strip, face.strip, true) || face.strip.rows.empty())
        return face.error = "the number strip: " + face.strip.error, false;
    const TextPage& pg = face.strip.rows[0][0];
    // each glyph's GetCharWidthW (0x4170E0 over the strip's text and its terminator), summed into the strip's spans
    for (int i = 0; i < 17; ++i)
        face.adv[i] = static_cast<int>(f.Advance(i < 16 ? strip[static_cast<size_t>(i)] : L'\0'));
    face.v1 = static_cast<float>(static_cast<double>(pg.usedH) / static_cast<double>(static_cast<int>(pg.tex->h)));
    float prev = 0, sum = 0;
    for (int i = 0; i < 17; ++i)
    {
        sum = static_cast<float>(static_cast<double>(face.adv[i]) + sum);
        face.u0[i] = prev;
        face.u1[i] = static_cast<float>(static_cast<double>(sum) / static_cast<double>(pg.tex->w));
        prev = face.u1[i];
    }
    return true;
}

std::vector<u8> NumberGlyphs(const std::string& printed)
{
    std::vector<u8> out;
    for (char c : printed)
    {
        const char* at = strchr(kNumberGlyphs, c);
        out.push_back(static_cast<u8>(c && at ? at - kNumberGlyphs : 0)); // 0x414E84: an unknown byte is glyph 0
    }
    return out;
}

std::wstring NumberText(const std::vector<u8>& glyphs)
{
    std::wstring s;
    for (u8 g : glyphs)
        s += g < 16 ? static_cast<wchar_t>(kNumberGlyphs[g]) : L'?';
    return s;
}

void PaintNumber(const NumberFace& face, const std::vector<u8>& glyphs, const TextPaint& p, const TextScreen& screen,
                 const std::map<int, u32>& installRs, u32 stage0Mip, DrawCmd& batch)
{
    if (face.strip.rows.empty() || glyphs.empty())
        return;
    const TextPage& pg = face.strip.rows[0][0];
    if (batch.verts.empty())
        batch = TextCmd(pg.tex, p.blend, screen, installRs, stage0Mip, p.tag);
    const float scale = static_cast<float>(screen.fontWidth > 800 ? 2 : 1); // 0x4138BE
    const float x0 = static_cast<float>(floor(static_cast<double>(p.x)) - 0.5), y0 = static_cast<float>(floor(static_cast<double>(p.y)) - 0.5);
    int w = 0;
    for (u8 g : glyphs)
        w += face.adv[g < 17 ? g : 0];
    const int h = face.strip.h; // the strip string's measured height
    const float x1 = static_cast<float>(static_cast<double>(static_cast<u32>(w)) + x0 + scale);
    const float y1 = static_cast<float>(static_cast<double>(static_cast<u32>(h)) + y0 + scale);
    float cx0 = x0, cy0 = y0, cx1 = x1, cy1 = y1, cu0 = 0, cv0 = 0, cu1 = 1, cv1 = face.v1;
    if (!Clip1D(cy0, cy1, cv0, cv1, 0, static_cast<float>(screen.h - 1), static_cast<float>(static_cast<double>(y1) - y0 + 1.0)))
        return;
    if (!Clip1D(cx0, cx1, cu0, cu1, 0, static_cast<float>(screen.w - 1), static_cast<float>(static_cast<double>(x1) - x0 + 1.0)))
        return;
    float pen = x0;
    for (u8 g : glyphs)
    {
        const int gi = g < 17 ? g : 0;
        const float gx0 = pen;
        pen = static_cast<float>(static_cast<double>(static_cast<float>(face.adv[gi])) + pen);
        if (gx0 < cx0)
            continue;
        if (pen >= cx1)
            return;
        if (p.shadow)
        {
            float sx0 = static_cast<float>(static_cast<double>(gx0) + scale), sx1 = static_cast<float>(static_cast<double>(pen) + scale);
            float su0 = face.u0[gi], su1 = face.u1[gi];
            const float sy0 = static_cast<float>(static_cast<double>(cy0) + scale);
            if (Clip1D(sx0, sx1, su0, su1, 0, static_cast<float>(screen.w - 1), static_cast<float>(static_cast<double>(sx1) - sx0 + 1.0)))
                AddQuad(batch, sx0, sy0, sx1, cy1, p.shadowColour, su0, cv0, su1, cv1);
        }
        const float gy1 = static_cast<float>(static_cast<double>(cy1) - scale);
        if (!(gy1 >= cy0))
            continue;
        AddQuad(batch, gx0, cy0, pen, gy1, p.tint, face.u0[gi], cv0, face.u1[gi], cv1);
    }
}
} // namespace classic
