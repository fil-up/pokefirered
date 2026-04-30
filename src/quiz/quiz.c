#include "global.h"
#include "gflib.h"
#include "battle.h"
#include "battle_anim.h"
#include "battle_message.h"
#include "characters.h"
#include "data.h"
#include "battle_interface.h"
#include "pokedex.h"
#include "pokemon.h"
#include "random.h"
#include "sound.h"
#include "string_util.h"
#include "strings.h"
#include "text_window.h"
#include "quiz/quiz.h"
#include "quiz/trainer_scaling.h"
#include "quiz/questions_gen.h"
#include "quiz/route_completion.h"
#include "constants/maps.h"
#include "constants/moves.h"
#include "constants/songs.h"
#include "constants/pokemon.h"
#include "constants/trainers.h"
#include "constants/battle_string_ids.h"

// External references for trainer battles
extern u16 gTrainerBattleOpponent_A;
extern const struct Trainer gTrainers[];


// External reference to enemy party
extern struct Pokemon gEnemyParty[PARTY_SIZE];

#define QUIZ_ANSWER_COUNT 4

// Maximum questions we can store in the trainer pool
// This only needs to hold questions from species banks (12 species × 5 questions = 60)
// Not all questions from the CSV
#define QUIZ_POOL_MAX_QUESTIONS 100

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
    bool8 legendaryCapture;   // TRUE for wild legendary encounters (capture after 10 questions)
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
    u16 currentMapId;         // Map where encounter started (for topic-based selection)
    u8 currentSection;        // Section for this encounter (1-8)
    u8 currentQuestionIndex;  // Index within the bank for mastery tracking
    bool8 waitingForExplanationAck;  // TRUE while explanation is displayed, waiting for A
    u8 textScrollPage;        // Current page of question text (0-indexed)
    u8 textTotalPages;        // Total pages of question text
    u8 answerScrollPage;      // Current page of answer prompt (0-indexed)
    u8 answerTotalPages;      // Total pages of current answer prompt
    u8 explanationScrollPage; // Current page of explanation text (0-indexed)
    u8 explanationTotalPages; // Total pages of explanation text
    u8 displayMode;           // 0 = command menu (question), 1 = move selection (answers), 2 = explanation
};

static EWRAM_DATA struct QuizState sQuizState = {0};

// Prompt building strings
static const u8 sQuizAnswerLetters[] = _("ABCD");
static const u8 sQuizPromptPrefix[] = _("Use ");
static const u8 sQuizPromptMiddle[] = _(" to pick Answer ");
static const u8 sQuizPromptSuffix[] = _("?");
static const u8 sQuizNoQuestionText[] = _("No questions available.");

static u8 sQuizTextBuffer[256];      // Buffer for paginated output
static u8 sQuizFullAnswerText[512];  // Buffer for full answer prompt before pagination
static EWRAM_DATA const u8 *sPendingExplanation = NULL;  // Explanation to display after correct answer
static EWRAM_DATA bool8 sShowingFaintExplanation = FALSE;  // TRUE when showing explanation during faint (uses B_WIN_QUIZ_EXPLANATION)

// Forward declarations
static void Quiz_DisplayAnswerPage(void);
static void Quiz_DisplayQuestionPage(void);
static void Quiz_DisplayExplanationPage(void);
static void Quiz_EnableTransparency(void);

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

// Add questions from a topic pool to the gymPool
static u8 Quiz_AddTopicPoolToPool(const struct QuizTopicPool *pool, u8 count)
{
    u16 i;
    
    if (pool == NULL)
        return count;
    
    for (i = 0; i < pool->count && count < QUIZ_POOL_MAX_QUESTIONS; i++)
        sQuizState.gymPool[count++] = pool->questions[i];
    
    return count;
}

// Build question pool from gym's mastery topic pools
// Returns number of questions added to the pool
static u8 Quiz_BuildGymPool(u8 gymId)
{
    const struct QuizGymConfig *gymConfig;
    u8 count = 0;
    u8 i;
    
    gymConfig = Quiz_GetGymConfig(gymId);
    if (gymConfig == NULL || gymConfig->poolCount == 0)
        return 0;
    
    for (i = 0; i < gymConfig->poolCount && count < QUIZ_POOL_MAX_QUESTIONS; i++)
        count = Quiz_AddTopicPoolToPool(gymConfig->masteryPools[i], count);
    
    return count;
}

