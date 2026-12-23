// FLvibed Subtitles: which edition of the game this copy is, for English subtitles over dubbed voices (docs\design\subtitles.md
// Decisions; OW 18 Nov 2026 11:38 "Off, with a setting", 11:45 "unknown copy -> Show subtitles; Whole edition, now").
// The HD Edition installer's own method (research\repos\freelancer-hd-edition-installer\utilities.iss:626-662): the MD5 of
// EXE\OfferBribeResources.dll, a resource file a translation rarely leaves alone, against its list of known editions. Only a
// positive match with an edition whose voices are dubbed turns the subtitles off; every other copy (English, a fan text
// translation, a modified or unknown file, no file, a read that failed) shows them (fails toward showing).
// Dubbed: the installer names German, French and Russian as the languages a player keeps by leaving its English option off
// ("set all of Freelancer's text, voice lines, and the intro to English ... play Freelancer in a different language like
// German, French, or Russian", ui.iss:483). NOT verified on a real German, French or Russian copy (none was at hand; card
// 207 of 18 Nov 2026). Pure (Classify) + one read (Detect, edition.cpp).
#pragma once
#include <cstring>
#include <string>

namespace edition
{
struct Known
{
    const char* md5;      // lower-case hex of EXE\OfferBribeResources.dll
    const char* language; // as the installer's comment names the copy
    bool dubbed;          // its voices are not the English recording
};
// utilities.iss:652-659, in its order
inline constexpr Known kKnown[] = {
    {"9fb0c85a1f88e516762d71cbfbb69fa7", "English (official)", false},
    {"801c5c314887e43de8f04dbeee921a31", "English (JFLP 1.25)", false},
    {"f002ba64816723cb96d82af2c7af988a", "English (TSR 1.2)", false},
    {"403c420f051dc3ce14fcd2f7b63cf0c8", "German (official)", true},
    {"78a283161a7aa6c91756733a4b456ab1", "French (official)", true},
    {"6ed61e8db874b5b8bae72d3689ac1f43", "Russian (Elite-Games)", true},
    {"1c5736b9c808538ff77174c29a2ffa08", "Russian (Noviy Disk)", true},
    // text translations: the installer offers no voice change for them, their voices unknown -> shown (as an unknown copy)
    {"17933dcced8a8faa0c1f2316f8289c35", "Spanish (Clan DLAN, text)", false},
    {"eaeab5c42d6d6a4d54dd1927a1351a6d", "Mandarin (text)", false},
    {"fad76d9880579e841b98d018e8dbde6c", "Czech (Spider, text)", false},
    {"3aa0eda21eca3529fbb23dae54a73053", "Czech (Starsoul, text)", false},
    {"7bcd1ff86475b9050ec32fc0b2d1743b", "Hungarian (Guillotine, text)", false},
    {"12bb9c278af7dda8505867f3e4a5da06", "Hungarian (Garner et al., text)", false},
};

struct Found
{
    std::string md5;                 // empty: the file was not read
    const char* language = "unknown"; // "unknown" when not in the list
    bool dubbed = false;
};

// The edition by the file's MD5 (lower-case hex): a known one, else unknown and not dubbed
inline Found Classify(const std::string& md5)
{
    Found f;
    f.md5 = md5;
    for (const Known& k : kKnown)
        if (md5 == k.md5)
        {
            f.language = k.language;
            f.dubbed = k.dubbed;
        }
    return f;
}

// Reads <exeDir>OfferBribeResources.dll (exeDir ends with a backslash) and classifies it (edition.cpp; the OS's MD5)
Found Detect(const std::string& exeDir);
// The copy this game runs on, detected once (the first call)
const Found& This();
// TEST (debug `edition <md5>`): this copy taken as the edition of that MD5 until the logic reloads ("-": detected again)
void Force(const std::string& md5);
} // namespace edition
