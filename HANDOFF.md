# Z-Vita – Übergabe für neue Chats

Ziel: *Z* (Bitmap Brothers, GOG-Version) nativ auf der PS Vita. Spielordner auf dem PC: `C:\Games\Z`.

## Gewählter Weg (vom Nutzer am 23.12.2026 freigegeben)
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
- [x] 1. Übersetzer `tools/recomp_z.py` (x86 inkl. SSE -> C), Vergleichstests in `tests/difftest/`
- [x] 2. Laufzeit unter `src/`; Spiel läuft unter Linux: Menü, Video, Level 1, Speichern
- [ ] 3. Erste VPK `Z-Vita_v0.1.vpk` gebaut, **Test auf der Vita steht aus**; Log: `ux0:data/Z/z-vita.log`
- [ ] 4. Ein Level spielbar: Stick/Touch als Maus, Ton, Musik, Speichern
- [ ] 5. Zwischenvideos (JVI/JVV; Decoder steckt in der EXE), Tempo, Sprachen
- [x] 6. Vita-Menü DE/EN, Tastenbelegung, Medaillen (v0.5), Bubble/LiveArea ohne fremdes Material
- [ ] 7. Veröffentlichung: VPK ohne Spielcode + Patcher aus eigener `Z.exe` (Vorbild C2-Vita)

## Umgebung einrichten
```sh
bash tools/setup_umgebung.sh
export VITASDK=/usr/local/vitasdk PATH=/usr/local/vitasdk/bin:$PATH
cmake -S tests/smoke -B build/smoke && cmake --build build/smoke   # Werkzeugtest -> ztest.vpk
python3 tools/analyze.py /pfad/zu/Z.exe bericht.txt
```
## Übersetzer und Tests (Etappe 1)
```sh
python3 tools/recomp_z.py Z.exe gen            # ~7 s, erzeugt gen/ (enthält Spielcode, nie hochladen)
tests/difftest/run.sh Z.exe 60                 # ganze Funktionen, ~4 min
tests/difftest/run_blocks.sh Z.exe 45          # jeden Codeabschnitt einzeln, ~2 min
```
Nach jeder Änderung an `recomp_z.py` oder `src/z_rt.h` beide Tests laufen lassen. Details: `docs/UEBERSETZER.md`.
Der Übersetzer braucht nur Python + capstone + pefile. Damit ist er für den Windows-Patcher geeignet.

Vorlagen: Repo `Paxrisen/civ2vitaport` (privat), dort `tools/recomp.py`, `src/native_rt.h`, `patcher/`.
Der dortige Übersetzer kann kein SSE, Z braucht es. Deshalb neuer Übersetzer auf capstone-Basis.

## Vorgaben
- Logs und Daten nur nach `ux0:data/Z/`, Rückseiten-Touch aus, eigene Menüs DE/EN.
- Vita: vitaGL braucht `libshacccg.suprx` auf dem Gerät.
- Dieses Repo ist öffentlich: keine Spieldateien, kein `gen/`, keine VPK mit übersetztem Code.

## Laufzeit (Etappe 2)
| Datei | Inhalt |
|---|---|
| `src/z_core.c` | `Z.exe` laden (nur Daten, nur der Dateikopf wird geprüft), Zeiger anpassen, indirekte Aufrufe, Start (Konstruktoren, WinMain 0x46daa0) |
| `src/z_libc.c` | MSVCR110/KERNEL32: printf, Dateien, Zufall (wie MSVC), Sortieren, Zeit |
| `src/z_sdl.c` | SDL2, eigener Mischer (44100 Hz stereo, Musik per vorbisfile), |
| `src/z_net.c`, `src/z_vnet.c` | Mehrspieler: Anbindung ans Spiel / Verbindung auf der Vita, siehe `docs/MEHRSPIELER.md` |
| `src/z_gl.c` | OpenGL, Umrechnung 1920x1088 -> 960x544, eigener Mauszeiger |
| `src/plat_vita.c` / `src/plat_linux.c` | Eingabe, Bild, Ton / Testlauf ohne Bildschirm |

