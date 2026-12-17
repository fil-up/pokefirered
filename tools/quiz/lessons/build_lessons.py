#!/usr/bin/env python3
"""Build lesson cards for the in-game lesson viewer.

    python3 tools/quiz/lessons/build_lessons.py

Reads   tools/quiz/lessons/content/*.yaml
Writes  graphics/lessons/<id>/NN_tiles.bin   4bpp tiles (deduplicated)
        graphics/lessons/<id>/NN_map.bin     30x20 tilemap
        graphics/lessons/<id>/preview/NN.png what the card looks like
        graphics/lessons/cards.pal           shared 16-colour palette
        src/data/lessons_gen.h               card tables for lesson_viewer.c
        include/constants/lessons.h          LESSON_* ids for scripts

Run it after editing lesson content, then run make. Needs Pillow and PyYAML.
"""
import glob
import os
import sys

import yaml

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cards  # noqa: E402
from cards import CardError, LEVEL_IDS  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
MAX_TILES = 600

HINT_CARD = 'PAD Card   L/R Level   SEL Recap   B Exit'
HINT_CARD_MORE = 'PAD Card  L/R Level  A More  SEL Recap  B Exit'
HINT_DETAIL = 'B Back'
HINT_CHECK = 'D-PAD Pick your answer   L Review   B Exit'
HINT_RIGHT = 'A Finish lesson'
HINT_WRONG = 'A Try again   L Review the cards'
HINT_RECAP = 'SEL or B Back'

DIR_IDS = {'up': 0, 'left': 1, 'right': 2, 'down': 3}
NO_IMAGE = 0xFF


def to_tiles(img, name):
    """Split a 240x160 'P' image into deduplicated 4bpp tiles (with flips) and a tilemap."""
    px = img.load()
    tiles, lookup, tilemap = [], {}, []

    def variants(t):
        rows = [t[r * 8:(r + 1) * 8] for r in range(8)]
        h = tuple(v for row in rows for v in row[::-1])
        v = tuple(v for row in rows[::-1] for v in row)
        hv = tuple(v2 for row in rows[::-1] for v2 in row[::-1])
        return ((t, 0), (h, 0x400), (v, 0x800), (hv, 0xC00))

    for ty in range(20):
        for tx in range(30):
            t = tuple(px[tx * 8 + x, ty * 8 + y] for y in range(8) for x in range(8))
            if max(t) > 15:
                raise CardError('%s: colour index above 15' % name)
            entry = None
            for var, flag in variants(t):
                if var in lookup:
                    entry = lookup[var] | flag
                    break
            if entry is None:
                lookup[t] = len(tiles)
                entry = len(tiles)
                tiles.append(t)
            tilemap.append(entry)
    if len(tiles) > MAX_TILES:
        raise CardError('%s: %d unique tiles (max %d)' % (name, len(tiles), MAX_TILES))
    tile_bytes = bytearray()
    for t in tiles:
        for i in range(0, 64, 2):
            tile_bytes.append(t[i] | (t[i + 1] << 4))
    map_bytes = bytearray()
    for e in tilemap:
        map_bytes += bytes((e & 0xFF, e >> 8))
    return bytes(tile_bytes), bytes(map_bytes), len(tiles)


def write_if_changed(path, data):
    mode = 'rb' if isinstance(data, bytes) else 'r'
    if os.path.exists(path):
        with open(path, mode) as f:
            if f.read() == data:
                return
    with open(path, 'wb' if isinstance(data, bytes) else 'w') as f:
        f.write(data)


def build_lesson(spec):
    lid = spec['id']
    out_dir = os.path.join(ROOT, 'graphics', 'lessons', lid.lower())
    os.makedirs(os.path.join(out_dir, 'preview'), exist_ok=True)
    main = spec['cards']
    n = len(main)
    images = []   # (name, PIL image)
    card_rows = []

    def add(img):
        images.append(img)
        return len(images) - 1

    # Main deck first so image index == card index for the deck.
    pending = []
    for i, c in enumerate(main):
        level = LEVEL_IDS[c['level']]
        name = '%s card %d (%s)' % (lid, i + 1, c['type'])
        if c['type'] == 'check':
            hints = HINT_CHECK
        elif c.get('detail'):
            hints = HINT_CARD_MORE
        else:
            hints = HINT_CARD
        add(cards.render(c, level, '%d/%d' % (i + 1, n), hints, name))
        pending.append((i, c, level))
    for i, c, level in pending:
        row = dict(image=i, level=level, type='LESSON_CARD_NORMAL', detail=NO_IMAGE, answer=0,
                   right=NO_IMAGE, wrong=NO_IMAGE)
        name = '%s card %d' % (lid, i + 1)
        if c.get('detail'):
            row['detail'] = add(cards.render(c['detail'], level, '%d/%d' % (i + 1, n), HINT_DETAIL,
                                             name + ' detail'))
        if c['type'] == 'check':
            row['type'] = 'LESSON_CARD_CHECK'
            row['answer'] = DIR_IDS[c['answer']]
            r = dict(c['right'], type='result', verdict='right')
            w = dict(c['wrong'], type='result', verdict='wrong')
            row['right'] = add(cards.render(r, level, '', HINT_RIGHT, name + ' right'))
            row['wrong'] = add(cards.render(w, level, '', HINT_WRONG, name + ' wrong'))
        card_rows.append(row)
    recap = NO_IMAGE
    if spec.get('recap'):
        recap = add(cards.render(spec['recap'], -1, '', HINT_RECAP, lid + ' recap'))
    if len(images) >= NO_IMAGE:
        raise CardError('%s: too many images' % lid)

    stats = []
    for idx, img in enumerate(images):
        tiles, tmap, count = to_tiles(img, '%s image %d' % (lid, idx))
        write_if_changed(os.path.join(out_dir, '%02d_tiles.bin' % idx), tiles)
        write_if_changed(os.path.join(out_dir, '%02d_map.bin' % idx), tmap)
        img.save(os.path.join(out_dir, 'preview', '%02d.png' % idx))
        stats.append(count)
    return dict(spec=spec, dir=lid.lower(), images=len(images), cards=card_rows, recap=recap, stats=stats)


