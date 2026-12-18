#!/usr/bin/env python3
"""
Generates C source files from quiz question CSV for Poke Palace FireRed.

Reads a validated CSV file and optional species mapping JSON to produce:
- include/quiz/questions_gen.h: Header with extern declarations
- src/quiz/questions_gen.c: Source with string data and bank arrays

Usage:
    python build_questions.py questions.csv --mapping species_map.json --out-dir ../
"""

import argparse
import csv
import json
import re
import sys
from collections import defaultdict
from pathlib import Path
from typing import NamedTuple


class Question(NamedTuple):
    """Parsed question data."""
    id: str
    prompt: str
    choices: list[str]  # Always 4 choices, indexed 0-3
    correct_index: int  # 0-3
    difficulty: int     # 1-5
    explanation: str
    category: str
    sub_topic: str


def parse_args():
    """Parse command line arguments."""
    parser = argparse.ArgumentParser(
        description='Generate C source files from quiz question CSV',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__
    )
    parser.add_argument(
        'csv_file',
        type=Path,
        help='Path to the validated CSV file'
    )
    parser.add_argument(
        '--mapping',
        type=Path,
        help='Path to species_map.json (maps species to question IDs)'
    )
    parser.add_argument(
        '--topics',
        type=Path,
        help='Path to map_topics.json (generates topic pools)'
    )
    parser.add_argument(
        '--out-dir',
        type=Path,
        default=Path('.'),
        help='Output directory (contains include/ and src/ subdirs)'
    )
    return parser.parse_args()


def sanitize_id(question_id: str) -> str:
    """Convert question ID to valid C identifier."""
    # Replace . and - with _
    sanitized = re.sub(r'[.\-\s]', '_', question_id)
    # Remove any other non-alphanumeric characters
    sanitized = re.sub(r'[^a-zA-Z0-9_]', '', sanitized)
    # Ensure it starts with a letter
    if sanitized and sanitized[0].isdigit():
        sanitized = 'Q_' + sanitized
    return sanitized


# Characters that exist in the GBA charmap (safe to use)
GBA_SAFE_CHARS = set(
    " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
    "0123456789"
    "!?.-,'():;/&+=%<>"
    "ÀÁÂÇÈÉÊËÌÎÏÒÓÔŒÙÚÛÑßàáçèéêëìîïòóôœùúûñ"
)

# Line width for GBA text boxes (characters per line)
# B_WIN_QUIZ is 28 tiles (224 pixels) with x offset of 2 pixels
# FONT_SMALL averages ~5.5 pixels per character
# Tested: 45 characters fits well with the window width
GBA_LINE_WIDTH = 45


def word_wrap(text: str, max_width: int = GBA_LINE_WIDTH) -> str:
    """
    Wrap text at word boundaries to fit within max_width characters per line.
    
    Returns text with \n inserted at appropriate positions.
    """
    if not text:
        return text
    
    words = text.split()
    if not words:
        return text
    
    lines = []
    current_line = []
    current_length = 0
    
    for word in words:
        word_len = len(word)
        
        # Check if adding this word would exceed the line width
        # +1 for the space before the word (unless it's the first word on the line)
        space_needed = 1 if current_line else 0
        
        if current_length + space_needed + word_len <= max_width:
            # Word fits on current line
            current_line.append(word)
            current_length += space_needed + word_len
        else:
            # Word doesn't fit - start a new line
            if current_line:
                lines.append(' '.join(current_line))
            
            # Handle words longer than max_width (rare, but possible)
            if word_len > max_width:
                # Break the word across lines
                while word_len > max_width:
                    lines.append(word[:max_width])
                    word = word[max_width:]
                    word_len = len(word)
                current_line = [word] if word else []
                current_length = word_len
            else:
                current_line = [word]
                current_length = word_len
    
    # Add the last line
    if current_line:
        lines.append(' '.join(current_line))
    
    return '\n'.join(lines)


