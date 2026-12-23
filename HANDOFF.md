# Z-Vita – Übergabe für neue Chats

Ziel: *Z* (Bitmap Brothers, GOG-Version) nativ auf der PS Vita. Spielordner auf dem PC: `C:\Games\Z`.

## Gewählter Weg (Vorschlag vom 23.12.2026, Freigabe durch den Nutzer steht aus)
**Statische Übersetzung:** Der x86-Code aus `Z.exe` wird am PC einmalig in C-Code übersetzt und für die Vita kompiliert.
Auf der Vita läuft kein Emulator. SDL2, OpenGL, Ton und Laufzeitbibliothek werden direkt durch Vita-Bibliotheken ersetzt.
Danach können einzelne Funktionen nach und nach durch handgeschriebenen C-Code ersetzt werden (Steuerung, Menüs, Extras).

Geprüfte Alternativen:
| Weg | Urteil |
|---|---|
| Emulation wie anfangs bei C2-Vita (winx86) | Nur als Notlösung/Vergleich. Langsamer, hier unnötig |
| Alles von Hand neu in C schreiben | rund 1.750 Funktionen, sehr lang, Spielverhalten weicht leicht ab |
| Zod Engine (GPLv3, C++; SDL3-Fork: fenio/zod) | Nachbau, kein Original. Plan B; nützlich zum Nachschlagen |
| OpenZ (GPL-3.0) | 3D-Nachbau in Unity 6, für die Vita ungeeignet |

## Etappen
- [x] 0. Analyse und Werkzeuge
- [ ] 1. Übersetzer `tools/recomp_z.py` (x86 inkl. SSE -> C), Vergleichstest Original gegen Übersetzung mit unicorn
- [ ] 2. Laufzeit: Speicherabbild mit Relokationen, MSVCR110-, SDL2-, GL- und Mixer-Ersatz. Erst unter Linux (32 Bit) starten
- [ ] 3. Erste VPK: Hauptmenü auf der Vita, Log nach `ux0:data/Z/`
- [ ] 4. Ein Level spielbar: Stick/Touch als Maus, Ton, Musik, Speichern
- [ ] 5. Zwischenvideos (JVI/JVV; Decoder steckt in der EXE), Tempo, Sprachen
- [ ] 6. Vita-Menü DE/EN, Tastenbelegung, Bubble/LiveArea ohne fremdes Material
- [ ] 7. Veröffentlichung: VPK ohne Spielcode + Patcher aus eigener `Z.exe` (Vorbild C2-Vita)

## Umgebung einrichten
```sh
bash tools/setup_umgebung.sh
export VITASDK=/usr/local/vitasdk PATH=/usr/local/vitasdk/bin:$PATH
cmake -S tests/smoke -B build/smoke && cmake --build build/smoke   # Werkzeugtest -> ztest.vpk
python3 tools/analyze.py /pfad/zu/Z.exe bericht.txt
```
Vorlagen: Repo `Paxrisen/civ2vitaport` (privat), dort `tools/recomp.py`, `src/native_rt.h`, `patcher/`.
Der dortige Übersetzer kann kein SSE, Z braucht es. Deshalb neuer Übersetzer auf capstone-Basis.

## Vorgaben
- Logs und Daten nur nach `ux0:data/Z/`, Rückseiten-Touch aus, eigene Menüs DE/EN.
- Vita: vitaGL braucht `libshacccg.suprx` auf dem Gerät.
- Dieses Repo ist öffentlich: keine Spieldateien, kein `gen/`, keine VPK mit übersetztem Code.

## Stand 23.12.2026
Umgebung läuft, Test-VPK baut (auf der Vita noch nicht getestet). Es gibt noch keinen Port-Code.
**Nächster Schritt:** Etappe 1.
