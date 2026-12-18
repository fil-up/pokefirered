#ifndef GUARD_QUIZ_HOOKS_H
#define GUARD_QUIZ_HOOKS_H

#include "global.h"

void QuizHooks_OnBattleInit(void);
void QuizHooks_OnWildBattleStart(u16 species, u8 mapGroup, u8 mapNum);
void QuizHooks_OnCommandMenuShown(void);
void QuizHooks_OnMoveSelectionShown(u8 moveSlot, u16 moveId);
void QuizHooks_OnMoveCursorChanged(u8 moveSlot, u16 moveId);
void QuizHooks_OnMoveConfirmed(u8 moveSlot, u16 moveId);
bool8 QuizHooks_ShouldForcePlayerFirst(void);
bool8 QuizHooks_ApplyDamageOverride(s32 *damage, u8 attacker, u8 target);
u8 QuizHooks_GetMoveEffectOverride(u16 move, u8 effect);
bool8 QuizHooks_ShouldAlwaysHit(void);
bool8 QuizHooks_ShouldInfinitePp(void);
bool8 QuizHooks_ShouldDisableSecondaryEffects(void);
bool8 QuizHooks_ShouldIgnoreTypeImmunity(void);
bool8 QuizHooks_ShouldSkipRandomDamage(void);
bool8 QuizHooks_ShouldForceFlee(void);
bool8 QuizHooks_ShouldContinueCaptureQuiz(void);
bool8 QuizHooks_ShouldContinueGymQuiz(void);
bool8 QuizHooks_ShouldTriggerCapture(void);
void QuizHooks_AdvanceGymQuestion(void);
void QuizHooks_OnBattleWon(void);

// Quiz turns (Step 3b): real move names and animations, quiz outcomes
void QuizHooks_OverrideMoveScript(void);
u16 QuizHooks_GetAnimMove(u16 move);
bool8 QuizHooks_TickTimer(void);
bool8 QuizHooks_IsTimedOut(void);

// UI hooks for explanation display
bool8 QuizHooks_ShouldShowExplanation(void);
const u8 *QuizHooks_GetExplanationText(void);
void QuizHooks_ClearExplanationFlag(void);

// Explanation wait hooks (press A to advance)
bool8 QuizHooks_IsWaitingForExplanation(void);
void QuizHooks_AcknowledgeExplanation(void);
void QuizHooks_ShowExplanationOnFaint(void);
void QuizHooks_ShowPendingExplanation(void);

// Text scroll hook (R button)
bool8 QuizHooks_OnScrollPressed(void);

// Progress display hooks
void QuizHooks_GetProgress(u8 *current, u8 *total);
void QuizHooks_GetMasteryProgress(u8 *mastered, u8 *total);

// Encounter type for display
enum QuizEncounterType {
    QUIZ_ENCOUNTER_NONE,
    QUIZ_ENCOUNTER_WILD,      // Regular wild encounter (learning mode)
    QUIZ_ENCOUNTER_CAPTURE,   // Capture opportunity
    QUIZ_ENCOUNTER_GYM,       // Gym leader battle
    QUIZ_ENCOUNTER_TRAINER    // Regular trainer battle
};
u8 QuizHooks_GetEncounterType(void);

// Check if current battle is a quiz battle (active and not Safari)
bool8 QuizHooks_IsQuizBattle(void);

// Gym challenge hooks (lock-in and no healing; see quiz/gym_lock.h)
// Warp hooks return TRUE if a script took over and the engine must not warp.
bool8 QuizHooks_TryBlockWarp(s8 warpEventId);
bool8 QuizHooks_TryConfirmDoorWarp(s8 warpEventId);
bool8 QuizHooks_IsHealingBlocked(void);
const u8 *QuizHooks_GetHealingBlockedText(void);
u8 QuizHooks_FilterHoldEffect(u8 holdEffect);

#endif // GUARD_QUIZ_HOOKS_H
