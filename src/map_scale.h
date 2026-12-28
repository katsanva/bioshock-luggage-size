#pragma once

#include "placement.h"

namespace bls {

constexpr char kMask = 'm';     // a loose party mask, whichever animal
constexpr char kGeneBank = 'g'; // a Gene Bank on its wall

// The scale a map gives one of its movable suitcases, masks or Gene Banks, whatever a saved game says now. `map` is the
// map's name, `mesh` the last letter of a debris_luggage mesh ('A' to 'E'), 'o' for suitcaseopen, 'c' for
// suitcaseclosed, kMask or kGeneBank, and `number` the one at the end of the actor's name.
float mapScale(const wchar_t* map, char mesh, int number);

// Whether the case covers a gap in the floor: smaller than the map made it, it falls through and out of the level.
bool coversGap(const wchar_t* map, char mesh, int number);

// The railing the case belongs against, for Case::edgeY. The three cases by the first Vita-Chamber touched it at full
// size and would stand in the way at a smaller one. One the player carried away, over a metre, stays where it is.
float railing(const wchar_t* map, char mesh, int number, Vec location);

} // namespace bls
