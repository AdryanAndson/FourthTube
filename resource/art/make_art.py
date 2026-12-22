#!/usr/bin/env python3
"""Draws the original pixel art of this app: logo, HOME menu icon and banner, idle screens and the UI atlas.
Needs Pillow, and tex3ds (devkitPro) in PATH or in $TEX3DS. Also writes source/ui/draw/pixel_atlas.hpp."""
import math, os, random, subprocess, sys, tempfile
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TMP = tempfile.mkdtemp()
TEX3DS = os.environ.get('TEX3DS', 'tex3ds')
def rgb(h, a=255): return tuple(int(h[i:i + 2], 16) for i in (1, 3, 5)) + (a,)

# ---- the mascot: a night owl with a play button for an eye (left half, mirrored)
OWL = """
..O.........
..OO........
..OBO.......
..OBBOOOOOOO
..OBBBBBBBBB
.OBBBBBBBBBB
.OBBCCCCCBBB
OBBCCCCCCCBB
OBCCCDDDCCCB
OBCCDDDDDCCB
OBCCDDDDDCCA
OBCCDDDDDCAA
OBCCCDDDCCCA
OBBCCCCCCCBA
OBBBCCCCCBBB
OBBBBBBBBBBB
OEBBBLLLLLLL
OEEBLLCLLLCL
OEEBLLLLCLLL
OEEBLLCLLLCL
.OEBBLLLLLLL
.OOBBBBBBBBB
...OOAAAOOOO
......O.O...
""".split()
PAL = {'O': '#1B1638', 'B': '#FF6B4A', 'E': '#C23F4F', 'C': '#FFF4DC', 'D': '#1B1638', 'A': '#FFC861', 'L': '#FF9A6B',
       'M': '#7FE0C3', 'W': '#FFFFFF'}
def owl():
    im = Image.new('RGBA', (24, 24))
    grid = [list(r + r[::-1]) for r in OWL]
    for x, y in ((5, 9), (6, 9), (5, 10)): grid[y][x] = 'W'
    for y in range(6, 15):       # the right eye: a mint disc with a play sign
        for x in range(13, 21):
            if grid[y][x] in 'CD': grid[y][x] = 'M'
    for i, y in enumerate(range(7, 14)):
        for x in range(15, 15 + min(i, 6 - i) + 2): grid[y][x] = 'O'
    for y, row in enumerate(grid):
        for x, c in enumerate(row):
            if c != '.': im.putpixel((x, y), rgb(PAL[c]))
    return im

NIGHT = dict(sky=['#120E2A', '#1B1638', '#2A2250', '#3B2A6B', '#5A3A86'], moon='#FFC861', crater='#F0A94E',
             far='#2A2250', near='#120E2A', tree='#1B1638', star='#FFF4DC')
