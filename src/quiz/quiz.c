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
#include "quiz/gym_lock.h"
#include "quiz/quiz_timer.h"
#include "quiz/quiz_stats.h"
#include "quiz/questions_gen.h"
#include "quiz/questions_201u_gen.h"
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
    u8 shuffleMap[4];         // Maps display position to actual choice index for answer randomization
    u8 lastVerdict;           // Header for the explanation screen (enum QuizVerdict)
    u8 wrongStreak;           // Wrong answers in a row in trainer multi-question mode
    u8 progressHalves;        // Trainer battles: damage dealt to the current foe, in half questions
    u8 lastHitFlags;          // QUIZ_HIT_* for the last right answer
    u8 poolSection;           // GH 201-U pool this battle draws from (section 1-8 or an area), 0 = old banks
    u8 scenarioPart;          // Gym leader scenario: the part being asked (0 = part a)
    const struct Quiz201UScenario *scenario;  // Gym leader scenario for the current Pokemon, or NULL
};

static EWRAM_DATA struct QuizState sQuizState = {0};

// Questions rolled for the Johto species met in this battle (Quiz_RollRandomBank)
#define QUIZ_RANDOM_BANK_SIZE 3
static EWRAM_DATA const struct QuizQuestion *sRandomBankQuestions[QUIZ_RANDOM_BANK_SIZE] = {NULL};
static const struct QuizBank sRandomBank = { sRandomBankQuestions, QUIZ_RANDOM_BANK_SIZE };

// Prompt building strings
static const u8 sQuizAnswerLetters[] = _("ABCD");
static const u8 sQuizPromptPrefix[] = _("Use ");
static const u8 sQuizPromptMiddle[] = _(" to pick Answer ");
static const u8 sQuizPromptSuffix[] = _("?");
static const u8 sQuizNoQuestionText[] = _("No questions available.");

static u8 sQuizTextBuffer[256];      // Buffer for paginated output
static u8 sQuizFullAnswerText[512];  // Buffer for full answer prompt before pagination
static EWRAM_DATA const u8 *sPendingExplanation = NULL;  // Explanation to display after correct answer
static EWRAM_DATA const u8 *sPendingRightAnswer = NULL;  // Text of the right answer, shown after a miss
static EWRAM_DATA bool8 sShowingFaintExplanation = FALSE;  // TRUE when showing explanation during faint (uses B_WIN_QUIZ_EXPLANATION)

// Forward declarations
static void Quiz_DisplayAnswerPage(void);
static void Quiz_DisplayQuestionPage(void);
static void Quiz_DisplayExplanationPage(void);
static void Quiz_EnableTransparency(void);

// Phase 15: Global mastery function forward declarations
u8 Quiz_GetMasteryCount(u16 species);
void Quiz_SetMasteryCount(u16 species, u8 count);
u8 Quiz_GetSpeciesState(u16 species);
void Quiz_SetSpeciesState(u16 species, u8 state);
void Quiz_SetSpeciesCleared(u16 species, bool8 cleared);

// Shuffle answer positions using Fisher-Yates algorithm
// This randomizes the order answers appear so players can't memorize positions
static void Quiz_ShuffleAnswers(void)
{
    u8 i, j, temp;
    
    // Initialize shuffle map to identity (0, 1, 2, 3)
    for (i = 0; i < QUIZ_ANSWER_COUNT; i++)
        sQuizState.shuffleMap[i] = i;
    
    // Fisher-Yates shuffle
    for (i = QUIZ_ANSWER_COUNT - 1; i > 0; i--)
    {
        j = Random() % (i + 1);
        temp = sQuizState.shuffleMap[i];
        sQuizState.shuffleMap[i] = sQuizState.shuffleMap[j];
        sQuizState.shuffleMap[j] = temp;
    }
}

// Phase 15: Section tracking stub (global species tracking ignores sections)
// This will be removed when section_config.c is fully deprecated
static u8 Quiz_GetCurrentSection(void)
{
    // Return 1 as default - sections are ignored in global tracking
    return 1;
}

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

// POKE-PALACE: Topic pool functions removed in Phase 15.
// Questions now come from species banks via Quiz_GetBank().
// These stubs exist for any remaining callers.

static u8 Quiz_BuildGymPool(u8 gymId)
{
    // Gym questions now use Quiz_BuildAreaPool() as fallback
    (void)gymId;
    return 0;
}

