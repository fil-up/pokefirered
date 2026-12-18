#include "global.h"
#include "event_data.h"
#include "field_fadetransition.h"
#include "script.h"
#include "quiz/gym_lock.h"
#include "constants/flags.h"
#include "constants/maps.h"

extern const u8 QuizGym_EventScript_ConfirmEntry[];
extern const u8 QuizGym_EventScript_ExitLocked[];

#define MAP_ID(group, num) (((group) << 8) | (num))

u8 QuizGym_GetGymIdForMap(u16 mapId)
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

bool8 QuizGym_IsMapLocked(u16 mapId)
{
    u8 gymId = QuizGym_GetGymIdForMap(mapId);

    if (gymId == 0)
        return FALSE;

    // Badge flags are consecutive: FLAG_BADGE01_GET .. FLAG_BADGE08_GET
    return !FlagGet(FLAG_BADGE01_GET + gymId - 1);
}

static u16 GetPlayerMapId(void)
{
    return MAP_ID(gSaveBlock1Ptr->location.mapGroup, gSaveBlock1Ptr->location.mapNum);
}

bool8 QuizGym_IsPlayerLockedIn(void)
{
    return QuizGym_IsMapLocked(GetPlayerMapId());
}

// Gym number (1 to 8) the player is locked into, or 0
u8 QuizGym_GetLockedGymId(void)
{
    u16 mapId = GetPlayerMapId();

    if (!QuizGym_IsMapLocked(mapId))
        return 0;
    return QuizGym_GetGymIdForMap(mapId);
}

bool8 QuizGym_TryBlockExitWarp(const struct WarpEvent *warp)
{
    u16 destMapId = MAP_ID(warp->mapGroup, warp->mapNum);

    if (!QuizGym_IsPlayerLockedIn())
        return FALSE;

    // Warps that stay inside the gym (Saffron's teleport pads) are fine.
    if (destMapId == GetPlayerMapId())
        return FALSE;

    ScriptContext_SetupScript(QuizGym_EventScript_ExitLocked);
    return TRUE;
}

bool8 QuizGym_TryConfirmEntryWarp(const struct WarpEvent *warp)
{
    u16 destMapId = MAP_ID(warp->mapGroup, warp->mapNum);

    if (destMapId == GetPlayerMapId())
        return FALSE;
    if (!QuizGym_IsMapLocked(destMapId))
        return FALSE;

    // The engine has already set the warp destination. The script asks the
    // player and, on YES, calls QuizGym_DoEntryWarp to finish the door warp.
    ScriptContext_SetupScript(QuizGym_EventScript_ConfirmEntry);
    return TRUE;
}

void QuizGym_DoEntryWarp(void)
{
    DoDoorWarp();
}
