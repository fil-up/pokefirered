#include "global.h"
#include "quiz/section_config.h"
#include "constants/map_groups.h"
#include "constants/flags.h"
#include "event_data.h"
#include "overworld.h"
#include "constants/region_map_sections.h"
#include "quiz/grades_map.h"

// Get the section number (1-8) for a given map ID
// Sections are aligned with gym progression:
// 1 = Pre-Brock, 2 = Pre-Misty, 3 = Pre-Surge, 4 = Pre-Erika
// 5 = Pre-Koga, 6 = Pre-Sabrina, 7 = Pre-Blaine, 8 = Pre-Champion
u8 Quiz_GetSectionForMap(u16 mapId)
{
    switch (mapId)
    {
        // ========================================
        // SECTION 1: Pre-Brock (Intro topics)
        // ========================================
        case MAP_PALLET_TOWN:
        case MAP_PALLET_TOWN_PLAYERS_HOUSE_1F:
        case MAP_PALLET_TOWN_PLAYERS_HOUSE_2F:
        case MAP_PALLET_TOWN_RIVALS_HOUSE:
        case MAP_PALLET_TOWN_PROFESSOR_OAKS_LAB:
        case MAP_ROUTE1:
        case MAP_ROUTE2:
        case MAP_VIRIDIAN_CITY:
        case MAP_VIRIDIAN_CITY_HOUSE:
        case MAP_VIRIDIAN_CITY_SCHOOL:
        case MAP_VIRIDIAN_CITY_MART:
        case MAP_VIRIDIAN_CITY_POKEMON_CENTER_1F:
        case MAP_VIRIDIAN_CITY_POKEMON_CENTER_2F:
        case MAP_VIRIDIAN_FOREST:
        case MAP_PEWTER_CITY:
        case MAP_PEWTER_CITY_MART:
        case MAP_PEWTER_CITY_HOUSE1:
        case MAP_PEWTER_CITY_HOUSE2:
        case MAP_PEWTER_CITY_POKEMON_CENTER_1F:
        case MAP_PEWTER_CITY_POKEMON_CENTER_2F:
        case MAP_PEWTER_CITY_GYM:
        // Phase 16: the museum is the "health system museum" (Flow of Funds hall)
        case MAP_PEWTER_CITY_MUSEUM_1F:
        case MAP_PEWTER_CITY_MUSEUM_2F:
            return QUIZ_SECTION_BROCK;

        // ========================================
        // SECTION 2: Pre-Misty (Medical/Dental focus)
        // ========================================
        case MAP_ROUTE3:
        case MAP_MT_MOON_1F:
        case MAP_MT_MOON_B1F:
        case MAP_MT_MOON_B2F:
        case MAP_ROUTE4:
        case MAP_CERULEAN_CITY:
        case MAP_CERULEAN_CITY_HOUSE1:
        case MAP_CERULEAN_CITY_HOUSE2:
        case MAP_CERULEAN_CITY_HOUSE3:
        case MAP_CERULEAN_CITY_HOUSE4:
        case MAP_CERULEAN_CITY_HOUSE5:
        case MAP_CERULEAN_CITY_POKEMON_CENTER_1F:
        case MAP_CERULEAN_CITY_POKEMON_CENTER_2F:
        case MAP_CERULEAN_CITY_BIKE_SHOP:
        case MAP_CERULEAN_CITY_MART:
        case MAP_CERULEAN_CITY_GYM:
        case MAP_ROUTE24:
        case MAP_ROUTE25:
            return QUIZ_SECTION_MISTY;

        // ========================================
        // SECTION 3: Pre-Surge (Pharmacy/Trend focus)
        // ========================================
        case MAP_ROUTE5:
        case MAP_ROUTE6:
        case MAP_VERMILION_CITY:
        case MAP_VERMILION_CITY_HOUSE1:
        case MAP_VERMILION_CITY_HOUSE2:
        case MAP_VERMILION_CITY_HOUSE3:
        case MAP_VERMILION_CITY_POKEMON_CENTER_1F:
        case MAP_VERMILION_CITY_POKEMON_CENTER_2F:
        case MAP_VERMILION_CITY_POKEMON_FAN_CLUB:
        case MAP_VERMILION_CITY_MART:
        case MAP_VERMILION_CITY_GYM:
        case MAP_SSANNE_EXTERIOR:
        case MAP_SSANNE_1F_CORRIDOR:
        case MAP_SSANNE_2F_CORRIDOR:
        case MAP_SSANNE_3F_CORRIDOR:
        case MAP_SSANNE_B1F_CORRIDOR:
        case MAP_SSANNE_DECK:
        case MAP_SSANNE_KITCHEN:
        case MAP_SSANNE_CAPTAINS_OFFICE:
        case MAP_SSANNE_1F_ROOM1:
        case MAP_SSANNE_1F_ROOM2:
        case MAP_SSANNE_1F_ROOM3:
        case MAP_SSANNE_1F_ROOM4:
        case MAP_SSANNE_1F_ROOM5:
        case MAP_SSANNE_1F_ROOM6:
        case MAP_SSANNE_1F_ROOM7:
        case MAP_SSANNE_2F_ROOM1:
        case MAP_SSANNE_2F_ROOM2:
        case MAP_SSANNE_2F_ROOM3:
        case MAP_SSANNE_2F_ROOM4:
        case MAP_SSANNE_2F_ROOM5:
        case MAP_SSANNE_2F_ROOM6:
        case MAP_SSANNE_B1F_ROOM1:
        case MAP_SSANNE_B1F_ROOM2:
        case MAP_SSANNE_B1F_ROOM3:
        case MAP_SSANNE_B1F_ROOM4:
        case MAP_SSANNE_B1F_ROOM5:
        case MAP_ROUTE11:
        case MAP_DIGLETTS_CAVE_NORTH_ENTRANCE:
        case MAP_DIGLETTS_CAVE_B1F:
        case MAP_DIGLETTS_CAVE_SOUTH_ENTRANCE:
        case MAP_UNDERGROUND_PATH_NORTH_ENTRANCE:
        case MAP_UNDERGROUND_PATH_NORTH_SOUTH_TUNNEL:
        case MAP_UNDERGROUND_PATH_SOUTH_ENTRANCE:
            return QUIZ_SECTION_SURGE;

        // ========================================
        // SECTION 4: Pre-Erika (ASOPs/Underwriting intro)
        // ========================================
        case MAP_ROUTE7:
        case MAP_ROUTE8:
        case MAP_ROUTE9:
        case MAP_ROUTE10:
        case MAP_ROCK_TUNNEL_1F:
        case MAP_ROCK_TUNNEL_B1F:
        case MAP_POWER_PLANT:
        case MAP_LAVENDER_TOWN:
        case MAP_LAVENDER_TOWN_POKEMON_CENTER_1F:
        case MAP_LAVENDER_TOWN_POKEMON_CENTER_2F:
        case MAP_LAVENDER_TOWN_VOLUNTEER_POKEMON_HOUSE:
        case MAP_LAVENDER_TOWN_HOUSE1:
        case MAP_LAVENDER_TOWN_HOUSE2:
        case MAP_LAVENDER_TOWN_MART:
        case MAP_POKEMON_TOWER_1F:
        case MAP_POKEMON_TOWER_2F:
        case MAP_POKEMON_TOWER_3F:
        case MAP_POKEMON_TOWER_4F:
        case MAP_POKEMON_TOWER_5F:
        case MAP_POKEMON_TOWER_6F:
        case MAP_POKEMON_TOWER_7F:
        case MAP_CELADON_CITY:
        case MAP_CELADON_CITY_DEPARTMENT_STORE_1F:
        case MAP_CELADON_CITY_DEPARTMENT_STORE_2F:
        case MAP_CELADON_CITY_DEPARTMENT_STORE_3F:
        case MAP_CELADON_CITY_DEPARTMENT_STORE_4F:
        case MAP_CELADON_CITY_DEPARTMENT_STORE_5F:
        case MAP_CELADON_CITY_DEPARTMENT_STORE_ROOF:
        case MAP_CELADON_CITY_DEPARTMENT_STORE_ELEVATOR:
        case MAP_CELADON_CITY_CONDOMINIUMS_1F:
        case MAP_CELADON_CITY_CONDOMINIUMS_2F:
        case MAP_CELADON_CITY_CONDOMINIUMS_3F:
        case MAP_CELADON_CITY_CONDOMINIUMS_ROOF:
        case MAP_CELADON_CITY_CONDOMINIUMS_ROOF_ROOM:
        case MAP_CELADON_CITY_POKEMON_CENTER_1F:
        case MAP_CELADON_CITY_POKEMON_CENTER_2F:
        case MAP_CELADON_CITY_GAME_CORNER:
        case MAP_CELADON_CITY_GAME_CORNER_PRIZE_ROOM:
        case MAP_CELADON_CITY_GYM:
        case MAP_CELADON_CITY_RESTAURANT:
        case MAP_CELADON_CITY_HOUSE1:
        case MAP_CELADON_CITY_HOTEL:
        case MAP_ROCKET_HIDEOUT_B1F:
        case MAP_ROCKET_HIDEOUT_B2F:
        case MAP_ROCKET_HIDEOUT_B3F:
        case MAP_ROCKET_HIDEOUT_B4F:
        case MAP_ROCKET_HIDEOUT_ELEVATOR:
        case MAP_UNDERGROUND_PATH_WEST_ENTRANCE:
        case MAP_UNDERGROUND_PATH_EAST_WEST_TUNNEL:
        case MAP_UNDERGROUND_PATH_EAST_ENTRANCE:
            return QUIZ_SECTION_ERIKA;

        // ========================================
        // SECTION 5: Pre-Koga (Employee Benefits focus)
        // ========================================
        case MAP_ROUTE12:
        case MAP_ROUTE13:
        case MAP_ROUTE14:
        case MAP_ROUTE15:
        case MAP_FUCHSIA_CITY:
        case MAP_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE:
        case MAP_FUCHSIA_CITY_MART:
        case MAP_FUCHSIA_CITY_SAFARI_ZONE_OFFICE:
        case MAP_FUCHSIA_CITY_GYM:
        case MAP_FUCHSIA_CITY_HOUSE1:
        case MAP_FUCHSIA_CITY_HOUSE2:
        case MAP_FUCHSIA_CITY_HOUSE3:
        case MAP_FUCHSIA_CITY_POKEMON_CENTER_1F:
        case MAP_FUCHSIA_CITY_POKEMON_CENTER_2F:
        case MAP_FUCHSIA_CITY_WARDENS_HOUSE:
        case MAP_SAFARI_ZONE_CENTER:
        case MAP_SAFARI_ZONE_EAST:
        case MAP_SAFARI_ZONE_NORTH:
        case MAP_SAFARI_ZONE_WEST:
        case MAP_SAFARI_ZONE_CENTER_REST_HOUSE:
        case MAP_SAFARI_ZONE_EAST_REST_HOUSE:
        case MAP_SAFARI_ZONE_NORTH_REST_HOUSE:
        case MAP_SAFARI_ZONE_WEST_REST_HOUSE:
        case MAP_SAFARI_ZONE_SECRET_HOUSE:
            return QUIZ_SECTION_KOGA;

        // ========================================
        // SECTION 6: Pre-Sabrina (Advanced Benefits)
        // ========================================
        case MAP_SAFFRON_CITY:
        case MAP_SAFFRON_CITY_CONNECTION:
        case MAP_SAFFRON_CITY_GYM:
        case MAP_SAFFRON_CITY_DOJO:
        case MAP_SAFFRON_CITY_COPYCATS_HOUSE_1F:
        case MAP_SAFFRON_CITY_COPYCATS_HOUSE_2F:
        case MAP_SAFFRON_CITY_HOUSE:
        case MAP_SAFFRON_CITY_MART:
        case MAP_SAFFRON_CITY_POKEMON_CENTER_1F:
        case MAP_SAFFRON_CITY_POKEMON_CENTER_2F:
        case MAP_SAFFRON_CITY_MR_PSYCHICS_HOUSE:
        case MAP_SAFFRON_CITY_POKEMON_TRAINER_FAN_CLUB:
        case MAP_SILPH_CO_1F:
        case MAP_SILPH_CO_2F:
        case MAP_SILPH_CO_3F:
        case MAP_SILPH_CO_4F:
        case MAP_SILPH_CO_5F:
        case MAP_SILPH_CO_6F:
        case MAP_SILPH_CO_7F:
        case MAP_SILPH_CO_8F:
        case MAP_SILPH_CO_9F:
        case MAP_SILPH_CO_10F:
        case MAP_SILPH_CO_11F:
        case MAP_SILPH_CO_ELEVATOR:
            return QUIZ_SECTION_SABRINA;

        // ========================================
        // SECTION 7: Pre-Blaine (Cumulative review)
        // ========================================
        case MAP_ROUTE16:
        case MAP_ROUTE17:
        case MAP_ROUTE18:
        case MAP_ROUTE19:
        case MAP_ROUTE20:
        case MAP_ROUTE21_NORTH:
        case MAP_ROUTE21_SOUTH:
        case MAP_SEAFOAM_ISLANDS_1F:
        case MAP_SEAFOAM_ISLANDS_B1F:
        case MAP_SEAFOAM_ISLANDS_B2F:
        case MAP_SEAFOAM_ISLANDS_B3F:
        case MAP_SEAFOAM_ISLANDS_B4F:
        case MAP_CINNABAR_ISLAND:
        case MAP_CINNABAR_ISLAND_GYM:
        case MAP_CINNABAR_ISLAND_POKEMON_LAB_ENTRANCE:
        case MAP_CINNABAR_ISLAND_POKEMON_LAB_LOUNGE:
        case MAP_CINNABAR_ISLAND_POKEMON_LAB_RESEARCH_ROOM:
        case MAP_CINNABAR_ISLAND_POKEMON_LAB_EXPERIMENT_ROOM:
        case MAP_CINNABAR_ISLAND_POKEMON_CENTER_1F:
        case MAP_CINNABAR_ISLAND_POKEMON_CENTER_2F:
        case MAP_CINNABAR_ISLAND_MART:
        case MAP_POKEMON_MANSION_1F:
        case MAP_POKEMON_MANSION_2F:
        case MAP_POKEMON_MANSION_3F:
        case MAP_POKEMON_MANSION_B1F:
            return QUIZ_SECTION_BLAINE;

        // ========================================
        // SECTION 8: Pre-Champion (Final challenge)
        // ========================================
        case MAP_ROUTE22:
            // The rival's first fight on Route 22 comes right after Oak's
            // parcel, long before the ACA. Route 22 joins Section 8 once the
            // player can reach Giovanni (seventh badge).
            if (!FlagGet(FLAG_BADGE07_GET))
                return QUIZ_SECTION_BROCK;
            return QUIZ_SECTION_CHAMPION;
        case MAP_ROUTE23:
        case MAP_VICTORY_ROAD_1F:
        case MAP_VICTORY_ROAD_2F:
        case MAP_VICTORY_ROAD_3F:
        case MAP_INDIGO_PLATEAU_EXTERIOR:
        case MAP_POKEMON_LEAGUE_LORELEIS_ROOM:
        case MAP_POKEMON_LEAGUE_BRUNOS_ROOM:
        case MAP_POKEMON_LEAGUE_AGATHAS_ROOM:
        case MAP_POKEMON_LEAGUE_LANCES_ROOM:
        case MAP_POKEMON_LEAGUE_CHAMPIONS_ROOM:
        case MAP_POKEMON_LEAGUE_HALL_OF_FAME:
        case MAP_VIRIDIAN_CITY_GYM:  // Giovanni's Gym is Section 8
        case MAP_CERULEAN_CAVE_1F:
        case MAP_CERULEAN_CAVE_2F:
        case MAP_CERULEAN_CAVE_B1F:
        // Phase 16: Sevii Islands 1-3 hold the ACA lessons that do not fit
        // around Viridian (Giovanni's area only has 24 NPC slots)
        case MAP_ONE_ISLAND:
        case MAP_ONE_ISLAND_POKEMON_CENTER_1F:
        case MAP_ONE_ISLAND_POKEMON_CENTER_2F:
        case MAP_ONE_ISLAND_HOUSE1:
        case MAP_ONE_ISLAND_HOUSE2:
        case MAP_ONE_ISLAND_HARBOR:
        case MAP_ONE_ISLAND_KINDLE_ROAD:
        case MAP_ONE_ISLAND_KINDLE_ROAD_EMBER_SPA:
        case MAP_ONE_ISLAND_TREASURE_BEACH:
        case MAP_MT_EMBER_EXTERIOR:
        case MAP_MT_EMBER_SUMMIT_PATH_1F:
        case MAP_MT_EMBER_SUMMIT_PATH_2F:
        case MAP_MT_EMBER_SUMMIT_PATH_3F:
        case MAP_MT_EMBER_SUMMIT:
        case MAP_MT_EMBER_RUBY_PATH_1F:
        case MAP_MT_EMBER_RUBY_PATH_B1F:
        case MAP_MT_EMBER_RUBY_PATH_B1F_STAIRS:
        case MAP_MT_EMBER_RUBY_PATH_B2F:
        case MAP_MT_EMBER_RUBY_PATH_B2F_STAIRS:
        case MAP_MT_EMBER_RUBY_PATH_B3F:
        case MAP_MT_EMBER_RUBY_PATH_B4F:
        case MAP_MT_EMBER_RUBY_PATH_B5F:
        case MAP_TWO_ISLAND:
        case MAP_TWO_ISLAND_JOYFUL_GAME_CORNER:
        case MAP_TWO_ISLAND_HOUSE:
        case MAP_TWO_ISLAND_POKEMON_CENTER_1F:
        case MAP_TWO_ISLAND_POKEMON_CENTER_2F:
        case MAP_TWO_ISLAND_HARBOR:
        case MAP_TWO_ISLAND_CAPE_BRINK:
        case MAP_TWO_ISLAND_CAPE_BRINK_HOUSE:
        case MAP_THREE_ISLAND:
        case MAP_THREE_ISLAND_HOUSE1:
        case MAP_THREE_ISLAND_HOUSE2:
        case MAP_THREE_ISLAND_HOUSE3:
        case MAP_THREE_ISLAND_HOUSE4:
        case MAP_THREE_ISLAND_HOUSE5:
        case MAP_THREE_ISLAND_POKEMON_CENTER_1F:
        case MAP_THREE_ISLAND_POKEMON_CENTER_2F:
        case MAP_THREE_ISLAND_MART:
        case MAP_THREE_ISLAND_HARBOR:
        case MAP_THREE_ISLAND_PORT:
        case MAP_THREE_ISLAND_BOND_BRIDGE:
        case MAP_THREE_ISLAND_BERRY_FOREST:
        case MAP_THREE_ISLAND_DUNSPARCE_TUNNEL:
            return QUIZ_SECTION_CHAMPION;

        // Default: Return section 1 for unmapped areas
        default:
            return QUIZ_SECTION_BROCK;
    }
}

// Get the section number based on player's current map
u8 Quiz_GetCurrentSection(void)
{
    u16 currentMapId = (gSaveBlock1Ptr->location.mapGroup << 8) | gSaveBlock1Ptr->location.mapNum;
    return Quiz_GetSectionForMap(currentMapId);
}

// Sevii Islands 4 to 7 (post-game) belong to no section: no GRADES category
// on the town map. Their trainers ask a mixed review of every section.
bool8 Quiz_IsReviewMap(u16 mapId)
{
    u8 mapsec = Overworld_GetMapHeaderByGroupAndId(mapId >> 8, mapId & 0xFF)->regionMapSectionId;

    return mapsec >= SEVII_MAPSEC_START && mapsec < MAPSEC_NONE
        && QuizGradesMap_GetCategory(mapsec) == QUIZ_GRADES_MAPSEC_NONE;
}
