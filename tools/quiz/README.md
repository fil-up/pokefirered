# Quiz Build Tools

Tools for building quiz question data from CSV files into compiled C code for Poke Palace FireRed.

## Requirements

- Python 3.8+
- No external dependencies (stdlib only)

## Scripts

### validate_questions.py

Validates a quiz question CSV file for correctness and GBA constraints.

**Usage:**
```bash
python validate_questions.py questions.csv [--strict]
```

**Options:**
- `--strict`: Enable strict mode (warns on approaching length limits, duplicates)

**Validation Rules:**
- Each question must have exactly 4 options (A, B, C, D)
- Question text ≤ 120 characters (GBA screen limit)
- Answer text ≤ 40 characters (GBA screen limit)
- Correct answer must be A, B, C, or D
- Difficulty must be 1-5
- All required fields must be present

**Exit Codes:**
- 0: Validation passed
- 1: Validation failed

---

### build_questions.py

Generates C source files from a validated CSV file.

**Usage:**
```bash
python build_questions.py questions.csv --mapping species_map.json --out-dir ../
```

**Options:**
- `--mapping`: Path to species_map.json (maps species to question IDs)
- `--out-dir`: Output directory containing `include/` and `src/` subdirs

**Output Files:**
- `include/quiz/questions_gen.h`: Header with struct definitions and extern declarations
- `src/quiz/questions_gen.c`: Source with question data and bank arrays

---

## CSV Format

The input CSV must have these columns:

| Column | Description | Constraints |
|--------|-------------|-------------|
| Question_ID | Unique identifier | e.g., "MQ.3.001" |
| Broad_Category | Topic category | Optional |
| Sub_Topic | Specific topic | Optional |
| Question_String | The question text | ≤ 120 chars |
| Option_Label | A, B, C, or D | Required |
| Option_Text | Answer choice text | ≤ 40 chars |
| Correct_Answer | A, B, C, or D | Required |
| Difficulty_Level | 1-5 | Required |
| Explanation | Shown on correct answer | Optional |

**Important:** Each question has **4 rows** (one per option A/B/C/D), all sharing the same Question_ID.

### Topics and the player's saved record

The GH 101 questions in this file are **not tracked**: every one carries `topicId = QUIZ_TOPIC_NONE`. The topics the game saves and shows on the GRADES screen are the GH 201-U lessons, which come from `build_201u.py` (next section).

---

## GH 201-U questions (build_201u.py)

The GH 201-U bank is a second, separate pipeline. Sections are filled one at a time; a section without 201-U questions keeps playing the GH 101 banks above.

```bash
python3 tools/quiz/build_201u.py      # run from the pokefirered folder
```

Reads `data/questions/questions_201u.csv` and `data/questions/config_201u.json`, writes `include/quiz/questions_201u_gen.h` and `src/quiz/questions_201u_gen.c` (both committed, so `make` needs no Python).

### questions_201u.csv: one row per question

| Column | Meaning |
|--------|---------|
| Question_ID | Unique, e.g. `S1.RES.012`, `S1.GYM.B2` |
| Section | 1-8, the gym section (see `src/quiz/section_config.c` for its maps) |
| Topic, LO, Source, Seed_Of, Image_Ref | For the author; not used by the game yet |
| Verb | SOA verb (Define, List, Explain, Compare, Calculate, Critique, Recommend...) |
| Level | L1-L6 on the verb ladder |
| Tier | `wild` (L1), `trainer` (L2-L4) or `gym` (L4-L6) |
| Gym_Scenario | Gym tier only. Rows sharing an id are the parts of one leader scenario, asked in file order |
| Lesson_ID | The GRADES topic, an id from `config_201u.json` |
| Question, A, B, C, D, Correct, Explanation | The question. No `$` or double quotes (not in the game font) |
| Exam_Answer | Model written answer. Shown after the explanation on trainer and gym questions, except calculations |

Text is wrapped by real pixel width using the small font's width table in `src/text.c`. Three lines of a question fit on screen; the generator prints a note for any question that needs R to read on.

### Who gets asked what

