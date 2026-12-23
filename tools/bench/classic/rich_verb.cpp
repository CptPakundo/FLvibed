// flbench classic rich (audit 339_, unit C2b): the game's rich text made natively and judged against a reference capture's own
// (tools\bench\classic\rich_ref.ps1; the capture's richtext / richnode / richfont lines, tools\test\mptest\flmptest_richref.h).
//   flbench classic rich --install <game> --cap <capture>\<W>x<H> [--frame n] [--out <bmp>] [--chain <folder>|system]
// For each rich text control the frame drew: the rich fonts against the game's table, the styles its list names against the
// install's rich_fonts.ini, the layout of its source list against the game's laid-out list (node for node), the surface's tiles
// against the textures the game drew (byte for byte), the tiles' screen quads at level 2; then the frame redrawn with the game's
// tile draws replaced by the native ones (the composite `rich_check.ps1` compares with the replay and with the game's frame).
// Included after text_verb.cpp in classic_all.cpp (it uses that file's TArg, Utf8 and TextL2).
#include "rich.h"
#include "../safefmt.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace classic
{
namespace
{
// key=value of one capture line
std::string RField(const std::string& line, const std::string& key)
{
    const std::string k = " " + key + "=";
    const size_t at = line.find(k);
    if (at == std::string::npos)
        return "";
    const size_t b = at + k.size();
    return line.substr(b, line.find(' ', b) - b);
}
std::wstring HexWide(const std::string& h)
{
    std::wstring w;
    for (size_t i = 0; i + 4 <= h.size(); i += 4)
        w += static_cast<wchar_t>(strtoul(h.substr(i, 4).c_str(), nullptr, 16));
    return w;
}
RichNode ParseNode(const std::string& line, const std::string& type)
{
    RichNode n;
    if (type == "TRA")
        n.kind = RichKind::Tra, n.attrs = strtoul(RField(line, "attrs").c_str(), nullptr, 16), n.mask = strtoul(RField(line, "mask").c_str(), nullptr, 16),
        n.def = strtoul(RField(line, "def").c_str(), nullptr, 16);
    else if (type == "TEXT" || type == "TEXTPTR")
        n.kind = type == "TEXT" ? RichKind::Text : RichKind::TextPtr, n.text = HexWide(RField(line, "text"));
    else if (type == "PARA")
        n.kind = RichKind::Para;
    else if (type == "JUSTIFY")
        n.kind = RichKind::Justify, n.mode = atoi(RField(line, "mode").c_str());
    else if (type == "ATTRIB")
        n.kind = RichKind::Attrib, n.mode = atoi(RField(line, "op").c_str());
    else if (type == "POS")
        n.kind = RichKind::Pos, n.relH = RField(line, "relh") == "1", n.relV = RField(line, "relv") == "1",
        n.h = static_cast<float>(atof(RField(line, "h").c_str())), n.v = static_cast<float>(atof(RField(line, "v").c_str()));
    else if (type == "CLIP")
    {
        n.kind = RichKind::Clip;
        sscanf_s(RField(line, "rect").c_str(), "%d,%d,%d,%d", &n.rect[0], &n.rect[1], &n.rect[2], &n.rect[3]);
    }
    else if (type == "STYLE")
        n.kind = RichKind::Style, n.style = static_cast<u16>(strtoul(RField(line, "id").c_str(), nullptr, 16));
    else if (type == "REF")
        n.kind = RichKind::Ref;
    else if (type == "IMAGE")
        n.kind = RichKind::Image;
    else if (type == "NULL")
        n.kind = RichKind::Null;
    else
        n.kind = RichKind::Unknown;
    return n;
}

struct RichLog
{
    std::string begin, end;
    std::vector<size_t> draws;       // the draws made inside its draw call (the tiles)
    RichList content, layout;
    std::map<u16, RichList> styles;  // as the game holds them (nested under the STYLE nodes)
    bool fault = false;
    bool source = false;             // its source list logged (its class lays out as RichTextWin: vt[0xB4] 0x57B320)
};
struct FontLog
{
    int lfh = 0, weight = 0, italic = 0, underline = 0, tmh = 0, asc = 0, desc = 0;
    std::string face;
};

bool ReadRichLog(const std::string& path, std::vector<RichLog>& out, std::map<int, FontLog>& fonts, int& shadow)
{
    std::ifstream f(path);
    if (!f)
        return false;
    std::string line;
    size_t draw = 0;
    RichLog* cur = nullptr;
    bool inside = false;
    // the nesting: per depth the list a node goes to (content / layout at depth 0; a style's or a reference's under it)
    std::vector<RichList*> at(8, nullptr);
    while (std::getline(f, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!line.compare(0, 5, "draw "))
        {
            if (inside && cur)
                cur->draws.push_back(draw);
            ++draw;
        }
        else if (!line.compare(0, 15, "richtext begin "))
            out.emplace_back(), cur = &out.back(), cur->begin = line, inside = true;
        else if (!line.compare(0, 13, "richtext end ") && cur)
            cur->end = line, inside = false;
        else if (!line.compare(0, 16, "richtext source ") && cur)
            cur->source = line.size() > 2 && line.substr(line.size() - 2) == " 1";
        else if (!line.compare(0, 9, "richnode ") && cur)
        {
            std::istringstream s(line.substr(9));
            std::string list, type;
            int depth = 0;
            s >> list >> depth >> type;
            if (type == "FAULT" || line.find(" FAULT") != std::string::npos)
            {
                cur->fault = true;
                continue;
            }
            if (depth < 0 || depth >= 7)
                continue;
            RichList* to = depth == 0 ? (list == "layout" ? &cur->layout : &cur->content) : at[static_cast<size_t>(depth)];
            if (!to)
                continue;
            to->push_back(ParseNode(line, type));
            RichNode& n = to->back();
            at[static_cast<size_t>(depth) + 1] = nullptr;
            if (n.kind == RichKind::Style)
            {
                // the game's style list is logged once per STYLE node; the native layout resolves styles from the install's file
                RichList& sl = cur->styles[n.style];
                sl.clear();
                at[static_cast<size_t>(depth) + 1] = &sl;
            }
            else if (n.kind == RichKind::Ref)
                at[static_cast<size_t>(depth) + 1] = &n.sub;
        }
        else if (!line.compare(0, 9, "richfont "))
        {
            if (!line.compare(0, 16, "richfont shadow="))
                shadow = atoi(line.c_str() + 16);
            else
            {
                FontLog fl;
                const int index = atoi(line.c_str() + 9);
                fl.lfh = atoi(RField(line, "lfh").c_str()), fl.weight = atoi(RField(line, "weight").c_str());
                fl.italic = atoi(RField(line, "italic").c_str()), fl.underline = atoi(RField(line, "underline").c_str());
                fl.tmh = atoi(RField(line, "tmh").c_str()), fl.asc = atoi(RField(line, "asc").c_str()), fl.desc = atoi(RField(line, "desc").c_str());
                fl.face = RField(line, "face");
                for (char& c : fl.face)
                    if (c == '_')
                        c = ' ';
                fonts[index] = fl;
            }
        }
    }
    return true;
}

RichBox BoxOf(const RichLog& r)
{
    RichBox b;
    sscanf_s(RField(r.end, "rect").c_str(), "%d,%d,%d,%d", &b.rect[0], &b.rect[1], &b.rect[2], &b.rect[3]);
    sscanf_s(RField(r.end, "px").c_str(), "%d,%d", &b.pw, &b.ph);
    sscanf_s(RField(r.end, "scroll").c_str(), "%d,%d", &b.scrollX, &b.scrollY);
    sscanf_s(RField(r.begin, "origin").c_str(), "%d,%d", &b.originH, &b.originV);
    b.align = atoi(RField(r.end, "align").c_str());
    b.wrap = RField(r.end, "lflag") != "0";
    b.defAttrs = strtoul(RField(r.end, "def").c_str(), nullptr, 16);
    b.alpha = static_cast<float>(atof(RField(r.end, "alpha").c_str()));
    return b;
}

std::string ListDiff(const RichList& a, const RichList& b, size_t& equal)
{
    equal = 0;
    for (size_t i = 0; i < a.size() || i < b.size(); ++i)
    {
        const std::string x = i < a.size() ? RichNodeText(a[i]) : "(none)", y = i < b.size() ? RichNodeText(b[i]) : "(none)";
        if (x != y)
        {
            auto cut = [](const std::string& s) { return s.size() > 150 ? s.substr(0, 150) + "..." : s; };
            return "node " + std::to_string(i) + ": native " + cut(x) + " | game " + cut(y);
        }
        ++equal;
    }
    return "";
}

// The install's infocards parsed natively, found in a source list: each run of the list that one card's XML gives node for node
// (a card's trailing PARA may be gone: the game's loader drops it, 0x57E1xx RdlRemoveLastParagraph). The rest is composed at run
// time (numbers, names, the market).
struct CardIndex
{
    std::map<u32, RichList> cards;
    std::map<std::string, std::vector<u32>> byFirstText;
    std::string how;
    bool loaded = false;
};
void LoadCards(const std::string& install, CardIndex& ix)
{
    if (ix.loaded)
        return;
    ix.loaded = true;
    std::string how;
    int xml = 0;
    for (const auto& c : InstallCards(install, how))
    {
        RichList l;
        if (!ParseRichXml(c.second, l) || l.empty())
            continue;
        ++xml;
        for (const RichNode& n : l)
            if (n.kind == RichKind::Text && !n.text.empty())
            {
                ix.byFirstText[RichNodeText(n)].push_back(c.first);
                break;
            }
        ix.cards[c.first] = std::move(l);
    }
    ix.how = how + ", " + std::to_string(xml) + " of them XML";
}
std::string CardCover(const RichList& content, const CardIndex& ix, int& covered)
{
    covered = 0;
    std::ostringstream o;
    std::vector<std::string> text(content.size());
    for (size_t i = 0; i < content.size(); ++i)
        text[i] = RichNodeText(content[i]);
    for (size_t i = 0; i < content.size();)
    {
        size_t bestStart = 0, bestLen = 0;
        u32 bestIds = 0;
        auto it = content[i].kind == RichKind::Text ? ix.byFirstText.find(text[i]) : ix.byFirstText.end();
        if (it != ix.byFirstText.end())
            for (u32 ids : it->second)
            {
                const RichList& card = ix.cards.at(ids);
                size_t first = 0;
                while (first < card.size() && !(card[first].kind == RichKind::Text && !card[first].text.empty()))
                    ++first;
                if (first > i)
                    continue;
                const size_t start = i - first;
                size_t k = 0;
                while (k < card.size() && start + k < content.size() && RichNodeText(card[k]) == text[start + k])
                    ++k;
                const bool whole = k == card.size() || (k + 1 == card.size() && card.back().kind == RichKind::Para);
                if (whole && k > bestLen)
                    bestStart = start, bestLen = k, bestIds = ids;
            }
        if (bestLen)
        {
            o << " " << bestIds << " (nodes " << bestStart << ".." << bestStart + bestLen - 1 << ")";
            covered += static_cast<int>(bestLen - (bestStart < i ? 0 : 0));
            i = bestStart + bestLen;
        }
        else
            ++i;
    }
    return o.str();
}

// The MGS device database rp8 reads (dacom.ini [RenderPipeline] MGSDB, HDE's FLConfigDatabase.txt): does the adapter's block
// (`Vendor = 0x<id>` lines, then `0x<device> = "name"` lines sharing the flags under them up to `break`; `unknown =` the vendor's
// other devices, `Vendor = unknown` every other vendor) hold LimitTextureSize? 1 yes, 0 no, -1 not decided (the flag under an
// `if` on the OS or the driver, which the bench does not evaluate: fail closed). `how` names the block.
int MgsdbLimitsTextures(const std::string& path, u32 vendor, u32 device, std::string& how)
{
    std::ifstream f(path);
    if (!f)
        return how = path + " missing", -1;
    struct Block
    {
        std::vector<std::string> names; // "0x1234" or "unknown"
        bool limit = false, conditional = false;
    };
    struct Vendor
    {
        std::vector<std::string> ids;
        std::vector<Block> blocks;
    };
    std::vector<Vendor> vendors;
    std::string line;
    bool inFlags = false;
    int depth = 0;
    while (std::getline(f, line))
    {
        line = TTrim(line.substr(0, line.find("//")));
        if (line.empty())
            continue;
        const std::string low = TLower(line);
        if (!low.compare(0, 6, "vendor"))
        {
            const size_t eq = low.find('=');
            std::istringstream s(eq == std::string::npos ? "" : low.substr(eq + 1));
            std::string id;
            s >> id;
            if (vendors.empty() || !vendors.back().blocks.empty())
                vendors.emplace_back();
            vendors.back().ids.push_back(id);
            inFlags = false, depth = 0;
            continue;
        }
        if (vendors.empty())
            continue;
        Vendor& v = vendors.back();
        const size_t eq = low.find('=');
        if (eq != std::string::npos && low[0] != 'i' && (low[0] == '0' || !low.compare(0, 7, "unknown")) && depth == 0 &&
            low.find('"') != std::string::npos)
        {
            if (inFlags || v.blocks.empty())
                v.blocks.emplace_back(), inFlags = false;
            v.blocks.back().names.push_back(TTrim(low.substr(0, eq)));
            continue;
        }
        if (v.blocks.empty())
            continue;
        inFlags = true;
        if (!low.compare(0, 3, "if "))
            ++depth;
        else if (low == "endif")
            depth = depth > 0 ? depth - 1 : 0;
        else if (low == "break")
            depth = 0;
        else if (low == "limittexturesize")
            (depth ? v.blocks.back().conditional : v.blocks.back().limit) = true;
    }
    char vid[16], did[16];
    sprintf_s(vid, "0x%04x", vendor), sprintf_s(did, "0x%04x", device);
    auto inVendor = [&](const Vendor& v, const std::string& id) { return std::find(v.ids.begin(), v.ids.end(), id) != v.ids.end(); };
    const Block* hit = nullptr;
    std::string where;
    const std::string vendorKeys[] = {vid, "unknown"}, deviceKeys[] = {did, "unknown"};
    for (const std::string& who : vendorKeys)
    {
        for (const Vendor& v : vendors)
            if (!hit && inVendor(v, who))
                for (const std::string& dev : deviceKeys)
                {
                    for (const Block& b : v.blocks)
                        if (std::find(b.names.begin(), b.names.end(), dev) != b.names.end())
                        {
                            hit = &b, where = std::string("vendor ") + who + ", device " + dev;
                            break;
                        }
                    if (hit)
                        break;
                }
        if (hit)
            break;
    }
    if (!hit)
        return how = std::string("no block for vendor ") + vid + " device " + did, 0;
    how = where;
    if (hit->limit)
        return 1;
    return hit->conditional ? (how += ": LimitTextureSize under an if (not evaluated)", -1) : 0;
}

// The device's largest texture as ximage.dll's BigImage asks rp8 (QueryDeviceAbility 6 / 7, read once at the image's
// creation; Ability[6] / [7] = rp8.dll +0x414 / +0x418). rp8 0x6D020AB makes them (read 22 Nov 2026): the adapter's caps
// MaxTextureWidth / Height, 256 when a cap is 0 (0x6D02326 .. 0x6D0239B); 256 at most when the MGS database flags the adapter
// LimitTextureSize (0x6D02D9D .. 0x6D02E75); then dacom.ini [RenderPipeline] TEXTURE_MAX_WIDTH / TEXTURE_MAX_HEIGHT when set
// (the ability overrides, 0x6D035D8 ..). The caps are the default adapter's as rp8 asks them, IDirect3D8::GetDeviceCaps:
// through the install's own chain when the verb has one (--chain: HDE's d3d8.dll is dxwrapper's d3d8to9, answering from the
// d3d9.dll beside it), else through Direct3D 9 (named so in `how`). False with `how` when the limit cannot be decided (fail
// closed).
bool Rp8TextureLimit(const std::string& install, const std::string& chainDir, int& w, int& h, std::string& how)
{
    w = h = 0;
    u32 cw = 0, ch = 0, vendor = 0, device = 0;
    std::string from;
    if (!chainDir.empty())
    {
        if (!ChainCaps(ChainOf(chainDir, install), cw, ch, vendor, device, from))
            return how = from, false;
    }
    else
    {
        if (!nofocus::EnterPrivateDesktop(how)) // before Direct3D 9 loads (nofocus.h, opt-in)
            return false;
        HMODULE lib = LoadLibraryA("d3d9.dll"); // (the drawer loads Direct3D 9 the same way: no import of it)
        using CreateFn = IDirect3D9*(WINAPI*)(UINT);
        const auto create = lib ? reinterpret_cast<CreateFn>(GetProcAddress(lib, "Direct3DCreate9")) : nullptr;
        D3DADAPTER_IDENTIFIER9 id = {};
        D3DCAPS9 caps = {};
        IDirect3D9* d3d = create ? create(D3D_SDK_VERSION) : nullptr;
        const bool ok = d3d && SUCCEEDED(d3d->GetDeviceCaps(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, &caps)) &&
                        SUCCEEDED(d3d->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &id));
        if (d3d)
            d3d->Release();
        if (!ok)
            return how = "no Direct3D 9 caps or adapter identifier", false;
        cw = caps.MaxTextureWidth, ch = caps.MaxTextureHeight, vendor = id.VendorId, device = id.DeviceId, from = "Direct3D 9 (no chain named)";
    }
    w = cw ? static_cast<int>(cw) : 256, h = ch ? static_cast<int>(ch) : 256;
    how = benchfmt::Fmt("caps %ux%u from %s", cw, ch, from.c_str());
    struct
    {
        u32 VendorId, DeviceId;
    } id = {vendor, device};
    bool ok = false;
    std::string mgsdb;
    long ow = -1, oh = -1;
    for (const IniLine& l : ReadIni(install + "\\EXE\\dacom.ini", ok))
        if (l.section == "renderpipeline")
        {
            if (l.key == "mgsdb")
                mgsdb = l.value;
            else if (l.key == "texture_max_width")
                ow = strtol(l.value.c_str(), nullptr, 0);
            else if (l.key == "texture_max_height")
                oh = strtol(l.value.c_str(), nullptr, 0);
        }
    if (!ok)
        return how = install + "\\EXE\\dacom.ini missing", false;
    if (!mgsdb.empty())
    {
        std::string where;
        const int limit = MgsdbLimitsTextures(install + "\\EXE\\" + mgsdb, id.VendorId, id.DeviceId, where);
        if (limit < 0)
            return how += "; " + mgsdb + ": " + where, false;
        how += "; " + mgsdb + " (" + where + "): " + (limit ? "LimitTextureSize, 256 at most" : "no LimitTextureSize");
        if (limit)
            w = (std::min)(w, 256), h = (std::min)(h, 256);
    }
    if (ow >= 0)
        w = static_cast<int>(ow), how += "; dacom.ini TEXTURE_MAX_WIDTH";
    if (oh >= 0)
        h = static_cast<int>(oh), how += "; dacom.ini TEXTURE_MAX_HEIGHT";
    return w > 0 && h > 0;
}
} // namespace

