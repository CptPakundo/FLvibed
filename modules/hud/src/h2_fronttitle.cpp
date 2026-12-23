// The title box of the main menu's pages: h2_fronttitle.h.
#include "h2_fronttitle.h"

#include "common.h"
#include "game/choices/choices.h"
#include "game/coreframe.h"
#include "game/fl.h"
#include "game/ini.h"
#include "log.h"

#include <algorithm>
#include <fstream>

namespace h2front
{
namespace
{
constexpr float kOriginalEnd = 0.58f; // (the original's picture: what stands in for one that cannot be read)
constexpr int kTopRows = 5;           // (a title box stands in the picture's top fifth: what lies lower is not in its way)
constexpr int kRowsRead = 220;        // ... and of that this many rows at most say where it ends
constexpr int kSeen = 24;             // of 255: fainter is the soft end of its lines

float Read()
{
    const std::string file = choices::FileOr(ini::DataPath("INTERFACE\\INTRO\\IMAGES\\front_freelancerlogo.tga"));
    std::ifstream in(file, std::ios::binary);
    float end = 0;
    const bool read = in && LogoEnd(in, end);
    if (in.is_open() && !read)
        end = kOriginalEnd;
    Log("hud2 menus: the main menu's logo ends at %.3f of the screen's width (%s%s)", end, file.c_str(), read ? "" : in.is_open() ? ", not readable: the original's" : ", no such file");
    return end;
}
} // namespace

bool LogoEnd(std::istream& in, float& end)
{
    unsigned char d[18] = {};
    if (!in.read(reinterpret_cast<char*>(d), sizeof(d)) || d[1] != 0 || d[2] != 2 || (d[16] != 24 && d[16] != 32))
        return false;
    const int w = d[12] | d[13] << 8, h = d[14] | d[15] << 8, bytes = d[16] / 8, first = 18 + d[0];
    if (w <= 0 || h <= 0)
        return false;
    const bool topDown = (d[17] & 0x20) != 0;
    const int rows = std::max(1, h / kTopRows), step = std::max(1, rows / kRowsRead);
    std::vector<unsigned char> row(static_cast<size_t>(w) * bytes);
    int most = 0; // (the columns up to the last one seen)
    for (int y = 0; y < rows; y += step)
    {
        in.seekg(first + static_cast<std::streamoff>(topDown ? y : h - 1 - y) * w * bytes);
        if (!in.read(reinterpret_cast<char*>(row.data()), static_cast<std::streamsize>(row.size())))
            return false;
        for (int x = w - 1; x >= most; --x)
        {
            const unsigned char* const p = row.data() + static_cast<size_t>(x) * bytes;
            if (std::max({p[0], p[1], p[2]}) * (bytes == 4 ? p[3] : 255) > kSeen * 255)
                most = x + 1;
        }
    }
    end = static_cast<float>(most) / static_cast<float>(w);
    return true;
}

void PlaceTitle(std::vector<h2::Window>& windows, const char* id)
{
    if (coreframe::g_mode != gamemode::Mode::Menu)
        return;
    static const float end = Read(); // (the game reads its picture once, at its start)
    for (h2::Window& w : windows)
        if (w.id == id)
            w.ax = 0.5f, w.past = end * static_cast<float>(fl::ScreenWidth());
}
} // namespace h2front
