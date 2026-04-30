#include "global.h"
#include "pokemon.h"
#include "quiz/trainer_scaling.h"
#include "constants/battle.h"
#include "constants/opponents.h"
#include "constants/trainers.h"

static const u16 sGymTrainerIds[] =
{
    TRAINER_CAMPER_LIAM,
    TRAINER_PICNICKER_DIANA,
    TRAINER_SWIMMER_MALE_LUIS,
    TRAINER_SAILOR_DWAYNE,
    TRAINER_ENGINEER_BAILY,
    TRAINER_GENTLEMAN_TUCKER,
    TRAINER_LASS_KAY,
    TRAINER_LASS_LISA,
    TRAINER_PICNICKER_TINA,
    TRAINER_BEAUTY_BRIDGET,
    TRAINER_BEAUTY_TAMIA,
    TRAINER_BEAUTY_LORI,
    TRAINER_COOLTRAINER_MARY,
    TRAINER_TAMER_PHIL,
    TRAINER_TAMER_EDGAR,
    TRAINER_JUGGLER_KIRK,
    TRAINER_JUGGLER_SHAWN,
    TRAINER_JUGGLER_KAYDEN,
    TRAINER_JUGGLER_NATE,
    TRAINER_PSYCHIC_JOHAN,
    TRAINER_PSYCHIC_TYRON,
    TRAINER_PSYCHIC_CAMERON,
    TRAINER_PSYCHIC_PRESTON,
    TRAINER_CHANNELER_AMANDA,
    TRAINER_CHANNELER_STACY,
    TRAINER_CHANNELER_TASHA,
    TRAINER_SUPER_NERD_ERIK,
    TRAINER_SUPER_NERD_AVERY,
    TRAINER_SUPER_NERD_DEREK,
    TRAINER_SUPER_NERD_ZAC,
    TRAINER_BURGLAR_QUINN,
    TRAINER_BURGLAR_RAMON,
    TRAINER_BURGLAR_DUSTY,
    TRAINER_TAMER_JASON,
    TRAINER_TAMER_COLE,
    TRAINER_BLACK_BELT_ATSUSHI,
    TRAINER_BLACK_BELT_KIYO,
    TRAINER_BLACK_BELT_TAKASHI,
    TRAINER_COOLTRAINER_SAMUEL,
    TRAINER_COOLTRAINER_YUJI,
    TRAINER_COOLTRAINER_WARREN,
};

static const u16 sLegendarySpecies[] =
{
    SPECIES_ARTICUNO,
    SPECIES_ZAPDOS,
    SPECIES_MOLTRES,
    SPECIES_MEWTWO,
    SPECIES_MEW,
    SPECIES_RAIKOU,
    SPECIES_ENTEI,
    SPECIES_SUICUNE,
    SPECIES_LUGIA,
    SPECIES_HO_OH,
    SPECIES_CELEBI,
    SPECIES_REGIROCK,
    SPECIES_REGICE,
    SPECIES_REGISTEEL,
    SPECIES_LATIAS,
    SPECIES_LATIOS,
    SPECIES_KYOGRE,
    SPECIES_GROUDON,
    SPECIES_RAYQUAZA,
    SPECIES_JIRACHI,
    SPECIES_DEOXYS,
};

static const u32 sSpecialBattleTypes[] =
{
    BATTLE_TYPE_GHOST,
};

static bool8 Quiz_IsValidSpecies(u16 species)
{
    return species > SPECIES_NONE && species < NUM_SPECIES;
}

bool8 Quiz_IsGymTrainerId(u16 trainerId)
{
    u16 i;

    for (i = 0; i < ARRAY_COUNT(sGymTrainerIds); i++)
    {
        if (sGymTrainerIds[i] == trainerId)
            return TRUE;
    }

    return FALSE;
}

bool8 Quiz_IsLegendarySpecies(u16 species)
{
    u16 i;

    for (i = 0; i < ARRAY_COUNT(sLegendarySpecies); i++)
    {
        if (sLegendarySpecies[i] == species)
            return TRUE;
    }

    return FALSE;
}

bool8 Quiz_IsSpecialTrainerEncounter(u32 battleTypeFlags)
{
    u16 i;

    for (i = 0; i < ARRAY_COUNT(sSpecialBattleTypes); i++)
    {
        if (battleTypeFlags & sSpecialBattleTypes[i])
            return TRUE;
    }

    return FALSE;
}

enum QuizTrainerTier Quiz_GetTrainerTier(u16 trainerId, u8 trainerClass, u32 battleTypeFlags)
{
    if (Quiz_IsSpecialTrainerEncounter(battleTypeFlags))
        return QUIZ_TRAINER_TIER_SPECIAL;

    if (trainerClass == TRAINER_CLASS_LEADER)
        return QUIZ_TRAINER_TIER_GYM_LEADER;

    if (trainerClass == TRAINER_CLASS_RIVAL_EARLY
        || trainerClass == TRAINER_CLASS_RIVAL_LATE
        || trainerClass == TRAINER_CLASS_CHAMPION
        || trainerClass == TRAINER_CLASS_BOSS)
    {
        return QUIZ_TRAINER_TIER_RIVAL_BOSS;
    }

    if (Quiz_IsGymTrainerId(trainerId))
        return QUIZ_TRAINER_TIER_GYM_TRAINER;

    return QUIZ_TRAINER_TIER_REGULAR;
}

