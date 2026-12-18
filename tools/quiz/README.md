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

Every distinct `Broad_Category` + `Sub_Topic` pair is a **topic**. The generator numbers the topics in sorted order and writes the number on each question (`struct QuizQuestion.topicId`), plus the name tables `gQuizTopicNames`, `gQuizTopicCategories` and `gQuizCategoryNames`.

The game saves the player's right/total counts per topic id (`src/quiz/quiz_stats.c`) and shows them on the GRADES screen. Adding, removing or renaming a topic renumbers them, so the generator also writes `QUIZ_TOPICS_VERSION`, a fingerprint of the topic list: when it changes, the saved counts are cleared the next time the game reads them. Editing questions inside existing topics does not clear anything. The save has room for 64 topics (`QUIZ_STATS_MAX_TOPICS` in `include/global.h`); the build fails if the bank has more.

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
