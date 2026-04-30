#!/usr/bin/env python3
"""
Assign questions to Pokemon based on encounter order matching topic order.
Early Pokemon get early topics, later Pokemon get later topics.
"""

import json
import csv
from pathlib import Path
from collections import defaultdict

# Pokemon encounter order (1-indexed)
POKEMON_ORDER = [
    "SPECIES_PIDGEY",
    "SPECIES_RATTATA",
    "SPECIES_GOLDEEN",
    "SPECIES_GYARADOS",
    "SPECIES_MAGIKARP",
    "SPECIES_MANKEY",
    "SPECIES_POLIWAG",
    "SPECIES_POLIWHIRL",
    "SPECIES_PSYDUCK",
    "SPECIES_SLOWPOKE",
    "SPECIES_SPEAROW",
    "SPECIES_CATERPIE",
    "SPECIES_WEEDLE",
    "SPECIES_KAKUNA",
    "SPECIES_METAPOD",
    "SPECIES_PIKACHU",
    "SPECIES_JIGGLYPUFF",
    "SPECIES_SANDSHREW",
    "SPECIES_BULBASAUR",
    "SPECIES_CLEFAIRY",
    "SPECIES_GEODUDE",
    "SPECIES_PARAS",
    "SPECIES_ZUBAT",
    "SPECIES_CHARMANDER",
    "SPECIES_OMANYTE",
    "SPECIES_KABUTO",
    "SPECIES_EKANS",
    "SPECIES_HORSEA",
    "SPECIES_KRABBY",
    "SPECIES_TENTACOOL",
    "SPECIES_STARMIE",
    "SPECIES_ABRA",
    "SPECIES_BELLSPROUT",
    "SPECIES_ODDISH",
    "SPECIES_SQUIRTLE",
    "SPECIES_MEOWTH",
    "SPECIES_PIDGEOTTO",
    "SPECIES_BEEDRILL",
    "SPECIES_BUTTERFREE",
    "SPECIES_DIGLETT",
    "SPECIES_DUGTRIO",
    "SPECIES_SHELLDER",
    "SPECIES_STARYU",
    "SPECIES_CUBONE",
    "SPECIES_GASTLY",
    "SPECIES_HAUNTER",
    "SPECIES_GENGAR",
    "SPECIES_KADABRA",
    "SPECIES_PERSIAN",
    "SPECIES_VULPIX",
    "SPECIES_FEAROW",
    "SPECIES_NIDORAN_F",
    "SPECIES_NIDORAN_M",
    "SPECIES_GROWLITHE",
    "SPECIES_NIDORAN_F",  # Duplicate - will be skipped
    "SPECIES_NIDORAN_M",  # Duplicate - will be skipped
    "SPECIES_GRIMER",
    "SPECIES_KOFFING",
    "SPECIES_DODUO",
    "SPECIES_RATICATE",
    "SPECIES_ELECTABUZZ",
    "SPECIES_EEVEE",
    "SPECIES_VOLTORB",
    "SPECIES_MACHOP",
    "SPECIES_ONIX",
    "SPECIES_GRAVELER",
    "SPECIES_DROWZEE",
    "SPECIES_GLOOM",
    "SPECIES_VENONAT",
    "SPECIES_WEEPINBELL",
    "SPECIES_DITTO",
    "SPECIES_FARFETCHD",
    "SPECIES_VILEPLUME",
    "SPECIES_VICTREEBEL",
    "SPECIES_PIDGEOT",
    "SPECIES_DODRIO",
    "SPECIES_SEAKING",
    "SPECIES_CHANSEY",
    "SPECIES_DRAGONAIR",
    "SPECIES_DRATINI",
    "SPECIES_EXEGGCUTE",
    "SPECIES_KANGASKHAN",
    "SPECIES_NIDORINA",
    "SPECIES_NIDORINO",
    "SPECIES_PARASECT",
    "SPECIES_PINSIR",
    "SPECIES_RHYHORN",
    "SPECIES_TAUROS",
    "SPECIES_SCYTHER",
    "SPECIES_VENOMOTH",
    "SPECIES_RHYDON",
    "SPECIES_CLOYSTER",
    "SPECIES_KINGLER",
    "SPECIES_SEADRA",
    "SPECIES_VAPOREON",
    "SPECIES_WARTORTLE",
    "SPECIES_TANGELA",
    "SPECIES_LICKITUNG",
    "SPECIES_EXEGGUTOR",
    "SPECIES_CLEFABLE",
    "SPECIES_WIGGLYTUFF",
    "SPECIES_SLOWBRO",
    "SPECIES_MUK",
    "SPECIES_WEEZING",
    "SPECIES_NINETALES",
    "SPECIES_ARCANINE",
    "SPECIES_FLAREON",
    "SPECIES_PORYGON",
    "SPECIES_TENTACRUEL",
    "SPECIES_PONYTA",
    "SPECIES_RAPIDASH",
    "SPECIES_MR_MIME",
    "SPECIES_ALAKAZAM",
    "SPECIES_MAGMAR",
    "SPECIES_CHARMELEON",
    "SPECIES_NIDOQUEEN",
    "SPECIES_NIDOKING",
    "SPECIES_MACHOKE",
    "SPECIES_CHARIZARD",
    "SPECIES_GOLDUCK",
    "SPECIES_POLIWRATH",
    "SPECIES_HYPNO",
    "SPECIES_SNORLAX",
    "SPECIES_VENUSAUR",
    "SPECIES_IVYSAUR",
    "SPECIES_DUNSPARCE",
    "SPECIES_GOLBAT",
    "SPECIES_JYNX",
    "SPECIES_SEEL",
    "SPECIES_OMASTAR",
    "SPECIES_KABUTOPS",
    "SPECIES_DEWGONG",
    "SPECIES_BLASTOISE",
    "SPECIES_LAPRAS",
    "SPECIES_JOLTEON",
    "SPECIES_MAGNEMITE",
    "SPECIES_MAGNETON",
    "SPECIES_RAICHU",
    "SPECIES_ZAPDOS",
    "SPECIES_DRAGONITE",
    "SPECIES_ARBOK",
    "SPECIES_PRIMEAPE",
    "SPECIES_SANDSLASH",
    "SPECIES_AERODACTYL",
    "SPECIES_GOLEM",
    "SPECIES_MAROWAK",
    "SPECIES_MACHAMP",
    "SPECIES_HITMONLEE",
    "SPECIES_ELECTRODE",
    "SPECIES_HITMONCHAN",
]

