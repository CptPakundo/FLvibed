// `flbench icons`: every button picture of the install's DATA\INTERFACE\hud.ini [Maneuvers] (and our autopilot's), the bench's
// table (flight\icon_table.h), the dealer filters' (market_model.h), the install's DATA\INTERFACE\Baseside\navbar.ini and the fixed files (h2_picread.h
// EachFixedPicture), read through HUD 2's one icon reader (modules\hud\src\h2_picread.h GameIcon, the game's
// rule: the ButtonMontage tile, else the model's own texture), as the game and the bench read them.
//   flbench icons --install <game folder> [--sheet <a .txm in place of DATA\INTERFACE\ButtonTextures.txm>] [--out <folder>]
// A line a path: tile or model, the picture's key, or why none. --out: icons_report.txt and icons.png, the pictures as read
// (their light, white on dark) in the report's order, eight a row. Then the names table
// (h2\h2_buttonnames.h): each row's hint ids as the install's words (NONE: no string), the mode bar's ids against hud.ini's.
// Exit 0 read (any path may have no picture: said), 1 arguments, 2 the install refused.
#include "../../../modules/hud/src/h2/h2_buttonnames.h"
#include "../../../modules/hud/src/h2_picread.h"
#include "../fldl_write.h"
#include "../kitlist.h"
#include "../resdlls.h"
#include "game/screens/market_model.h"
#include "icon_table.h"
#include "str.h"
#include "studies.h"

#include <cstdio>
#include <memory>