static u8 Quiz_BuildMapPool(u16 mapId)
{
    // Map questions now use species banks
    (void)mapId;
    return 0;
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
    return QuizGym_GetGymIdForMap(mapId);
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

// ============================================
// GH 201-U section pools
// ============================================
// A section that has GH 201-U questions (gQuiz201UPools, from
// data/questions/questions_201u.csv) asks them in every trainer battle on its
// maps: route and city trainers from the trainer tier, gym trainers from the
// gym tier first, and the gym leader works through one exam-style scenario
// per Pokemon. Sections without 201-U questions yet keep the old species banks.

extern u8 Quiz_GetSectionForMap(u16 mapId);  // section_config.c
extern bool8 Quiz_IsReviewMap(u16 mapId);    // section_config.c

// Pool for this map's trainers when it has GH 201-U questions, else 0.
// An area (a few maps that carry one topic block) wins over the map's section.
static u8 Quiz_Get201USection(u16 mapId)
{
    u8 section = Quiz201U_GetAreaForMap(mapId);

    if (section != 0 && gQuiz201UPools[section][QUIZ_201U_TIER_TRAINER].count != 0)
        return section;
    section = Quiz_GetSectionForMap(mapId);
    if (section == 0 || section > QUIZ_201U_NUM_SECTIONS)
        return 0;
    if (gQuiz201UPools[section][QUIZ_201U_TIER_TRAINER].count == 0)
        return 0;
    return section;
}

static u8 Quiz_Add201UPool(u8 section, u8 tier, u8 count)
{
    const struct Quiz201UPool *pool = &gQuiz201UPools[section][tier];
    u16 i;

    for (i = 0; i < pool->count && count < QUIZ_POOL_MAX_QUESTIONS; i++)
        sQuizState.gymPool[count++] = pool->questions[i];
    return count;
}

// Set up the pool once per battle. In a gym the gym-tier questions go first;
// when a pool runs dry it is refilled from the section's trainer tier.
static void Quiz_Start201UPool(u8 section, bool8 inGym)
{
    if (sQuizState.poolSection == section)
        return;
    sQuizState.poolSection = section;
    sQuizState.gymPoolCount = 0;
    if (inGym)
        sQuizState.gymPoolCount = Quiz_Add201UPool(section, QUIZ_201U_TIER_GYM, 0);
    if (sQuizState.gymPoolCount == 0)
        sQuizState.gymPoolCount = Quiz_Add201UPool(section, QUIZ_201U_TIER_TRAINER, 0);
}

// ============================================
// Elite Four mock exam
// ============================================
// The League is the mock exam. Each Elite Four member asks the gym-tier
// questions of two sections (Lorelei 1-2, Bruno 3-4, Agatha 5-6, Lance 7-8)
// and the Champion mixes all eight. The Champion's last Pokemon asks the
// final (five-part) gym scenario of the player's weakest section on GRADES.
// Weak topics hit "not very effective", so that Pokemon takes longer.

#define QUIZ_MOCK_EXAM_CHAMPION 5
#define QUIZ_MOCK_EXAM_REVIEW   6     // post-game Sevii 4-7 trainers: every section, trainer tier too
#define QUIZ_POOL_MOCK_FLAG     0x80  // poolSection value: QUIZ_POOL_MOCK_FLAG | exam

static u8 Quiz_GetMockExam(u16 mapId, u8 trainerClass)
{
    if (trainerClass == TRAINER_CLASS_CHAMPION)
        return QUIZ_MOCK_EXAM_CHAMPION;
    if (trainerClass != TRAINER_CLASS_ELITE_FOUR)
        return 0;
    switch (mapId)
    {
    case MAP_POKEMON_LEAGUE_LORELEIS_ROOM: return 1;
    case MAP_POKEMON_LEAGUE_BRUNOS_ROOM:   return 2;
    case MAP_POKEMON_LEAGUE_AGATHAS_ROOM:  return 3;
    case MAP_POKEMON_LEAGUE_LANCES_ROOM:   return 4;
    default:                               return QUIZ_MOCK_EXAM_CHAMPION;
    }
}

static bool8 Quiz_MockExamHasSection(u8 exam, u8 section)
{
    if (exam >= QUIZ_MOCK_EXAM_CHAMPION)
        return TRUE;
    return section == exam * 2 - 1 || section == exam * 2;
}

// Adds a pool's questions, keeping a fair random sample once the battle pool
// is full, so late sections are not crowded out by early ones.
static u8 Quiz_AddMockPool(const struct Quiz201UPool *pool, u8 count, u16 *seen)
{
    u16 i, j;

    for (i = 0; i < pool->count; i++)
    {
        (*seen)++;
        if (count < QUIZ_POOL_MAX_QUESTIONS)
        {
            sQuizState.gymPool[count++] = pool->questions[i];
        }
        else
        {
            j = Random() % *seen;
            if (j < QUIZ_POOL_MAX_QUESTIONS)
                sQuizState.gymPool[j] = pool->questions[i];
        }
    }
    return count;
}

static u8 Quiz_BuildMockExamPool(u8 exam, bool8 withTrainerTier)
{
    u8 count = 0;
    u16 seen = 0;
    u8 section;

    for (section = 1; section <= QUIZ_201U_NUM_SECTIONS; section++)
    {
        if (!Quiz_MockExamHasSection(exam, section))
            continue;
        count = Quiz_AddMockPool(&gQuiz201UPools[section][QUIZ_201U_TIER_GYM], count, &seen);
        if (withTrainerTier)
            count = Quiz_AddMockPool(&gQuiz201UPools[section][QUIZ_201U_TIER_TRAINER], count, &seen);
    }
    return count;
}

static void Quiz_StartMockExamPool(u8 exam)
{
    if (sQuizState.poolSection == (QUIZ_POOL_MOCK_FLAG | exam))
        return;
    sQuizState.poolSection = QUIZ_POOL_MOCK_FLAG | exam;
    // Gym-tier questions first; when they run out the pool refills with the
    // trainer tier too (Quiz_SelectGymPoolQuestion)
    sQuizState.gymPoolCount = Quiz_BuildMockExamPool(exam, exam == QUIZ_MOCK_EXAM_REVIEW);
}

// The section with the lowest percent right on GRADES (no answers counts as
// 0%; a tie goes to the earlier section)
static u8 Quiz_GetWeakestSection(void)
{
    u16 right[QUIZ_201U_NUM_SECTIONS + 1] = {0};
    u16 total[QUIZ_201U_NUM_SECTIONS + 1] = {0};
    u16 r, t;
    u8 i, percent;
    u8 weakest = 0, weakestPercent = 101;

    for (i = 0; i < QUIZ_CATEGORY_COUNT; i++)
    {
        QuizStats_GetCategory(i, &r, &t);
        right[gQuizCategorySections[i]] += r;
        total[gQuizCategorySections[i]] += t;
    }
    for (i = 1; i <= QUIZ_201U_NUM_SECTIONS; i++)
    {
        if (gQuiz201UScenarios[i].count == 0)
            continue;
        percent = (total[i] == 0) ? 0 : QuizStats_Percent(right[i], total[i]);
        if (percent < weakestPercent)
        {
            weakest = i;
            weakestPercent = percent;
        }
    }
    return weakest;
}

// Select a random question from the trainer pool and remove it to prevent repeats
static const struct QuizQuestion *Quiz_SelectGymPoolQuestion(void)
{
    u8 index;
    const struct QuizQuestion *selected;
    
    // Refill when the pool is empty: either the gym pool has no content yet,
    // or a long fight used every question. A fight must never run out of
    // questions, because the player could not deal damage any more.
    if (sQuizState.gymPoolCount == 0 && (sQuizState.poolSection & QUIZ_POOL_MOCK_FLAG))
        sQuizState.gymPoolCount = Quiz_BuildMockExamPool(sQuizState.poolSection & ~QUIZ_POOL_MOCK_FLAG, TRUE);
    else if (sQuizState.gymPoolCount == 0 && sQuizState.poolSection != 0)
        sQuizState.gymPoolCount = Quiz_Add201UPool(sQuizState.poolSection, QUIZ_201U_TIER_TRAINER, 0);
    if (sQuizState.gymPoolCount == 0)
        sQuizState.gymPoolCount = Quiz_BuildFullPool();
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
    // Gym leader scenario: parts (a), (b), ... in order. The part only moves
    // on with a right answer, so a miss brings the same part back.
    if (sQuizState.scenario != NULL && sQuizState.scenarioPart < sQuizState.scenario->count)
        return sQuizState.scenario->parts[sQuizState.scenarioPart];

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
    // Wild legendaries keep their long capture quiz.
    if (sQuizState.legendaryCapture)
        return Quiz_IsLegendarySpecies(species) ? QUIZ_QUESTIONS_LEGENDARY : QUIZ_QUESTIONS_SPECIAL;

    // Phase 16: flat counts per tier (trainers 1, gyms more). The old
    // evolution-stage and line-length bonuses are gone.
    (void)species;
    return Quiz_GetQuestionsPerPokemon(trainerTier, trainerClass, isLastPokemon);
}

// ============================================
// Seen Progress Helpers
// ============================================

// Count how many questions are NOT yet seen for this species
// Returns 0 when all questions have been seen (ready for capture)
static u8 Quiz_CountUnmasteredQuestions(u16 species, const struct QuizBank *bank)
{
    u8 seenCount;
    
    if (bank == NULL || bank->count == 0)
        return 0;
    
    // Get seen count from save data
    seenCount = Quiz_GetMasteryMask(species);
    
    // All questions seen means ready for capture
    if (seenCount >= bank->count)
        return 0;
    
    return bank->count - seenCount;  // How many more questions to see
}

// DEPRECATED (Phase 15): Mastery-based selection replaced with random selection
// Kept for reference - may be removed in future
// Select a random question from bank, returns index or 0xFF if none available
UNUSED static u8 Quiz_SelectUnmasteredQuestion(u16 species, const struct QuizBank *bank)
{
    u8 correctCount;
    
    if (bank == NULL || bank->count == 0)
        return 0xFF;
    
    // Check if already fully mastered (5+ correct answers)
    correctCount = Quiz_GetMasteryMask(species);
    if (correctCount >= 5)
        return 0xFF;  // All mastered - ready for capture
    
    // Return random question from bank (questions can repeat)
    return Random() % bank->count;
}

// ============================================
// Capture Quiz Initialization
// ============================================

// ============================================
// Johto species: random questions
// ============================================
// The Johto species (nearly all post-game) have no questions of their own. Each
// meeting rolls new ones from any section: one per meeting until
// QUIZ_RANDOM_BANK_SIZE have been seen, then a catch quiz of that many.

static bool8 Quiz_UsesRandomBank(u16 species)
{
    return species >= QUIZ_JOHTO_FIRST && species <= QUIZ_JOHTO_LAST && !Quiz_IsLegendarySpecies(species);
}

static void Quiz_RollRandomBank(void)
{
    const struct Quiz201UPool *pool;
    const struct QuizQuestion *question;
    u8 i, j, section;

    for (i = 0; i < QUIZ_RANDOM_BANK_SIZE; i++)
    {
        do
        {
            section = Random() % QUIZ_201U_NUM_POOLS + 1;
            pool = &gQuiz201UPools[section][QUIZ_201U_TIER_WILD];
            if (pool->count == 0)  // Section 6 has no wild tier
                pool = &gQuiz201UPools[section][QUIZ_201U_TIER_TRAINER];
            question = pool->questions[Random() % pool->count];
            for (j = 0; j < i; j++)
            {
                if (sRandomBankQuestions[j] == question)
                    break;
            }
        } while (j != i);
        sRandomBankQuestions[i] = question;
    }
}

static const struct QuizBank *Quiz_GetSpeciesBank(u16 species)
{
    if (Quiz_UsesRandomBank(species))
        return &sRandomBank;
    return Quiz_GetBank(species);
}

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
    Quiz_ShuffleAnswers();  // Randomize answer positions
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
    Quiz_ShuffleAnswers();  // Randomize answer positions for new question
    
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

// Copy up to maxLines lines of fullText, starting at line startLine, to dst.
// Returns the end of the copied text (EOS written there).
static u8 *Quiz_CopyTextLines(u8 *dst, const u8 *fullText, u8 startLine, u8 maxLines)
{
    const u8 *src = fullText;
    u8 currentLine = 0;
    u8 linesCopied = 0;

    // Skip to start line
    while (*src != EOS && currentLine < startLine)
    {
        if (*src == CHAR_NEWLINE)
            currentLine++;
        src++;
    }

    // Copy the lines
    while (*src != EOS && linesCopied < maxLines)
    {
        if (*src == CHAR_NEWLINE)
        {
            linesCopied++;
            if (linesCopied < maxLines)
                *dst++ = *src;  // Include newline between lines on same page
        }
        else
        {
            *dst++ = *src;
        }
        src++;
    }
    *dst = EOS;
    return dst;
}

// Extract text for a specific page (0-indexed) into sQuizTextBuffer
static void Quiz_GetTextPage(const u8 *fullText, u8 page)
{
    Quiz_CopyTextLines(sQuizTextBuffer, fullText, page * QUIZ_LINES_PER_PAGE, QUIZ_LINES_PER_PAGE);
}

// The explanation screen is three pieces of text shown as one:
//   the verdict ("Correct!", "Incorrect. ..." or "Time's up! ..."),
//   the right answer (only after a miss or a time-out),
//   the explanation from the question bank.
enum QuizVerdict
{
    QUIZ_VERDICT_CORRECT,
    QUIZ_VERDICT_INCORRECT,
    QUIZ_VERDICT_TIMEOUT,
};

#define QUIZ_EXPLANATION_PARTS 3

static const u8 sText_NoExplanation[] = _("");
static const u8 sText_AnswerCorrect[] = _("Correct!");
static const u8 sText_AnswerIncorrect[] = _("Incorrect. The answer was:");
static const u8 sText_AnswerTimeUp[] = _("Time's up! The answer was:");

static const u8 *Quiz_GetExplanationPart(u8 part)
{
    const u8 *text;

    switch (part)
    {
    case 0:
        if (sQuizState.lastVerdict == QUIZ_VERDICT_TIMEOUT)
            return sText_AnswerTimeUp;
        if (sQuizState.lastVerdict == QUIZ_VERDICT_INCORRECT)
            return sText_AnswerIncorrect;
        return sText_AnswerCorrect;
    case 1:
        text = sPendingRightAnswer;
        break;
    default:
        text = sPendingExplanation;
        break;
    }
    if (text != NULL && text[0] == EOS)
        text = NULL;
    return text;
}

static u8 Quiz_CountExplanationPages(void)
{
    u8 lines = 0;
    u8 part;

    for (part = 0; part < QUIZ_EXPLANATION_PARTS; part++)
    {
        const u8 *text = Quiz_GetExplanationPart(part);

        if (text != NULL)
            lines += Quiz_CountTextLines(text);
    }
    return (lines + QUIZ_LINES_PER_PAGE - 1) / QUIZ_LINES_PER_PAGE;
}

// Extract one page of the explanation screen into sQuizTextBuffer
static void Quiz_GetExplanationPage(u8 page)
{
    u8 *dst = sQuizTextBuffer;
    u16 skip = page * QUIZ_LINES_PER_PAGE;
    u8 room = QUIZ_LINES_PER_PAGE;
    u8 part;

    *dst = EOS;
    for (part = 0; part < QUIZ_EXPLANATION_PARTS && room > 0; part++)
    {
        const u8 *text = Quiz_GetExplanationPart(part);
        u8 lines, take;

        if (text == NULL)
            continue;
        lines = Quiz_CountTextLines(text);
        if (skip >= lines)
        {
            skip -= lines;
            continue;
        }
        take = lines - skip;
        if (take > room)
            take = room;
        if (dst != sQuizTextBuffer)
            *dst++ = CHAR_NEWLINE;
        dst = Quiz_CopyTextLines(dst, text, skip, take);
        room -= take;
        skip = 0;
    }
}

// Queue the explanation screen for the question that was just answered (or
// timed out on). It is shown before the turn plays out, and A dismisses it.
static void Quiz_QueueExplanation(const struct QuizQuestion *question, u8 verdict)
{
    sQuizState.lastVerdict = verdict;
    sPendingRightAnswer = NULL;
    if (question != NULL && question->explanation != NULL)
        sPendingExplanation = question->explanation;
    else
        sPendingExplanation = sText_NoExplanation;
    if (question != NULL && verdict != QUIZ_VERDICT_CORRECT && question->correctIndex < QUIZ_ANSWER_COUNT)
        sPendingRightAnswer = question->choices[question->correctIndex];
    sQuizState.waitingForExplanationAck = TRUE;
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
    
    Quiz_GetExplanationPage(sQuizState.explanationScrollPage);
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
        Quiz_GetExplanationPage(sQuizState.explanationScrollPage);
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
    u8 actualChoiceIndex;

    if (sQuizState.currentQuestion == NULL)
        return;

    // Use shuffle map to get the actual choice index for this display position
    actualChoiceIndex = sQuizState.shuffleMap[moveSlot];

    // Build full answer prompt: "Use [MOVE] to pick Answer [A]?\n[choice text]"
    cursor = StringCopy(sQuizFullAnswerText, sQuizPromptPrefix);
    cursor = StringAppend(cursor, gMoveNames[moveId]);
    cursor = StringAppend(cursor, sQuizPromptMiddle);
    cursor[0] = sQuizAnswerLetters[moveSlot];
    cursor[1] = EOS;
    cursor = StringAppend(cursor, sQuizPromptSuffix);
    cursor[0] = CHAR_NEWLINE;
    cursor[1] = EOS;
    StringAppend(cursor, sQuizState.currentQuestion->choices[actualChoiceIndex]);
    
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
    // Two of the same species in a row (Lance's Dragonairs) are still two
    // Pokemon: a new party slot means a new foe.
    if (isTrainerBattle && species != SPECIES_NONE
     && gBattlerPartyIndexes[GetBattlerAtPosition(B_POSITION_OPPONENT_LEFT)] != sQuizState.currentEnemyPartyIndex)
        speciesChanged = TRUE;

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
    if (Quiz_UsesRandomBank(species))
        Quiz_RollRandomBank();
    sQuizState.isGymLeader = FALSE;
    sQuizState.isTrainerBattle = isTrainerBattle;
    sQuizState.legendaryCapture = FALSE;
    sQuizState.trainerTier = QUIZ_TRAINER_TIER_REGULAR;
    sQuizState.trainerQuestionSource = QUIZ_TRAINER_QUESTION_SOURCE_NONE;

    // Wild legendary encounters are treated as special trainer encounters with capture at end
    // One-off wild Pokemon met through a script (Snorlax, the Power Plant
    // Electrode, Hypno...) can only be met once, so they use the same path.
    if (!isTrainerBattle && (Quiz_IsLegendarySpecies(species) || (gBattleTypeFlags & BATTLE_TYPE_WILD_SCRIPTED)))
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
        sQuizState.progressHalves = 0;
        sQuizState.lastHitFlags = 0;
        sQuizState.scenario = NULL;
        sQuizState.scenarioPart = 0;

        // GH 201-U content for this section: questions come from the section's
        // pools, whatever the foe's species. (Wild legendaries keep the old path.)
        if (!sQuizState.legendaryCapture)
        {
            // Trainer battles are initialised without a map (0, 0), so read the
            // player's real location.
            u16 currentMapId = (gSaveBlock1Ptr->location.mapGroup << 8) | gSaveBlock1Ptr->location.mapNum;
            u8 section = Quiz_Get201USection(currentMapId);
            u8 exam = Quiz_GetMockExam(currentMapId, trainerClass);

            if (exam == 0 && Quiz_IsReviewMap(currentMapId))
                exam = QUIZ_MOCK_EXAM_REVIEW;

            if (exam != 0 && section != 0)
            {
                sQuizState.currentMapId = currentMapId;
                sQuizState.currentSection = section;
                sQuizState.isGymLeader = (sQuizState.gymQuestionsRequired > 1);
                sQuizState.trainerQuestionSource = QUIZ_TRAINER_QUESTION_SOURCE_POOL;
                sQuizState.trainerPoolType = QUIZ_POOL_AREA;
                Quiz_StartMockExamPool(exam);

                if (exam == QUIZ_MOCK_EXAM_CHAMPION && isLastPokemon)
                {
                    u8 weakest = Quiz_GetWeakestSection();

                    if (weakest != 0)
                        sQuizState.scenario = &gQuiz201UScenarios[weakest].scenarios[gQuiz201UScenarios[weakest].count - 1];
                }

                sQuizState.currentQuestion = Quiz_SelectTrainerQuestion();
                if (sQuizState.currentQuestion != NULL)
                {
                    Quiz_ShuffleAnswers();
                    sQuizState.active = TRUE;
                }
                return;
            }

            if (section != 0)
            {
                sQuizState.currentMapId = currentMapId;
                sQuizState.currentSection = section;
                sQuizState.isGymLeader = (sQuizState.gymQuestionsRequired > 1);
                sQuizState.trainerQuestionSource = QUIZ_TRAINER_QUESTION_SOURCE_POOL;
                sQuizState.trainerPoolType = QUIZ_POOL_AREA;
                Quiz_Start201UPool(section, trainerTier == QUIZ_TRAINER_TIER_GYM_LEADER
                                         || trainerTier == QUIZ_TRAINER_TIER_GYM_TRAINER);

                if (trainerTier == QUIZ_TRAINER_TIER_GYM_LEADER && section <= QUIZ_201U_NUM_SECTIONS)
                {
                    const struct Quiz201UScenarioSet *set = Quiz_IsMidtermBoss(gTrainerBattleOpponent_A)
                                                          ? &gQuiz201UMidterms[section]
                                                          : &gQuiz201UScenarios[section];

                    if (sQuizState.currentEnemyPartyIndex < set->count)
                        sQuizState.scenario = &set->scenarios[sQuizState.currentEnemyPartyIndex];
                }

                sQuizState.currentQuestion = Quiz_SelectTrainerQuestion();
                if (sQuizState.currentQuestion != NULL)
                {
                    Quiz_ShuffleAnswers();
                    sQuizState.active = TRUE;
                }
                return;
            }
        }

        if (sQuizState.gymQuestionsRequired > 1)
        {
            // Trainer battles are initialised without a map (0, 0), so read the
            // player's real location. Gym pools and the gym tier depend on it.
            u16 currentMapId = (gSaveBlock1Ptr->location.mapGroup << 8) | gSaveBlock1Ptr->location.mapNum;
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
                bank = Quiz_GetSpeciesBank(species);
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
            {
                Quiz_ShuffleAnswers();  // Randomize answer positions
                sQuizState.active = TRUE;
            }

            return;
        }

        // Single-question trainer battle - use species bank (Phase 15)
        {
            sQuizState.currentMapId = (gSaveBlock1Ptr->location.mapGroup << 8) | gSaveBlock1Ptr->location.mapNum;
            sQuizState.currentSection = Quiz_GetCurrentSection();
            
            // Phase 15: Use species bank directly
            bank = Quiz_GetSpeciesBank(species);
            if (bank != NULL && bank->count > 0)
            {
                questionIndex = Random() % bank->count;
                sQuizState.currentBank = bank;
                sQuizState.currentQuestion = bank->questions[questionIndex];
                sQuizState.currentQuestionIndex = questionIndex;
                sQuizState.active = TRUE;
                Quiz_ShuffleAnswers();  // Randomize answer positions
                return;
            }
            
            // Fallback to full pool if species has no bank
            if (sQuizState.gymPoolCount == 0)
                sQuizState.gymPoolCount = Quiz_BuildFullPool();
            sQuizState.trainerPoolType = QUIZ_POOL_ALL;
            sQuizState.trainerQuestionSource = QUIZ_TRAINER_QUESTION_SOURCE_POOL;
            sQuizState.currentQuestion = Quiz_SelectGymPoolQuestion();
            if (sQuizState.currentQuestion != NULL)
            {
                Quiz_ShuffleAnswers();  // Randomize answer positions
                sQuizState.active = TRUE;
            }
            return;
        }
    }
    
    // Wild battle logic below
    
    // Store current map and section for topic-based question selection
    sQuizState.currentMapId = (mapGroup << 8) | mapNum;
    sQuizState.currentSection = Quiz_GetCurrentSection();
    
    bank = Quiz_GetSpeciesBank(species);
    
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
    
    // Phase 15: Use species bank directly for per-species questions
    // No topic pool selection - questions come from the species' question bank
    if (bank == NULL || bank->count == 0)
    {
        // No questions for this species - skip quiz
        return;
    }
    
    // Select question sequentially based on seen count
    // This ensures no repeats until all questions are seen, exhausting
    // the pool before the capture quiz becomes available
    {
        u8 seenCount = Quiz_GetMasteryCount(species);
        questionIndex = seenCount % bank->count;
    }
    sQuizState.currentBank = bank;
    sQuizState.currentQuestion = bank->questions[questionIndex];
    sQuizState.currentQuestionIndex = questionIndex;
    Quiz_ShuffleAnswers();  // Randomize answer positions
    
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
    sQuizState.wrongStreak = 0;
    sQuizState.progressHalves = 0;
    sQuizState.lastHitFlags = 0;
    sQuizState.gymQuestionsRequired = 0;
    sQuizState.gymQuestionsAnswered = 0;
    sQuizState.gymPoolCount = 0;
    sQuizState.poolSection = 0;
    sQuizState.scenario = NULL;
    sQuizState.scenarioPart = 0;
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
    QuizTimer_Reset();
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
        // Multi-question trainers (isGymLeader=TRUE) show turn progress
        // This includes gym trainers, gym leaders, rivals, bosses, etc.
        if (sQuizState.isGymLeader)
            return 3; // QUIZ_ENCOUNTER_GYM (multi-question mode)
        return 4; // QUIZ_ENCOUNTER_TRAINER (single question)
    }
    
    return 1; // QUIZ_ENCOUNTER_WILD (learning mode)
}