# Topic order (Broad_Category, Sub_Topic) tuples
TOPIC_ORDER = [
    ("Plan Provisions", "Product Design"),
    ("Plan Provisions", "ACA Regulations"),
    ("Plan Provisions", "Dental Benefits"),
    ("Plan Provisions", "Life Insurance"),
    ("Manual Rates", "Medical Claim Costs"),
    ("Manual Rates", "Trend Analysis"),
    ("Manual Rates", "Pharmacy Claim Costs"),
    ("Manual Rates", "Dental Claim Costs"),
    ("Manual Rates", "Medical Cost Trend"),
    ("Manual Rates", "Life Insurance"),
    ("Manual Rates", "Disability Income"),
    ("ASOPs", "Data Quality"),
    ("ASOPs", "Credibility"),
    ("ASOPs", "Actuarial Communications"),
    ("ASOPs", "Risk Classification"),
    ("Underwriting", "Risk Assessment"),
    ("Underwriting", "General Principles"),
    ("Underwriting", "Large Group Rating"),
    ("Underwriting", "Small Group Rating"),
    ("Employee Benefits", "COB"),
    ("Underwriting", "ACA Regulations"),
    ("Underwriting", "Risk Adjustment"),
    ("Underwriting", "Funding Methods"),
    ("Underwriting", "Experience Rating"),
    ("Underwriting", "Stop Loss"),
    ("Underwriting", "Total Risk Analysis"),
    ("Employee Benefits", "Benefit Strategy"),
    ("Underwriting", "Selection"),
]

def normalize_category(cat):
    """Normalize category names for matching."""
    cat = cat.strip()
    # Map variations
    mapping = {
        "Plan and Product Provisions": "Plan Provisions",
    }
    return mapping.get(cat, cat)

