#include "global.h"
#include "battle.h"
#include "pokemon.h"
#include "characters.h"
#include "quiz/quiz.h"
#include "quiz/quiz_hooks.h"
#include "constants/battle_move_effects.h"
#include "constants/moves.h"

static EWRAM_DATA bool8 sShowExplanation = FALSE;

// Forward declaration
static void QuizHooks_FillEnemyMoves(void);
static bool8 QuizHooks_IsQuizBattle(void);
static void QuizHooks_ForceOpponentTarget(u16 move, u8 attacker);
static void QuizHooks_ClampMultiHitCounter(void);

// Filler moves to ensure all Pokemon have 4 moves for quiz answers
// These are simple, low-power, no-priority, no-secondary-effect moves
static const u16 sFillerMoves[] = {
    MOVE_TACKLE,      // Normal physical (35 power)
    MOVE_SCRATCH,     // Normal physical (40 power)
    MOVE_POUND,       // Normal physical (40 power)
    MOVE_CUT          // Normal physical (50 power, no priority)
};

void QuizHooks_OnBattleInit(void)
{
    // Reset quiz state at the start of each new battle
    Quiz_ResetBattleState();
    
    // Ensure all player Pokemon have 4 moves for quiz answers
    QuizHooks_FillPartyMoves();
    
    // Ensure all enemy Pokemon have 4 moves for quiz answers
    QuizHooks_FillEnemyMoves();
}

void QuizHooks_FillPartyMoves(void)
{
    u32 i, j, fillerIdx;
    u16 move;
    u8 pp;

    if (gBattleTypeFlags & BATTLE_TYPE_SAFARI)
        return;
    
    // Fill empty move slots for all player party Pokemon
    for (i = 0; i < PARTY_SIZE; i++)
    {
        if (GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL) == SPECIES_NONE)
            continue;
        
        fillerIdx = 0;
        for (j = 0; j < MAX_MON_MOVES; j++)
        {
            move = GetMonData(&gPlayerParty[i], MON_DATA_MOVE1 + j, NULL);
            // Only fill empty slots; keep existing moves as-is.
            if (move != MOVE_NONE)
                continue;

            // Find a filler move not already known
            while (fillerIdx < ARRAY_COUNT(sFillerMoves))
            {
                u16 fillerMove = sFillerMoves[fillerIdx];
                bool8 alreadyKnown = FALSE;
                u32 k;
                
                for (k = 0; k < j; k++)
                {
                    if (GetMonData(&gPlayerParty[i], MON_DATA_MOVE1 + k, NULL) == fillerMove)
                    {
                        alreadyKnown = TRUE;
                        break;
                    }
                }
                
                if (!alreadyKnown)
                {
                    SetMonData(&gPlayerParty[i], MON_DATA_MOVE1 + j, &fillerMove);
                    pp = gBattleMoves[fillerMove].pp;
                    SetMonData(&gPlayerParty[i], MON_DATA_PP1 + j, &pp);
                    break;
                }
                fillerIdx++;
            }
            fillerIdx++;
        }
    }
}

static void QuizHooks_FillEnemyMoves(void)
{
    u32 i, j, fillerIdx;
    u16 move;
    u8 pp;

    if (gBattleTypeFlags & BATTLE_TYPE_SAFARI)
        return;
    
    // Fill empty move slots for all enemy party Pokemon
    for (i = 0; i < PARTY_SIZE; i++)
    {
        if (GetMonData(&gEnemyParty[i], MON_DATA_SPECIES, NULL) == SPECIES_NONE)
            continue;
        
        fillerIdx = 0;
        for (j = 0; j < MAX_MON_MOVES; j++)
        {
            move = GetMonData(&gEnemyParty[i], MON_DATA_MOVE1 + j, NULL);
            // Only fill empty slots; keep existing moves as-is.
            if (move != MOVE_NONE)
                continue;

            // Find a filler move not already known
            while (fillerIdx < ARRAY_COUNT(sFillerMoves))
            {
                u16 fillerMove = sFillerMoves[fillerIdx];
                bool8 alreadyKnown = FALSE;
                u32 k;
                
                for (k = 0; k < j; k++)
                {
                    if (GetMonData(&gEnemyParty[i], MON_DATA_MOVE1 + k, NULL) == fillerMove)
                    {
                        alreadyKnown = TRUE;
                        break;
                    }
                }
                
                if (!alreadyKnown)
                {
                    SetMonData(&gEnemyParty[i], MON_DATA_MOVE1 + j, &fillerMove);
                    pp = gBattleMoves[fillerMove].pp;
                    SetMonData(&gEnemyParty[i], MON_DATA_PP1 + j, &pp);
                    break;
                }
                fillerIdx++;
            }
            fillerIdx++;
        }
    }
}

