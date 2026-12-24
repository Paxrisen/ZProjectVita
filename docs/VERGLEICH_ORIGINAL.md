# Verhält sich das Spiel wie das Original?

`tests/original/run.sh` baut `build/z_original`: derselbe Aufbau wie `build/z_linux`, aber der **originale Maschinencode** der Z.exe läuft im
Emulator (unicorn) statt der Übersetzung. Gleiche Eingaben, gleiche Uhr (`Z_ZEIT`), gleiche Zufallszahlen -> Spieldaten müssen Byte für Byte gleich sein.

- `tests/original/kampagne.sh spielordner 500 1`: 20 Level, Zufallsklicks, 424 Vergleiche von je 2,1 MB: **alle gleich** (24.12.2026, Original-Oberfläche).
- Ansturm auf die Festung in Level 1 (3 Trupps sofort losschicken): Sieg nach 138 s, in beiden gleich.
- Festungsgeschütz: Reichweite 30 (Feld +4), Entfernung in 8-Punkte-Schritten mal 2 -> schießt erst ab 120 Punkten (0x44c610). Das ist Spielverhalten, kein Fehler.
- Grenzen: Die eigene Schicht (Dateien, Ton, Eingabe, Haken) ist in beiden dieselbe und wird hier nicht geprüft; ebenso der Unterschied Linux/Vita-Prozessor.
- Werkzeuge: `Z_WACHE=von,bis,r|w` (wer liest/schreibt), `Z_PUNKT=adr,...` (Register an einer Stelle), `Z_PRUEF=n` (Prüfsummen).
