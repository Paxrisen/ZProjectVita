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

## Stand 23.12.2026
- Werkzeugtest-VPK (vitaGL, Shader) läuft auf der Vita des Nutzers.
- Etappe 1 fertig: kompletter Spielcode übersetzt, kompiliert für x86-64 (Test) und Vita (~1 MB, ~1:40 min).
- Es gibt noch keine Laufzeit, das Spiel startet noch nicht.

**Nächster Schritt:** Etappe 2. Laufzeit unter `src/`: EXE-Abbild aus `Z.exe` laden (`z_image`, Relokationen, Import-Slots =
eigene Adresse), `z_call_ind`, `z_trap`, Importfunktionen `imp_*` (Argumente ab `M32(cpu.esp+4)`, danach `esp += 4`, bei stdcall plus Argumente;
Tabelle `SC[]` in `tests/difftest/difftest.c`). Zuerst unter Linux mit Software-GL starten, alle Zeiger unter 4 GB halten.
Dafür werden die Spieldateien aus `C:\Games\Z` gebraucht (Videos zuerst weglassen).
