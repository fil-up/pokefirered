#include "global.h"
#include "gflib.h"
#include "battle.h"
#include "battle_message.h"
#include "characters.h"
#include "data.h"
#include "battle_interface.h"
#include "pokedex.h"
#include "pokemon.h"
#include "random.h"
#include "string_util.h"
#include "strings.h"
#include "quiz/quiz.h"
#include "quiz/questions_gen.h"
#include "quiz/route_completion.h"
#include "constants/maps.h"
#include "constants/moves.h"
#include "constants/pokemon.h"
#include "constants/trainers.h"
#include "constants/battle_string_ids.h"

// External references for trainer battles
extern u16 gTrainerBattleOpponent_A;
extern const struct Trainer gTrainers[];


// External reference to enemy party
extern struct Pokemon gEnemyParty[PARTY_SIZE];

#define QUIZ_ANSWER_COUNT 4

// Maximum questions we can store in the gym pool
#define GYM_POOL_MAX_QUESTIONS 64

struct QuizState
{
    bool8 active;
    bool8 captureMode;        // TRUE during capture quiz
    bool8 battleInitialized;  // TRUE if quiz was already initialized this battle
    bool8 isGymLeader;        // TRUE if fighting a gym leader
    u8 captureProgress;       // 0-based index of current question in capture sequence
    u8 captureTotal;          // Total questions for capture quiz
    u8 lastHoverIndex;
    u8 gymQuestionsRequired;  // 2 for normal Pokemon, 3 for final Pokemon
    u8 gymQuestionsAnswered;  // How many correct this turn
    u8 gymPoolCount;          // Number of questions in the gym pool
    u8 currentEnemyPartyIndex; // Current enemy Pokemon index in party
    enum QuizTurnResult turnResult;
    const struct QuizQuestion *currentQuestion;
    const struct QuizBank *currentBank;  // Store bank reference for capture progression
    const struct QuizQuestion *gymPool[GYM_POOL_MAX_QUESTIONS]; // Aggregate pool for gym battles
    u16 currentSpecies;
    u8 currentQuestionIndex;  // Index within the bank for mastery tracking
    bool8 waitingForExplanationAck;  // TRUE while explanation is displayed, waiting for A
};

static EWRAM_DATA struct QuizState sQuizState = {0};

// Prompt building strings
static const u8 sQuizAnswerLetters[] = _("ABCD");
static const u8 sQuizPromptPrefix[] = _("Use ");
static const u8 sQuizPromptMiddle[] = _(" to pick Answer ");
static const u8 sQuizPromptSuffix[] = _("?");
static const u8 sQuizNoQuestionText[] = _("No questions available.");

static u8 sQuizTextBuffer[256];  // Increased for longer answer text

// ============================================
// Gym Leader Area Pool
// ============================================

