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
#include "text_window.h"
#include "quiz/quiz.h"
#include "quiz/trainer_scaling.h"
#include "quiz/questions_gen.h"
#include "quiz/route_completion.h"
#include "constants/maps.h"
#include "constants/moves.h"
#include "constants/pokemon.h"
#include "constants/trainers.h"
#include "constants/battle_string_ids.h"

// Quiz window frame tiles - loaded to BG1 for border drawing
#define QUIZ_FRAME_BASE_TILE 0x090
#define QUIZ_FRAME_PALETTE   7

// External references for trainer battles
extern u16 gTrainerBattleOpponent_A;
extern const struct Trainer gTrainers[];


// External reference to enemy party
extern struct Pokemon gEnemyParty[PARTY_SIZE];

#define QUIZ_ANSWER_COUNT 4

// Maximum questions we can store in the trainer pool
#define QUIZ_POOL_MAX_QUESTIONS QUIZ_TOTAL_QUESTIONS

enum QuizTrainerPoolType
{
    QUIZ_POOL_NONE,
    QUIZ_POOL_AREA,
    QUIZ_POOL_ALL,
};

enum QuizTrainerQuestionSource
{
    QUIZ_TRAINER_QUESTION_SOURCE_NONE,
    QUIZ_TRAINER_QUESTION_SOURCE_POOL,
    QUIZ_TRAINER_QUESTION_SOURCE_SPECIES,
};