def escape_string(s: str, apply_word_wrap: bool = True) -> str:
    """
    Escape a string for C string literal and GBA charmap compatibility.
    
    Args:
        s: The string to escape
        apply_word_wrap: If True, applies word wrapping for GBA line width
    """
    # Replace smart/curly quotes with straight quotes
    s = s.replace('"', "'")  # Left double quote
    s = s.replace('"', "'")  # Right double quote
    s = s.replace(''', "'")  # Left single quote
    s = s.replace(''', "'")  # Right single quote
    s = s.replace('–', '-')  # En dash
    s = s.replace('—', '-')  # Em dash
    s = s.replace('…', '...')  # Ellipsis
    s = s.replace('"', "'")  # Straight double quote -> single
    s = s.replace('#', '')   # Remove hash (not in charmap)
    s = s.replace('$', '')   # Remove dollar
    s = s.replace('@', '')   # Remove at sign
    s = s.replace('*', '')   # Remove asterisk
    s = s.replace('[', '(')  # Replace brackets
    s = s.replace(']', ')')
    s = s.replace('{', '(')
    s = s.replace('}', ')')
    s = s.replace('_', '-')  # Underscore to dash
    s = s.replace('~', '-')  # Tilde to dash
    s = s.replace('`', "'")  # Backtick to quote
    
    # Filter to only GBA-safe characters
    s = ''.join(c for c in s if c in GBA_SAFE_CHARS)
    
    # Apply word wrapping for GBA line width
    if apply_word_wrap:
        s = word_wrap(s)
    
    # Basic escapes for C string (after filtering and wrapping)
    s = s.replace('\\', '\\\\')
    s = s.replace('\n', '\\n')
    s = s.replace('\r', '')
    s = s.replace('\t', ' ')
    return s


def parse_csv(csv_path: Path) -> dict[str, Question]:
    """
    Parse CSV file into Question objects.
    
    Returns dict mapping question_id -> Question
    """
    questions: dict[str, dict] = defaultdict(lambda: {
        'prompt': '',
        'choices': ['', '', '', ''],
        'correct_index': 0,
        'difficulty': 1,
        'explanation': '',
        'category': '',
        'sub_topic': ''
    })
    
    option_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
    
    with open(csv_path, 'r', encoding='utf-8') as f:
        reader = csv.DictReader(f)
        
        for row in reader:
            qid = row.get('Question_ID', '').strip()
            if not qid:
                continue
            
            q = questions[qid]
            
            # Set question-level fields (same across all 4 rows)
            if not q['prompt']:
                q['prompt'] = row.get('Question_String', '').strip()
                q['category'] = row.get('Broad_Category', '').strip()
                q['sub_topic'] = row.get('Sub_Topic', '').strip()
                q['explanation'] = row.get('Explanation', '').strip()
                
                try:
                    q['difficulty'] = int(row.get('Difficulty_Level', '1').strip())
                except ValueError:
                    q['difficulty'] = 1
                
                correct = row.get('Correct_Answer', 'A').strip().upper()
                q['correct_index'] = option_map.get(correct, 0)
            
            # Set option text
            option_label = row.get('Option_Label', '').strip().upper()
            option_text = row.get('Option_Text', '').strip()
            if option_label in option_map:
                q['choices'][option_map[option_label]] = option_text
    
    # Convert to Question namedtuples, skipping incomplete/error questions
    result = {}
    skipped = 0
    for qid, data in questions.items():
        # Skip questions missing any of the 4 options
        if any(not choice for choice in data['choices']):
            skipped += 1
            continue
        
        # Skip questions with ERROR values (spreadsheet formula errors)
        if any('ERROR' in choice.upper() for choice in data['choices']):
            skipped += 1
            continue
        if 'ERROR' in data['prompt'].upper():
            skipped += 1
            continue
        
        result[qid] = Question(
            id=qid,
            prompt=data['prompt'],
            choices=data['choices'],
            correct_index=data['correct_index'],
            difficulty=data['difficulty'],
            explanation=data['explanation'],
            category=data['category'],
            sub_topic=data['sub_topic']
        )
    
    if skipped:
        print(f"Skipped {skipped} incomplete/error questions")
    
    return result


