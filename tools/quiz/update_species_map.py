#!/usr/bin/env python3
"""
Update species_map.json with new question IDs from the updated CSV.
Distributes questions evenly across all species (~6 per species for 890 questions / 141 species).
"""

import json
import subprocess
from pathlib import Path

def main():
    base_dir = Path(__file__).parent.parent.parent
    questions_dir = base_dir / "data" / "questions"
    
    # Read existing species map to get the species list and map associations
    with open(questions_dir / "species_map.json", "r") as f:
        old_map = json.load(f)
    
    # Get all species (filter out comments)
    species_entries = [(k, v) for k, v in old_map.items() if not k.startswith("_")]
    species_list = [k for k, v in species_entries]
    print(f"Found {len(species_list)} species in existing map")
    
    # Extract unique question IDs from the CSV
    question_ids = set()
    with open(questions_dir / "questions.csv", "r", encoding="utf-8") as f:
        next(f)  # Skip header
        for line in f:
            if line.strip():
                qid = line.split(",")[0].strip()
                if qid:
                    question_ids.add(qid)
    
    question_ids = sorted(list(question_ids))
    print(f"Found {len(question_ids)} unique questions")
    
    # Calculate questions per species
    questions_per_species = len(question_ids) // len(species_list)
    remainder = len(question_ids) % len(species_list)
    print(f"Distributing {questions_per_species} questions per species ({remainder} species get 1 extra)")
    
    # Build new species map
    new_map = {}
    qid_index = 0
    
    for i, (species, old_data) in enumerate(species_entries):
        # Keep the maps association from old data
        maps = old_data.get("maps", []) if isinstance(old_data, dict) else []
        
        # Calculate how many questions this species gets
        count = questions_per_species + (1 if i < remainder else 0)
        
        # Assign questions
        species_questions = question_ids[qid_index:qid_index + count]
        qid_index += count
        
        new_map[species] = {
            "maps": maps,
            "questions": species_questions
        }
    
    # Add comment fields
    final_map = {
        "_comment": f"Maps species to question IDs. {len(question_ids)} questions across {len(species_list)} species (~{questions_per_species} each)",
        "_format": "Questions are selected from species bank during wild encounters",
        "_updated": "Auto-generated from New Question Bank - Feb 7.csv"
    }
    
    # Add section comments back and species in order
    current_section = None
    for species, data in new_map.items():
        # Check if this is a new section based on old map comments
        for key in old_map.keys():
            if key.startswith("_section") and species == list(new_map.keys())[list(new_map.keys()).index(species)]:
                # Find the section comment that came before this species
                pass
        final_map[species] = data
    
    # Write new species map
    output_path = questions_dir / "species_map.json"
    with open(output_path, "w", encoding="utf-8") as f:
        json.dump(final_map, f, indent=2)
    
    print(f"Wrote updated species_map.json to {output_path}")
    print(f"Total questions assigned: {qid_index}")

if __name__ == "__main__":
    main()
