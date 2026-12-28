#!/usr/bin/env python3
"""Make a test save: start a new game on a ROM, write some progress into it
and save from the START menu, exactly as a player would.

    python3 tools/quiz/save_compat/make_fixture.py OUT.sav [--rom R.gba] [--elf R.elf]

The progress that is written in is listed in PROGRESS below. test_upgrade.py
then checks that later builds still load the file with all of it in place.
Make a new fixture whenever a build goes to a player (see SAVE_COMPAT.md).
"""
import argparse
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu          # noqa: E402
import savefile     # noqa: E402

STARTMENU_SAVE = 4

# flag ids: badges 1-3, Pokedex and Pokemon menu, 12 lesson prizes, 6 trainers
FLAGS = ([0x820, 0x821, 0x822, 0x828, 0x829] + list(range(0x0AF, 0x0BB))
         + [0x500 + t for t in (89, 90, 102, 103, 104, 142)])


def poke_progress(e, sym):
    sb1 = e.u32(sym['gSaveBlock1Ptr'])
    flags = bytearray(e.read(sb1 + savefile.OFF_FLAGS, 0x120))
    for flag in FLAGS:
        flags[flag // 8] |= 1 << (flag % 8)
    e.write(sb1 + savefile.OFF_FLAGS, flags)

    # GRADES: 40 topics with different right/total counts, plus the last slot
    stats = bytearray(2 + 2 * savefile.TOPIC_SLOTS)
    stats[0] = 100
    for topic in list(range(40)) + [94]:
        total = 3 + topic % 17
        stats[2 + topic] = (total * (topic % 5 + 1)) // 5
        stats[2 + savefile.TOPIC_SLOTS + topic] = total
    e.write(sb1 + savefile.OFF_STATS, stats)

    # species quiz data: speed setting 2.3x, 10 species caught, 30 with counts
    quiz = bytearray(e.read(sb1 + savefile.OFF_QUIZ_V2, 174))
    quiz[1] = 13
    for species in (1, 4, 7, 10, 13, 16, 19, 21, 25, 133):
        quiz[2 + species // 8] |= 1 << (species % 8)
    for species in range(1, 31):
        quiz[22 + species] = 1 + species % 5
    e.write(sb1 + savefile.OFF_QUIZ_V2, quiz)

    # Johto: three species part way, one caught
    e.write(sb1 + 0x3D9C, bytes([0x21, 0x83, 0x00, 0x05]))


def wait_for_overworld(e, sym, frames=9000):
    for i in range(frames // 30):
        e.run(4, emu.A if i % 2 == 0 else emu.START)
        e.run(26)
        if (e.u32(sym['gMain'] + 4) & ~1) == sym['CB2_Overworld']:
            return True
    return False


def save_from_start_menu(e, sym):
    for _ in range(8):          # close whatever the button mashing opened
        e.press(emu.B, wait=40)
    e.run(120)
    e.press(emu.START, wait=40)
    count = e.u8(sym['sNumStartMenuItems'])
    order = e.read(sym['sStartMenuOrder'], count)
    if STARTMENU_SAVE not in order:
        raise RuntimeError(f'START menu did not open (items {list(order)})')
    for _ in range(count):
        if order[e.u8(sym['sStartMenuCursorPos'])] == STARTMENU_SAVE:
            break
        e.press(emu.DOWN, wait=20)
    before = e.read_save()
    for _ in range(40):         # SAVE, then YES to each question
        e.press(emu.A, wait=40)
        if e.read_save() != before:
            break
    e.run(600)                  # let the write finish
    for _ in range(4):
        e.press(emu.B, wait=40)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.normpath(os.path.join(here, '..', '..', '..'))
    parser = argparse.ArgumentParser()
    parser.add_argument('out')
    parser.add_argument('--rom', default=os.path.join(root, 'pokefirered.gba'))
    parser.add_argument('--elf', default=None)
    parser.add_argument('--screenshot', default=None)
    args = parser.parse_args()
    elf = args.elf or os.path.splitext(args.rom)[0] + '.elf'
    sym = emu.symbols(elf, ['gMain', 'CB2_Overworld', 'gSaveBlock1Ptr',
                            'sNumStartMenuItems', 'sStartMenuOrder', 'sStartMenuCursorPos'])
    e = emu.Emulator(args.rom)
    if not wait_for_overworld(e, sym):
        sys.exit('never reached the overworld from a new game')
    e.run(300)
    poke_progress(e, sym)
    save_from_start_menu(e, sym)
    if args.screenshot:
        e.screenshot(args.screenshot)
    raw = e.read_save()
    save = savefile.Save(raw)   # raises if the game did not write a valid save
    with open(args.out, 'wb') as f:
        f.write(raw)
    print(savefile.describe(save))


if __name__ == '__main__':
    main()