def load_species_mapping(mapping_path: Path | None) -> dict:
    """Load species mapping JSON if provided."""
    if mapping_path is None or not mapping_path.exists():
        return {}
    
    with open(mapping_path, 'r', encoding='utf-8') as f:
        data = json.load(f)
    
    # Filter out comments
    return {k: v for k, v in data.items() if not k.startswith('_')}


def load_topic_config(topics_path: Path | None) -> dict:
    """Load map_topics.json configuration."""
    if topics_path is None or not topics_path.exists():
        return {}
    
    with open(topics_path, 'r', encoding='utf-8') as f:
        data = json.load(f)
    
    # Filter out comments
    return {k: v for k, v in data.items() if not k.startswith('_')}


# Category mapping from CSV Broad_Category to map_topics.json category names
# The CSV uses verbose exam topic names, map_topics.json uses simplified names
CATEGORY_MAPPING = {
    # CSV Broad_Category -> map_topics.json category
    "Plan and Product Provisions": "Plan Provisions",
    "Plan Provisions": "Plan Provisions",
    "Data Quality": "ASOPs",
    "Actuarial Communications": "ASOPs",
    "Credibility Procedures": "ASOPs",
    "Risk Classification": "ASOPs",
    "Credibility": "ASOPs",  # CH26 Credibility topics
    "Pooling": "Underwriting",  # CH26 Pooling topics
    "Experience Rating": "Underwriting",
    "Funding Methods": "Underwriting",
    "Manual Rates": "Manual Rates",
    "ASOPs": "ASOPs",
    "Underwriting": "Underwriting",
    "Employee Benefits": "Employee Benefits",
}

# Sub-topic mapping for normalization (CSV Sub_Topic -> map_topics.json topic)
TOPIC_MAPPING = {
    # Normalize sub-topics to match map_topics.json
    "Product Development Cycle": "Product Design",
    "Idea Generation": "Product Design",
    "Market Assessment": "Product Design",
    "Building the Product": "Product Design",
    "Pricing Strategy": "Product Design",
    "Selling Phase": "Product Design",
    "Assess Phase": "Product Design",
    "Risks in Design": "Product Design",
    "Team Roles": "Product Design",
    "Drivers of Innovation": "Product Design",
    "Specific Line Considerations": "Product Design",
    "Basic Formula": "Credibility",
    "Application": "Credibility",
    "Factors": "Credibility",
    "Weighting": "Credibility",
    "Full Credibility": "Credibility",
    "Exposure": "Credibility",
    "Manual Rate": "Credibility",
    "K Factor": "Credibility",
    "Small Groups": "Credibility",
    "Purpose": "Experience Rating",
    "Mechanisms": "Stop Loss",
    "Charges": "Experience Rating",
    "Pooling Point": "Stop Loss",
    "Interaction with Credibility": "Experience Rating",
    "Cost": "Stop Loss",
    "Methodology": "Experience Rating",
    "Retrospective": "Funding Methods",
    "Margins": "Funding Methods",
    "Definitions": "Data Quality",
    "Scope": "Data Quality",
    "Reliance": "Data Quality",
    "Actuarial Report": "Actuarial Communications",
    "Clarity": "Actuarial Communications",
    "Deviation": "Actuarial Communications",
    "Practicality": "Risk Classification",
}


def normalize_category(category: str) -> str:
    """Normalize CSV category to map_topics.json category name."""
    return CATEGORY_MAPPING.get(category, category)


def normalize_topic(topic: str) -> str:
    """Normalize CSV sub_topic to map_topics.json topic name."""
    return TOPIC_MAPPING.get(topic, topic)


def group_by_topic(questions: dict[str, Question]) -> dict[tuple[str, str], list[str]]:
    """Group question IDs by (normalized_category, normalized_topic) tuple."""
    groups = defaultdict(list)
    for qid, q in questions.items():
        # Normalize category and topic to match map_topics.json naming
        norm_cat = normalize_category(q.category)
        norm_topic = normalize_topic(q.sub_topic)
        key = (norm_cat, norm_topic)
        groups[key].append(qid)
    return dict(groups)