def normalize_topic(topic):
    """Normalize topic/subcategory names for matching."""
    topic = topic.strip()
    # Map variations
    mapping = {
        "Stop-Loss": "Stop Loss",
        "StopLoss": "Stop Loss",
    }
    return mapping.get(topic, topic)

def main():
    base_dir = Path(__file__).parent.parent.parent
    questions_dir = base_dir / "data" / "questions"
    
    # Read existing species map to preserve map associations
    with open(questions_dir / "species_map.json", "r") as f:
        old_map = json.load(f)
    
    # Build map of species -> maps association
    species_maps = {}
    for k, v in old_map.items():
        if not k.startswith("_") and isinstance(v, dict):
            species_maps[k] = v.get("maps", [])
    
    # Read questions and group by (category, sub_topic)
    questions_by_topic = defaultdict(list)
    all_topics_found = set()
    
    with open(questions_dir / "questions.csv", "r", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        seen_questions = set()
        
        for row in reader:
            qid = row.get("Question_ID", "").strip()
            if not qid or qid in seen_questions:
                continue
            seen_questions.add(qid)
            
            category = normalize_category(row.get("Broad_Category", ""))
            sub_topic = normalize_topic(row.get("Sub_Topic", ""))
            
            if category and sub_topic:
                key = (category, sub_topic)
                questions_by_topic[key].append(qid)
                all_topics_found.add(key)
    
    print(f"Found {len(seen_questions)} unique questions")
    print(f"Found {len(all_topics_found)} unique topic combinations")
    
    # Show topics found vs expected
    print("\nTopics in order with question counts:")
    topic_questions = []
    for i, (cat, topic) in enumerate(TOPIC_ORDER):
        key = (cat, topic)
        count = len(questions_by_topic.get(key, []))
        print(f"  {i+1}. {cat} / {topic}: {count} questions")
        topic_questions.append((key, questions_by_topic.get(key, [])))
    
    # Show any unmapped topics
    unmapped = all_topics_found - set(TOPIC_ORDER)
    if unmapped:
        print(f"\nUnmapped topics (will be distributed at end):")
        for cat, topic in sorted(unmapped):
            count = len(questions_by_topic[(cat, topic)])
            print(f"  - {cat} / {topic}: {count} questions")
            topic_questions.append(((cat, topic), questions_by_topic[(cat, topic)]))
    
    # Remove duplicates from Pokemon order
    seen_pokemon = set()
    unique_pokemon = []
    for p in POKEMON_ORDER:
        if p not in seen_pokemon:
            seen_pokemon.add(p)
            unique_pokemon.append(p)
    
    print(f"\n{len(unique_pokemon)} unique Pokemon in encounter order")
    
    # Flatten all questions in topic order
    all_questions_ordered = []
    for key, qids in topic_questions:
        all_questions_ordered.extend(sorted(qids))
    
    print(f"Total questions to distribute: {len(all_questions_ordered)}")
    
    # Calculate questions per Pokemon
    num_pokemon = len(unique_pokemon)
    num_questions = len(all_questions_ordered)
    questions_per_pokemon = num_questions // num_pokemon
    remainder = num_questions % num_pokemon
    
    print(f"Distributing {questions_per_pokemon} questions per Pokemon ({remainder} get 1 extra)")
    
    # Build new species map
    new_map = {
        "_comment": f"Maps species to question IDs. {num_questions} questions across {num_pokemon} species",
        "_format": "Questions assigned by encounter order matching topic order",
        "_updated": "Auto-generated - topics aligned with game progression"
    }
    
    qid_index = 0
    for i, species in enumerate(unique_pokemon):
        # Calculate how many questions this Pokemon gets
        count = questions_per_pokemon + (1 if i < remainder else 0)
        
        # Assign questions
        species_questions = all_questions_ordered[qid_index:qid_index + count]
        qid_index += count
        
        # Get maps from old data if available
        maps = species_maps.get(species, [])
        
        new_map[species] = {
            "maps": maps,
            "questions": species_questions
        }
    
    # Write new species map
    output_path = questions_dir / "species_map.json"
    with open(output_path, "w", encoding="utf-8") as f:
        json.dump(new_map, f, indent=2)
    
    print(f"\nWrote updated species_map.json to {output_path}")
    print(f"Total questions assigned: {qid_index}")

if __name__ == "__main__":
    main()
