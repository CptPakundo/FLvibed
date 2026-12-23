// The items' pictures' look (h2_paint.h ItemPic): how a good's, a piece of equipment's or a supply's own picture is shown, the
// numbers of a file (modules\hud\data\looks\items.tsv), read by the one reader (h2_lookfile.h). The host puts them into the
// look it hands the frame (Look::item); none read: no picture is drawn, its place says the word it has instead, or nothing.
// Its .cpp also makes their tiles and draws them (Atlas::ItemUv, Painter::Item and ReadyItem, declared in h2_paint.h). Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_lookfile.h"
#include "h2_paint.h"

#include <string>

namespace h2
{
struct ItemLook
{
    std::string key, note;
    ItemPic pic;
};
// the look `key` of the file's text (empty: its first); false: refused, `why` says the line, `out` as it was
bool ReadLook(const std::string& text, const std::string& key, ItemLook& out, std::string& why, Drafts drafts = Drafts::Refused);
} // namespace h2