def topic_index(topic_groups: dict) -> dict[tuple[str, str], int]:
    """Stable id for every (category, topic): its position in sorted order.

    The id is stored on each question (struct QuizQuestion.topicId) and keys
    the player's saved right/total counts (src/quiz/quiz_stats.c).
    """
    return {key: i for i, key in enumerate(sorted(topic_groups.keys()))}


def topics_version(topic_groups: dict) -> int:
    """1-255 fingerprint of the topic list. Saved stats are cleared when it changes."""
    import zlib
    joined = '|'.join(f'{c}/{t}' for c, t in sorted(topic_groups.keys()))
    return zlib.crc32(joined.encode('utf-8')) % 255 + 1


def sanitize_topic_name(category: str, topic: str) -> str:
    """Convert category+topic to valid C identifier."""
    combined = f"{category}_{topic}"
    sanitized = re.sub(r'[^a-zA-Z0-9]', '_', combined)
    sanitized = re.sub(r'_+', '_', sanitized)  # Collapse multiple underscores
    sanitized = sanitized.strip('_')  # Remove leading/trailing underscores
    return sanitized.upper()


def generate_header(questions: dict[str, Question], species_map: dict, topic_groups: dict, topic_config: dict, out_dir: Path):
    """Generate questions_gen.h header file."""
    header_path = out_dir / 'include' / 'quiz' / 'questions_gen.h'
    header_path.parent.mkdir(parents=True, exist_ok=True)
    
    lines = [
        '#ifndef GUARD_QUESTIONS_GEN_H',
        '#define GUARD_QUESTIONS_GEN_H',
        '',
        '// Auto-generated by build_questions.py - DO NOT EDIT',
        '',
        '#include "global.h"',
        '',
        '// Question count',
        f'#define QUIZ_TOTAL_QUESTIONS {len(questions)}',
        '',
        '// Question struct',
        'struct QuizQuestion',
        '{',
        '    const u8 *prompt;',
        '    const u8 *choices[4];',
        '    u8 correctIndex;',
        '    u8 difficulty;',
        '    u8 topicId;       // index into gQuizTopicNames / saved topic stats',
        '    const u8 *explanation;',
        '};',
        '',
        '// Topics (category + sub-topic). The player\'s right/total counts are saved per topic.',
        f'#define QUIZ_TOPIC_COUNT {len(topic_groups)}',
        f'#define QUIZ_CATEGORY_COUNT {len(set(c for c, _ in topic_groups.keys()))}',
        f'#define QUIZ_TOPICS_VERSION {topics_version(topic_groups)}',
        'extern const u8 *const gQuizTopicNames[QUIZ_TOPIC_COUNT];',
        'extern const u8 gQuizTopicCategories[QUIZ_TOPIC_COUNT];',
        'extern const u8 *const gQuizCategoryNames[QUIZ_CATEGORY_COUNT];',
        '',
        '// Question bank struct (array of pointers to questions)',
        'struct QuizBank',
        '{',
        '    const struct QuizQuestion * const *questions;',
        '    u8 count;',
        '};',
        '',
    ]
    
    # Add topic pool structures if topic config provided
    if topic_config:
        lines.extend([
            '// Topic pool struct',
            'struct QuizTopicPool',
            '{',
            '    const struct QuizQuestion * const *questions;',
            '    u16 count;',
            '};',
            '',
            '// Map config struct',
            'struct QuizMapConfig',
            '{',
            '    u16 mapId;',
            '    const struct QuizTopicPool * const *topicPools;',
            '    u8 topicCount;',
            '};',
            '',
            '// Gym config struct',
            'struct QuizGymConfig',
            '{',
            '    u8 gymId;',
            '    u16 mapId;',
            '    const struct QuizTopicPool * const *masteryPools;',
            '    u8 poolCount;',
            '};',
            '',
        ])
        
        # Extern declarations for topic pools
        lines.append('// Topic pool declarations')
        for (category, topic) in sorted(topic_groups.keys()):
            name = sanitize_topic_name(category, topic)
            lines.append(f'extern const struct QuizTopicPool gQuizTopicPool_{name};')
        lines.append('')
        
        # Topic pool lookup functions
        lines.extend([
            '// Topic pool lookup functions',
            'const struct QuizTopicPool *Quiz_GetTopicPool(const char *category, const char *topic);',
            'const struct QuizMapConfig *Quiz_GetMapConfig(u16 mapId);',
            'const struct QuizGymConfig *Quiz_GetGymConfig(u8 gymId);',
            '',
            '// Map question helper functions',
            'const struct QuizQuestion *Quiz_GetRandomQuestionForMap(u16 mapId);',
            'u16 Quiz_GetQuestionCountForMap(u16 mapId);',
            '',
        ])
    
    # Extern declarations for species banks
    if species_map:
        lines.append('// Species question banks')
        for species in sorted(species_map.keys()):
            lines.append(f'extern const struct QuizBank gQuizBank_{species};')
        lines.append('')
    
    # Lookup function
    lines.extend([
        '// Lookup function',
        'const struct QuizBank *Quiz_GetBank(u16 species);',
        '',
        '#endif // GUARD_QUESTIONS_GEN_H',
        ''
    ])
    
    with open(header_path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines))
    
    print(f"Generated: {header_path}")


