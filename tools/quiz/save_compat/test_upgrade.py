#!/usr/bin/env python3
"""The save upgrade test: does this build still load older saves?

    python3 tools/quiz/save_compat/test_upgrade.py            (after make)
    python3 tools/quiz/save_compat/test_upgrade.py my.srm     (a player's own save too)

Every save in fixtures/ was written by an older build. Each one is put in the
cartridge of the ROM that was just built, CONTINUE is picked, and the test
checks that
  1. the game accepts the file as a save,
  2. the player ends up walking around,
  3. every piece of progress in memory equals what was in the file
     (party, bag, money, flags, vars, PC boxes, quiz data, GRADES),
  4. saving again from the START menu gives a valid file with the same progress.
It also says whether the player stayed where they saved or was moved outside
their last Pokemon Center because that map was edited (both are fine).

Run it before a build goes to a player. A FAIL means that build would cost
them progress: fix the build, never the fixture.
"""
import argparse
import glob
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu                      # noqa: E402
import savefile                 # noqa: E402
from make_fixture import save_from_start_menu   # noqa: E402

SAVE_STATUS_OK = 1
OFF_KEY = 0xF20                 # SaveBlock2.encryptionKey
FLAG_SYS_SAFARI_MODE = 0x800
FLAG_WORLD_MAP_FIRST = 0x890
FLAG_WORLD_MAP_LAST = 0x8C2
PALLET_TOWN = (3, 0)            # where a save with no Pokemon Center on record restarts


def plain(sb1, key):
    """SaveBlock1 with the scrambled fields unscrambled, so two copies made
    under different keys can be compared (the game re-keys as you play)."""
    out = bytearray(sb1)
    struct.pack_into('<I', out, 0x290, struct.unpack_from('<I', out, 0x290)[0] ^ key)
    struct.pack_into('<H', out, 0x294, struct.unpack_from('<H', out, 0x294)[0] ^ (key & 0xFFFF))
    for off in range(0x310, 0x5F8, 4):      # bag: quantity of each slot
        struct.pack_into('<H', out, off + 2, struct.unpack_from('<H', out, off + 2)[0] ^ (key & 0xFFFF))
    for off in range(0x1200, 0x1300, 4):    # game stats
        struct.pack_into('<I', out, off, struct.unpack_from('<I', out, off)[0] ^ key)
    return out