// Build question pool from current map's topic pools
// Returns number of questions added to the pool
static u8 Quiz_BuildMapPool(u16 mapId)
{
    const struct QuizMapConfig *mapConfig;
    u8 count = 0;
    u8 i;
    
    mapConfig = Quiz_GetMapConfig(mapId);
    if (mapConfig == NULL || mapConfig->topicCount == 0)
        return 0;
    
    for (i = 0; i < mapConfig->topicCount && count < QUIZ_POOL_MAX_QUESTIONS; i++)
        count = Quiz_AddTopicPoolToPool(mapConfig->topicPools[i], count);
    
    return count;
}

// Build aggregate question pool from all species banks (legacy fallback)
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

// Get gym ID (1-8) from gym map ID, returns 0 if not a gym
static u8 Quiz_GetGymIdFromMap(u16 mapId)
{
    switch (mapId)
    {
    case MAP_PEWTER_CITY_GYM:     return 1;
    case MAP_CERULEAN_CITY_GYM:   return 2;
    case MAP_VERMILION_CITY_GYM:  return 3;
    case MAP_CELADON_CITY_GYM:    return 4;
    case MAP_FUCHSIA_CITY_GYM:    return 5;
    case MAP_SAFFRON_CITY_GYM:    return 6;
    case MAP_CINNABAR_ISLAND_GYM: return 7;
    case MAP_VIRIDIAN_CITY_GYM:   return 8;
    default:                      return 0;
    }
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

// Select a random question from the trainer pool and remove it to prevent repeats
static const struct QuizQuestion *Quiz_SelectGymPoolQuestion(void)
{
    u8 index;
    const struct QuizQuestion *selected;
    
    if (sQuizState.gymPoolCount == 0)
        return NULL;
    
    index = Random() % sQuizState.gymPoolCount;
    selected = sQuizState.gymPool[index];
    
    // Remove the selected question by swapping with the last one and decrementing count
    // This prevents the same question from being asked again in this battle
    sQuizState.gymPoolCount--;
    if (index < sQuizState.gymPoolCount)
        sQuizState.gymPool[index] = sQuizState.gymPool[sQuizState.gymPoolCount];
    
    return selected;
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

static u8 Quiz_GetTrainerQuestionsRequired(u16 species, enum QuizTrainerTier trainerTier, bool8 isLastPokemon, u8 trainerClass)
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

    // Elite Four and Champion bonuses
    if (trainerClass == TRAINER_CLASS_ELITE_FOUR)
        requiredQuestions += 3;
    else if (trainerClass == TRAINER_CLASS_CHAMPION)
        requiredQuestions += 5;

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

#define QUIZ_LINES_PER_PAGE 3  // Lines of text per scroll page

// Count number of lines in text (number of newlines + 1)
static u8 Quiz_CountTextLines(const u8 *text)
{
    u8 lines = 1;
    while (*text != EOS)
    {
        if (*text == CHAR_NEWLINE)
            lines++;
        text++;
    }
    return lines;
}

// Extract text for a specific page (0-indexed) into sQuizTextBuffer
// Returns TRUE if there's more text after this page
static bool8 Quiz_GetTextPage(const u8 *fullText, u8 page)
{
    const u8 *src = fullText;
    u8 *dst = sQuizTextBuffer;
    u8 startLine = page * QUIZ_LINES_PER_PAGE;
    u8 currentLine = 0;
    u8 linesOnPage = 0;
    bool8 hasMoreText = FALSE;
    
    // Skip to start line
    while (*src != EOS && currentLine < startLine)
    {
        if (*src == CHAR_NEWLINE)
            currentLine++;
        src++;
    }
    
    // Copy lines for this page
    while (*src != EOS && linesOnPage < QUIZ_LINES_PER_PAGE)
    {
        if (*src == CHAR_NEWLINE)
        {
            linesOnPage++;
            if (linesOnPage < QUIZ_LINES_PER_PAGE)
            {
                *dst++ = *src;  // Include newline between lines on same page
            }
        }
        else
        {
            *dst++ = *src;
        }
        src++;
    }
    *dst = EOS;
    
    // Check if there's more text
    hasMoreText = (*src != EOS);
    
    return hasMoreText;
}

// Enable semi-transparency for quiz window (BG0)
static void Quiz_EnableTransparency(void)
{
    // Set BG0 as blend target 1, all other layers as target 2
    // BLDALPHA_BLEND(14, 2) = ~90% quiz window, ~10% background showing through
    SetGpuReg(REG_OFFSET_BLDCNT, BLDCNT_TGT1_BG0 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG1 | BLDCNT_TGT2_BG2 | BLDCNT_TGT2_BG3);
    SetGpuReg(REG_OFFSET_BLDALPHA, BLDALPHA_BLEND(14, 2));
}

// Display the current page of question text to the appropriate window
static void Quiz_DisplayQuestionPage(void)
{
    u8 windowId;
    
    if (sQuizState.currentQuestion == NULL)
        return;
    
    // Calculate total pages if not set
    if (sQuizState.textTotalPages == 0)
        sQuizState.textTotalPages = (Quiz_CountTextLines(sQuizState.currentQuestion->prompt) + QUIZ_LINES_PER_PAGE - 1) / QUIZ_LINES_PER_PAGE;
    
    // Extract current page
    Quiz_GetTextPage(sQuizState.currentQuestion->prompt, sQuizState.textScrollPage);
    
    // Display to appropriate window based on current screen
    // displayMode: 0 = command menu (B_WIN_QUIZ), 1 = move selection (B_WIN_QUIZ_ANSWERS)
    windowId = (sQuizState.displayMode == 0) ? B_WIN_QUIZ : B_WIN_QUIZ_ANSWERS;
    BattlePutTextOnWindow(sQuizTextBuffer, windowId);
    
    // Enable transparency effect
    Quiz_EnableTransparency();
}

// Display current page of explanation text
static void Quiz_DisplayExplanationPage(void)
{
    if (sPendingExplanation == NULL)
        return;
    
    Quiz_GetTextPage(sPendingExplanation, sQuizState.explanationScrollPage);
    BattlePutTextOnWindow(sQuizTextBuffer, B_WIN_QUIZ);
    Quiz_EnableTransparency();
}

// Scroll to next page and redisplay (returns TRUE if scrolled)
bool8 Quiz_ScrollNextPage(void)
{
    // Handle explanation scrolling when waiting for acknowledgment
    if (sQuizState.displayMode == 2 || sQuizState.waitingForExplanationAck)
    {
        if (sPendingExplanation == NULL)
            return FALSE;
        
        if (sQuizState.explanationTotalPages <= 1)
            return FALSE;
        
        PlaySE(SE_SELECT);
        
        sQuizState.explanationScrollPage++;
        if (sQuizState.explanationScrollPage >= sQuizState.explanationTotalPages)
            sQuizState.explanationScrollPage = 0;
        
        // Display in B_WIN_QUIZ (visible at command menu, BG0_Y=160)
        Quiz_GetTextPage(sPendingExplanation, sQuizState.explanationScrollPage);
        BattlePutTextOnWindow(sQuizTextBuffer, B_WIN_QUIZ);
        Quiz_EnableTransparency();
        return TRUE;
    }
    
    if (sQuizState.currentQuestion == NULL)
        return FALSE;
    
    if (sQuizState.displayMode == 0)
    {
        // Command menu: scroll question pages
        if (sQuizState.textTotalPages == 0)
            sQuizState.textTotalPages = (Quiz_CountTextLines(sQuizState.currentQuestion->prompt) + QUIZ_LINES_PER_PAGE - 1) / QUIZ_LINES_PER_PAGE;
        
        if (sQuizState.textTotalPages <= 1)
            return FALSE;
        
        PlaySE(SE_SELECT);
        
        sQuizState.textScrollPage++;
        if (sQuizState.textScrollPage >= sQuizState.textTotalPages)
            sQuizState.textScrollPage = 0;
        
        Quiz_DisplayQuestionPage();
    }
    else if (sQuizState.displayMode == 1)
    {
        // Move selection: scroll answer pages
        if (sQuizState.answerTotalPages <= 1)
            return FALSE;
        
        PlaySE(SE_SELECT);
        
        sQuizState.answerScrollPage++;
        if (sQuizState.answerScrollPage >= sQuizState.answerTotalPages)
            sQuizState.answerScrollPage = 0;
        
        Quiz_DisplayAnswerPage();
    }
    
    return TRUE;
}

// Set display mode for move selection screen
void Quiz_SetMoveSelectionMode(void)
{
    sQuizState.displayMode = 1;
    sQuizState.textScrollPage = 0;  // Reset to first page when entering move selection
    
    // Ensure total pages is calculated (in case we skipped command menu somehow)
    if (sQuizState.currentQuestion != NULL && sQuizState.textTotalPages == 0)
        sQuizState.textTotalPages = (Quiz_CountTextLines(sQuizState.currentQuestion->prompt) + QUIZ_LINES_PER_PAGE - 1) / QUIZ_LINES_PER_PAGE;
}

// Build full answer prompt into sQuizFullAnswerText
static void Quiz_BuildFullAnswerPrompt(u8 moveSlot, u16 moveId)
{
    u8 *cursor;

    if (sQuizState.currentQuestion == NULL)
        return;

    // Build full answer prompt: "Use [MOVE] to pick Answer [A]?\n[choice text]"
    cursor = StringCopy(sQuizFullAnswerText, sQuizPromptPrefix);
    cursor = StringAppend(cursor, gMoveNames[moveId]);
    cursor = StringAppend(cursor, sQuizPromptMiddle);
    cursor[0] = sQuizAnswerLetters[moveSlot];
    cursor[1] = EOS;
    cursor = StringAppend(cursor, sQuizPromptSuffix);
    cursor[0] = CHAR_NEWLINE;
    cursor[1] = EOS;
    StringAppend(cursor, sQuizState.currentQuestion->choices[moveSlot]);
    
    // Calculate total pages for this answer
    sQuizState.answerTotalPages = (Quiz_CountTextLines(sQuizFullAnswerText) + QUIZ_LINES_PER_PAGE - 1) / QUIZ_LINES_PER_PAGE;
    sQuizState.answerScrollPage = 0;
}

// Display current page of answer prompt
// Display current page of answer prompt
static void Quiz_DisplayAnswerPage(void)
{
    if (sQuizState.currentQuestion == NULL)
        return;
    
    Quiz_GetTextPage(sQuizFullAnswerText, sQuizState.answerScrollPage);
    BattlePutTextOnWindow(sQuizTextBuffer, B_WIN_QUIZ_ANSWERS);
    
    // Enable transparency effect
    Quiz_EnableTransparency();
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
    sQuizState.legendaryCapture = FALSE;
    sQuizState.trainerTier = QUIZ_TRAINER_TIER_REGULAR;
    sQuizState.trainerQuestionSource = QUIZ_TRAINER_QUESTION_SOURCE_NONE;

    // Wild legendary encounters are treated as special trainer encounters with capture at end
    if (!isTrainerBattle && Quiz_IsLegendarySpecies(species))
    {
        isTrainerBattle = TRUE;
        isSpecialTrainer = TRUE;
        sQuizState.isTrainerBattle = TRUE;
        sQuizState.legendaryCapture = TRUE;  // Triggers capture after all questions answered
    }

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

        sQuizState.gymQuestionsRequired = Quiz_GetTrainerQuestionsRequired(species, trainerTier, isLastPokemon, trainerClass);
        sQuizState.gymQuestionsAnswered = 0;

        if (sQuizState.gymQuestionsRequired > 1)
        {
            u16 currentMapId = (mapGroup << 8) | mapNum;
            u8 gymId;
            
            sQuizState.isGymLeader = TRUE;
            sQuizState.currentMapId = currentMapId;
            sQuizState.currentSection = Quiz_GetCurrentSection();

            if (sQuizState.trainerQuestionSource == QUIZ_TRAINER_QUESTION_SOURCE_POOL)
            {
                // For gym leaders, use gym-specific topic pools from Quiz_GetGymConfig
                // For other trainers, use map topic pools
                gymId = Quiz_GetGymIdFromMap(currentMapId);
                
                if (gymId > 0 && trainerClass == TRAINER_CLASS_LEADER)
                {
                    // Gym leader: use gym mastery pools
                    if (sQuizState.gymPoolCount == 0 || sQuizState.trainerPoolType != QUIZ_POOL_AREA)
                        sQuizState.gymPoolCount = Quiz_BuildGymPool(gymId);
                    sQuizState.trainerPoolType = QUIZ_POOL_AREA;
                }
                else
                {
                    // Other pool-based trainers: use map topic pools or full pool
                    if (sQuizState.gymPoolCount == 0)
                    {
                        sQuizState.gymPoolCount = Quiz_BuildMapPool(currentMapId);
                        if (sQuizState.gymPoolCount == 0)
                            sQuizState.gymPoolCount = Quiz_BuildFullPool();
                    }
                    sQuizState.trainerPoolType = QUIZ_POOL_ALL;
                }
                sQuizState.currentBank = NULL;
            }
            else
            {
                bank = Quiz_GetBank(species);
                if (bank == NULL || bank->count == 0)
                {
                    // Fallback to pool if species has no bank (e.g., Geodude in gym)
                    sQuizState.trainerQuestionSource = QUIZ_TRAINER_QUESTION_SOURCE_POOL;
                    gymId = Quiz_GetGymIdFromMap(currentMapId);
                    if (gymId > 0 && trainerClass == TRAINER_CLASS_LEADER)
                    {
                        if (sQuizState.gymPoolCount == 0)
                            sQuizState.gymPoolCount = Quiz_BuildGymPool(gymId);
                        sQuizState.trainerPoolType = QUIZ_POOL_AREA;
                    }
                    else
                    {
                        if (sQuizState.gymPoolCount == 0)
                        {
                            sQuizState.gymPoolCount = Quiz_BuildMapPool(currentMapId);
                            if (sQuizState.gymPoolCount == 0)
                                sQuizState.gymPoolCount = Quiz_BuildFullPool();
                        }
                        sQuizState.trainerPoolType = QUIZ_POOL_ALL;
                    }
                    sQuizState.currentBank = NULL;
                }
                else
                {
                    sQuizState.currentBank = bank;
                    sQuizState.trainerPoolType = QUIZ_POOL_NONE;
                }
            }

            sQuizState.currentQuestion = Quiz_SelectTrainerQuestion();
            if (sQuizState.currentQuestion != NULL)
                sQuizState.active = TRUE;

            return;
        }

        // Single-question trainer battle - use map's topic pool, fallback to species bank
        {
            u16 currentMapId = (mapGroup << 8) | mapNum;
            
            sQuizState.currentMapId = currentMapId;
            sQuizState.currentSection = Quiz_GetCurrentSection();
            
            // Try map topic pool first for single-question trainers
            sQuizState.currentQuestion = Quiz_GetRandomQuestionForMap(currentMapId);
            
            if (sQuizState.currentQuestion != NULL)
            {
                sQuizState.currentQuestionIndex = 0xFF;  // From topic pool
                sQuizState.active = TRUE;
                return;
            }
            
            // Fallback to species bank
            bank = Quiz_GetBank(species);
            if (bank != NULL && bank->count > 0)
            {
                questionIndex = Random() % bank->count;
                sQuizState.currentBank = bank;
                sQuizState.currentQuestion = bank->questions[questionIndex];
                sQuizState.currentQuestionIndex = questionIndex;
                sQuizState.active = TRUE;
                return;
            }
            
            // Final fallback to full pool
            if (sQuizState.gymPoolCount == 0)
                sQuizState.gymPoolCount = Quiz_BuildFullPool();
            sQuizState.trainerPoolType = QUIZ_POOL_ALL;
            sQuizState.trainerQuestionSource = QUIZ_TRAINER_QUESTION_SOURCE_POOL;
            sQuizState.currentQuestion = Quiz_SelectGymPoolQuestion();
            if (sQuizState.currentQuestion != NULL)
                sQuizState.active = TRUE;
            return;
        }
    }
    
    // Wild battle logic below
    
    // Store current map and section for topic-based question selection
    sQuizState.currentMapId = (mapGroup << 8) | mapNum;
    sQuizState.currentSection = Quiz_GetCurrentSection();
    
    bank = Quiz_GetBank(species);
    
    // Check current state
    state = Quiz_GetSpeciesState(species);
    
    // If already cleared, no quiz
    if (state == QUIZ_STATE_CLEARED)
        return;
    
    // If CAPTURE_PENDING, start capture quiz (all questions from species bank)
    if (state == QUIZ_STATE_CAPTURE_PENDING)
    {
        if (bank == NULL || bank->count == 0)
            return;
        Quiz_InitCaptureQuiz(species, bank);
        return;
    }
    
    // Learning mode: select question from current map's topic pool
    // This enables section-based learning progression
    sQuizState.currentQuestion = Quiz_GetRandomQuestionForMap(sQuizState.currentMapId);
    
    // Fallback to species bank if no topic pool available for this map
    if (sQuizState.currentQuestion == NULL)
    {
        if (bank == NULL || bank->count == 0)
            return;
        
        // Select unmastered question from species bank
        questionIndex = Quiz_SelectUnmasteredQuestion(species, bank);
        
        if (questionIndex == 0xFF)
        {
            // All questions mastered! Transition to CAPTURE_PENDING
            Quiz_SetSpeciesState(species, QUIZ_STATE_CAPTURE_PENDING);
            return;
        }
        
        sQuizState.currentBank = bank;
        sQuizState.currentQuestion = bank->questions[questionIndex];
        sQuizState.currentQuestionIndex = questionIndex;
    }
    else
    {
        // Topic pool question - no specific index tracking
        // Store bank reference for mastery checks if available
        sQuizState.currentBank = bank;
        sQuizState.currentQuestionIndex = 0xFF;  // Not from species bank
    }
    
    // Set state to MASTERING if not already
    if (state == QUIZ_STATE_NONE)
        Quiz_SetSpeciesState(species, QUIZ_STATE_MASTERING);
    
    sQuizState.active = TRUE;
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
    sQuizState.legendaryCapture = FALSE;
    sQuizState.gymQuestionsRequired = 0;
    sQuizState.gymQuestionsAnswered = 0;
    sQuizState.gymPoolCount = 0;
    sQuizState.currentEnemyPartyIndex = 0;
    sQuizState.trainerQuestionSource = QUIZ_TRAINER_QUESTION_SOURCE_NONE;
    sQuizState.trainerPoolType = QUIZ_POOL_NONE;
    sQuizState.trainerTier = QUIZ_TRAINER_TIER_REGULAR;
    sQuizState.turnResult = QUIZ_TURN_NONE;
    sQuizState.currentQuestion = NULL;
    sQuizState.currentMapId = 0;
    sQuizState.currentSection = 0;
    sQuizState.waitingForExplanationAck = FALSE;
    sPendingExplanation = NULL;
    sShowingFaintExplanation = FALSE;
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
    
    // If waiting for explanation acknowledgment, display the explanation
    // The player needs to press A to continue, R to scroll
    if (sQuizState.waitingForExplanationAck && sPendingExplanation != NULL)
    {
        sQuizState.displayMode = 2;  // Explanation mode
        sQuizState.explanationScrollPage = 0;
        sQuizState.explanationTotalPages = (Quiz_CountTextLines(sPendingExplanation) + QUIZ_LINES_PER_PAGE - 1) / QUIZ_LINES_PER_PAGE;
        Quiz_DisplayExplanationPage();
        return;
    }
    
    if (sQuizState.currentQuestion == NULL)
    {
        BattlePutTextOnWindow(sQuizNoQuestionText, B_WIN_QUIZ);
        return;
    }

    sQuizState.lastHoverIndex = 0xFF;
    sQuizState.turnResult = QUIZ_TURN_NONE;
    sQuizState.textScrollPage = 0;  // Reset to first page
    sQuizState.displayMode = 0;     // Question mode
    
    // Calculate total pages and display first page
    sQuizState.textTotalPages = (Quiz_CountTextLines(sQuizState.currentQuestion->prompt) + QUIZ_LINES_PER_PAGE - 1) / QUIZ_LINES_PER_PAGE;
    Quiz_DisplayQuestionPage();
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
    
    // Build full answer prompt and calculate pages
    Quiz_BuildFullAnswerPrompt(moveSlot, moveId);
    
    // Display first page of answer
    Quiz_DisplayAnswerPage();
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
            // Trainer multi-question mode: track correct answers
            sQuizState.gymQuestionsAnswered++;
            
            if (sQuizState.gymQuestionsAnswered >= sQuizState.gymQuestionsRequired)
            {
                // All required questions answered correctly
                if (sQuizState.legendaryCapture)
                {
                    // Wild legendary: trigger capture instead of attack
                    sQuizState.turnResult = QUIZ_TURN_CAPTURE_SUCCESS;
                    Quiz_SetSpeciesState(sQuizState.currentSpecies, QUIZ_STATE_CLEARED);
                }
                else
                {
                    // Normal trainer: attack succeeds
                    sQuizState.turnResult = QUIZ_TURN_GYM_ALL_CORRECT;
                }
                
                // Store explanation for display when command menu appears
                if (sQuizState.currentQuestion->explanation != NULL
                    && sQuizState.currentQuestion->explanation[0] != EOS)
                {
                    sPendingExplanation = sQuizState.currentQuestion->explanation;
                    sQuizState.waitingForExplanationAck = TRUE;
                }
            }
            else
            {
                // More questions remain this turn
                sQuizState.turnResult = QUIZ_TURN_GYM_CORRECT;
                
                // Store explanation BEFORE selecting new question
                if (sQuizState.currentQuestion->explanation != NULL
                    && sQuizState.currentQuestion->explanation[0] != EOS)
                {
                    sPendingExplanation = sQuizState.currentQuestion->explanation;
                    sQuizState.waitingForExplanationAck = TRUE;
                }
                
                // Select a new question for the next round
                sQuizState.currentQuestion = Quiz_SelectTrainerQuestion();
                sQuizState.lastHoverIndex = 0xFF;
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
            
            // Store explanation for display when command menu appears
            if (sQuizState.currentQuestion->explanation != NULL
                && sQuizState.currentQuestion->explanation[0] != EOS)
            {
                sPendingExplanation = sQuizState.currentQuestion->explanation;
                sQuizState.waitingForExplanationAck = TRUE;
            }
        }
        else
        {
            // Learning mode: update mastery based on question source
            sQuizState.turnResult = QUIZ_TURN_CORRECT;
            
            // Only update species mastery if question came from species bank
            // (currentQuestionIndex != 0xFF means it's from species bank)
            if (sQuizState.currentQuestionIndex != 0xFF && sQuizState.currentBank != NULL)
            {
                u8 mask;
                
                // Update mastery - set bit for this question
                mask = Quiz_GetMasteryMask(sQuizState.currentSpecies);
                mask |= (1 << sQuizState.currentQuestionIndex);
                Quiz_SetMasteryMask(sQuizState.currentSpecies, mask);
                
                // Check if all questions now mastered (for capture readiness)
                if (Quiz_CountUnmasteredQuestions(sQuizState.currentSpecies, sQuizState.currentBank) == 0)
                {
                    Quiz_SetSpeciesState(sQuizState.currentSpecies, QUIZ_STATE_CAPTURE_PENDING);
                }
            }
            // For topic pool questions, just show correct - mastery tracked separately
            // Capture readiness is checked when species bank questions are exhausted
            
            // Store explanation for display when command menu appears
            if (sQuizState.currentQuestion->explanation != NULL 
                && sQuizState.currentQuestion->explanation[0] != EOS)
            {
                sPendingExplanation = sQuizState.currentQuestion->explanation;
                sQuizState.waitingForExplanationAck = TRUE;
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
            if (sQuizState.legendaryCapture)
            {
                // Wild legendary: wrong answer causes flee
                sQuizState.turnResult = QUIZ_TURN_CAPTURE_FAIL;
            }
            else
            {
                sQuizState.turnResult = QUIZ_TURN_GYM_WRONG;
                // Select a new question for the next turn so player doesn't see the same one
                sQuizState.currentQuestion = Quiz_SelectTrainerQuestion();
                sQuizState.lastHoverIndex = 0xFF;
            }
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
// Save Data Functions (V2 - Section-aware)
// ============================================

void Quiz_InitSaveDataV2(void)
{
    u8 i, j;
    
    gSaveBlock1Ptr->quizDataV2.version = 2;
    gSaveBlock1Ptr->quizDataV2.currentSection = 1;
    
    // Clear all section data
    for (i = 0; i < QUIZ_NUM_SECTIONS; i++)
    {
        for (j = 0; j < QUIZ_CLEARED_BYTES_PER_SECTION; j++)
            gSaveBlock1Ptr->quizDataV2.sectionCleared[i][j] = 0;
        for (j = 0; j < QUIZ_MASTERY_SLOTS_PER_SECTION; j++)
            gSaveBlock1Ptr->quizDataV2.masteryMask[i][j] = 0;
    }
}

void Quiz_MigrateSaveData(void)
{
    u8 version = gSaveBlock1Ptr->quizDataV2.version;
    
    if (version == 0 || version == 1)
    {
        // Initialize V2 structure
        Quiz_InitSaveDataV2();
        
        // Note: We lose old mastery data during migration since
        // V1 used species-indexed slots and V2 uses section+species.
        // This is acceptable - player starts fresh on section system.
        
        gSaveBlock1Ptr->quizDataV2.version = 2;
    }
}

bool8 Quiz_IsSpeciesClearedInSection(u16 species, u8 section)
{
    u8 byteIndex, bitIndex;
    
    if (section == 0 || section > QUIZ_NUM_SECTIONS)
        return FALSE;
    if (species == 0 || species >= 160)  // Only track first 160 species
        return FALSE;
    
    byteIndex = species / 8;
    bitIndex = species % 8;
    
    return (gSaveBlock1Ptr->quizDataV2.sectionCleared[section - 1][byteIndex] >> bitIndex) & 1;
}

void Quiz_SetSpeciesClearedInSection(u16 species, u8 section, bool8 cleared)
{
    u8 byteIndex, bitIndex;
    
    if (section == 0 || section > QUIZ_NUM_SECTIONS)
        return;
    if (species == 0 || species >= 160)
        return;
    
    byteIndex = species / 8;
    bitIndex = species % 8;
    
    if (cleared)
        gSaveBlock1Ptr->quizDataV2.sectionCleared[section - 1][byteIndex] |= (1 << bitIndex);
    else
        gSaveBlock1Ptr->quizDataV2.sectionCleared[section - 1][byteIndex] &= ~(1 << bitIndex);
}

u8 Quiz_GetMasteryMaskInSection(u16 species, u8 section)
{
    u8 slot;
    
    if (section == 0 || section > QUIZ_NUM_SECTIONS)
        return 0;
    
    slot = species % QUIZ_MASTERY_SLOTS_PER_SECTION;
    return gSaveBlock1Ptr->quizDataV2.masteryMask[section - 1][slot];
}

void Quiz_SetMasteryMaskInSection(u16 species, u8 section, u8 mask)
{
    u8 slot;
    
    if (section == 0 || section > QUIZ_NUM_SECTIONS)
        return;
    
    slot = species % QUIZ_MASTERY_SLOTS_PER_SECTION;
    gSaveBlock1Ptr->quizDataV2.masteryMask[section - 1][slot] = mask;
}

u8 Quiz_GetSpeciesStateInSection(u16 species, u8 section)
{
    // In V2, state is derived from cleared status
    // CLEARED if bit set, otherwise NONE (mastering handled separately)
    if (Quiz_IsSpeciesClearedInSection(species, section))
        return QUIZ_STATE_CLEARED;
    return QUIZ_STATE_NONE;
}

void Quiz_SetSpeciesStateInSection(u16 species, u8 section, u8 state)
{
    // In V2, only track CLEARED state via bit
    // Other states are runtime-only
    if (state == QUIZ_STATE_CLEARED)
        Quiz_SetSpeciesClearedInSection(species, section, TRUE);
}

// ============================================
// Save Data Functions (use current section)
// ============================================

// Map species ID to save slot (0-30) - V1 compatibility
static u8 Quiz_GetSaveIndex(u16 species)
{
    // Simple mapping using modulo
    // Limited to 31 slots due to SaveBlock1 padding constraints
    return species % QUIZ_SAVE_MAX_SPECIES;
}

void Quiz_InitSaveData(void)
{
    Quiz_InitSaveDataV2();
}

u8 Quiz_GetMasteryMask(u16 species)
{
    u8 section = Quiz_GetCurrentSection();
    return Quiz_GetMasteryMaskInSection(species, section);
}

void Quiz_SetMasteryMask(u16 species, u8 mask)
{
    u8 section = Quiz_GetCurrentSection();
    Quiz_SetMasteryMaskInSection(species, section, mask);
}

u8 Quiz_GetSpeciesState(u16 species)
{
    u8 section = Quiz_GetCurrentSection();
    return Quiz_GetSpeciesStateInSection(species, section);
}

void Quiz_SetSpeciesState(u16 species, u8 state)
{
    u8 section = Quiz_GetCurrentSection();
    Quiz_SetSpeciesStateInSection(species, section, state);
    
    // Invalidate completion cache when species becomes cleared
    if (state == QUIZ_STATE_CLEARED)
    {
        InvalidateCompletionCache();
        CheckAndShowTerrainCompletionMessage(species);
    }
}

// ============================================
// Mastery Counting Functions (Section-Aware)
// ============================================

// Count how many questions are mastered for this species in current section
u8 Quiz_CountMasteredQuestionsForSpecies(u16 species)
{
    u8 mask = Quiz_GetMasteryMask(species);  // Uses current section internally
    u8 count = 0;
    u8 i;
    
    // Count set bits in the mastery mask
    for (i = 0; i < 8; i++)
    {
        if (mask & (1 << i))
            count++;
    }
    
    return count;
}

// ============================================
// Encounter Filter Functions
// ============================================

bool8 Quiz_IsSpeciesCleared(u16 species)
{
    u8 section = Quiz_GetCurrentSection();
    return Quiz_IsSpeciesClearedInSection(species, section);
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
    // Return 0 - encounter labels handled via QuizHooks_GetEncounterType instead
    // The STRINGID_QUIZ_* constants were never added to battle_string_ids.h
    (void)0;  // Suppress unused variable warnings
    return 0;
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
    sShowingFaintExplanation = FALSE;
    sQuizState.waitingForExplanationAck = FALSE;
    sPendingExplanation = NULL;
    sQuizState.displayMode = 0;  // Reset to question mode
}

// Display explanation in B_WIN_QUIZ (used when command menu is shown)
void Quiz_ShowPendingExplanation(void)
{
    if (!sQuizState.waitingForExplanationAck || sPendingExplanation == NULL)
        return;
    
    sQuizState.displayMode = 2;  // Explanation mode
    sQuizState.explanationScrollPage = 0;
    sQuizState.explanationTotalPages = (Quiz_CountTextLines(sPendingExplanation) + QUIZ_LINES_PER_PAGE - 1) / QUIZ_LINES_PER_PAGE;
    sShowingFaintExplanation = TRUE;
    
    // Display explanation text to B_WIN_QUIZ (visible at command menu, BG0_Y=160)
    Quiz_GetTextPage(sPendingExplanation, sQuizState.explanationScrollPage);
    BattlePutTextOnWindow(sQuizTextBuffer, B_WIN_QUIZ);
    Quiz_EnableTransparency();
}