// Build aggregate question pool from all species banks through Pewter
// Returns number of questions added to the pool
static u8 Quiz_BuildAreaPool(void)
{
    const struct QuizBank *bank;
    u8 count = 0;
    u8 i;
    
    // Route 1 species
    bank = Quiz_GetBank(SPECIES_RATTATA);
    if (bank != NULL)
    {
        for (i = 0; i < bank->count && count < GYM_POOL_MAX_QUESTIONS; i++)
            sQuizState.gymPool[count++] = bank->questions[i];
    }
    
    bank = Quiz_GetBank(SPECIES_PIDGEY);
    if (bank != NULL)
    {
        for (i = 0; i < bank->count && count < GYM_POOL_MAX_QUESTIONS; i++)
            sQuizState.gymPool[count++] = bank->questions[i];
    }
    
    // Viridian Forest species
    bank = Quiz_GetBank(SPECIES_CATERPIE);
    if (bank != NULL)
    {
        for (i = 0; i < bank->count && count < GYM_POOL_MAX_QUESTIONS; i++)
            sQuizState.gymPool[count++] = bank->questions[i];
    }
    
    bank = Quiz_GetBank(SPECIES_WEEDLE);
    if (bank != NULL)
    {
        for (i = 0; i < bank->count && count < GYM_POOL_MAX_QUESTIONS; i++)
            sQuizState.gymPool[count++] = bank->questions[i];
    }
    
    bank = Quiz_GetBank(SPECIES_METAPOD);
    if (bank != NULL)
    {
        for (i = 0; i < bank->count && count < GYM_POOL_MAX_QUESTIONS; i++)
            sQuizState.gymPool[count++] = bank->questions[i];
    }
    
    bank = Quiz_GetBank(SPECIES_KAKUNA);
    if (bank != NULL)
    {
        for (i = 0; i < bank->count && count < GYM_POOL_MAX_QUESTIONS; i++)
            sQuizState.gymPool[count++] = bank->questions[i];
    }
    
    bank = Quiz_GetBank(SPECIES_PIKACHU);
    if (bank != NULL)
    {
        for (i = 0; i < bank->count && count < GYM_POOL_MAX_QUESTIONS; i++)
            sQuizState.gymPool[count++] = bank->questions[i];
    }
    
    // Route 2 species
    bank = Quiz_GetBank(SPECIES_NIDORAN_F);
    if (bank != NULL)
    {
        for (i = 0; i < bank->count && count < GYM_POOL_MAX_QUESTIONS; i++)
            sQuizState.gymPool[count++] = bank->questions[i];
    }
    
    bank = Quiz_GetBank(SPECIES_NIDORAN_M);
    if (bank != NULL)
    {
        for (i = 0; i < bank->count && count < GYM_POOL_MAX_QUESTIONS; i++)
            sQuizState.gymPool[count++] = bank->questions[i];
    }
    
    return count;
}

// Select a random question from the gym pool
static const struct QuizQuestion *Quiz_SelectGymPoolQuestion(void)
{
    u8 index;
    
    if (sQuizState.gymPoolCount == 0)
        return NULL;
    
    index = Random() % sQuizState.gymPoolCount;
    return sQuizState.gymPool[index];
}

// ============================================
// Mastery Helpers
// ============================================

// Count how many questions are NOT yet mastered for this species
static u8 Quiz_CountUnmasteredQuestions(u16 species, const struct QuizBank *bank)
{
    u8 mask, count, i;
    
    if (bank == NULL || bank->count == 0)
        return 0;
    
    mask = Quiz_GetMasteryMask(species);
    count = 0;
    
    for (i = 0; i < bank->count && i < 8; i++)
    {
        if (!(mask & (1 << i)))
            count++;
    }
    
    return count;
}

// Select a random unmastered question, returns index or 0xFF if none
static u8 Quiz_SelectUnmasteredQuestion(u16 species, const struct QuizBank *bank)
{
    u8 mask, unmasteredCount, targetIndex, i, found;
    
    if (bank == NULL || bank->count == 0)
        return 0xFF;
    
    mask = Quiz_GetMasteryMask(species);
    unmasteredCount = Quiz_CountUnmasteredQuestions(species, bank);
    
    if (unmasteredCount == 0)
        return 0xFF;  // All mastered
    
    // Pick random unmastered question
    targetIndex = Random() % unmasteredCount;
    found = 0;
    
    for (i = 0; i < bank->count && i < 8; i++)
    {
        if (!(mask & (1 << i)))
        {
            if (found == targetIndex)
                return i;
            found++;
        }
    }
    
    return 0xFF;  // Shouldn't reach here
}

// ============================================
// Capture Quiz Initialization
// ============================================

static void Quiz_InitCaptureQuiz(u16 species, const struct QuizBank *bank)
{
    sQuizState.captureMode = TRUE;
    sQuizState.captureProgress = 0;
    sQuizState.captureTotal = bank->count;
    sQuizState.currentBank = bank;
    sQuizState.currentQuestion = bank->questions[0];
    sQuizState.currentQuestionIndex = 0;
    sQuizState.currentSpecies = species;
    sQuizState.active = TRUE;
    sQuizState.lastHoverIndex = 0xFF;
    sQuizState.turnResult = QUIZ_TURN_NONE;
}

