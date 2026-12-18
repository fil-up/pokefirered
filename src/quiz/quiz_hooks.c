#include "global.h"
#include "battle.h"
#include "battle_anim.h"
#include "util.h"
#include "random.h"
#include "pokemon.h"
#include "characters.h"
#include "quiz/quiz.h"
#include "quiz/quiz_hooks.h"
#include "quiz/move_rules.h"
#include "quiz/gym_lock.h"
#include "quiz/quiz_timer.h"
#include "battle_scripts.h"
#include "fieldmap.h"
#include "constants/hold_effects.h"
#include "constants/battle_move_effects.h"
#include "constants/moves.h"
#include "constants/items.h"
#include "constants/pokemon.h"

static EWRAM_DATA bool8 sShowExplanation = FALSE;
// Party slot (+1) of the Pokemon that just answered wrong and is owed a hit
// from the foe this turn. 0 = no hit owed.
static EWRAM_DATA u8 sFoeHitOwedTo = 0;

// Forward declarations
static void QuizHooks_ForceOpponentTarget(u16 move, u8 attacker);
static void QuizHooks_ClampMultiHitCounter(void);
static void QuizHooks_SyncAnswerMoves(u8 battler);

// Last-resort moves for an empty answer slot, used only when the species'
// own level-up list has nothing left to offer.
static const u16 sFillerMoves[] = {
    MOVE_TACKLE,
    MOVE_SCRATCH,
    MOVE_POUND,
    MOVE_CUT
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

    // Party moves are no longer touched: Pokemon keep the moves they learn.
    // Empty answer slots are filled in the battle copy only, each time the
    // command menu opens (see QuizHooks_SyncAnswerMoves).
}

void QuizHooks_OnWildBattleStart(u16 species, u8 mapGroup, u8 mapNum)
{
    // Reset quiz state at the start of each new battle.
    // This must happen BEFORE Quiz_InitWildEncounter so that
    // battleInitialized is FALSE when we try to initialize.
    Quiz_ResetBattleState();
    Quiz_InitWildEncounter(species, mapGroup, mapNum);
}

static bool8 BattlerHasMove(u8 battler, u16 move)
{
    u8 i;

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (gBattleMons[battler].moves[i] == move)
            return TRUE;
    }
    return FALSE;
}

// The four move slots are the four answers, so every slot needs a move.
// Real moves are copied from the party Pokemon as they are. Empty slots are
// filled in the battle copy only (the party Pokemon is never changed): first
// with other moves from the species' level-up list, then with plain fillers.
// Runs every time the command menu opens, so a move learned mid-battle shows
// up on the next turn.
static void QuizHooks_SyncAnswerMoves(u8 battler)
{
    struct Pokemon *mon;
    const u16 *learnset;
    u16 move;
    u8 i, j, pp;

    if (gBattleTypeFlags & BATTLE_TYPE_SAFARI)
        return;
    if (battler >= gBattlersCount || GetBattlerSide(battler) != B_SIDE_PLAYER)
        return;
    if (gBattlerPartyIndexes[battler] >= PARTY_SIZE)
        return;

    mon = &gPlayerParty[gBattlerPartyIndexes[battler]];
    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        move = GetMonData(mon, MON_DATA_MOVE1 + i, NULL);
        gBattleMons[battler].moves[i] = move;
        if (move != MOVE_NONE)
        {
            // PP is never spent in a quiz battle; an empty move must still be selectable
            pp = GetMonData(mon, MON_DATA_PP1 + i, NULL);
            gBattleMons[battler].pp[i] = (pp != 0) ? pp : 1;
        }
    }

    learnset = gLevelUpLearnsets[gBattleMons[battler].species];
    j = 0;
    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (gBattleMons[battler].moves[i] != MOVE_NONE)
            continue;

        move = MOVE_NONE;
        while (learnset[j] != LEVEL_UP_END)
        {
            u16 candidate = learnset[j++] & LEVEL_UP_MOVE_ID;

            if (candidate != MOVE_NONE && !BattlerHasMove(battler, candidate))
            {
                move = candidate;
                break;
            }
        }
        if (move == MOVE_NONE)
        {
            u8 k;

            move = sFillerMoves[0];
            for (k = 0; k < ARRAY_COUNT(sFillerMoves); k++)
            {
                if (!BattlerHasMove(battler, sFillerMoves[k]))
                {
                    move = sFillerMoves[k];
                    break;
                }
            }
        }
        gBattleMons[battler].moves[i] = move;
        gBattleMons[battler].pp[i] = gBattleMoves[move].pp;
    }
}

