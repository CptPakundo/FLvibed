// The native bench's rich text (audit 339_, unit C2b): the game's RichTextWin made natively - its display list laid out, drawn
// into a GDI surface with the rich fonts, read back as A1R5G5B5 tiles and painted as screen quads through the drawer's commands
// (cmd.h). Read in HD Edition 0.7.1's Freelancer.exe and Common.dll through the disassembler (tools\research\ghidra\gq.js); Freelancer-
// Decomp (rich_text_win.cpp, common_renderdisplaylist.cpp, common_rdlnodes.cpp, common_textrender.cpp, ximage.cpp) was the
// reading aid, no code is taken from it. The facts: docs\game\hud.md "The rich text".
//   - A display list (RenderDisplayList) is a list of nodes: TRA (attributes under a mask), TEXT, PARA, JUSTIFY, ATTRIB (push /
//     pop of the default attributes), POS, CLIP, STYLE (a style's own list, rich_fonts.ini [Style], by the CRC16 of its name),
//     REF (another list), IMAGE.
//   - Attributes are one dword: bit 0 bold, 1 italic, 2 underline, 3-7 the rich font slot, 8-31 the colour as a COLORREF.
//   - The rich fonts (Common.dll DeviceTRC::mFont): 32 slots x 8 bold / italic / underline variants, LOGFONTA (charset 1,
//     OUT_TT_PRECIS, ANTIALIASED_QUALITY, weight 700 / 400) at lfHeight = trunc(size x float(H / 768)) (InitializeRichText
//     0x06326340, ReinitializeRichTextFonts 0x06326410); rich_fonts.ini [TrueType] sets a slot's face and size (0x57E310).
//   - The layout (LayoutRichText 0x06326600, called by RichTextWin 0x57B320 with the box's pixel width - 4, origin 2, 0): runs
//     of text measured with GetTextExtentPoint32W fill a line; a run that does not fit is cut at the last white space of the
//     characters GetTextExtentExPointW fits, or moves to the next line, or is cut hard; a PARA ends the line; each line is
//     justified (0 left, 1 centre, 2 right) and its runs are given POS nodes on a common baseline.
//   - The draw (0x57AB10): the surface (both sides rounded up to powers of two, 0x579E90) filled black, the laid-out list
//     executed: each run ExtTextOutW twice, a shadow in 0x0A0A0A at trunc(2 x H / 768) px right and down, then the text in its
//     colour (0x06328240); GetDIBits as 16-bit 5-5-5 with the top bit set on every pixel not 0; uploaded into ximage.dll's
//     BigImage tiles and drawn one screen quad per tile (0x404720) at the control's screen rectangle.
#pragma once
#include "cmd.h"
#include "text.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace classic
{
enum class RichKind
{
    Tra,
    Text,
    TextPtr,
    Para,
    Justify,
    Attrib,
    Pos,
    Clip,
    Style,
    Ref,
    Image,
    Null,
    Unknown
};

struct RichNode
{
    RichKind kind = RichKind::Null;
    u32 attrs = 0, mask = 0, def = 0;   // TRA
    std::wstring text;                  // TEXT, TEXTPTR
    int mode = 0;                       // JUSTIFY mode, ATTRIB op
    bool relH = false, relV = false;    // POS
    float h = 0, v = 0;                 // POS
    int rect[4] = {};                   // CLIP
    u16 style = 0;                      // STYLE
    std::vector<RichNode> sub;          // REF: the list it refers to
};
using RichList = std::vector<RichNode>;
const char* RichKindName(RichKind k);
// One node as the capture's richnode line writes it (without the list name and depth): the judge's common text
std::string RichNodeText(const RichNode& n);

// The CRC16 a style's name is keyed by (0x57E310's loop: CCITT from 0xFFFF over the name's bytes)
u16 RichStyleId(const std::string& name);

// The rich fonts of one screen (DeviceTRC::mFont as InitializeRichText(H) and ReinitializeRichTextFonts make it)
struct RichFontSlot
{
    std::string face;
    int size = 0;
};
class RichFonts
{
public:
    // slots: rich_fonts.ini [TrueType] over the built-in defaults (Common.dll's static table 0x06325F20: slot i gets
    // ("Vibrocentric" 16, "Vibrocentric" 18, "Arial Unicode MS" 22, "Arial Unicode MS" 26)[(i + 2) % 4])
    RichFonts(const std::vector<RichFontSlot>& slots, int screenH);
    ~RichFonts();
    RichFonts(const RichFonts&) = delete;
    RichFonts& operator=(const RichFonts&) = delete;
    void* hfont(int index) const { return fonts_[index & 0xFF].font; }
    const LOGFONTA& logfont(int index) const { return fonts_[index & 0xFF].lf; }
    const TEXTMETRICA& metrics(int index) const { return fonts_[index & 0xFF].tm; }
    int unscaled(int index) const { return fonts_[index & 0xFF].size; }
    int shadow() const { return shadow_; }
    float scale() const { return scale_; }

private:
    struct Entry
    {
        LOGFONTA lf = {};
        int size = 0;
        void* font = nullptr;
        TEXTMETRICA tm = {};
    };
    Entry fonts_[256];
    int shadow_ = 2;
    float scale_ = 1;
};

// The exe's own styles (ChatRegisterTextStyles 0x468C20, read from the install's Freelancer.exe: the registrar's set_style calls
// walked, each attribute object's bytes as the static constructors and the registrar leave them; the interface colours 0x679BB4 /
// 0x679BA4 copied in): 28 one-TRA styles {attributes, mask FFFFFFFF, default mask 0} and 0x4433 {TRA, JUSTIFY 1}. False with
// `how` when the exe's code is not the one read (another build: fail closed).
bool ExeRichStyles(const std::string& root, std::map<u16, RichList>& out, std::string& how);
// The styles as the game holds them: the exe's, then the install's rich_fonts.ini (freelancer.ini [Data] rich_fonts) over them
// (the startup's order, 0x5B1CA0 then 0x5B1CAA), and the font slots. A file style is a list: its JUSTIFY (when the section says
// justify) then one TRA {attributes, mask, default mask 0} of what it sets (0x57E310). False with `error`.
struct RichStyles
{
    std::vector<RichFontSlot> slots;
    std::map<u16, RichList> styles;
    std::map<u16, std::string> names;
    std::string how, error;
};
bool OpenRichStyles(const std::string& root, RichStyles& out);

// The install's infocards: resource type 23 of resources.dll and the freelancer.ini [Resources] DLLs, by ids ((dll index << 16) |
// id), a leading BOM dropped (0x57DA40)
std::map<u32, std::wstring> InstallCards(const std::string& root, std::string& how);
// An infocard's XML into its display list as Common.dll's XMLReader::read_buffer (0x0632AC20, MSXML's SAX reader) and the RDLX
// handler (0x0632B020) make it: the tags TRA, TEXT, PARA, POS, STYLE, JUST, PUSH, POP (others ignored), TEXT's characters appended
// to the TEXT node the tag made. False when the text is not XML (the game then splits it as plain text, 0x57DB50).
bool ParseRichXml(const std::wstring& xml, RichList& out);

// One rich text control as the game holds it at its draw (the capture's richtext line; the window sets these)
struct RichBox
{
    int rect[4] = {};      // the screen rectangle (+0x348: left, top, right, bottom)
    int pw = 0, ph = 0;    // the pixel size (+0x358 / +0x35C)
    int scrollX = 0, scrollY = 0;
    int align = 0;         // +0x408: 0 none, 1 top, 2 centre, 3 bottom (with the scroll)
    bool wrap = true;      // +0x494: LayoutRichText's last argument
    u32 defAttrs = 0xFFFFFF00u; // the DeviceTRC's default attributes (+0x384 + 0x24)
    int originH = 0, originV = 0; // the DeviceTRC's origin before the draw (kept when align is 0)
    float alpha = 1;
};

// The laid-out list (LayoutRichText as 0x57B320 calls it) and its height
struct RichLayout
{
    RichList nodes;
    int height = 0;
};

// The surface: its size (powers of two), the 16-bit pixels as uploaded (A1R5G5B5 rows of `pitch` bytes)
struct RichSurface
{
    int w = 0, h = 0, pitch = 0;
    std::vector<u8> bits;
    int originH = 0, originV = 0; // the origin the draw used
    std::string error;
};

class RichEngine
{
public:
    RichEngine(const RichFonts& fonts, const RichStyles& styles);
    ~RichEngine();
    RichEngine(const RichEngine&) = delete;
    RichEngine& operator=(const RichEngine&) = delete;
    RichLayout Layout(const RichList& content, const RichBox& box);
    RichSurface Draw(const RichLayout& layout, const RichBox& box);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// The BigImage's tiles of a surface (ximage.dll 0x06F81180: tiles of the device's largest texture, the last column and row rounded
// up to powers of two) and their screen quads (Draw 0x06F82060 with the control's rectangle, DrawTile 0x404720)
struct RichTile
{
    int x = 0, y = 0, w = 0, h = 0; // the tile's part of the surface
    std::shared_ptr<Texture> tex;   // D3DFMT_A1R5G5B5, the tile's texture size
};
std::vector<RichTile> RichTiles(const RichSurface& s, int maxW, int maxH);
void PaintRich(const std::vector<RichTile>& tiles, const RichSurface& s, const RichBox& box, int maxW, int maxH, const TextScreen& screen,
               const std::map<int, u32>& installRs, u32 stage0Mip, const std::string& tag, std::vector<DrawCmd>& out);
} // namespace classic
