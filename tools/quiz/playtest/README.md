# Playtest tools (headless)

Plays the built ROM in mGBA (libretro core, no window) and reports what breaks.
Nothing here is built into the game.

Setup on a fresh machine: `apt-get install binutils-arm-none-eabi libpng-dev libretro-mgba`,
build agbcc, `make`. Run the scripts from this folder.

| Script | What it does |
| --- | --- |
| `boot.py` | Plays the real intro with button presses (naming included) and saves `/tmp/boot.st` |
| `mkbase.py` | From `/tmp/boot.st`, makes `/tmp/base6.st`: a full level 100 team for the sweeps |
| `sweep_lessons.py LO HI` | Every lesson spot: LESSON, every card, miss then pass the check, prize, second visit, TALK/READ, B |
| `sweep_trainers.py LO HI` | Every trainer on the map: fight, one wrong answer, checks the pool, question counts, end state |
| `sweep_trainers_pass2.py` | Re-runs double battles and anyone the first pass fought by mistake (needs `/tmp/trainers_all.json`) |
| `sweep_wild.py` | One battle per wild species |
| `one_off_wild.py` | Snorlax, Electrode, Hypno, legendary birds, Mewtwo |
| `bosses.py` | Rival, Giovanni, Elite Four |
| `gym_parts.py` | Gym leaders ask every scenario part, even with double damage |

`g.py` is the driver: walk with path-finding (`travel`, `edge`), talk, answer
questions right or wrong on purpose (`battle2`, works in double battles), run a
lesson (`do_lesson`), and run any event script on the release ROM without a
debug build (`script`, `warp`). Save states (`/tmp/*.st`) only load on the build
that made them: re-run `boot.py` and `mkbase.py` after every `make`.

Known limits: two trainers cannot be reached by warping (a swimmer in open
water, a biker on the Cycling Road slope).
