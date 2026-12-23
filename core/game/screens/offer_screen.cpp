// Who makes the bar's offer: offer_screen.h.
#include "offer_screen.h"

#include "game/baseinfo.h"
#include "ui/gamecard.h"

namespace offerscreen
{
Giver Who()
{
    // the conversation partner (+0x36C); the player's own character talks too. Not told by a faction: Jun'ko Zane has none
    Giver g;
    for (void* o : gamecard::Characters())
    {
        baseinfo::Card c;
        if (!baseinfo::CharacterTalking(o) || baseinfo::CharacterIsPlayer(o) || !baseinfo::CharacterCard(o, c))
            continue;
        g.faction = c.faction, g.name = c.name, g.attitude = c.attitude;
        break;
    }
    return g;
}
} // namespace offerscreen
