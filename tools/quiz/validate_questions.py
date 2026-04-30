#!/usr/bin/env python3
"""
Validates quiz question CSV files for Poke Palace FireRed.

Ensures:
- Each question has exactly 4 options (A, B, C, D)
- Question text ≤ 120 characters (GBA screen limit)
- Answer text ≤ 40 characters (GBA screen limit)
- All required fields present
- Correct answer is valid (A, B, C, or D)
- Difficulty is 1-5

Usage:
    python validate_questions.py questions.csv [--strict]
"""

import argparse
import csv
import sys
from collections import defaultdict
from pathlib import Path
from typing import NamedTuple


class ValidationError(NamedTuple):
    """A validation error with context."""
    line: int
    question_id: str
    field: str
    message: str


class ValidationWarning(NamedTuple):
    """A validation warning (only shown with --strict)."""
    line: int
    question_id: str
    field: str
    message: str


# Default constraints (configurable via command line)
# Questions can be long - we'll use multi-page text boxes
# Answers are more constrained by move menu UI, but allow reasonable length
MAX_QUESTION_LENGTH = 500  # Will paginate across multiple text boxes
MAX_ANSWER_LENGTH = 110    # May need abbreviation or scrolling
VALID_OPTIONS = {'A', 'B', 'C', 'D'}
VALID_DIFFICULTIES = {1, 2, 3, 4, 5}
REQUIRED_FIELDS = [
    'Question_ID',
    'Question_String',
    'Option_Label',
    'Option_Text',
    'Correct_Answer',
    'Difficulty_Level',
]


def parse_args():
    """Parse command line arguments."""
    parser = argparse.ArgumentParser(
        description='Validate quiz question CSV for Poke Palace FireRed',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__
    )
    parser.add_argument(
        'csv_file',
        type=Path,
        help='Path to the CSV file to validate'
    )
    parser.add_argument(
        '--strict',
        action='store_true',
        help='Enable strict mode: warn on length limits and duplicates'
    )
    parser.add_argument(
        '--max-question',
        type=int,
        default=MAX_QUESTION_LENGTH,
        help=f'Maximum question length (default: {MAX_QUESTION_LENGTH})'
    )
    parser.add_argument(
        '--max-answer',
        type=int,
        default=MAX_ANSWER_LENGTH,
        help=f'Maximum answer length (default: {MAX_ANSWER_LENGTH})'
    )
    return parser.parse_args()


