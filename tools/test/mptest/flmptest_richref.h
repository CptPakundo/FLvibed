// flmptest_richref.h - TEST-ONLY, part of flmptest.dll (included by flmptest_classicref.h inside its namespace, after its Add,
// Chain and g_logging). The rich text's reference log (audit 339_, bench unit C2b): what the native bench needs to make a
// RichTextWin's picture itself and judge it against the game's.
// While a frame is logged, at each rich text control's draw (BaseRichTextWin::Draw 0x57AB10, thiscall ECX = the control; its
// first bytes 83 EC 60 56 8B F1, or FLvibed's jump) the draw log gets, in call order:
//   richtext begin  the control before its draw: its box in the window's units (+0x330), screen rectangle (+0x348), pixel
//                   size (+0x358), scroll (+0x360), laid-out height (+0x380), the GDI surface's size (+0x3E0) and pitch (+0x3E8),
//                   the two dirty bytes (+0x400 layout, +0x401 surface), the automatic bar (+0x407), the vertical alignment
//                   (+0x408), the alpha (+0x474), the layout's wrap flag (+0x494, RichTextWin only), the DeviceTRC's default
//                   and current attributes (+0x384 + 0x24 / 0x1C) and origin (+0x3B8 / +0x3BC)
//   (the draw's own calls: the BigImage's tiles, each a screen quad logged as a draw)
//   richtext end    the same fields after the draw, then every node of the source list (+0x488) and of the laid-out list
//                   (+0x374) as `richnode` lines, a style's or a reference's nodes nested under it
//   richfont        once a frame: every rich font Common.dll holds (DeviceTRC::mFont, exported; 32 styles x 8 variants): the
//                   LOGFONTA it was made from and its TEXTMETRICA, plus the drop shadow (mDropShadowX / Y, exported)
// Node types by their vtables, Common.dll's exports (`??_7TRANode@@6B@` ...); fields as Common.dll's code reads them (Freelancer-
// Decomp's common_text.h as the reading aid, checked in HD Edition 0.7.1's Common.dll through tools\research\ghidra\gq.js): TRA +4 attributes,
// +0xC mask, +0x10 default mask; TEXT a VC6 wide string (+8 pointer, +0xC length); TEXTPTR +4 pointer, +8 length; POSITION +4 / +5
// relative bytes, +8 V, +0xC H; JUSTIFY / ATTRIBSTACK +4; STYLE +4 the id (its list through the exported
// StyleCollection::get_style); RDLREF +4 the list; CLIP +4 a RECT. Every read is guarded (a fault ends that list with a line);
// nothing is written to the game.

using RichDrawFn = void(__fastcall*)(void*);
RichDrawFn g_richDraw = nullptr;

struct RichTypes
{
    uintptr_t tra = 0, text = 0, textPtr = 0, attr = 0, image = 0, pos = 0, para = 0, just = 0, clip = 0, style = 0, ref = 0, null = 0;
    void* (__cdecl* getStyle)(unsigned short) = nullptr;
    const BYTE* fonts = nullptr;     // DeviceTRC::mFont: 256 entries of 0x7C
    const int* shadow = nullptr;     // mDropShadowX, then Y 4 bytes on
    bool ok = false;
};
RichTypes g_rich;
int g_richFontFrame = -1;
bool RichIsText(const BYTE* w);

bool RichResolve()
{
    if (g_rich.ok)
        return true;
    HMODULE c = GetModuleHandleA("common.dll");
    if (!c)
        return false;
    auto p = [&](const char* n) { return reinterpret_cast<uintptr_t>(GetProcAddress(c, n)); };
    g_rich.tra = p("??_7TRANode@@6B@"), g_rich.text = p("??_7TextNode@@6B@"), g_rich.textPtr = p("??_7TextPtrNode@@6B@");
    g_rich.attr = p("??_7AttribStackNode@@6B@"), g_rich.image = p("??_7ImageNode@@6B@"), g_rich.pos = p("??_7PositionNode@@6B@");
    g_rich.para = p("??_7ParagraphNode@@6B@"), g_rich.just = p("??_7JustifyNode@@6B@"), g_rich.clip = p("??_7ClipNode@@6B@");
    g_rich.style = p("??_7StyleNode@@6B@"), g_rich.ref = p("??_7RDLRefNode@@6B@"), g_rich.null = p("??_7NullNode@@6B@");
    g_rich.getStyle = reinterpret_cast<void*(__cdecl*)(unsigned short)>(p("?get_style@StyleCollection@@SAAAVRenderDisplayList@@G@Z"));
    g_rich.fonts = reinterpret_cast<const BYTE*>(p("?mFont@DeviceTRC@@0PAVWinFont@1@A"));
    g_rich.shadow = reinterpret_cast<const int*>(p("?mDropShadowX@DeviceTRC@@0HA"));
    g_rich.ok = g_rich.tra && g_rich.text && g_rich.para && g_rich.pos && g_rich.style && g_rich.ref && g_rich.getStyle && g_rich.fonts;
    Log("richref: Common.dll's node vtables, get_style, mFont %s", g_rich.ok ? "found" : "NOT all found (no rich text log)");
    return g_rich.ok;
}

