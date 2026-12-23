// FLvibed design bench - HUD 2's page views drawn again from recorded scenes (audit 296_ RF2): a scene (flpage/0,
// modules\hud\src\pages\page_scene.h, written by the game's `page scene`, pages\page_record.cpp) gives the page's real view
// (pages\<family>\<name>_view.cpp, the same source the DLL links) what the game gave it - ViewIn, its PageState, its model, the
// kit's pass as it stood (text size, alpha, offset, text floor, glyph family and look, the atlases' added characters, the
// marquees' table and a tape of their clock) - and level 1 compares what it draws with the game's slice of the pass (the list
// beside the scene): per layer every vertex (place within 0.01 px, colour, texture by name, its box-relative uv), the items the
// kit's recorder took (kind, box, size, text, cut, tag), the hit boxes. What the shell drew round the view and what the game
// draws through its holes are listed, never judged. An adapter of the bench (the contract of 267_ U2 is not built yet): it lays
// out and draws nothing of its own.
#pragma once
#include "ui/hud2_kit_fldl.h"

#include <memory>
#include <string>
#include <vector>

namespace benchpages
{
struct Verdict
{
    bool ok = false;                // the scene read and its view drew (else `lines` says why: FAILED)
    bool partial = false;           // the scene lacks a member its structs have now: compared, never judged equal (PARTIAL)
    bool old = false;               // its head names another schema id than this bench's: not drawn, never judged (OLD)
    std::string page;               // the page's id, with its mode ("market_m3")
    int differences = 0;            // vertices, items, hit boxes, the tape and the text size, each counted
    float maxMove = 0;              // the largest place difference met (px)
    bool exact = false;             // every vertex bit for bit
    std::vector<std::string> lines; // the differences (the first few of each kind) or the failure
    std::vector<std::string> holes; // what the bench does not draw, named
    std::vector<std::string> notes; // what the replay did beyond the record (named, never hidden)
};
// The bench's slice of the pass as the kit made it (the native drawer's input, classic\hud2_native.cpp: audit 341_): the view's
// vertices from the first it drew, each layer's texture described (the descriptions live in `textures`).
struct Slice
{
    fldl::Pass pass;
    std::vector<std::unique_ptr<fldl::Texture>> textures;
};
// Replays a scene's text against the game's list of it. `benchList` (null: none) gets the bench's own list, `slice` (null: none)
// its slice. The kit's source must be open (kitlist::Open).
void Replay(const std::string& sceneText, const std::string& gameListText, Verdict& out, std::string* benchList = nullptr,
            Slice* slice = nullptr);
// `flbench pages --install <game folder> [--out <folder>] [--brief] <scene.flpage.json | folder>...`: exit 0 every scene equal,
// 4 one differs, 5 one failed, 7 one is OLD (its head's schema ids are not this bench's: not judged), 6 nothing worse than a
// partial scene (as `flbench replay`). A folder is read with the folders under it. `flbench pages --schemas`: this bench's
// schema ids, one line per page ("schema <page> <model> <scene>").
int Main(int argc, char** argv);
} // namespace benchpages