void QuizHooks_OnWildBattleStart(u16 species, u8 mapGroup, u8 mapNum)
{
    Quiz_InitWildEncounter(species, mapGroup, mapNum);
}

void QuizHooks_OnCommandMenuShown(void)
{
    Quiz_OnCommandMenuShown();
}

void QuizHooks_OnMoveCursorChanged(u8 moveSlot, u16 moveId)
{
    Quiz_OnMoveCursorChanged(moveSlot, moveId);
}

void QuizHooks_OnMoveConfirmed(u8 moveSlot, u16 moveId)
{
    Quiz_OnMoveConfirmed(moveSlot, moveId);
}

bool8 QuizHooks_ShouldForcePlayerFirst(void)
{
    return QuizHooks_IsQuizBattle();
}

bool8 QuizHooks_ApplyDamageOverride(s32 *damage, u8 attacker, u8 target)
{
    enum QuizTurnResult result;
    u8 playerBattler;

    if (!QuizHooks_IsQuizBattle())
        return FALSE;

    QuizHooks_ForceOpponentTarget(gCurrentMove, attacker);
    QuizHooks_ClampMultiHitCounter();
    gCritMultiplier = 1;
    gMoveResultFlags &= ~(MOVE_RESULT_SUPER_EFFECTIVE | MOVE_RESULT_NOT_VERY_EFFECTIVE
        | MOVE_RESULT_DOESNT_AFFECT_FOE | MOVE_RESULT_CRITICAL);

    if ((GET_BATTLER_POSITION(attacker) & BIT_SIDE) == B_SIDE_PLAYER)
    {
        result = Quiz_GetTurnResult();
        
        switch (result)
        {
        case QUIZ_TURN_CAPTURE_SUCCESS:
            // Perfect capture run - don't faint, keep alive for capture animation
            *damage = 0;
            return TRUE;
            
        case QUIZ_TURN_CAPTURE_FAIL:
            // Wrong answer during capture - no damage, will flee
            *damage = 0;
            return TRUE;
            
        case QUIZ_TURN_GYM_ALL_CORRECT:
            // All gym questions answered correctly - instant KO
            *damage = 1000;
            return TRUE;
            
        case QUIZ_TURN_GYM_CORRECT:
            // Gym mode: correct but more questions remain - no damage yet
            *damage = 0;
            return TRUE;
            
        case QUIZ_TURN_GYM_WRONG:
            // Gym mode: wrong answer - attack fails, no damage
            *damage = 0;
            return TRUE;
            
        case QUIZ_TURN_CORRECT:
            if (Quiz_IsCaptureMode())
            {
                // Correct during capture but more questions remain - no damage
                *damage = 0;
                return TRUE;
            }
            else
            {
                // Learning mode correct - instant KO
                *damage = 1000;
                return TRUE;
            }
            
        case QUIZ_TURN_WRONG:
            // Learning mode wrong - minimal damage
            *damage = 0;
            return TRUE;
            
        default:
            return FALSE;
        }
    }

    // Enemy attack - half player HP
    playerBattler = B_POSITION_PLAYER_LEFT;
    *damage = (gBattleMons[playerBattler].hp + 1) / 2;
    if (*damage < 1)
        *damage = 1;
    (void)target;
    return TRUE;
}

u8 QuizHooks_GetMoveEffectOverride(u16 move, u8 effect)
{
    enum QuizTurnResult result;
    
    (void)move;
    (void)effect;
    
    result = Quiz_GetTurnResult();
    
    // Wrong answers (learning, capture, or gym mode) - use Splash (does nothing)
    if (result == QUIZ_TURN_WRONG || result == QUIZ_TURN_CAPTURE_FAIL || result == QUIZ_TURN_GYM_WRONG)
    {
        return EFFECT_SPLASH;
    }
    
    // Correct during capture but more questions remain - use Splash (no damage yet)
    if (result == QUIZ_TURN_CORRECT && Quiz_IsCaptureMode())
    {
        return EFFECT_SPLASH;
    }
    
    // Gym mode: correct but more questions remain - use Splash (no damage yet)
    if (result == QUIZ_TURN_GYM_CORRECT)
    {
        return EFFECT_SPLASH;
    }
    
    // Correct answer (learning mode), capture success, or gym all correct - use Dragon Rage for fixed damage
    // The damage override will set the actual damage value
    return EFFECT_DRAGON_RAGE;
}

bool8 QuizHooks_ShouldAlwaysHit(void)
{
    return QuizHooks_IsQuizBattle();
}

bool8 QuizHooks_ShouldInfinitePp(void)
{
    return QuizHooks_IsQuizBattle();
}

