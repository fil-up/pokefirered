#ifndef GUARD_QUIZ_TRAINER_SCALING_H
#define GUARD_QUIZ_TRAINER_SCALING_H

#include "global.h"

enum QuizTrainerTier
{
    QUIZ_TRAINER_TIER_REGULAR,
    QUIZ_TRAINER_TIER_GYM_TRAINER,
    QUIZ_TRAINER_TIER_GYM_LEADER,
    QUIZ_TRAINER_TIER_RIVAL_BOSS,
    QUIZ_TRAINER_TIER_SPECIAL,
};

bool8 Quiz_IsGymTrainerId(u16 trainerId);
bool8 Quiz_IsLegendarySpecies(u16 species);
bool8 Quiz_IsSpecialTrainerEncounter(u32 battleTypeFlags);
enum QuizTrainerTier Quiz_GetTrainerTier(u16 trainerId, u8 trainerClass, u32 battleTypeFlags);

// ------------------------------------------------------------------
// Questions per opposing Pokemon (Phase 16, Step 3). Tune these here.
// ------------------------------------------------------------------
// Everyone outside a gym or the League: one question per Pokemon.
#define QUIZ_QUESTIONS_TRAINER          1
// Trainers standing inside a gym.
#define QUIZ_QUESTIONS_GYM_TRAINER      2
// Gym leaders: a short set per Pokemon, and a full five-part set
// (exam parts (a) to (e)) on the last Pokemon.
#define QUIZ_QUESTIONS_GYM_LEADER       3
#define QUIZ_QUESTIONS_GYM_LEADER_ACE   5
// Elite Four and Champion (the mock exam).
#define QUIZ_QUESTIONS_LEAGUE           3
#define QUIZ_QUESTIONS_CHAMPION_ACE     5
// Ghost Marowak and wild legendaries (unchanged special encounters).
#define QUIZ_QUESTIONS_SPECIAL          5
#define QUIZ_QUESTIONS_LEGENDARY        10

// TRUE: a wrong answer in a multi-question fight throws away the progress on
// the current Pokemon. FALSE: the wrong answer only costs HP. With no healing
// inside gyms, HP is already the price, so progress is kept.
#define QUIZ_WRONG_ANSWER_RESETS_PROGRESS FALSE

// Midterm boss: a story trainer outside any gym who fights like a gym leader
// (3 questions per Pokemon, 5 on the last) with the section's midterm
// scenarios. Giovanni in the Rocket Hideout tests Section 4a, financial
// statements, before Erika's gym tests all of Section 4.
#define QUIZ_MIDTERM_TRAINER            TRAINER_BOSS_GIOVANNI
bool8 Quiz_IsMidtermBoss(u16 trainerId);

u16 Quiz_GetGymTotalQuestions(u8 gymId);
u8 Quiz_GetQuestionsPerPokemon(enum QuizTrainerTier trainerTier, u8 trainerClass, bool8 isLastPokemon);

u8 Quiz_GetEvolutionStage(u16 species);
u8 Quiz_GetEvolutionLineLength(u16 species);

#endif // GUARD_QUIZ_TRAINER_SCALING_H
