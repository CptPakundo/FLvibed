// The game's texture formats and a material's blend in the native bench's drawer (tools\bench\classic\texfmt.h; audit 335_
// "E2 part 3"): which device format a TGA level takes, the rounded R5G6B5 conversion, the blend / alpha test rule.
#include "test.h"

#include "../../tools/bench/classic/texfmt.h"

void Test_bench_texfmt()
{
    using namespace classic::texfmt;
    // TGA headers: type at [2], colour-map entry bits at [7], pixel bits at [16]
    uint8_t mapped24[18] = {0, 1, 1, 0, 0, 0, 1, 24}, mapped32[18] = {0, 1, 1, 0, 0, 0, 1, 32};
    uint8_t rgb24[18] = {0, 0, 2}, rgb32[18] = {0, 0, 2}, rle24[18] = {0, 0, 10};
    mapped24[16] = mapped32[16] = 8, rgb24[16] = 24, rgb32[16] = 32, rle24[16] = 24;
    CHECK(TgaDeviceFormat(mapped24) == kR5G6B5);   // the commodity icons: P8 -> R5G6B5 (measured)
    CHECK(TgaDeviceFormat(rgb24) == kR5G6B5);
    CHECK(TgaDeviceFormat(rle24) == kR5G6B5);
    CHECK(TgaDeviceFormat(rgb32) == kA8R8G8B8);    // 'DAA8' -> A8R8G8B8
    CHECK(TgaDeviceFormat(mapped32) == kA8R8G8B8); // (not read: kept as before)
    uint8_t x555[18] = {0, 0, 2}, a555[18] = {0, 0, 2};
    x555[16] = a555[16] = 16, a555[17] = 1;
    CHECK(TgaDeviceFormat(x555) == kR5G6B5);   // no alpha bit: opaque (UIScroll's slider shapes, f23 measured)
    CHECK(TgaDeviceFormat(a555) == kA8R8G8B8); // (an alpha bit: not read, the bench does not decode it)
    // rounded, not truncated: r 132 -> 16.05 -> 16, r 5 -> 0.61 -> 1 (truncation 0)
    CHECK(To565(0xFFFFFFFFu) == 0xFFFF);
    CHECK(To565(0xFF000000u) == 0x0000);
    CHECK(To565(0x00840000u) == (16u << 11));
    CHECK(To565(0x00050000u) == (1u << 11));
    CHECK(To565(0x00000400u) == (1u << 5));  // g 4: 4 * 63 / 255 = 0.99 -> 1 (truncation 1 too)
    CHECK(To565(0x00000600u) == (1u << 5));  // g 6: 1.48 -> 1 (truncation 1)
    CHECK(To565(0x00000700u) == (2u << 5));  // g 7: 1.73 -> 2 (truncation 1)
    CHECK(To565(0x00000005u) == 1u);         // b 5: 0.61 -> 1 (truncation 0)
    // the blend rule
    bool at = true;
    CHECK(MaterialBlends(0.5f, kR5G6B5, at) && !at);   // Oc below 1 blends, whatever the texture
    CHECK(!MaterialBlends(1.0f, kR5G6B5, at) && !at);  // opaque
    CHECK(MaterialBlends(1.0f, kA8R8G8B8, at) && !at); // 8-bit alpha blends
    CHECK(MaterialBlends(1.0f, kA4R4G4B4, at) && !at);
    CHECK(!MaterialBlends(1.0f, kA1R5G5B5, at) && at); // one-bit alpha: the alpha test instead
    CHECK(!MaterialBlends(1.0f, kDxt1, at) && at);
    CHECK(MaterialBlends(1.0f, kDxt5, at) && !at);
    CHECK(!MaterialBlends(1.0f, 0, at) && !at);        // no texture

    // the material map: HD Edition's EXE\dacom.ini [MaterialMap] lines as written (comments, tabs, the "name =" rules)
    const char* lines[] = {"DcDtEtTwo = DcDtEt\t\t\t\t; jhood: spew complained about Two, so map it",
                           "EcEtOcOt= DcDtOcOt\t\t\t\t; EMAURER: exporter generates EcEtOcOt",
                           "name = ^alpha_mask.* = DcDt\t\t\t; these are materials that would otherwise",
                           "name = ^alpha_mask.*2side = DcDtTwo ; we arent using alpha for blending",
                           ";name = ^nomad.*$ = NomadMaterial ---> this must be commented out",
                           "; -------- freelancer materials: from flmaterials.dll  -----------------",
                           "name = ^nomad.*$ = NomadMaterialNoBendy",
                           "name = ^ui_.* = HUDIconMaterial",
                           "Name= ^c_glass$ = HighGlassMaterial"};
    std::vector<MapRule> rules;
    for (const char* l : lines)
    {
        MapRule r;
        if (ParseMapLine(l, r))
            rules.push_back(std::move(r));
    }
    CHECK(rules.size() == 7); // the two comment lines hold no rule
    CHECK(!rules[0].byName && rules[0].pattern == "DcDtEtTwo" && rules[0].cls == "DcDtEt");
    CHECK(rules[1].pattern == "EcEtOcOt" && rules[1].cls == "DcDtOcOt");
    CHECK(rules[5].byName && rules[5].pattern == "^ui_.*" && rules[5].cls == "HUDIconMaterial");
    CHECK(rules[6].byName && rules[6].pattern == "^c_glass$"); // "Name" in any case
    // the job board's summary icons and the filters (ui_): the icon class; ScaledBackground's INV_ / HUD_ materials: their type
    CHECK(RemapType(rules, "ui_mv_mission_destroy021024113438", "DcDt") == "HUDIconMaterial");
    CHECK(RemapType(rules, "ui_inv_weapons", "DcDtOcOt") == "HUDIconMaterial");
    CHECK(RemapType(rules, "inv_background021204120719", "DcDtOcOt") == "DcDtOcOt");
    CHECK(RemapType(rules, "hud_frame", "DcDtOcOt") == "DcDtOcOt");
    CHECK(RemapType(rules, "a_ui_thing", "DcDt") == "DcDt"); // anchored
    CHECK(RemapType(rules, "x", "DcDtEtTwo") == "DcDtEt");    // a type rule
    CHECK(RemapType(rules, "x", "EcEtOcOt") == "DcDtOcOt");
    // the last line listed that matches decides: "^alpha_mask.*2side" comes after "^alpha_mask.*"
    CHECK(RemapType(rules, "alpha_mask_2side", "DcDtOcOt") == "DcDtTwo");
    CHECK(RemapType(rules, "alpha_mask_x", "DcDtOcOt") == "DcDt");
    CHECK(RemapType(rules, "c_glass", "DcDt") == "HighGlassMaterial");
    CHECK(RemapType(rules, "c_glass2", "DcDt") == "DcDt");
    MapRule bad;
    CHECK(ParseMapLine("name = ^ui_[ = X", bad) && bad.bad); // a pattern std::regex refuses matches nothing
    CHECK(RemapType({bad}, "ui_[", "DcDt") == "DcDt");
    // the HUDIconMaterial's blend: the holder's alpha below 1, or the material's own flag (Oc, a texture with alpha of more
    // than one bit); one-bit alpha stays opaque (no alpha test of its own)
    CHECK(!HudIconBlends(1.0f, 1.0f, kR5G6B5));
    CHECK(HudIconBlends(0.5f, 1.0f, kR5G6B5));
    CHECK(HudIconBlends(1.0f, 0.8f, kR5G6B5));
    CHECK(HudIconBlends(1.0f, 1.0f, kA8R8G8B8));
    CHECK(!HudIconBlends(1.0f, 1.0f, kDxt1));
    CHECK(!HudIconBlends(1.0f, 1.0f, 0));
}