bool8 QuizHooks_ShouldDisableSecondaryEffects(void)
{
    // Disable all secondary effects (flinching, status, stat changes, HP drain)
    // when quiz is active to keep battles simple and predictable
    return QuizHooks_IsQuizBattle();
}

bool8 QuizHooks_ShouldIgnoreTypeImmunity(void)
{
    // Ignore type immunities (Ghost/Normal, Ground/Electric, etc.)
    // and ability-based immunities (Levitate, Wonder Guard)
    // when quiz is active to ensure all moves connect
    return QuizHooks_IsQuizBattle();
}

static bool8 QuizHooks_IsQuizBattle(void)
{
    // Quiz rules apply only when the quiz is active and never in Safari battles.
    return Quiz_IsActive() && !(gBattleTypeFlags & BATTLE_TYPE_SAFARI);
}

static void QuizHooks_ForceOpponentTarget(u16 move, u8 attacker)
{
    u8 moveTarget;

    if (move == MOVE_NONE)
        return;

    moveTarget = gBattleMoves[move].target;
    if (moveTarget == MOVE_TARGET_USER
        || moveTarget == MOVE_TARGET_USER_OR_SELECTED
        || moveTarget == MOVE_TARGET_OPPONENTS_FIELD
        || moveTarget == MOVE_TARGET_FOES_AND_ALLY
        || moveTarget == MOVE_TARGET_BOTH
        || moveTarget == MOVE_TARGET_DEPENDS
        || moveTarget == MOVE_TARGET_RANDOM)
    {
        gBattlerTarget = GetDefaultMoveTarget(attacker);
    }
}

static void QuizHooks_ClampMultiHitCounter(void)
{
    if (gMultiHitCounter > 1)
        gMultiHitCounter = 1;

    if (gMultiHitCounter == 0 && gCurrentMove != MOVE_NONE
        && gBattleMoves[gCurrentMove].effect == EFFECT_MULTI_HIT)
    {
        gMultiHitCounter = 1;
    }
}

bool8 QuizHooks_ShouldForceFlee(void)
{
    return Quiz_GetTurnResult() == QUIZ_TURN_CAPTURE_FAIL;
}

bool8 QuizHooks_ShouldContinueCaptureQuiz(void)
{
    // Continue capture quiz if we got a correct answer but more questions remain
    return Quiz_IsCaptureMode() && Quiz_GetTurnResult() == QUIZ_TURN_CORRECT;
}

bool8 QuizHooks_ShouldContinueGymQuiz(void)
{
    // Continue trainer multi-question quiz if we got a correct answer but more questions remain
    return Quiz_IsGymLeaderMode() && Quiz_GetTurnResult() == QUIZ_TURN_GYM_CORRECT;
}

bool8 QuizHooks_ShouldTriggerCapture(void)
{
    // Trigger capture animation when all capture quiz questions answered correctly
    return Quiz_GetTurnResult() == QUIZ_TURN_CAPTURE_SUCCESS;
}

void QuizHooks_AdvanceGymQuestion(void)
{
    // Advance to next gym question
    Quiz_AdvanceToNextGymQuestion();
}

void QuizHooks_OnBattleWon(void)
{
    // If this was a capture success, add the Pokémon to party
    if (Quiz_GetTurnResult() == QUIZ_TURN_CAPTURE_SUCCESS)
    {
        Quiz_AddCapturedPokemon();
    }
}

// ============================================
// UI Hooks for Explanation Display
// ============================================

bool8 QuizHooks_ShouldShowExplanation(void)
{
    const u8 *explanation;
    
    // Show explanation after correct answer in learning mode (not capture mode)
    if (Quiz_GetTurnResult() == QUIZ_TURN_CORRECT && !Quiz_IsCaptureMode())
    {
        explanation = Quiz_GetCurrentExplanation();
        if (explanation != NULL && explanation[0] != EOS)
        {
            sShowExplanation = TRUE;
            return TRUE;
        }
    }
    return FALSE;
}

const u8 *QuizHooks_GetExplanationText(void)
{
    return Quiz_GetCurrentExplanation();
}

void QuizHooks_ClearExplanationFlag(void)
{
    sShowExplanation = FALSE;
}

bool8 QuizHooks_IsWaitingForExplanation(void)
{
    return Quiz_IsWaitingForExplanation();
}

void QuizHooks_AcknowledgeExplanation(void)
{
    Quiz_AcknowledgeExplanation();
}

void QuizHooks_GetProgress(u8 *current, u8 *total)
{
    Quiz_GetProgress(current, total);
}

void QuizHooks_GetMasteryProgress(u8 *mastered, u8 *total)
{
    Quiz_GetMasteryProgress(mastered, total);
}

u8 QuizHooks_GetEncounterType(void)
{
    return Quiz_GetEncounterType();
}
