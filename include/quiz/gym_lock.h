#ifndef GUARD_QUIZ_GYM_LOCK_H
#define GUARD_QUIZ_GYM_LOCK_H

#include "global.h"
#include "global.fieldmap.h"

// Gym challenge rules (Phase 16, Step 3):
//   - A gym is "open" until its badge is earned. While it is open, walking in
//     locks the player inside: the exit will not warp, and nothing heals.
//   - The only ways out are beating the leader or blacking out (a normal
//     whiteout to the last Pokemon Center). The exit door offers a forfeit so a
//     player can never get stuck (e.g. no Cut user in Celadon Gym).
//   - Once the badge is earned the gym behaves like any other building.

// Gym number 1-8 for a gym map, 0 for any other map.
u8 QuizGym_GetGymIdForMap(u16 mapId);

// TRUE if mapId is a gym whose badge has not been earned yet.
bool8 QuizGym_IsMapLocked(u16 mapId);

// TRUE while the player is standing inside a gym that is still locked.
bool8 QuizGym_IsPlayerLockedIn(void);
u8 QuizGym_GetLockedGymId(void);

// Warp checks, called before the engine starts a warp from the current map.
// Each returns TRUE if it started a script and the engine must not warp.
bool8 QuizGym_TryBlockExitWarp(const struct WarpEvent *warp);
bool8 QuizGym_TryConfirmEntryWarp(const struct WarpEvent *warp);

// Script special: finish the door warp that the entry prompt interrupted.
void QuizGym_DoEntryWarp(void);

#endif // GUARD_QUIZ_GYM_LOCK_H
