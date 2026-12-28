#!/usr/bin/env python3
"""
Generates the GH 201-U question tables for Poke Palace FireRed.

Reads
  data/questions/questions_201u.csv   one row per question (schema in tools/quiz/README.md)
  data/questions/config_201u.json     blocks, topics (lessons) and wild species per section
  data/questions/wild_extra_201u.json every other wild species, by the pool of the place where
                                      the player first meets it (assign_wild_sections.py writes it)

Writes
  include/quiz/questions_201u_gen.h
  src/quiz/questions_201u_gen.c

What the game gets:
  - one struct QuizQuestion per row
  - per section, three pools by tier: wild, trainer, gym (gym = loose gym-tier
    questions; scenario parts are kept apart)
  - per section, the gym leader's scenarios: ordered parts (a), (b), ...
  - a species bank for every wild species listed for a section that has wild
    questions (these replace the old GH 101 bank for that species)
  - the topic and category names for the GRADES screen and the saved record

Usage (from the pokefirered folder):
    python3 tools/quiz/build_201u.py
"""

import argparse
import csv
import json
import re
import sys
from collections import OrderedDict, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_questions import GBA_SAFE_CHARS, escape_string, sanitize_id  # noqa: E402

TIERS = ['wild', 'trainer', 'gym']
LEVELS = {'L1': 1, 'L2': 2, 'L3': 3, 'L4': 4, 'L5': 5, 'L6': 6}
NUM_SECTIONS = 8
MAX_TOPICS = 96          # QUIZ_STATS_MAX_TOPICS in include/global.h
TOPICS_VERSION = 100     # frozen: src/quiz/save_guard.c
TOPIC_LOCK = Path(__file__).resolve().parent / 'save_compat' / 'ids.lock.json'
MAX_QUESTION_CHARS = 500
MAX_ANSWER_CHARS = 110
MAX_NAME_CHARS = 26      # GRADES screen column
LINE_PIXELS = 220        # quiz text window: 28 tiles wide, text starts 2 px in
LINES_PER_PAGE = 3       # lines of question text on screen at once
REQUIRED = ['Question_ID', 'Section', 'Topic', 'LO', 'Verb', 'Level', 'Tier', 'Gym_Scenario', 'Source',
            'Seed_Of', 'Lesson_ID', 'Image_Ref', 'Question', 'A', 'B', 'C', 'D', 'Correct', 'Explanation',
            'Exam_Answer']


def fail(message):
    print(f'ERROR: {message}', file=sys.stderr)
    sys.exit(1)


def check_text(qid, field, text, limit):
    """Text must survive the trip to the GBA charmap unchanged and fit the box."""
    cleaned = text.replace('\u2019', "'").replace('\u2013', '-').replace('\u2014', '-')
    bad = sorted({c for c in cleaned if c not in GBA_SAFE_CHARS})
    if bad:
        fail(f'{qid} {field}: characters the game cannot print: {" ".join(bad)}')
    if len(cleaned) > limit:
        fail(f'{qid} {field}: {len(cleaned)} characters, limit {limit}')


class Font:
    """Glyph widths of the small font the battle quiz windows use, read from
    the game source, so text is wrapped by pixels and never runs off the box."""

    def __init__(self, root):
        text = (root / 'src' / 'text.c').read_text(encoding='utf-8')
        block = re.search(r'sFontSmallLatinGlyphWidths\[\]\s*=\s*\{(.*?)\};', text, re.S).group(1)
        self.widths = [int(n) for n in re.findall(r'\d+', block)]
        self.codes = {}
        for line in (root / 'charmap.txt').read_text(encoding='utf-8').splitlines():
            m = re.match(r"^'(\\?.)'\s*=\s*([0-9A-F]{2})\s*(@.*)?$", line)
            if m:
                self.codes[m.group(1)[-1]] = int(m.group(2), 16)

    def width(self, text):
        return sum(self.widths[self.codes[c]] if c in self.codes else 6 for c in text)

    def wrap(self, text):
        lines, line = [], ''
        for word in text.split():
            candidate = f'{line} {word}' if line else word
            if line and self.width(candidate) > LINE_PIXELS:
                lines.append(line)
                line = word
            else:
                line = candidate
        if line:
            lines.append(line)
        return lines