void QuizHooks_OnCommandMenuShown(void)
{
    // Make sure all four answer slots hold a move
    QuizHooks_SyncAnswerMoves(gActiveBattler);
    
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

// Legacy (pre Step 3b): damage override for moves that run their own script.
// In a quiz battle every move script is now replaced by
// QuizHooks_OverrideMoveScript, so this only acts as a safety net.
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
    // Quiz rules apply only when the quiz is active, and never in Safari
    // battles or the scripted tutorial battles.
    return Quiz_IsActive()
        && !(gBattleTypeFlags & (BATTLE_TYPE_SAFARI | BATTLE_TYPE_OLD_MAN_TUTORIAL | BATTLE_TYPE_POKEDUDE));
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

// ============================================
// Quiz turns: real moves, quiz outcomes (Step 3b)
// ============================================

// Moves that play as two animations in the real game (charge, then strike).
static bool8 IsTwoTurnMove(u16 move)
{
    switch (gBattleMoves[move].effect)
    {
    case EFFECT_SEMI_INVULNERABLE: // Fly, Dig, Dive, Bounce
    case EFFECT_RAZOR_WIND:
    case EFFECT_SKY_ATTACK:
    case EFFECT_SKULL_BASH:
    case EFFECT_SOLAR_BEAM:
    case EFFECT_BIDE:
        return TRUE;
    default:
        return FALSE;
    }
}

// A few animations leave a Pokemon off screen, hidden or reshaped because the
// real move ends the battle or swaps the sprite. Those borrow another move's
// animation; the name on screen is still the real move.
u16 QuizHooks_GetAnimMove(u16 move)
{
    if (!QuizHooks_IsQuizBattle())
        return move;

    switch (move)
    {
    case MOVE_ROAR:
        return MOVE_GROWL;
    case MOVE_WHIRLWIND:
        return MOVE_GUST;
    case MOVE_TELEPORT:
        return MOVE_CONFUSION;
    case MOVE_TRANSFORM:
        return MOVE_POUND;
    case MOVE_SUBSTITUTE:
        return MOVE_TACKLE;
    case MOVE_MEMENTO:
        return MOVE_NIGHT_SHADE;
    case MOVE_BATON_PASS:
        return MOVE_SWIFT;
    default:
        return move;
    }
}

// How much HP the foe should have left after this correct answer. The foe's
// HP bar doubles as the progress bar: with 3 questions to go it drops by a
// third each time. A capture always leaves it standing for the ball.
static u16 GetFoeHpAfterHit(u8 target, enum QuizTurnResult result)
{
    u8 done, total;
    u32 remaining;

    if (result == QUIZ_TURN_GYM_ALL_CORRECT)
        return 0;

    Quiz_GetHitProgress(&done, &total);
    if (result == QUIZ_TURN_CORRECT && !Quiz_IsCaptureMode() && done >= total)
        return 0;
    if (done > total)
        done = total;
    remaining = (u32)gBattleMons[target].maxHP * (total - done) / total;
    if (remaining == 0)
        remaining = 1;
    return remaining;
}

// The foe's turn. It only attacks after a wrong answer: its own move plays
// with its real animation and takes an eighth of the player's max HP. If the
// Pokemon that answered is gone (fainted from the confusion hit, or the wild
// Pokemon is about to flee), the foe does nothing.
// The foe's hit should look like an attack, so a status move (or a move that
// would knock the foe itself out) is swapped for one of its damaging moves,
// or for TACKLE when it knows none.
static u16 PickFoeAttackMove(u16 move)
{
    u16 candidates[MAX_MON_MOVES];
    u16 candidate;
    u8 count = 0;
    s32 i;

    if (gBattleMoves[move].power != 0 && gBattleMoves[move].effect != EFFECT_EXPLOSION)
        return move;

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        candidate = gBattleMons[gBattlerAttacker].moves[i];
        if (candidate != MOVE_NONE
         && gBattleMoves[candidate].power != 0
         && gBattleMoves[candidate].effect != EFFECT_EXPLOSION)
            candidates[count++] = candidate;
    }

    if (count == 0)
        return MOVE_TACKLE;
    return candidates[Random() % count];
}