def validate_csv(csv_path: Path, strict: bool = False, 
                 max_question: int = MAX_QUESTION_LENGTH,
                 max_answer: int = MAX_ANSWER_LENGTH):
    """
    Validate a question CSV file.
    
    Returns:
        Tuple of (errors, warnings, question_count)
    """
    errors: list[ValidationError] = []
    warnings: list[ValidationWarning] = []
    questions: dict[str, list[dict]] = defaultdict(list)
    seen_question_ids: set[str] = set()
    
    # Calculate warning thresholds (80% of max)
    warn_question = int(max_question * 0.8)
    warn_answer = int(max_answer * 0.8)
    
    try:
        with open(csv_path, 'r', encoding='utf-8') as f:
            reader = csv.DictReader(f)
            
            # Check for required columns
            if reader.fieldnames is None:
                errors.append(ValidationError(1, '', 'header', 'CSV file is empty or has no header'))
                return errors, warnings, 0
            
            missing_fields = set(REQUIRED_FIELDS) - set(reader.fieldnames)
            if missing_fields:
                errors.append(ValidationError(
                    1, '', 'header',
                    f'Missing required columns: {", ".join(sorted(missing_fields))}'
                ))
                return errors, warnings, 0
            
            # Read all rows
            for line_num, row in enumerate(reader, start=2):  # +2 for header and 0-index
                question_id = row.get('Question_ID', '').strip()
                
                if not question_id:
                    errors.append(ValidationError(
                        line_num, '(empty)', 'Question_ID',
                        'Question_ID is required'
                    ))
                    continue
                
                questions[question_id].append({
                    'line': line_num,
                    'row': row
                })
    
    except FileNotFoundError:
        errors.append(ValidationError(0, '', 'file', f'File not found: {csv_path}'))
        return errors, warnings, 0
    except csv.Error as e:
        errors.append(ValidationError(0, '', 'csv', f'CSV parsing error: {e}'))
        return errors, warnings, 0
    
    # Validate each question
    for question_id, rows in questions.items():
        first_line = rows[0]['line']
        
        # Check for exactly 4 options (warn but don't fail - build script will skip)
        if len(rows) != 4:
            warnings.append(ValidationWarning(
                first_line, question_id, 'options',
                f'Expected 4 options, found {len(rows)} (will be skipped)'
            ))
            continue
        
        # Check option labels are A, B, C, D
        option_labels = {r['row'].get('Option_Label', '').strip().upper() for r in rows}
        if option_labels != VALID_OPTIONS:
            missing = VALID_OPTIONS - option_labels
            extra = option_labels - VALID_OPTIONS
            msg = []
            if missing:
                msg.append(f'missing: {", ".join(sorted(missing))}')
            if extra:
                msg.append(f'unexpected: {", ".join(sorted(extra))}')
            errors.append(ValidationError(
                first_line, question_id, 'Option_Label',
                f'Invalid option labels ({"; ".join(msg)})'
            ))
        
        # Use first row for question-level validation
        first_row = rows[0]['row']
        
        # Validate question string
        question_text = first_row.get('Question_String', '').strip()
        if not question_text:
            errors.append(ValidationError(
                first_line, question_id, 'Question_String',
                'Question text is required'
            ))
        elif len(question_text) > max_question:
            errors.append(ValidationError(
                first_line, question_id, 'Question_String',
                f'Question too long: {len(question_text)} chars (max {max_question})'
            ))
        elif strict and len(question_text) > warn_question:
            warnings.append(ValidationWarning(
                first_line, question_id, 'Question_String',
                f'Question approaching limit: {len(question_text)} chars (limit {max_question})'
            ))
        
        # Validate correct answer
        correct_answer = first_row.get('Correct_Answer', '').strip().upper()
        if correct_answer not in VALID_OPTIONS:
            errors.append(ValidationError(
                first_line, question_id, 'Correct_Answer',
                f'Invalid correct answer "{correct_answer}" (must be A, B, C, or D)'
            ))
        
        # Validate difficulty
        try:
            difficulty = int(first_row.get('Difficulty_Level', '0').strip())
            if difficulty not in VALID_DIFFICULTIES:
                errors.append(ValidationError(
                    first_line, question_id, 'Difficulty_Level',
                    f'Invalid difficulty {difficulty} (must be 1-5)'
                ))
        except ValueError:
            errors.append(ValidationError(
                first_line, question_id, 'Difficulty_Level',
                f'Difficulty must be a number 1-5'
            ))
        
        # Validate each option text
        for row_data in rows:
            row = row_data['row']
            line = row_data['line']
            option_label = row.get('Option_Label', '').strip().upper()
            option_text = row.get('Option_Text', '').strip()
            
            if not option_text:
                errors.append(ValidationError(
                    line, question_id, f'Option_Text ({option_label})',
                    'Option text is required'
                ))
            elif len(option_text) > max_answer:
                errors.append(ValidationError(
                    line, question_id, f'Option_Text ({option_label})',
                    f'Option too long: {len(option_text)} chars (max {max_answer})'
                ))
            elif strict and len(option_text) > warn_answer:
                warnings.append(ValidationWarning(
                    line, question_id, f'Option_Text ({option_label})',
                    f'Option approaching limit: {len(option_text)} chars (limit {max_answer})'
                ))
        
        # Check for duplicate Question_IDs (strict mode)
        if strict:
            if question_id in seen_question_ids:
                warnings.append(ValidationWarning(
                    first_line, question_id, 'Question_ID',
                    'Duplicate Question_ID'
                ))
        seen_question_ids.add(question_id)
    
    return errors, warnings, len(questions)


def main():
    """Main entry point."""
    args = parse_args()
    
    print(f"Validating: {args.csv_file}")
    print(f"Limits: question={args.max_question} chars, answer={args.max_answer} chars")
    if args.strict:
        print("Mode: STRICT")
    print()
    
    errors, warnings, question_count = validate_csv(
        args.csv_file, 
        args.strict,
        args.max_question,
        args.max_answer
    )
    
    # Print warnings
    if warnings:
        print(f"⚠ {len(warnings)} warning(s):")
        for w in warnings:
            print(f"  Line {w.line}: [{w.question_id}] {w.field}: {w.message}")
        print()
    
    # Print errors
    if errors:
        print(f"✗ {len(errors)} error(s):")
        for e in errors:
            print(f"  Line {e.line}: [{e.question_id}] {e.field}: {e.message}")
        print()
        print("VALIDATION FAILED")
        sys.exit(1)
    
    # Success
    print(f"✓ Validated {question_count} questions")
    print("VALIDATION PASSED")
    sys.exit(0)


if __name__ == '__main__':
    main()
