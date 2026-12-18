#include "global.h"
#include "battle.h"
#include "battle_anim.h"
#include "pokemon.h"
#include "characters.h"
#include "quiz/quiz.h"
#include "quiz/quiz_hooks.h"
#include "quiz/move_rules.h"
#include "quiz/gym_lock.h"
#include "fieldmap.h"
#include "constants/hold_effects.h"
#include "constants/battle_move_effects.h"
#include "constants/moves.h"

static EWRAM_DATA bool8 sShowExplanation = FALSE;

// Forward declarations
static void QuizHooks_FillEnemyMoves(void);
static void QuizHooks_ForceOpponentTarget(u16 move, u8 attacker);
static void QuizHooks_ClampMultiHitCounter(void);
static void QuizHooks_ValidateActiveBattlerMoves(void);
static u16 FindUnusedFillerMove(struct Pokemon *mon, u32 skipSlot);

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
    // For trainer battles, QuizHooks_OnWildBattleStart is never called,
    // so we need to initialize the quiz here.
    // For wild battles, QuizHooks_OnWildBattleStart was already called
    // and Quiz_IsActive() will be TRUE (if quiz initialized successfully).
    if ((gBattleTypeFlags & BATTLE_TYPE_TRAINER) && !Quiz_IsActive())
    {
        u16 species = GetMonData(&gEnemyParty[0], MON_DATA_SPECIES, NULL);
        if (species != SPECIES_NONE)
        {
            Quiz_ResetBattleState();
            Quiz_InitWildEncounter(species, 0, 0);
        }
    }
    
    // Ensure all player Pokemon have 4 moves for quiz answers
    QuizHooks_FillPartyMoves();
    
    // Ensure all enemy Pokemon have 4 moves for quiz answers
    QuizHooks_FillEnemyMoves();
}

// Helper to find a filler move not already in the moveset
static u16 FindUnusedFillerMove(struct Pokemon *mon, u32 skipSlot)
{
    u32 fillerIdx, k;
    
    for (fillerIdx = 0; fillerIdx < ARRAY_COUNT(sFillerMoves); fillerIdx++)
    {
        u16 fillerMove = sFillerMoves[fillerIdx];
        bool8 alreadyUsed = FALSE;
        
        for (k = 0; k < MAX_MON_MOVES; k++)
        {
            if (k == skipSlot)
                continue;
            if (GetMonData(mon, MON_DATA_MOVE1 + k, NULL) == fillerMove)
            {
                alreadyUsed = TRUE;
                break;
            }
        }
        
        if (!alreadyUsed)
            return fillerMove;
    }
    
    // Fallback to first filler if all are somehow used
    return sFillerMoves[0];
}

void QuizHooks_FillPartyMoves(void)
{
    u32 i, j;
    u16 move;
    u8 pp;

    if (gBattleTypeFlags & BATTLE_TYPE_SAFARI)
        return;
    
    // Validate and fix move slots for all player party Pokemon
    for (i = 0; i < PARTY_SIZE; i++)
    {
        if (GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL) == SPECIES_NONE)
            continue;
        
        for (j = 0; j < MAX_MON_MOVES; j++)
        {
            move = GetMonData(&gPlayerParty[i], MON_DATA_MOVE1 + j, NULL);
            
            // Replace any move that is not a valid damage-only move
            if (!Quiz_IsDamageOnlyMove(move))
            {
                u16 fillerMove = FindUnusedFillerMove(&gPlayerParty[i], j);
                SetMonData(&gPlayerParty[i], MON_DATA_MOVE1 + j, &fillerMove);
                pp = gBattleMoves[fillerMove].pp;
                SetMonData(&gPlayerParty[i], MON_DATA_PP1 + j, &pp);
            }
        }
    }
}

