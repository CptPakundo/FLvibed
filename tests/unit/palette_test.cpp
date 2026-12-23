// HUD 2's palette (core\ui\hud2_kit.h) as players with a colour-vision deficiency see it, host-free (audit 164_ bundle 2
// idea 4, 17 Nov 2026). HUD 2 tells hostile, friendly and warning apart by colour; about 1 in 12 men has a red-green
// deficiency, and no colour-blind player is known to the project, so a model is the best evidence there is.
// Model: each colour to linear sRGB, Machado, Oliveira and Fernandes 2009's severity-1.0 matrices (protanopia,
// deuteranopia, tritanopia) in linear RGB, then CIELAB (D65) and the distance between two colours as CIE76 delta E
// (100 = unmistakable; under about 20 = easy to confuse; normal vision's hostile vs friendly = 123).
// Text contrast: WCAG 2 relative luminance of each text colour against the opaque plate fill (kGlass): the best case,
// since the plate is translucent over the scene. It fills, for plate-backed text, the lint's unbuilt contrast rule
// (modules\hud\src\hud2_lint.h kContrastNa: 4.5:1).
// A ratchet, not a verdict: today's palette has 8 confusable pairs and 2 text colours under 4.5:1 (kDim, kHull). The
// floors below are today's values: a colour change may raise them, never lower them; a palette that clears a pair
// lowers the count here. A player-visible palette (the opt-in "Colour vision" setting) waits for a design sheet.
#include "test.h"

#include "ui/hud2_kit.h"

#include <cmath>
#include <cstdio>