def mask(sb1):
    """Blank what the game itself resets when a save is loaded."""
    out = bytearray(sb1)
    flags = savefile.OFF_FLAGS
    out[flags:flags + 4] = bytes(4)                         # temporary flags
    out[flags + FLAG_SYS_SAFARI_MODE // 8] &= ~(1 << (FLAG_SYS_SAFARI_MODE % 8)) & 0xFF
    out[0x1000:0x1020] = bytes(0x20)                        # temporary vars
    for flag in range(FLAG_WORLD_MAP_FIRST, FLAG_WORLD_MAP_LAST + 1):   # "been here" marks: a
        out[flags + flag // 8] &= ~(1 << (flag % 8)) & 0xFF            # restart sets the town's
    return out


def compare(name_a, a, key_a, name_b, b, key_b, skip=()):
    a = mask(plain(a, key_a))
    b = mask(plain(b, key_b))
    lost = []
    for name, start, end in savefile.SB1_FIELDS:
        if name not in skip and a[start:end] != b[start:end]:
            where = next(i for i in range(start, end) if a[i] != b[i])
            lost.append(f'{name} differs between {name_a} and {name_b} (first at +0x{where:04X})')
    return lost


def check(rom, elf, path, shots=None):
    name = os.path.basename(path)
    with open(path, 'rb') as f:
        raw = f.read()
    try:
        old = savefile.Save(raw)
    except ValueError as err:
        return [f'{err}'], ''
    old_key = struct.unpack_from('<I', old.sb2, OFF_KEY)[0]
    sym = emu.symbols(elf, ['gMain', 'CB2_Overworld', 'gSaveBlock1Ptr', 'gSaveBlock2Ptr',
                            'gPokemonStoragePtr', 'gSaveFileStatus', 'gQuestLogState',
                            'sNumStartMenuItems', 'sStartMenuOrder', 'sStartMenuCursorPos'])
    e = emu.Emulator(rom, raw)
    problems = []

    # title screen -> CONTINUE -> walking around
    reached = False
    for i in range(200):
        e.run(4, emu.A if i % 2 == 0 else emu.START)
        e.run(26)
        if (e.u32(sym['gMain'] + 4) & ~1) == sym['CB2_Overworld']:
            reached = True
            break
    status = e.u32(sym['gSaveFileStatus']) & 0xFFFF
    if status != SAVE_STATUS_OK:
        return [f'the game did not accept the file as a save (status {status})'], ''
    if not reached:
        return ['never got from CONTINUE to walking around'], ''
    for _ in range(40):         # skip "Previously on your quest", close any text box
        e.press(emu.B, wait=30)
        if e.u8(sym['gQuestLogState']) == 0:
            break
    e.run(180)
    for _ in range(4):
        e.press(emu.B, wait=30)
    if (e.u32(sym['gMain'] + 4) & ~1) != sym['CB2_Overworld']:
        problems.append('left the overworld after loading')
    if shots:
        e.screenshot(os.path.join(shots, os.path.splitext(name)[0] + '-loaded.png'))

    # progress in memory against the file
    sb1_ptr = e.u32(sym['gSaveBlock1Ptr'])
    sb2_ptr = e.u32(sym['gSaveBlock2Ptr'])
    now_sb1 = e.read(sb1_ptr, len(old.sb1))
    now_sb2 = e.read(sb2_ptr, savefile.SB2_SIZE)
    now_key = struct.unpack_from('<I', now_sb2, OFF_KEY)[0]
    problems += compare('the file', old.sb1, old_key, 'the loaded game', now_sb1, now_key)
    # name, gender, trainer id (byte 9 is a warp flag the game sets as it loads)
    if now_sb2[0:9] + now_sb2[0x0A:0x0E] != old.sb2[0:9] + old.sb2[0x0A:0x0E]:
        problems.append('player name or trainer id changed')
    if e.read(e.u32(sym['gPokemonStoragePtr']), savefile.STORAGE_SIZE) != old.storage:
        problems.append('PC boxes changed')

    # where the player is
    group, num = struct.unpack_from('<bb', now_sb1, savefile.OFF_LOCATION)
    x, y = struct.unpack_from('<hh', now_sb1, 0)
    if (group, num, x, y) == old.location:
        note = 'stayed where they saved'
    elif (group, num) == (old.heal_location[:2] if old.heal_location[:2] != (0, 0) else PALLET_TOWN):
        note = 'map was edited since the save: restarted outside the last Pokemon Center'
    else:
        note = ''
        problems.append(f'player is on map {group}.{num} at ({x}, {y}); saved on '
                        f'{old.location}, last Pokemon Center {old.heal_location}')

    # save again in this build
    try:
        save_from_start_menu(e, sym)
        new = savefile.Save(e.read_save())
        if new.counter <= old.counter:
            problems.append('saving again did not write a new save')
        new_key = struct.unpack_from('<I', new.sb2, OFF_KEY)[0]
        # game stats hold the number of saves made, which has just gone up
        problems += compare('the file', old.sb1, old_key, 'a new save', new.sb1, new_key,
                            skip=('game stats',))
        if new.storage != old.storage:
            problems.append('PC boxes changed after saving again')
        if new.stamp[0] == 0:
            problems.append('the new save has no update stamp')
    except (RuntimeError, ValueError) as err:
        problems.append(f'saving again failed: {err}')
    return problems, note


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.normpath(os.path.join(here, '..', '..', '..'))
    parser = argparse.ArgumentParser()
    parser.add_argument('saves', nargs='*', help='extra save files to test (a player\'s .srm)')
    parser.add_argument('--rom', default=os.path.join(root, 'pokefirered.gba'))
    parser.add_argument('--elf', default=None)
    parser.add_argument('--shots', default=None, help='folder for a screenshot of each loaded save')
    args = parser.parse_args()
    elf = args.elf or os.path.splitext(args.rom)[0] + '.elf'
    paths = sorted(glob.glob(os.path.join(here, 'fixtures', '*.sav'))) + args.saves
    if not paths:
        sys.exit('no saves to test')
    failed = 0
    for path in paths:
        problems, note = check(args.rom, elf, path, args.shots)
        print(f'{"FAIL" if problems else "PASS"}  {os.path.basename(path)}' + (f'  ({note})' if note else ''))
        for problem in problems:
            print(f'      {problem}')
        failed += bool(problems)
    print(f'{len(paths) - failed} of {len(paths)} saves load with all progress')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
