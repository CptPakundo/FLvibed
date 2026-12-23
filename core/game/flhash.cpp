// Freelancer's nickname hash (CreateId) in-tree, identical to Common.dll's export, with its lookup table.
#include "flhash.h"

namespace flhash
{
// Built once, on the first call of any thread (a function-local static's initialisation is thread-safe: worker threads hash
// too - the look worker's ship outlines, the round tables' load in space_rounds.cpp - and could make that first call while
// the game's thread does; a plain flag could be seen set before the table was written).
struct Lookup
{
    u32 t[256];
    Lookup()
    {
        for (u32 i = 0; i < 256; ++i)
        {
            u32 x = i;
            for (int b = 0; b < 8; ++b)
                x = (x & 1) ? (x >> 1) ^ (0xA001u << 14) : x >> 1;
            t[i] = x;
        }
    }
};
static const u32* Table()
{
    static const Lookup l;
    return l.t;
}

u32 CreateId(const char* nickname)
{
    const u32* t = Table();
    u32 h = 0;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(nickname); p && *p; ++p)
    {
        const u32 c = (*p >= 'A' && *p <= 'Z') ? *p + ('a' - 'A') : *p; // ASCII lower case, locale-free
        h = (h >> 8) ^ t[(h ^ c) & 0xFF];
    }
    h = (h >> 24) | ((h >> 8) & 0xFF00) | ((h << 8) & 0xFF0000) | (h << 24);
    return (h >> 2) | 0x80000000u;
}
} // namespace flhash
