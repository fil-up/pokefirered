#include "global.h"
#include "pokemon.h"
#include "constants/battle_move_effects.h"
#include "constants/moves.h"
#include "quiz/move_rules.h"

// Returns TRUE if the move is a valid damage-only move for quiz battles.
// Strict criteria:
// - Not MOVE_NONE
// - Has power > 0 (excludes status moves)
// - Effect is EFFECT_HIT (pure damage, no secondary mechanics)
// - No secondary effect chance
//
// This intentionally excludes:
// - Status moves (power == 0)
// - Multi-hit moves (EFFECT_MULTI_HIT, EFFECT_DOUBLE_HIT)
// - Recoil moves (EFFECT_RECOIL, etc.)
// - Counter/Mirror moves
// - Multi-turn moves (EFFECT_RAZOR_WIND, EFFECT_SKULL_BASH, etc.)
// - Trapping moves (EFFECT_TRAP)
// - OHKO moves (EFFECT_OHKO)
// - Fixed damage moves (EFFECT_DRAGON_RAGE, EFFECT_SUPER_FANG, etc.)
// - Any move with secondary effect chance > 0
bool8 Quiz_IsDamageOnlyMove(u16 move)
{
    if (move == MOVE_NONE)
        return FALSE;
    
    if (gBattleMoves[move].power == 0)
        return FALSE;
    
    if (gBattleMoves[move].effect != EFFECT_HIT)
        return FALSE;
    
    if (gBattleMoves[move].secondaryEffectChance != 0)
        return FALSE;
    
    return TRUE;
}
