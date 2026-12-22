#!/usr/bin/env python3
"""Draws the original artwork of this fork: icon, HOME menu banner and idle screens.
Needs cairocffi, and tex3ds (devkitPro) in PATH or in $TEX3DS for the idle screens."""
import math, os, random, subprocess, tempfile
import cairocffi as cairo

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
NIGHT = dict(top='#120E2A', bottom='#3B2A6B', disc='#FFC861', hill='#1B1638', hill2='#2A2250', body='#FF6B4A',
             edge='#A8362F', screen='#7FE0C3', glyph='#1B1638', leg='#D8C9E0', star='#FFF4DC')
DAY = dict(top='#FFE9C2', bottom='#FFB98A', disc='#FF8A5C', hill='#6B4E9B', hill2='#9A78C4', body='#FF6B4A',
           edge='#A8362F', screen='#7FE0C3', glyph='#1B1638', leg='#3B2A6B', star=None)

def rgb(h): return tuple(int(h[i:i + 2], 16) / 255 for i in (1, 3, 5))
def rrect(c, x, y, w, h, r):
    c.new_sub_path()
    for cx, cy, a in ((x + w - r, y + r, -90), (x + w - r, y + h - r, 0), (x + r, y + h - r, 90), (x + r, y + r, 180)):
        c.arc(cx, cy, r, math.radians(a), math.radians(a + 90))
    c.close_path()

def tv(c, cx, cy, s, p, detail=True):
    """a small television set, `s` pixels wide, centered on (cx, cy)"""
    c.save(); c.translate(cx, cy); c.scale(s / 100, s / 100)
    c.set_line_cap(cairo.LINE_CAP_ROUND); c.set_line_join(cairo.LINE_JOIN_ROUND)
    c.set_source_rgb(*rgb(p['leg'])); c.set_line_width(5)
    for x in (-26, 22):
        c.move_to(0, -34); c.line_to(x, -60); c.stroke()
        c.arc(x, -60, 4.5, 0, 7); c.fill()
    for x in (-1, 1):
        c.move_to(x * 28, 34); c.line_to(x * 35, 47); c.stroke()
    rrect(c, -50, -34, 100, 72, 14); c.set_source_rgb(*rgb(p['edge'])); c.fill()
    rrect(c, -50, -36, 100, 70, 14); c.set_source_rgb(*rgb(p['body'])); c.fill()
    rrect(c, -42, -28, 64, 54, 11); c.set_source_rgb(*rgb(p['glyph'])); c.fill()
    rrect(c, -38, -24, 56, 46, 8); c.set_source_rgb(*rgb(p['screen'])); c.fill_preserve()
    c.save(); c.clip()
    if detail:
        c.set_source_rgba(1, 1, 1, .28)
        for y in range(-22, 24, 6): c.rectangle(-38, y, 56, 2)
        c.fill()
    c.restore()
    c.move_to(-18, -12); c.line_to(4, -1); c.line_to(-18, 10); c.close_path()
    c.set_source_rgb(*rgb(p['glyph'])); c.set_line_width(5); c.fill_preserve(); c.stroke()
    c.set_source_rgb(*rgb('#FFC861')); c.arc(36, -17, 6.5, 0, 7); c.fill()
    c.set_source_rgb(*rgb(p['edge'])); c.set_line_width(3.5)
    for y in (4, 12, 20): c.move_to(30, y); c.line_to(42, y)
    c.stroke(); c.restore()

def scene(c, w, h, p, tv_size, cx=.5):
    g = cairo.LinearGradient(0, 0, 0, h)
    g.add_color_stop_rgb(0, *rgb(p['top'])); g.add_color_stop_rgb(1, *rgb(p['bottom']))
    c.set_source(g); c.rectangle(0, 0, w, h); c.fill()
    if p['star']:
        r = random.Random(64); c.set_source_rgb(*rgb(p['star']))
        for _ in range(int(w * h / 1500)):
            c.arc(r.random() * w, r.random() * h * .7, r.choice((.6, .8, 1.3)), 0, 7); c.fill()
    base = h * .8
    c.set_source_rgb(*rgb(p['disc'])); c.arc(w * cx, base - tv_size * .42, tv_size * .82, 0, 7); c.fill()
    for col, amp, off, ph in ((p['hill2'], .05, .0, .6), (p['hill'], .035, .09, 2.4)):
        c.set_source_rgb(*rgb(col)); c.move_to(0, h)
        for x in range(0, int(w) + 1, 2): c.line_to(x, base + h * off + math.sin(x / w * 7 + ph) * h * amp)
        c.line_to(w, h); c.close_path(); c.fill()
    tv(c, w * cx, base - tv_size * .30, tv_size, p)

def surface(w, h):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, w, h); return s, cairo.Context(s)

# icon
s, c = surface(48, 48)
c.set_source_rgb(*rgb('#2A2250')); c.paint()
c.set_source_rgb(*rgb('#FFC861')); c.arc(24, 25, 19, 0, 7); c.fill()
tv(c, 24, 28, 36, NIGHT, detail=False)
s.write_to_png(f'{ROOT}/resource/icon.png')
# HOME menu banner (transparent around the card)
s, c = surface(256, 128)
rrect(c, 8, 6, 240, 116, 16); c.clip(); scene(c, 256, 128, NIGHT, 76)
s.write_to_png(f'{ROOT}/resource/banner.png')
# idle screens : #0 for light themes, #1 for dark themes
tmp = tempfile.mkdtemp(); files = []
for name, p in (('day', DAY), ('night', NIGHT)):
    s, c = surface(400, 225); scene(c, 400, 225, p, 132)
    files.append(f'{tmp}/{name}.png'); s.write_to_png(files[-1])
subprocess.check_call([os.environ.get('TEX3DS', 'tex3ds'), '--atlas', '-f', 'rgb565', '-z', 'auto', '-o',
                       f'{ROOT}/romfs/gfx/draw/video_player/banner.t3x', '-p', f'{tmp}/preview.png'] + files)
print(tmp)