namespace flight
{
namespace
{
// the install's files, `sheet` read in place of the sheet file (the HD Edition's icon choice swaps that file)
struct SheetOver : reticlelook::Files
{
    const reticlelook::Files* base = nullptr;
    std::string sheet; // the file read in its place ("" none)
    bool Read(const std::string& path, std::vector<uint8_t>& out) const override
    {
        if (!sheet.empty() && h2picread::IconLower(path) == "data\\interface\\buttontextures.txm")
        {
            FILE* f = nullptr;
            if (fopen_s(&f, sheet.c_str(), "rb") || !f)
                return false;
            out.clear();
            uint8_t buf[1 << 16];
            for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
                out.insert(out.end(), buf, buf + n);
            fclose(f);
            return true;
        }
        return base->Read(path, out);
    }
};
} // namespace

int IconsMain(int argc, char** argv)
{
    std::string install, sheet, out, why;
    for (int i = 2; i + 1 < argc; i += 2)
    {
        const std::string a = argv[i], v = argv[i + 1];
        if (a == "--install")
            install = v;
        else if (a == "--sheet")
            sheet = v;
        else if (a == "--out")
            out = v;
        else
            return fprintf(stderr, "flbench icons: %s not known (tools\\bench\\flight\\icons_report.cpp)\n", a.c_str()), 1;
    }
    if (install.empty() || (argc % 2) != 0)
        return fprintf(stderr, "usage: flbench icons --install <game folder> [--sheet <txm>] [--out <folder>]\n"), 1;
    if (kitlist::Open(kitlist::Source::Install, std::wstring(install.begin(), install.end()), why))
        return fprintf(stderr, "flbench icons: the install refused: %s\n", why.c_str()), 2;
    SheetOver files;
    files.base = kitlist::Files(), files.sheet = sheet;
    if (!files.base)
        return fprintf(stderr, "flbench icons: the install's files do not open\n"), 2;
    std::vector<std::pair<std::string, std::string>> rows; // (what, path)
    // the mode bar's: the install's hud.ini [Maneuvers] as the game reads it (name, ids, ids, lit, grey), ours after them
    std::vector<uint8_t> b;
    std::vector<std::pair<std::string, uint32_t>> maneuverIds; // (its name, its first ids) for the names table's check below
    if (files.Read("DATA\\INTERFACE\\hud.ini", b))
        for (const ini::Section& s : ini::Parse(std::vector<char>(b.begin(), b.end())))
            for (const auto& kv : s.kv)
                if (s.type == "maneuvers" && kv.first == "maneuver")
                    if (const std::vector<std::string> f = ini::Fields(kv.second); f.size() >= 5)
                    {
                        maneuverIds.push_back({f[0], static_cast<uint32_t>(strtoul(f[1].c_str(), nullptr, 10))});
                        rows.push_back({"mode bar (hud.ini): " + f[0], "DATA\\" + f[3]});
                        rows.push_back({"mode bar (hud.ini): " + f[0] + ", grey", "DATA\\" + f[4]});
                    }
    rows.push_back({"mode bar: FLvibed's autopilot", h2::kAutopilotIcon});
    h2picread::EachFixedPicture([&](const h2picread::FixedPicture& w) { rows.push_back({"fixed (picture " + std::to_string(w.id) + ")", w.Path()}); });
    for (const IconRow& r : kIconRows)
        rows.push_back({std::string(r.place) + ": " + r.control, r.path});
    for (int i = 0; i < 5; ++i)
        rows.push_back({std::string("dealer filters: ") + marketscreen::kFilterControl[i], marketscreen::kFilterPicture[i]});
    if (files.Read("DATA\\INTERFACE\\Baseside\\navbar.ini", b))
        for (const ini::Section& s : ini::Parse(std::vector<char>(b.begin(), b.end())))
            for (const auto& kv : s.kv)
                if ((s.type == "navbar" || kv.first == "mesh") && kv.second.size() > 4)
                    rows.push_back({"navbar.ini [" + s.type + "] " + kv.first, "DATA\\" + kv.second});
    h2picread::IconSheets sheets;
    std::string report = "flbench icons: install " + install + (sheet.empty() ? std::string() : ", sheet " + sheet) + "\n";
    std::vector<h2::Picture> pics;
    int tiles = 0, models = 0, none = 0;
    char buf[64];
    for (const auto& r : rows)
    {
        h2::Picture p;
        std::string said, from;
        const bool ok = h2picread::GameIcon(files, sheets, r.second, p, said, from);
        uint64_t key = 14695981039346656037ull; // (PictureList::Put's key)
        for (uint32_t c : p.argb)
            key = (key ^ c) * 1099511628211ull;
        snprintf(buf, sizeof buf, "%016llx", static_cast<unsigned long long>(key));
        report += (ok ? "  " : "  NONE ") + r.first + " | " + r.second + " | " + from + " | " + (ok ? std::string("picture ") + buf : said) + "\n";
        (ok ? from.rfind("tile", 0) == 0 ? tiles : models : none)++;
        pics.push_back(std::move(p));
    }
    if (!sheets.said.empty())
        report += "the montage: " + sheets.said + "\n";
    for (int i = 0; i < montage::kSheets; ++i)
        if (sheets.sheets[i].tried)
            report += std::string("sheet ") + montage::kSheetNames[i] + ": DATA\\" + sheets.files[i] + " " +
                      (sheets.sheets[i].argb.empty() ? sheets.sheets[i].said : std::to_string(sheets.sheets[i].w) + " x " + std::to_string(sheets.sheets[i].h) + (sheets.sheets[i].up ? ", rows from the bottom" : ", rows from the top")) + "\n";
    report += std::to_string(rows.size()) + " paths: " + std::to_string(tiles) + " by their tile, " + std::to_string(models) + " by their model, " + std::to_string(none) + " none\n";
    // the names table's hint ids (h2\h2_buttonnames.h): each one's words in the install, and the mode bar's against hud.ini's
    benchres::Dlls dlls;
    const std::string exe = install + "\\EXE\\";
    int bad = 0;
    if (!dlls.Open(exe, ini::Read(exe + "freelancer.ini")))
        report += "names: no resources.dll in " + exe + ": the hint ids not read\n";
    else
        for (const h2::ButtonNameRow& n : h2::kButtonNameRows)
        {
            std::string words = n.ids ? str::Narrow(dlls.Ids(n.ids)) : std::string("(none)");
            if (const size_t cut = words.find_first_of("\r\n"); cut != std::string::npos)
                words = words.substr(0, cut) + " ...";
            std::string check;
            for (const auto& [name, ids] : maneuverIds) // (the table's control "ManeuverButton (<name>)")
                if (std::string(n.control) == "ManeuverButton (" + name + ")")
                    check = ids == n.ids ? "; hud.ini's ids EQUAL" : "; hud.ini's ids " + std::to_string(ids) + " DIFFER";
            const bool missing = n.ids && words.empty();
            bad += missing || check.find("DIFFER") != std::string::npos;
            report += std::string(missing ? "  NONE " : "  ") + "name " + str::Narrow(n.name) + " | " + n.control + " | ids " + std::to_string(n.ids) + " | " +
                      (missing ? std::string("no string") : words) + check + "\n";
        }
    report += "names: " + std::to_string(std::size(h2::kButtonNameRows)) + " rows, " + std::to_string(bad) + " with no string or a differing ids\n";
    printf("%s", report.c_str());
    if (out.empty())
        return 0;
    constexpr int kCols = 8;
    const int n = pics.empty() ? 1 : static_cast<int>(pics.size()), side = 128;
    const int W = kCols * side, H = (n + kCols - 1) / kCols * side;
    std::vector<uint32_t> px(static_cast<size_t>(W) * H, 0xFF101018u);
    for (int i = 0; i < static_cast<int>(pics.size()); ++i)
    {
        const h2::Picture& p = pics[static_cast<size_t>(i)];
        const int ox = i % kCols * side + 2, oy = i / kCols * side + 2;
        for (int y = 0; y < side - 4 && p.n > 0; ++y)
            for (int x = 0; x < side - 4; ++x)
                px[static_cast<size_t>(oy + y) * W + ox + x] = p.argb[static_cast<size_t>(y * p.n / (side - 4)) * p.n + x * p.n / (side - 4)] | 0xFF000000u;
    }
    const bool ok = fldl::WriteFile(out + "\\icons.png", fldl::PngBytes(W, H, px, "flbench icons")) && fldl::WriteFile(out + "\\icons_report.txt", report);
    return ok ? 0 : (fprintf(stderr, "flbench icons: cannot write into %s\n", out.c_str()), 1);
}
} // namespace flight
