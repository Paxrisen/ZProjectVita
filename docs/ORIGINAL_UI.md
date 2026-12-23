# Original-Oberfläche (1996) – Befunde und Plan

Die Dateien der GOG-Version enthalten die komplette SVGA-Oberfläche (640x480). Format der Bilderbänke
`NSNEWPAN.DAT` (je Sprache), `SHEADBAK.DAT`, `SHEADBI0-4.DAT`: u16 0, u16 Anzahl, dann je Bild {u16 Offset (untere 16 Bit), u16 Höhe, u16 Breite, u16},
danach 8-Bit-Pixel hintereinander; Palette `*.PAL` (768 Bytes, 6 Bit). Farbe 0 = durchsichtig.
- NSNEWPAN: 0 Seitenleiste 96x480, 1–5 Waffen, 15–44 Knöpfe T/B/Z/R/V/G/F/M/A (je 3 Zustände), 36–38 Menü, 45–51 Waffennamen, 52–61 Ziffern,
  62–64 Balken, 68/112/113 untere Leiste 544x32 (3/4/2 Spieler), 81–87 Robotertypen, 88–99 Fahrzeugnamen, 100–111 Fahrzeugbilder
- SHEADBAK: 6 Hintergründe 96x80; SHEADBI0-4: Kopfbilder (Kommandant/Fahrer, animiert)
Geladen bei 0x4620fa: NSNEWPAN -> [0x64d808], SHEADBAK -> [0x64f7bc], SHEADBI0-4 -> [0x64d80c/818/81c/814/804].

## Umsetzung (v0.4, `src/z_ui.c`)
- SELECT schaltet Original/Modern um, gespeichert in `ux0:data/Z/z-vita.cfg` (zoom, original). Standard: Original.
- Spielbild wird auf 851x508 gezeichnet (`z_target`), Seitenleiste und untere Leiste im Maßstab 544/480.
- `HOOK` in `tools/recomp_z.py`: diese Spielfunktionen heißen im erzeugten Code `o_xxx`, `src/z_ui.c` liefert `f_xxx`.
  0x46ade0 = gesamte heutige Anzeige (läuft weiter, `z_supp` verwirft das Zeichnen); 0x468fc0/0x469450/0x46a1a0 Porträtkarte und
  0x4688b0/0x46a3c0 Minikarte werden in die Leiste umgelenkt. 0x4662a0/0x4666c0 Zeichenauftrag nach Bildnummer (0x1c39 = X, wird ausgelassen).
- Klicktabelle des Spiels: 0x499d78 (24 Byte je Eintrag: Rechteck, 3 Funktionen), aktiv über [0x499984]; im Original-Modus eigene Kopie
  nur mit Minikarte und Spielfeld.
- Knöpfe rufen Spielfunktionen: R 0x411fc0, F 0x412450, G 0x4120b0, B 0x411f80, A 0x411f10 (letzte Meldung), Menü 0x411f40; Z = Zoom (eigen).
  Anzahl je Spieler: 0x622de9 / de1 / de5 / ded. Truppenstärke: 0x410510(cl=Spieler) + [0x622ddd+Spieler]. Uhr 0x622d9d-9f.
- Noch nicht umgesetzt: Knopf T, untere Leiste für 3/4 Spieler, Meldungsanzeige; Fabrikfenster im Original-Modus ungeprüft.
