#!/usr/bin/env python3
"""Eigenes Symbol und LiveArea-Bilder (nichts aus dem Spiel). Ausgabe: pkg/sce_sys"""
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import random, glob
random.seed(4)
FP = [f for f in glob.glob('/usr/share/fonts/**/*.ttf', recursive=True) if 'Bold' in f and 'Oblique' not in f and 'Italic' not in f]
FP = ([f for f in FP if 'DejaVuSans-Bold' in f] or FP)[0]
def metal(w, h, a=(52, 60, 58), b=(20, 24, 24)):
    im = Image.new('RGB', (w, h)); p = im.load()
    for y in range(h):
        k = y / h; l = random.randint(-4, 4)
        for x in range(w): p[x, y] = tuple(max(0, min(255, int(a[c] * (1 - k) + b[c] * k + l))) for c in range(3))
    return im
def stripes(d, x0, y0, x1, y1, s):
    d.rectangle((x0, y0, x1, y1), fill=(24, 24, 22))
    for x in range(x0 - (y1 - y0), x1, 2 * s): d.polygon([(x, y1), (x + s, y1), (x + s + (y1 - y0), y0), (x + (y1 - y0), y0)], fill=(214, 168, 28))
def robot(d, cx, cy, s, c=(176, 52, 38)):          # eigener kleiner Roboterkopf
    dk = tuple(v // 2 for v in c)
    d.rounded_rectangle((cx - 5 * s, cy - 4 * s, cx + 5 * s, cy + 5 * s), int(1.6 * s), fill=c, outline=(15, 15, 15), width=max(1, int(s / 2)))
    d.rectangle((cx - 4 * s, cy - 2 * s, cx + 4 * s, cy + s), fill=(18, 22, 22))
    for e in (-2.2, 2.2): d.ellipse((cx + (e - 1) * s, cy - 1.5 * s, cx + (e + 1) * s, cy + .5 * s), fill=(120, 235, 120))
    for k in range(-3, 4, 2): d.rectangle((cx + (k - .5) * s, cy + 2.4 * s, cx + (k + .5) * s, cy + 3.8 * s), fill=dk)
    d.line((cx, cy - 4 * s, cx, cy - 7 * s), fill=(150, 150, 145), width=max(1, int(s / 1.5))); d.ellipse((cx - s, cy - 8 * s, cx + s, cy - 6 * s), fill=(230, 190, 40))
def text(im, xy, t, sz, col=(236, 232, 214)):
    f = ImageFont.truetype(FP, sz); d = ImageDraw.Draw(im); d.text((xy[0] + sz // 14, xy[1] + sz // 14), t, font=f, fill=(0, 0, 0), anchor='mm'); d.text(xy, t, font=f, fill=col, anchor='mm')
def art(w, h, rs, ts, st, sub=None):
    im = metal(w * 2, h * 2); d = ImageDraw.Draw(im); stripes(d, 0, 0, w * 2, st * 2, st * 2); stripes(d, 0, h * 2 - st * 2, w * 2, h * 2, st * 2)
    robot(d, w, int(h * .86), rs * 2); text(im, (w, int(h * 1.56)), 'Z-Vita', ts * 2)
    if sub: text(im, (w, int(h * 1.76)), sub, int(ts * .5), (200, 196, 180))
    return im.resize((w, h), Image.LANCZOS)
def save(im, n): im.convert('RGB').quantize(255, dither=Image.FLOYDSTEINBERG).save('pkg/sce_sys/' + n)
save(art(128, 128, 5, 26, 10), 'icon0.png')
save(art(840, 500, 20, 78, 34, 'unofficial native port'), 'livearea/contents/bg.png')
save(art(280, 158, 6, 34, 12), 'livearea/contents/startup.png')
save(art(960, 544, 24, 92, 38, 'unofficial native port'), 'pic0.png')
open('pkg/sce_sys/livearea/contents/template.xml', 'w').write('<?xml version="1.0" encoding="utf-8"?>\n<livearea style="a1" format-ver="01.00" content-rev="1">\n  <livearea-background><image>bg.png</image></livearea-background>\n  <gate><startup-image>startup.png</startup-image></gate>\n</livearea>\n')
