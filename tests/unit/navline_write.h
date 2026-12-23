// A navigation line of a test as a scene of the bench's, for a picture of it (navway_test.cpp, navhang_test.cpp).
#pragma once
#include "../../core/game/navway.h"

#include <cstdlib>
#include <fstream>
#include <string>
#include <utility>

// a line as the bench draws it (tools\bench\README.md 5.2), over fight.txt: written into the folder FLVIBED_NAV_OUT names, for pictures of a change; else nothing
inline void Write(const char* name, const navway::Seen& seen)
{
    char* folder = nullptr;
    size_t n = 0;
    if (_dupenv_s(&folder, &n, "FLVIBED_NAV_OUT") || !folder)
        return;
    std::ofstream f(std::string(folder) + "\\" + name + ".txt");
    free(folder);
    f.precision(9);
    f << "# a navigation line laid by tests\\unit\\navway_test.cpp\n# over: its facts in place of the others'\ntravel.line_kind = 0\ntravel.view.fx = 0.46875\ntravel.view.fy = 0.833333\ntravel.view.cx = 0.5\ntravel.view.cy = 0.5\n";
    for (size_t i = 0; i < seen.at.size(); ++i)
    {
        const navway::Seen::P& q = seen.at[i];
        const std::pair<const char*, float> facts[] = {{"x", q.at[0]}, {"y", q.at[1]}, {"z", q.at[2]}, {"rx", q.right[0]}, {"ry", q.right[1]}, {"rz", q.right[2]}, {"bend", q.bend}};
        for (const auto& v : facts)
            f << "travel.line.points[" << i << "]." << v.first << " = " << v.second << "\n";
    }
}
