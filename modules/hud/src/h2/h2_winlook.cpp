// The windows' look file (h2_winlook.h): its fields by the one reader (h2_lookfile.h), its key.
#include "h2_winlook.h"

#include "h2_elements.h"
#include "h2_lookfile.h"

namespace h2
{
namespace
{
namespace lf = lookfile;
constexpr lf::Field<WinLook> kSets[] = {
    lf::Number<&WinLook::name>("name", "u", kSmallest, lf::kSize),
    lf::Number<&WinLook::label>("label", "u", kSmallest, lf::kSize),
    lf::Number<&WinLook::tab>("tab", "u", kSmallest, lf::kSize),
    lf::Number<&WinLook::title>("title", "u", kSmallest, lf::kSize),
    lf::Number<&WinLook::cardName>("card_name", "u", kSmallest, lf::kSize),
    lf::Number<&WinLook::readMost>("read_most", "u", kSmallest, lf::kSize),
    lf::Number<&WinLook::line>("line", "", 1, 2), // (1: two lines' letters touch; 2: an empty line between)
    lf::Number<&WinLook::bigPic>("big_pic", "u", 0, lf::kSize),
    lf::Number<&WinLook::cellGap>("cell_gap", "px", 2, lf::kSize),
    lf::Number<&WinLook::cellEdge>("cell_edge", "px", 1, lf::kSize),
    lf::Number<&WinLook::cellPad>("cell_pad", "px", 4, lf::kSize),
    lf::Number<&WinLook::cellSide>("cell_side", "px", 6, lf::kSize),
    lf::Number<&WinLook::cellBar>("cell_bar", "px", 3, lf::kSize),
    lf::Number<&WinLook::inset>("inset", "u", 0, lf::kSize),
    lf::Number<&WinLook::between>("between", "u", 0, lf::kSize),
    lf::Number<&WinLook::under>("under", "u", 0, lf::kSize),
    lf::Number<&WinLook::foot>("foot", "u", 0, lf::kSize),
    lf::Number<&WinLook::barLane>("bar_lane", "u", 0, lf::kSize),
    lf::Number<&WinLook::cardPic>("card_pic", "u", 0, lf::kSize),
    lf::Number<&WinLook::cardHead>("card_head", "u", 0, lf::kSize),
    lf::Number<&WinLook::cardRule>("card_rule", "u", 0, lf::kSize),
    lf::Number<&WinLook::cardUnder>("card_under", "u", 0, lf::kSize),
    lf::Number<&WinLook::cardSaid>("card_said", "u", 0, lf::kSize),
    lf::Number<&WinLook::cardStat>("card_stat", "u", 0, lf::kSize),
    lf::Number<&WinLook::cardCol>("card_col", "u", 0, lf::kSize),
    lf::Number<&WinLook::cardChange>("card_change", "", 0, 1),
    lf::Number<&WinLook::popInset>("pop_inset", "u", 0, lf::kSize),
    lf::Number<&WinLook::popDim>("pop_dim", "", 0, 1),
    lf::Number<&WinLook::popBody>("pop_body", "", 0, 1),
    lf::Number<&WinLook::cellLine>("cell_line", "", 0, 1),
    lf::Number<&WinLook::cellGround>("cell_ground", "", 0, 1),
    lf::Number<&WinLook::handLine>("hand_line", "", 0, 1),
    lf::Number<&WinLook::plate>("plate", "", 0, 1),
    lf::Number<&WinLook::cellBed>("cell_bed", "", 0, 1),
    lf::Number<&WinLook::cardBand>("card_band", "", 0, 1),
    lf::Number<&WinLook::cardPurse>("card_purse", "", 0, 1),
    lf::Number<&WinLook::compareMark>("compare_mark", "", 0, 1),
    lf::Number<&WinLook::restVeil>("rest_veil", "", 0, 1),
    lf::Number<&WinLook::restWords>("rest_words", "", 0, 1),
    lf::Number<&WinLook::restDim>("rest_dim", "", 0, 1),
    lf::Number<&WinLook::handGrow>("hand_grow", "", 0, 0.4f), // (0.4: the other list at its even width's 0.6, a name's first word)
    lf::Number<&WinLook::handMs>("hand_ms", "ms", 0, 1000),
    lf::Number<&WinLook::dim>("dim", "", 0, 1),
    lf::Number<&WinLook::quiet>("quiet", "", 0, 1),
    lf::Number<&WinLook::row>("row", "", 0, 1),
    lf::Number<&WinLook::rest>("rest", "", 0, 1),
    lf::Number<&WinLook::restHead>("rest_head", "", 0, 1),
};
bool ReadSet(WinLook& k, const lf::Cells& c, std::string& why) { return lf::Set(kSets, k, c, 2, why); }
constexpr lf::Row<WinLook> kLookRows[] = {{"set", "set <key> <field> <value>", 4, 4, 3, ReadSet}};
} // namespace

bool ReadLook(const std::string& text, const std::string& key, WinLook& out, std::string& why, Drafts drafts)
{
    WinLook k;
    if (!lf::Read(text, key, kLookRows, k, why, drafts))
        return false;
    out = k;
    return true;
}

uint64_t LookKey(const WinLook& k)
{
    Hash h;
    h.Bytes(k.key.data(), k.key.size());
    lf::Stamp(h, kSets, k);
    return h.h;
}
} // namespace h2
