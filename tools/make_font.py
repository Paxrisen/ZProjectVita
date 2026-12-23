#!/usr/bin/env python3
"""Schrift des Vita-Menues: DejaVu Sans Bold (freie Lizenz) -> src/z_font.h (256x304, 4 Bit Deckung, lauflaengenkodiert)"""
from PIL import Image,ImageDraw,ImageFont
P='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'; H=27
f=ImageFont.truetype(P,22); im=Image.new('L',(256,304)); d=ImageDraw.Draw(im); x=y=1; G=[]
for c in ''.join(map(chr,range(32,127)))+'ÄÖÜäöüß·–„“×△○□◀▶●✓':
    w=max(1,round(f.getlength(c)))
    if x+w+3>256: x=1; y+=H+1
    d.text((x+1,y),c,font=f,fill=255); G.append((ord(c),x,y,w+2,w)); x+=w+4
assert y+H<=256; y=256
S=4; b=Image.new('L',(46*S,46*S)); q=ImageDraw.Draw(b); q.ellipse((S,S,45*S,45*S),fill=255); im.paste(b.resize((46,46),Image.LANCZOS),(1,y))      # Scheibe
import math; b=Image.new('L',(46*S,46*S)); q=ImageDraw.Draw(b); r=[17,7.4]
q.polygon([(23*S+r[k&1]*S*math.sin(k*math.pi/5),23.5*S-r[k&1]*S*math.cos(k*math.pi/5)) for k in range(10)],fill=255); im.paste(b.resize((46,46),Image.LANCZOS),(49,y))   # Stern
ImageDraw.Draw(im).rectangle((100,y,115,y+15),fill=255)      # Flaeche
v=[p>>4 for p in im.getdata()]; o=[]; k=0
while k<len(v):
    n=1
    while n<16 and k+n<len(v) and v[k+n]==v[k]: n+=1
    o.append((n-1)<<4|v[k]); k+=n
s='/* erzeugt von tools/make_font.py aus DejaVu Sans Bold */\n#define FH %d\n#define FY %d\nstatic const struct { u16 c; u8 x, y, w, a; } glyph[%d] = {%s};\nstatic const u8 fontrle[%d] = {%s};\n'%(H,y,len(G),', '.join('{%d,%d,%d,%d,%d}'%g for g in G),len(o),','.join(map(str,o)))
open('src/z_font.h','w').write(s); im.save('build/font.png'); print(len(G),y,len(o))
