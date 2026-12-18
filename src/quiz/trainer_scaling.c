#include "global.h"
#include "pokemon.h"
#include "battle.h"
#include "quiz/trainer_scaling.h"
#include "constants/battle.h"
#include "constants/opponents.h"
#include "constants/trainers.h"

extern const struct Evolution gEvolutionTable[NUM_SPECIES][EVOS_PER_MON];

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

// Who stands in each gym. `firstTrainer` and `trainerCount` index into
// sGymTrainerIds above, which is in gym order. Index: gym number - 1.
struct QuizGymRoster
{
    u16 leaderId;
    u8 firstTrainer;
    u8 trainerCount;
};

static const struct QuizGymRoster sGymRosters[] =
{
    {TRAINER_LEADER_BROCK,     0, 1},  // Pewter
    {TRAINER_LEADER_MISTY,     1, 2},  // Cerulean
    {TRAINER_LEADER_LT_SURGE,  3, 3},  // Vermilion
    {TRAINER_LEADER_ERIKA,     6, 7},  // Celadon
    {TRAINER_LEADER_KOGA,     13, 6},  // Fuchsia
    {TRAINER_LEADER_SABRINA,  19, 7},  // Saffron
    {TRAINER_LEADER_BLAINE,   26, 7},  // Cinnabar
    {TRAINER_LEADER_GIOVANNI, 33, 8},  // Viridian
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
    SPECIES_SNORLAX,  // Treated as legendary for quiz purposes
};

static const u32 sSpecialBattleTypes[] =
{
    BATTLE_TYPE_GHOST,
};

static bool8 Quiz_IsValidSpecies(u16 species)
{
    return species > SPECIES_NONE && species < NUM_SPECIES;
}

static bool8 Quiz_SpeciesHasEvolution(u16 species)
{
    u8 i;

    if (!Quiz_IsValidSpecies(species))
        return FALSE;

    for (i = 0; i < EVOS_PER_MON; i++)
    {
        if (gEvolutionTable[species][i].targetSpecies != SPECIES_NONE)
            return TRUE;
    }

    return FALSE;
}

static bool8 Quiz_SpeciesHasPreEvolution(u16 species)
{
    u16 i;
    u8 j;

    if (!Quiz_IsValidSpecies(species))
        return FALSE;

    for (i = 1; i < NUM_SPECIES; i++)
    {
        for (j = 0; j < EVOS_PER_MON; j++)
        {
            if (gEvolutionTable[i][j].targetSpecies == species)
                return TRUE;
        }
    }

    return FALSE;
}

static bool8 Quiz_PreEvolutionHasPreEvolution(u16 species)
{
    u16 i;
    u8 j;

    if (!Quiz_IsValidSpecies(species))
        return FALSE;

    for (i = 1; i < NUM_SPECIES; i++)
    {
        for (j = 0; j < EVOS_PER_MON; j++)
        {
            if (gEvolutionTable[i][j].targetSpecies == species)
            {
                if (Quiz_SpeciesHasPreEvolution(i))
                    return TRUE;
            }
        }
    }

    return FALSE;
}

static bool8 Quiz_EvolutionHasEvolution(u16 species)
{
    u8 i;
    u16 targetSpecies;

    if (!Quiz_IsValidSpecies(species))
        return FALSE;

    for (i = 0; i < EVOS_PER_MON; i++)
    {
        targetSpecies = gEvolutionTable[species][i].targetSpecies;
        if (targetSpecies != SPECIES_NONE && Quiz_SpeciesHasEvolution(targetSpecies))
            return TRUE;
    }

    return FALSE;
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

bool8 Quiz_IsMidtermBoss(u16 trainerId)
{
    return trainerId == QUIZ_MIDTERM_TRAINER;
}

enum QuizTrainerTier Quiz_GetTrainerTier(u16 trainerId, u8 trainerClass, u32 battleTypeFlags)
{
    if (Quiz_IsSpecialTrainerEncounter(battleTypeFlags))
        return QUIZ_TRAINER_TIER_SPECIAL;

    if (trainerClass == TRAINER_CLASS_LEADER || Quiz_IsMidtermBoss(trainerId))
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

// How many questions the player must answer to knock out one opposing Pokemon.
u8 Quiz_GetQuestionsPerPokemon(enum QuizTrainerTier trainerTier, u8 trainerClass, bool8 isLastPokemon)
{
    if (trainerClass == TRAINER_CLASS_CHAMPION)
        return isLastPokemon ? QUIZ_QUESTIONS_CHAMPION_ACE : QUIZ_QUESTIONS_LEAGUE;

    if (trainerClass == TRAINER_CLASS_ELITE_FOUR)
        return QUIZ_QUESTIONS_LEAGUE;

    switch (trainerTier)
    {
    case QUIZ_TRAINER_TIER_GYM_LEADER:
        return isLastPokemon ? QUIZ_QUESTIONS_GYM_LEADER_ACE : QUIZ_QUESTIONS_GYM_LEADER;
    case QUIZ_TRAINER_TIER_GYM_TRAINER:
        return QUIZ_QUESTIONS_GYM_TRAINER;
    case QUIZ_TRAINER_TIER_SPECIAL:
        return QUIZ_QUESTIONS_SPECIAL;
    case QUIZ_TRAINER_TIER_RIVAL_BOSS:
    case QUIZ_TRAINER_TIER_REGULAR:
    default:
        return QUIZ_QUESTIONS_TRAINER;
    }
}

// Every question a gym asks from the door to the badge: its trainers' and its
// leader's Pokemon times the questions each one takes. gymId is 1 to 8.
u16 Quiz_GetGymTotalQuestions(u8 gymId)
{
    const struct QuizGymRoster *roster;
    u16 total = 0;
    u8 partySize;
    u8 i;

    if (gymId == 0 || gymId > ARRAY_COUNT(sGymRosters))
        return 0;
    roster = &sGymRosters[gymId - 1];

    for (i = 0; i < roster->trainerCount; i++)
    {
        u16 trainerId = sGymTrainerIds[roster->firstTrainer + i];

        total += gTrainers[trainerId].partySize
               * Quiz_GetQuestionsPerPokemon(QUIZ_TRAINER_TIER_GYM_TRAINER, gTrainers[trainerId].trainerClass, FALSE);
    }

    partySize = gTrainers[roster->leaderId].partySize;
    if (partySize > 0)
    {
        u8 leaderClass = gTrainers[roster->leaderId].trainerClass;

        total += (partySize - 1) * Quiz_GetQuestionsPerPokemon(QUIZ_TRAINER_TIER_GYM_LEADER, leaderClass, FALSE)
               + Quiz_GetQuestionsPerPokemon(QUIZ_TRAINER_TIER_GYM_LEADER, leaderClass, TRUE);
    }
    return total;
}

u8 Quiz_GetEvolutionStage(u16 species)
{
    if (!Quiz_SpeciesHasPreEvolution(species))
        return 0;

    if (Quiz_PreEvolutionHasPreEvolution(species))
        return 2;

    return 1;
}

u8 Quiz_GetEvolutionLineLength(u16 species)
{
    bool8 hasPreEvolution = Quiz_SpeciesHasPreEvolution(species);
    bool8 hasEvolution = Quiz_SpeciesHasEvolution(species);

    if (!hasPreEvolution && !hasEvolution)
        return 1;

    if (hasPreEvolution && hasEvolution)
        return 3;

    if (Quiz_PreEvolutionHasPreEvolution(species))
        return 3;

    if (Quiz_EvolutionHasEvolution(species))
        return 3;

    return 2;
}

