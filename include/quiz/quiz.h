#ifndef GUARD_QUIZ_H
#define GUARD_QUIZ_H

#include "global.h"

enum QuizTurnResult
{
    QUIZ_TURN_NONE,
    QUIZ_TURN_CORRECT,
    QUIZ_TURN_WRONG,
    QUIZ_TURN_CAPTURE_SUCCESS,  // Perfect capture quiz complete
    QUIZ_TURN_CAPTURE_FAIL,     // Wrong answer during capture quiz
    QUIZ_TURN_GYM_CORRECT,      // Correct answer in gym multi-question mode, more remain
    QUIZ_TURN_GYM_ALL_CORRECT,  // All gym questions answered correctly
    QUIZ_TURN_GYM_WRONG,        // Wrong answer in gym mode (attack fails)
};

void Quiz_InitWildEncounter(u16 species, u8 mapGroup, u8 mapNum);
void Quiz_ResetBattleState(void);
bool8 Quiz_IsActive(void);
bool8 Quiz_IsCaptureMode(void);
void Quiz_GetCaptureProgress(u8 *current, u8 *total);
void Quiz_OnCommandMenuShown(void);
void Quiz_OnMoveCursorChanged(u8 moveSlot, u16 moveId);
void Quiz_OnMoveConfirmed(u8 moveSlot, u16 moveId);
enum QuizTurnResult Quiz_GetTurnResult(void);
void Quiz_ClearTurnResult(void);

// Save data functions
void Quiz_InitSaveData(void);
u8 Quiz_GetMasteryMask(u16 species);
void Quiz_SetMasteryMask(u16 species, u8 mask);
u8 Quiz_GetSpeciesState(u16 species);
void Quiz_SetSpeciesState(u16 species, u8 state);

// Progress display functions
void Quiz_GetProgress(u8 *current, u8 *total);
void Quiz_GetMasteryProgress(u8 *mastered, u8 *total);
u8 Quiz_GetEncounterType(void);

// Capture functions
void Quiz_AddCapturedPokemon(void);

// Encounter filter functions
bool8 Quiz_IsSpeciesCleared(u16 species);

// UI functions
const u8 *Quiz_GetCurrentExplanation(void);
u16 Quiz_GetEncounterLabelStringId(void);

// Trainer multi-question functions (trainer battles with multiple questions)
bool8 Quiz_IsGymLeaderMode(void);
u8 Quiz_GetGymQuestionsRequired(void);
u8 Quiz_GetGymQuestionsAnswered(void);
void Quiz_AdvanceToNextGymQuestion(void);

// Explanation wait functions
bool8 Quiz_IsWaitingForExplanation(void);
void Quiz_AcknowledgeExplanation(void);

#endif // GUARD_QUIZ_H
