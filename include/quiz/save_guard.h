#ifndef GUARD_QUIZ_SAVE_GUARD_H
#define GUARD_QUIZ_SAVE_GUARD_H

#include "global.h"

// Keeps a saved game safe when it is loaded by a newer build of the game.
// The rules for changing anything that is saved are in SAVE_COMPAT.md.
//
// Every save is stamped with a fingerprint of the build that wrote it and of
// the map the player stood on. On CONTINUE:
//  - another build: the quest log ("Previously on your quest...") is dropped,
//    because it replays recorded steps on maps that may have changed;
//  - the map under the player was edited since the save: the player starts
//    outside the last Pokemon Center they used instead of where they saved,
//    so they can never load into a wall or beside reshuffled people.
// A save from before the stamp existed has zeros there and loads as it is.

// Before the save blocks are written.
void SaveGuard_StampSave(void);

// When CONTINUE is picked, before the quest log decides whether to play.
void SaveGuard_OnContinue(void);

// TRUE if the saved map differs from the one in this build. Called once on
// continue; the caller then warps to the last heal location.
bool8 SaveGuard_SavedMapChanged(void);

#endif // GUARD_QUIZ_SAVE_GUARD_H