// Wrong answers in a row in a multi-question trainer fight: the trainer heals
// its Pokemon, but only when there is progress to wipe out.
static bool8 ShouldFoeUseFullRestore(void)
{
    if (QUIZ_FULL_RESTORE_WRONG_STREAK == 0)
        return FALSE;
    if (!(gBattleTypeFlags & BATTLE_TYPE_TRAINER) || !Quiz_IsGymLeaderMode())
        return FALSE;
    if (Quiz_GetWrongStreak() < QUIZ_FULL_RESTORE_WRONG_STREAK)
        return FALSE;
    if (gBattleMons[gBattlerAttacker].hp == 0
     || gBattleMons[gBattlerAttacker].hp >= gBattleMons[gBattlerAttacker].maxHP)
        return FALSE;
    return TRUE;
}

static void OverrideFoeMoveScript(void)
{
    u8 target = GetDefaultMoveTarget(gBattlerAttacker);
    u8 owedTo = sFoeHitOwedTo;

    sFoeHitOwedTo = 0;
    gBattlescriptCurrInstr = BattleScript_QuizSkipTurn;

    if (owedTo == 0)
        return;

    if (ShouldFoeUseFullRestore())
    {
        // The item takes the foe's turn, as it would in a normal battle
        gLastUsedItem = ITEM_FULL_RESTORE;
        gBattleScripting.battler = gBattlerAttacker;  // named in "...restored health!"
        gMoveResultFlags = 0;
        gBattleMoveDamage = (s32)gBattleMons[gBattlerAttacker].hp - gBattleMons[gBattlerAttacker].maxHP;
        Quiz_ResetCurrentPokemonProgress();
        gBattlescriptCurrInstr = BattleScript_QuizFoeFullRestore;
        return;
    }

    if (gCurrentMove == MOVE_NONE)
        return;
    if (target >= gBattlersCount || GetBattlerSide(target) != B_SIDE_PLAYER)
        return;
    if ((gAbsentBattlerFlags & gBitTable[target]) || gBattleMons[target].hp == 0)
        return;
    if (gBattlerPartyIndexes[target] != owedTo - 1)
        return;

    gCurrentMove = gChosenMove = PickFoeAttackMove(gCurrentMove);
    gBattlerTarget = target;
    gMoveResultFlags = 0;
    gCritMultiplier = 1;
    gBattleScripting.animTurn = 0;
    gBattleScripting.animTargetsHit = 0;
    gBattleMoveDamage = gBattleMons[target].maxHP / QUIZ_FOE_HIT_HP_DIVISOR;
    if (gBattleMoveDamage < 1)
        gBattleMoveDamage = 1;
    if (IsTwoTurnMove(gCurrentMove))
        gBattlescriptCurrInstr = BattleScript_QuizAttackTwoTurn;
    else
        gBattlescriptCurrInstr = BattleScript_QuizAttack;
}

