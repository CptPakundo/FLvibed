// The live HUD editor's drafts (the window web\bench_places.js, web\bench_looks.js): the server's /api/places and /api/placeset
// (`flbench do places`, `flbench do placeset`), the one writer of a draft's look files (tools\bench\drafts\<name>\<part>.tsv,
// the layout's when no part is named). Its read-back is the one reader, `flbench core --places` (flight\places.h) and
// `--numbers <part>` (flight\looknumbers.h). A draft tried in the game, or saved as the approved look: looklive.h.
#pragma once
#include <map>
#include <string>
#include <vector>

namespace benchplaces
{
struct Answer
{
    int code = 200;   // the HTTP status
    std::string body; // JSON: the places or the part's numbers as read, or {"ok": false, "error": ...}
};
// /api/places (`set` false: the draft named by `draft`, the look file `part`; none: the layout's places) and /api/placeset
// (`set` true: the body's lines). `root` the FLvibed folder (its trailing backslash), `install` the game the reader takes
Answer Places(const std::string& root, const std::string& install, bool set, const std::string& draft, const std::string& part, const std::string& body);

bool Plain(const std::string& name); // a draft's or a look file's name: one folder's or file's, no path
// the look files a draft changes, each with its lines' count
std::map<std::string, size_t> Drafted(const std::string& root, const std::string& draft);
// which first cells make two lines of a row the same line, as the reader said them ("ids" in `flbench core`'s JSON); false: none
using Ids = std::map<std::string, size_t>;
bool IdsOf(const std::string& json, Ids& ids);
bool SameLine(const Ids& ids, const std::vector<std::string>& a, const std::vector<std::string>& b);
// what a draft's lines change of the approved file, a line each, in words. `older`: the approved line is not the one the draft was
// written over (the writer keeps that one as a comment before each line): what it was then, "" the same still
struct Change
{
    std::string what, from, to, older;
};
std::vector<Change> Changes(const std::string& draft, const std::string& approved, const Ids& ids);
} // namespace benchplaces