struct QuizState
{
    bool8 active;
    bool8 captureMode;        // TRUE during capture quiz
    bool8 battleInitialized;  // TRUE if quiz was already initialized this battle
    bool8 isGymLeader;        // TRUE if trainer multi-question mode is active
    bool8 isTrainerBattle;    // TRUE if trainer or special encounter rules apply
    u8 captureProgress;       // 0-based index of current question in capture sequence
    u8 captureTotal;          // Total questions for capture quiz
    u8 lastHoverIndex;
    u8 gymQuestionsRequired;  // Required questions in trainer multi-question mode
    u8 gymQuestionsAnswered;  // How many correct this turn
    u8 gymPoolCount;          // Number of questions in the trainer pool
    u8 currentEnemyPartyIndex; // Current enemy Pokemon index in party
    u8 trainerQuestionSource; // enum QuizTrainerQuestionSource
    u8 trainerPoolType;       // enum QuizTrainerPoolType
    u8 trainerTier;           // enum QuizTrainerTier
    enum QuizTurnResult turnResult;
    const struct QuizQuestion *currentQuestion;
    const struct QuizBank *currentBank;  // Store bank reference for capture progression
    const struct QuizQuestion *gymPool[QUIZ_POOL_MAX_QUESTIONS]; // Aggregate pool for multi-question trainer battles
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
// Trainer Question Pools
// ============================================

static const struct QuizBank *const sAllQuizBanks[] =
{
    &gQuizBank_SPECIES_BULBASAUR,
    &gQuizBank_SPECIES_CATERPIE,
    &gQuizBank_SPECIES_CHARMANDER,
    &gQuizBank_SPECIES_KAKUNA,
    &gQuizBank_SPECIES_METAPOD,
    &gQuizBank_SPECIES_NIDORAN_F,
    &gQuizBank_SPECIES_NIDORAN_M,
    &gQuizBank_SPECIES_PIDGEY,
    &gQuizBank_SPECIES_PIKACHU,
    &gQuizBank_SPECIES_RATTATA,
    &gQuizBank_SPECIES_SQUIRTLE,
    &gQuizBank_SPECIES_WEEDLE,
};

static u8 Quiz_AddBankToPool(const struct QuizBank *bank, u8 count)
{
    u8 i;
    
    if (bank == NULL)
        return count;
    
    for (i = 0; i < bank->count && count < QUIZ_POOL_MAX_QUESTIONS; i++)
        sQuizState.gymPool[count++] = bank->questions[i];
    
    return count;
}

// Build aggregate question pool from all species banks through Pewter
// Returns number of questions added to the pool
static u8 Quiz_BuildAreaPool(void)
{
    const struct QuizBank *bank;
    u8 count = 0;
    
    // Route 1 species
    bank = Quiz_GetBank(SPECIES_RATTATA);
    count = Quiz_AddBankToPool(bank, count);
    
    bank = Quiz_GetBank(SPECIES_PIDGEY);
    count = Quiz_AddBankToPool(bank, count);
    
    // Viridian Forest species
    bank = Quiz_GetBank(SPECIES_CATERPIE);
    count = Quiz_AddBankToPool(bank, count);
    
    bank = Quiz_GetBank(SPECIES_WEEDLE);
    count = Quiz_AddBankToPool(bank, count);
    
    bank = Quiz_GetBank(SPECIES_METAPOD);
    count = Quiz_AddBankToPool(bank, count);
    
    bank = Quiz_GetBank(SPECIES_KAKUNA);
    count = Quiz_AddBankToPool(bank, count);
    
    bank = Quiz_GetBank(SPECIES_PIKACHU);
    count = Quiz_AddBankToPool(bank, count);
    
    // Route 2 species
    bank = Quiz_GetBank(SPECIES_NIDORAN_F);
    count = Quiz_AddBankToPool(bank, count);
    
    bank = Quiz_GetBank(SPECIES_NIDORAN_M);
    count = Quiz_AddBankToPool(bank, count);
    
    return count;
}

// Build aggregate question pool from all available question banks
// Returns number of questions added to the pool
static u8 Quiz_BuildFullPool(void)
{
    u8 count = 0;
    u8 i;
    
    for (i = 0; i < ARRAY_COUNT(sAllQuizBanks); i++)
        count = Quiz_AddBankToPool(sAllQuizBanks[i], count);
    
    return count;
}

static u8 Quiz_GetTrainerPoolType(u8 trainerClass)
{
    if (trainerClass == TRAINER_CLASS_LEADER)
        return QUIZ_POOL_AREA;
    
    // Rival battles and Team Rocket leaders use the full question pool.
    return QUIZ_POOL_ALL;
}

static u8 Quiz_GetTrainerQuestionSource(enum QuizTrainerTier trainerTier)
{
    switch (trainerTier)
    {
    case QUIZ_TRAINER_TIER_GYM_LEADER:
    case QUIZ_TRAINER_TIER_RIVAL_BOSS:
        return QUIZ_TRAINER_QUESTION_SOURCE_POOL;
    case QUIZ_TRAINER_TIER_GYM_TRAINER:
    case QUIZ_TRAINER_TIER_SPECIAL:
    case QUIZ_TRAINER_TIER_REGULAR:
    default:
        return QUIZ_TRAINER_QUESTION_SOURCE_SPECIES;
    }
}

// Select a random question from the trainer pool
static const struct QuizQuestion *Quiz_SelectGymPoolQuestion(void)
{
    u8 index;
    
    if (sQuizState.gymPoolCount == 0)
        return NULL;
    
    index = Random() % sQuizState.gymPoolCount;
    return sQuizState.gymPool[index];
}

static const struct QuizQuestion *Quiz_SelectTrainerQuestion(void)
{
    if (sQuizState.trainerQuestionSource == QUIZ_TRAINER_QUESTION_SOURCE_POOL)
        return Quiz_SelectGymPoolQuestion();

    if (sQuizState.trainerQuestionSource == QUIZ_TRAINER_QUESTION_SOURCE_SPECIES)
    {
        if (sQuizState.currentBank == NULL || sQuizState.currentBank->count == 0)
            return NULL;
        return sQuizState.currentBank->questions[Random() % sQuizState.currentBank->count];
    }

    return NULL;
}

static u8 Quiz_CountEnemyPartySize(void)
{
    u8 i;
    u8 count = 0;

    for (i = 0; i < PARTY_SIZE; i++)
    {
        if (GetMonData(&gEnemyParty[i], MON_DATA_SPECIES, NULL) != SPECIES_NONE)
            count++;
    }

    return count;
}

static u8 Quiz_GetTrainerQuestionsRequired(u16 species, enum QuizTrainerTier trainerTier, bool8 isLastPokemon)
{
    u8 requiredQuestions;
    u8 evolutionStage;
    u8 lineLength;

    if (Quiz_IsLegendarySpecies(species))
        return 10;

    switch (trainerTier)
    {
    case QUIZ_TRAINER_TIER_GYM_TRAINER:
        requiredQuestions = 2;
        break;
    case QUIZ_TRAINER_TIER_GYM_LEADER:
    case QUIZ_TRAINER_TIER_RIVAL_BOSS:
    case QUIZ_TRAINER_TIER_SPECIAL:
        requiredQuestions = 5;
        break;
    case QUIZ_TRAINER_TIER_REGULAR:
    default:
        requiredQuestions = 1;
        break;
    }

    evolutionStage = Quiz_GetEvolutionStage(species);
    requiredQuestions += evolutionStage;

    lineLength = Quiz_GetEvolutionLineLength(species);
    if (lineLength == 1)
        requiredQuestions += 2;
    else if (lineLength == 2)
        requiredQuestions += 1;

    if (isLastPokemon && trainerTier != QUIZ_TRAINER_TIER_REGULAR)
        requiredQuestions += 2;

    return requiredQuestions;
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
    bool8 isSpecialTrainer;
    bool8 speciesChanged;

    // Allow quiz for the first rival battle (Oak's Lab) for testing

    // Check if this is a trainer battle (no capture mode for trainers)
    isSpecialTrainer = Quiz_IsSpecialTrainerEncounter(gBattleTypeFlags);
    isTrainerBattle = (gBattleTypeFlags & BATTLE_TYPE_TRAINER) != 0 || isSpecialTrainer;
    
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
    sQuizState.isGymLeader = FALSE;
    sQuizState.isTrainerBattle = isTrainerBattle;
    sQuizState.trainerTier = QUIZ_TRAINER_TIER_REGULAR;
    sQuizState.trainerQuestionSource = QUIZ_TRAINER_QUESTION_SOURCE_NONE;

    // For trainer battles: apply scalable question rules
    if (isTrainerBattle)
    {
        u8 trainerClass = 0;
        u8 trainerPartySize = 0;
        u8 opponentBattler;
        bool8 isLastPokemon = FALSE;
        enum QuizTrainerTier trainerTier;

        if (species == SPECIES_NONE)
            return;

        if (!isSpecialTrainer)
        {
            trainerClass = gTrainers[gTrainerBattleOpponent_A].trainerClass;
            trainerPartySize = gTrainers[gTrainerBattleOpponent_A].partySize;
        }
        else
        {
            trainerPartySize = Quiz_CountEnemyPartySize();
        }

        trainerTier = Quiz_GetTrainerTier(gTrainerBattleOpponent_A, trainerClass, gBattleTypeFlags);
        sQuizState.trainerTier = trainerTier;
        sQuizState.trainerQuestionSource = Quiz_GetTrainerQuestionSource(trainerTier);

        opponentBattler = GetBattlerAtPosition(B_POSITION_OPPONENT_LEFT);
        sQuizState.currentEnemyPartyIndex = gBattlerPartyIndexes[opponentBattler];
        if (trainerPartySize > 0 && sQuizState.currentEnemyPartyIndex >= trainerPartySize - 1)
            isLastPokemon = TRUE;

        sQuizState.gymQuestionsRequired = Quiz_GetTrainerQuestionsRequired(species, trainerTier, isLastPokemon);
        sQuizState.gymQuestionsAnswered = 0;

        if (sQuizState.gymQuestionsRequired > 1)
        {
            sQuizState.isGymLeader = TRUE;

            if (sQuizState.trainerQuestionSource == QUIZ_TRAINER_QUESTION_SOURCE_POOL)
            {
                u8 poolType = Quiz_GetTrainerPoolType(trainerClass);

                if (sQuizState.gymPoolCount == 0 || sQuizState.trainerPoolType != poolType)
                    sQuizState.gymPoolCount = (poolType == QUIZ_POOL_AREA) ? Quiz_BuildAreaPool() : Quiz_BuildFullPool();
                sQuizState.trainerPoolType = poolType;
                sQuizState.currentBank = NULL;
            }
            else
            {
                bank = Quiz_GetBank(species);
                if (bank == NULL || bank->count == 0)
                    return;
                sQuizState.currentBank = bank;
                sQuizState.trainerPoolType = QUIZ_POOL_NONE;
            }

            sQuizState.currentQuestion = Quiz_SelectTrainerQuestion();
            if (sQuizState.currentQuestion != NULL)
                sQuizState.active = TRUE;

            (void)mapGroup;
            (void)mapNum;
            return;
        }

        // Single-question trainer battle - use species bank
        bank = Quiz_GetBank(species);
        if (bank == NULL || bank->count == 0)
            return;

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
    sQuizState.isTrainerBattle = FALSE;
    sQuizState.gymQuestionsRequired = 0;
    sQuizState.gymQuestionsAnswered = 0;
    sQuizState.gymPoolCount = 0;
    sQuizState.currentEnemyPartyIndex = 0;
    sQuizState.trainerQuestionSource = QUIZ_TRAINER_QUESTION_SOURCE_NONE;
    sQuizState.trainerPoolType = QUIZ_POOL_NONE;
    sQuizState.trainerTier = QUIZ_TRAINER_TIER_REGULAR;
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
        // Trainer multi-question mode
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
    
    if (sQuizState.captureMode)
        return 2; // QUIZ_ENCOUNTER_CAPTURE
    
    if (sQuizState.isTrainerBattle)
    {
        if (sQuizState.trainerTier == QUIZ_TRAINER_TIER_GYM_LEADER)
            return 3; // QUIZ_ENCOUNTER_GYM
        return 4; // QUIZ_ENCOUNTER_TRAINER
    }
    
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
    
    // Ensure BG1 has highest priority so quiz window appears in front of
    // healthbox sprites. Some battle operations (level-up box, animations)
    // change BG1's priority, and it may not be reset before we show the quiz.
    // Healthbox sprites use OBJ priority 1, so BG1 needs priority 0 to win.
    SetBgAttribute(1, BG_ATTR_PRIORITY, 0);
    ShowBg(1);
    
    // Enable semi-transparent quiz window. BG1 (quiz) blends with BG2/BG3 (battle scene).
    // BLDALPHA_BLEND(14, 2) = ~87% quiz opacity, subtle background showing through.
    SetGpuReg(REG_OFFSET_BLDCNT, BLDCNT_TGT1_BG1 | BLDCNT_EFFECT_BLEND 
                                | BLDCNT_TGT2_BG2 | BLDCNT_TGT2_BG3 | BLDCNT_TGT2_OBJ);
    SetGpuReg(REG_OFFSET_BLDALPHA, BLDALPHA_BLEND(14, 2));
    
    // Clear BG1's tilemap to prevent terrain entry tiles from conflicting
    // with quiz tiles. The quiz graphics at baseBlock 0x100 may overwrite
    // terrain tile graphics; clearing the tilemap ensures only quiz tiles
    // are referenced. BG2/BG3 still show the battle scene.
    FillBgTilemapBufferRect_Palette0(1, 0, 0, 0, 32, 32);
    
    // Load frame graphics to BG1 and draw border around quiz window
    LoadUserWindowGfx(B_WIN_QUIZ, QUIZ_FRAME_BASE_TILE, BG_PLTT_ID(QUIZ_FRAME_PALETTE));
    DrawTextBorderOuter(B_WIN_QUIZ, QUIZ_FRAME_BASE_TILE, QUIZ_FRAME_PALETTE);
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
    
    // Disable quiz window transparency before battle turn executes.
    // This prevents blending from affecting move animations or other battle visuals.
    SetGpuReg(REG_OFFSET_BLDCNT, 0);
    SetGpuReg(REG_OFFSET_BLDALPHA, 0);

    if (moveSlot == sQuizState.currentQuestion->correctIndex)
    {
        // Correct answer
        if (sQuizState.isGymLeader)
        {
            // Trainer multi-question mode: track correct answers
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
        else if (sQuizState.isTrainerBattle)
        {
            // Trainer battle: correct answer, no mastery changes
            sQuizState.turnResult = QUIZ_TURN_CORRECT;
            
            // Show explanation in quiz window
            if (sQuizState.currentQuestion->explanation != NULL
                && sQuizState.currentQuestion->explanation[0] != EOS)
            {
                BattlePutTextOnWindow(sQuizState.currentQuestion->explanation, B_WIN_QUIZ);
                sQuizState.waitingForExplanationAck = TRUE;  // Wait for A press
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
            // Trainer multi-question mode: wrong answer - attack fails and streak resets
            sQuizState.gymQuestionsAnswered = 0;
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
// Trainer Multi-Question Functions
// ============================================

bool8 Quiz_IsGymLeaderMode(void)
{
    // Trainer multi-question mode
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
    // Select a new random question from the configured trainer source
    sQuizState.currentQuestion = Quiz_SelectTrainerQuestion();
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