Dem Spiel wird 1920x1088 gemeldet (es verlangt mindestens 1024 Breite). Das Spiel kennt nur Maus und Esc.
```sh
python3 tools/recomp_z.py Z.exe gen
tools/build_linux.sh                         # ZDEF="-DZ_TRACE_FILES" zeigt alle Dateizugriffe
Z_DATA=spiel/ Z_EXE=spiel/Z.exe Z_SCRIPT="60:c,480,120;300:s,bild.ppm;301:q" build/z_linux
Z_STATS=20 ... build/z_linux                 # Zeichenbefehle pro Bild; Z_PROF=500 + tools/prof.py: Zeit je Funktion
tools/monkey.sh spiel 15000 1 2              # Stresstest mit Zufallsklicks
cmake -S . -B build/vita && cmake --build build/vita -j2    # -> build/vita/Z-Vita_v0.1.vpk (~2 min)
python3 tools/zdis.py Z.exe 46daa0 60        # Disassembly mit Import- und Textnamen; "xref name" sucht Verwendungen
```
Steuerung (Standard, frei belegbar): linker Stick/Steuerkreuz Zeiger, Kreuz und L = linke Maustaste, Kreis und R = rechte, rechter Stick scrollt,
Dreieck/Viereck Zoom, SELECT Oberfläche, START Pausemenü, START+SELECT Vita-Menü (fest), Touch direkt.
Auf der Vita: kompletter GOG-Ordner nach `ux0:data/Z/` (dort liegt auch `Z.exe`).

