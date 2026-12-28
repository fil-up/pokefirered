# Save compatibility: a save must survive every update

A player's in-game save (START > SAVE, the `.srm` / `.sav` file) has to load in
every later build with all progress in place. This file is the contract that
keeps that true, and the checks that enforce it.

Emulator save states are a different thing: they are a snapshot of one exact
build and are not expected to work in another. See "Save states" below.

## Before a build goes to a player

```
make                 # build the ROM
make check-saves     # must end with "N of N saves load with all progress"
```

`make check-saves` runs two checks (python3, plus the mGBA libretro core for
the second: `apt install libretro-mgba`):

1. `tools/quiz/save_compat/check_ids.py`: nothing that a save stores by number
   has been renumbered (flags, vars, species, items, moves, trainers, maps,
   layouts, game stats, GRADES topics). The numbers that have shipped are in
   `tools/quiz/save_compat/ids.lock.json`.
2. `tools/quiz/save_compat/test_upgrade.py`: every save in
   `tools/quiz/save_compat/fixtures/` (each written by an older build) is
   loaded in the new ROM through CONTINUE, and the party, bag, money, flags,
   vars, PC boxes, quiz data and GRADES record in memory must equal the file.
   It then saves again from the START menu and checks the new file too.

A FAIL means the build would cost the player progress. Fix the build, never
the fixture or the lock.

When the build is good and is handed to a player:

```
python3 tools/quiz/save_compat/check_ids.py --update        # if it reported new names
python3 tools/quiz/save_compat/make_fixture.py tools/quiz/save_compat/fixtures/YYYY-MM-DD-what.sav
```

and commit both, so the next build is tested against this one. Best of all,
drop a copy of the player's real `.srm` into `fixtures/` (renamed `.sav`) now
and then: `test_upgrade.py their.srm` also takes a file directly.

To look inside a save: `python3 tools/quiz/save_compat/savefile.py info file.srm`.

## What is safe to change

No save impact, change freely:

- question text, answers, explanations, which answer is right, adding or
  removing questions (`questions_201u.csv`);
- lesson text, images and order of cards; NPC and sign dialogue; scripts;
- trainer parties, wild encounter tables, levels, clocks, damage rules and
  every other tunable;
- a topic's display `name`, a block's `name`.

Safe, with one visible effect:

- editing a map (tiles, size, moving or adding people, doors, signs): a player
  whose save is on that exact map restarts outside the last Pokemon Center
  they used, once, instead of where they saved. Nothing else changes for them.
- adding questions to a wild species: a species they had "seen all questions"
  of goes back to learning until they see the new ones. Caught stays caught.

## What needs care

- **New flag or var**: use a spare vanilla number (`FLAG_0x...`, `VAR_0x...`)
  that nothing else uses, as the lesson prize flags do. `check_ids.py` fails
  if a new name lands on a number that is already in use.
- **New saved field**: add it at the very end of `struct SaveBlock1`, after
  `quizStamp`, where an older save reads as zeros, and make zero mean "not
  set". 44 bytes are free there (size 0x3DD4 of 0x3E00). Then update the size
  assert in `src/quiz/save_guard.c` and add an offset assert for the field.
  More room, if ever needed: `quizData` (64 bytes, the dead V1 record),
  `unused_360A` (14), `unused_3D24` (16).
- **New GRADES topic**: add it at the END of `"topics"` in
  `data/questions/config_201u.json`. 95 of 96 slots are used, so there is room
  for one more; a second needs an overflow array in a new saved field.
- **New map**: add it at the end of its group in `map_groups.json`.

## Never

- insert, remove, reorder or resize a field of `SaveBlock1`, `SaveBlock2` or
  `PokemonStorage` (the build fails in `src/quiz/save_guard.c`);
- move or delete a topic in `config_201u.json`, or change its `"version"`
  (it wipes every GRADES record; `build_201u.py` and the build refuse);
- renumber or delete a flag, var, species, item, move, trainer or map;
- change how a saved byte is read without handling the old meaning.

If one of these is truly needed, write a migration that runs on load and turns
the old data into the new, add a fixture that proves it, and only then run
`check_ids.py --update --force`.

## What the game does on CONTINUE after an update

Every save is stamped with a fingerprint of the build and of the map the
player stood on (`src/quiz/save_guard.c`).

- Another build: the quest log ("Previously on your quest...") is skipped once.
- The saved map was edited: the player starts outside the last Pokemon Center
  they used (Pallet Town if none), so they cannot load into a wall or next to
  people whose places changed.
- A save from before the stamp existed (before 2026-12-28) loads as it is.

## Save states

A RetroArch save state holds the whole machine, including pointers into the
ROM, so a state made on one build will usually crash or glitch on another.
The rule for players: before installing a new build, load the game the way
you last left it and do an in-game save. After the update, start with
CONTINUE, then make fresh states.

## What this does not cover

- a save made in the middle of a battle or a lesson (the game cannot save there);
- hand-edited or corrupted save files;
- progress kept only in a save state.
