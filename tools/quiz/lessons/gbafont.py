"""Render text with the game's own FireRed fonts (for pre-rendered lesson cards).

Reads the glyph sheets in graphics/fonts/*.png, the width tables in src/text.c
and charmap.txt, so cards match the in-game text exactly.
"""
import os
import re
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))

# Characters the game's charmap has no glyph for. Drawn by hand, 1 = ink.
# Each entry: (width, rows top-down). Designed for the NORMAL font (cap height 9, baseline row 11).
_EXTRA_NORMAL = {
    '$': (6, ["  #  ", " ####", "# #  ", "# #  ", " ### ", "  # #", "  # #", "#### ", "  #  "]),
    '*': (6, ["     ", "  #  ", "# # #", " ### ", "# # #", "  #  "]),
    '#': (7, ["      ", " #  # ", "######", " #  # ", " #  # ", "######", " #  # "]),
    '[': (4, ["###", "#  ", "#  ", "#  ", "#  ", "#  ", "#  ", "#  ", "###"]),
    ']': (4, ["###", "  #", "  #", "  #", "  #", "  #", "  #", "  #", "###"]),
    '|': (3, [" #", " #", " #", " #", " #", " #", " #", " #", " #"]),
    '_': (6, ["", "", "", "", "", "", "", "", "#####"]),
    '~': (7, ["", "", "", " ##  #", "#  ## "]),
}
_EXTRA_SMALL = {
    '$': (6, ["  #  ", " ####", "# #  ", " ### ", "  # #", "#### ", "  #  "]),
    '*': (6, ["  #  ", "# # #", " ### ", "# # #", "  #  "]),
    '#': (6, [" # # ", "#####", " # # ", "#####", " # # "]),
    '[': (3, ["##", "# ", "# ", "# ", "# ", "# ", "##"]),
    ']': (3, ["##", " #", " #", " #", " #", " #", "##"]),
    '|': (2, ["#", "#", "#", "#", "#", "#", "#"]),
    '_': (5, ["", "", "", "", "", "", "####"]),
    '~': (6, ["", "", " #  #", "# ## "]),
    # The stock small font squeezes m/w/M/W into 4 pixels and leans on a dark shadow to tell
    # them from n/u/H. On light cards that reads as "clain" for "claim", so widen them by one.
    'm': (6, ["", "", "", "#### ", "# # #", "# # #", "# # #", "# # #"]),
    'w': (6, ["", "", "", "#   #", "# # #", "# # #", "# # #", " # # "]),
    'M': (6, ["", "#   #", "## ##", "# # #", "# # #", "#   #", "#   #", "#   #"]),
    'W': (6, ["", "#   #", "#   #", "#   #", "# # #", "# # #", "## ##", "#   #"]),
    # The stock small 4 has a closed top and reads as an A or a 0.
    '4': (5, ["", "#  #", "#  #", "#  #", "####", "   #", "   #", "   #"]),
}


def _charmap():
    cm = {}
    with open(os.path.join(ROOT, 'charmap.txt'), encoding='utf-8') as f:
        for line in f:
            m = re.match(r"^'(\\?.)'\s*=\s*([0-9A-F]{2})\s*(?:@.*)?$", line.strip())
            if m:
                ch = m.group(1)
                if ch.startswith('\\'):
                    ch = ch[1:]
                cm.setdefault(ch, int(m.group(2), 16))
    cm.pop('$', None)  # 0xFF is the string terminator, not a glyph
    # Plain ASCII quotes are not in the charmap. Use the game's curly ones.
    if '"' not in cm and '\u201d' in cm:
        cm['"'] = cm['\u201d']
    if "'" not in cm and '\u2019' in cm:
        cm["'"] = cm['\u2019']
    return cm


def _widths(table):
    src = open(os.path.join(ROOT, 'src', 'text.c'), encoding='utf-8').read()
    m = re.search(r'%s\[\]\s*=\s*\{(.*?)\};' % table, src, re.S)
    return [int(x) for x in re.findall(r'\d+', m.group(1))]