// Advance to next capture question. Returns TRUE if all questions complete.
static bool8 Quiz_AdvanceCaptureQuestion(void)
{
    sQuizState.captureProgress++;
    
    if (sQuizState.captureProgress >= sQuizState.captureTotal)
        return TRUE;  // Capture complete!
    
    // Advance to next question in sequence
    sQuizState.currentQuestionIndex = sQuizState.captureProgress;
    sQuizState.currentQuestion = sQuizState.currentBank->questions[sQuizState.captureProgress];
    sQuizState.lastHoverIndex = 0xFF;  // Reset hover state for new question
    
    return FALSE;  // More questions remain
}

// ============================================
// UI Helpers
// ============================================

static void Quiz_BuildAnswerPrompt(u8 moveSlot, u16 moveId)
{
    u8 *cursor;

    if (sQuizState.currentQuestion == NULL)
        return;

    cursor = StringCopy(sQuizTextBuffer, sQuizPromptPrefix);
    cursor = StringAppend(cursor, gMoveNames[moveId]);
    cursor = StringAppend(cursor, sQuizPromptMiddle);
    cursor[0] = sQuizAnswerLetters[moveSlot];
    cursor[1] = EOS;
    cursor = StringAppend(cursor, sQuizPromptSuffix);
    cursor[0] = CHAR_NEWLINE;
    cursor[1] = EOS;
    StringAppend(cursor, sQuizState.currentQuestion->choices[moveSlot]);
}