static void QuizHooks_FillEnemyMoves(void)
{
    u32 i, j;
    u16 move;
    u8 pp;

    if (gBattleTypeFlags & BATTLE_TYPE_SAFARI)
        return;
    
    // Validate and fix move slots for all enemy party Pokemon
    for (i = 0; i < PARTY_SIZE; i++)
    {
        if (GetMonData(&gEnemyParty[i], MON_DATA_SPECIES, NULL) == SPECIES_NONE)
            continue;
        
        for (j = 0; j < MAX_MON_MOVES; j++)
        {
            move = GetMonData(&gEnemyParty[i], MON_DATA_MOVE1 + j, NULL);
            
            // Replace any move that is not a valid damage-only move
            if (!Quiz_IsDamageOnlyMove(move))
            {
                u16 fillerMove = FindUnusedFillerMove(&gEnemyParty[i], j);
                SetMonData(&gEnemyParty[i], MON_DATA_MOVE1 + j, &fillerMove);
                pp = gBattleMoves[fillerMove].pp;
                SetMonData(&gEnemyParty[i], MON_DATA_PP1 + j, &pp);
            }
        }
    }
}

void QuizHooks_OnWildBattleStart(u16 species, u8 mapGroup, u8 mapNum)
{
    // Reset quiz state at the start of each new battle.
    // This must happen BEFORE Quiz_InitWildEncounter so that
    // battleInitialized is FALSE when we try to initialize.
    Quiz_ResetBattleState();
    Quiz_InitWildEncounter(species, mapGroup, mapNum);
}

// Re-validate the active player battler's moves before the command menu is displayed.
// This catches any edge cases where moves might have changed mid-battle.
static void QuizHooks_ValidateActiveBattlerMoves(void)
{
    u32 j;
    u16 move;
    u8 pp;
    u8 battlerPartyIdx;
    
    if (gBattleTypeFlags & BATTLE_TYPE_SAFARI)
        return;
    
    // Get the party index of the active player battler
    battlerPartyIdx = gBattlerPartyIndexes[B_POSITION_PLAYER_LEFT];
    if (battlerPartyIdx >= PARTY_SIZE)
        return;
    
    for (j = 0; j < MAX_MON_MOVES; j++)
    {
        move = GetMonData(&gPlayerParty[battlerPartyIdx], MON_DATA_MOVE1 + j, NULL);
        
        if (!Quiz_IsDamageOnlyMove(move))
        {
            u16 fillerMove = FindUnusedFillerMove(&gPlayerParty[battlerPartyIdx], j);
            SetMonData(&gPlayerParty[battlerPartyIdx], MON_DATA_MOVE1 + j, &fillerMove);
            pp = gBattleMoves[fillerMove].pp;
            SetMonData(&gPlayerParty[battlerPartyIdx], MON_DATA_PP1 + j, &pp);
            
            // Also update the battle mon's moves so the menu reflects the change
            gBattleMons[B_POSITION_PLAYER_LEFT].moves[j] = fillerMove;
            gBattleMons[B_POSITION_PLAYER_LEFT].pp[j] = pp;
        }
    }
}

void QuizHooks_OnCommandMenuShown(void)
{
    // Re-validate moves before showing the command menu
    QuizHooks_ValidateActiveBattlerMoves();
    
    // Check if the opponent Pokemon changed (e.g., trainer sent out a new one)
    // and re-initialize quiz state if needed
    if (gBattleTypeFlags & BATTLE_TYPE_TRAINER)
    {
        u8 opponentBattler = GetBattlerAtPosition(B_POSITION_OPPONENT_LEFT);
        u16 species = gBattleMons[opponentBattler].species;
        
        if (species != SPECIES_NONE)
        {
            // Quiz_InitWildEncounter checks speciesChanged internally
            // and will re-initialize if a new Pokemon is active
            Quiz_InitWildEncounter(species, 0, 0);
        }
    }
    
    Quiz_OnCommandMenuShown();
}

