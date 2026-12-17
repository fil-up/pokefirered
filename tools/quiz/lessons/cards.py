"""Lesson card renderer.

Every lesson page is a pre-rendered 240x160 card drawn with the game's own
fonts and one shared 16-color palette. Cards are built from a small set of
templates (title, list, term, timeline, compare, calc, memo, check, result,
recap) so authors only write text, never pixels.

Text that does not fit raises CardError, so a bad lesson fails the build
instead of shipping a clipped card.
"""
from PIL import Image, ImageDraw
from gbafont import GameFont

W, H = 240, 160

# Shared palette. Index 0 is the paper colour (also the GBA backdrop).
PALETTE = [
    (248, 248, 240),  # 0 PAPER
    (48, 48, 64),     # 1 INK
    (128, 128, 144),  # 2 GRAY
    (208, 208, 216),  # 3 LGRAY
    (255, 255, 255),  # 4 WHITE
    (40, 48, 88),     # 5 NAVY
    (208, 56, 48),    # 6 RED
    (248, 200, 192),  # 7 LRED
    (48, 104, 200),   # 8 BLUE
    (184, 212, 248),  # 9 LBLUE
    (40, 144, 80),    # 10 GREEN
    (188, 232, 192),  # 11 LGREEN
    (224, 120, 32),   # 12 ORANGE
    (252, 232, 160),  # 13 LYELLOW
    (128, 80, 176),   # 14 PURPLE
    (220, 200, 240),  # 15 LPURPLE
]
(PAPER, INK, GRAY, LGRAY, WHITE, NAVY, RED, LRED, BLUE, LBLUE, GREEN, LGREEN,
 ORANGE, LYELLOW, PURPLE, LPURPLE) = range(16)

COLORS = {'ink': INK, 'gray': GRAY, 'white': WHITE, 'navy': NAVY, 'red': RED, 'blue': BLUE,
          'green': GREEN, 'orange': ORANGE, 'purple': PURPLE}

# The verb ladder. (tab label, accent colour, light tint)
LEVELS = [
    ('LIST', BLUE, LBLUE),
    ('DESC', GREEN, LGREEN),
    ('COMP', PURPLE, LPURPLE),
    ('CALC', ORANGE, LYELLOW),
    ('TRAP', RED, LRED),
    ('QUIZ', NAVY, LGRAY),
]
LEVEL_IDS = {'list': 0, 'describe': 1, 'compare': 2, 'calc': 3, 'trap': 4, 'quiz': 5}

BODY_TOP = 16
BODY_BOTTOM = 147   # last usable row of the body
MARGIN = 6


class CardError(Exception):
    pass


