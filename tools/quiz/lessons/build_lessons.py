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

HINT_CARD = 'PAD Move   L/R Level   SEL Recap   B Exit'
HINT_CARD_MORE = 'PAD Move  A More  L/R Level  SEL Recap  B Exit'
HINT_DETAIL = 'B Back'
HINT_CHECK = 'PAD Choose an answer   L Review   B Exit'
HINT_CHECK_PICKED = 'PAD Choose   A Confirm   L Review   B Exit'
HINT_RIGHT = 'A Finish lesson'
HINT_WRONG = 'A Try again   L Review the cards'
HINT_RECAP = 'SEL or B Back'

MAX_CHOICES = 4
NO_IMAGE = 0xFF
NO_ITEM = 0xFF
MAX_ITEMS = 16


def has_any_detail(c):
    """True if the card, or any entry inside it, carries a `detail:` card."""
    if c.get('detail'):
        return True

    def walk(v):
        if isinstance(v, dict):
            return any(k == 'detail' or walk(x) for k, x in v.items())
        if isinstance(v, list):
            return any(walk(x) for x in v)
        return False
    return any(walk(v) for k, v in c.items() if k not in ('right', 'wrong'))


def link_items(rects):
    """For each focus rect, pick the neighbour the D-pad moves to in each direction.

    Returns a list of (up, down, left, right) indices, NO_ITEM where the cursor
    should fall off the card (the viewer then turns the page).
    """
    def centre(r):
        return (r[0] + r[2]) / 2.0, (r[1] + r[3]) / 2.0

    def overlap(a0, a1, b0, b1):
        return min(a1, b1) - max(a0, b0) > 0

    out = []
    for i, a in enumerate(rects):
        ax, ay = centre(a)
        nav = []
        for d in ('up', 'down', 'left', 'right'):
            best, best_score = NO_ITEM, None
            for j, b in enumerate(rects):
                if j == i:
                    continue
                bx, by = centre(b)
                if d in ('up', 'down'):
                    primary = (by - ay) if d == 'down' else (ay - by)
                    cross = abs(bx - ax)
                    lined_up = overlap(a[0], a[2], b[0], b[2])
                    gap = (b[1] - a[3]) if d == 'down' else (a[1] - b[3])
                else:
                    primary = (bx - ax) if d == 'right' else (ax - bx)
                    cross = abs(by - ay)
                    lined_up = overlap(a[1], a[3], b[1], b[3])
                    gap = (b[0] - a[2]) if d == 'right' else (a[0] - b[2])
                if primary <= 2 or gap < -4:
                    continue    # not that way, or mostly on top of the current item
                if not lined_up and cross * 2 > primary:
                    continue    # too far off to the side to count as "that way"
                score = max(gap, 0) + primary * 0.01 + (0 if lined_up else 2 * cross)
                if best_score is None or score < best_score:
                    best, best_score = j, score
            nav.append(best)
        out.append(tuple(nav))
    return out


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
    images = []   # PIL images
    card_rows = []

    def add(card, reuse=True):
        """Store a rendered card, reusing an identical image if there is one."""
        img = card.img
        if reuse:
            data = img.tobytes()
            for idx, other in enumerate(images):
                if other.tobytes() == data:
                    return idx
        images.append(img)
        return len(images) - 1

    # Main deck first so image index == card index for the deck.
    pending = []
    for i, c in enumerate(main):
        level = LEVEL_IDS[c['level']]
        name = '%s card %d (%s)' % (lid, i + 1, c['type'])
        if c['type'] == 'check':
            opts = c.get('options')
            if not isinstance(opts, list) or not 2 <= len(opts) <= MAX_CHOICES:
                raise CardError('%s: options must be a list of 2 to %d answers' % (name, MAX_CHOICES))
            if not isinstance(c.get('answer'), int) or not 1 <= c['answer'] <= len(opts):
                raise CardError('%s: answer must be the number (1-%d) of the correct option' % (name, len(opts)))
            # Every state of the question must fit. Fall back to a small-font question if not.
            for qfont in ('n', 's'):
                try:
                    states = [cards.render(dict(c, _focus=k, _qfont=qfont), level, '%d/%d' % (i + 1, n),
                                           HINT_CHECK if k is None else HINT_CHECK_PICKED, name)
                              for k in [None] + list(range(len(opts)))]
                    break
                except CardError:
                    if qfont == 's':
                        raise
            c = dict(c, _states=states[1:])
            rendered = states[0]
        else:
            hints = HINT_CARD_MORE if has_any_detail(c) else HINT_CARD
            rendered = cards.render(c, level, '%d/%d' % (i + 1, n), hints, name)
        add(rendered, reuse=False)
        pending.append((i, c, level, rendered.items))
    for i, c, level, focus in pending:
        row = dict(image=i, level=level, type='LESSON_CARD_NORMAL', detail=NO_IMAGE, answer=0,
                   right=NO_IMAGE, wrong=NO_IMAGE, items=[], choices=[])
        name = '%s card %d' % (lid, i + 1)
        if len(focus) > MAX_ITEMS:
            raise CardError('%s: %d cursor stops on one card (max %d)' % (name, len(focus), MAX_ITEMS))
        # A cursor is only worth showing when there is something to move between or to open.
        if len(focus) >= 2 or any(f['detail'] for f in focus):
            links = link_items([f['rect'] for f in focus])
            for k, f in enumerate(focus):
                x0, y0, x1, y1 = f['rect']
                detail = NO_IMAGE
                if f['detail']:
                    detail = add(cards.render(f['detail'], level, '%d/%d' % (i + 1, n), HINT_DETAIL,
                                              '%s item %d detail' % (name, k + 1)))
                row['items'].append(dict(x=x0, y=y0, w=x1 - x0 + 1, h=y1 - y0 + 1, detail=detail,
                                         nav=links[k]))
        if c.get('detail'):
            row['detail'] = add(cards.render(c['detail'], level, '%d/%d' % (i + 1, n), HINT_DETAIL,
                                             name + ' detail'))
        if c['type'] == 'check':
            row['type'] = 'LESSON_CARD_CHECK'
            row['answer'] = c['answer'] - 1
            row['choices'] = [add(st) for st in c['_states']]
            row['items'] = []   # the check card draws its own highlight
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
    # Drop outputs left over from an earlier, longer build of this lesson.
    for old in glob.glob(os.path.join(out_dir, '*_tiles.bin')) + glob.glob(os.path.join(out_dir, '*_map.bin')) \
            + glob.glob(os.path.join(out_dir, 'preview', '*.png')):
        if int(os.path.basename(old)[:2]) >= len(images):
            os.remove(old)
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
        for ci, r in enumerate(L['cards']):
            if not r['items']:
                continue
            o.append('static const struct LessonItem sLesson_%s_Items%02d[] =' % (d, ci))
            o.append('{')
            for it in r['items']:
                o.append('    {.x = %d, .y = %d, .width = %d, .height = %d, .detailImage = %d, .nav = {%d, %d, %d, %d}},'
                         % ((it['x'], it['y'], it['w'], it['h'], it['detail']) + it['nav']))
            o.append('};')
            o.append('')
        o.append('static const struct LessonCard sLesson_%s_Cards[] =' % d)
        o.append('{')
        for ci, r in enumerate(L['cards']):
            items = 'sLesson_%s_Items%02d' % (d, ci) if r['items'] else 'NULL'
            choices = r['choices'] + [NO_IMAGE] * (MAX_CHOICES - len(r['choices']))
            o.append('    {.image = %d, .level = %d, .type = %s, .detailImage = %d, .answer = %d, .rightImage = %d, .wrongImage = %d, .numChoices = %d, .choiceImages = {%s}, .numItems = %d, .items = %s},'
                     % (r['image'], r['level'], r['type'], r['detail'], r['answer'], r['right'], r['wrong'],
                        len(r['choices']), ', '.join(str(x) for x in choices), len(r['items']), items))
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