void Quiz_GetMasteryProgress(u8 *mastered, u8 *total)
{
    // Returns seen progress for the current species
    // mastered = number of questions seen (0 to bank->count)
    // total = total questions in species bank (capture threshold)
    
    u8 seenCount = 0;
    u8 bankCount = 5;  // Default fallback
    const struct QuizBank *bank;
    
    if (!sQuizState.active)
    {
        if (mastered != NULL)
            *mastered = 0;
        if (total != NULL)
            *total = bankCount;
        return;
    }
    
    // Trainer battles ask one question per Pokemon, so progress through the
    // fight is simply how many of the trainer's Pokemon are down.
    if (sQuizState.isTrainerBattle)
    {
        if (mastered != NULL)
            *mastered = sQuizState.currentEnemyPartyIndex;
        if (total != NULL)
            *total = Quiz_CountEnemyPartySize();
        return;
    }

    // Get bank count for this species
    bank = Quiz_GetSpeciesBank(sQuizState.currentSpecies);
    if (bank != NULL)
        bankCount = bank->count;
    
    // Get seen count for this species
    seenCount = Quiz_GetMasteryCount(sQuizState.currentSpecies);
    
    // Cap at bank count for display purposes
    if (seenCount > bankCount)
        seenCount = bankCount;
    
    if (mastered != NULL)
        *mastered = seenCount;
    if (total != NULL)
        *total = bankCount;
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
        sQuizState.explanationTotalPages = Quiz_CountExplanationPages();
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
    QuizTimer_Arm();                // The clock runs while a question is on screen
    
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

// Trainer battles: how much a right answer takes off the foe, in half
// questions. A plain right answer is worth one question (2). Answered fast
// it is a critical hit (x2). On a topic the player has mastered it is super
// effective (x2), on a weak topic not very effective (x1/2).
// Wild battles are left alone: one right answer always wins them.
static u8 Quiz_RateHit(bool8 correct)
{
    u8 halves = 2;
    u8 rating;

    sQuizState.lastHitFlags = 0;
    if (!correct || !sQuizState.isTrainerBattle || sQuizState.captureMode || sQuizState.legendaryCapture)
        return halves;

    if (QuizTimer_WasAnswerFast())
    {
        sQuizState.lastHitFlags |= QUIZ_HIT_CRITICAL;
        halves *= 2;
    }

    rating = QuizStats_GetRating(sQuizState.currentQuestion->topicId);
    if (rating == QUIZ_RATING_MASTERED)
    {
        sQuizState.lastHitFlags |= QUIZ_HIT_SUPER_EFFECTIVE;
        halves *= 2;
    }
    else if (rating == QUIZ_RATING_WEAK)
    {
        sQuizState.lastHitFlags |= QUIZ_HIT_NOT_VERY;
        halves /= 2;
    }
    return halves;
}

u8 Quiz_GetLastHitFlags(void)
{
    return sQuizState.lastHitFlags;
}

// One-question trainer battles: a fresh question for the same Pokemon
static void Quiz_SelectNextSingleTrainerQuestion(void)
{
    const struct QuizBank *bank = sQuizState.currentBank;

    if (bank != NULL && bank->count > 0)
    {
        const struct QuizQuestion *previous = sQuizState.currentQuestion;
        u8 tries;

        // Not the question that was just answered, when the bank has another
        for (tries = 0; tries < 8; tries++)
        {
            sQuizState.currentQuestionIndex = Random() % bank->count;
            sQuizState.currentQuestion = bank->questions[sQuizState.currentQuestionIndex];
            if (sQuizState.currentQuestion != previous)
                break;
        }
    }
    else
    {
        const struct QuizQuestion *question = Quiz_SelectGymPoolQuestion();

        if (question != NULL)
            sQuizState.currentQuestion = question;
    }
    sQuizState.lastHoverIndex = 0xFF;
    Quiz_ShuffleAnswers();
}

void Quiz_OnMoveConfirmed(u8 moveSlot, u16 moveId)
{
    u8 actualChoiceIndex;
    u8 hitHalves;
    
    if (!sQuizState.active)
        return;
    if (sQuizState.currentQuestion == NULL)
        return;
    if (moveSlot >= QUIZ_ANSWER_COUNT)
        return;
    if (moveId == MOVE_NONE)
        return;

    // An answer is locked in: stop the clock
    QuizTimer_Stop();

    // Use shuffle map to get the actual choice index that was selected
    actualChoiceIndex = sQuizState.shuffleMap[moveSlot];

    // Size the hit from the record as it stood before this answer, then
    // add the answer to the record.
    hitHalves = Quiz_RateHit(actualChoiceIndex == sQuizState.currentQuestion->correctIndex);
    QuizStats_Record(sQuizState.currentQuestion->topicId,
                     actualChoiceIndex == sQuizState.currentQuestion->correctIndex);

    if (actualChoiceIndex == sQuizState.currentQuestion->correctIndex)
    {
        // Correct answer
        if (sQuizState.isGymLeader)
        {
            // Trainer multi-question mode: the hit counts for half, one, two or
            // four questions (see Quiz_RateHit)
            sQuizState.progressHalves += hitHalves;
            sQuizState.gymQuestionsAnswered = sQuizState.progressHalves / 2;
            if (sQuizState.gymQuestionsAnswered > sQuizState.gymQuestionsRequired)
                sQuizState.gymQuestionsAnswered = sQuizState.gymQuestionsRequired;
            sQuizState.wrongStreak = 0;
            if (sQuizState.scenarioPart < 255)
                sQuizState.scenarioPart++;  // gym leader scenario: on to the next part

            // Gym leader scenario: every part gets asked. While parts are
            // left, a double-damage hit cannot finish the foe; it stops one
            // half question short and the last part lands the final blow.
            if (sQuizState.scenario != NULL
             && sQuizState.scenarioPart < sQuizState.scenario->count
             && sQuizState.progressHalves >= sQuizState.gymQuestionsRequired * 2)
            {
                sQuizState.progressHalves = sQuizState.gymQuestionsRequired * 2 - 1;
                sQuizState.gymQuestionsAnswered = sQuizState.progressHalves / 2;
            }
            
            if (sQuizState.progressHalves >= sQuizState.gymQuestionsRequired * 2)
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
                
                Quiz_QueueExplanation(sQuizState.currentQuestion, QUIZ_VERDICT_CORRECT);
            }
            else
            {
                // More questions remain this turn
                sQuizState.turnResult = QUIZ_TURN_GYM_CORRECT;
                
                // Store explanation BEFORE selecting new question
                Quiz_QueueExplanation(sQuizState.currentQuestion, QUIZ_VERDICT_CORRECT);
                
                // Select a new question for the next round
                sQuizState.currentQuestion = Quiz_SelectTrainerQuestion();
                sQuizState.lastHoverIndex = 0xFF;
                Quiz_ShuffleAnswers();  // Randomize answer positions for new question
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
            // Trainer battle (one question per Pokemon): a plain right answer
            // is the knockout. A not-very-effective one only takes half, and
            // the Pokemon gets another question.
            sQuizState.turnResult = QUIZ_TURN_CORRECT;
            Quiz_QueueExplanation(sQuizState.currentQuestion, QUIZ_VERDICT_CORRECT);
            sQuizState.progressHalves += hitHalves;
            if (sQuizState.progressHalves < 2)
                Quiz_SelectNextSingleTrainerQuestion();
        }
        else
        {
            // Learning mode: correct answer
            sQuizState.turnResult = QUIZ_TURN_CORRECT;
            
            Quiz_QueueExplanation(sQuizState.currentQuestion, QUIZ_VERDICT_CORRECT);
            
            // Update seen count (incremented for both correct and wrong in learning mode)
            // This is done after the correct answer block so explanation is stored first
            {
                u8 seenCount = Quiz_GetMasteryCount(sQuizState.currentSpecies);
                if (seenCount < 255)
                {
                    seenCount++;
                    Quiz_SetMasteryCount(sQuizState.currentSpecies, seenCount);
                }
            }
        }
    }
    else
    {
        // Wrong answer: the explanation is shown here too, headed "Incorrect."
        // (queued before any branch below swaps in a new question)
        Quiz_QueueExplanation(sQuizState.currentQuestion, QUIZ_VERDICT_INCORRECT);

        if (sQuizState.isGymLeader)
        {
            // Trainer multi-question mode: wrong answer - the Pokemon hurts itself
            // "in confusion" and the foe lands a hit. Progress on this Pokemon is
            // kept unless the tunable says otherwise.
            if (QUIZ_WRONG_ANSWER_RESETS_PROGRESS || sQuizState.legendaryCapture)
            {
                sQuizState.gymQuestionsAnswered = 0;
                sQuizState.progressHalves = 0;
            }
            if (sQuizState.legendaryCapture)
            {
                // Wild legendary: wrong answer causes flee
                sQuizState.turnResult = QUIZ_TURN_CAPTURE_FAIL;
            }
            else
            {
                sQuizState.turnResult = QUIZ_TURN_GYM_WRONG;
                if (sQuizState.wrongStreak < 255)
                    sQuizState.wrongStreak++;
                // Select a new question for the next turn so player doesn't see the same one
                sQuizState.currentQuestion = Quiz_SelectTrainerQuestion();
                sQuizState.lastHoverIndex = 0xFF;
                Quiz_ShuffleAnswers();  // Randomize answer positions for new question
            }
        }
        else if (sQuizState.captureMode)
        {
            // Capture mode: fail, flee
            sQuizState.turnResult = QUIZ_TURN_CAPTURE_FAIL;
            // State remains CAPTURE_PENDING (we don't change it)
        }
        else if (sQuizState.isTrainerBattle)
        {
            // Trainer battle (one question per Pokemon): the Pokemon hurts itself, the foe hits, and the
            // same question comes round again. Wild mastery is not touched.
            sQuizState.turnResult = QUIZ_TURN_WRONG;
        }
        else
        {
            // Learning mode: wrong answer - still increment seen count
            // This ensures the player sees all questions before capture quiz
            sQuizState.turnResult = QUIZ_TURN_WRONG;
            
            {
                u8 seenCount = Quiz_GetMasteryCount(sQuizState.currentSpecies);
                if (seenCount < 255)
                {
                    seenCount++;
                    Quiz_SetMasteryCount(sQuizState.currentSpecies, seenCount);
                }
            }
        }
    }
}

// ============================================
// Timed questions and hit sizing
// ============================================

// TRUE while a question is on screen and no answer has been locked in.
bool8 Quiz_IsAwaitingAnswer(void)
{
    return sQuizState.active
        && sQuizState.currentQuestion != NULL
        && !sQuizState.waitingForExplanationAck
        && sQuizState.turnResult == QUIZ_TURN_NONE;
}

// Characters of text the player has to read: the prompt plus all four answers.
u16 Quiz_GetCurrentQuestionLength(void)
{
    u16 length;
    u8 i;

    if (sQuizState.currentQuestion == NULL)
        return 0;

    length = StringLength(sQuizState.currentQuestion->prompt);
    for (i = 0; i < QUIZ_ANSWER_COUNT; i++)
        length += StringLength(sQuizState.currentQuestion->choices[i]);
    return length;
}

// The clock ran out. It counts as a miss: the "Time's up!" screen shows the
// right answer, and in a multi-question fight it adds to the wrong-answer
// streak and the next Pokemon gets a different question.
void Quiz_SetTimedOut(void)
{
    if (sQuizState.currentQuestion != NULL)
    {
        Quiz_QueueExplanation(sQuizState.currentQuestion, QUIZ_VERDICT_TIMEOUT);
        QuizStats_Record(sQuizState.currentQuestion->topicId, FALSE);
    }
    sQuizState.lastHitFlags = 0;
    sQuizState.turnResult = QUIZ_TURN_TIMEOUT;

    if (sQuizState.isGymLeader && !sQuizState.legendaryCapture)
    {
        if (sQuizState.wrongStreak < 255)
            sQuizState.wrongStreak++;
        sQuizState.currentQuestion = Quiz_SelectTrainerQuestion();
        sQuizState.lastHoverIndex = 0xFF;
        Quiz_ShuffleAnswers();
    }
}

// Wrong answers in a row in trainer multi-question mode
u8 Quiz_GetWrongStreak(void)
{
    return sQuizState.wrongStreak;
}

// The foe's trainer used a FULL RESTORE: the questions already answered for
// this Pokemon have to be earned again.
void Quiz_ResetCurrentPokemonProgress(void)
{
    sQuizState.gymQuestionsAnswered = 0;
    sQuizState.progressHalves = 0;
    sQuizState.wrongStreak = 0;

    // A gym leader scenario starts over from part (a)
    if (sQuizState.scenario != NULL && sQuizState.scenarioPart != 0)
    {
        sQuizState.scenarioPart = 0;
        sQuizState.currentQuestion = Quiz_SelectTrainerQuestion();
        sQuizState.lastHoverIndex = 0xFF;
        Quiz_ShuffleAnswers();
    }
}

// How far the current foe is toward its knockout. Trainer battles count in
// half questions, because a hit can be worth half a question or several.
void Quiz_GetHitProgress(u8 *done, u8 *total)
{
    if (sQuizState.isGymLeader)
    {
        *done = sQuizState.progressHalves;
        *total = sQuizState.gymQuestionsRequired * 2;
    }
    else if (sQuizState.captureMode)
    {
        *done = sQuizState.captureProgress;
        *total = sQuizState.captureTotal;
    }
    else if (sQuizState.isTrainerBattle)
    {
        *done = sQuizState.progressHalves;
        *total = 2;
    }
    else
    {
        *done = 1;
        *total = 1;
    }
    if (*total == 0)
        *total = 1;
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

// V3 init helper (declared forward for migration)
static void Quiz_InitSaveDataV3(void);

static void Quiz_InitSaveDataV3(void)
{
    u16 i;
    
    gSaveBlock1Ptr->quizDataV2.version = 3;
    gSaveBlock1Ptr->quizDataV2.emuSpeed = 0;  // 1.0x
    
    // Clear all species cleared bits
    for (i = 0; i < QUIZ_CLEARED_BYTES; i++)
        gSaveBlock1Ptr->quizDataV2.speciesCleared[i] = 0;
    
    // Clear all mastery counts
    for (i = 0; i < QUIZ_MAX_SPECIES; i++)
        gSaveBlock1Ptr->quizDataV2.masteryCount[i] = 0;
}

void Quiz_MigrateSaveData(void)
{
    u8 version = gSaveBlock1Ptr->quizDataV2.version;
    
    // Migrate from V1/V2 to V3 (global species tracking)
    if (version < 3)
    {
        // Initialize V3 structure
        Quiz_InitSaveDataV3();
        
        // Note: We lose old mastery data during migration since
        // V1/V2 used section-based tracking. V3 is global.
        // This is acceptable - player starts fresh on per-species system.
    }
}

// ============================================
// Global Species Tracking (Phase 15 - V3)
// ============================================

// Johto species keep their progress in quizJohto, two species to a byte.
#define QUIZ_JOHTO_CLEARED 8

static u8 Quiz_GetJohtoProgress(u16 species)
{
    u16 index = species - QUIZ_JOHTO_FIRST;

    return (gSaveBlock1Ptr->quizJohto[index / 2] >> ((index % 2) * 4)) & 0xF;
}

static void Quiz_SetJohtoProgress(u16 species, u8 progress)
{
    u16 index = species - QUIZ_JOHTO_FIRST;
    u8 shift = (index % 2) * 4;
    u8 *byte = &gSaveBlock1Ptr->quizJohto[index / 2];

    *byte = (*byte & ~(0xF << shift)) | (progress << shift);
}

static bool8 Quiz_IsJohtoSpecies(u16 species)
{
    return species >= QUIZ_JOHTO_FIRST && species <= QUIZ_JOHTO_LAST;
}

bool8 Quiz_IsSpeciesCleared_Internal(u16 species)
{
    u8 byteIndex, bitIndex;

    if (Quiz_IsJohtoSpecies(species))
        return (Quiz_GetJohtoProgress(species) & QUIZ_JOHTO_CLEARED) != 0;

    if (species == 0 || species >= QUIZ_CLEARED_BYTES * 8)  // Only track first 160 species
        return FALSE;
    
    byteIndex = species / 8;
    bitIndex = species % 8;
    
    return (gSaveBlock1Ptr->quizDataV2.speciesCleared[byteIndex] >> bitIndex) & 1;
}

void Quiz_SetSpeciesCleared(u16 species, bool8 cleared)
{
    u8 byteIndex, bitIndex;

    if (Quiz_IsJohtoSpecies(species))
    {
        Quiz_SetJohtoProgress(species, (Quiz_GetJohtoProgress(species) & ~QUIZ_JOHTO_CLEARED)
                                       | (cleared ? QUIZ_JOHTO_CLEARED : 0));
        return;
    }

    if (species == 0 || species >= QUIZ_CLEARED_BYTES * 8)
        return;
    
    byteIndex = species / 8;
    bitIndex = species % 8;
    
    if (cleared)
        gSaveBlock1Ptr->quizDataV2.speciesCleared[byteIndex] |= (1 << bitIndex);
    else
        gSaveBlock1Ptr->quizDataV2.speciesCleared[byteIndex] &= ~(1 << bitIndex);
}

u8 Quiz_GetMasteryCount(u16 species)
{
    if (Quiz_IsJohtoSpecies(species))
        return Quiz_GetJohtoProgress(species) & ~QUIZ_JOHTO_CLEARED;
    if (species == 0 || species >= QUIZ_MAX_SPECIES)
        return 0;
    
    return gSaveBlock1Ptr->quizDataV2.masteryCount[species];
}

void Quiz_SetMasteryCount(u16 species, u8 count)
{
    if (Quiz_IsJohtoSpecies(species))
    {
        if (count >= QUIZ_JOHTO_CLEARED)
            count = QUIZ_JOHTO_CLEARED - 1;
        Quiz_SetJohtoProgress(species, (Quiz_GetJohtoProgress(species) & QUIZ_JOHTO_CLEARED) | count);
        return;
    }
    if (species == 0 || species >= QUIZ_MAX_SPECIES)
        return;
    
    gSaveBlock1Ptr->quizDataV2.masteryCount[species] = count;
}

u8 Quiz_GetSpeciesState(u16 species)
{
    u8 seenCount;
    const struct QuizBank *bank;
    
    // State is derived from cleared status and seen count
    if (Quiz_IsSpeciesCleared_Internal(species))
        return QUIZ_STATE_CLEARED;
    
    // Check if all questions seen - ready for capture
    seenCount = Quiz_GetMasteryCount(species);
    bank = Quiz_GetSpeciesBank(species);
    
    if (bank != NULL && seenCount >= bank->count)
        return QUIZ_STATE_CAPTURE_PENDING;
    
    // Still learning (or not started)
    if (seenCount > 0)
        return QUIZ_STATE_MASTERING;
    
    return QUIZ_STATE_NONE;
}


// ============================================
// Save Data Functions (Global - Phase 15)
// ============================================

void Quiz_InitSaveData(void)
{
    Quiz_InitSaveDataV3();
}

// Note: Quiz_GetMasteryMask and Quiz_SetMasteryMask are aliased to
// Quiz_GetMasteryCount and Quiz_SetMasteryCount via macros in quiz.h

static void Quiz_SetSpeciesState_Internal(u16 species, u8 state)
{
    // Only track CLEARED state via bit
    // Other states are derived from mastery count
    if (state == QUIZ_STATE_CLEARED)
        Quiz_SetSpeciesCleared(species, TRUE);
}

void Quiz_SetSpeciesState(u16 species, u8 state)
{
    Quiz_SetSpeciesState_Internal(species, state);
    
    // Invalidate completion cache when species becomes cleared
    if (state == QUIZ_STATE_CLEARED)
    {
        InvalidateCompletionCache();
        CheckAndShowTerrainCompletionMessage(species);
    }
}

// ============================================
// Seen Counting Functions (Global)
// ============================================

// Count how many questions have been seen for this species
u8 Quiz_CountMasteredQuestionsForSpecies(u16 species)
{
    // The mastery count now tracks seen questions (0-255)
    u8 count = Quiz_GetMasteryCount(species);
    const struct QuizBank *bank = Quiz_GetSpeciesBank(species);
    u8 bankCount = (bank != NULL) ? bank->count : 5;
    
    // Cap at bank count for capture threshold
    if (count > bankCount)
        count = bankCount;
    
    return count;
}

// ============================================
// Encounter Filter Functions
// ============================================

bool8 Quiz_IsSpeciesCleared(u16 species)
{
    return Quiz_IsSpeciesCleared_Internal(species);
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
    Quiz_ShuffleAnswers();  // Randomize answer positions for new question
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
    sPendingRightAnswer = NULL;
    sQuizState.displayMode = 0;  // Reset to question mode
}

// Display explanation in B_WIN_QUIZ (used when command menu is shown)
void Quiz_ShowPendingExplanation(void)
{
    if (!sQuizState.waitingForExplanationAck || sPendingExplanation == NULL)
        return;
    
    sQuizState.displayMode = 2;  // Explanation mode
    sQuizState.explanationScrollPage = 0;
    sQuizState.explanationTotalPages = Quiz_CountExplanationPages();
    sShowingFaintExplanation = TRUE;
    
    // Display explanation text to B_WIN_QUIZ (visible at command menu, BG0_Y=160)
    Quiz_GetExplanationPage(sQuizState.explanationScrollPage);
    BattlePutTextOnWindow(sQuizTextBuffer, B_WIN_QUIZ);
    Quiz_EnableTransparency();
}