def game_text(font, text):
    """C string body for a question, answer or explanation: cleaned for the
    charmap, then wrapped by pixel width."""
    cleaned = escape_string(text, apply_word_wrap=False)
    return '\\n'.join(font.wrap(cleaned))


def load(csv_path, config_path):
    config = json.loads(config_path.read_text(encoding='utf-8'))
    blocks = config['blocks']
    topics = config['topics']
    block_index = {b['id']: i for i, b in enumerate(blocks)}
    topic_index = {t['id']: i for i, t in enumerate(topics)}
    if len(topics) > MAX_TOPICS:
        fail(f'{len(topics)} topics, the save has room for {MAX_TOPICS}')
    # A player's GRADES record is stored by topic number. The lock lists the
    # number of every topic that has shipped: none may move or go (SAVE_COMPAT.md).
    if TOPIC_LOCK.exists():
        locked = json.loads(TOPIC_LOCK.read_text(encoding='utf-8')).get('grades_topics', {})
        for topic_id, slot in locked.items():
            if topic_index.get(topic_id) != slot:
                fail(f'topic {topic_id} must stay at position {slot} in config_201u.json "topics" '
                     f'(now {topic_index.get(topic_id, "missing")}): saved GRADES records are stored by '
                     f'position. Add new topics at the END of the list; rename a topic by changing its '
                     f'"name", not its "id". See SAVE_COMPAT.md.')
    if int(config.get('version', 0)) != TOPICS_VERSION:
        fail(f'config "version" must stay {TOPICS_VERSION}: changing it wipes every saved GRADES record')
    for t in topics:
        if t['block'] not in block_index:
            fail(f'topic {t["id"]}: unknown block {t["block"]}')
        if len(t['name']) > MAX_NAME_CHARS:
            fail(f'topic {t["id"]}: name longer than {MAX_NAME_CHARS} characters')
    for b in blocks:
        if len(b['name']) > MAX_NAME_CHARS:
            fail(f'block {b["id"]}: name longer than {MAX_NAME_CHARS} characters')
    areas = config.get('areas', {})
    for k, (area_id, area) in enumerate(areas.items()):
        area['index'] = NUM_SECTIONS + 1 + k
    topic_area = {}
    for t in topics:
        area_id = blocks[block_index[t['block']]].get('area')
        if area_id is not None and area_id not in areas:
            fail(f'block {t["block"]}: unknown area {area_id}')
        topic_area[t['id']] = area_id

    questions = []
    seen = set()
    with open(csv_path, newline='', encoding='utf-8') as f:
        reader = csv.DictReader(f)
        missing = [c for c in REQUIRED if c not in (reader.fieldnames or [])]
        if missing:
            fail(f'{csv_path.name}: missing columns {missing}')
        for row in reader:
            qid = row['Question_ID'].strip()
            if not qid:
                continue
            if qid in seen:
                fail(f'{qid}: duplicate Question_ID')
            seen.add(qid)
            section = int(row['Section'])
            if not 1 <= section <= NUM_SECTIONS:
                fail(f'{qid}: Section must be 1-{NUM_SECTIONS}')
            tier = row['Tier'].strip().lower()
            if tier not in TIERS:
                fail(f'{qid}: Tier must be one of {TIERS}')
            level = row['Level'].strip().upper()
            if level not in LEVELS:
                fail(f'{qid}: Level must be L1-L6')
            lesson = row['Lesson_ID'].strip()
            if lesson not in topic_index:
                fail(f'{qid}: Lesson_ID {lesson} is not in config_201u.json topics')
            correct = row['Correct'].strip().upper()
            if correct not in 'ABCD' or len(correct) != 1:
                fail(f'{qid}: Correct must be A, B, C or D')
            choices = [row[c].strip() for c in 'ABCD']
            if any(not c for c in choices):
                fail(f'{qid}: all four options are required')
            if len(set(choices)) != 4:
                fail(f'{qid}: two options are the same')
            scenario = row['Gym_Scenario'].strip()
            if scenario and tier != 'gym':
                fail(f'{qid}: Gym_Scenario is only for Tier gym')
            prompt = row['Question'].strip()
            explanation = row['Explanation'].strip()
            exam_answer = row['Exam_Answer'].strip()
            # The model answer is shown in battle where it adds something: not on
            # wild questions (the explanation already is the definition) and not
            # on calculations (the explanation already is the worked answer).
            if exam_answer and tier != 'wild' and row['Verb'].strip().lower() != 'calculate':
                explanation = f'{explanation} Exam answer: {exam_answer}'
            check_text(qid, 'Question', prompt, MAX_QUESTION_CHARS)
            for label, choice in zip('ABCD', choices):
                check_text(qid, label, choice, MAX_ANSWER_CHARS)
            check_text(qid, 'Explanation', explanation, 1000)
            # Wild and trainer questions of an area block live in the area's own
            # pool. Gym-tier questions always belong to the section's gym.
            area_id = topic_area[lesson]
            pool = areas[area_id]['index'] if area_id and tier != 'gym' else section
            questions.append({
                'id': qid, 'section': section, 'pool': pool, 'tier': tier, 'level': LEVELS[level],
                'topic': topic_index[lesson], 'scenario': scenario, 'prompt': prompt,
                'choices': choices, 'correct': 'ABCD'.index(correct), 'explanation': explanation,
            })
    return config, blocks, topics, block_index, questions