def gen_c(lessons):
    o = ['// Generated by tools/quiz/lessons/build_lessons.py. Do not edit by hand.', '']
    for L in lessons:
        d = L['dir']
        for i in range(L['images']):
            o.append('static const u32 sLesson_%s_Tiles%02d[] = INCBIN_U32("graphics/lessons/%s/%02d_tiles.bin.lz");' % (d, i, d, i))
            o.append('static const u32 sLesson_%s_Map%02d[] = INCBIN_U32("graphics/lessons/%s/%02d_map.bin.lz");' % (d, i, d, i))
        o.append('')
        o.append('static const struct LessonImage sLesson_%s_Images[] =' % d)
        o.append('{')
        for i in range(L['images']):
            o.append('    {sLesson_%s_Tiles%02d, sLesson_%s_Map%02d},' % (d, i, d, i))
        o.append('};')
        o.append('')
        o.append('static const struct LessonCard sLesson_%s_Cards[] =' % d)
        o.append('{')
        for r in L['cards']:
            o.append('    {.image = %d, .level = %d, .type = %s, .detailImage = %d, .answer = %d, .rightImage = %d, .wrongImage = %d},'
                     % (r['image'], r['level'], r['type'], r['detail'], r['answer'], r['right'], r['wrong']))
        o.append('};')
        o.append('')
    o.append('static const struct Lesson sLessons[LESSON_COUNT] =')
    o.append('{')
    for L in lessons:
        d = L['dir']
        o.append('    [%s] = {' % L['spec']['const'])
        o.append('        .images = sLesson_%s_Images,' % d)
        o.append('        .cards = sLesson_%s_Cards,' % d)
        o.append('        .numCards = ARRAY_COUNT(sLesson_%s_Cards),' % d)
        o.append('        .recapImage = %d,' % L['recap'])
        o.append('    },')
    o.append('};')
    o.append('')
    return '\n'.join(o)


def gen_constants(lessons):
    o = ['#ifndef GUARD_CONSTANTS_LESSONS_H', '#define GUARD_CONSTANTS_LESSONS_H', '',
         '// Generated by tools/quiz/lessons/build_lessons.py. Do not edit by hand.',
         '// Lesson ids for the showlesson script macro / ShowLesson special.', '']
    for i, L in enumerate(lessons):
        s = L['spec']
        o.append('#define %-32s %d  // %s: %s (%s)' % (s['const'], i, s['id'], s['name'], s.get('source', '')))
    o.append('#define %-32s %d' % ('LESSON_COUNT', len(lessons)))
    o += ['', '#endif // GUARD_CONSTANTS_LESSONS_H', '']
    return '\n'.join(o)


def gen_pal():
    o = ['JASC-PAL', '0100', '16']
    for r, g, b in cards.PALETTE:
        o.append('%d %d %d' % (r, g, b))
    return '\r\n'.join(o) + '\r\n'


def main():
    files = sorted(glob.glob(os.path.join(HERE, 'content', '*.yaml')))
    if not files:
        sys.exit('no lesson files found')
    lessons = []
    try:
        for f in files:
            with open(f, encoding='utf-8') as fh:
                spec = yaml.safe_load(fh)
            lessons.append(build_lesson(spec))
    except CardError as e:
        sys.exit('LESSON ERROR: %s' % e)
    ids = [L['spec']['const'] for L in lessons]
    if len(set(ids)) != len(ids):
        sys.exit('LESSON ERROR: duplicate lesson const')
    os.makedirs(os.path.join(ROOT, 'src', 'data'), exist_ok=True)
    write_if_changed(os.path.join(ROOT, 'graphics', 'lessons', 'cards.pal'), gen_pal())
    write_if_changed(os.path.join(ROOT, 'src', 'data', 'lessons_gen.h'), gen_c(lessons))
    write_if_changed(os.path.join(ROOT, 'include', 'constants', 'lessons.h'), gen_constants(lessons))
    for L in lessons:
        s = L['spec']
        print('%s  %-22s %2d cards, %2d images, tiles/image: max %d avg %d'
              % (s['id'], s['name'], len(L['cards']), L['images'], max(L['stats']),
                 sum(L['stats']) // len(L['stats'])))


if __name__ == '__main__':
    main()