namespace
{
struct Rgb
{
    double r, g, b;
};

double Lin(unsigned v)
{
    const double c = v / 255.0;
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}
Rgb Linear(u32 hex) { return {Lin((hex >> 16) & 255), Lin((hex >> 8) & 255), Lin(hex & 255)}; }

// Machado 2009, severity 1.0, applied to linear RGB; index 0 = normal vision
const double kSim[4][3][3] = {
    {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
    {{0.152286, 1.052583, -0.204868}, {0.114503, 0.786281, 0.099216}, {-0.003882, -0.048116, 1.051998}},
    {{0.367322, 0.860646, -0.227968}, {0.280085, 0.672501, 0.047413}, {-0.011820, 0.042940, 0.968881}},
    {{1.255528, -0.076749, -0.178779}, {-0.078411, 0.930809, 0.147602}, {0.004733, 0.691367, 0.303900}},
};
const char* const kSimName[4] = {"normal", "protan", "deutan", "tritan"};

double Clamp01(double v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
Rgb Simulate(Rgb c, int k)
{
    const auto& m = kSim[k];
    return {Clamp01(m[0][0] * c.r + m[0][1] * c.g + m[0][2] * c.b), Clamp01(m[1][0] * c.r + m[1][1] * c.g + m[1][2] * c.b),
            Clamp01(m[2][0] * c.r + m[2][1] * c.g + m[2][2] * c.b)};
}

void Lab(Rgb c, double out[3])
{
    const double x = (0.4124 * c.r + 0.3576 * c.g + 0.1805 * c.b) / 0.95047;
    const double y = 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b;
    const double z = (0.0193 * c.r + 0.1192 * c.g + 0.9505 * c.b) / 1.08883;
    auto f = [](double t) { return t > 0.008856 ? std::cbrt(t) : 7.787 * t + 16.0 / 116.0; };
    out[0] = 116 * f(y) - 16, out[1] = 500 * (f(x) - f(y)), out[2] = 200 * (f(y) - f(z));
}

double DeltaE(u32 a, u32 b, int sim)
{
    double la[3], lb[3];
    Lab(Simulate(Linear(a), sim), la);
    Lab(Simulate(Linear(b), sim), lb);
    return std::sqrt((la[0] - lb[0]) * (la[0] - lb[0]) + (la[1] - lb[1]) * (la[1] - lb[1]) + (la[2] - lb[2]) * (la[2] - lb[2]));
}

double Luminance(u32 hex)
{
    const Rgb c = Linear(hex);
    return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b;
}
double Contrast(u32 fg, u32 bg)
{
    const double a = Luminance(fg) + 0.05, b = Luminance(bg) + 0.05;
    return a > b ? a / b : b / a;
}

constexpr double kConfusable = 20; // delta E under this: easy to confuse
constexpr double kTextFloor = 4.5; // WCAG AA, normal-size text

// The pairs whose difference carries meaning: contact stance and alerts; the ship's three bars. Floors = today's
// values (17 Nov 2026) less 0.5 for rounding, per simulation: normal, protan, deutan, tritan.
struct Pair
{
    const char* a;
    u32 ca;
    const char* b;
    u32 cb;
    double floor[4];
};
const Pair kPairs[] = {
    {"hostile", hud2kit::kHostile, "friend", hud2kit::kFriend, {122.7, 42.4, 18.1, 130.2}},
    {"hostile", hud2kit::kHostile, "neutral", hud2kit::kNeutral, {87.7, 57.5, 61.1, 98.3}},
    {"friend", hud2kit::kFriend, "neutral", hud2kit::kNeutral, {75.0, 58.5, 45.9, 43.0}},
    {"friend", hud2kit::kFriend, "amber", hud2kit::kAmber, {68.8, 12.3, 9.8, 67.8}},
    {"friend", hud2kit::kFriend, "warn", hud2kit::kWarn, {73.9, 11.4, 18.2, 82.7}},
    {"friend", hud2kit::kFriend, "power", hud2kit::kPower, {51.7, 6.3, 17.7, 59.2}},
    {"friend", hud2kit::kFriend, "active", hud2kit::kActive, {54.1, 32.4, 37.2, 51.1}},
    {"hostile", hud2kit::kHostile, "amber", hud2kit::kAmber, {59.2, 37.3, 25.9, 67.0}},
    {"hostile", hud2kit::kHostile, "warn", hud2kit::kWarn, {53.1, 37.7, 17.8, 49.4}},
    {"shield", hud2kit::kShield, "hull", hud2kit::kHull, {107.9, 86.2, 110.9, 117.9}},
    {"shield", hud2kit::kShield, "power", hud2kit::kPower, {131.6, 127.0, 132.1, 59.7}},
    {"hull", hud2kit::kHull, "power", hud2kit::kPower, {77.1, 57.8, 35.1, 71.4}},
};
constexpr int kKnownConfusable = 8; // protan 3 (friend / amber, warn, power), deutan 5 (+ hostile / friend, hostile / warn)

// Per colour, not a count (audit 166_ VERIFY 3: a count let dim or hull get darker unseen): each text colour's floor is
// kTextFloor, or for the two under it today their own value less 0.05 for rounding - they may get lighter, never darker.
struct Text
{
    const char* name;
    u32 c;
    double floor;
};
const Text kTexts[] = {
    {"ink", hud2kit::kInk, kTextFloor},         {"chrome", hud2kit::kChrome, kTextFloor},   {"dim", hud2kit::kDim, 4.36},
    {"cyan", hud2kit::kCyan, kTextFloor},       {"active", hud2kit::kActive, kTextFloor},   {"hostile", hud2kit::kHostile, kTextFloor},
    {"friend", hud2kit::kFriend, kTextFloor},   {"neutral", hud2kit::kNeutral, kTextFloor}, {"shield", hud2kit::kShield, kTextFloor},
    {"hull", hud2kit::kHull, 3.98},             {"power", hud2kit::kPower, kTextFloor},     {"amber", hud2kit::kAmber, kTextFloor},
    {"warn", hud2kit::kWarn, kTextFloor},
};
constexpr int kKnownLowText = 2; // dim 4.41:1, hull 4.03:1 (their floors above; the count only says when one clears 4.5)
} // namespace

void Test_palette()
{
    // the model itself: no change for normal vision, the same colour = 0, and the classic red / green confusion
    CHECK(DeltaE(0xFF0000, 0xFF0000, 2) < 1e-9);
    CHECK(DeltaE(0xFF0000, 0x00FF00, 0) > 150);
    CHECK(DeltaE(0xFF0000, 0x00FF00, 2) < DeltaE(0xFF0000, 0x00FF00, 0) / 2);
    CHECK_NEAR(Contrast(0xFFFFFF, 0x000000), 21.0, 1e-6);

    const int before = g_test.failures;
    int confusable = 0;
    for (const Pair& p : kPairs)
        for (int k = 0; k < 4; ++k)
        {
            const double d = DeltaE(p.ca, p.cb, k);
            if (d < kConfusable)
                ++confusable;
            if (d < p.floor[k])
                fprintf(stderr, "palette: %s / %s %s %.1f, under its floor %.1f\n", p.a, p.b, kSimName[k], d, p.floor[k]);
            CHECK(d >= p.floor[k]);
        }
    CHECK(confusable <= kKnownConfusable);

    int low = 0;
    for (const Text& t : kTexts)
    {
        const double c = Contrast(t.c, hud2kit::kGlass);
        if (c < kTextFloor)
            ++low;
        if (c < t.floor)
            fprintf(stderr, "palette: text %s %.2f:1 on the plate, under its floor %.2f\n", t.name, c, t.floor);
        CHECK(c >= t.floor);
    }
    // what the count missed: dim a shade darker (each channel -3 %) leaves the count at 2 but is under dim's own floor
    {
        const u32 d = hud2kit::kDim;
        auto shade = [](u32 v, int shift) { return static_cast<u32>(((v >> shift) & 0xFF) * 97 / 100) << shift; };
        const u32 darker = (d & 0xFF000000u) | shade(d, 16) | shade(d, 8) | shade(d, 0);
        CHECK(Contrast(darker, hud2kit::kGlass) < kTextFloor && Contrast(darker, hud2kit::kGlass) < 4.36);
    }
    // the outline colour under text must stay darker than the plate's text needs (kNavy is darker than kGlass)
    CHECK(Luminance(hud2kit::kNavy) <= Luminance(hud2kit::kGlass));

    if (g_test.verbose || g_test.failures != before || confusable < kKnownConfusable || low < kKnownLowText)
    {
        printf("palette: delta E (CIE76) per simulation, '*' = under %.0f\n", kConfusable);
        for (const Pair& p : kPairs)
        {
            printf("  %-8s %-8s", p.a, p.b);
            for (int k = 0; k < 4; ++k)
            {
                const double d = DeltaE(p.ca, p.cb, k);
                printf(" %s %6.1f%s", kSimName[k], d, d < kConfusable ? "*" : " ");
            }
            printf("\n");
        }
        printf("palette: %d confusable (ratchet %d); text on the plate under %.1f:1: %d (ratchet %d)\n", confusable,
               kKnownConfusable, kTextFloor, low, kKnownLowText);
        for (const Text& t : kTexts)
            printf("  %-8s %5.2f:1%s\n", t.name, Contrast(t.c, hud2kit::kGlass), Contrast(t.c, hud2kit::kGlass) < kTextFloor ? " *" : "");
        if (confusable < kKnownConfusable || low < kKnownLowText)
            printf("palette: fewer than the ratchet: lower kKnownConfusable / kKnownLowText in tests\\unit\\palette_test.cpp\n");
    }
}
