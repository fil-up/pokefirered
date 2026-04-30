#ifndef GUARD_QUIZ_H
#define GUARD_QUIZ_H

#include "global.h"
#include "constants/battle.h"  // For B_WIN_QUIZ
#include "quiz/section_config.h"

// Quiz state constants
#define QUIZ_STATE_NONE             0
#define QUIZ_STATE_MASTERING        1
#define QUIZ_STATE_CAPTURE_PENDING  2
#define QUIZ_STATE_CLEARED          3

// Quiz save data constants
// Note: Limited to 31 species due to SaveBlock1 padding constraints
#define QUIZ_SAVE_MAX_SPECIES       31

// B_WIN_QUIZ is defined in constants/battle.h (value 25)
// This ensures proper battle window array allocation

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

// Save data functions (use current section internally)
void Quiz_InitSaveData(void);
u8 Quiz_GetMasteryMask(u16 species);
void Quiz_SetMasteryMask(u16 species, u8 mask);
u8 Quiz_GetSpeciesState(u16 species);
void Quiz_SetSpeciesState(u16 species, u8 state);

// Section-aware save data functions (V2)
void Quiz_InitSaveDataV2(void);
void Quiz_MigrateSaveData(void);
u8 Quiz_GetMasteryMaskInSection(u16 species, u8 section);
void Quiz_SetMasteryMaskInSection(u16 species, u8 section, u8 mask);
u8 Quiz_GetSpeciesStateInSection(u16 species, u8 section);
void Quiz_SetSpeciesStateInSection(u16 species, u8 section, u8 state);
bool8 Quiz_IsSpeciesClearedInSection(u16 species, u8 section);
void Quiz_SetSpeciesClearedInSection(u16 species, u8 section, bool8 cleared);

// Progress display functions
void Quiz_GetProgress(u8 *current, u8 *total);
void Quiz_GetMasteryProgress(u8 *mastered, u8 *total);
u8 Quiz_GetEncounterType(void);

// Mastery counting (uses current section internally)
u8 Quiz_CountMasteredQuestionsForSpecies(u16 species);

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
void Quiz_ShowPendingExplanation(void);

// Text scroll function (R button)
bool8 Quiz_ScrollNextPage(void);

// Set display mode for move selection screen
void Quiz_SetMoveSelectionMode(void);

#endif // GUARD_QUIZ_H