def species_banks(config, questions, extra=None):
    """Spread each section's wild questions over its wild species, in order,
    so early species carry early lessons. Banks overlap when questions are few."""
    banks = OrderedDict()
    owners = [(int(key), info) for key, info in sorted(config.get('sections', {}).items())]
    owners += [(info['index'], info) for info in config.get('areas', {}).values()]
    for pool, info in owners:
        wild = [q for q in questions if q['pool'] == pool and q['tier'] == 'wild']
        species = info.get('wild_species', [])
        size = min(info.get('bank_size', 4), len(wild))
        if not wild or not species:
            continue
        for k, name in enumerate(species):
            if name in banks:
                fail(f'{name} is a wild species of two sections or areas')
            start = k * len(wild) // len(species)
            banks[name] = [wild[(start + j) % len(wild)] for j in range(size)]

    # Every other wild species: the pool of the place where the player first
    # meets it (tools/quiz/assign_wild_sections.py). Same spread, kept apart
    # from the hand-picked species above so their banks do not move.
    if extra:
        pool_number = {str(n): n for n in range(1, NUM_SECTIONS + 1)}
        pool_number.update({area_id: area['index'] for area_id, area in config.get('areas', {}).items()})
        for key, entries in extra.get('pools', {}).items():
            if key not in pool_number:
                fail(f'wild_extra_201u.json: unknown pool {key}')
            wild = [q for q in questions if q['pool'] == pool_number[key] and q['tier'] == 'wild']
            if not wild:
                fail(f'wild_extra_201u.json: pool {key} has no wild questions; re-run assign_wild_sections.py')
            size = min(extra.get('bank_size', 3), len(wild))
            for k, entry in enumerate(entries):
                name = entry['species']
                if name in banks:
                    fail(f'{name} has a hand-picked bank; re-run assign_wild_sections.py')
                start = k * len(wild) // len(entries)
                banks[name] = [wild[(start + j) % len(wild)] for j in range(size)]
    return banks


