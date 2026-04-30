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

u8 Quiz_GetEvolutionStage(u16 species);
u8 Quiz_GetEvolutionLineLength(u16 species);

#endif // GUARD_QUIZ_TRAINER_SCALING_H