def generate_source(questions: dict[str, Question], species_map: dict, topic_groups: dict, topic_config: dict, out_dir: Path):
    """Generate questions_gen.c source file."""
    source_path = out_dir / 'src' / 'quiz' / 'questions_gen.c'
    source_path.parent.mkdir(parents=True, exist_ok=True)
    
    lines = [
        '// Auto-generated by build_questions.py - DO NOT EDIT',
        '',
        '#include "global.h"',
        '#include "quiz/questions_gen.h"',
        '#include "constants/species.h"',
    ]
    
    # Add map constants include if topic pools enabled
    if topic_config:
        lines.append('#include "constants/map_groups.h"')
        lines.append('#include "random.h"')
    
    lines.append('')
    
    # Generate string constants for all questions
    lines.append('// Question strings')
    for qid in sorted(questions.keys()):
        q = questions[qid]
        safe_id = sanitize_id(qid)
        
        # Prompt
        lines.append(f'static const u8 sQ_{safe_id}_Prompt[] = _("{escape_string(q.prompt)}");')
        
        # Choices
        for i, choice in enumerate(q.choices):
            lines.append(f'static const u8 sQ_{safe_id}_Choice{i}[] = _("{escape_string(choice)}");')
        
        # Explanation
        if q.explanation:
            lines.append(f'static const u8 sQ_{safe_id}_Explain[] = _("{escape_string(q.explanation)}");')
        
        lines.append('')
    
    # Generate question structs
    topic_ids = topic_index(topic_groups)
    lines.append('// Question structs')
    for qid in sorted(questions.keys()):
        q = questions[qid]
        safe_id = sanitize_id(qid)
        topic_id = topic_ids[(normalize_category(q.category), normalize_topic(q.sub_topic))]
        
        explain_ref = f'sQ_{safe_id}_Explain' if q.explanation else 'NULL'
        
        lines.extend([
            f'static const struct QuizQuestion sQuestion_{safe_id} = {{',
            f'    .prompt = sQ_{safe_id}_Prompt,',
            f'    .choices = {{',
            f'        sQ_{safe_id}_Choice0,',
            f'        sQ_{safe_id}_Choice1,',
            f'        sQ_{safe_id}_Choice2,',
            f'        sQ_{safe_id}_Choice3,',
            f'    }},',
            f'    .correctIndex = {q.correct_index},',
            f'    .difficulty = {q.difficulty},',
            f'    .topicId = {topic_id},',
            f'    .explanation = {explain_ref},',
            '};',
            ''
        ])
    
    # Topic and category names (for the saved stats and the study log screen)
    categories = sorted(set(c for c, _ in topic_groups.keys()))
    lines.append('// Topics')
    for i, name in enumerate(categories):
        lines.append(f'static const u8 sCategoryName_{i}[] = _("{escape_string(name, apply_word_wrap=False)}");')
    for (category, topic), i in sorted(topic_ids.items(), key=lambda kv: kv[1]):
        lines.append(f'static const u8 sTopicName_{i}[] = _("{escape_string(topic, apply_word_wrap=False)}");')
    lines.append('')
    lines.append('const u8 *const gQuizCategoryNames[QUIZ_CATEGORY_COUNT] = {')
    for i in range(len(categories)):
        lines.append(f'    sCategoryName_{i},')
    lines.extend(['};', ''])
    lines.append('const u8 *const gQuizTopicNames[QUIZ_TOPIC_COUNT] = {')
    for i in range(len(topic_ids)):
        lines.append(f'    sTopicName_{i},')
    lines.extend(['};', ''])
    lines.append('const u8 gQuizTopicCategories[QUIZ_TOPIC_COUNT] = {')
    for (category, topic), i in sorted(topic_ids.items(), key=lambda kv: kv[1]):
        lines.append(f'    {categories.index(category)},  // {category} / {topic}')
    lines.extend(['};', ''])

    # Generate species banks
    if species_map:
        lines.append('// Species question banks')
        for species in sorted(species_map.keys()):
            species_data = species_map[species]
            question_ids = species_data.get('questions', [])
            
            if question_ids:
                # Generate array of question pointers
                lines.append(f'static const struct QuizQuestion * const sQuestions_{species}[] = {{')
                for qid in question_ids:
                    if qid in questions:
                        safe_id = sanitize_id(qid)
                        lines.append(f'    &sQuestion_{safe_id},')
                lines.append('};')
                lines.append('')
                
                # Generate bank
                valid_count = sum(1 for qid in question_ids if qid in questions)
                lines.extend([
                    f'const struct QuizBank gQuizBank_{species} = {{',
                    f'    .questions = sQuestions_{species},',
                    f'    .count = {valid_count},',
                    '};',
                    ''
                ])
            else:
                # Empty bank
                lines.extend([
                    f'const struct QuizBank gQuizBank_{species} = {{',
                    f'    .questions = NULL,',
                    f'    .count = 0,',
                    '};',
                    ''
                ])
    
    # Generate topic pools (inside questions_gen.c to access static question structs)
    if topic_config and topic_groups:
        lines.append('// ===========================================')
        lines.append('// Topic Pools')
        lines.append('// ===========================================')
        lines.append('')
        
        # Generate topic pools
        lines.append('// Topic pool question arrays and structs')
        for (category, topic), qids in sorted(topic_groups.items()):
            name = sanitize_topic_name(category, topic)
            valid_qids = [qid for qid in qids if qid in questions]
            
            if valid_qids:
                # Question pointer array
                lines.append(f'static const struct QuizQuestion * const sTopicQuestions_{name}[] = {{')
                for qid in valid_qids:
                    safe_id = sanitize_id(qid)
                    lines.append(f'    &sQuestion_{safe_id},')
                lines.append('};')
                lines.append('')
                
                # Pool struct
                lines.extend([
                    f'const struct QuizTopicPool gQuizTopicPool_{name} = {{',
                    f'    .questions = sTopicQuestions_{name},',
                    f'    .count = {len(valid_qids)},',
                    '};',
                    ''
                ])
            else:
                # Empty pool
                lines.extend([
                    f'const struct QuizTopicPool gQuizTopicPool_{name} = {{',
                    f'    .questions = NULL,',
                    f'    .count = 0,',
                    '};',
                    ''
                ])
        
        # Generate map configs
        if 'question_pool_by_map' in topic_config:
            lines.append('// ===========================================')
            lines.append('// Map Topic Pool Configurations')
            lines.append('// ===========================================')
            lines.append('')
            
            for map_name, topics in topic_config['question_pool_by_map'].items():
                safe_map = map_name.replace('MAP_', '')
                
                # Verify all topic pools exist
                valid_topics = []
                for t in topics:
                    pool_name = sanitize_topic_name(t['category'], t['topic'])
                    topic_key = (t['category'], t['topic'])
                    if topic_key in topic_groups:
                        valid_topics.append(t)
                
                if valid_topics:
                    # Pool pointer array
                    lines.append(f'static const struct QuizTopicPool * const sMapPools_{safe_map}[] = {{')
                    for t in valid_topics:
                        pool_name = sanitize_topic_name(t['category'], t['topic'])
                        lines.append(f'    &gQuizTopicPool_{pool_name},')
                    lines.append('};')
                    lines.append('')
                    
                    # Config struct
                    lines.extend([
                        f'static const struct QuizMapConfig sMapConfig_{safe_map} = {{',
                        f'    .mapId = {map_name},',
                        f'    .topicPools = sMapPools_{safe_map},',
                        f'    .topicCount = {len(valid_topics)},',
                        '};',
                        ''
                    ])
            
            # Generate Quiz_GetMapConfig lookup function
            lines.extend([
                '// Map config lookup',
                'const struct QuizMapConfig *Quiz_GetMapConfig(u16 mapId)',
                '{',
                '    switch (mapId)',
                '    {',
            ])
            
            for map_name in topic_config['question_pool_by_map'].keys():
                safe_map = map_name.replace('MAP_', '')
                lines.append(f'    case {map_name}:')
                lines.append(f'        return &sMapConfig_{safe_map};')
            
            lines.extend([
                '    default:',
                '        return NULL;',
                '    }',
                '}',
                ''
            ])
        
        # Generate gym configs
        if 'gyms_by_map' in topic_config:
            lines.append('// ===========================================')
            lines.append('// Gym Mastery Pool Configurations')
            lines.append('// ===========================================')
            lines.append('')
            
            for gym_map, gym_data in topic_config['gyms_by_map'].items():
                gym_id = gym_data['gym']
                mastery_pool = gym_data.get('mastery_pool', [])
                safe_gym = f"GYM_{gym_id}"
                
                if mastery_pool:
                    # Verify all topic pools exist
                    valid_topics = []
                    for t in mastery_pool:
                        topic_key = (t['category'], t['topic'])
                        if topic_key in topic_groups:
                            valid_topics.append(t)
                    
                    if valid_topics:
                        # Pool pointer array
                        lines.append(f'static const struct QuizTopicPool * const sGymPools_{safe_gym}[] = {{')
                        for t in valid_topics:
                            pool_name = sanitize_topic_name(t['category'], t['topic'])
                            lines.append(f'    &gQuizTopicPool_{pool_name},')
                        lines.append('};')
                        lines.append('')
                        
                        # Config struct
                        lines.extend([
                            f'static const struct QuizGymConfig sGymConfig_{safe_gym} = {{',
                            f'    .gymId = {gym_id},',
                            f'    .mapId = {gym_map},',
                            f'    .masteryPools = sGymPools_{safe_gym},',
                            f'    .poolCount = {len(valid_topics)},',
                            '};',
                            ''
                        ])
            
            # Generate Quiz_GetGymConfig lookup function
            lines.extend([
                '// Gym config lookup',
                'const struct QuizGymConfig *Quiz_GetGymConfig(u8 gymId)',
                '{',
                '    switch (gymId)',
                '    {',
            ])
            
            for gym_map, gym_data in topic_config['gyms_by_map'].items():
                gym_id = gym_data['gym']
                safe_gym = f"GYM_{gym_id}"
                lines.append(f'    case {gym_id}:')
                lines.append(f'        return &sGymConfig_{safe_gym};')
            
            lines.extend([
                '    default:',
                '        return NULL;',
                '    }',
                '}',
                ''
            ])
        
        # Generate Quiz_GetTopicPool stub (string-based lookup)
        lines.extend([
            '// Topic pool lookup by name (stub - use direct references)',
            'const struct QuizTopicPool *Quiz_GetTopicPool(const char *category, const char *topic)',
            '{',
            '    (void)category;',
            '    (void)topic;',
            '    // This function exists for API completeness but direct pool references are preferred',
            '    return NULL;',
            '}',
            ''
        ])
        
        # Generate Quiz_GetRandomQuestionForMap helper function
        lines.extend([
            '// ===========================================',
            '// Map Question Helper Functions',
            '// ===========================================',
            '',
            'const struct QuizQuestion *Quiz_GetRandomQuestionForMap(u16 mapId)',
            '{',
            '    const struct QuizMapConfig *config;',
            '    const struct QuizTopicPool *pool;',
            '    u16 totalQuestions = 0;',
            '    u16 selectedIndex;',
            '    u8 i;',
            '',
            '    config = Quiz_GetMapConfig(mapId);',
            '    if (config == NULL || config->topicCount == 0)',
            '        return NULL;',
            '',
            '    // Count total questions across all topic pools',
            '    for (i = 0; i < config->topicCount; i++)',
            '    {',
            '        pool = config->topicPools[i];',
            '        if (pool != NULL)',
            '            totalQuestions += pool->count;',
            '    }',
            '',
            '    if (totalQuestions == 0)',
            '        return NULL;',
            '',
            '    // Select random question index',
            '    selectedIndex = Random() % totalQuestions;',
            '',
            '    // Find the question at that index',
            '    for (i = 0; i < config->topicCount; i++)',
            '    {',
            '        pool = config->topicPools[i];',
            '        if (pool == NULL)',
            '            continue;',
            '',
            '        if (selectedIndex < pool->count)',
            '            return pool->questions[selectedIndex];',
            '',
            '        selectedIndex -= pool->count;',
            '    }',
            '',
            '    return NULL;  // Shouldn\'t reach here',
            '}',
            '',
            'u16 Quiz_GetQuestionCountForMap(u16 mapId)',
            '{',
            '    const struct QuizMapConfig *config;',
            '    const struct QuizTopicPool *pool;',
            '    u16 count = 0;',
            '    u8 i;',
            '',
            '    config = Quiz_GetMapConfig(mapId);',
            '    if (config == NULL)',
            '        return 0;',
            '',
            '    for (i = 0; i < config->topicCount; i++)',
            '    {',
            '        pool = config->topicPools[i];',
            '        if (pool != NULL)',
            '            count += pool->count;',
            '    }',
            '',
            '    return count;',
            '}',
            ''
        ])
    
    # Generate lookup function
    lines.extend([
        '// Lookup function',
        'const struct QuizBank *Quiz_GetBank(u16 species)',
        '{',
        '    switch (species)',
        '    {',
    ])
    
    for species in sorted(species_map.keys()):
        lines.append(f'    case {species}:')
        lines.append(f'        return &gQuizBank_{species};')
    
    lines.extend([
        '    default:',
        '        return NULL;',
        '    }',
        '}',
        ''
    ])
    
    with open(source_path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines))
    
    print(f"Generated: {source_path}")


