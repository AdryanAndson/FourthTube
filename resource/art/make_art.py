#!/usr/bin/env python3
"""Draws the original pixel art of this app: logo, HOME menu icon and banner, idle screens and the UI atlas.
Needs Pillow, and tex3ds (devkitPro) in PATH or in $TEX3DS. Also writes source/ui/draw/pixel_atlas.hpp."""
import gzip, math, os, random, subprocess, sys, tempfile
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TMP = tempfile.mkdtemp()
TEX3DS = os.environ.get('TEX3DS', 'tex3ds')
def rgb(h, a=255): return tuple(int(h[i:i + 2], 16) for i in (1, 3, 5)) + (a,)

# ---- the mascot: a night owl with a play button for an eye
PAL = dict(ink='#1B1638', body='#FF6B4A', light='#FF8F66', dark='#C9434D', deep='#8E2F4F', cream='#FFF4DC', shade='#F2D3B0',
           amber='#FFC861', amber2='#E8963F', mint='#7FE0C3', mint2='#4FB6A6', white='#FFFFFF', belly='#FFB083',
           phone='#7A4FA8', phone2='#B48CFF')
def owl(blink=False, phones=False):
    """36x38 sprite"""
    w, h = 36, 38; g = [[None] * w for _ in range(h)]
    def put(x, y, c):
        if 0 <= x < w and 0 <= y < h: g[y][x] = c
    def ell(cx, cy, rx, ry, c, cond=lambda x, y: True):
        for y in range(h):
            for x in range(w):
                if ((x + .5 - cx) / rx) ** 2 + ((y + .5 - cy) / ry) ** 2 <= 1 and cond(x, y): put(x, y, c)
    top = 3
    for k in range(8):                                  # ear tufts
        for x in range(5 + k // 3, 7 + k): put(x, top + k, 'body'); put(w - 1 - x, top + k, 'body')
    ell(18, top + 14, 13.5, 10.5, 'body')              # head
    ell(18, top + 21, 13, 12.5, 'body')                # torso
    for y in range(h):                                   # volume: light from the left, shade on the right
        row = [x for x in range(w) if g[y][x] == 'body']
        if row and y > top + 5:
            for x in row:
                if x > row[-1] - 3: g[y][x] = 'dark'
                elif x < row[0] + 2: g[y][x] = 'light'
    ell(18, top + 25.5, 8, 7.5, 'belly')
    for r, y in enumerate((top + 22, top + 25, top + 28)):   # chest feathers
        for x in range(12 + r % 2 * 2, 25, 4):
            if g[y][x] == 'belly': put(x, y, 'body'); put(x + 1, y + 1, 'body'); put(x + 2, y, 'body')
    for side in (0, 1):                                  # wings
        for y in range(top + 17, top + 30):
            t = (y - top - 17) / 12; width = int(5 - abs(t - .35) * 5 + .5)
            for x in range(4, 5 + width):
                put(w - 1 - x if side else x, y, 'deep' if (y - top) % 4 == 1 and x > 4 else 'dark')
    ell(11.5, top + 13, 7.2, 7, 'cream'); ell(24.5, top + 13, 7.2, 7, 'cream')      # face
    for x, y in ((11.5, 13), (24.5, 13)):
        ell(x, top + y, 7.2, 7, 'shade', lambda px, py, c=y: py > top + c + 4)
    if blink:
        for x in range(7, 17): put(x, top + 13 + (1 if 8 < x < 15 else 0), 'ink')
        put(7, top + 12, 'ink'); put(16, top + 12, 'ink')
    else:
        ell(11.5, top + 13, 4.6, 4.6, 'ink')
        for x, y in ((9, 10), (10, 10), (9, 11), (10, 11), (13, 15)): put(x, top + y, 'white')
    ell(24.5, top + 13, 5.4, 5.4, 'mint2'); ell(24.2, top + 12.6, 5, 5, 'mint')
    for k in range(7):                                  # play sign
        for x in range(23, 23 + min(k, 6 - k) + 2): put(x, top + 10 + k, 'ink')
    for k, r in enumerate(((16, 20), (16, 20), (17, 19), (17, 19))):        # beak
        for x in range(*r): put(x, top + 16 + k, 'amber' if x < 18 else 'amber2')
    for x0 in (12, 20):                                  # feet
        for x in (x0, x0 + 2, x0 + 4 - 1): put(x, h - 3, 'amber'); put(x, h - 2, 'amber2')
        for x in range(x0, x0 + 4): put(x, h - 4, 'amber')
    if phones:
        for x in range(5, 31):
            y = top + int(12 - math.sqrt(max(0, 1 - ((x + .5 - 18) / 14) ** 2)) * 12)
            put(x, y, 'phone2'); put(x, y + 1, 'phone')
        for side in (0, 1):
            for y in range(top + 10, top + 20):
                for x in range(1, 6):
                    if (y in (top + 10, top + 19)) and x in (1, 5): continue
                    put(w - 1 - x if side else x, y, 'phone2' if x == 2 else 'phone')
    im = Image.new('RGBA', (w, h)); px = im.load()
    for y in range(h):
        for x in range(w):
            if g[y][x]: px[x, y] = rgb(PAL[g[y][x]])
            elif any(0 <= x + a < w and 0 <= y + b < h and g[y + b][x + a] for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                px[x, y] = rgb(PAL['ink'])
    return im

NIGHT = dict(sky=['#0E0B24', '#171236', '#241B4B', '#372963', '#54377C', '#7A4A8C'], disc='#FFD98A', disc2='#FFC861', crater='#EFAE55',
             glow='#54377C', m1='#372963', m1b='#43316F', m2='#241B4B', ground='#120E2A', ground2='#1B1638', tree='#171236', tree2='#241B4B',
             cloud='#43316F', star=['#FFF4DC', '#B48CFF', '#7FE0C3'], fly='#FFC861')
DAY = dict(sky=['#5FB8DE', '#7CCBE6', '#A2DDEB', '#CDEBE6', '#FBEFD0', '#FFDDAE'], disc='#FFF0B8', disc2='#FFDF8A', crater=None,
           glow='#CDEBE6', m1='#8FB9D6', m1b='#A9CCE0', m2='#6C9CC0', ground='#3E7A6A', ground2='#5C9E7C', tree='#2F6A66', tree2='#438A74',
           cloud='#FFFFFF', star=None, fly=None)
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
def scene(w, h, p, seed=5, cx=None):
    im = Image.new('RGBA', (w, h)); px = im.load(); r = random.Random(seed); cx = w // 2 if cx is None else cx
    n = len(p['sky']) - 1; ground = int(h * .86); R = h * .33; cy = ground - h * .36
    def dith(x, y, t): return t * 16 > BAYER[y % 4][x % 4] + .5
    for y in range(h):
        for x in range(w):
            t = min(1, y / (ground * .97)) * n; i = min(n - 1, int(t)); f = t - i
            f = 0 if f < .3 else 1 if f > .7 else (f - .3) / .4             # mostly flat bands with a short dithered edge
            px[x, y] = rgb(p['sky'][i + dith(x, y, f)])
    if p['star']:
        for k in range(w * h // 260):
            x, y = r.randrange(w), int(r.random() ** 1.4 * h * .62); c = rgb(p['star'][0 if k % 4 else 1 + k // 4 % 2]); px[x, y] = c
            if k % 13 == 0 and 1 < x < w - 2 and 1 < y:
                for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)): px[x + a, y + b] = c
    for y in range(h):                                   # moon or sun with a dithered halo
        for x in range(w):
            d = math.hypot(x + .5 - cx, y + .5 - cy)
            if d <= R: px[x, y] = rgb(p['disc2'] if math.hypot(x + .5 - cx + R * .22, y + .5 - cy + R * .2) > R * .92 else p['disc'])
            elif d < R * 1.35 and dith(x, y, (1 - (d - R) / (R * .35)) * .6): px[x, y] = rgb(p['glow'])
    for dx, dy, cr in () if not p['crater'] else ((-.6, -.3, .16), (.58, -.5, .11), (-.72, .22, .08), (.72, .05, .13), (.3, -.74, .06), (-.2, -.72, .05)):
        for y in range(h):
            for x in range(w):
                if (x - cx - dx * R) ** 2 + (y - cy - dy * R) ** 2 <= (cr * R) ** 2 + .3: px[x, y] = rgb(p['crater'])
    def cloud(x, y, s):
        for a, b, c in ((0, 0, 1), (s * .8, -s * .35, 1.2), (s * 1.7, 0, .95), (s * 2.4, s * .1, .6)):
            for yy in range(int(y + b - s), int(y + 1)):
                for xx in range(int(x + a - s * c), int(x + a + s * c)):
                    if 0 <= xx < w and 0 <= yy < h and ((xx - x - a) / (s * c)) ** 2 + ((yy - y - b * .3) / (s * .62 * c)) ** 2 <= 1: px[xx, yy] = rgb(p['cloud'])
    cloud(w * .08, h * .3, h * .1); cloud(w * .79, h * .21, h * .12)
    def ridge(base, amp, col, lit, f, ph):
        prev = None
        for x in range(w):
            v = abs(((x * f + ph) % 2) - 1) * .7 + abs(((x * f * 2.7 + ph * 3) % 2) - 1) * .3; y0 = int(base - v * amp)
            for y in range(max(0, y0), h): px[x, y] = rgb(lit if prev is not None and y0 < prev and y - y0 < 5 + x % 3 else col)
            if x % 2 == 0: prev = y0
    ridge(ground, h * .3, p['m1'], p['m1b'], 2.6 / w * 2, .3); ridge(ground + 1, h * .17, p['m2'], p['m2'], 4.1 / w * 2, 1.1)
    def pine(x, base, size, a, b):
        for i in range(size):
            tier = i % max(4, size // 4); half = int(1 + tier * .75 + i * .16)
            if i < 2: half = 0
            for xx in range(x - half, x + half + 1):
                if 0 <= xx < w and 0 <= base - size + i < h: px[xx, base - size + i] = rgb(b if xx < x - half * .3 and tier < max(4, size // 4) - 1 and r.random() > .25 else a)
        for i in range(3):
            if 0 <= x < w and base + i < h: px[x, base + i] = rgb(a)
    x = -2
    while x < w + 4:
        if abs(x - cx) > R * .95: pine(x, ground + 2, r.randrange(int(h * .17), int(h * .38)), p['tree'], p['tree2'])
        x += r.randrange(6, 13)
    for x in range(w):                                   # ground with tufts of grass
        y0 = int(ground + 1 + math.sin(x * .07 + 1) * 1.6)
        for y in range(y0, h): px[x, y] = rgb(p['ground'] if y > y0 + 2 + (x * 7 % 3) else p['ground2'])
        if (x * 37) % 11 < 3: px[x, y0 - 1] = rgb(p['ground2'])
    if p['fly']:
        for _ in range(w // 16): px[r.randrange(w), r.randrange(int(h * .66), h - 3)] = rgb(p['fly'])
    return im
OWL_FEET = .86     # the owl stands here, as a proportion of the height of the scene
def with_owl(im, cx=None, **kw):
    o = owl(**kw); im = im.copy(); im.alpha_composite(o, ((im.width // 2 if cx is None else cx) - 18, int(im.height * OWL_FEET) + 4 - o.height)); return im
def up(im, k): return im.resize((im.width * k, im.height * k), Image.NEAREST)

# ---- UI atlas: 12x12 one-color icons, tinted when they are drawn
ICONS = {
'HOME': "......##.... .....####... ....######.. ...########. ..########## .########### ..#########. ..###..####. ..###..####. ..###..####. ............ ............",
'SEARCH': "...#####.... ..##...##... .##.....##.. .#.......#.. .#.......#.. .#.......#.. .##.....##.. ..##...###.. ...#######.. ........###. .........### ..........#.",
'HISTORY': "...######... ..##....##.. .##..##..##. .#...##...#. .#...##...#. .#...####.#. .#...####.#. .#........#. .##......##. ..##....##.. ...######... ............",
'EXIT': ".....##..... .....##..... ..##.##.##.. .##..##..##. .#...##...#. .#...##...#. .#........#. .#........#. .##......##. ..##....##.. ...######... ............",
'SETTINGS': "..##........ .########### .########### ..##........ ........##.. .########### .########### ........##.. ....##...... .########### .########### ....##......",
'ABOUT': "....####.... ....####.... ....####.... ............ ...#####.... ...#####.... .....###.... .....###.... .....###.... ...#######.. ...#######.. ............",
'MENU': "............ .####..####. .####..####. .####..####. .####..####. ............ ............ .####..####. .####..####. .####..####. .####..####. ............",
'CLOSE': "............ .##......##. .###....###. ..###..###.. ...######... ....####.... ....####.... ...######... ..###..###.. .###....###. .##......##. ............",
'PLAY': "..##........ ..####...... ..######.... ..########.. ..########## ..########## ..########## ..########## ..########.. ..######.... ..####...... ..##........",
'PAUSE': "............ ..###..###.. ..###..###.. ..###..###.. ..###..###.. ..###..###.. ..###..###.. ..###..###.. ..###..###.. ..###..###.. ..###..###.. ............",
'EXPAND': "............ .####..####. .####..####. .##......##. .##......##. ............ ............ .##......##. .##......##. .####..####. .####..####. ............",
'MUSIC': ".....######. .....######. .....#....#. .....#....#. .....#....#. .....#....#. .....#....#. .....#..###. ...###.####. ..####.####. ..####..##.. ...##.......",
'LEAF': "............ .......####. ....#######. ...########. ..####.####. ..###.#####. ..##.######. ..#.######.. ...######... ..#.###..... .#.......... ............",
'OWL': ".#........#. .##########. .##########. ##...##...## #..#..#.#..# #.###.#.##.# #..#..#.#..# ##...##...## #####..##### ############ .##########. ..##....##..",
}
ICONS.update({
'STAR': ".....##..... .....##..... ....####.... ....####.... ############ .##########. ..########.. ...######... ..########.. ..###..###.. .##......##. .#........#.",
'STAR_EMPTY': ".....##..... .....##..... ....#..#.... ....#..#.... #####..##### .#........#. ..#......#.. ...#....#... ..#..##..#.. ..#.#..#.#.. .##......##. .#........#.",
'QUEUE': "############ ############ ............ ############ ############ ............ ######...##. ######...##. ........#### ........#### ######...##. ######...##.",
})
# 24x24 icons for the menu, drawn with one tint and two opacities
def big_icon(name):
    im = Image.new('L', (24, 24)); d = ImageDraw.Draw(im); F, S = 255, 85
    if name == 'HOME':
        d.polygon([(4, 11), (12, 3), (19, 11), (19, 21), (4, 21)], S)
        for k in range(2): d.line([(1, 12 + k), (11, 2 + k)], F); d.line([(12, 2 + k), (22, 12 + k)], F)
        d.rectangle((4, 12, 5, 21), F); d.rectangle((18, 12, 19, 21), F); d.rectangle((4, 20, 19, 21), F)
        d.rectangle((10, 14, 13, 21), F); d.rectangle((17, 3, 19, 7), F)
    elif name == 'SEARCH':
        d.ellipse((2, 2, 16, 16), S, F, 2); d.arc((5, 5, 13, 13), 180, 270, F)
        for k in range(-1, 3): d.line([(14 + k, 15), (20 + k, 21)], F)
        d.rectangle((19, 20, 21, 22), F)
    elif name == 'HISTORY':
        d.ellipse((2, 2, 21, 21), S, F, 2); d.rectangle((11, 6, 12, 12), F); d.rectangle((11, 11, 16, 12), F)
        for x, y in ((11, 18), (5, 11), (18, 11)): d.rectangle((x, y, x + 1, y + 1), F) if x != 18 else None
    elif name == 'SETTINGS':
        for a in range(0, 360, 45):
            x, y = 11.5 + 8.6 * math.cos(math.radians(a)), 11.5 + 8.6 * math.sin(math.radians(a)); d.rectangle((round(x - 1.8), round(y - 1.8), round(x + 1.8), round(y + 1.8)), F)
        d.ellipse((3, 3, 20, 20), S, F, 2); d.ellipse((8, 8, 15, 15), 0, F, 2)
    elif name == 'ABOUT':
        d.rectangle((4, 2, 19, 17), S); d.rectangle((4, 2, 19, 3), F); d.rectangle((4, 16, 19, 17), F); d.rectangle((2, 4, 3, 15), F); d.rectangle((20, 4, 21, 15), F)
        d.polygon([(6, 17), (12, 17), (6, 22)], F); d.rectangle((11, 5, 12, 6), F); d.rectangle((10, 8, 12, 9), F); d.rectangle((11, 9, 12, 13), F); d.rectangle((10, 13, 13, 14), F)
    elif name == 'EXIT':
        d.rectangle((3, 2, 13, 21), S); d.rectangle((3, 2, 13, 3), F); d.rectangle((3, 20, 13, 21), F); d.rectangle((3, 2, 4, 21), F)
        d.rectangle((12, 2, 13, 7), F); d.rectangle((12, 16, 13, 21), F); d.rectangle((8, 11, 19, 12), F)
        for k in range(4): d.rectangle((18 - k, 8 + k - 1 + 0, 19 - k, 8 + k), 0)
        for k in range(5): d.rectangle((17 + k, 7 + k, 18 + k, 7 + k), F); d.rectangle((17 + k, 16 - k, 18 + k, 16 - k), F)
    return im
BIG_ICONS = ('HOME', 'SEARCH', 'HISTORY', 'SETTINGS', 'ABOUT', 'EXIT')
W, H, CELL = 512, 256, 14
# hand-made bitmap fonts (Adobe Helvetica, see fonts/LICENSE.txt), used without any scaling: (file, pixel size)
FONTS = (('helvR10', 10), ('helvR12', 12), ('helvB12', 12), ('helvB14', 14))
EXTRA = '\u2013\u2014\u2018\u2019\u201c\u201d\u2022\u2026\u20ac'
CHARS = [chr(c) for c in range(32, 127)] + [chr(c) for c in range(160, 256)] + list(EXTRA)
def atlas():
    im = Image.new('RGBA', (W, H)); px = im.load(); white = (255, 255, 255, 255)
    for y in range(12):
        for x in range(12): px[x, y] = white   # solid block, used for every plain rectangle
    out = ['// Generated by resource/art/make_art.py', '#pragma once', '#define PIXEL_ATLAS_WIDTH %d' % W,
           '#define PIXEL_ATLAS_HEIGHT %d' % H, '#define PIXEL_ICON_SIZE 12', '', 'enum class PixelIcon {']
    pos = []
    for i, (name, bits) in enumerate(ICONS.items(), 1):
        cx, cy = i * CELL, 0
        rows = bits.split(); assert len(rows) == 12 and all(len(r) == 12 for r in rows), name
        for y, r in enumerate(rows):
            for x, c in enumerate(r):
                if c == '#': px[cx + x, cy + y] = white
        out.append('\t%s,' % name); pos.append('{%d, %d}' % (cx, cy))
    out += ['};', '// top-left corner of each icon in the atlas', 'static const unsigned char PIXEL_ICON_POS[][2] = {' +
            ', '.join(pos) + '};', '', '#define PIXEL_FONT_NUM %d' % len(FONTS), '#define PIXEL_GLYPH_NUM %d' % len(CHARS),
            '// 0 ~ 94 : U+0020 ~ U+007E, 95 ~ 190 : U+00A0 ~ U+00FF, then these', 'static const unsigned short PIXEL_EXTRA_CHARS[] = {' +
            ', '.join('0x%04X' % ord(c) for c in EXTRA) + '};', 'struct PixelGlyph {', '\tunsigned short x;',
            '\tunsigned char y, width, height;', '\tsigned char x_offset, y_offset; // from the pen position on the baseline',
            '\tunsigned char advance;', '};', 'static const PixelGlyph PIXEL_GLYPHS[PIXEL_FONT_NUM][PIXEL_GLYPH_NUM] = {']
    x, y, row = 0, 16, 0
    for name, size in FONTS:
        path = f'{TMP}/{name}.pcf'; open(path, 'wb').write(gzip.open(f'{ROOT}/resource/art/fonts/{name}.pcf.gz').read())
        font = ImageFont.truetype(path, size, layout_engine=ImageFont.Layout.BASIC); cells = []
        for c in CHARS:
            g = Image.new('1', (48, 48)); d = ImageDraw.Draw(g); d.fontmode = '1'
            d.text((16, 24), c, font=font, fill=1, anchor='ls'); box = g.getbbox(); adv = round(font.getlength(c))
            if not box: cells.append('{0, 0, 0, 0, 0, 0, %d}' % adv); continue
            w, h = box[2] - box[0], box[3] - box[1]
            if x + w + 1 > W: x, y, row = 0, y + row + 1, 0
            assert y + h <= H, 'atlas full'
            for yy in range(h):
                for xx in range(w):
                    if g.getpixel((box[0] + xx, box[1] + yy)): px[x + xx, y + yy] = white
            cells.append('{%d, %d, %d, %d, %d, %d, %d}' % (x, y, w, h, box[0] - 16, box[1] - 24, adv))
            x += w + 1; row = max(row, h)
        out.append('    { // %s' % name); out += ['        ' + ', '.join(cells[k:k + 4]) + ',' for k in range(0, len(cells), 4)] + ['    },']
    out += ['};', '']
    y += row + 2
    for k, name in enumerate(BIG_ICONS):
        im.paste(Image.merge('RGBA', [Image.new('L', (24, 24), 255)] * 3 + [big_icon(name)]), (k * 26, y))
    out += ['#define PIXEL_BIG_ICON_SIZE 24', 'enum class PixelBigIcon {', *('\t%s,' % n for n in BIG_ICONS), '};',
            '#define PIXEL_BIG_ICON_X(i) ((i) * 26)', '#define PIXEL_BIG_ICON_Y %d' % y, '']
    print('atlas rows used:', y + 24)
    open(f'{ROOT}/source/ui/draw/pixel_atlas.hpp', 'w').write('\n'.join(out))
    return im

def save_t3x(images, fmt, dst, *opts):
    files = []
    for i, im in enumerate(images): files.append(f'{TMP}/{os.path.basename(dst)}{i}.png'); im.save(files[-1])
    subprocess.check_call([TEX3DS, *opts, '-f', fmt, '-z', 'auto', '-o', dst] + files)

# icon: the face only, 48x48 without scaling the pixels unevenly
bg = Image.new('RGBA', (24, 24), rgb('#372963'))
big = Image.new('RGBA', (48, 48), rgb('#372963')); q = big.load()
for y in range(48):
    for x in range(48):
        if (x - 23.5) ** 2 + (y - 24.5) ** 2 < 440: q[x, y] = rgb('#FFC861' if (x - 20) ** 2 + (y - 20) ** 2 > 330 else '#FFD98A')
        if min(x, y, 47 - x, 47 - y) == 0: q[x, y] = rgb('#54377C')
big.alpha_composite(owl(), (6, 6)); big.save(f'{ROOT}/resource/icon.png')
# HOME menu banner: a card with stepped corners
card = with_owl(scene(120, 60, NIGHT, 9))
for i, n in enumerate((4, 2, 1, 1)):
    for x in range(n):
        for xx in (x, 119 - x):
            for yy in (i, 59 - i): card.putpixel((xx, yy), (0, 0, 0, 0))
ban = Image.new('RGBA', (256, 128)); ban.paste(up(card, 2), (8, 4)); ban.save(f'{ROOT}/resource/banner.png')
# idle screens (#0 day, #1 night), then the frames of the owl: normal, blinking, with headphones, blinking with them
idle = [up(scene(200, 113, p), 2).crop((0, 0, 400, 225)) for p in (DAY, NIGHT)]
owls = [up(owl(blink=b, phones=f), 2) for f in (False, True) for b in (False, True)]
save_t3x(idle + owls, 'rgba5551', f'{ROOT}/romfs/gfx/draw/video_player/banner.t3x', '--atlas')
save_t3x([atlas()], 'a4', f'{ROOT}/romfs/gfx/draw/square.t3x')

if len(sys.argv) > 1:            # contact sheet to check the art
    s = Image.new('RGBA', (810, 560), (120, 120, 120, 255))
    for k, im in enumerate(idle):
        im = im.copy(); im.alpha_composite(owls[k * 2], (164, 126)); s.paste(im, (k * 405, 0))
    s.alpha_composite(ban, (0, 230)); ic = Image.open(f'{ROOT}/resource/icon.png'); s.paste(ic, (262, 240)); s.paste(up(ic, 3), (315, 230))
    for k, o in enumerate(owls): s.alpha_composite(o, (470 + k * 82, 235))
    for k, n in enumerate(BIG_ICONS):
        t = Image.new('RGBA', (30, 30), rgb('#FFC861')); t.paste(rgb('#1B1638'), (3, 3), big_icon(n)); s.paste(up(t, 3), (10 + k * 95, 420))
    s.save(sys.argv[1])
