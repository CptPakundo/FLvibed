// FLvibed - the item card of the game's inventory and dealer windows is the selected row's, never one of the list before it changed
// (core\game\itemcard_rules.h; docs\game\bases.md "The item card after the list changed").
#pragma once

namespace itemcardhook
{
// At the first frame, every plugin loaded: where HD Edition's FLSharp (or another mod) has the lists by then, this stays off.
void Install();
} // namespace itemcardhook
