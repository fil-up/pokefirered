#include "global.h"
#include "gflib.h"
#include "quiz/route_completion.h"
#include "quiz/quiz.h"
#include "wild_encounter.h"
#include "constants/maps.h"
#include "constants/songs.h"

// Cache configuration
#define MAX_CACHED_HEADERS 8
#define HEADER_NONE 0xFFFF

// Fishing rod slot ranges
#define OLD_ROD_START   0
#define OLD_ROD_END     1
#define GOOD_ROD_START  2
#define GOOD_ROD_END    4
#define SUPER_ROD_START 5
#define SUPER_ROD_END   9

// Rod type enum (matches wild_encounter.c)
enum
{
    OLD_ROD,
    GOOD_ROD,
    SUPER_ROD,
};

// Cache entry for completion status
struct CompletionCacheEntry
{
    u16 headerId;
    bool8 landCompleted;
    bool8 waterCompleted;
    bool8 oldRodCompleted;
    bool8 goodRodCompleted;
    bool8 superRodCompleted;
    bool8 valid;
};

static EWRAM_DATA struct CompletionCacheEntry sCompletionCache[MAX_CACHED_HEADERS] = {0};

// Forward declarations for internal functions
static bool8 CheckLandCompletion(u16 headerId);
static bool8 CheckWaterCompletion(u16 headerId);
static bool8 CheckFishingCompletion(u16 headerId, u8 rod);
static struct CompletionCacheEntry *GetOrCreateCacheEntry(u16 headerId);

// ============================================
// Cache Management
// ============================================

void InvalidateCompletionCache(void)
{
    u8 i;
    for (i = 0; i < MAX_CACHED_HEADERS; i++)
    {
        sCompletionCache[i].valid = FALSE;
    }
}

static struct CompletionCacheEntry *GetOrCreateCacheEntry(u16 headerId)
{
    u8 i;
    u8 oldestIndex = 0;
    
    // Look for existing entry or empty slot
    for (i = 0; i < MAX_CACHED_HEADERS; i++)
    {
        if (sCompletionCache[i].valid && sCompletionCache[i].headerId == headerId)
            return &sCompletionCache[i];
        
        if (!sCompletionCache[i].valid)
        {
            oldestIndex = i;
            break;
        }
    }
    
    // If no empty slot found in loop, use first slot (simple LRU)
    if (i >= MAX_CACHED_HEADERS)
        oldestIndex = 0;
    
    // Initialize new entry
    sCompletionCache[oldestIndex].headerId = headerId;
    sCompletionCache[oldestIndex].valid = FALSE;  // Will be set to TRUE after computation
    sCompletionCache[oldestIndex].landCompleted = FALSE;
    sCompletionCache[oldestIndex].waterCompleted = FALSE;
    sCompletionCache[oldestIndex].oldRodCompleted = FALSE;
    sCompletionCache[oldestIndex].goodRodCompleted = FALSE;
    sCompletionCache[oldestIndex].superRodCompleted = FALSE;
    
    return &sCompletionCache[oldestIndex];
}

// ============================================
// Internal Completion Checking (no caching)
// ============================================

// Helper: Deduplicate species and check all are cleared
// Returns TRUE if all unique species in the array are cleared
static bool8 AreAllSpeciesCleared(const struct WildPokemon *wildMons, u8 startSlot, u8 endSlot)
{
    u16 uniqueSpecies[12];  // Max LAND_WILD_COUNT
    u8 uniqueCount = 0;
    u8 i, j;
    bool8 found;
    
    // Collect unique species
    for (i = startSlot; i <= endSlot; i++)
    {
        u16 species = wildMons[i].species;
        
        if (species == SPECIES_NONE)
            continue;
        
        // Check if already in unique list
        found = FALSE;
        for (j = 0; j < uniqueCount; j++)
        {
            if (uniqueSpecies[j] == species)
            {
                found = TRUE;
                break;
            }
        }
        
        if (!found && uniqueCount < 12)
        {
            uniqueSpecies[uniqueCount++] = species;
        }
    }
    
    // If no species found, consider it not completed
    if (uniqueCount == 0)
        return FALSE;
    
    // Check if all unique species are cleared
    for (i = 0; i < uniqueCount; i++)
    {
        if (!Quiz_IsSpeciesCleared(uniqueSpecies[i]))
            return FALSE;
    }
    
    return TRUE;
}