void Quiz_InitWildEncounter(u16 species, u8 mapGroup, u8 mapNum)
{
    const struct QuizBank *bank;
    u8 state;
    u8 questionIndex;
    bool8 isTrainerBattle;
    bool8 speciesChanged;

    // Skip quiz for the first rival battle (Oak's Lab tutorial)
    if (gBattleTypeFlags & BATTLE_TYPE_FIRST_BATTLE)
        return;

    // Check if this is a trainer battle (no capture mode for trainers)
    isTrainerBattle = (gBattleTypeFlags & BATTLE_TYPE_TRAINER) != 0;
    
    // Detect if the opponent species changed (trainer sent out new Pokemon)
    speciesChanged = (sQuizState.currentSpecies != species) && (species != SPECIES_NONE);

    // If already initialized this battle, don't re-initialize
    // Exception: In trainer battles, re-initialize when a new Pokemon is sent out
    if (sQuizState.battleInitialized)
    {
        if (!isTrainerBattle || !speciesChanged)
            return;
        // Trainer battle with new Pokemon - continue to re-initialize
    }

    // Reset state
    sQuizState.active = FALSE;
    sQuizState.captureMode = FALSE;
    sQuizState.captureProgress = 0;
    sQuizState.captureTotal = 0;
    sQuizState.currentBank = NULL;
    sQuizState.lastHoverIndex = 0xFF;
    sQuizState.turnResult = QUIZ_TURN_NONE;
    sQuizState.currentQuestion = NULL;
    sQuizState.currentSpecies = species;
    sQuizState.currentQuestionIndex = 0;
    sQuizState.battleInitialized = TRUE;  // Mark as initialized

    // For trainer battles: check if gym leader for multi-question mode
    if (isTrainerBattle)
    {
        u8 trainerClass = gTrainers[gTrainerBattleOpponent_A].trainerClass;
        u8 trainerPartySize = gTrainers[gTrainerBattleOpponent_A].partySize;
        
        // Check if this is a gym leader battle
        if (trainerClass == TRAINER_CLASS_LEADER)
        {
            // Gym leader mode - use area pool instead of species-specific bank
            sQuizState.isGymLeader = TRUE;
            
            // Build the area pool if not already built (first Pokemon of battle)
            if (sQuizState.gymPoolCount == 0)
            {
                sQuizState.gymPoolCount = Quiz_BuildAreaPool();
            }
            
            // Track which enemy Pokemon this is
            // Count how many enemy Pokemon have fainted to determine current index
            {
                u8 i;
                u8 enemyIndex = 0;
                for (i = 0; i < PARTY_SIZE; i++)
                {
                    u16 monSpecies = GetMonData(&gEnemyParty[i], MON_DATA_SPECIES, NULL);
                    if (monSpecies == species)
                    {
                        enemyIndex = i;
                        break;
                    }
                }
                sQuizState.currentEnemyPartyIndex = enemyIndex;
            }
            
            // Determine questions required: 3 for final Pokemon, 2 otherwise
            if (sQuizState.currentEnemyPartyIndex >= trainerPartySize - 1)
                sQuizState.gymQuestionsRequired = 3;
            else
                sQuizState.gymQuestionsRequired = 2;
            
            sQuizState.gymQuestionsAnswered = 0;
            
            // Select first question from gym pool
            sQuizState.currentQuestion = Quiz_SelectGymPoolQuestion();
            if (sQuizState.currentQuestion != NULL)
            {
                sQuizState.active = TRUE;
            }
            
            (void)mapGroup;
            (void)mapNum;
            return;
        }
        
        // Regular trainer battle - use species bank
        bank = Quiz_GetBank(species);
        if (bank == NULL || bank->count == 0)
            return;
        
        // Pick a random question from the bank
        questionIndex = Random() % bank->count;
        sQuizState.currentBank = bank;
        sQuizState.currentQuestion = bank->questions[questionIndex];
        sQuizState.currentQuestionIndex = questionIndex;
        sQuizState.active = TRUE;
        (void)mapGroup;
        (void)mapNum;
        return;
    }
    
    bank = Quiz_GetBank(species);
    if (bank == NULL || bank->count == 0)
        return;

    // Wild battle logic below
    
    // Check current state
    state = Quiz_GetSpeciesState(species);
    
    // If already cleared, no quiz
    if (state == QUIZ_STATE_CLEARED)
        return;
    
    // If CAPTURE_PENDING, start capture quiz (all questions in sequence)
    if (state == QUIZ_STATE_CAPTURE_PENDING)
    {
        Quiz_InitCaptureQuiz(species, bank);
        return;
    }
    
    // Select unmastered question for learning mode
    questionIndex = Quiz_SelectUnmasteredQuestion(species, bank);
    
    if (questionIndex == 0xFF)
    {
        // All questions mastered! Transition to CAPTURE_PENDING
        Quiz_SetSpeciesState(species, QUIZ_STATE_CAPTURE_PENDING);
        return;
    }
    
    // Set state to MASTERING if not already
    if (state == QUIZ_STATE_NONE)
        Quiz_SetSpeciesState(species, QUIZ_STATE_MASTERING);
    
    sQuizState.currentBank = bank;
    sQuizState.currentQuestion = bank->questions[questionIndex];
    sQuizState.currentQuestionIndex = questionIndex;
    sQuizState.active = TRUE;

    (void)mapGroup;
    (void)mapNum;
}

bool8 Quiz_IsActive(void)
{
    return sQuizState.active;
}

void Quiz_ResetBattleState(void)
{
    // Called at start of a new battle to allow quiz re-initialization
    sQuizState.battleInitialized = FALSE;
    sQuizState.active = FALSE;
    sQuizState.captureMode = FALSE;
    sQuizState.isGymLeader = FALSE;
    sQuizState.gymQuestionsRequired = 0;
    sQuizState.gymQuestionsAnswered = 0;
    sQuizState.gymPoolCount = 0;
    sQuizState.currentEnemyPartyIndex = 0;
    sQuizState.turnResult = QUIZ_TURN_NONE;
    sQuizState.currentQuestion = NULL;
    sQuizState.waitingForExplanationAck = FALSE;
}

bool8 Quiz_IsCaptureMode(void)
{
    return sQuizState.captureMode;
}

void Quiz_GetCaptureProgress(u8 *current, u8 *total)
{
    if (current != NULL)
        *current = sQuizState.captureProgress + 1;  // 1-based for display
    if (total != NULL)
        *total = sQuizState.captureTotal;
}

