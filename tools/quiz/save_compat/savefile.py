#!/usr/bin/env python3
"""Read a save file of the quiz hack (.sav / .srm, 128 KB flash image).

    python3 tools/quiz/save_compat/savefile.py info  my.srm
    python3 tools/quiz/save_compat/savefile.py diff  old.srm new.srm

info  checks that the file holds a valid save and prints what is in it.
diff  lists which parts of the saved progress differ between two files.

Offsets are the frozen save layout (SAVE_COMPAT.md, src/quiz/save_guard.c).
"""
import struct
import sys

SECTOR_SIZE = 4096
SECTOR_DATA = 3968
SECTORS_PER_SLOT = 14
SIGNATURE = 0x08012025
SB2_SIZE = 0xF24
STORAGE_SIZE = 0x83D0

# name, start, end in SaveBlock1. Everything here must survive an update.
SB1_FIELDS = [
    ('party count',        0x0034, 0x0035),
    ('party',              0x0038, 0x0290),
    ('money and coins',    0x0290, 0x0296),
    ('PC items',           0x0298, 0x0310),
    ('bag',                0x0310, 0x05F8),
    ('pokedex seen 1',     0x05F8, 0x062C),
    ('flags',              0x0EE0, 0x1000),
    ('vars',               0x1000, 0x1200),
    ('game stats',         0x1200, 0x1300),
    ('quiz species data',  0x348C, 0x353A),
    ('pokedex seen 2',     0x3950, 0x3984),
    ('GRADES record',      0x3CD8, 0x3D9A),
    ('Johto quiz data',    0x3D9C, 0x3DCE),
]
OFF_LOCATION = 0x0004
OFF_HEAL = 0x001C
OFF_PARTY_COUNT = 0x0034
OFF_PARTY = 0x0038
OFF_FLAGS = 0x0EE0
OFF_QUIZ_V2 = 0x348C
OFF_STATS = 0x3CD8
OFF_STAMP = 0x3DD0
TOPIC_SLOTS = 96
FLAG_BADGE1 = 0x820
FLAG_LESSON_FIRST = 0x0AF
FLAG_LESSON_LAST = 0x10D

CHARMAP = {0x00: ' ', 0xAB: '!', 0xAC: '?', 0xAD: '.', 0xAE: '-', 0xB4: "'"}
CHARMAP.update({0xA1 + i: str(i) for i in range(10)})
CHARMAP.update({0xBB + i: chr(ord('A') + i) for i in range(26)})
CHARMAP.update({0xD5 + i: chr(ord('a') + i) for i in range(26)})


def decode_text(raw):
    out = ''
    for b in raw:
        if b == 0xFF:
            break
        out += CHARMAP.get(b, '?')
    return out


def checksum(data, size):
    total = 0
    for i in range(0, size - size % 4, 4):
        total = (total + struct.unpack_from('<I', data, i)[0]) & 0xFFFFFFFF
    return ((total >> 16) + total) & 0xFFFF


