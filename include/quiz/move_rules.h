#ifndef GUARD_QUIZ_MOVE_RULES_H
#define GUARD_QUIZ_MOVE_RULES_H

#include "global.h"

// Returns TRUE if the move is a valid damage-only move for quiz battles.
// A valid move must:
// - Not be MOVE_NONE
// - Have power > 0
// - Have effect == EFFECT_HIT (no secondary effects, no multi-turn, etc.)
// - Have secondaryEffectChance == 0
bool8 Quiz_IsDamageOnlyMove(u16 move);

#endif // GUARD_QUIZ_MOVE_RULES_H