def generate(config, blocks, topics, block_index, questions, out_dir):
    font = Font(Path(__file__).resolve().parents[2])
    extra_path = Path(__file__).resolve().parents[2] / 'data' / 'questions' / 'wild_extra_201u.json'
    extra = json.loads(extra_path.read_text(encoding='utf-8')) if extra_path.exists() else None
    banks = species_banks(config, questions, extra)
    version = int(config['version'])
    if not 1 <= version <= 255:
        fail('config version must be 1-255')

    h = [
        '// Auto-generated by tools/quiz/build_201u.py - DO NOT EDIT',
        '#ifndef GUARD_QUIZ_QUESTIONS_201U_GEN_H',
        '#define GUARD_QUIZ_QUESTIONS_201U_GEN_H',
        '',
        '#include "quiz/questions_gen.h"',
        '',
        '// Topics (lessons) and categories (topic blocks) for the saved record and',
        '// the GRADES screen. Topic ids are positions in config_201u.json: add new',
        '// topics at the end, and raise "version" there if an existing one moves.',
        f'#define QUIZ_TOPIC_COUNT {len(topics)}',
        f'#define QUIZ_CATEGORY_COUNT {len(blocks)}',
        f'#define QUIZ_TOPICS_VERSION {version}',
        'extern const u8 *const gQuizTopicNames[QUIZ_TOPIC_COUNT];',
        'extern const u8 gQuizTopicCategories[QUIZ_TOPIC_COUNT];',
        'extern const u8 *const gQuizCategoryNames[QUIZ_CATEGORY_COUNT];',
        '// Gym section (1-8) each category belongs to',
        'extern const u8 gQuizCategorySections[QUIZ_CATEGORY_COUNT];',
        '',
        f'#define QUIZ_201U_NUM_SECTIONS {NUM_SECTIONS}',
        '// Pools 1-8 are the gym sections. Higher numbers are areas: a few maps',
        '// inside a section whose trainers and wild species carry one topic block.',
        f'#define QUIZ_201U_NUM_POOLS {NUM_SECTIONS + len(config.get("areas", {}))}',
        '',
        'enum Quiz201UTier',
        '{',
        '    QUIZ_201U_TIER_WILD,',
        '    QUIZ_201U_TIER_TRAINER,',
        '    QUIZ_201U_TIER_GYM,      // loose gym-tier questions (not scenario parts)',
        '    QUIZ_201U_TIER_COUNT',
        '};',
        '',
        'struct Quiz201UPool',
        '{',
        '    const struct QuizQuestion *const *questions;',
        '    u16 count;',
        '};',
        '',
        '// A gym leader scenario: exam-style parts asked in order',
        'struct Quiz201UScenario',
        '{',
        '    const struct QuizQuestion *const *parts;',
        '    u8 count;',
        '};',
        '',
        'struct Quiz201UScenarioSet',
        '{',
        '    const struct Quiz201UScenario *scenarios;',
        '    u8 count;',
        '};',
        '',
        '// Indexed by pool: section 1-8, then areas (0 is empty)',
        'extern const struct Quiz201UPool gQuiz201UPools[QUIZ_201U_NUM_POOLS + 1][QUIZ_201U_TIER_COUNT];',
        'extern const struct Quiz201UScenarioSet gQuiz201UScenarios[QUIZ_201U_NUM_SECTIONS + 1];',
        '// Midterm boss scenarios (Gym_Scenario names that start with "Midterm"),',
        '// asked by a story boss inside the section instead of the gym leader',
        'extern const struct Quiz201UScenarioSet gQuiz201UMidterms[QUIZ_201U_NUM_SECTIONS + 1];',
        '',
        '// 201-U bank for a wild species, or NULL when its section has no 201-U content yet',
        'const struct QuizBank *Quiz201U_GetBank(u16 species);',
        '',
        '// Area pool (above QUIZ_201U_NUM_SECTIONS) for a map, or 0 when the map',
        '// just uses its section. mapId is (mapGroup << 8) | mapNum.',
        'u8 Quiz201U_GetAreaForMap(u16 mapId);',
        '',
        '#endif // GUARD_QUIZ_QUESTIONS_201U_GEN_H',
        '',
    ]

    c = [
        '// Auto-generated by tools/quiz/build_201u.py - DO NOT EDIT',
        '',
        '#include "global.h"',
        '#include "quiz/questions_201u_gen.h"',
        '#include "constants/species.h"',
        '#include "constants/maps.h"',
        '',
        '// Category and topic names',
    ]
    for i, b in enumerate(blocks):
        c.append(f'static const u8 sCategoryName_{i}[] = _("{escape_string(b["name"], apply_word_wrap=False)}");')
    for i, t in enumerate(topics):
        c.append(f'static const u8 sTopicName_{i}[] = _("{escape_string(t["name"], apply_word_wrap=False)}");')
    c += ['', 'const u8 *const gQuizCategoryNames[QUIZ_CATEGORY_COUNT] = {']
    c += [f'    sCategoryName_{i},' for i in range(len(blocks))]
    c += ['};', '', 'const u8 gQuizCategorySections[QUIZ_CATEGORY_COUNT] = {']
    c += [f'    {int(b["section"])},  // {b["name"]}' for b in blocks]
    c += ['};', '', 'const u8 *const gQuizTopicNames[QUIZ_TOPIC_COUNT] = {']
    c += [f'    sTopicName_{i},' for i in range(len(topics))]
    c += ['};', '', 'const u8 gQuizTopicCategories[QUIZ_TOPIC_COUNT] = {']
    c += [f'    {block_index[t["block"]]},  // {t["id"]} {t["name"]}' for t in topics]
    c += ['};', '', '// Questions']

    for q in questions:
        sid = sanitize_id(q['id'])
        prompt_lines = len(font.wrap(escape_string(q['prompt'], apply_word_wrap=False)))
        if prompt_lines > LINES_PER_PAGE:
            print(f'note: {q["id"]} question is {prompt_lines} lines; the player has to press R to read past line {LINES_PER_PAGE}')
        c.append(f'static const u8 sU_{sid}_Prompt[] = _("{game_text(font, q["prompt"])}");')
        for i, choice in enumerate(q['choices']):
            c.append(f'static const u8 sU_{sid}_Choice{i}[] = _("{game_text(font, choice)}");')
        c.append(f'static const u8 sU_{sid}_Explain[] = _("{game_text(font, q["explanation"])}");')
        c += [
            f'static const struct QuizQuestion sU_{sid} = {{',
            f'    .prompt = sU_{sid}_Prompt,',
            f'    .choices = {{ sU_{sid}_Choice0, sU_{sid}_Choice1, sU_{sid}_Choice2, sU_{sid}_Choice3 }},',
            f'    .correctIndex = {q["correct"]},',
            f'    .difficulty = {q["level"]},',
            f'    .topicId = {q["topic"]},',
            f'    .explanation = sU_{sid}_Explain,',
            '};',
            '',
        ]

    # Section pools by tier
    pool_names = {}
    num_pools = NUM_SECTIONS + len(config.get('areas', {}))
    for section in range(1, num_pools + 1):
        for tier in TIERS:
            members = [q for q in questions
                       if q['pool'] == section and q['tier'] == tier and not q['scenario']]
            if not members:
                continue
            name = f'sPool_S{section}_{tier}'
            pool_names[(section, tier)] = (name, len(members))
            c.append(f'static const struct QuizQuestion *const {name}[] = {{')
            c += [f'    &sU_{sanitize_id(q["id"])},' for q in members]
            c += ['};', '']
    c.append('const struct Quiz201UPool gQuiz201UPools[QUIZ_201U_NUM_POOLS + 1][QUIZ_201U_TIER_COUNT] = {')
    for section in range(1, num_pools + 1):
        entries = []
        for tier in TIERS:
            if (section, tier) in pool_names:
                name, count = pool_names[(section, tier)]
                entries.append(f'{{ {name}, {count} }}')
            else:
                entries.append('{ NULL, 0 }')
        c.append(f'    [{section}] = {{ {", ".join(entries)} }},')
    c += ['};', '']

    # Gym leader scenarios, in the order they first appear in the CSV. A scenario
    # whose name starts with "Midterm" belongs to the section's midterm boss.
    scenario_sets = defaultdict(OrderedDict)
    midterm_sets = defaultdict(OrderedDict)
    for q in questions:
        if q['scenario']:
            target = midterm_sets if q['scenario'].lower().startswith('midterm') else scenario_sets
            target[q['section']].setdefault(q['scenario'], []).append(q)
    for label, sets in (('Scenario', scenario_sets), ('Midterm', midterm_sets)):
        for section, scenarios in sorted(sets.items()):
            for k, (sc_id, parts) in enumerate(scenarios.items()):
                c.append(f'static const struct QuizQuestion *const s{label}_S{section}_{k}[] = {{  // {sc_id}')
                c += [f'    &sU_{sanitize_id(q["id"])},' for q in parts]
                c += ['};', '']
            c.append(f'static const struct Quiz201UScenario s{label}s_S{section}[] = {{')
            c += [f'    {{ s{label}_S{section}_{k}, {len(parts)} }},' for k, parts in enumerate(scenarios.values())]
            c += ['};', '']
        c.append(f'const struct Quiz201UScenarioSet gQuiz201U{label}s[QUIZ_201U_NUM_SECTIONS + 1] = {{')
        for section, scenarios in sorted(sets.items()):
            c.append(f'    [{section}] = {{ s{label}s_S{section}, {len(scenarios)} }},')
        if not sets:
            c.append('    [0] = { NULL, 0 },')
        c += ['};', '']

    # Wild species banks
    for species, members in banks.items():
        c.append(f'static const struct QuizQuestion *const sBankQuestions_{species}[] = {{')
        c += [f'    &sU_{sanitize_id(q["id"])},' for q in members]
        c += ['};', f'static const struct QuizBank sBank_{species} = {{ sBankQuestions_{species}, {len(members)} }};', '']
    c += ['const struct QuizBank *Quiz201U_GetBank(u16 species)', '{', '    switch (species)', '    {']
    for species in banks:
        c += [f'    case {species}:', f'        return &sBank_{species};']
    c += ['    default:', '        return NULL;', '    }', '}', '']

    # Area maps
    c += ['u8 Quiz201U_GetAreaForMap(u16 mapId)', '{', '    switch (mapId)', '    {']
    for area_id, area in config.get('areas', {}).items():
        if area['index'] > 255 or not area.get('maps'):
            fail(f'area {area_id}: needs a "maps" list')
        for map_name in area['maps']:
            c.append(f'    case (MAP_GROUP({map_name}) << 8) | MAP_NUM({map_name}):')
        c.append(f'        return {area["index"]};  // {area_id}')
    c += ['    default:', '        return 0;', '    }', '}', '']

    (out_dir / 'include' / 'quiz' / 'questions_201u_gen.h').write_text('\n'.join(h), encoding='utf-8')
    (out_dir / 'src' / 'quiz' / 'questions_201u_gen.c').write_text('\n'.join(c), encoding='utf-8')

    print(f'{len(questions)} questions, {len(topics)} topics in {len(blocks)} blocks, '
          f'{len(banks)} species banks, {sum(len(s) for s in scenario_sets.values())} scenarios, '
          f'{sum(len(s) for s in midterm_sets.values())} midterm scenarios')
    by = defaultdict(int)
    for q in questions:
        by[(q['pool'], 'scenario' if q['scenario'] else q['tier'])] += 1
    for key in sorted(by):
        kind = 'section' if key[0] <= NUM_SECTIONS else 'area pool'
        print(f'  {kind} {key[0]} {key[1]}: {by[key]}')


def main():
    root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--csv', type=Path, default=root / 'data' / 'questions' / 'questions_201u.csv')
    parser.add_argument('--config', type=Path, default=root / 'data' / 'questions' / 'config_201u.json')
    parser.add_argument('--out-dir', type=Path, default=root)
    args = parser.parse_args()
    generate(*load(args.csv, args.config), args.out_dir)


if __name__ == '__main__':
    main()