void AddWideN(const char* key, const wchar_t* s, int n)
{
    Add(" %s=", key);
    for (int i = 0; s && i < n && i < 4096; ++i)
        Add("%04x", static_cast<unsigned>(s[i]));
}

void RichList(const char* list, int depth, const BYTE* rdl);

// One node's line (SEH only: no C++ objects here); false when it faulted
bool RichNode(const char* list, int depth, const BYTE* node, const BYTE** sub, const char** subName)
{
    *sub = nullptr;
    __try
    {
        const uintptr_t vt = *reinterpret_cast<const uintptr_t*>(node);
        const RichTypes& t = g_rich;
        Add("richnode %s %d ", list, depth);
        if (vt == t.tra)
            Add("TRA attrs=%08X x8=%08X mask=%08X def=%08X", *reinterpret_cast<const u32*>(node + 4), *reinterpret_cast<const u32*>(node + 8),
                *reinterpret_cast<const u32*>(node + 0xC), *reinterpret_cast<const u32*>(node + 0x10));
        else if (vt == t.text)
        {
            Add("TEXT n=%d", *reinterpret_cast<const int*>(node + 0xC));
            AddWideN("text", *reinterpret_cast<const wchar_t* const*>(node + 8), *reinterpret_cast<const int*>(node + 0xC));
        }
        else if (vt == t.textPtr)
        {
            Add("TEXTPTR n=%d", *reinterpret_cast<const int*>(node + 8));
            AddWideN("text", *reinterpret_cast<const wchar_t* const*>(node + 4), *reinterpret_cast<const int*>(node + 8));
        }
        else if (vt == t.para)
            Add("PARA");
        else if (vt == t.just)
            Add("JUSTIFY mode=%d", *reinterpret_cast<const int*>(node + 4));
        else if (vt == t.attr)
            Add("ATTRIB op=%d", *reinterpret_cast<const int*>(node + 4));
        else if (vt == t.pos)
            Add("POS relh=%u relv=%u h=%.9g v=%.9g", node[4], node[5], *reinterpret_cast<const float*>(node + 0xC),
                *reinterpret_cast<const float*>(node + 8));
        else if (vt == t.clip)
            Add("CLIP rect=%d,%d,%d,%d", *reinterpret_cast<const int*>(node + 4), *reinterpret_cast<const int*>(node + 8),
                *reinterpret_cast<const int*>(node + 0xC), *reinterpret_cast<const int*>(node + 0x10));
        else if (vt == t.style)
        {
            const unsigned short id = *reinterpret_cast<const unsigned short*>(node + 4);
            Add("STYLE id=%04X", id);
            *sub = static_cast<const BYTE*>(t.getStyle(id)), *subName = "style";
        }
        else if (vt == t.ref)
        {
            Add("REF");
            *sub = *reinterpret_cast<const BYTE* const*>(node + 4), *subName = "ref";
        }
        else if (vt == t.image)
        {
            const BYTE* img = *reinterpret_cast<const BYTE* const*>(node + 4);
            Add("IMAGE img=%p", img);
            if (img)
                Add(" w=%.9g h=%.9g", *reinterpret_cast<const float*>(img + 4), *reinterpret_cast<const float*>(img + 8));
        }
        else if (vt == t.null)
            Add("NULL");
        else
            Add("UNKNOWN vt=%08X", static_cast<unsigned>(vt));
        Add("\n");
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        Add(" FAULT\n");
        return false;
    }
}