class Card:
    def __init__(self, name='card'):
        self.name = name
        self.img = Image.new('P', (W, H), PAPER)
        pal = []
        for c in PALETTE:
            pal += list(c)
        self.img.putpalette(pal + [0] * (768 - len(pal)))
        self.d = ImageDraw.Draw(self.img)
        self.fn = GameFont('normal')
        self.fs = GameFont('small')
        self.items = []   # focusable regions, in reading order: dict(rect=(x0, y0, x1, y1), detail=spec|None)

    # ---- focus items ----------------------------------------------------
    def item(self, x0, y0, x1, y1, src=None):
        """Register a region the D-pad cursor can land on. `src` is the YAML entry it came
        from. If that entry has a `detail:` card, A opens it while the region is focused."""
        detail = src.get('detail') if isinstance(src, dict) else None
        x0, y0 = max(0, x0), max(BODY_TOP - 2, y0)
        x1, y1 = min(W - 1, x1), min(BODY_BOTTOM, y1)
        self.items.append(dict(rect=(x0, y0, x1, y1), detail=detail))

    def more_mark(self, xr, cy):
        """Small A-button badge whose right edge is xr, centred on row cy: 'A shows more here'."""
        self.badge(xr - 11, cy - 6, 'A', GRAY)

    @staticmethod
    def entry_text(e, key='text'):
        """Bullets/steps/points may be plain strings or {text: ..., detail: {...}}."""
        return e[key] if isinstance(e, dict) else e

    @staticmethod
    def has_detail(e):
        return isinstance(e, dict) and bool(e.get('detail'))

    # ---- text -----------------------------------------------------------
    def font(self, f):
        return self.fn if f == 'n' else self.fs

    @staticmethod
    def _segments(text):
        """Split '*emphasis*' markup into (text, emphasised) runs."""
        out, emph = [], False
        for part in text.split('*'):
            if part:
                out.append((part, emph))
            emph = not emph
        return out

    @staticmethod
    def plain(text):
        return text.replace('*', '')

    def text_width(self, text, f='n'):
        return self.font(f).width(self.plain(text))

    def text(self, x, y, text, f='n', color=INK, accent=None, shadow=None):
        font = self.font(f)
        if shadow is None and f == 's':
            # The small font leans on its shadow pixels (m vs n, w vs u), so it always gets one.
            shadow = NAVY if color == WHITE else (GRAY if color in (LGRAY, LYELLOW) else LGRAY)
        for seg, emph in self._segments(text):
            x = font.draw(self.img, x, y, seg, accent if (emph and accent is not None) else color, shadow)
        return x

    def text_center(self, cx, y, text, f='n', color=INK, accent=None, shadow=None):
        w = self.text_width(text, f)
        self.text(cx - w // 2, y, text, f, color, accent, shadow)

    def text_right(self, xr, y, text, f='n', color=INK, accent=None):
        self.text(xr - self.text_width(text, f), y, text, f, color, accent)

    def wrap(self, text, width, f='n'):
        font = self.font(f)
        lines = []
        for para in text.split('\n'):
            cur = ''
            for word in para.split(' '):
                trial = word if not cur else cur + ' ' + word
                if font.width(self.plain(trial)) <= width:
                    cur = trial
                else:
                    if not cur:
                        raise CardError('%s: word too long for %dpx: %r' % (self.name, width, word))
                    lines.append(cur)
                    cur = word
            lines.append(cur)
        # keep emphasis balanced per line
        fixed, open_ = [], False
        for ln in lines:
            if open_:
                ln = '*' + ln
            if ln.count('*') % 2 == 1:
                ln += '*'
                open_ = True
            else:
                open_ = False
            fixed.append(ln)
        return fixed

    def block(self, x, y, width, text, f='n', color=INK, accent=None, max_y=BODY_BOTTOM, gap=0,
              center=False, max_lines=None):
        font = self.font(f)
        lines = self.wrap(text, width, f)
        if max_lines is not None and len(lines) > max_lines:
            raise CardError('%s: %d lines, max %d: %r' % (self.name, len(lines), max_lines, text))
        lh = font.line_height + gap
        for ln in lines:
            if y + font.bottom > max_y:
                raise CardError('%s: text overflows the card: %r' % (self.name, text))
            if center:
                self.text_center(x + width // 2, y, ln, f, color, accent)
            else:
                self.text(x, y, ln, f, color, accent)
            y += lh
        return y

    def vcenter(self, y0, y1, lines=1, f='s'):
        """y to draw `lines` lines of text so their ink is centred between rows y0..y1."""
        font = self.font(f)
        ink = (lines - 1) * font.line_height + (font.bottom - font.top)
        return y0 + ((y1 - y0 + 1) - ink) // 2 - font.top

    def big(self, cx, y, text, color=WHITE, shadow=None, scale=2):
        """Centered headline at 2x the normal font."""
        w = self.fn.width(text)
        tmp = Image.new('P', (w + 2, 16), 0)
        self.fn.draw(tmp, 0, 0, text, 1, 2 if shadow is not None else None)
        tmp = tmp.resize((tmp.width * scale, tmp.height * scale), Image.NEAREST)
        if tmp.width > W - 8:
            raise CardError('%s: headline too wide: %r' % (self.name, text))
        px, dst = tmp.load(), self.img.load()
        x0 = cx - tmp.width // 2
        for yy in range(tmp.height):
            for xx in range(tmp.width):
                v = px[xx, yy]
                if v == 1:
                    dst[x0 + xx, y + yy] = color
                elif v == 2:
                    dst[x0 + xx, y + yy] = shadow

    # ---- shapes ---------------------------------------------------------
    def rect(self, x0, y0, x1, y1, fill=None, outline=None):
        self.d.rectangle([x0, y0, x1, y1], fill=fill, outline=outline)

    def box(self, x0, y0, x1, y1, fill=WHITE, outline=INK):
        """Rounded box (1px corners knocked out)."""
        self.d.rectangle([x0, y0, x1, y1], fill=fill, outline=outline)
        for (cx, cy) in ((x0, y0), (x1, y0), (x0, y1), (x1, y1)):
            self.img.putpixel((cx, cy), PAPER)

    def hline(self, x0, x1, y, color=INK):
        self.d.line([x0, y, x1, y], fill=color)

    def vline(self, x, y0, y1, color=INK):
        self.d.line([x, y0, x, y1], fill=color)

    def arrow_right(self, x0, x1, y, color=INK):
        self.hline(x0, x1, y, color)
        for i in range(1, 4):
            self.vline(x1 - i, y - i, y + i, color)

    def badge(self, x, y, label, fill, color=WHITE):
        """12x12 round number badge."""
        self.d.ellipse([x, y, x + 11, y + 11], fill=fill)
        w = self.fs.width(label)
        self.text(x + 6 - w // 2, y - 1, label, 's', color)

    def tri(self, cx, cy, direction, color=INK, r=4):
        if direction == 'up':
            pts = [(cx, cy - r), (cx - r, cy + r - 1), (cx + r, cy + r - 1)]
        elif direction == 'down':
            pts = [(cx, cy + r), (cx - r, cy - r + 1), (cx + r, cy - r + 1)]
        elif direction == 'left':
            pts = [(cx - r, cy), (cx + r - 1, cy - r), (cx + r - 1, cy + r)]
        else:
            pts = [(cx + r, cy), (cx - r + 1, cy - r), (cx - r + 1, cy + r)]
        self.d.polygon(pts, fill=color)

    # ---- chrome ---------------------------------------------------------
    def chrome(self, level, counter, hints):
        """Top tab bar (ladder level + position) and bottom button hints."""
        self.rect(0, 0, W - 1, 13, fill=NAVY)
        x = 2
        for i, (label, col, _) in enumerate(LEVELS):
            w = 31
            if i == level:
                self.rect(x, 1, x + w - 1, 13, fill=PAPER)
                self.rect(x, 1, x + w - 1, 2, fill=col)
                self.text_center(x + w // 2, 2, label, 's', col)
            else:
                self.text_center(x + w // 2, 2, label, 's', LGRAY, shadow=GRAY)
            x += w + 1
        if counter:
            self.text(W - 4 - self.text_width(counter, 's'), 2, counter, 's', WHITE, shadow=GRAY)
        self.rect(0, 149, W - 1, H - 1, fill=WHITE)
        self.hline(0, W - 1, 148, GRAY)
        if hints:
            if self.text_width(hints, 's') > W - 4:
                raise CardError('%s: hint line too wide: %r' % (self.name, hints))
            self.text_center(W // 2, 147, hints, 's', GRAY, shadow=LGRAY)

    def heading(self, text, level, y=BODY_TOP + 2):
        col = LEVELS[level][1]
        self.rect(MARGIN, y + 1, MARGIN + 2, y + 12, fill=col)
        self.text(MARGIN + 6, y, text, 'n', INK)
        if self.text_width(text) > W - 2 * MARGIN - 6:
            raise CardError('%s: heading too wide: %r' % (self.name, text))
        return y + 16


# ---------------------------------------------------------------------------
# Templates. Each takes (card, spec dict, level index) and draws the body.
# ---------------------------------------------------------------------------

def t_title(c, s, level):
    c.rect(0, 14, W - 1, 70, fill=NAVY)
    c.text_center(W // 2, 16, s.get('kicker', ''), 's', LYELLOW, shadow=GRAY)
    c.big(W // 2, 30, s['title'], WHITE)
    c.text_center(W // 2, 56, s.get('subtitle', ''), 's', LGRAY, shadow=GRAY)
    y = 75
    c.text(MARGIN, y, s.get('lead', 'After this lesson you can:'), 's', GRAY)
    y += 12
    for goal in s['goals']:
        lv = LEVEL_IDS[goal['level']]
        label, col, _ = LEVELS[lv]
        c.rect(MARGIN, y + 1, MARGIN + 27, y + 10, fill=col)
        c.text_center(MARGIN + 14, y, label, 's', WHITE)
        c.block(MARGIN + 32, y, W - MARGIN - 38, goal['text'], 's', INK, max_lines=1)
        y += 12
    if y > BODY_BOTTOM + 1:
        raise CardError('%s: too many goals' % c.name)


def t_list(c, s, level):
    col, tint = LEVELS[level][1], LEVELS[level][2]
    y = c.heading(s['heading'], level)
    items = s['items']
    two_col = len(items) > 5
    rows = (len(items) + 1) // 2 if two_col else len(items)
    foot = 12 if s.get('footer') else 0
    avail = BODY_BOTTOM - y - foot
    rh = min(27, avail // rows)
    colw = (W - 2 * MARGIN - (6 if two_col else 0)) // (2 if two_col else 1)
    for i, it in enumerate(items):
        cx = MARGIN + (i // rows) * (colw + 6) if two_col else MARGIN
        cy = y + (i % rows if two_col else i) * rh
        c.box(cx, cy, cx + colw - 1, cy + rh - 3, fill=WHITE, outline=LGRAY)
        c.rect(cx + 1, cy + 1, cx + 15, cy + rh - 4, fill=tint)
        c.badge(cx + 2, cy + (rh - 3) // 2 - 6, str(i + 1), col)
        name = it['name']
        note = it.get('note')
        mark = 14 if c.has_detail(it) else 0
        c.item(cx - 1, cy - 1, cx + colw, cy + rh - 2, it)
        if mark:
            c.more_mark(cx + colw - 4, cy + (rh - 3) // 2)
        ny = c.vcenter(cy, cy + rh - 3, 1, 'n')
        if note and rh >= 27:
            c.text(cx + 19, cy, name, 'n', INK)
            c.block(cx + 19, cy + 10, colw - 22 - mark, note, 's', GRAY, max_lines=1)
        elif note:
            x2 = c.text(cx + 19, ny, name, 'n', INK)
            rest = colw - (x2 - cx) - 6 - mark
            if c.text_width(note, 's') > rest:
                raise CardError('%s: list note too long: %r' % (c.name, note))
            c.text(x2 + 5, c.vcenter(cy, cy + rh - 3, 1, 's') + 1, note, 's', GRAY)
        else:
            c.text(cx + 19, ny, name, 'n', INK)
        if c.text_width(name) > colw - 22 - mark:
            raise CardError('%s: list item too long: %r' % (c.name, name))
    if foot:
        c.block(MARGIN, BODY_BOTTOM - 12, W - 2 * MARGIN, s['footer'], 's', GRAY, accent=col,
                max_lines=1, center=True)


def _timeline(c, s, top, level, focus=False):
    """Axis with labelled points and lag brackets. Returns the y below it.
    With focus=True every point and span becomes a cursor stop."""
    col = LEVELS[level][1]
    pts = s['points']
    x0, x1 = 22, W - 22
    n = len(pts)
    xs = [x0 + (x1 - x0) * i // (n - 1) for i in range(n)]
    axis = top + 30
    c.hline(x0 - 10, x1 + 8, axis, INK)
    c.hline(x0 - 10, x1 + 8, axis + 1, INK)
    c.tri(x1 + 11, axis, 'right', INK, 4)
    pos = {}
    for i, p in enumerate(pts):
        x = xs[i]
        pos[p['id']] = x
        pc = COLORS.get(p.get('color', 'ink'), INK)
        hot = p.get('hot', False)
        c.d.ellipse([x - 4, axis - 4, x + 5, axis + 5], fill=pc if hot or 'color' in p else WHITE, outline=INK)
        # labels alternate between two rows so neighbours do not collide
        row = i % 2
        ly = top + (0 if row == 0 else 11)
        c.vline(x, ly + 12, axis - 5, LGRAY)
        c.text_center(x, ly, p['label'], 's', pc if 'color' in p else INK)
        if p.get('date'):
            c.text_center(x, axis + 7, p['date'], 's', GRAY)
        if focus:
            hw = max(c.text_width(p['label'], 's'), c.text_width(p.get('date', ''), 's'), 12) // 2 + 3
            c.item(x - hw, ly + 2, x + hw, axis + (19 if p.get('date') else 7), p)
    y = axis + (20 if any(p.get('date') for p in pts) else 8)
    for sp in s.get('spans', []):
        a, b = pos[sp['from']], pos[sp['to']]
        sc = COLORS.get(sp.get('color', ''), col)
        c.hline(a, b, y + 5, sc)
        c.hline(a, b, y + 6, sc)
        c.vline(a, y + 1, y + 10, sc)
        c.vline(b, y + 1, y + 10, sc)
        label = sp['label']
        lw = c.text_width(label, 's') + 6
        mid = (a + b) // 2
        if lw <= b - a - 4:
            c.rect(mid - lw // 2, y, mid + lw // 2, y + 11, fill=PAPER)
            c.text_center(mid, y, label, 's', sc)
            x_lo, x_hi = a, b
        else:
            lx = b + 4 if b + 4 + lw < W else a - lw - 2
            c.text(lx, y, label, 's', sc)
            x_lo, x_hi = min(a, lx), max(b, lx + lw)
        if focus:
            c.item(x_lo - 3, y, x_hi + 3, y + 11, sp)
        y += 12
    return y


def t_timeline(c, s, level):
    y = c.heading(s['heading'], level)
    y = _timeline(c, s, y + 2, level, focus=True)
    if s.get('caption'):
        lines = c.wrap(s['caption'], W - 2 * MARGIN, 's')
        cy = max(y + 2, BODY_BOTTOM - len(lines) * 11 - 1)
        c.block(MARGIN, cy, W - 2 * MARGIN, s['caption'], 's', INK, accent=LEVELS[level][1])
        c.item(MARGIN - 3, cy + 2, W - MARGIN + 2, cy + len(lines) * 11 + 2)


def t_term(c, s, level):
    col, tint = LEVELS[level][1], LEVELS[level][2]
    y = c.heading(s['heading'], level)
    if s.get('tag'):
        tw = c.text_width(s['tag'], 's') + 8
        c.rect(W - MARGIN - tw, BODY_TOP + 3, W - MARGIN - 1, BODY_TOP + 13, fill=tint)
        c.text(W - MARGIN - tw + 4, BODY_TOP + 2, s['tag'], 's', col)
    if s.get('timeline'):
        y = _timeline(c, s['timeline'], y, level) + 2
    y0 = y
    y = c.block(MARGIN, y, W - 2 * MARGIN, s['body'], 'n', INK, accent=col)
    c.item(MARGIN - 3, y0, W - MARGIN + 2, y)
    for b in s.get('bullets', []):
        mark = 14 if c.has_detail(b) else 0
        c.rect(MARGIN + 2, y + 5, MARGIN + 4, y + 7, fill=col)
        y0 = y
        y = c.block(MARGIN + 9, y, W - 2 * MARGIN - 9 - mark, c.entry_text(b), 's', INK, accent=col)
        c.item(MARGIN - 3, y0 + 2, W - MARGIN + 2, y + 2, b)
        if mark:
            c.more_mark(W - MARGIN, (y0 + y) // 2 + 3)
    if s.get('example'):
        lines = c.wrap(s['example'], W - 2 * MARGIN - 34, 's')
        bh = len(lines) * 11 + 4
        by = BODY_BOTTOM - bh
        if by < y:
            raise CardError('%s: example box overlaps the body text' % c.name)
        c.box(MARGIN, by, W - MARGIN - 1, by + bh - 1, fill=tint, outline=col)
        c.text(MARGIN + 4, by + 1, 'e.g.', 's', col)
        c.block(MARGIN + 28, by + 1, W - 2 * MARGIN - 34, s['example'], 's', INK)
        c.item(MARGIN - 2, by - 2, W - MARGIN + 1, by + bh + 1)


def t_compare(c, s, level):
    col = LEVELS[level][1]
    y = c.heading(s['heading'], level)
    key_h = 0
    if s.get('key'):
        key_lines = c.wrap('Key: ' + s['key'], W - 2 * MARGIN - 8, 's')
        key_h = len(key_lines) * 11 + 5
    bottom = BODY_BOTTOM - key_h
    half = (W - 2 * MARGIN - 4) // 2
    for i, (side, sc, st) in enumerate(((s['left'], BLUE, LBLUE), (s['right'], ORANGE, LYELLOW))):
        x = MARGIN + i * (half + 4)
        c.box(x, y, x + half - 1, bottom - 2, fill=WHITE, outline=sc)
        c.rect(x + 1, y + 1, x + half - 2, y + 14, fill=sc)
        c.text_center(x + half // 2, y + 1, side['title'], 'n', WHITE)
        if c.text_width(side['title']) > half - 4:
            raise CardError('%s: compare title too long: %r' % (c.name, side['title']))
        yy = y + 17
        for p in side['points']:
            mark = 13 if c.has_detail(p) else 0
            c.rect(x + 4, yy + 5, x + 6, yy + 7, fill=sc)
            y0 = yy
            yy = c.block(x + 10, yy, half - 14 - mark, c.entry_text(p), 's', INK, accent=sc, max_y=bottom - 4) + 1
            c.item(x + 1, y0 + 2, x + half - 2, yy + 1, p)
            if mark:
                c.more_mark(x + half - 3, (y0 + yy) // 2 + 3)
    if key_h:
        c.rect(MARGIN, bottom, W - MARGIN - 1, BODY_BOTTOM, fill=LEVELS[level][2])
        c.block(MARGIN + 4, bottom + 2, W - 2 * MARGIN - 8, 'Key: ' + s['key'], 's', INK, accent=col)
        c.item(MARGIN - 2, bottom - 1, W - MARGIN + 1, BODY_BOTTOM)


def _table(c, t, x, y, width, level):
    col, tint = LEVELS[level][1], LEVELS[level][2]
    cols, rows = t['cols'], t['rows']
    n = len(cols)
    weights = t.get('widths', [1] * n)
    tot = float(sum(weights))
    xs = [x]
    for wgt in weights:
        xs.append(xs[-1] + int(round(width * wgt / tot)))
    xs[-1] = x + width
    rh = 12
    c.rect(x, y, x + width, y + rh, fill=col)
    for i, h in enumerate(cols):
        c.text_center((xs[i] + xs[i + 1]) // 2, y, str(h), 's', WHITE)
    yy = y + rh
    for r, row in enumerate(rows):
        if r % 2 == 1:
            c.rect(x, yy + 1, x + width, yy + rh, fill=tint)
        for i, cell in enumerate(row):
            cell = str(cell)
            if c.text_width(cell, 's') > xs[i + 1] - xs[i] - 2:
                raise CardError('%s: table cell too wide: %r' % (c.name, cell))
            if i == 0 and t.get('first_left', True):
                c.text(xs[i] + 3, yy, cell, 's', INK, accent=col)
            else:
                c.text_center((xs[i] + xs[i + 1]) // 2, yy, cell, 's', INK, accent=col)
        yy += rh
    c.rect(x, y, x + width, yy, outline=col)
    return yy + 3


def t_calc(c, s, level):
    col, tint = LEVELS[level][1], LEVELS[level][2]
    y = c.heading(s['heading'], level)
    if s.get('intro'):
        y = c.block(MARGIN, y - 1, W - 2 * MARGIN, s['intro'], 's', INK, accent=col) + 2
    if s.get('table'):
        y0 = y
        y = _table(c, s['table'], MARGIN, y, W - 2 * MARGIN - 1, level)
        c.item(MARGIN - 2, y0 - 2, W - MARGIN + 1, y - 2)
    for i, step in enumerate(s.get('steps', [])):
        mark = 14 if c.has_detail(step) else 0
        c.badge(MARGIN, y, str(i + 1), col)
        y0 = y
        y = c.block(MARGIN + 16, y - 1, W - 2 * MARGIN - 16 - mark, c.entry_text(step), 's', INK, accent=col) + 2
        c.item(MARGIN - 3, y0, W - MARGIN + 2, y - 1, step)
        if mark:
            c.more_mark(W - MARGIN, (y0 + y) // 2)
    if s.get('result'):
        lines = c.wrap(s['result'], W - 2 * MARGIN - 8, 'n')
        bh = len(lines) * 14 + 3
        by = BODY_BOTTOM - bh
        if by < y - 1:
            raise CardError('%s: result box overlaps the steps' % c.name)
        c.box(MARGIN, by, W - MARGIN - 1, by + bh, fill=tint, outline=col)
        c.block(MARGIN + 4, by + 1, W - 2 * MARGIN - 8, s['result'], 'n', INK, accent=col, center=True,
                max_y=by + bh)
        c.item(MARGIN - 2, by - 2, W - MARGIN + 1, by + bh + 2)


def t_memo(c, s, level):
    y = c.heading(s['heading'], level)
    lines = c.wrap(s['quote'], W - 2 * MARGIN - 20, 'n')
    mh = len(lines) * 14 + 14
    c.rect(MARGIN + 3, y + 3, W - MARGIN - 1, y + mh + 2, fill=LGRAY)           # drop shadow
    c.rect(MARGIN, y, W - MARGIN - 4, y + mh, fill=LYELLOW, outline=ORANGE)
    c.text(MARGIN + 5, y + 1, s.get('from', 'ACTUARIAL MEMO'), 's', ORANGE)
    c.hline(MARGIN + 4, W - MARGIN - 8, y + 12, ORANGE)
    c.block(MARGIN + 8, y + 13, W - 2 * MARGIN - 20, s['quote'], 'n', INK, max_y=y + mh)
    c.item(MARGIN - 2, y - 2, W - MARGIN + 1, y + mh + 3)
    y += mh + 4
    for label, text, col, tint in (('FLAW', s['flaw'], RED, LRED), ('FIX', s['fix'], GREEN, LGREEN)):
        lw = 30
        tl = c.wrap(text, W - 2 * MARGIN - lw - 6, 's')
        bh = len(tl) * 11 + 3
        if y + bh > BODY_BOTTOM + 1:
            raise CardError('%s: memo card overflows' % c.name)
        c.rect(MARGIN, y, W - MARGIN - 1, y + bh, fill=tint)
        c.rect(MARGIN, y, MARGIN + lw - 1, y + bh, fill=col)
        c.text_center(MARGIN + lw // 2, c.vcenter(y, y + bh, 1, 's'), label, 's', WHITE)
        c.block(MARGIN + lw + 4, y + 1, W - 2 * MARGIN - lw - 6, text, 's', INK, accent=col, max_y=y + bh)
        c.item(MARGIN - 2, y - 1, W - MARGIN + 1, y + bh + 1)
        y += bh + 2


def _clip_lines(c, text, width, max_lines, f='s'):
    """Wrap text and keep at most max_lines, ending in an ellipsis if some was cut."""
    lines = c.wrap(text, width, f)
    if len(lines) <= max_lines:
        return lines
    lines = lines[:max_lines]
    last = c.plain(lines[-1])
    while last and c.text_width(last.rstrip() + '\u2026', f) > width:
        last = last[:-1]
    lines[-1] = last.rstrip() + '\u2026'
    return lines


def t_check(c, s, level):
    """The lesson's check question: a list of 2-4 answers.

    Drawn once per state. s['_focus'] is None before the player has picked
    anything, otherwise the index of the highlighted answer. The highlighted
    answer always shows its full text and takes whatever height that needs;
    the others shrink to make room and are cut short with an ellipsis.
    """
    opts = s['options']
    n = len(opts)
    focus = s.get('_focus')
    qf = s.get('_qfont', 'n')
    y = c.block(MARGIN, BODY_TOP + 1, W - 2 * MARGIN, s['question'], qf, INK, accent=NAVY,
                max_lines=3 if qf == 'n' else 4)
    top = y + 3
    gap = 2
    avail = BODY_BOTTOM - top + 1 - gap * (n - 1)
    tx = MARGIN + 19
    tw = W - MARGIN - 5 - tx
    even = avail // n
    min_h = 12   # one line of small text, drawn without a box when this tight
    if even < min_h:
        raise CardError('%s: check question leaves no room for %d answers' % (c.name, n))
    heights = [even] * n
    if focus is not None:
        need = len(c.wrap(opts[focus], tw, 's')) * 11 + 7
        if need > even:
            rest = (avail - need) // (n - 1)
            if rest < min_h:
                raise CardError('%s: answer %d is too long to show in full: %r' % (c.name, focus + 1, opts[focus]))
            heights = [rest] * n
            heights[focus] = need
    yy = top
    for i, opt in enumerate(opts):
        h = heights[i]
        on = (i == focus)
        if on:
            c.box(MARGIN, yy, W - MARGIN - 1, yy + h - 1, fill=WHITE, outline=NAVY)
            c.rect(MARGIN + 1, yy + 1, W - MARGIN - 2, yy + h - 2, outline=NAVY)
            c.rect(MARGIN + 2, yy + 2, MARGIN + 16, yy + h - 3, fill=LBLUE)
            lines = c.wrap(opt, tw, 's')
        else:
            if h >= 14:
                c.box(MARGIN, yy, W - MARGIN - 1, yy + h - 1, fill=PAPER, outline=LGRAY)
            else:
                c.hline(MARGIN + 18, W - MARGIN - 1, yy + h - 1, LGRAY)
            lines = _clip_lines(c, opt, tw, max(1, (h - 4) // 11), 's')
        c.badge(MARGIN + 3, yy + (h - 12) // 2, str(i + 1), NAVY if on else GRAY)
        ty = c.vcenter(yy, yy + h - 1, len(lines), 's')
        for ln in lines:
            c.text(tx, ty, ln, 's', INK, accent=NAVY)
            ty += 11
        yy += h + gap


def t_result(c, s, level):
    right = s['verdict'] == 'right'
    col, tint = (GREEN, LGREEN) if right else (RED, LRED)
    c.rect(0, 14, W - 1, 44, fill=col)
    c.big(W // 2, 15, s.get('title', 'Correct!' if right else 'Not quite'), WHITE)
    y = c.block(MARGIN, 48, W - 2 * MARGIN, s['body'], 'n' if len(s['body']) < 90 else 's', INK, accent=col)
    if s.get('exam_answer'):
        lines = c.wrap(s['exam_answer'], W - 2 * MARGIN - 8, 's')
        bh = len(lines) * 11 + 15
        by = BODY_BOTTOM - bh
        if by < y:
            raise CardError('%s: exam answer overlaps the body' % c.name)
        c.box(MARGIN, by, W - MARGIN - 1, by + bh, fill=tint, outline=col)
        c.text(MARGIN + 4, by + 1, 'EXAM ANSWER', 's', col)
        c.block(MARGIN + 4, by + 12, W - 2 * MARGIN - 8, s['exam_answer'], 's', INK, max_y=by + bh)


def t_recap(c, s, level):
    c.rect(0, 14, W - 1, 30, fill=NAVY)
    c.text_center(W // 2, 15, s.get('heading', 'Recap'), 'n', WHITE)
    y = 33
    for b in s['bullets']:
        lv = LEVEL_IDS[b['level']]
        label, col, _ = LEVELS[lv]
        c.rect(MARGIN, y + 1, MARGIN + 27, y + 10, fill=col)
        c.text_center(MARGIN + 14, y, label, 's', WHITE)
        y = c.block(MARGIN + 32, y, W - 2 * MARGIN - 32, b['text'], 's', INK, accent=col) + 2


TEMPLATES = {
    'title': t_title, 'list': t_list, 'timeline': t_timeline, 'term': t_term, 'compare': t_compare,
    'calc': t_calc, 'memo': t_memo, 'check': t_check, 'result': t_result, 'recap': t_recap,
}


def render(spec, level, counter, hints, name='card'):
    c = Card(name)
    c.chrome(level, counter, hints)
    kind = spec['type']
    if kind not in TEMPLATES:
        raise CardError('%s: unknown card type %r' % (name, kind))
    TEMPLATES[kind](c, spec, level)
    return c
