#!/usr/bin/env python3
"""Give every wild species that has no hand-picked GH 201-U bank the section
of the place where the player first meets it.

Run from the pokefirered folder after changing the wild encounter tables,
src/quiz/section_config.c or the wild_species lists in config_201u.json,
then run build_201u.py:

    python3 tools/quiz/assign_wild_sections.py
    python3 tools/quiz/build_201u.py

Reads
  src/data/wild_encounters.json        who lives where (FireRed tables)
  src/quiz/section_config.c            map -> section 1-8
  data/questions/config_201u.json      areas, and the species already placed by hand
  data/questions/questions_201u.csv    which sections and areas have wild questions

Writes
  data/questions/wild_extra_201u.json  species -> pool, read by build_201u.py

How a species is placed. Every way to meet it (a map and grass, cave floor,
Surf, a rod or Rock Smash) gets a spot in the story:
  - the map's own spot: its area (Route 3, Celadon, ...) or else its section
  - no earlier than the point where the player can use that method at all:
      Old Rod      Vermilion City            -> Section 3
      Good Rod     Fuchsia City              -> Section 5
      Super Rod    Route 12                  -> Section 5
      Surf         after Koga's badge        -> Section 7
      Rock Smash   One Island (Ember Spa)    -> Section 8
  - no earlier than the point where the player can reach the map at all
    (MAP_GATE: the Power Plant sits in Section 4 country but needs Surf)
The earliest spot wins. If that section has no wild questions (Section 6), the
next one that has them is used. Johto species are left out: the game rolls
random questions from every section for them (Quiz_RollRandomBank in quiz.c).
"""
import csv
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = 'data/questions/wild_extra_201u.json'

# Pools in the order the player studies them
STORY = ['1', 'FOF', '2', '3', '4', 'RBC', '5', '6', '7', '8']
# Earliest pool in which each way of meeting a Pokemon is open to the player
GATE = {'land': '1', 'old_rod': '3', 'good_rod': '5', 'super_rod': '5', 'water': '7', 'rock_smash': '8'}
# Maps the player cannot reach before a later pool, whatever their section says
MAP_GATE = {'MAP_POWER_PLANT': '7'}
KANTO_LAST = 151  # SPECIES_MEW
SECTION_NAMES = {'QUIZ_SECTION_BROCK': 1, 'QUIZ_SECTION_MISTY': 2, 'QUIZ_SECTION_SURGE': 3,
                 'QUIZ_SECTION_ERIKA': 4, 'QUIZ_SECTION_KOGA': 5, 'QUIZ_SECTION_SABRINA': 6,
                 'QUIZ_SECTION_BLAINE': 7, 'QUIZ_SECTION_CHAMPION': 8}


def read_section_of_map():
    src = open(os.path.join(ROOT, 'src/quiz/section_config.c'), encoding='utf-8').read()
    body = src[src.index('u8 Quiz_GetSectionForMap'):]
    body = body[:body.index('default:')]
    sections, pending = {}, []
    for line in body.splitlines():
        m = re.match(r'\s*case (MAP_\w+):', line)
        if m:
            pending.append(m.group(1))
            continue
        m = re.search(r'return (QUIZ_SECTION_\w+);', line)
        if m and pending:
            for name in pending:
                sections[name] = SECTION_NAMES[m.group(1)]
            pending = []
    return sections


def read_encounters():
    """Yield (species, map, method) for every FireRed wild slot."""
    data = json.load(open(os.path.join(ROOT, 'src/data/wild_encounters.json'), encoding='utf-8'))
    group = data['wild_encounter_groups'][0]
    rods = next(f for f in group['fields'] if f['type'] == 'fishing_mons')['groups']
    rod_of_slot = {slot: rod for rod, slots in rods.items() for slot in slots}
    for enc in group['encounters']:
        if enc['base_label'].endswith('_LeafGreen'):
            continue
        for field, method in (('land_mons', 'land'), ('water_mons', 'water'), ('rock_smash_mons', 'rock_smash')):
            for mon in enc.get(field, {}).get('mons', []):
                yield mon['species'], enc['map'], method
        for slot, mon in enumerate(enc.get('fishing_mons', {}).get('mons', [])):
            yield mon['species'], enc['map'], rod_of_slot[slot]


def main():
    config = json.load(open(os.path.join(ROOT, 'data/questions/config_201u.json'), encoding='utf-8'))
    areas = config.get('areas', {})
    area_of_map = {m: name for name, a in areas.items() for m in a.get('maps', [])}
    if sorted(STORY) != sorted([str(n) for n in range(1, 9)] + list(areas)):
        sys.exit('ERROR: STORY in assign_wild_sections.py does not list every section and area once')
    by_hand = set()
    for info in list(config.get('sections', {}).values()) + list(areas.values()):
        by_hand.update(info.get('wild_species', []))

    # Pools that have wild questions
    topic_block = {t['id']: t['block'] for t in config['topics']}
    block_area = {b['id']: b.get('area') for b in config['blocks']}
    has_wild = set()
    with open(os.path.join(ROOT, 'data/questions/questions_201u.csv'), newline='', encoding='utf-8') as f:
        for row in csv.DictReader(f):
            if row['Tier'].strip().lower() == 'wild':
                has_wild.add(block_area[topic_block[row['Lesson_ID'].strip()]] or row['Section'].strip())

    header = open(os.path.join(ROOT, 'include/constants/species.h'), encoding='utf-8').read()
    species_number = {name: int(n) for name, n in re.findall(r'#define (SPECIES_\w+)\s+(\d+)', header)}
    section_of_map = read_section_of_map()
    best = {}       # species -> (story position, map, method)
    outside = set()  # species seen on a map outside the eight sections
    for species, map_name, method in read_encounters():
        if species in by_hand or species_number[species] > KANTO_LAST:
            continue
        if map_name in area_of_map:
            spot = STORY.index(area_of_map[map_name])
        elif map_name in section_of_map:
            spot = STORY.index(str(section_of_map[map_name]))
        else:
            outside.add(species)
            continue
        spot = max(spot, STORY.index(GATE[method]), STORY.index(MAP_GATE.get(map_name, '1')))
        while STORY[spot] not in has_wild:
            spot += 1
        if species not in best or spot < best[species][0]:
            best[species] = (spot, map_name, method)

    pools = {}
    for species, (spot, map_name, method) in sorted(best.items(), key=lambda kv: (kv[1][0], kv[0])):
        pools.setdefault(STORY[spot], []).append({'species': species, 'met': f'{map_name} ({method})'})
    homeless = sorted(outside - set(best))
    if homeless:
        sys.exit(f'ERROR: met only outside the eight sections, add to config_201u.json by hand: {homeless}')

    out = {
        '_comment': 'Generated by tools/quiz/assign_wild_sections.py - do not edit by hand. Wild species with no '
                    'hand-picked bank in config_201u.json, by the pool (section 1-8 or area) of the place where '
                    'the player first meets them. Johto species are not listed: they ask random questions.',
        'bank_size': 3,
        'pools': pools,
    }
    with open(os.path.join(ROOT, OUT), 'w', encoding='utf-8') as f:
        json.dump(out, f, indent=2)
        f.write('\n')
    total = sum(len(v) for v in pools.values())
    print(f'{total} species placed: ' + ', '.join(f'{k}: {len(v)}' for k, v in pools.items())
          + f'; written to {OUT}')


if __name__ == '__main__':
    main()