- **Wild**: each species in the section's `wild_species` list gets a bank of `bank_size` wild questions, spread in file order so early species carry early lessons. `Quiz_GetBank()` returns this bank in place of the GH 101 one. Every other species in the wild encounter tables is placed by `assign_wild_sections.py`: it gets three wild questions of the section (or area) of the place where the player first meets it, counting when Surf, each rod and Rock Smash open up, and writes `data/questions/wild_extra_201u.json`. Johto species have no bank: the game rolls three random questions from any section each time one is met (`Quiz_RollRandomBank()` in `src/quiz/quiz.c`). Run it before `build_201u.py` whenever encounter tables, `section_config.c` or the `wild_species` lists change.
- **Trainers** on a section's maps: the section's trainer tier, drawn without repeats in a battle.
- **Gym trainers**: the loose gym-tier questions first, then the trainer tier.
- **Gym leader**: scenario 1 for the first Pokemon, scenario 2 for the second, and so on. A part only moves on with a right answer; a FULL RESTORE sends the scenario back to part (a). If the parts run out, or a Pokemon has no scenario, questions come from the gym pool.
- **Elite Four (mock exam)**: each member asks the gym-tier questions of two sections (Lorelei 1-2, Bruno 3-4, Agatha 5-6, Lance 7-8), then the trainer tier of those sections if a long fight runs out. The Champion mixes the gym tier of all eight, and the Champion's last party Pokemon asks the final gym scenario of the player's weakest section on GRADES (`gQuizCategorySections` maps categories to sections).
- **Post-game review**: trainers on Sevii Islands 4 to 7 (map sections with no GRADES category, `Quiz_IsReviewMap()`) draw from a mixed sample of every section's trainer and gym tiers.

### config_201u.json

- `blocks`: the GRADES categories (one per topic block).
- `topics`: the lessons. A topic's id in the save is its position in this list, so **only add topics at the end**. If one has to move or go, raise `version` (1-255): that clears every player's saved record once.
- `sections`: wild species and bank size per section.
- `areas`: a few maps inside a section that carry one topic block of their own. A block with `"area": "FOF"` is asked on that area's `maps` (trainers) and by that area's `wild_species`, and nowhere else in the section. Its gym-tier rows still go to the section's gym. Example: Flow of Funds is a Section 1 block that lives on Route 3 (trainers plus Jigglypuff, Sandshrew and Bulbasaur), with its gym-tier questions in the Pewter Gym pool. In the game an area is a pool numbered after the eight sections (`Quiz201U_GetAreaForMap()`).

The save has room for 96 topics (`QUIZ_STATS_MAX_TOPICS` in `include/global.h`); the generator stops if the config has more.

### Town map view (build_grades_map.py)

On the GRADES screen, SELECT opens the town map. Each place shows its name, the percent right in its GRADES category, and the category name; B goes back to GRADES. The table of which category each map section belongs to is generated:

```
python3 tools/quiz/build_grades_map.py
```

It reads `src/quiz/section_config.c` (map to section), each map's `region_map_section` in `data/maps/*/map.json`, and the `areas` in `config_201u.json`, and writes `src/quiz/grades_map_gen.h`. A map section takes the category most of its maps are asked from; a route's Pokemon Center follows its route. Re-run it after changing `section_config.c`, the blocks, or the areas. Route 22's badge rule is coded by hand in `src/quiz/grades_map.c`. When a dungeon and its town or route have different categories (Pokemon Tower in Lavender Town), the map shows the dungeon.

---

## Species Mapping JSON Format

```json
{
  "SPECIES_RATTATA": {
    "maps": ["MAP_ROUTE1"],
    "difficulty_range": [1, 3],
    "questions": ["MQ.3.001", "MQ.3.002", "MQ.3.003"]
  },
  "SPECIES_PIDGEY": {
    "maps": ["MAP_ROUTE1", "MAP_ROUTE2"],
    "difficulty_range": [1, 3],
    "questions": ["MQ.3.004", "MQ.3.005"]
  }
}
```

**Fields:**
- `maps`: Which map(s) this species appears on (informational)
- `difficulty_range`: [min, max] difficulty for questions (informational)
- `questions`: Array of Question_IDs to include in this species' bank

---

## Integration with Make

Add to your Makefile:

```makefile
questions:
	python3 tools/quiz/validate_questions.py "$(QUESTION_CSV)"
	python3 tools/quiz/build_questions.py "$(QUESTION_CSV)" \
		--mapping data/questions/species_map.json \
		--out-dir .
```

Then run:
```bash
make questions
```