void Quiz_GetProgress(u8 *current, u8 *total)
{
    // Returns progress for the current quiz mode
    // current = questions answered correctly so far
    // total = total questions required for this encounter
    
    // If quiz is not active, return 0/1 (single question mode indicator)
    if (!sQuizState.active)
    {
        if (current != NULL)
            *current = 0;
        if (total != NULL)
            *total = 1;
        return;
    }
    
    if (sQuizState.isGymLeader)
    {
        // Gym mode: multi-question per turn
        if (current != NULL)
            *current = sQuizState.gymQuestionsAnswered;
        if (total != NULL)
            *total = sQuizState.gymQuestionsRequired;
    }
    else if (sQuizState.captureMode)
    {
        // Capture mode: all questions in sequence
        if (current != NULL)
            *current = sQuizState.captureProgress;
        if (total != NULL)
            *total = sQuizState.captureTotal;
    }
    else
    {
        // Normal quiz mode: single question per turn
        if (current != NULL)
            *current = 0;
        if (total != NULL)
            *total = 1;
    }
}

u8 Quiz_GetEncounterType(void)
{
    // Return encounter type for display purposes
    // Uses same enum as quiz_hooks.h: QUIZ_ENCOUNTER_NONE/WILD/CAPTURE/GYM/TRAINER
    
    if (!sQuizState.active)
        return 0; // QUIZ_ENCOUNTER_NONE
    
    if (sQuizState.isGymLeader)
        return 3; // QUIZ_ENCOUNTER_GYM
    
    if (sQuizState.captureMode)
        return 2; // QUIZ_ENCOUNTER_CAPTURE
    
    // Check if this is a trainer battle (non-wild, non-gym)
    if (gBattleTypeFlags & BATTLE_TYPE_TRAINER)
        return 4; // QUIZ_ENCOUNTER_TRAINER
    
    return 1; // QUIZ_ENCOUNTER_WILD (learning mode)
}

void Quiz_GetMasteryProgress(u8 *mastered, u8 *total)
{
    // Returns mastery progress for the current species in wild encounters
    // mastered = number of questions answered correctly (mastered)
    // total = total questions available for this species
    
    u8 masteredCount = 0;
    u8 totalCount = 0;
    u8 mask;
    u8 i;
    
    if (!sQuizState.active || sQuizState.currentBank == NULL)
    {
        if (mastered != NULL)
            *mastered = 0;
        if (total != NULL)
            *total = 0;
        return;
    }
    
    totalCount = sQuizState.currentBank->count;
    
    // Count mastered questions from the bitmask
    mask = Quiz_GetMasteryMask(sQuizState.currentSpecies);
    for (i = 0; i < totalCount && i < 8; i++)
    {
        if (mask & (1 << i))
            masteredCount++;
    }
    
    if (mastered != NULL)
        *mastered = masteredCount;
    if (total != NULL)
        *total = totalCount;
}

void Quiz_OnCommandMenuShown(void)
{
    // Skip quiz for Safari zone only
    if (gBattleTypeFlags & BATTLE_TYPE_SAFARI)
        return;
    if (sQuizState.currentQuestion == NULL)
    {
        BattlePutTextOnWindow(sQuizNoQuestionText, B_WIN_QUIZ);
        return;
    }

    sQuizState.lastHoverIndex = 0xFF;
    sQuizState.turnResult = QUIZ_TURN_NONE;
    
    // Clear BG1's tilemap to prevent terrain entry tiles from conflicting
    // with quiz tiles. The quiz graphics at baseBlock 0x100 may overwrite
    // terrain tile graphics; clearing the tilemap ensures only quiz tiles
    // are referenced. BG2/BG3 still show the battle scene.
    FillBgTilemapBufferRect_Palette0(1, 0, 0, 0, 32, 32);
    CopyBgTilemapBufferToVram(1);
    
    BattlePutTextOnWindow(sQuizState.currentQuestion->prompt, B_WIN_QUIZ);
}

void Quiz_OnMoveCursorChanged(u8 moveSlot, u16 moveId)
{
    if (!sQuizState.active)
        return;
    if (moveSlot >= QUIZ_ANSWER_COUNT)
        return;
    if (moveId == MOVE_NONE)
        return;
    if (sQuizState.lastHoverIndex == moveSlot)
        return;

    sQuizState.lastHoverIndex = moveSlot;
    Quiz_BuildAnswerPrompt(moveSlot, moveId);
    BattlePutTextOnWindow(sQuizTextBuffer, B_WIN_QUIZ);
}

