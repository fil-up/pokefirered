#ifndef GUARD_SECTION_CONFIG_H
#define GUARD_SECTION_CONFIG_H

#include "global.h"

// Number of game sections (aligned with gym progression)
#define QUIZ_NUM_SECTIONS 8

// Section constants (1-indexed for clarity)
#define QUIZ_SECTION_BROCK     1  // Pre-Brock: Pallet, Route 1, Viridian, Viridian Forest, Route 2, Pewter
#define QUIZ_SECTION_MISTY     2  // Pre-Misty: Route 3, Mt Moon, Route 4, Cerulean, Route 24-25
#define QUIZ_SECTION_SURGE     3  // Pre-Surge: Route 5-6, Vermilion, S.S. Anne, Route 11, Diglett's Cave
#define QUIZ_SECTION_ERIKA     4  // Pre-Erika: Route 7-10, Rock Tunnel, Lavender, Pokemon Tower, Celadon
#define QUIZ_SECTION_KOGA      5  // Pre-Koga: Route 12-15, Fuchsia, Safari Zone
#define QUIZ_SECTION_SABRINA   6  // Pre-Sabrina: Saffron City, Silph Co
#define QUIZ_SECTION_BLAINE    7  // Pre-Blaine: Route 19-21, Seafoam Islands, Cinnabar, Pokemon Mansion
#define QUIZ_SECTION_CHAMPION  8  // Pre-Champion: Route 22-23, Victory Road, Indigo Plateau

// Get the section number (1-8) for a given map ID
u8 Quiz_GetSectionForMap(u16 mapId);

// Get the section number based on player's current map
u8 Quiz_GetCurrentSection(void);

// Post-game Sevii Islands 4 to 7: trainers ask a mixed review of all sections
bool8 Quiz_IsReviewMap(u16 mapId);

#endif // GUARD_SECTION_CONFIG_H