// The list's cells {next, prev, node} from its sentinel (+4) to the sentinel again; at most 4096 nodes
bool RichCells(const BYTE* rdl, const BYTE** cells, int cap, int* n)
{
    *n = 0;
    __try
    {
        const BYTE* sentinel = *reinterpret_cast<const BYTE* const*>(rdl + 4);
        for (const BYTE* c = *reinterpret_cast<const BYTE* const*>(sentinel); c && c != sentinel && *n < cap;
             c = *reinterpret_cast<const BYTE* const*>(c))
            cells[(*n)++] = *reinterpret_cast<const BYTE* const*>(c + 8);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

void RichList(const char* list, int depth, const BYTE* rdl)
{
    if (!rdl || depth > 6)
        return;
    std::vector<const BYTE*> cells(4096);
    int n = 0;
    if (!RichCells(rdl, cells.data(), static_cast<int>(cells.size()), &n))
        return Add("richnode %s %d FAULT reading the list\n", list, depth);
    for (int i = 0; i < n; ++i)
    {
        const BYTE* sub = nullptr;
        const char* subName = "";
        if (!cells[i] || !RichNode(list, depth, cells[i], &sub, &subName))
            break;
        if (sub)
            RichList(subName, depth + 1, sub);
    }
}

void RichFields(const char* what, const BYTE* w)
{
    __try
    {
        auto I = [&](int o) { return *reinterpret_cast<const int*>(w + o); };
        auto F = [&](int o) { return *reinterpret_cast<const float*>(w + o); };
        const u32 vt = *reinterpret_cast<const u32*>(w);
        Add("richtext %s this=%p vt=%08X flags=%08X norm=%.9g,%.9g rect=%d,%d,%d,%d px=%d,%d scroll=%d,%d layh=%d surf=%dx%d pitch=%d dirty=%u,%u "
            "autobar=%u bar=%08X align=%d alpha=%.9g lflag=%u def=%08X cur=%08X origin=%d,%d pos=%d,%d image=%08X\n",
            what, w, vt, I(0x6C), F(0x330), F(0x334), I(0x348), I(0x34C), I(0x350), I(0x354), I(0x358), I(0x35C), I(0x360), I(0x364), I(0x380),
            I(0x3E0), I(0x3E4), I(0x3E8), w[0x400], w[0x401], w[0x407], I(0x3F0), I(0x408), F(0x474), RichIsText(w) ? w[0x494] : 255,
            I(0x384 + 0x24), I(0x384 + 0x1C), I(0x384 + 0x38), I(0x384 + 0x34), I(0x384 + 0x30), I(0x384 + 0x2C), I(0x3EC));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        Add("richtext %s this=%p FAULT\n", what, w);
    }
}

void RichFonts()
{
    __try
    {
        Add("richfont shadow=%d,%d\n", g_rich.shadow ? g_rich.shadow[0] : -1, g_rich.shadow ? g_rich.shadow[1] : -1);
        for (int i = 0; i < 256; ++i)
        {
            const BYTE* e = g_rich.fonts + i * 0x7C;
            if (!*reinterpret_cast<const u32*>(e + 0x40))
                continue;
            const LOGFONTA* lf = reinterpret_cast<const LOGFONTA*>(e);
            const TEXTMETRICA* tm = reinterpret_cast<const TEXTMETRICA*>(e + 0x44);
            char face[33] = {};
            memcpy(face, lf->lfFaceName, 32);
            for (char& ch : face)
                if (ch == ' ')
                    ch = '_';
            Add("richfont %d size=%d lfh=%d weight=%d italic=%u underline=%u charset=%u out=%u quality=%u face=%s tmh=%d asc=%d desc=%d maxw=%d avew=%d\n", i,
                *reinterpret_cast<const int*>(e + 0x3C), lf->lfHeight, lf->lfWeight, lf->lfItalic, lf->lfUnderline, lf->lfCharSet,
                lf->lfOutPrecision, lf->lfQuality, face, tm->tmHeight, tm->tmAscent, tm->tmDescent, tm->tmMaxCharWidth, tm->tmAveCharWidth);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        Add("richfont FAULT\n");
    }
}

// A RichTextWin's layout: its class's vt[0xB4] is 0x57B320 (LayoutRichText of +0x488 into +0x374), so +0x488 is its source list
bool RichIsText(const BYTE* w)
{
    __try
    {
        return (*reinterpret_cast<const u32* const*>(w))[0xB4 / 4] == 0x57B320;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

void __fastcall RichDrawHook(void* self)
{
    const bool log = g_logging && self && g_rich.ok;
    if (log)
    {
        if (g_richFontFrame != g_frame)
            g_richFontFrame = g_frame, RichFonts();
        RichFields("begin", static_cast<const BYTE*>(self));
    }
    g_richDraw(self);
    if (log)
    {
        const BYTE* w = static_cast<const BYTE*>(self);
        RichFields("end", w);
        // the source list +0x488 of every class whose layout is RichTextWin's (vt[0xB4] = 0x57B320: VtText 0x5E476C, the chat
        // window 0x5CFFC4 ...)
        const bool source = RichIsText(w);
        Add("richtext source this=%p %u\n", self, source ? 1u : 0u);
        RichList("content", 0, source ? w + 0x488 : nullptr);
        RichList("layout", 0, w + 0x374);
        Add("richtext done this=%p\n", self);
    }
}

// Installed with the text's hooks at the first Arm; false (and logged) when the entry's bytes are not the expected ones
bool RichHook()
{
    if (g_richDraw)
        return true;
    if (!RichResolve())
        return false;
    static const BYTE draw[] = {0x83, 0xEC, 0x60, 0x56, 0x8B, 0xF1};
    g_richDraw = reinterpret_cast<RichDrawFn>(Chain(0x57AB10, draw, 6, reinterpret_cast<void*>(RichDrawHook), "RichTextDraw"));
    return g_richDraw != nullptr;
}