DAY = dict(sky=['#8FD3E8', '#B5E3E6', '#FFF0CF', '#FFDDAE', '#FFC48F'], moon='#FF8A5C', crater='#FFA47A',
           far='#8C6BB8', near='#4A3D7C', tree='#6B4E9B', star=None)
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
def scene(w, h, p, seed=5):
    im = Image.new('RGBA', (w, h)); px = im.load(); r = random.Random(seed)
    n = len(p['sky']) - 1
    for y in range(h):
        for x in range(w):
            t = y / (h * .85) * n; i = min(n, int(t))
            if i < n and (t - i) * 16 > BAYER[y % 4][x % 4] + .5: i += 1
            px[x, y] = rgb(p['sky'][i])
    if p['star']:
        for _ in range(w * h // 170): px[r.randrange(w), r.randrange(int(h * .6))] = rgb(p['star'])
    ground = int(h * .84); cx = w // 2; R = int(h * .37); cy = ground - 4 - int(h * .27)
    for y in range(h):
        for x in range(w):
            if (x - cx + .5) ** 2 + (y - cy + .5) ** 2 <= R * R: px[x, y] = rgb(p['moon'])
    for dx, dy, cr in ((-.62, -.25, .15), (.6, -.45, .11), (-.5, .42, .09), (.68, .2, .13)):
        for y in range(h):
            for x in range(w):
                if (x - cx - dx * R) ** 2 + (y - cy - dy * R) ** 2 <= (cr * R) ** 2 + .3: px[x, y] = rgb(p['crater'])
    def hill(col, base, amp, f, ph):
        for x in range(w):
            for y in range(int(base + math.sin(x * f + ph) * amp), h): px[x, y] = rgb(col)
    hill(p['far'], ground - 3, 2.5, .09, .4)
    x = 2
    while x < w:                 # pines
        if abs(x - cx) > R * .8:
            size = r.randrange(int(h * .16), int(h * .34)); top = ground - size
            for i in range(size + 3):
                half = (i % 4) + i // 5
                for xx in range(x - half, x + half + 1):
                    if 0 <= xx < w and top + i < h: px[xx, top + i] = rgb(p['tree'])
        x += r.randrange(5, 11)
    hill(p['near'], ground + 1, 1.2, .13, 1.5)
    o = owl(); im.alpha_composite(o, (cx - 12, ground - 21))
    return im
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
W, H, CELL = 128, 32, 14
def atlas():
    im = Image.new('RGBA', (W, H)); px = im.load()
    for y in range(12):
        for x in range(12): px[x, y] = (255, 255, 255, 255)   # solid block, used for every plain rectangle
    out = ['// Generated by resource/art/make_art.py', '#pragma once', '#define PIXEL_ATLAS_WIDTH %d' % W,
           '#define PIXEL_ATLAS_HEIGHT %d' % H, '#define PIXEL_ICON_SIZE 12', '', 'enum class PixelIcon {']
    pos = []
    for i, (name, bits) in enumerate(ICONS.items(), 1):
        cx, cy = i % 9 * CELL, i // 9 * CELL
        rows = bits.split(); assert len(rows) == 12 and all(len(r) == 12 for r in rows), name
        for y, r in enumerate(rows):
            for x, c in enumerate(r):
                if c == '#': px[cx + x, cy + y] = (255, 255, 255, 255)
        out.append('\t%s,' % name); pos.append('{%d, %d}' % (cx, cy))
    out += ['};', '// top-left corner of each icon in the atlas', 'static const unsigned char PIXEL_ICON_POS[][2] = {' +
            ', '.join(pos) + '};', '']
    open(f'{ROOT}/source/ui/draw/pixel_atlas.hpp', 'w').write('\n'.join(out))
    return im

def save_t3x(images, fmt, dst, *opts):
    files = []
    for i, im in enumerate(images): files.append(f'{TMP}/{os.path.basename(dst)}{i}.png'); im.save(files[-1])
    subprocess.check_call([TEX3DS, *opts, '-f', fmt, '-z', 'auto', '-o', dst] + files)

# icon
bg = scene(24, 24, dict(NIGHT, star=None, far='#3B2A6B', near='#3B2A6B', tree='#3B2A6B', sky=['#3B2A6B'], crater='#FFC861'))
for y in range(24):
    for x in range(24): bg.putpixel((x, y), rgb('#FFC861' if (x - 11.5) ** 2 + (y - 11.5) ** 2 < 116 else '#3B2A6B'))
bg.alpha_composite(owl()); up(bg, 2).save(f'{ROOT}/resource/icon.png')
# HOME menu banner: a card with stepped corners
card = scene(80, 40, NIGHT, 9)
for i, n in enumerate((3, 1, 1)):
    for x in range(n):
        for xx in (x, 79 - x):
            for yy in (i, 39 - i): card.putpixel((xx, yy), (0, 0, 0, 0))
ban = Image.new('RGBA', (256, 128)); ban.paste(up(card, 3), (8, 4)); ban.save(f'{ROOT}/resource/banner.png')
# idle screens: #0 for light themes, #1 for dark themes
idle = [up(scene(134, 75, p), 3).crop((1, 0, 401, 225)) for p in (DAY, NIGHT)]
save_t3x(idle, 'rgb565', f'{ROOT}/romfs/gfx/draw/video_player/banner.t3x', '--atlas')
save_t3x([atlas()], 'rgba5551', f'{ROOT}/romfs/gfx/draw/square.t3x')

if len(sys.argv) > 1:            # contact sheet to check the art
    s = Image.new('RGBA', (810, 480), (120, 120, 120, 255))
    s.paste(idle[0], (0, 0)); s.paste(idle[1], (405, 0)); s.alpha_composite(ban, (0, 235))
    ic = Image.open(f'{ROOT}/resource/icon.png').convert('RGBA'); s.paste(ic, (270, 240)); s.paste(up(ic, 3), (330, 235))
    a = atlas(); s.alpha_composite(up(a, 3), (10, 380)); s.save(sys.argv[1])