def main():
    """Main entry point."""
    args = parse_args()
    
    print(f"Reading CSV: {args.csv_file}")
    
    # Parse CSV
    try:
        questions = parse_csv(args.csv_file)
    except Exception as e:
        print(f"Error parsing CSV: {e}", file=sys.stderr)
        sys.exit(1)
    
    print(f"Parsed {len(questions)} questions")
    
    # Load species mapping
    species_map = load_species_mapping(args.mapping)
    if species_map:
        print(f"Loaded mapping for {len(species_map)} species")
    else:
        print("No species mapping provided - generating all questions without banks")
    
    # Load topic config
    topic_config = load_topic_config(args.topics)
    if topic_config:
        print(f"Loaded topic config with {len(topic_config.get('question_pool_by_map', {}))} map pools")
    
    # Group questions by topic
    topic_groups = group_by_topic(questions)
    print(f"Found {len(topic_groups)} unique category+topic combinations")
    
    # Generate files
    try:
        generate_header(questions, species_map, topic_groups, topic_config, args.out_dir)
        generate_source(questions, species_map, topic_groups, topic_config, args.out_dir)
    except Exception as e:
        print(f"Error generating files: {e}", file=sys.stderr)
        sys.exit(1)
    
    print("Generation complete!")
    sys.exit(0)


if __name__ == '__main__':
    main()
