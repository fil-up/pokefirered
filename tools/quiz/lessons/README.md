# Lessons: image cards NPCs can teach

A lesson is a short deck of 240x160 picture cards the player flips through
in-game. Each card is one idea, tagged with a rung of the SOA verb ladder, and
every lesson ends with one check question.

    content/*.yaml  --build_lessons.py-->  graphics/lessons/<id>/*.bin
                                           src/data/lessons_gen.h
                                           include/constants/lessons.h

The generated files are committed, so a plain `make` needs no Python
packages. You only need Pillow and PyYAML when you change a lesson.

## Workflow

    pip install pillow pyyaml
    python3 tools/quiz/lessons/build_lessons.py    # render every lesson
    # look at graphics/lessons/<id>/preview/*.png
    make                                            # normal ROM
    make tidy && make LESSON_DEBUG=1                # ROM that boots into the lesson browser

Run `make tidy` when switching between a normal and a LESSON_DEBUG build.
In the debug browser, leaving a lesson (B, or finishing it) opens the next one.

The builder fails loudly if text does not fit a card (`CardError`), so a
lesson that builds is a lesson that renders.

## Buttons in the viewer

| Button | Card | Check question |
|---|---|---|
| D-pad Right / Down | next card | pick that answer |
| D-pad Left / Up | previous card | pick that answer |
| R / L | jump to next / previous level | L = review the cards |
| A | "More" detail if the card has one, else next card | |
| SELECT | one-screen recap | |
| B | back, or exit the lesson | exit |

## Writing a lesson

One YAML file per lesson in `content/`. Top-level keys:

    id: S1_L01                      # folder + C symbol
    const: LESSON_DATES_AND_LAGS    # constant used in scripts
    name: Dates & Lags
    cards: [...]                    # in ladder order
    recap: {heading, bullets: [{level, text}]}

Levels (tabs): `list`, `describe`, `compare`, `calc`, `trap`, `quiz`.
Keep cards grouped by level in that order, because L/R jump by level.

Card types (see `cards.py` for the fields each one takes):

| type | Use it for |
|---|---|
| `title` | lesson name plus what the player will be able to do |
| `list` | up to 5 numbered items with a short note each |
| `timeline` | points on a line, optional spans between them |
| `term` | one definition, bullets, an example |
| `compare` | two columns plus a "Key:" line |
| `calc` | small table, steps, boxed result |
| `memo` | a flawed memo with FLAW and FIX (critique practice) |
| `check` | the 4-way question; needs `answer`, `right`, `wrong` |

Any normal card can carry a `detail:` card, shown with A. Wrap a phrase in
`*asterisks*` to colour it. `s1_l01_dates_and_lags.yaml` uses every type.

## Hooking a lesson to an NPC or sign

    showlesson LESSON_DATES_AND_LAGS
    goto_if_eq VAR_RESULT, FALSE, SomeMap_EventScript_NotPassed

`showlesson` fades out, runs the viewer, and returns to the script.
`VAR_RESULT` is TRUE when the player answered the check question correctly.
See `data/maps/ViridianCity_School/scripts.inc` for a sign that gives a
one-time reward on a pass.

## Size

Each card costs roughly 3-4 KB of ROM after compression (about 60 KB for the
20 images in Dates & Lags). The ROM has well under 1 MB spare below 16 MB, so
the full curriculum will push the ROM past 16 MB. The linker script already
allows 32 MB.