// Helper: Count unique species and how many are cleared
static void CountUniqueSpeciesProgress(const struct WildPokemon *wildMons, u8 startSlot, u8 endSlot, u8 *cleared, u8 *total)
{
    u16 uniqueSpecies[12];
    u8 uniqueCount = 0;
    u8 clearedCount = 0;
    u8 i, j;
    bool8 found;
    
    // Collect unique species
    for (i = startSlot; i <= endSlot; i++)
    {
        u16 species = wildMons[i].species;
        
        if (species == SPECIES_NONE)
            continue;
        
        // Check if already in unique list
        found = FALSE;
        for (j = 0; j < uniqueCount; j++)
        {
            if (uniqueSpecies[j] == species)
            {
                found = TRUE;
                break;
            }
        }
        
        if (!found && uniqueCount < 12)
        {
            uniqueSpecies[uniqueCount++] = species;
        }
    }
    
    // Count how many are cleared
    for (i = 0; i < uniqueCount; i++)
    {
        if (Quiz_IsSpeciesCleared(uniqueSpecies[i]))
            clearedCount++;
    }
    
    *total = uniqueCount;
    *cleared = clearedCount;
}

static bool8 CheckLandCompletion(u16 headerId)
{
    const struct WildPokemonInfo *landInfo;
    
    if (headerId == HEADER_NONE)
        return FALSE;
    
    landInfo = gWildMonHeaders[headerId].landMonsInfo;
    if (landInfo == NULL)
        return FALSE;
    
    return AreAllSpeciesCleared(landInfo->wildPokemon, 0, LAND_WILD_COUNT - 1);
}

static bool8 CheckWaterCompletion(u16 headerId)
{
    const struct WildPokemonInfo *waterInfo;
    
    if (headerId == HEADER_NONE)
        return FALSE;
    
    waterInfo = gWildMonHeaders[headerId].waterMonsInfo;
    if (waterInfo == NULL)
        return FALSE;
    
    return AreAllSpeciesCleared(waterInfo->wildPokemon, 0, WATER_WILD_COUNT - 1);
}

static bool8 CheckFishingCompletion(u16 headerId, u8 rod)
{
    const struct WildPokemonInfo *fishInfo;
    u8 startSlot, endSlot;
    
    if (headerId == HEADER_NONE)
        return FALSE;
    
    fishInfo = gWildMonHeaders[headerId].fishingMonsInfo;
    if (fishInfo == NULL)
        return FALSE;
    
    switch (rod)
    {
    case OLD_ROD:
        startSlot = OLD_ROD_START;
        endSlot = OLD_ROD_END;
        break;
    case GOOD_ROD:
        startSlot = GOOD_ROD_START;
        endSlot = GOOD_ROD_END;
        break;
    case SUPER_ROD:
        startSlot = SUPER_ROD_START;
        endSlot = SUPER_ROD_END;
        break;
    default:
        return FALSE;
    }
    
    return AreAllSpeciesCleared(fishInfo->wildPokemon, startSlot, endSlot);
}

// ============================================
// Public API (with caching)
// ============================================

bool8 IsLandTerrainCompleted(u16 headerId)
{
    struct CompletionCacheEntry *entry;
    
    if (headerId == HEADER_NONE)
        return FALSE;
    
    entry = GetOrCreateCacheEntry(headerId);
    
    if (!entry->valid)
    {
        entry->landCompleted = CheckLandCompletion(headerId);
        entry->waterCompleted = CheckWaterCompletion(headerId);
        entry->oldRodCompleted = CheckFishingCompletion(headerId, OLD_ROD);
        entry->goodRodCompleted = CheckFishingCompletion(headerId, GOOD_ROD);
        entry->superRodCompleted = CheckFishingCompletion(headerId, SUPER_ROD);
        entry->valid = TRUE;
    }
    
    return entry->landCompleted;
}

bool8 IsWaterTerrainCompleted(u16 headerId)
{
    struct CompletionCacheEntry *entry;
    
    if (headerId == HEADER_NONE)
        return FALSE;
    
    entry = GetOrCreateCacheEntry(headerId);
    
    if (!entry->valid)
    {
        entry->landCompleted = CheckLandCompletion(headerId);
        entry->waterCompleted = CheckWaterCompletion(headerId);
        entry->oldRodCompleted = CheckFishingCompletion(headerId, OLD_ROD);
        entry->goodRodCompleted = CheckFishingCompletion(headerId, GOOD_ROD);
        entry->superRodCompleted = CheckFishingCompletion(headerId, SUPER_ROD);
        entry->valid = TRUE;
    }
    
    return entry->waterCompleted;
}

bool8 IsFishingRodCompleted(u16 headerId, u8 rod)
{
    struct CompletionCacheEntry *entry;
    
    if (headerId == HEADER_NONE)
        return FALSE;
    
    entry = GetOrCreateCacheEntry(headerId);
    
    if (!entry->valid)
    {
        entry->landCompleted = CheckLandCompletion(headerId);
        entry->waterCompleted = CheckWaterCompletion(headerId);
        entry->oldRodCompleted = CheckFishingCompletion(headerId, OLD_ROD);
        entry->goodRodCompleted = CheckFishingCompletion(headerId, GOOD_ROD);
        entry->superRodCompleted = CheckFishingCompletion(headerId, SUPER_ROD);
        entry->valid = TRUE;
    }
    
    switch (rod)
    {
    case OLD_ROD:
        return entry->oldRodCompleted;
    case GOOD_ROD:
        return entry->goodRodCompleted;
    case SUPER_ROD:
        return entry->superRodCompleted;
    default:
        return FALSE;
    }
}

