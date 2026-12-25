#!/usr/bin/env python3
"""Bildschirme der Hinweis-VPK (VitaDB) zeichnen: info/screens.h. Braucht google-chrome, Pillow, qrcode."""
import subprocess, zlib, os, base64, io, qrcode
from PIL import Image
H = os.path.dirname(os.path.abspath(__file__)); R = os.path.dirname(H); O = H + '/out'; os.makedirs(O, exist_ok=True)
URL = 'https://github.com/Paxrisen/z-vita'
q = qrcode.QRCode(border=2, box_size=6); q.add_data(URL); b = io.BytesIO(); q.make_image().save(b); QR = base64.b64encode(b.getvalue()).decode()
im = Image.open(R + '/pkg/sce_sys/icon0.png').convert('RGB'); b = io.BytesIO(); im.save(b, 'PNG'); IC = base64.b64encode(b.getvalue()).decode()
T = {'de': dict(sub='Anleitung und Einrichtung', warn='Das hier ist noch nicht das Spiel. Z-Vita wird am PC aus deiner eigenen Z.exe erstellt, dafür brauchst du den Patcher.',
  steps=[('Patcher laden', 'Am PC (Windows 10/11): <b>Z-Vita-Patcher_1.0.zip</b> von der GitHub-Seite laden und entpacken.'),
         ('Patcher starten', '<b>Z-Vita-Patcher.bat</b> doppelt anklicken und die <b>Z.exe</b> deiner GOG-Fassung auswählen.'),
         ('Installieren', 'Die erzeugte <b>Z-Vita_1.0.vpk</b> mit VitaShell installieren.'),
         ('Spieldateien kopieren', 'Den ganzen Spielordner nach <b>ux0:data/Z/</b> kopieren. Außerdem nötig: libshacccg.suprx.')],
  qr='Patcher und Anleitung', foot='△ English&nbsp;&nbsp;&nbsp; ○ Beenden', del_='Danach startest du die neue Blase „Z-Vita“. Diese Anleitung kannst du löschen.',
  st=['Spieldateien: noch nicht gefunden', 'Spieldateien gefunden (GOG-Fassung)', 'Z.exe gefunden, aber nicht die GOG-Fassung']),
 'en': dict(sub='Guide and setup', warn='This is not the game yet. Z-Vita is built on your PC from your own Z.exe. You need the patcher for that.',
  steps=[('Get the patcher', 'On your PC (Windows 10/11): download <b>Z-Vita-Patcher_1.0.zip</b> from the GitHub page and extract it.'),
         ('Run the patcher', 'Double-click <b>Z-Vita-Patcher.bat</b> and select the <b>Z.exe</b> of your GOG version.'),
         ('Install', 'Install the resulting <b>Z-Vita_1.0.vpk</b> with VitaShell.'),
         ('Copy the game files', 'Copy the whole game folder to <b>ux0:data/Z/</b>. Also required: libshacccg.suprx.')],
  qr='Patcher and guide', foot='△ Deutsch&nbsp;&nbsp;&nbsp; ○ Exit', del_='Then start the new “Z-Vita” bubble. You can delete this guide.',
  st=['Game files: not found yet', 'Game files found (GOG version)', 'Z.exe found, but not the GOG version'])}
CSS = '''*{box-sizing:border-box;margin:0}body{width:960px;height:544px;background:#1b1815;color:#f4efe6;font:17px/1.3 "DejaVu Sans Condensed","DejaVu Sans";overflow:hidden;position:relative}
.s{position:absolute;left:0;right:0;height:16px;background:repeating-linear-gradient(135deg,#c79a1e 0 22px,#17130f 22px 44px)}
.i{position:absolute;left:32px;top:30px;width:84px;height:84px}h1{position:absolute;left:134px;top:28px;font-size:38px;line-height:1.1}.u{position:absolute;left:136px;top:78px;color:#d9b24a;font-size:19px}
.w{position:absolute;left:32px;top:128px;width:896px;background:#a8301f;padding:9px 16px;font-weight:bold;font-size:18px}
ol{position:absolute;left:32px;top:203px;width:660px;list-style:none;padding:0}li{position:relative;padding-left:52px;height:60px}li i{position:absolute;left:0;top:1px;width:38px;height:38px;background:#c79a1e;color:#17130f;font:bold 23px/38px "DejaVu Sans";text-align:center}
li h2{font-size:18px;color:#ffd970;line-height:1.15}li p{font-size:15.5px;line-height:1.22}
.q{position:absolute;left:708px;top:200px;width:220px;text-align:center;font-size:15px}.q img{width:190px;height:190px;display:block;margin:0 auto 6px;image-rendering:pixelated}.q b{color:#ffd970}
.t{position:absolute;left:32px;top:446px;width:660px;height:28px;font-size:17px;font-weight:bold}.d{position:absolute;left:32px;top:480px;font-size:15px;color:#cfc6b8}.f{position:absolute;right:32px;top:478px;font-size:17px}.c{position:absolute;left:32px;top:503px;font-size:12.5px;color:#a59c8e}'''
def shot(l, k):
    t = T[l]; col = ['#ffb35c', '#8fd45a', '#ff8a70'][k]; mark = ['○', '✓', '✗'][k]
    h = f'<meta charset=utf8><style>{CSS}</style><div class=s style="top:0"></div><div class=s style="bottom:0"></div><img class=i src="data:image/png;base64,{IC}"><h1>Z-Vita 1.0</h1><div class=u>{t["sub"]} · Paxrisen</div><div class=w>{t["warn"]}</div><ol>' + ''.join(f'<li><i>{n+1}</i><h2>{a}</h2><p>{c}</p></li>' for n, (a, c) in enumerate(t['steps'])) + f'</ol><div class=q><img src="data:image/png;base64,{QR}"><b>{t["qr"]}</b><br>github.com/Paxrisen/z-vita</div><div class=t style="color:{col}">{mark} {t["st"][k]}</div><div class=d>{t["del_"]}</div><div class=f>{t["foot"]}</div><div class=c>' + ('Inoffizielles Projekt, ohne Spieldateien und ohne Spielcode.' if l == 'de' else 'Unofficial project, contains no game files and no game code.') + '</div>'
    p = f'{O}/{l}{k}'; open(p + '.html', 'w').write(h)
    subprocess.run(['google-chrome', '--headless', '--no-sandbox', '--disable-gpu', '--hide-scrollbars', '--window-size=960,544', f'--screenshot={p}.png', f'file://{p}.html'], check=True, capture_output=True)
    return Image.open(p + '.png').convert('RGB').crop((0, 0, 960, 544))
with open(H + '/screens.h', 'w') as f:
    f.write('/* erzeugt von info/make_screens.py: Bilder 960x544, 256 Farben, zlib */\n')
    for l in T:
        for k in range(3):
            i = shot(l, k).quantize(256, dither=0); pal = (i.getpalette() + [0] * 768)[:768]; z = zlib.compress(i.tobytes(), 9)
            f.write(f'static const unsigned {l}{k}_pal[256] = {{' + ','.join('0x%x' % (0xff000000 | pal[3*n+2] << 16 | pal[3*n+1] << 8 | pal[3*n]) for n in range(256)) + f'}};\nstatic const unsigned char {l}{k}_z[] = {{' + ','.join(map(str, z)) + '};\n')
