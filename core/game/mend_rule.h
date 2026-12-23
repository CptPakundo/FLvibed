// FLvibed - the repair window's charge for one row, as NN_Repair::PopulateList 0x4B39B0 computes it (docs\game\bases.md
// "NN_Repair's rows and REPAIR"): the rule alone, no game memory, so the unit check (tests\unit\mend_rule_test.cpp) runs it on the
// inputs and the charges taken from the game's own window (tests\unit\fixtures\mend_window.tsv). dealers::Mends reads the inputs
// and calls it. Single-precision floats and a truncation toward zero (ftol 0x5B7EC0); the game's x87 keeps more bits between the
// multiplies, so a charge can differ by 1 credit at an exact boundary: the fixtures' rows are the guard
#pragma once

namespace mendrule
{
inline int Trunc(float v) { return static_cast<int>(v); } // ftol 0x5B7EC0: toward zero

// The hull: ftol((1 - health) x hit_pts x scale), 1 while damaged at 0; 0 undamaged
inline int Hull(float health, float hitPts, float scale)
{
    const int c = Trunc((1.0f - health) * hitPts * scale);
    return health != 1.0f && c == 0 ? 1 : c;
}
// A collision group: ftol((1 - health) x (float)(int) its hit points x scale), at least 1
inline int Group(float health, int hitPts, float scale)
{
    const int c = Trunc((1.0f - health) * static_cast<float>(hitPts) * scale);
    return c < 1 ? 1 : c;
}
// An item: ftol(float(ftol(ftol(price) x share) x (1 - health) x count)), at least 1 (share: the game's 0.3f at 0x5D51B4)
inline int Item(float price, float share, float health, int count)
{
    const int part = Trunc(static_cast<float>(Trunc(price)) * share);
    const float cost = static_cast<float>(part) * (1.0f - health) * static_cast<float>(count); // (stored as a float, then ftol)
    const int c = Trunc(cost);
    return c < 1 ? 1 : c;
}
} // namespace mendrule
