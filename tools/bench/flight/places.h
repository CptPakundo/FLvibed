// The flight HUD's places as read, for the live HUD editor (WP2 step 5): `flbench core --places` prints them instead of a
// picture, and the server's /api/places and /api/placeset hand them to the window (serve.cpp). The layout of the scene (the
// shipped file, a draft's lines over it when --draft names one) beside the approved one (the same file and look, no draft),
// each element with its home, parent, margins, width, rows and flags, the order and the keep, and the file's words, ranges and
// rules (h2_elements.h HomeWord, LayoutRule; ReadsOf: what each home reads, "reads"; LayoutRowName: the cells that make a
// line the same line, "ids" - the server's writer, placeset.cpp, and the window take them from here, never a copy): one JSON
// object, text out, no struct of the renderer crosses.
#pragma once
#include "scene.h"

#include <string>

namespace flight
{
bool PlacesJson(const Scene& s, std::string& json, std::string& why);
} // namespace flight
