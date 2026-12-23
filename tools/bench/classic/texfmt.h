// texfmt.h - how the game holds an interface model's texture and how a material draws with it (audit 335_ "E2 part 3"): the
// device format a TGA level is uploaded in, the game's conversion into it, and the blend / alpha test a material takes from
// its opacity and its texture's format. Pure (no device, no game): tests\unit\bench_texfmt_test.cpp.
#pragma once
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <regex>
#include <string>
#include <vector>

namespace classic
{
namespace texfmt
{
constexpr uint32_t kA8R8G8B8 = 21, kR5G6B5 = 23, kA1R5G5B5 = 25, kA4R4G4B4 = 26;
constexpr uint32_t kDxt1 = 0x31545844u, kDxt5 = 0x35545844u;

// The device format the game uploads a TGA level in (read 22 Nov 2026): Shading.dll's load_tga_mips (0x6EBF670 at Shading's
// base 0x6EB0000) gives the file's source format - a colour-mapped file 8-bit indices (P8), 24-bit pixels R8G8B8, 32-bit
// A8R8G8B8 - and maps it to a format class (0x6EBF110 over the table 0x6EBEC10 builds: no alpha -> opaque, 8 alpha bits ->
// 'DAA8'); rp8.dll (0x6D047DF) lists each class's device formats in order, the first the device takes: opaque P8, R5G6B5,
// X1R5G5B5, ... (P8 is no texture format on a Direct3D 9 card under dxwrapper: R5G6B5 measured), 'DAA8' A8R8G8B8 first.
// Not read: a colour map of 32-bit entries (rp8 reads a map as 3 bytes an entry, so its alpha goes; kept A8R8G8B8, unproven),
// 16-bit files with an alpha bit and grey files (not decoded by the bench at all), a device without R5G6B5. A 16-bit file with
// none (X1R5G5B5: no alpha, opaque) R5G6B5 as the 24-bit ones (the game's UIScroll slider shapes: f23 in the docked0 walk of
// 5 Dec 2026, the bench's texture equal to it by content). `hdr`: the file's first 18 bytes.
inline uint32_t TgaDeviceFormat(const uint8_t* hdr)
{
    const int type = hdr[2], mapBits = hdr[7], bpp = hdr[16];
    const bool mapped = type == 1 || type == 9;
    return (mapped && mapBits == 24) || (!mapped && (bpp == 24 || (bpp == 16 && (hdr[17] & 0x0F) == 0))) ? kR5G6B5 : kA8R8G8B8;
}
// rp8's set_texture_level_data (0x6D0EA78) converts with the static D3DX8's D3DXLoadSurfaceFromMemory, filter NONE: each
// channel rounded, c * max / 255 + 0.5 (the game's textures of COMMOD_consumergoods / _chemicals byte-equal to it, none
// equal with truncation: proof2_1280x800 tex_cf016a7c1dc65ef6 / tex_6bb6febcaf70b5a9)
inline uint16_t To565(uint32_t argb)
{
    const uint32_t r = (argb >> 16) & 0xFF, g = (argb >> 8) & 0xFF, b = argb & 0xFF;
    return static_cast<uint16_t>((((r * 31 + 127) / 255) << 11) | (((g * 63 + 127) / 255) << 5) | ((b * 31 + 127) / 255));
}
// Blending and the alpha test as Shading decides them once a material's texture resolves (decomp src\Shading\Material.cpp
// FMaterial::ApplyOcFlag / Setup; the format table ShadingInternal.h kPixelFormatAlphaBits / kPixelFormatHasAlpha): an opacity
// (Oc) below 1 blends; else a texture format with alpha blends unless its alpha is one bit (A1R5G5B5, DXT1), which
// alpha-tests instead (SubmitAlphaTest: ALPHAREF 0x80, ALPHAFUNC GREATER). `format` 0: no texture. Measured over the docked
// walk's model draws (proof2_1280x800): A8R8G8B8 always blended, R5G6B5 blended only with Oc, DXT1 mostly at ALPHAREF 0x80.
inline bool MaterialBlends(float opacity, uint32_t format, bool& alphaTest)
{
    alphaTest = false;
    if (opacity < 1.0f)
        return true;
    alphaTest = format == kA1R5G5B5 || format == kDxt1;
    return !alphaTest && (format == kA8R8G8B8 || format == kA4R4G4B4 || (format > kDxt1 && format <= kDxt5));
}

// The material map (audit 335_ "E2 part 4"): the class a material is made as. Shading's material library reads the DACOM
// ini's [MaterialMap] (decomp src\Shading\MaterialLibrary.cpp ParseMaterialMap / AddMapRule / RemapType): a line
// "name = <regex> = <class>" tests the material's name in lower case, "<regex> = <class>" its type; each rule is put in front,
// so the last line listed that matches decides; no match keeps the file's type. HD Edition's and vanilla's EXE\dacom.ini map
// "^ui_.*" to flmaterials.dll's HUDIconMaterial (below). `pattern` is matched as a regex search (std::regex, ECMAScript: the
// maps' patterns use only ^ $ . * and literals); a pattern std::regex refuses is kept with `bad` set and matches nothing.
struct MapRule
{
    bool byName = false, bad = false;
    std::string pattern, cls;
    std::regex re;
};
// One [MaterialMap] line (its ';' comment cut off): false when it holds no '='
inline bool ParseMapLine(const std::string& raw, MapRule& out)
{
    auto trim = [](std::string s) {
        const size_t a = s.find_first_not_of(" \t\r\n");
        if (a == std::string::npos)
            return std::string();
        return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
    };
    const std::string line = raw.substr(0, raw.find(';'));
    const size_t first = line.find('='), last = line.rfind('=');
    if (first == std::string::npos)
        return false;
    out = MapRule{};
    std::string pattern = line.substr(0, last);
    if (first != last)
    {
        std::string sel = trim(line.substr(0, first));
        for (char& c : sel)
            c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        out.byName = sel == "name";
        pattern = line.substr(first + 1, last - first - 1);
    }
    out.pattern = trim(pattern), out.cls = trim(line.substr(last + 1));
    try
    {
        out.re = std::regex(out.pattern, std::regex::ECMAScript);
    }
    catch (const std::regex_error&)
    {
        out.bad = true;
    }
    return true;
}
// The class Shading makes a material as: `rules` in the order the ini lists them, `lowerName` the name in lower case
inline std::string RemapType(const std::vector<MapRule>& rules, const std::string& lowerName, const std::string& type)
{
    for (size_t i = rules.size(); i-- > 0;)
        if (!rules[i].bad && std::regex_search(rules[i].byName ? lowerName : type, rules[i].re))
            return rules[i].cls;
    return type;
}
// flmaterials.dll's HUDIconMaterial (its bind, FLMaterials.dll 0x66F8030 at its base 0x66F0000, read 22 Nov 2026; decomp
// src\flmaterials\MaterialImpl.cpp BindHudIcon): the material block's ambient is the 4 floats the draw's engine instance holds
// as its user data and its diffuse alpha the fifth (the interface's mesh holder +0x14..+0x24: exe 0x59EC80 gives every
// instance of a holder's model the holder's +0x14 through Engine vt+0x7C SetInstanceUserData; the icon button and the image
// control write their colour there before drawing), diffuse rgb the material's own; it blends unless that alpha is 1 or more
// and the material's load flag is clear (RecomputeOpacityFlags: Oc below 1, or a texture with alpha that is not one bit);
// no alpha test of its own (the pass's stands). Its texture stages are DcDt's.
inline bool HudIconBlends(float bindAlpha, float opacity, uint32_t format)
{
    bool oneBit = false;
    return bindAlpha < 1.0f || MaterialBlends(opacity, format, oneBit);
}
} // namespace texfmt
} // namespace classic
