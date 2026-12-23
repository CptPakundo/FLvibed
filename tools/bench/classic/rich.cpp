// The native bench's rich text (audit 339_, unit C2b): see rich.h. Included after text.cpp in classic_all.cpp: it uses that file's
// ini reader, Clip1D, TextCmd and AddQuad (one translation unit, one unnamed namespace).
#include "rich.h"
#include "../safefmt.h"

#include <deque>
#include <fstream>
#include <list>

namespace classic
{
const char* RichKindName(RichKind k)
{
    static const char* const n[] = {"TRA", "TEXT", "TEXTPTR", "PARA", "JUSTIFY", "ATTRIB", "POS", "CLIP", "STYLE", "REF", "IMAGE", "NULL", "UNKNOWN"};
    return n[static_cast<int>(k)];
}

std::string RichNodeText(const RichNode& n)
{
    char b[160];
    std::string s = RichKindName(n.kind);
    switch (n.kind)
    {
    case RichKind::Tra:
        sprintf_s(b, " attrs=%08X mask=%08X def=%08X", n.attrs, n.mask, n.def);
        s += b;
        break;
    case RichKind::Text:
    case RichKind::TextPtr:
        s += " text=";
        for (wchar_t c : n.text)
            sprintf_s(b, "%04x", static_cast<unsigned>(c)), s += b;
        break;
    case RichKind::Justify:
    case RichKind::Attrib:
        sprintf_s(b, " %d", n.mode);
        s += b;
        break;
    case RichKind::Pos:
        sprintf_s(b, " relh=%u relv=%u h=%.9g v=%.9g", n.relH ? 1 : 0, n.relV ? 1 : 0, n.h, n.v);
        s += b;
        break;
    case RichKind::Clip:
        sprintf_s(b, " %d,%d,%d,%d", n.rect[0], n.rect[1], n.rect[2], n.rect[3]);
        s += b;
        break;
    case RichKind::Style:
        sprintf_s(b, " id=%04X", n.style);
        s += b;
        break;
    default:
        break;
    }
    return s;
}

u16 RichStyleId(const std::string& name)
{
    u32 crc = 0xFFFF;
    for (unsigned char c : name)
    {
        crc = c ^ (((crc & 0xFF) << 8) | ((crc >> 8) & 0xFF));
        crc ^= (crc >> 4) & 0xF;
        crc ^= crc << 12;
        crc ^= (crc & 0xFF) << 5;
        crc &= 0xFFFF;
    }
    return static_cast<u16>(crc);
}

// ---------------------------------------------------------------- the rich fonts (Common.dll 0x063277F0, 0x06326410)
RichFonts::RichFonts(const std::vector<RichFontSlot>& slots, int screenH)
{
    static const char* const kFace[4] = {"Vibrocentric", "Vibrocentric", "Arial Unicode MS", "Arial Unicode MS"};
    static const int kSize[4] = {16, 18, 22, 26};
    std::string face[32];
    int size[32];
    for (int i = 0; i < 32; ++i)
        face[i] = kFace[(i + 2) % 4], size[i] = kSize[(i + 2) % 4];
    for (size_t i = 0; i < slots.size() && i < 32; ++i)
        if (!slots[i].face.empty())
            face[i] = slots[i].face, size[i] = slots[i].size;
    scale_ = static_cast<float>(static_cast<double>(screenH) / 768.0);
    shadow_ = static_cast<int>(static_cast<double>(scale_) + static_cast<double>(scale_));
    HDC dc = CreateCompatibleDC(nullptr);
    for (int i = 0; i < 256; ++i)
    {
        Entry& e = fonts_[i];
        const int slot = i >> 3, combo = i & 7;
        e.size = size[slot];
        e.lf.lfHeight = static_cast<LONG>(static_cast<double>(e.size) * static_cast<double>(scale_));
        e.lf.lfCharSet = 1;
        e.lf.lfOutPrecision = 4;
        e.lf.lfQuality = 4;
        e.lf.lfWeight = (combo & 1) ? 700 : 400;
        e.lf.lfItalic = (combo & 2) ? 1 : 0;
        e.lf.lfUnderline = (combo & 4) ? 1 : 0;
        strncpy_s(e.lf.lfFaceName, face[slot].c_str(), 31);
        e.font = CreateFontIndirectA(&e.lf);
        if (e.font)
        {
            HGDIOBJ old = SelectObject(dc, static_cast<HFONT>(e.font));
            GetTextMetricsA(dc, &e.tm);
            SelectObject(dc, old);
        }
    }
    DeleteDC(dc);
}

RichFonts::~RichFonts()
{
    for (Entry& e : fonts_)
        if (e.font)
            DeleteObject(static_cast<HFONT>(e.font));
}

// ---------------------------------------------------------------- the exe's own styles (ChatRegisterTextStyles 0x468C20)
namespace
{
// The install's Freelancer.exe as the loader maps it: bytes by virtual address through the section table (an address past a
// section's file bytes reads 0, as uninitialised data does), and the .text bytes for a scan
struct ExeImage
{
    std::vector<u8> file;
    struct Section
    {
        u32 va = 0, vsize = 0, raw = 0, rawSize = 0;
        bool code = false;
    };
    std::vector<Section> sections;
    bool Open(const std::string& path)
    {
        std::ifstream f(Wide(path), std::ios::binary);
        if (!f)
            return false;
        file.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
        if (file.size() < 0x40 || file[0] != 'M' || file[1] != 'Z')
            return false;
        const u32 pe = U32(file, 0x3C);
        if (pe + 0xF8 > file.size() || U32(file, pe) != 0x00004550)
            return false;
        const u16 n = U16(file, pe + 6), opt = U16(file, pe + 20);
        const u32 base = U32(file, pe + 24 + 28);
        for (u16 i = 0; i < n; ++i)
        {
            const size_t s = pe + 24 + opt + static_cast<size_t>(i) * 40;
            Section sec;
            sec.vsize = U32(file, s + 8), sec.va = base + U32(file, s + 12), sec.rawSize = U32(file, s + 16), sec.raw = U32(file, s + 20);
            sec.code = (U32(file, s + 36) & 0x20000000u) != 0; // IMAGE_SCN_MEM_EXECUTE
            sections.push_back(sec);
        }
        return !sections.empty();
    }
    // false: the address is in no section
    bool Byte(u32 va, u8& v) const
    {
        for (const Section& s : sections)
            if (va >= s.va && va < s.va + (std::max)(s.vsize, s.rawSize))
                return v = va - s.va < s.rawSize && s.raw + (va - s.va) < file.size() ? file[s.raw + (va - s.va)] : 0, true;
        return false;
    }
    bool Bytes(u32 va, size_t n, std::vector<u8>& out) const
    {
        out.resize(n);
        for (size_t i = 0; i < n; ++i)
            if (!Byte(va + static_cast<u32>(i), out[i]))
                return false;
        return true;
    }
    bool Dword(u32 va, u32& v) const
    {
        std::vector<u8> b;
        return Bytes(va, 4, b) ? (memcpy(&v, b.data(), 4), true) : false;
    }
    // every virtual address in the code sections where `pattern` starts
    std::vector<u32> Find(const std::vector<u8>& pattern) const
    {
        std::vector<u32> hits;
        for (const Section& s : sections)
            if (s.code)
                for (u32 i = 0; i + pattern.size() <= s.rawSize && s.raw + i + pattern.size() <= file.size(); ++i)
                    if (!memcmp(file.data() + s.raw + i, pattern.data(), pattern.size()))
                        hits.push_back(s.va + i);
        return hits;
    }
};
std::vector<u8> LeBytes(u32 v, std::vector<u8> head)
{
    for (int i = 0; i < 4; ++i)
        head.push_back(static_cast<u8>(v >> (8 * i)));
    return head;
}

// A static object's byte as the exe's static constructors leave it (they run before WinMain): its one writer in the code,
// `MOV byte [a], imm8` (C6 05 a imm8), or the dword store of a `MOV EAX, [d]; (AND EAX, m;) OR EAX, c; ...; MOV [d], EAX`
// (A1 d .. 0D c .. A3 d) over d .. d + 3 (the file's bytes under the AND's mask). False when there is no single writer.
bool StaticByte(const ExeImage& exe, u32 a, u8& v, std::string& why)
{
    const std::vector<u32> imm = exe.Find(LeBytes(a, {0xC6, 0x05}));
    if (imm.size() == 1)
        return exe.Byte(imm[0] + 6, v);
    if (imm.size() > 1)
        return why = "more than one byte writer", false;
    for (u32 d = a - 3; d <= a; ++d)
    {
        const std::vector<u32> st = exe.Find(LeBytes(d, {0xA3}));
        for (u32 at : st)
        {
            // the constructor's start: `A1 d` within the 32 bytes before the store
            for (u32 back = 5; back <= 32; ++back)
            {
                std::vector<u8> code;
                if (!exe.Bytes(at - back, back, code) || code[0] != 0xA1 || U32(code, 1) != d)
                    continue;
                u32 andMask = 0xFFFFFFFFu, orValue = 0;
                bool haveOr = false;
                for (size_t i = 5; i + 5 <= code.size();)
                {
                    if (code[i] == 0x25)
                        andMask = U32(code, i + 1), i += 5;
                    else if (code[i] == 0x0D)
                        orValue = U32(code, i + 1), haveOr = true, i += 5;
                    else if (code[i] == 0xC6 && i + 7 <= code.size() && code[i + 1] == 0x05)
                        i += 7; // (the object's flags byte, the other writer)
                    else
                        break;
                }
                if (!haveOr)
                    continue;
                u32 file = 0;
                exe.Dword(d, file);
                const u32 value = (file & andMask) | orValue;
                return v = static_cast<u8>(value >> (8 * (a - d))), true;
            }
        }
    }
    return why = "no writer", false;
}
} // namespace

bool ExeRichStyles(const std::string& root, std::map<u16, RichList>& out, std::string& how)
{
    out.clear();
    ExeImage exe;
    const std::string exeFile = ExeFile(root); // (the install's, or the decrypted stand-in for an encrypted one: model.h)
    if (ExeEncrypted(exeFile))
        return how = exeFile + ": SafeDisc-encrypted on disk (its code cannot be read; --code-exe a decrypted exe of the same build)", false;
    if (!exe.Open(exeFile))
        return how = exeFile + ": not read", false;
    // 0x468C20 (called by the startup 0x5B1300 at 0x5B1CA0, before rich_fonts.ini's styles at 0x5B1CAA): ESI = the import of
    // StyleCollection::set_style(unsigned short, TextRenderAttributes const &) (0x5C6310), then `PUSH attrs; PUSH id; CALL ESI`
    // pairs, between them the interface colours copied into the attribute objects' colour bytes
    std::vector<u8> code;
    static const u8 kEsi[] = {0x8B, 0x35, 0x10, 0x63, 0x5C, 0x00};
    if (!exe.Bytes(0x468C3A, 0x200, code) || memcmp(code.data(), kEsi, sizeof kEsi))
        return how = "Freelancer.exe 0x468C3A: not HDE 0.7.1's style registrar (MOV ESI, [0x5C6310]); the exe's styles not made", false;
    std::map<u32, u8> written; // the bytes the registrar itself writes
    std::map<u32, std::string> why;
    auto byteAt = [&](u32 a, u8& v) {
        auto it = written.find(a);
        if (it != written.end())
            return v = it->second, true;
        std::string w;
        if (StaticByte(exe, a, v, w))
            return true;
        why[a] = w;
        return false;
    };
    u32 eax = 0, ecx = 0, edx = 0;
    std::vector<u32> pushes;
    size_t i = 7; // past PUSH EDI (0x468C40)
    bool bad = false;
    auto load = [&](u32 a, int n, u32& reg, int shift) {
        u8 b = 0;
        for (int k = 0; k < n; ++k)
        {
            if (!byteAt(a + k, b))
                bad = true;
            reg = (reg & ~(0xFFu << (8 * (k + shift)))) | (static_cast<u32>(b) << (8 * (k + shift)));
        }
    };
    while (i + 6 <= code.size() && !bad)
    {
        const u8 op = code[i];
        const u32 a = U32(code, i + 1);
        if (op == 0x68)
            pushes.push_back(a), i += 5;
        else if (op == 0xFF && code[i + 1] == 0xD6)
        {
            if (pushes.size() < 2)
                return how = "Freelancer.exe 0x468C20: a set_style call without its two arguments", false;
            const u16 id = static_cast<u16>(pushes[pushes.size() - 1]);
            const u32 obj = pushes[pushes.size() - 2];
            u32 attrs = 0;
            load(obj, 4, attrs, 0);
            // StyleCollection::set_style (Common.dll 0x0632A4B0 -> 0x0632A2F0): the style's list emptied, then one TRA {attrs,
            // mask FFFFFFFF, default mask 0}, held as its clone (attributes under the mask)
            RichNode t;
            t.kind = RichKind::Tra, t.attrs = attrs, t.mask = 0xFFFFFFFFu, t.def = 0;
            out[id] = RichList{t};
            i += 2;
        }
        else if (op == 0x83 && code[i + 1] == 0xC4)
            i += 3;
        else if (op == 0xA1)
            load(a, 4, eax, 0), i += 5;
        else if (op == 0xA0)
            load(a, 1, eax, 0), i += 5;
        else if (op == 0x8A && (code[i + 1] == 0x0D || code[i + 1] == 0x15))
            load(U32(code, i + 2), 1, code[i + 1] == 0x0D ? ecx : edx, 0), i += 6;
        else if (op == 0xA2)
            written[a] = static_cast<u8>(eax), i += 5;
        else if (op == 0x88 && (code[i + 1] == 0x25 || code[i + 1] == 0x0D || code[i + 1] == 0x15))
            written[U32(code, i + 2)] = static_cast<u8>(code[i + 1] == 0x25 ? eax >> 8 : code[i + 1] == 0x0D ? ecx : edx), i += 6;
        else
            break;
    }
    if (bad)
        return how = "Freelancer.exe: a style's attribute byte has no single static writer (" + (why.empty() ? std::string("?") : why.begin()->second) + ")", false;
    if (0x468C3A + i != 0x468E06 || out.empty())
        return how = "Freelancer.exe 0x468C20: the registrar's calls did not end at 0x468E06 (another build)", false;
    // the last style, 0x4433: a list {TRA {flags at 0x468E46, colour the OR at 0x468E37, mask FFFFFFFF (0x468E31), default
    // mask 0}, JUSTIFY 1 (0x468EC6)} handed to set_style(unsigned short, RenderDisplayList const &) (0x468F54 .. 0x468F59)
    std::vector<u8> t1, t2, t3, t4, t5;
    if (!exe.Bytes(0x468E2B, 6, t1) || !exe.Bytes(0x468E31, 2, t2) || !exe.Bytes(0x468E37, 6, t3) || !exe.Bytes(0x468E46, 5, t4) ||
        !exe.Bytes(0x468EC6, 2, t5) || t1[0] != 0x81 || t1[1] != 0xE2 || t2[0] != 0x6A || t2[1] != 0xFF || t3[0] != 0x81 || t3[1] != 0xCA ||
        t4[0] != 0xC6 || t4[1] != 0x44 || t4[2] != 0x24 || t4[3] != 0x20 || t5[0] != 0x6A)
        return how = "Freelancer.exe 0x468E2B .. 0x468EC6: not HDE 0.7.1's list style", false;
    std::vector<u8> push;
    if (!exe.Bytes(0x468F54, 11, push) || push[0] != 0x68 || push[5] != 0xFF || push[6] != 0x15)
        return how = "Freelancer.exe 0x468F54: not the list style's PUSH id; CALL", false;
    RichNode tra, just;
    tra.kind = RichKind::Tra, tra.attrs = t4[4] | ((U32(t3, 2) & 0xFFFFFFu) << 8), tra.mask = 0xFFFFFFFFu, tra.def = 0;
    just.kind = RichKind::Justify, just.mode = t5[1];
    out[static_cast<u16>(U32(push, 1))] = RichList{tra, just};
    char b[120];
    sprintf_s(b, "%zu built-in styles from Freelancer.exe (0x468C20)", out.size());
    how = b;
    return true;
}

// ---------------------------------------------------------------- rich_fonts.ini (0x57E310)
bool OpenRichStyles(const std::string& root, RichStyles& out)
{
    out = RichStyles();
    // the exe's own styles first, then the file's over them (the startup's order: 0x5B1CA0, then 0x5B1CAA)
    std::string exeHow;
    if (!ExeRichStyles(root, out.styles, exeHow))
        return out.error = exeHow, false;
    for (const auto& s : out.styles)
    {
        char n[16];
        sprintf_s(n, "exe:%04X", s.first);
        out.names[s.first] = n;
    }
    bool ok = false;
    std::string rel = "fonts\\rich_fonts.ini";
    for (const IniLine& l : ReadIni(root + "\\EXE\\freelancer.ini", ok))
        if (l.section == "data" && l.key == "rich_fonts")
            rel = l.value;
    const std::string path = root + "\\DATA\\" + rel;
    {
        std::ifstream f(path, std::ios::binary);
        char magic[4] = {};
        if (!f)
            return out.error = path + " missing", false;
        (void)f.read(magic, 4); // (a binary BINI file, vanilla 1.1's, is decoded by ReadIni: core\game\ini.cpp)
    }
    const std::vector<IniLine> ini = ReadIni(path, ok);
    out.slots.resize(32);
    // a [Style]: name, font, bold, italic, underline, color, justify in any order; the TRA's mask has a field's bits once it is named
    std::string name;
    u32 attrs = 0, mask = 0;
    int justify = -1, fileStyles = 0;
    bool inStyle = false;
    auto flush = [&]() {
        if (!inStyle)
            return;
        RichList list;
        if (justify >= 0)
        {
            RichNode j;
            j.kind = RichKind::Justify, j.mode = justify;
            list.push_back(j);
        }
        RichNode t;
        t.kind = RichKind::Tra, t.attrs = attrs & mask, t.mask = mask, t.def = 0; // (the list holds a clone: attributes under the mask)
        list.push_back(t);
        const u16 id = RichStyleId(name);
        out.styles[id] = list, out.names[id] = name, ++fileStyles;
        inStyle = false;
    };
    int count = 0;
    for (const IniLine& l : ini)
    {
        if (l.key.empty())
        {
            flush();
            inStyle = l.section == "style";
            name.clear(), attrs = mask = 0, justify = -1;
            continue;
        }
        if (l.section == "truetype" && l.key == "font")
        {
            // font = slot, face, size
            const size_t a = l.value.find(','), b = a == std::string::npos ? a : l.value.find(',', a + 1);
            if (b == std::string::npos)
                continue;
            const int slot = atoi(l.value.c_str());
            if (slot < 0 || slot >= 32)
                continue;
            out.slots[slot].face = TTrim(l.value.substr(a + 1, b - a - 1));
            out.slots[slot].size = atoi(l.value.c_str() + b + 1);
            ++count;
        }
        else if (inStyle)
        {
            const std::string v = TLower(l.value);
            const bool on = v == "true" || v == "1" || v == "yes";
            if (l.key == "name")
                name = l.value;
            else if (l.key == "font")
                attrs = (attrs & ~0xF8u) | ((static_cast<u32>(atoi(l.value.c_str())) & 0x1F) << 3), mask |= 0xF8;
            else if (l.key == "bold")
                attrs = (attrs & ~1u) | (on ? 1u : 0u), mask |= 1;
            else if (l.key == "italic")
                attrs = (attrs & ~2u) | (on ? 2u : 0u), mask |= 2;
            else if (l.key == "underline")
                attrs = (attrs & ~4u) | (on ? 4u : 0u), mask |= 4;
            else if (l.key == "color")
            {
                int r = 0, g = 0, bl = 0;
                sscanf_s(l.value.c_str(), "%d , %d , %d", &r, &g, &bl);
                attrs = (attrs & 0xFFu) | (static_cast<u32>((r & 0xFF) | ((g & 0xFF) << 8) | ((bl & 0xFF) << 16)) << 8), mask |= 0xFFFFFF00u;
            }
            else if (l.key == "justify")
                justify = v == "left" ? 0 : v == "center" ? 1 : v == "right" ? 2 : justify;
        }
    }
    flush();
    const std::string b = benchfmt::Fmt("%d rich font slots and %d styles from %s over the ", count, fileStyles, rel.c_str());
    out.how = b + exeHow + " (" + std::to_string(out.styles.size()) + " in all)";
    return true;
}

// ---------------------------------------------------------------- the install's infocards and their XML (0x57DA40, 0x0632B020)
std::map<u32, std::wstring> InstallCards(const std::string& root, std::string& how)
{
    std::map<u32, std::wstring> out;
    std::vector<std::string> dlls = {"resources.dll"};
    bool ok = false;
    for (const IniLine& l : ReadIni(root + "\\EXE\\freelancer.ini", ok))
        if (l.section == "resources" && l.key == "dll")
            dlls.push_back(l.value);
    for (size_t d = 0; d < dlls.size(); ++d)
    {
        HMODULE m = LoadLibraryExA((root + "\\EXE\\" + dlls[d]).c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
        if (!m)
            continue;
        struct Ctx
        {
            std::map<u32, std::wstring>* out;
            u32 dll;
        } ctx = {&out, static_cast<u32>(d)};
        EnumResourceNamesW(
            m, MAKEINTRESOURCEW(23),
            [](HMODULE mod, LPCWSTR, LPWSTR name, LONG_PTR p) -> BOOL {
                if (!IS_INTRESOURCE(name))
                    return TRUE;
                Ctx& c = *reinterpret_cast<Ctx*>(p);
                HRSRC r = FindResourceW(mod, name, MAKEINTRESOURCEW(23));
                const wchar_t* t = r ? static_cast<const wchar_t*>(LockResource(LoadResource(mod, r))) : nullptr;
                if (!t)
                    return TRUE;
                size_t n = SizeofResource(mod, r) / 2;
                if (n && t[0] == 0xFEFF)
                    ++t, --n;
                (*c.out)[(c.dll << 16) | static_cast<u32>(reinterpret_cast<uintptr_t>(name))] = std::wstring(t, n);
                return TRUE;
            },
            reinterpret_cast<LONG_PTR>(&ctx));
        FreeLibrary(m);
    }
    how = std::to_string(out.size()) + " infocards in " + std::to_string(dlls.size()) + " resource DLLs";
    return out;
}

namespace
{
// The value as the RDLX handler reads a number (0x0632BD50): "0x.." hexadecimal, else decimal
unsigned long XmlNumber(const std::wstring& v)
{
    if (v.size() > 2 && v[0] == L'0' && v[1] == L'x')
        return wcstoul(v.c_str(), nullptr, 16);
    return static_cast<unsigned long>(wcstol(v.c_str(), nullptr, 10));
}
unsigned XmlNibble(wchar_t c)
{
    return iswdigit(c) ? c - L'0' : (c >= L'A' && c <= L'F') ? c - L'A' + 10 : (c >= L'a' && c <= L'f') ? c - L'a' + 10 : 0;
}
// wcsncmp(a, b, n) == 0 with n the length of a, as the handler compares names and values (a prefix of b matches)
bool XmlIs(const std::wstring& a, const wchar_t* b)
{
    return wcsncmp(a.c_str(), b, a.size()) == 0;
}
// The characters of a run as MSXML's SAX reader hands them: entities resolved, line ends normalised to LF
std::wstring XmlText(const std::wstring& s, size_t a, size_t b)
{
    std::wstring o;
    for (size_t i = a; i < b; ++i)
    {
        wchar_t c = s[i];
        if (c == L'\r')
        {
            o += L'\n';
            if (i + 1 < b && s[i + 1] == L'\n')
                ++i;
            continue;
        }
        if (c == L'&')
        {
            const size_t e = s.find(L';', i);
            if (e != std::wstring::npos && e < b)
            {
                const std::wstring ent = s.substr(i + 1, e - i - 1);
                wchar_t r = 0;
                if (ent == L"amp")
                    r = L'&';
                else if (ent == L"lt")
                    r = L'<';
                else if (ent == L"gt")
                    r = L'>';
                else if (ent == L"quot")
                    r = L'"';
                else if (ent == L"apos")
                    r = L'\'';
                else if (!ent.empty() && ent[0] == L'#')
                    r = static_cast<wchar_t>(ent.size() > 1 && (ent[1] == L'x' || ent[1] == L'X') ? wcstoul(ent.c_str() + 2, nullptr, 16)
                                                                                                    : wcstoul(ent.c_str() + 1, nullptr, 10));
                if (r)
                {
                    o += r;
                    i = e;
                    continue;
                }
            }
        }
        o += c;
    }
    return o;
}
} // namespace

bool ParseRichXml(const std::wstring& x, RichList& out)
{
    out.clear();
    size_t i = x.find_first_not_of(L" \t\r\n");
    if (i == std::wstring::npos || x[i] != L'<')
        return false;
    bool textOpen = false, sawRoot = false;
    while (i < x.size())
    {
        const size_t lt = x.find(L'<', i);
        if (lt == std::wstring::npos)
            break;
        if (lt > i && textOpen && !out.empty() && out.back().kind == RichKind::Text)
            out.back().text += XmlText(x, i, lt); // characters (0x0632BE60): only into an open TEXT
        if (!x.compare(lt, 4, L"<!--"))
        {
            const size_t e = x.find(L"-->", lt);
            if (e == std::wstring::npos)
                return false;
            i = e + 3;
            continue;
        }
        const size_t gt = x.find(L'>', lt);
        if (gt == std::wstring::npos)
            return false;
        i = gt + 1;
        if (x[lt + 1] == L'?' || x[lt + 1] == L'!')
            continue;
        const bool close = x[lt + 1] == L'/';
        size_t p = lt + (close ? 2 : 1);
        size_t q = p;
        while (q < gt && !iswspace(x[q]) && x[q] != L'/')
            ++q;
        const std::wstring name = x.substr(p, q - p);
        if (close)
        {
            // endElement (0x0632BDD0): RDL and TRA first (a prefix matches), then TEXT closes the text
            if (!XmlIs(name, L"RDL") && !XmlIs(name, L"TRA") && XmlIs(name, L"TEXT"))
                textOpen = false;
            continue;
        }
        sawRoot = true;
        // the attributes, in the document's order
        std::vector<std::pair<std::wstring, std::wstring>> attrs;
        p = q;
        while (p < gt)
        {
            while (p < gt && (iswspace(x[p]) || x[p] == L'/'))
                ++p;
            const size_t eq = x.find(L'=', p);
            if (p >= gt || eq == std::wstring::npos || eq > gt)
                break;
            std::wstring an = x.substr(p, eq - p);
            while (!an.empty() && iswspace(an.back()))
                an.pop_back();
            size_t v0 = x.find_first_of(L"\"'", eq);
            if (v0 == std::wstring::npos || v0 > gt)
                break;
            const size_t v1 = x.find(x[v0], v0 + 1);
            if (v1 == std::wstring::npos)
                return false;
            attrs.emplace_back(an, XmlText(x, v0 + 1, v1));
            p = v1 + 1;
        }
        const bool selfClosed = x[gt - 1] == L'/';
        RichNode n;
        if (XmlIs(name, L"RDL"))
            continue;
        if (XmlIs(name, L"TRA"))
        {
            u32 mask = 0, def = 0, a = 0;
            for (const auto& kv : attrs)
            {
                const std::wstring& k = kv.first;
                const std::wstring& v = kv.second;
                const bool explicitValue = wcsncmp(v.c_str(), L"default", v.size()) != 0;
                auto flag = [&](u32 bit) {
                    if (explicitValue)
                        a = wcsncmp(v.c_str(), L"true", v.size()) == 0 ? (a | bit) : (a & ~bit), mask |= bit;
                    else
                        mask |= bit, def |= bit;
                };
                if (XmlIs(k, L"mask"))
                    mask = XmlNumber(v);
                else if (XmlIs(k, L"def"))
                    def = XmlNumber(v);
                else if (XmlIs(k, L"data"))
                    a = XmlNumber(v);
                else if (XmlIs(k, L"color"))
                {
                    u32 col = 0xFFFFFF;
                    bool apply = true;
                    if (!v.empty() && v[0] == L'#')
                        col = v.size() == 7 ? (((XmlNibble(v[2]) * 16 + XmlNibble(v[1])) & 0xFF) | (((XmlNibble(v[4]) * 16 + XmlNibble(v[3])) & 0xFF) << 8) |
                                               (((XmlNibble(v[6]) * 16 + XmlNibble(v[5])) & 0xFF) << 16))
                                            : 0xFFFFFF; // (the digits of each byte swapped: 0x0632B2A0, as the game reads it)
                    else if (!explicitValue)
                        mask |= 0xFFFFFF00u, def |= 0xFFFFFF00u, apply = false;
                    else if (!v.empty() && !iswdigit(v[0]))
                    {
                        static const struct
                        {
                            const wchar_t* n;
                            u32 c;
                        } kNamed[8] = {{L"gray", 0x808080},     {L"blue", 0xE04848},    {L"green", 0x1DBF3B},  {L"aqua", 0xE0C387},
                                       {L"red", 0x1D1DBF},      {L"fuchsia", 0xC20088}, {L"yellow", 0x52EAF5}, {L"white", 0xFFFFFF}};
                        for (const auto& c : kNamed)
                            if (wcsncmp(v.c_str(), c.n, v.size()) == 0)
                            {
                                col = c.c;
                                break;
                            }
                    }
                    else
                        col = static_cast<u32>(XmlNumber(v) - 1);
                    if (apply)
                        a = (a & 0xFFu) | (col << 8), mask |= 0xFFFFFF00u;
                }
                else if (XmlIs(k, L"font"))
                {
                    if (explicitValue)
                    {
                        const u8 fb = static_cast<u8>(XmlNumber(v)), old = static_cast<u8>(a & 0xFF);
                        a = (a & ~0xFFu) | static_cast<u8>(static_cast<u8>(fb * 8 - 1) ^ (~old & 7));
                        mask |= 0xF8;
                    }
                    else
                        mask |= 0xF8, def |= 0xF8;
                }
                else if (XmlIs(k, L"bold"))
                    flag(1);
                else if (XmlIs(k, L"italic"))
                    flag(2);
                else if (XmlIs(k, L"underline"))
                    flag(4);
            }
            n.kind = RichKind::Tra, n.attrs = a & mask, n.mask = mask, n.def = def;
            out.push_back(n);
        }
        else if (XmlIs(name, L"TEXT"))
        {
            if (!textOpen)
            {
                n.kind = RichKind::Text;
                out.push_back(n);
                textOpen = !selfClosed;
            }
        }
        else if (XmlIs(name, L"PARA"))
            n.kind = RichKind::Para, out.push_back(n);
        else if (XmlIs(name, L"POS"))
        {
            n.kind = RichKind::Pos;
            for (const auto& kv : attrs)
                if (XmlIs(kv.first, L"v"))
                    n.v = static_cast<float>(wcstol(kv.second.c_str(), nullptr, 10));
                else if (XmlIs(kv.first, L"h"))
                    n.h = static_cast<float>(wcstol(kv.second.c_str(), nullptr, 10));
                else if (XmlIs(kv.first, L"relV"))
                    n.relV = wcsncmp(kv.second.c_str(), L"true", kv.second.size()) == 0;
                else if (XmlIs(kv.first, L"relH"))
                    n.relH = wcsncmp(kv.second.c_str(), L"true", kv.second.size()) == 0;
            out.push_back(n);
        }
        else if (XmlIs(name, L"STYLE"))
        {
            n.kind = RichKind::Style;
            for (const auto& kv : attrs)
                if (XmlIs(kv.first, L"id"))
                    n.style = static_cast<u16>(XmlNumber(kv.second));
            out.push_back(n);
        }
        else if (XmlIs(name, L"JUST"))
        {
            n.kind = RichKind::Justify;
            for (const auto& kv : attrs)
                if (XmlIs(kv.first, L"loc") && !kv.second.empty())
                    n.mode = (kv.second[0] == L'C' || kv.second[0] == L'c') ? 1 : (kv.second[0] == L'R' || kv.second[0] == L'r') ? 2 : 0;
            out.push_back(n);
        }
        else if (XmlIs(name, L"PUSH"))
            n.kind = RichKind::Attrib, n.mode = 0, out.push_back(n);
        else if (XmlIs(name, L"POP"))
            n.kind = RichKind::Attrib, n.mode = 1, out.push_back(n);
    }
    return sawRoot;
}

// ---------------------------------------------------------------- the DeviceTRC (Common.dll 0x06327380 .. 0x063284D0)
namespace
{
struct TrcState
{
    u32 attrs = 0;
    int posV = 0, posH = 0;
    RECT clip = {};
};
struct VisualSize
{
    int w = 0, h = 0, asc = 0, desc = 0;
};

struct Trc
{
    const RichFonts& f;
    const RichStyles& st;
    HDC dc = nullptr;
    u32 cur = 0xFFFFFF00u, def = 0xFFFFFF00u;
    std::list<u32> attrStack;     // front = the last pushed
    std::list<TrcState> states;   // front = the last pushed
    int posH = 0, posV = 0, originH = 0, originV = 0;
    RECT clip = {};
    bool aboveNt4 = true; // GetVersionExA's major > 4 on every Windows the bench runs on: GetTextExtentExPointW

    Trc(const RichFonts& fonts, const RichStyles& styles) : f(fonts), st(styles) {}
    u32 defaults() const { return attrStack.empty() ? def : attrStack.front(); }
    HFONT font() const { return static_cast<HFONT>(f.hfont(static_cast<int>(cur & 0xFF))); }
    void resetToDefault()
    {
        attrStack.clear();
        cur = def;
    }
    void setClip(const RECT& r)
    {
        if (dc)
        {
            if (r.bottom == r.top || r.left == r.right)
                SelectClipRgn(dc, nullptr);
            else
            {
                RECT o = r;
                OffsetRect(&o, originH, originV);
                if (HRGN g = CreateRectRgnIndirect(&o))
                    SelectClipRgn(dc, g), DeleteObject(g);
            }
        }
        clip = r;
    }
    RECT getClip()
    {
        if (dc)
        {
            HRGN g = CreateRectRgn(0, 0, 10, 10);
            const int r = GetClipRgn(dc, g);
            if (r == 0)
                clip = RECT{0, 0, 0, 0};
            else if (r != -1)
            {
                RECT box;
                GetRgnBox(g, &box);
                OffsetRect(&box, -originH, -originV);
                clip = box;
            }
            DeleteObject(g);
        }
        return clip;
    }
    TrcState getState()
    {
        TrcState s;
        s.attrs = cur, s.posH = posH, s.posV = posV, s.clip = getClip();
        return s;
    }
    void setState(const TrcState& s)
    {
        cur = s.attrs, posV = s.posV, posH = s.posH;
        setClip(s.clip);
    }
    int cellHeight() const { return f.metrics(static_cast<int>(cur & 0xFF)).tmHeight; }
    void metrics(int& asc, int& desc) const
    {
        const TEXTMETRICA& tm = f.metrics(static_cast<int>(cur & 0xFF));
        asc = tm.tmAscent, desc = tm.tmDescent;
    }
    void visualSize(const std::wstring& t, VisualSize& v) const
    {
        HGDIOBJ old = SelectObject(dc, font());
        SIZE sz;
        if (GetTextExtentPoint32W(dc, t.c_str(), static_cast<int>(t.size()), &sz))
            v.h = sz.cy, v.w = sz.cx;
        else
            v.w = v.h = 0;
        metrics(v.asc, v.desc);
        SelectObject(dc, old);
    }
    int fit(const std::wstring& t, int maxW) const
    {
        if (t.empty())
            return 0;
        HGDIOBJ old = SelectObject(dc, font());
        int n = 0;
        if (aboveNt4)
        {
            SIZE sz;
            if (!GetTextExtentExPointW(dc, t.c_str(), static_cast<int>(t.size()), maxW, &n, nullptr, &sz))
                n = 0;
        }
        SelectObject(dc, old);
        return n;
    }
    void text(const std::wstring& t, bool draw)
    {
        HGDIOBJ old = SelectObject(dc, font());
        const int n = static_cast<int>(t.size());
        if (draw)
        {
            SetTextAlign(dc, 0);
            SetBkColor(dc, 0);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, 0x0A0A0A);
            ExtTextOutW(dc, posH + originH + f.shadow(), posV + originV + f.shadow(), ETO_CLIPPED, nullptr, t.c_str(), n, nullptr);
            SetTextColor(dc, (cur >> 8) & 0xFFFFFF);
            ExtTextOutW(dc, posH + originH, posV + originV, ETO_CLIPPED, nullptr, t.c_str(), n, nullptr);
        }
        SIZE sz = {};
        GetTextExtentPoint32W(dc, t.c_str(), n, &sz);
        posH += sz.cx;
        SelectObject(dc, old);
    }
};

const RichList& StyleList(const RichStyles& st, u16 id)
{
    static const RichList empty; // StyleCollection::get_style: a miss is a static empty list (0x0632A4D0)
    auto it = st.styles.find(id);
    return it == st.styles.end() ? empty : it->second;
}

// A node's Execute (the vtables' slot 1)
void RichExecute(Trc& c, const RichNode& n, bool draw)
{
    switch (n.kind)
    {
    case RichKind::Tra:
    {
        const u32 merged = ((n.attrs & ~n.def) | (c.defaults() & n.def)) & n.mask; // 0x063286C0
        c.cur = merged | (c.cur & ~n.mask);
        break;
    }
    case RichKind::Text:
    case RichKind::TextPtr:
        c.text(n.text, draw);
        break;
    case RichKind::Attrib: // 0x063294E0: 0 push the current attributes, 1 pop, 2 clear
        if (n.mode == 0)
            c.attrStack.push_front(c.cur);
        else if (n.mode == 1 && !c.attrStack.empty())
            c.attrStack.pop_front();
        else if (n.mode == 2)
            c.attrStack.clear();
        break;
    case RichKind::Pos:
    {
        double h = n.h, v = n.v; // 0x06329780
        if (n.relH)
            h += c.posH;
        if (n.relV)
            v += c.posV;
        c.posV = static_cast<int>(v), c.posH = static_cast<int>(h);
        break;
    }
    case RichKind::Clip:
    {
        const RECT r = {n.rect[0], n.rect[1], n.rect[2], n.rect[3]};
        c.setClip(r);
        break;
    }
    case RichKind::Style:
        for (const RichNode& s : StyleList(c.st, n.style))
            RichExecute(c, s, draw);
        break;
    case RichKind::Ref:
        for (const RichNode& s : n.sub)
            RichExecute(c, s, draw);
        break;
    default:
        break;
    }
}

// A node's GetVisualSize (slot 3)
VisualSize RichMeasure(Trc& c, const RichNode& n)
{
    VisualSize v;
    switch (n.kind)
    {
    case RichKind::Text:
    case RichKind::TextPtr:
        c.visualSize(n.text, v);
        break;
    case RichKind::Para: // 0x06329880: one empty line of the current font
        v.h = c.cellHeight();
        c.metrics(v.asc, v.desc);
        break;
    case RichKind::Pos:
        if (n.relH)
            v.w = static_cast<int>(n.h);
        if (n.relV)
            v.h = static_cast<int>(n.v);
        break;
    default:
        break;
    }
    return v;
}

// A text node's SplitAtSize (0x06328F20): the characters that fit, back to the last white space unless `hard`
bool RichSplit(Trc& c, const RichNode& n, int maxW, bool hard, RichNode& left, RichNode& right)
{
    if (n.kind != RichKind::Text && n.kind != RichKind::TextPtr)
        return false;
    int fit = c.fit(n.text, maxW);
    const int len = static_cast<int>(n.text.size());
    if (fit >= len)
        return false;
    if (!hard)
    {
        int i = fit;
        while (i > 0 && !iswspace(n.text[static_cast<size_t>(i) - 1]))
            --i;
        fit = i;
    }
    if (fit == 0)
        return false;
    left = right = RichNode();
    left.kind = right.kind = RichKind::Text;
    left.text = n.text.substr(0, static_cast<size_t>(fit));
    right.text = n.text.substr(static_cast<size_t>(fit));
    return true;
}

// Clone() into a list: a TRA's attributes are masked (0x06328710)
RichNode Cloned(const RichNode& n)
{
    RichNode o = n;
    if (o.kind == RichKind::Tra)
        o.attrs &= o.mask;
    return o;
}

// LayoutRichText (0x06326600): width = the line's width, origin (h0, v0), single-line (the "." marker), wrap
RichLayout LayoutRich(Trc& c, const RichList& rdl, int width, int h0, int v0, bool singleLine, bool wrap)
{
    RichLayout out;
    c.states.push_front(c.getState());
    const int fullWidth = width;
    RichNode dot;
    dot.kind = RichKind::Text, dot.text = L".";
    RichNode dotAttrs;
    dotAttrs.kind = RichKind::Tra, dotAttrs.attrs = 0x10, dotAttrs.mask = 0xFF, dotAttrs.def = 0;
    c.states.push_front(c.getState());
    RichExecute(c, dotAttrs, false);
    const VisualSize dotSize = RichMeasure(c, dot);
    c.setState(c.states.front());
    c.states.pop_front();
    if (singleLine && dotSize.w < width)
        width -= dotSize.w;

    struct Entry
    {
        VisualSize size;
        RichNode node;
        bool para = false;
    };
    std::vector<Entry> line;
    int justify = 0, vCursor = v0, remaining = width;
    struct Frame
    {
        const RichList* list;
        size_t at;
    };
    std::deque<Frame> frames;
    frames.push_back({&rdl, 0});
    RichNode pending;
    bool have = false;
    for (int guard = 0; guard < 1000000; ++guard)
    {
        if (frames.empty() && !have && line.empty())
            break;
        bool broken = false, flush = false;
        if (!have)
        {
            if (frames.empty())
                flush = true;
            else
            {
                Frame& top = frames.back();
                if (top.at >= top.list->size())
                {
                    frames.pop_back();
                    continue;
                }
                const RichNode& n = (*top.list)[top.at++];
                if (n.kind == RichKind::Ref)
                {
                    frames.push_back({&n.sub, 0});
                    continue;
                }
                if (n.kind == RichKind::Style)
                {
                    frames.push_back({&StyleList(c.st, n.style), 0});
                    continue;
                }
                pending = n, have = true;
            }
        }
        if (!flush)
        {
            if (pending.kind == RichKind::Para)
            {
                RichExecute(c, pending, false);
                line.push_back({RichMeasure(c, pending), pending, true});
                have = false;
            }
            else if (pending.kind == RichKind::Justify)
            {
                justify = pending.mode;
                have = false;
                continue;
            }
            else
            {
                VisualSize sz = RichMeasure(c, pending);
                if (sz.w <= remaining)
                {
                    RichExecute(c, pending, false);
                    line.push_back({sz, pending, false});
                    remaining -= sz.w;
                    have = false;
                    continue;
                }
                RichNode left, right;
                bool done = false;
                if (!singleLine)
                {
                    if (wrap && RichSplit(c,pending, remaining, false, left, right))
                    {
                        line.push_back({RichMeasure(c, left), left, false});
                        pending = right;
                        broken = done = true;
                    }
                    else if (remaining != width && wrap)
                        broken = done = true; // the node waits for the next line
                }
                if (!done)
                {
                    if (RichSplit(c, pending, remaining, true, left, right))
                    {
                        line.push_back({RichMeasure(c, left), left, false});
                        pending = right;
                    }
                    else if (singleLine)
                        have = false;
                    else
                    {
                        line.push_back({sz, pending, false});
                        have = false;
                    }
                    broken = true;
                }
            }
        }
        // the line's flush
        if (singleLine && broken)
        {
            if (dotSize.w >= fullWidth)
                line.clear();
            line.push_back({VisualSize(), dotAttrs, false});
            line.push_back({dotSize, dot, false});
        }
        int lineW = 0, below = 0, asc = 0;
        for (const Entry& e : line)
        {
            below = std::max(below, e.size.h - e.size.asc);
            asc = std::max(asc, e.size.asc);
            lineW += e.size.w;
        }
        int h = h0;
        if (justify == 1)
            h = (fullWidth - lineW) / 2 + h0;
        else if (justify == 2)
            h = fullWidth - lineW + h0;
        for (const Entry& e : line)
        {
            if (!e.para)
            {
                if (e.size.w > 0)
                {
                    RichNode p;
                    p.kind = RichKind::Pos, p.h = static_cast<float>(h), p.v = static_cast<float>(asc - e.size.asc + vCursor);
                    out.nodes.push_back(p);
                }
                out.nodes.push_back(Cloned(e.node));
            }
            h += e.size.w;
        }
        vCursor += below + asc;
        line.clear();
        remaining = width;
        if (singleLine)
            break;
    }
    const TrcState first = c.states.front();
    c.cur = first.attrs, c.posH = first.posH, c.posV = first.posV;
    c.setClip(first.clip);
    c.states.pop_front();
    out.height = vCursor - v0;
    return out;
}

int RoundSurface(int size) // 0x0057A274: a power of two covering the size (0 stays 0, a negative size is 1)
{
    if (size < 0)
        return 1;
    int r = 1;
    if ((size & (size - 1)) == 0)
    {
        for (int rest = size; rest; rest >>= 1)
            r <<= 1;
        return r >> 1;
    }
    for (int rest = size; rest; rest >>= 1)
        r <<= 1;
    return r;
}
} // namespace

struct RichEngine::Impl
{
    Trc trc;
    HDC dc = nullptr;
    HBITMAP bmp = nullptr;
    HGDIOBJ prev = nullptr;
    int w = 0, h = 0;
    Impl(const RichFonts& f, const RichStyles& s) : trc(f, s) {}
    ~Impl() { Release(); }
    void Release()
    {
        if (dc)
        {
            if (prev)
                SelectObject(dc, prev);
            if (bmp)
                DeleteObject(bmp);
            DeleteDC(dc);
        }
        dc = nullptr, bmp = nullptr, prev = nullptr, w = h = 0;
        trc.dc = nullptr;
    }
    // EnsureSurface (0x579E90): the DC and its bitmap compatible with the screen, the box's size rounded up to powers of two
    bool Ensure(int pw, int ph)
    {
        const int sw = RoundSurface(pw), sh = RoundSurface(ph);
        if (sw <= 0 || sh <= 0)
            return false;
        if (dc && sw == w && sh == h)
            return true;
        Release();
        HDC screen = GetDC(nullptr);
        dc = CreateCompatibleDC(screen);
        if (dc)
        {
            bmp = CreateCompatibleBitmap(screen, sw, sh);
            if (bmp)
                prev = SelectObject(dc, bmp);
        }
        ReleaseDC(nullptr, screen);
        w = sw, h = sh;
        trc.dc = dc;
        return dc && bmp;
    }
};

RichEngine::RichEngine(const RichFonts& fonts, const RichStyles& styles) : impl_(std::make_unique<Impl>(fonts, styles)) {}
RichEngine::~RichEngine() = default;

RichLayout RichEngine::Layout(const RichList& content, const RichBox& box)
{
    // RebuildLayoutIfDirty (0x57A680) then RichTextWin's Relayout (0x57B320)
    Impl& m = *impl_;
    if (!m.Ensure(box.pw, box.ph))
        return RichLayout();
    m.trc.def = box.defAttrs;
    m.trc.originH = box.originH, m.trc.originV = box.originV;
    SelectClipRgn(m.dc, nullptr); // (the draw clears the clip before it lays out: 0x57AB4E)
    m.trc.resetToDefault();
    m.trc.posV = 0, m.trc.posH = 0;
    return LayoutRich(m.trc, content, box.pw - 4, 2, 0, false, box.wrap);
}

RichSurface RichEngine::Draw(const RichLayout& layout, const RichBox& box)
{
    Impl& m = *impl_;
    RichSurface s;
    if (!m.Ensure(box.pw, box.ph))
        return s.error = "no surface (an empty box)", s;
    s.w = m.w, s.h = m.h;
    s.pitch = s.w * 2;
    if (s.pitch & 3)
        s.pitch = s.pitch - (s.pitch & 3) + 4;
    SelectClipRgn(m.dc, nullptr);
    RECT fill = {0, 0, s.w, s.h};
    HBRUSH black = CreateSolidBrush(0);
    FillRect(m.dc, &fill, black);
    DeleteObject(black);
    // the vertical alignment (0x57AC00): 1 top, 2 centre, 3 bottom of the laid-out height; 0 keeps the scroll's origin
    Trc& c = m.trc;
    c.def = box.defAttrs;
    c.originH = box.originH, c.originV = box.originV;
    if (box.align >= 1 && box.align <= 3)
    {
        c.originV = box.align == 1 ? 0 : box.align == 2 ? (box.ph - layout.height) / 2 : box.ph - layout.height;
        c.originH = -box.scrollX;
    }
    s.originH = c.originH, s.originV = c.originV;
    c.resetToDefault();
    c.posV = 0, c.posH = 0;
    for (const RichNode& n : layout.nodes)
        RichExecute(c, n, true);
    s.bits.assign(static_cast<size_t>(s.pitch) * s.h, 0);
    struct
    {
        BITMAPINFOHEADER h;
        RGBQUAD c[1];
    } info = {};
    info.h.biSize = 0x28, info.h.biWidth = s.w, info.h.biHeight = -s.h, info.h.biPlanes = 1, info.h.biBitCount = 16;
    info.h.biSizeImage = static_cast<DWORD>(s.bits.size());
    SelectObject(m.dc, m.prev);
    const int lines = GetDIBits(m.dc, m.bmp, 0, static_cast<UINT>(s.h), s.bits.data(), reinterpret_cast<BITMAPINFO*>(&info), 0);
    SelectObject(m.dc, m.bmp);
    if (!lines)
        return s.error = "GetDIBits read nothing", s;
    for (int y = 0; y < s.h; ++y)
    {
        u16* row = reinterpret_cast<u16*>(&s.bits[static_cast<size_t>(y) * s.pitch]);
        for (int x = 0; x < s.w; ++x)
            if (row[x])
                row[x] = static_cast<u16>(row[x] | 0x8000);
    }
    return s;
}

// ---------------------------------------------------------------- the BigImage (ximage.dll 0x06F81180, 0x06F82060)
namespace
{
long RoundUpPot(unsigned long x)
{
    long r = 1;
    while (static_cast<unsigned long>(r) < x)
        r <<= 1;
    return r;
}
} // namespace

std::vector<RichTile> RichTiles(const RichSurface& s, int maxW, int maxH)
{
    std::vector<RichTile> out;
    if (s.w <= 0 || s.h <= 0 || maxW <= 0 || maxH <= 0)
        return out;
    const int fullX = s.w / maxW, fullY = s.h / maxH, remX = s.w % maxW, remY = s.h % maxH;
    auto tile = [&](int col, int row, int w, int h, int texW, int texH) {
        RichTile t;
        t.x = col * maxW, t.y = row * maxH, t.w = w, t.h = h;
        auto tex = std::make_shared<Texture>();
        tex->w = static_cast<u32>(texW), tex->h = static_cast<u32>(texH), tex->format = 25;
        tex->levels.assign(1, std::vector<u8>(static_cast<size_t>(texW) * texH * 2, 0));
        for (int y = 0; y < h; ++y)
            memcpy(&tex->levels[0][static_cast<size_t>(y) * texW * 2], &s.bits[static_cast<size_t>(t.y + y) * s.pitch + static_cast<size_t>(t.x) * 2],
                   static_cast<size_t>(w) * 2);
        t.tex = tex;
        out.push_back(t);
    };
    int row = 0;
    for (; row < fullY; ++row)
    {
        for (int col = 0; col < fullX; ++col)
            tile(col, row, maxW, maxH, maxW, maxH);
        if (remX)
            tile(fullX, row, remX, maxH, static_cast<int>(RoundUpPot(static_cast<unsigned long>(remX))), maxH);
    }
    if (remY)
    {
        const int potY = static_cast<int>(RoundUpPot(static_cast<unsigned long>(remY)));
        for (int col = 0; col < fullX; ++col)
            tile(col, row, maxW, remY, maxW, potY);
        if (remX)
            tile(fullX, row, remX, remY, static_cast<int>(RoundUpPot(static_cast<unsigned long>(remX))), potY);
    }
    return out;
}

void PaintRich(const std::vector<RichTile>& tiles, const RichSurface& s, const RichBox& box, int maxW, int maxH, const TextScreen& screen,
               const std::map<int, u32>& installRs, u32 stage0Mip, const std::string& tag, std::vector<DrawCmd>& out)
{
    if (tiles.empty())
        return;
    const int tilesX = s.w / maxW + (s.w % maxW ? 1 : 0), tilesY = s.h / maxH + (s.h % maxH ? 1 : 0);
    // Draw(src {0, 0, R - L + 1, B - T + 1}, dest {L, T, R + 1, B + 1}) (0x57AED0); RebuildUv (0x06F81C40) per tile
    const long src[4] = {0, 0, box.rect[2] - box.rect[0] + 1, box.rect[3] - box.rect[1] + 1};
    const long dst[4] = {box.rect[0], box.rect[1], box.rect[2] + 1, box.rect[3] + 1};
    const long srcW = src[2] - src[0], srcH = src[3] - src[1];
    if (!srcW || !srcH)
        return;
    std::vector<float> uv(static_cast<size_t>(tilesX) * tilesY * 8, 0.0f);
    for (int col = 0; col < tilesX; ++col)
    {
        unsigned long spanW = static_cast<unsigned long>(maxW);
        const unsigned long lt = static_cast<unsigned long>(src[0]) / spanW, lr = static_cast<unsigned long>(src[0]) % spanW;
        const unsigned long rt = static_cast<unsigned long>(src[2]) / spanW, rr = static_cast<unsigned long>(src[2]) % spanW;
        if (lt > static_cast<unsigned long>(col) || rt < static_cast<unsigned long>(col))
            continue; // (all zero)
        if (col >= tilesX - 1 && s.w % maxW)
            spanW = static_cast<unsigned long>(s.w % maxW);
        const double u0 = lt == static_cast<unsigned long>(col) ? static_cast<double>(lr) / static_cast<long>(spanW) : 0.0;
        const double u1 = rt == static_cast<unsigned long>(col) ? static_cast<double>(rr) / static_cast<long>(spanW) : 1.0;
        for (int row = 0; row < tilesY; ++row)
        {
            float* q = &uv[(static_cast<size_t>(tilesX) * row + col) * 8];
            unsigned long spanH = static_cast<unsigned long>(maxH);
            const unsigned long tt = static_cast<unsigned long>(src[1]) / spanH, tr = static_cast<unsigned long>(src[1]) % spanH;
            const unsigned long bt = static_cast<unsigned long>(src[3]) / spanH, br = static_cast<unsigned long>(src[3]) % spanH;
            if (tt > static_cast<unsigned long>(row) || bt < static_cast<unsigned long>(row))
            {
                q[0] = q[4] = static_cast<float>(u0), q[2] = q[6] = static_cast<float>(u1);
                q[1] = q[3] = q[5] = q[7] = 0;
                continue;
            }
            if (row >= tilesY - 1 && s.h % maxH)
                spanH = static_cast<unsigned long>(s.h % maxH);
            const double v0 = tt == static_cast<unsigned long>(row) ? static_cast<double>(tr) / static_cast<long>(spanH) : 0.0;
            const double v1 = bt == static_cast<unsigned long>(row) ? static_cast<double>(br) / static_cast<long>(spanH) : 1.0;
            q[0] = static_cast<float>(u0), q[1] = static_cast<float>(v0), q[2] = static_cast<float>(u1), q[3] = static_cast<float>(v0);
            q[4] = static_cast<float>(u0), q[5] = static_cast<float>(v1), q[6] = static_cast<float>(u1), q[7] = static_cast<float>(v1);
        }
    }
    const float scaleX = static_cast<float>(static_cast<double>(dst[2] - dst[0]) / static_cast<double>(srcW));
    const float scaleY = static_cast<float>(static_cast<double>(dst[3] - dst[1]) / static_cast<double>(srcH));
    // SetColor(white) packs 0xFFFFFFFF and SetAlpha's byte is OR-ed under it (0x06F82690): the tiles' colour is white, opaque
    const u32 colour = 0xFFFFFFFFu;
    float destX = static_cast<float>(dst[0]);
    const float hiX = static_cast<float>(screen.w - 1), hiY = static_cast<float>(screen.h - 1);
    for (int col = 0; col < tilesX; ++col)
    {
        float destY = static_cast<float>(dst[1]);
        const float* cu = &uv[static_cast<size_t>(col) * 8];
        const float uSpan = cu[2] - cu[0];
        unsigned long pixW = static_cast<unsigned long>(maxW);
        if (col == tilesX - 1 && s.w % maxW)
            pixW = static_cast<unsigned long>(s.w % maxW);
        const float colW = static_cast<float>(static_cast<double>(pixW) * static_cast<double>(scaleX) * static_cast<double>(uSpan));
        for (int row = 0; row < tilesY; ++row)
        {
            const size_t index = static_cast<size_t>(tilesX) * row + col;
            const float* q = &uv[index * 8];
            const double vSpan = static_cast<double>(q[5]) - static_cast<double>(q[1]);
            unsigned long pixH = static_cast<unsigned long>(maxH);
            if (row == tilesY - 1 && s.h % maxH)
                pixH = static_cast<unsigned long>(s.h % maxH);
            const float rowH = static_cast<float>(static_cast<double>(pixH) * static_cast<double>(scaleY) * vSpan);
            if (uSpan != 0.0f)
            {
                // DrawTile (0x404720): {x0, y0 = the bottom, x1, y1 = the top}, the texture's {u0, v0 = its bottom, u1, v1 = its top}
                float x0 = static_cast<float>(static_cast<double>(destX) - 0.5);
                float y0 = static_cast<float>(static_cast<double>(rowH) + static_cast<double>(destY) - 0.5);
                float x1 = static_cast<float>(static_cast<double>(colW) + static_cast<double>(destX) - 0.5);
                float y1 = static_cast<float>(static_cast<double>(destY) - 0.5);
                float u0 = q[0], v0 = q[7], u1 = q[6], v1 = q[1];
                const float spanX = static_cast<float>(static_cast<double>(x1) - static_cast<double>(x0));
                if (index < tiles.size() && Clip1D(x0, x1, u0, u1, 0.0f, hiX, spanX))
                {
                    const float spanY = static_cast<float>(static_cast<double>(y1) - static_cast<double>(y0));
                    if (Clip1D(y0, y1, v0, v1, 0.0f, hiY, spanY))
                    {
                        DrawCmd d = TextCmd(tiles[index].tex, 2, screen, installRs, stage0Mip, tag);
                        d.rs[161] = 0; // MULTISAMPLEANTIALIAS: the tile's draw turns it off (seen in the capture's draw states)
                        AddQuad(d, x0, y0, x1, y1, colour, u0, v0, u1, v1);
                        out.push_back(std::move(d));
                    }
                }
                destY = static_cast<float>(static_cast<double>(rowH) + static_cast<double>(destY));
            }
        }
        destX = static_cast<float>(static_cast<double>(colW) + static_cast<double>(destX));
    }
}
} // namespace classic