Absturzbericht auswerten: `python3 tools/coredump.py datei.psp2dmp /tmp/c.elf`, dann `pc - (Ladeadresse zvita) + 0x81000000` mit
`arm-vita-eabi-addr2line -f -e build/vita/zvita` (gleicher Bau wie auf der Vita!). Fertige VPKs für den Nutzer nach `C:\Games\Z\_vita\` legen.

## Vertrieb
- Privat (Nutzer): fertige VPK mit übersetztem Code. Öffentlich: nur VPK ohne Spielcode + Patcher.

## Stand 23.12.2026
- Werkzeugtest-VPK (vitaGL, Shader) läuft auf der Vita des Nutzers.
- Etappen 1 und 2 fertig. Unter Linux geprüft: Menüs, Optionen, Sprachwechsel, Video, Level 1, Einheiten steuern, Scrollen, Autospeichern,
  Stresstest zwei Läufe mit je 15.000 Bildern ohne Abbruch.
- v0.1 auf der Vita: Laden klappt, Absturz im ersten Splash-Bild. Ursache: Originalfehler bei 0x429040 (Textur-Index -1, Nummer ungültig),
  vitaGL ist ohne Fehlerprüfung gebaut. Seit v0.1.1 führt `src/z_gl.c` Buch über Texturen und lässt solche Zeichenbefehle aus.
- v0.1.1 auf der Vita: läuft bis ins Level, aber ~2 Bilder/s im Spiel, Intro-Ton "etwas falsch".
  Ursache Tempo: ~2700 Zeichenbefehle pro Bild (jede Kachel eigene Textur). Übersetzter Code selbst braucht fast nichts.
- v0.2 auf der Vita: spielbar, konstant 16,9 Bilder/s (Sollwert des Spiels 17), ~11 ms Rechenzeit pro Bild.
- v0.3 auf der Vita: Zoom und Zeiger ok, 17 Bilder/s, Level 1 vom Nutzer gewonnen, Level 2 lädt.
- v0.4 auf der Vita: läuft mit 17 Bildern/s; umschaltbare Original-Oberfläche 1996, Einzelheiten in `docs/ORIGINAL_UI.md`.
- Nicht geprüft: Level ab 2, Fabriken/Fahrzeuge im Original-Modus, Niederlage.
- Bekannt: fehlt eine Sprachdatei (`*.lproj`), stürzt das Spiel beim Sprachwechsel ab (Originalverhalten).

- v0.5 auf der Vita: läuft, 16,9 Bilder/s, Menü und Medaillen ok, Einzelheiten in `docs/VITA_MENUE.md`: Vita-Menü, Medaillen, Update-Verlauf, Tastenbelegung, Lautstärken,
  Intro überspringen, Auswahl behalten, schnelleres Laden. Linux: alle Menüseiten, Sieg und Niederlage (künstlich ausgelöst), 4 Zufallsläufe je 5000 Bilder.
- Hauptmenü von 1996: in den GOG-Dateien liegen nur die goldenen Schriftzüge (`frontend.png`), der Hintergrund fehlt. Deshalb bleibt das heutige Hauptmenü.

- v0.6 auf der Vita: Bild und Ton der Videos passen; Klickstelle im Original-Modus weiter falsch (gelöst in v0.7): Videos folgen der Tonausgabe, Klick-Fehler behoben, Vita-Menü mit den Grafiken des Spiels, siebter Knopf im Hauptmenü,
  neue LiveArea (`tools/make_livearea.py`, Vorlage vom Nutzer in `pkg/quelle/`). Log-Zeilen tragen jetzt Zeitstempel.

- v0.7 auf der Vita: laut Nutzer läuft alles sehr gut, erstes Bild nach 5,9 s (vorher 9,1 s): Zeiger wurde im Original-Modus mit dem Spielausschnitt (851x508) mitverkleinert; `z_draw_cursor` setzt jetzt den vollen
  Bildschirm. Achtung bei Tests: immer Zeiger im Bildschirmfoto mit der Klickstelle vergleichen, nicht nur Spielwerte. OK im Baufenster bei allen Zoomstufen geprüft.
  Menüschrift: Spieltexturen sind vormultipliziert -> Mischung (1, 1-Deckung). `src/z_png.c` packt PNGs mit zlib aus (34 Bilder bitgleich zum Original, Test: Z_PNGTEST).
- Bekannt: in der modernen Oberfläche verdeckt die Minikarte bei 2x Zoom fast das halbe Bild (Original-Verhalten; X schließt sie).

- **v1.0**: Update-Verlauf beginnt mit 1.0. Geprüft am PC: ganze Kampagne (20 Level, beide Oberflächen, Sieg künstlich ausgelöst, `Z_KETTE=/pfad/%d.ppm`),
  Speicher bleibt konstant (Spiel 9 MB, Texturen 18-25 MB; Zuwachs im Prozess kommt nur vom PC-Treiber Mesa), Speichern/Laden/Weiterspielen.
  Nicht geprüft: Mehrspieler (Netz ist stillgelegt), Level 3-20 auf der echten Vita.
- **Patcher** (`patcher/`, `tools/make_patcher.sh` -> `build/Z-Vita-Patcher_1.0.zip`), Vorbild C2-Vita. Eigener Code liegt als `z_main.o` bei, Spielcode entsteht erst
  beim Nutzer. `tests/patcher_linux.sh Z.exe` spielt die Schritte unter Linux nach (Ergebnis: gleicher Code). **Windows-Test steht aus.**
- Öffentliche VPK mit Emulator wie bei C2-Vita gibt es nicht; nur der Patcher wird veröffentlicht.

- Spielverhalten gegen den originalen Maschinencode geprüft (alle 20 Level gleich): `docs/VERGLEICH_ORIGINAL.md`.

**Nächster Schritt:** Nutzer testet den Patcher unter Windows und die damit gebaute VPK. Danach auf Wunsch GitHub-Release (nur Patcher-ZIP, KI-Hinweis im Text).

- **v1.0, Stand 24.12.2026** (Nutzer: bis zur Veröffentlichung bleibt alles 1.0, kein neuer Verlaufseintrag; **Test auf der Vita steht aus**): Mehrspieler für zwei Vitas (`docs/MEHRSPIELER.md`); Abwählen mit kurzem Rechtsklick, Geschütz auch durch
  erneutes Anklicken (im Original bleibt ein Geschütz gewählt, bis man etwas anderes anklickt). Kampagnenvergleich mit dem Original: 284 von 284 gleich.
- Mehrspieler läuft laut Nutzer auf der Vita ("Funktioniert", 24.12.2026). Danach neu, **noch nicht auf der Vita getestet**: Textchat mit eigener Tastatur
  und Sprachchat (`src/z_chat.c`, `docs/MEHRSPIELER.md`), Einstellung "Sprachchat", drei neue belegbare Aktionen.
- Nächster Schritt: Rückmeldung zu Chat und Sprache (Lautstärke, Echo, Verzögerung). Der Patcher hat beim Nutzer unter Windows eine VPK gebaut (25.12.2026).
- **Veröffentlichung:** öffentliches Repo `Paxrisen/z-vita` (Quellen, README, Release-Text). Abgleich von hier mit `tools/sync_public.sh ../z-vita` (kopiert nur, gelöschte
  Dateien dort von Hand entfernen); README, docs und LICENSE werden dort gepflegt. Release-Dateien lädt der Nutzer selbst hoch: `Z-Vita-Patcher_1.0.zip` und
  `Z-Vita-Info_1.0.vpk`. NIE die `Z-Vita_v*.vpk`.
- **Hinweis-VPK für VitaDB:** `info/` (`python3 info/make_screens.py`, dann `cmake -S info -B build/info && cmake --build build/info`). Eigene Kennung ZVIT00002, damit ein
  "Update" in VitaDB nicht das fertige Spiel (ZVIT00001) überschreibt. Auf der Vita noch nicht getestet.