void Quiz_OnMoveConfirmed(u8 moveSlot, u16 moveId)
{
    if (!sQuizState.active)
        return;
    if (sQuizState.currentQuestion == NULL)
        return;
    if (moveSlot >= QUIZ_ANSWER_COUNT)
        return;
    if (moveId == MOVE_NONE)
        return;

    if (moveSlot == sQuizState.currentQuestion->correctIndex)
    {
        // Correct answer
        if (sQuizState.isGymLeader)
        {
            // Gym leader mode: track correct answers
            sQuizState.gymQuestionsAnswered++;
            
            if (sQuizState.gymQuestionsAnswered >= sQuizState.gymQuestionsRequired)
            {
                // All required questions answered correctly - attack succeeds
                sQuizState.turnResult = QUIZ_TURN_GYM_ALL_CORRECT;
            }
            else
            {
                // More questions remain this turn
                sQuizState.turnResult = QUIZ_TURN_GYM_CORRECT;
            }
        }
        else if (sQuizState.captureMode)
        {
            // Capture mode: advance to next question or complete
            if (Quiz_AdvanceCaptureQuestion())
            {
                // All capture questions answered correctly!
                sQuizState.turnResult = QUIZ_TURN_CAPTURE_SUCCESS;
                Quiz_SetSpeciesState(sQuizState.currentSpecies, QUIZ_STATE_CLEARED);
            }
            else
            {
                // More questions remain - continue capture quiz
                sQuizState.turnResult = QUIZ_TURN_CORRECT;
            }
        }
        else
        {
            // Learning mode: update mastery as before
            u8 mask;
            const struct QuizBank *bank;
            
            sQuizState.turnResult = QUIZ_TURN_CORRECT;
            
            // Update mastery - set bit for this question
            mask = Quiz_GetMasteryMask(sQuizState.currentSpecies);
            mask |= (1 << sQuizState.currentQuestionIndex);
            Quiz_SetMasteryMask(sQuizState.currentSpecies, mask);
            
            // Check if all questions now mastered
            bank = Quiz_GetBank(sQuizState.currentSpecies);
            if (Quiz_CountUnmasteredQuestions(sQuizState.currentSpecies, bank) == 0)
            {
                Quiz_SetSpeciesState(sQuizState.currentSpecies, QUIZ_STATE_CAPTURE_PENDING);
            }
            
            // Show explanation in quiz window
            if (sQuizState.currentQuestion->explanation != NULL 
                && sQuizState.currentQuestion->explanation[0] != EOS)
            {
                BattlePutTextOnWindow(sQuizState.currentQuestion->explanation, B_WIN_QUIZ);
                sQuizState.waitingForExplanationAck = TRUE;  // Wait for A press
            }
        }
    }
    else
    {
        // Wrong answer
        if (sQuizState.isGymLeader)
        {
            // Gym leader mode: wrong answer - attack fails
            sQuizState.turnResult = QUIZ_TURN_GYM_WRONG;
        }
        else if (sQuizState.captureMode)
        {
            // Capture mode: fail, flee
            sQuizState.turnResult = QUIZ_TURN_CAPTURE_FAIL;
            // State remains CAPTURE_PENDING (we don't change it)
        }
        else
        {
            // Learning mode: wrong answer
            sQuizState.turnResult = QUIZ_TURN_WRONG;
        }
    }
}

enum QuizTurnResult Quiz_GetTurnResult(void)
{
    return sQuizState.turnResult;
}

void Quiz_ClearTurnResult(void)
{
    sQuizState.turnResult = QUIZ_TURN_NONE;
}

// ============================================
// Capture Functions
// ============================================

