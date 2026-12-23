// The HUD's positions per install (audit 326_ unit E4): the game builds its interface from float immediates in Freelancer.exe
// (docs\game\hud.md "HUD panels": `C7 44 24 nn imm32`, read when the HUD is built); Jason Hood's HudShift.dll, when the
// install's dacom.ini loads it, writes DATA\INTERFACE\HudShift.ini's values over them and shifts them by the screen's ratio
// (research\repos\HudShift\HudShift.cpp v2.12, the rules below are its own). So the value at each address is the install's:
// HudShift's for the addresses its ini names, the exe's own otherwise. With these, one install's control records (a capture's)
// are moved to another install's or another size's positions (Rebase): a record value that equals the source's value at one
// address takes the target's value at it. What no address explains stays as recorded (named), what two explain differently
// is refused (named).
#pragma once
#include "capture.h"

#include <map>
#include <string>
#include <vector>

namespace classic
{
struct HudShiftItem
{
    u32 addr = 0;
    float value = 0, scale = 1;
    bool x = true;      // the x list of its group (else y)
    std::string group;  // the group's nickname (lower case)
    std::string note;   // the line's comment (lower case): the ini's own annotation, e.g. "nnbackground (nnbox5)"
    int line = 0;       // the ini line it came from (a line's x and y are one control's pair)
};
struct HudShiftIni
{
    bool loaded = false;         // HudShift.dll among dacom.ini's [Libraries]
    bool read = false;           // HudShift.ini read
    std::vector<HudShiftItem> items;
    std::map<std::string, int> location;                     // group -> Top 1, Bottom 2, Left 4, Right 8 (HudShift.cpp's)
    std::map<std::string, std::vector<std::string>> subgroups;
    struct Directive
    {
        std::string name; // "horizontal", "vertical" or a group
        float dx = 0, dy = 0, limit = 0;
        bool emptyDx = true, hasLimit = false, hasHeight = false;
        int height = 0;
    };
    std::vector<Directive> directives; // the [HUDShift] sections' entries in order
    std::string how;
};
// The install's HudShift: loaded or not, and its ini parsed as INI_Reader reads it (sections in order; ';' comments; empty
// fields kept). Groups by nickname, a later group of the same name replacing the earlier (HudShift.cpp groups[nickname]).
HudShiftIni ReadHudShift(const std::string& root);
// The same from an ini's text (the unit test's way in)
HudShiftIni ParseHudShift(const std::string& text);

// The float at each address as the install's game holds it after HudShift ran at a w x h screen, for the addresses `addrs`
// (x / y as HudShift's lists say): HudShift's when loaded and its ini names the address, else the exe's own (the file's
// float at the address; 0x4D8BEC, the filler HudShift moves the maneuver bar's shared x into, reads the float the exe's
// `fld dword [p]` at 0x4D8B5D reads). An address whose exe bytes are not a plausible position (|v| > 16, not finite) or
// cannot be read is left out of `out` (unknown) and named in `how`.
void LiveValues(const std::string& root, const HudShiftIni& hs, int w, int h, const std::vector<u32>& addrs, std::map<u32, float>& out,
                std::string& how);

// One capture's controls moved from `fromRoot` at the capture's size to `toRoot` at w x h. Fields moved: the position
// (+0xA8), the frame matrix's translation and the engine pose's position, each component on its own. `moved` / `kept` /
// `refused` count components; `refusedCtl` the controls left out (their names in the report).
struct RebaseResult
{
    int moved = 0, kept = 0, refused = 0, unknown = 0, byParent = 0, byNote = 0, byPair = 0;
    std::vector<std::string> refusedCtl;
    std::string report;
};
RebaseResult Rebase(Capture& cap, const std::string& fromRoot, const std::string& toRoot, int w, int h);

// A screen point of the capture's install and size mapped to the target's: through the source's interface projection back to
// interface units at depth z, moved by (dx, dy) units, then through the target's projection (both from model.h's
// InterfaceProjection)
struct ScreenMap
{
    std::array<float, 16> from{}, to{};
    int fw = 0, fh = 0, tw = 0, th = 0;
    void Point(float& x, float& y, float z, float dx, float dy) const;
    float ScaleX() const; // the target's pixels per source pixel on x (no shift)
    float ScaleY() const;
};
} // namespace classic
