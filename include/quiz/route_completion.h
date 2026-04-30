#ifndef GUARD_ROUTE_COMPLETION_H
#define GUARD_ROUTE_COMPLETION_H

#include "global.h"

// Terrain types for completion checking
enum TerrainType
{
    TERRAIN_TYPE_LAND,
    TERRAIN_TYPE_WATER,
    TERRAIN_TYPE_OLD_ROD,
    TERRAIN_TYPE_GOOD_ROD,
    TERRAIN_TYPE_SUPER_ROD,
    TERRAIN_TYPE_COUNT,
};

// Completion checking functions
bool8 IsLandTerrainCompleted(u16 headerId);
bool8 IsWaterTerrainCompleted(u16 headerId);
bool8 IsFishingRodCompleted(u16 headerId, u8 rod);

// Progress retrieval
void GetTerrainProgress(u16 headerId, u8 terrainType, u8 *cleared, u8 *total);

// Cache management
void InvalidateCompletionCache(void);

// Completion message
void CheckAndShowTerrainCompletionMessage(u16 species);

#endif // GUARD_ROUTE_COMPLETION_H