int RichMain(int argc, char** argv)
{
    const std::string install = TArg(argc, argv, "--install"), capDir = TArg(argc, argv, "--cap");
    if (install.empty() || capDir.empty())
        return fprintf(stderr, "flbench classic rich: --install <game folder> --cap <capture>\\<W>x<H> needed\n"), 1;
    FontSet fs; // (registers the install's [FontFiles] for this process, as flplusplus.dll does in the game)
    if (!OpenFonts(install, fs))
        return fprintf(stderr, "flbench classic rich: %s\n", fs.error.c_str()), 1;
    RichStyles rs;
    if (!OpenRichStyles(install, rs))
        return fprintf(stderr, "flbench classic rich: %s\n", rs.error.c_str()), 1;
    const int frame = atoi(TArg(argc, argv, "--frame", "0").c_str());
    Capture cap;
    if (!ReadCapture(capDir, frame, cap))
        return fprintf(stderr, "flbench classic rich: %s\n", cap.error.c_str()), 1;
    std::vector<RichLog> logs;
    std::map<int, FontLog> gameFonts;
    int gameShadow = -1;
    if (!ReadRichLog(capDir + "\\frame_" + std::to_string(frame) + ".draws.txt", logs, gameFonts, gameShadow))
        return fprintf(stderr, "flbench classic rich: no draw log\n"), 1;
    const TextScreen sc = TextScreenOf(install, cap.w, cap.h);
    InstallStates states;
    if (!ReadInstallStates(install, states))
        return fprintf(stderr, "flbench classic rich: %s\n", states.how.c_str()), 1;
    const Wrapper wr = WrapperOf(install, "");
    int maxW = 0, maxH = 0;
    std::string limitHow;
    if (!Rp8TextureLimit(install, TArg(argc, argv, "--chain"), maxW, maxH, limitHow))
        return fprintf(stderr, "flbench classic rich: the device's largest texture not decided: %s\n", limitHow.c_str()), 1;
    printf("fonts: %s; %s; screen %dx%d; the device's largest texture %dx%d (rp8's answer: %s)\n", fs.how.c_str(), rs.how.c_str(), cap.w, cap.h,
           maxW, maxH, limitHow.c_str());
    // the rich fonts against the game's table
    RichFonts fonts(rs.slots, cap.h);
    int fontsOk = 0, fontsSeen = 0;
    for (const auto& g : gameFonts)
    {
        ++fontsSeen;
        const LOGFONTA& lf = fonts.logfont(g.first);
        const TEXTMETRICA& tm = fonts.metrics(g.first);
        const bool eq = lf.lfHeight == g.second.lfh && lf.lfWeight == g.second.weight && lf.lfItalic == g.second.italic &&
                        lf.lfUnderline == g.second.underline && _stricmp(lf.lfFaceName, g.second.face.c_str()) == 0 && tm.tmHeight == g.second.tmh &&
                        tm.tmAscent == g.second.asc && tm.tmDescent == g.second.desc;
        if (eq)
            ++fontsOk;
        else if (fontsSeen - fontsOk <= 6)
            printf("rich font %d DIFFERS: native %s %d / %d tm %d %d %d, game %s %d / %d tm %d %d %d\n", g.first, lf.lfFaceName, lf.lfHeight, lf.lfWeight,
                   tm.tmHeight, tm.tmAscent, tm.tmDescent, g.second.face.c_str(), g.second.lfh, g.second.weight, g.second.tmh, g.second.asc,
                   g.second.desc);
    }
    printf("rich fonts: %d of %d equal (face, lfHeight, weight, italic, underline, tmHeight, ascent, descent); shadow native %d, game %d\n", fontsOk,
           fontsSeen, fonts.shadow(), gameShadow);
    RichEngine engine(fonts, rs);
    std::vector<DrawCmd> draws = cap.draws;
    std::ostringstream elements;
    elements << "element rich draws"; // (classic_compare.py's element line: the tile draws replaced by the native ones)
    CardIndex cards;
    std::map<std::wstring, u32> installStrings;
    std::string stringsHow;
    int cardNodes = 0, sourceNodes = 0;
    int boxes = 0, boxesOk = 0, stylesSeen = 0, stylesOk = 0, tilesN = 0, tilesOk = 0, l2 = 0, l2ok = 0;
    for (const RichLog& r : logs)
    {
        const RichBox box = BoxOf(r);
        // RichTextWin's layout: its source list +0x488 logged (older captures: VtText 0x5E476C only); other classes: the laid-out list only
        const bool source = r.source || RField(r.end, "vt") == "005E476C";
        const std::string headText = benchfmt::Fmt("rich text %s (vt %s) %dx%d at %d,%d, align %d, wrap %d, default %08X", RField(r.end, "this").c_str(),
                                                   RField(r.end, "vt").c_str(), box.pw, box.ph, box.rect[0], box.rect[1], box.align, box.wrap ? 1 : 0, box.defAttrs);
        const char* const head = headText.c_str();
        if (r.fault)
        {
            printf("%s: the capture faulted reading its lists (not judged)\n", head);
            continue;
        }
        ++boxes;
        // the styles its list names: the install's file against the game's own
        for (const auto& s : r.styles)
        {
            ++stylesSeen;
            size_t eq = 0;
            auto it = rs.styles.find(s.first);
            const std::string d = it == rs.styles.end() ? "not made natively (neither the exe's nor rich_fonts.ini's)" : ListDiff(it->second, s.second, eq);
            if (d.empty())
                ++stylesOk;
            printf("  style %04X %s: %s\n", s.first, rs.names.count(s.first) ? rs.names.at(s.first).c_str() : "?", d.empty() ? "EQUAL" : d.c_str());
        }
        RichLayout lay;
        std::string layHow;
        if (source)
        {
            // the native layout from the game's source list (its styles the exe's and the install's file's, made natively)
            lay = engine.Layout(r.content, box);
            // the install's own infocards in it, their XML parsed natively
            LoadCards(install, cards);
            int covered = 0;
            const std::string ids = CardCover(r.content, cards, covered);
            // the other runs: an install string as it stands (a name, a label), or composed at run time (numbers, prices)
            if (installStrings.empty())
                installStrings = InstallStrings(install, stringsHow);
            int strs = 0, runs = 0;
            for (const RichNode& n : r.content)
                if ((n.kind == RichKind::Text || n.kind == RichKind::TextPtr) && n.text.find_first_not_of(L' ') != std::wstring::npos)
                    ++runs, strs += installStrings.count(n.text) ? 1 : 0;
            printf("  source list %zu nodes: %d made natively from the install's infocards%s%s; %d of its %d text runs are install strings "
                   "as they stand\n", r.content.size(), covered, ids.empty() ? " (none: composed at run time)" : ":", ids.c_str(), strs, runs);
            cardNodes += covered, sourceNodes += static_cast<int>(r.content.size());
            size_t eq = 0;
            const std::string d = ListDiff(lay.nodes, r.layout, eq);
            const int gameH = atoi(RField(r.end, "layh").c_str());
            layHow = d.empty() ? "layout EQUAL (" + std::to_string(eq) + " nodes)" : "layout DIFFERS at " + d;
            layHow += ", height " + std::to_string(lay.height) + (lay.height == gameH ? " = game" : " (game " + std::to_string(gameH) + ")");
            if (!d.empty() || lay.height != gameH)
                lay.nodes = r.layout, lay.height = gameH, layHow += "; drawn from the game's laid-out list";
        }
        else
        {
            lay.nodes = r.layout, lay.height = atoi(RField(r.end, "layh").c_str());
            layHow = "no source list logged for this class: drawn from the game's laid-out list (" + std::to_string(lay.nodes.size()) + " nodes)";
        }
        const RichSurface s = engine.Draw(lay, box);
        const std::vector<RichTile> tiles = RichTiles(s, maxW, maxH);
        std::vector<DrawCmd> mine;
        PaintRich(tiles, s, box, maxW, maxH, sc, states.rs, states.stage0Mip, std::string("rich ") + RField(r.end, "this"), mine);
        bool ok = layHow.find("DIFFERS") == std::string::npos;
        std::ostringstream o;
        o << " surface " << s.w << "x" << s.h << ", " << tiles.size() << " tile(s), game " << r.draws.size() << " draw(s)";
        // the tiles are the control's first draws (the BigImage, 0x57AED0); what follows inside its draw is its children's
        // (Win3DDrawChildren 0x59E5C0: the scroll bar), kept as the game's calls
        if (r.draws.size() > tiles.size())
            o << ", " << r.draws.size() - tiles.size() << " more inside its draw (its children: kept as the game's)";
        for (size_t i = 0; i < tiles.size(); ++i)
        {
            if (i >= r.draws.size())
            {
                o << "; tile " << i << " not drawn by the game";
                ok = false;
                continue;
            }
            ++tilesN;
            const DrawCmd& g = cap.draws[r.draws[i]];
            const Texture* gt = g.st[0].tex.get();
            const RichTile& t = tiles[i];
            const std::string nh = UsedHash(*t.tex, t.w, t.h), gh = gt ? UsedHash(*gt, t.w, t.h) : "none";
            const bool same = gt && gt->w == t.tex->w && gt->h == t.tex->h && nh == gh;
            o << "; tile " << i << " " << t.tex->w << "x" << t.tex->h << (same ? " BYTE-EQUAL #" + nh : " DIFFERS (native #" + nh + ", game #" + gh + ")");
            if (same)
                ++tilesOk;
            else
            {
                ok = false;
                if (gt && gt->w == t.tex->w && gt->h == t.tex->h && !gt->levels.empty())
                {
                    int diff = 0, first = -1;
                    const u16* a = reinterpret_cast<const u16*>(t.tex->levels[0].data());
                    const u16* b = reinterpret_cast<const u16*>(gt->levels[0].data());
                    for (size_t k = 0; k < static_cast<size_t>(t.tex->w) * t.tex->h; ++k)
                        if (a[k] != b[k])
                            first = first < 0 ? static_cast<int>(k) : first, ++diff;
                    o << " " << diff << " texels differ, the first at " << (first % static_cast<int>(t.tex->w)) << "," << (first / static_cast<int>(t.tex->w));
                }
            }
            if (i < mine.size())
            {
                ++l2;
                const std::string d2 = TextL2(mine[i], g, wr);
                o << (d2.empty() ? " = draw " + std::to_string(r.draws[i]) + " L2 EQUAL" : " draw " + std::to_string(r.draws[i]) + " L2 DIFFERS:" + d2);
                if (d2.empty())
                    ++l2ok;
                else
                    ok = false;
                draws[r.draws[i]] = mine[i];
                elements << " " << r.draws[i];
            }
        }
        if (ok)
            ++boxesOk;
        printf("%s: %s;%s -> %s\n", head, layHow.c_str(), o.str().c_str(), ok ? "EQUAL" : "DIFFERS");
    }
    const std::string out = TArg(argc, argv, "--out", capDir + "\\rich_" + std::to_string(frame) + ".bmp");
    const std::string chainDir = TArg(argc, argv, "--chain");
    Target tg;
    tg.w = cap.w, tg.h = cap.h, tg.clear = cap.colour;
    Result res;
    if (!(chainDir.empty() ? Render(tg, draws, wr, res) : RenderChain(tg, draws, ChainOf(chainDir, install), res)))
        return fprintf(stderr, "flbench classic rich: %s\n", res.error.c_str()), 5;
    if (!WriteFrame(out, res.bgra.data(), res.w, res.h))
        return 5; // (WriteFrame named why on stderr: a verb never ends well with no picture)
    std::ofstream(out + ".elements.txt") << elements.str() << "\n";
    if (cards.loaded)
        printf("install cards: %s; %d of %d source nodes made from them natively\n", cards.how.c_str(), cardNodes, sourceNodes);
    printf("rich texts %d of %d equal; styles %d of %d equal; tiles %d of %d byte-equal; tile draws %d of %d level-2 equal; rich fonts %d of %d; -> %s\n",
           boxesOk, boxes, stylesOk, stylesSeen, tilesOk, tilesN, l2ok, l2, fontsOk, fontsSeen, out.c_str());
    return boxesOk == boxes && fontsOk == fontsSeen ? 0 : 4;
}
} // namespace classic
