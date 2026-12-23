# Original-Oberfläche (1996) – Befunde und Plan

Die Dateien der GOG-Version enthalten die komplette SVGA-Oberfläche (640x480). Format der Bilderbänke
`NSNEWPAN.DAT` (je Sprache), `SHEADBAK.DAT`, `SHEADBI0-4.DAT`: u16 0, u16 Anzahl, dann je Bild {u16 Offset (untere 16 Bit), u16 Höhe, u16 Breite, u16},
danach 8-Bit-Pixel hintereinander; Palette `*.PAL` (768 Bytes, 6 Bit). Farbe 0 = durchsichtig.
- NSNEWPAN: 0 Seitenleiste 96x480, 1–5 Waffen, 15–44 Knöpfe T/B/Z/R/V/G/F/M/A (je 3 Zustände), 36–38 Menü, 45–51 Waffennamen, 52–61 Ziffern,
  62–64 Balken, 68/112/113 untere Leiste 544x32 (3/4/2 Spieler), 81–87 Robotertypen, 88–99 Fahrzeugnamen, 100–111 Fahrzeugbilder
- SHEADBAK: 6 Hintergründe 96x80; SHEADBI0-4: Kopfbilder (Kommandant/Fahrer, animiert)
Geladen bei 0x4620fa: NSNEWPAN -> [0x64d808], SHEADBAK -> [0x64f7bc], SHEADBI0-4 -> [0x64d80c/818/81c/814/804].

Plan: rechts Seitenleiste (Faktor 544/480), unten Leiste, Spielfeld 851x508. Nötig: heutige Anzeige abschalten, Spielfeld verkleinern
(Szenengröße, Mausumrechnung), Zustand auslesen (gewählte Einheit, Waffe, Leben, Gebiete, Zeit), Knöpfe R/V/G/F/B/T/Menü anbinden, Minikarte anklickbar.
Umschaltbar lassen (Original/Modern).
