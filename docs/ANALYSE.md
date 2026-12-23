# Analyse der Z.exe (GOG)

SHA256: `ed5b16c486824c0761235dbdffcb3cda7e9f9df6188186aef7f662981a44e43e` (753.664 Bytes, Bau-Datum laut Datei Juli 2014)

- 32-Bit-Windows, Visual C++ 2012, Basisadresse 0x400000, **Relokationen vorhanden** (24.865).
  Daten können also an beliebiger Adresse liegen; Zeiger werden beim Laden angepasst, keine Adressumrechnung nötig.
- Code: 467.765 Bytes, davon 449.306 automatisch erfasst (96 %). Rund 1.750 Funktionen, 233 Sprungtabellen, 457 indirekte Aufrufe.
  Die Zahlen enthalten etwas Datenmüll (Byte-Tabellen hinter Sprungtabellen, die als Code gelesen wurden).
- Rechnet mit skalarem SSE (float/double), praktisch kein x87. Das passt direkt auf die FPU der Vita.
- Keine Threads und kein DirectX importiert.
- Zeichnet intern in 320x200-Koordinaten über OpenGL 1.x (Vertex-Arrays, glOrtho, Scissor).
- Ton: SDL2_mixer, 22050 Hz, 16 Bit, mono, Puffer 2048. Effekte RAW, Musik OGG.

## Zu ersetzende Schnittstellen
| DLL | Funktionen | Ersatz |
|---|---|---|
| SDL2 | 20 | eigene kleine Schicht (Ereignisse aus Stick/Touch/Tasten) |
| OPENGL32 | 27 | vitaGL |
| SDL2_mixer | 9 | SDL2_mixer für Vita |
| MSVCR110 / MSVCP110 | 67 / 5 | newlib, Startcode entfällt |
| WS2_32 | 9 | zuerst leer; später evtl. Mehrspieler per WLAN |
| KERNEL32 | 9 | trivial |

## Dateien
- `LEVELnn.MAP`, `OBJECTnn.DAT`, `BUILDnn.DAT`, `BRIDGEnn.DAT`, `CPUPLRnn.DAT`: Level 01–20, 26–29, 31
- `*.lproj`: Sprachen de/en/es/fr/it (Sprache, Grafiken `sprites.rsc`)
- `CUTS/*.jvi + *.jvv`: Videos (47 Stück, 265 MB), Kennung „JV00 Compression by John M Phillips“
- Schreibt vermutlich `savedata-%d`, `saveinfo-%d`, `autodata`, `autoinfo`, `prefdata` (aus Texten in der EXE)
- Achtung: Groß-/Kleinschreibung der Dateinamen ist uneinheitlich (unter Linux wichtig)