// Called at the end of HandleAction_UseMove, after the engine has picked the
// script for the chosen move. In a quiz battle that script is swapped for one
// of the quiz scripts, so no move ever runs its own effect:
//   correct answer -> the chosen move's name and animation, quiz-sized hit
//   wrong answer   -> "is confused!", hurts itself for an eighth of max HP,
//                     then the foe's move lands for another eighth
//   out of time    -> STRUGGLE, and the recoil takes the last HP
//   the foe        -> attacks only after a wrong answer (see above)
void QuizHooks_OverrideMoveScript(void)
{
    enum QuizTurnResult result;
    u16 hp, remaining;
    u8 hitFlags;

    if (!QuizHooks_IsQuizBattle())
        return;

    if (GetBattlerSide(gBattlerAttacker) != B_SIDE_PLAYER)
    {
        OverrideFoeMoveScript();
        return;
    }

    sFoeHitOwedTo = 0;
    gMoveResultFlags = 0;
    gCritMultiplier = 1;
    gBattleScripting.animTurn = 0;
    gBattleScripting.animTargetsHit = 0;

    result = Quiz_GetTurnResult();
    switch (result)
    {
    case QUIZ_TURN_TIMEOUT:
        gCurrentMove = gChosenMove = MOVE_STRUGGLE;
        gBattlerTarget = GetDefaultMoveTarget(gBattlerAttacker);
        gBattleMoveDamage = gBattleMons[gBattlerAttacker].hp;
        gBattlescriptCurrInstr = BattleScript_QuizTimeUp;
        break;

    case QUIZ_TURN_WRONG:
    case QUIZ_TURN_GYM_WRONG:
        // The foe gets its hit in after the confusion damage
        sFoeHitOwedTo = gBattlerPartyIndexes[gBattlerAttacker] + 1;
        // fallthrough
    case QUIZ_TURN_CAPTURE_FAIL:
        gBattlerTarget = gBattlerAttacker;
        gBattleMoveDamage = gBattleMons[gBattlerAttacker].maxHP / QUIZ_WRONG_ANSWER_HP_DIVISOR;
        if (gBattleMoveDamage < 1)
            gBattleMoveDamage = 1;
        gBattlescriptCurrInstr = BattleScript_QuizWrongAnswer;
        break;

    case QUIZ_TURN_CORRECT:
    case QUIZ_TURN_GYM_CORRECT:
    case QUIZ_TURN_GYM_ALL_CORRECT:
    case QUIZ_TURN_CAPTURE_SUCCESS:
        // Fast answers are critical hits; mastered and weak topics are super
        // effective and not very effective. The scripts print the messages.
        hitFlags = Quiz_GetLastHitFlags();
        gCritMultiplier = (hitFlags & QUIZ_HIT_CRITICAL) ? 2 : 1;
        if (hitFlags & QUIZ_HIT_SUPER_EFFECTIVE)
            gMoveResultFlags = MOVE_RESULT_SUPER_EFFECTIVE;
        else if (hitFlags & QUIZ_HIT_NOT_VERY)
            gMoveResultFlags = MOVE_RESULT_NOT_VERY_EFFECTIVE;

        gBattlerTarget = GetDefaultMoveTarget(gBattlerAttacker);
        hp = gBattleMons[gBattlerTarget].hp;
        remaining = GetFoeHpAfterHit(gBattlerTarget, result);
        gBattleMoveDamage = (hp > remaining) ? hp - remaining : 0;
        if (IsTwoTurnMove(gCurrentMove))
            gBattlescriptCurrInstr = BattleScript_QuizAttackTwoTurn;
        else
            gBattlescriptCurrInstr = BattleScript_QuizAttack;
        break;

    default:
        // No answer was given (should not happen): the turn simply passes
        gBattlescriptCurrInstr = BattleScript_QuizSkipTurn;
        break;
    }
}

// Runs the question clock for the Pokemon that is choosing. TRUE = out of time.
bool8 QuizHooks_TickTimer(void)
{
    if (!QuizHooks_IsQuizBattle())
        return FALSE;
    if (GetBattlerSide(gActiveBattler) != B_SIDE_PLAYER)
        return FALSE;
    return QuizTimer_Tick(gActiveBattler);
}

bool8 QuizHooks_IsTimedOut(void)
{
    return QuizHooks_IsQuizBattle() && Quiz_GetTurnResult() == QUIZ_TURN_TIMEOUT;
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