void QuizHooks_OnMoveSelectionShown(u8 moveSlot, u16 moveId)
{
    // Called when move selection first appears
    // Set mode so R-button scrolls display to the correct window
    Quiz_SetMoveSelectionMode();
    
    // Show initial answer prompt
    Quiz_OnMoveCursorChanged(moveSlot, moveId);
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
    bool8 isPlayerAttacking;
    bool8 isEnemyAttacking;

    if (!QuizHooks_IsQuizBattle())
        return FALSE;

    QuizHooks_ForceOpponentTarget(gCurrentMove, attacker);
    QuizHooks_ClampMultiHitCounter();
    gCritMultiplier = 1;
    gMoveResultFlags &= ~(MOVE_RESULT_SUPER_EFFECTIVE | MOVE_RESULT_NOT_VERY_EFFECTIVE
        | MOVE_RESULT_DOESNT_AFFECT_FOE);

    result = Quiz_GetTurnResult();
    
    // Determine who is attacking based on battler positions
    isPlayerAttacking = (GetBattlerSide(attacker) == B_SIDE_PLAYER);
    isEnemyAttacking = (GetBattlerSide(attacker) == B_SIDE_OPPONENT);

    if (isPlayerAttacking)
    {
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
            // Unhandled player case - use no damage as safe default
            *damage = 0;
            return TRUE;
        }
    }
    
    if (isEnemyAttacking)
    {
        // Enemy attack - only deal damage if player answered wrong
        if (result == QUIZ_TURN_WRONG || result == QUIZ_TURN_GYM_WRONG || result == QUIZ_TURN_CAPTURE_FAIL)
        {
            // Wrong answer - half player max HP (per BATTLE_SPEC.md)
            // Formula: ceil(playerMaxHP / 2) = (maxHP + 1) / 2
            // This guarantees 2 wrong answers = faint
            *damage = (gBattleMons[target].maxHP + 1) / 2;
            if (*damage < 1)
                *damage = 1;
        }
        else
        {
            // Correct answer or ongoing quiz - no enemy damage
            *damage = 0;
        }
        return TRUE;
    }

    // Fallback - should not reach here in singles battles
    return FALSE;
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

bool8 QuizHooks_ShouldSkipRandomDamage(void)
{
    // Skip random damage variance (85-100% multiplier) for quiz battles
    // Quiz damage should always be exact (half max HP for wrong answers)
    return QuizHooks_IsQuizBattle();
}

bool8 QuizHooks_IsQuizBattle(void)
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

void QuizHooks_ShowExplanationOnFaint(void)
{
    Quiz_ShowPendingExplanation();
}

void QuizHooks_ShowPendingExplanation(void)
{
    Quiz_ShowPendingExplanation();
}

bool8 QuizHooks_OnScrollPressed(void)
{
    return Quiz_ScrollNextPage();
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

// ============================================
// Gym challenge hooks (lock-in, no healing)
// ============================================

bool8 QuizHooks_TryBlockWarp(s8 warpEventId)
{
    if (warpEventId < 0)
        return FALSE;
    return QuizGym_TryBlockExitWarp(&gMapHeader.events->warps[warpEventId]);
}

bool8 QuizHooks_TryConfirmDoorWarp(s8 warpEventId)
{
    if (warpEventId < 0)
        return FALSE;
    return QuizGym_TryConfirmEntryWarp(&gMapHeader.events->warps[warpEventId]);
}

bool8 QuizHooks_IsHealingBlocked(void)
{
    return QuizGym_IsPlayerLockedIn();
}

static const u8 sText_NoHealingInGym[] = _("No healing in a GYM challenge!\nBeat the GYM LEADER first.{PAUSE_UNTIL_PRESS}");

const u8 *QuizHooks_GetHealingBlockedText(void)
{
    return sText_NoHealingInGym;
}

// Held items that restore HP do nothing while the player is locked in a gym.
u8 QuizHooks_FilterHoldEffect(u8 holdEffect)
{
    if (!QuizGym_IsPlayerLockedIn())
        return holdEffect;

    switch (holdEffect)
    {
    case HOLD_EFFECT_RESTORE_HP:
    case HOLD_EFFECT_LEFTOVERS:
    case HOLD_EFFECT_SHELL_BELL:
    case HOLD_EFFECT_CONFUSE_SPICY:
    case HOLD_EFFECT_CONFUSE_DRY:
    case HOLD_EFFECT_CONFUSE_SWEET:
    case HOLD_EFFECT_CONFUSE_BITTER:
    case HOLD_EFFECT_CONFUSE_SOUR:
        return HOLD_EFFECT_NONE;
    default:
        return holdEffect;
    }
}