class GameFont:
    """size: 'normal' (FONT_NORMAL, 16px cell) or 'small' (FONT_SMALL, 8x16 cell)."""

    def __init__(self, size='normal'):
        self.size = size
        self.cm = _charmap()
        if size == 'normal':
            self.sheet = Image.open(os.path.join(ROOT, 'graphics/fonts/latin_normal.png')).convert('P')
            self.widths = _widths('sFontNormalLatinGlyphWidths')
            self.line_height = 14
            self.top, self.bottom = 1, 13
            self.extra = _EXTRA_NORMAL
            self.extra_top = 2
        else:
            self.sheet = Image.open(os.path.join(ROOT, 'graphics/fonts/latin_small.png')).convert('P')
            self.widths = _widths('sFontSmallLatinGlyphWidths')
            self.line_height = 11
            self.top, self.bottom = 4, 12
            self.extra = _EXTRA_SMALL
            self.extra_top = 3
        self.px = self.sheet.load()

    def _cell(self, code):
        if self.size == 'normal':
            return (code % 16) * 16, (code // 16) * 16
        # small: two 8x16 glyphs share each 16x16 cell. Even glyph = top band, odd = bottom band.
        # Within a band the glyph's top 8 rows are the left tile and its bottom 8 rows the right tile.
        cell = code // 2
        return (cell % 16) * 16, (cell // 16) * 16 + (code % 2) * 8

    def char_width(self, ch):
        if ch in self.extra:
            return self.extra[ch][0]
        code = self.cm.get(ch)
        if code is None:
            code = self.cm['?']
        return self.widths[code]

    def width(self, text):
        return sum(self.char_width(c) for c in text)

    def draw(self, img, x, y, text, ink, shadow=None):
        """Draw text on a PIL 'P' or 'RGB' image. ink/shadow are colors valid for img."""
        dst = img.load()
        W, H = img.size
        for ch in text:
            if ch in self.extra:
                w, rows = self.extra[ch]
                for r, row in enumerate(rows):
                    for c, v in enumerate(row):
                        if v == '#':
                            px_, py_ = x + c, y + self.extra_top + r
                            if shadow is not None and px_ + 1 < W and py_ + 1 < H:
                                if dst[px_ + 1, py_ + 1] != ink:
                                    dst[px_ + 1, py_ + 1] = shadow
                            if 0 <= px_ < W and 0 <= py_ < H:
                                dst[px_, py_] = ink
                x += w
                continue
            code = self.cm.get(ch, self.cm['?'])
            gx, gy = self._cell(code)
            w = self.widths[code]
            cw = 16 if self.size == 'normal' else 8
            for r in range(16):
                for c in range(cw):
                    if self.size == 'normal':
                        v = self.px[gx + c, gy + r]
                    elif r < 8:
                        v = self.px[gx + c, gy + r]
                    else:
                        v = self.px[gx + 8 + c, gy + r - 8]
                    px_, py_ = x + c, y + r
                    if not (0 <= px_ < W and 0 <= py_ < H):
                        continue
                    if v == 1:
                        dst[px_, py_] = ink
                    elif v == 2 and shadow is not None:
                        dst[px_, py_] = shadow
            x += w
        return x

    def wrap(self, text, max_width):
        lines = []
        for para in text.split('\n'):
            cur = ''
            for word in para.split(' '):
                trial = word if not cur else cur + ' ' + word
                if self.width(trial) <= max_width:
                    cur = trial
                else:
                    if cur:
                        lines.append(cur)
                    cur = word
            lines.append(cur)
        return lines


if __name__ == '__main__':
    import sys
    img = Image.new('RGB', (240, 160), (248, 248, 248))
    n = GameFont('normal'); s = GameFont('small')
    y = 2
    for f in (n, s):
        for t in ["Reserve = Ultimate - Paid", "IBNR: $1,350,000 (9% x $15M)", "ABCDEFGHIJKLMNOPQRSTUVWXYZ", "abcdefghijklmnopqrstuvwxyz 0123456789", "[L] LIST  |  #1 * ~ _ / + = % ! ? : ; ' \" ( ) < >"]:
            f.draw(img, 4, y, t, (56, 56, 56), (216, 216, 216)); y += f.line_height
        y += 4
    img.resize((720, 480), Image.NEAREST).save(sys.argv[1])