void GetTerrainProgress(u16 headerId, u8 terrainType, u8 *cleared, u8 *total)
{
    const struct WildPokemonInfo *info;
    u8 startSlot, endSlot;
    
    *cleared = 0;
    *total = 0;
    
    if (headerId == HEADER_NONE)
        return;
    
    switch (terrainType)
    {
    case TERRAIN_TYPE_LAND:
        info = gWildMonHeaders[headerId].landMonsInfo;
        if (info == NULL)
            return;
        CountUniqueSpeciesProgress(info->wildPokemon, 0, LAND_WILD_COUNT - 1, cleared, total);
        break;
        
    case TERRAIN_TYPE_WATER:
        info = gWildMonHeaders[headerId].waterMonsInfo;
        if (info == NULL)
            return;
        CountUniqueSpeciesProgress(info->wildPokemon, 0, WATER_WILD_COUNT - 1, cleared, total);
        break;
        
    case TERRAIN_TYPE_OLD_ROD:
        info = gWildMonHeaders[headerId].fishingMonsInfo;
        if (info == NULL)
            return;
        startSlot = OLD_ROD_START;
        endSlot = OLD_ROD_END;
        CountUniqueSpeciesProgress(info->wildPokemon, startSlot, endSlot, cleared, total);
        break;
        
    case TERRAIN_TYPE_GOOD_ROD:
        info = gWildMonHeaders[headerId].fishingMonsInfo;
        if (info == NULL)
            return;
        startSlot = GOOD_ROD_START;
        endSlot = GOOD_ROD_END;
        CountUniqueSpeciesProgress(info->wildPokemon, startSlot, endSlot, cleared, total);
        break;
        
    case TERRAIN_TYPE_SUPER_ROD:
        info = gWildMonHeaders[headerId].fishingMonsInfo;
        if (info == NULL)
            return;
        startSlot = SUPER_ROD_START;
        endSlot = SUPER_ROD_END;
        CountUniqueSpeciesProgress(info->wildPokemon, startSlot, endSlot, cleared, total);
        break;
    }
}

// ============================================
// Terrain Completion Message
// ============================================

// Track last completed terrain to avoid repeat notifications
static EWRAM_DATA u16 sLastCompletedHeaderId = HEADER_NONE;
static EWRAM_DATA u8 sLastCompletedTerrainType = 0xFF;

// Helper: Get wild mon header ID for current map
static u16 GetCurrentMapWildHeaderId(void)
{
    u16 i;
    
    for (i = 0; ; i++)
    {
        const struct WildPokemonHeader *wildHeader = &gWildMonHeaders[i];
        if (wildHeader->mapGroup == MAP_GROUP(MAP_UNDEFINED))
            return HEADER_NONE;
        
        if (gWildMonHeaders[i].mapGroup == gSaveBlock1Ptr->location.mapGroup &&
            gWildMonHeaders[i].mapNum == gSaveBlock1Ptr->location.mapNum)
        {
            return i;
        }
    }
}

// Check if a terrain type just became complete after clearing a species
static bool8 IsTerrainNewlyComplete(u16 headerId, u8 terrainType)
{
    u8 cleared, total;
    
    GetTerrainProgress(headerId, terrainType, &cleared, &total);
    
    // Terrain must have encounters and all must be cleared
    if (total == 0 || cleared < total)
        return FALSE;
    
    // Avoid repeat notifications for same terrain
    if (sLastCompletedHeaderId == headerId && sLastCompletedTerrainType == terrainType)
        return FALSE;
    
    return TRUE;
}

void CheckAndShowTerrainCompletionMessage(u16 species)
{
    u16 headerId;
    u8 terrainType;
    
    // Suppress unused parameter warning
    (void)species;
    
    // Get current map's wild header
    headerId = GetCurrentMapWildHeaderId();
    if (headerId == HEADER_NONE)
        return;
    
    // Check each terrain type for new completion
    for (terrainType = 0; terrainType < TERRAIN_TYPE_COUNT; terrainType++)
    {
        if (IsTerrainNewlyComplete(headerId, terrainType))
        {
            // Mark as completed to avoid repeats
            sLastCompletedHeaderId = headerId;
            sLastCompletedTerrainType = terrainType;
            
            // Play completion sound (SE_EXP_MAX gives satisfying feedback)
            PlaySE(SE_EXP_MAX);
            
            // Note: Full text display in battle context is complex.
            // The sound provides immediate feedback, and the status banner
            // will show 100% completion on next map entry.
            return;
        }
    }
}