void Quiz_AddCapturedPokemon(void)
{
    u16 species;
    
    // Get the species from enemy party slot 0
    species = GetMonData(&gEnemyParty[0], MON_DATA_SPECIES, NULL);
    
    // Set Pokédex caught flag
    GetSetPokedexFlag(SpeciesToNationalPokedexNum(species), FLAG_SET_CAUGHT);
    
    // Give the Pokémon to the player (handles party/PC automatically)
    GiveMonToPlayer(&gEnemyParty[0]);
}

// ============================================
// Save Data Functions
// ============================================

// Map species ID to save slot (0-63)
static u8 Quiz_GetSaveIndex(u16 species)
{
    // Simple mapping using lower bits
    // TODO: Improve if collision becomes an issue
    return species % QUIZ_SAVE_MAX_SPECIES;
}

void Quiz_InitSaveData(void)
{
    u32 i;
    
    gSaveBlock1Ptr->quizData.version = 1;
    gSaveBlock1Ptr->quizData.padding = 0;
    
    for (i = 0; i < QUIZ_SAVE_MAX_SPECIES; i++)
    {
        gSaveBlock1Ptr->quizData.species[i].masteryMask = 0;
        gSaveBlock1Ptr->quizData.species[i].state = QUIZ_STATE_NONE;
    }
}

u8 Quiz_GetMasteryMask(u16 species)
{
    u8 index = Quiz_GetSaveIndex(species);
    return gSaveBlock1Ptr->quizData.species[index].masteryMask;
}

void Quiz_SetMasteryMask(u16 species, u8 mask)
{
    u8 index = Quiz_GetSaveIndex(species);
    gSaveBlock1Ptr->quizData.species[index].masteryMask = mask;
}

u8 Quiz_GetSpeciesState(u16 species)
{
    u8 index = Quiz_GetSaveIndex(species);
    return gSaveBlock1Ptr->quizData.species[index].state;
}

void Quiz_SetSpeciesState(u16 species, u8 state)
{
    u8 index = Quiz_GetSaveIndex(species);
    gSaveBlock1Ptr->quizData.species[index].state = state;
    
    // Invalidate completion cache when species becomes cleared
    if (state == QUIZ_STATE_CLEARED)
    {
        InvalidateCompletionCache();
        CheckAndShowTerrainCompletionMessage(species);
    }
}

// ============================================
// Encounter Filter Functions
// ============================================

bool8 Quiz_IsSpeciesCleared(u16 species)
{
    return Quiz_GetSpeciesState(species) == QUIZ_STATE_CLEARED;
}

// ============================================
// UI Functions
// ============================================

const u8 *Quiz_GetCurrentExplanation(void)
{
    if (sQuizState.currentQuestion != NULL)
        return sQuizState.currentQuestion->explanation;
    return NULL;
}

u16 Quiz_GetEncounterLabelStringId(void)
{
    // Return 0 if quiz not active (no label needed)
    if (!sQuizState.active)
        return 0;
    
    // Return appropriate string ID based on capture mode
    if (sQuizState.captureMode)
        return STRINGID_QUIZ_CATCH_OPPORTUNITY;
    else
        return STRINGID_QUIZ_TEST;
}

// ============================================
// Gym Leader Multi-Question Functions
// ============================================

bool8 Quiz_IsGymLeaderMode(void)
{
    return sQuizState.isGymLeader;
}

u8 Quiz_GetGymQuestionsRequired(void)
{
    return sQuizState.gymQuestionsRequired;
}

u8 Quiz_GetGymQuestionsAnswered(void)
{
    return sQuizState.gymQuestionsAnswered;
}

void Quiz_AdvanceToNextGymQuestion(void)
{
    // Select a new random question from the gym pool
    sQuizState.currentQuestion = Quiz_SelectGymPoolQuestion();
    sQuizState.lastHoverIndex = 0xFF;  // Reset hover state
    sQuizState.turnResult = QUIZ_TURN_NONE;  // Reset turn result for next question
}

// ============================================
// Explanation Wait Functions
// ============================================

bool8 Quiz_IsWaitingForExplanation(void)
{
    return sQuizState.waitingForExplanationAck;
}

void Quiz_AcknowledgeExplanation(void)
{
    sQuizState.waitingForExplanationAck = FALSE;
}