class Save:
    """The newest valid save slot of a flash image."""

    def __init__(self, raw):
        if len(raw) < SECTOR_SIZE * SECTORS_PER_SLOT * 2:
            raise ValueError(f'{len(raw)} bytes is too small for a save file (131072 expected)')
        self.problems = []
        best = None
        for slot in range(2):
            sectors = self._read_slot(raw, slot)
            if sectors is None:
                continue
            counter = sectors['counter']
            if best is None or counter > best['counter']:
                best = sectors
        if best is None:
            raise ValueError('no valid save in the file (blank, or not from this game)')
        self.counter = best['counter']
        self.slot = best['slot']
        self.sb2 = bytes(best[0][:SB2_SIZE])
        self.sb1 = b''.join(best[i] for i in range(1, 5))
        self.storage = b''.join(best[i] for i in range(5, 14))[:STORAGE_SIZE]

    def _read_slot(self, raw, slot):
        found = {'slot': slot}
        counter = None
        for n in range(SECTORS_PER_SLOT):
            base = (slot * SECTORS_PER_SLOT + n) * SECTOR_SIZE
            sector = raw[base:base + SECTOR_SIZE]
            sector_id, check, signature, count = struct.unpack_from('<HHII', sector, 0xFF4)
            if signature != SIGNATURE or sector_id >= SECTORS_PER_SLOT:
                return None
            # The game sums only the bytes it uses; the rest of a sector is
            # zero, so summing the whole data area gives the same answer.
            if checksum(sector, SECTOR_DATA) != check:
                return None
            found[sector_id] = sector[:SECTOR_DATA]
            counter = count
        if len(found) != SECTORS_PER_SLOT + 1:
            return None
        found['counter'] = counter
        return found

    # --- what is in it -----------------------------------------------------
    def flag(self, flag_id):
        return (self.sb1[OFF_FLAGS + flag_id // 8] >> (flag_id % 8)) & 1

    @property
    def player_name(self):
        return decode_text(self.sb2[0:8])

    @property
    def play_time(self):
        hours, minutes, seconds = struct.unpack_from('<HBB', self.sb2, 0x0E)
        return hours, minutes, seconds

    @property
    def badges(self):
        return sum(self.flag(FLAG_BADGE1 + i) for i in range(8))

    @property
    def location(self):
        group, num = struct.unpack_from('<bb', self.sb1, OFF_LOCATION)
        x, y = struct.unpack_from('<hh', self.sb1, 0)
        return group, num, x, y

    @property
    def heal_location(self):
        group, num, _warp, x, y = struct.unpack_from('<bbbxhh', self.sb1, OFF_HEAL)
        return group, num, x, y

    @property
    def party(self):
        mons = []
        for i in range(min(self.sb1[OFF_PARTY_COUNT], 6)):
            mon = self.sb1[OFF_PARTY + i * 100:OFF_PARTY + (i + 1) * 100]
            mons.append((decode_text(mon[8:18]), mon[84]))
        return mons

    @property
    def grades(self):
        version = self.sb1[OFF_STATS]
        right = self.sb1[OFF_STATS + 2:OFF_STATS + 2 + TOPIC_SLOTS]
        total = self.sb1[OFF_STATS + 2 + TOPIC_SLOTS:OFF_STATS + 2 + 2 * TOPIC_SLOTS]
        return version, right, total

    @property
    def lessons_done(self):
        return sum(self.flag(f) for f in range(FLAG_LESSON_FIRST, FLAG_LESSON_LAST + 1))

    @property
    def species_caught_by_quiz(self):
        cleared = self.sb1[OFF_QUIZ_V2 + 2:OFF_QUIZ_V2 + 22]
        return sum(bin(b).count('1') for b in cleared)

    @property
    def stamp(self):
        if len(self.sb1) < OFF_STAMP + 4:
            return 0, 0
        return struct.unpack_from('<HH', self.sb1, OFF_STAMP)


def load(path):
    with open(path, 'rb') as f:
        return Save(f.read())


def describe(save):
    hours, minutes, seconds = save.play_time
    group, num, x, y = save.location
    version, right, total = save.grades
    answered = sum(1 for t in total if t)
    build_tag, map_hash = save.stamp
    lines = [
        f'player           {save.player_name}',
        f'play time        {hours}:{minutes:02d}:{seconds:02d}',
        f'saves made       {save.counter}',
        f'badges           {save.badges}',
        f'standing on      map {group}.{num} at ({x}, {y})',
        f'party            ' + (', '.join(f'{n} L{lv}' for n, lv in save.party) or 'empty'),
        f'lessons done     {save.lessons_done} of {FLAG_LESSON_LAST - FLAG_LESSON_FIRST + 1}',
        f'caught by quiz   {save.species_caught_by_quiz} species',
        f'GRADES record    {answered} topics with answers, {sum(right)} right of {sum(total)} on file'
        f' (list version {version})',
        'update stamp     ' + (f'build {build_tag:04X}, map {map_hash:04X}' if build_tag
                               else 'none (saved before update protection existed)'),
    ]
    return '\n'.join(lines)


def diff(a, b):
    """Names of the progress fields that differ between two saves."""
    changed = []
    for name, start, end in SB1_FIELDS:
        if a.sb1[start:end] != b.sb1[start:end]:
            changed.append(name)
    if a.sb2[0:9] + a.sb2[0x0A:0x0E] != b.sb2[0:9] + b.sb2[0x0A:0x0E]:
        changed.append('player name and id')
    if a.storage != b.storage:
        changed.append('PC boxes')
    return changed


def main(argv):
    if len(argv) == 3 and argv[1] == 'info':
        try:
            save = load(argv[2])
        except (OSError, ValueError) as err:
            print(f'NOT A USABLE SAVE: {err}')
            return 1
        print('valid save')
        print(describe(save))
        return 0
    if len(argv) == 4 and argv[1] == 'diff':
        changed = diff(load(argv[2]), load(argv[3]))
        print('\n'.join(changed) if changed else 'same progress')
        return 0
    print(__doc__)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv))
