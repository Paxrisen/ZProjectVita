# Vita-Menü und Zusätze (v0.5)

| Datei | Inhalt |
|---|---|
| `src/z_menu.c` | Menüseiten, Medaillen, Update-Verlauf (`hist[]`, bei jeder Version oben ergänzen), Versionshinweis im Hauptmenü, Einblendungen |
| `src/z_input.c` | Tasten/Sticks/Touch -> Maus und Esc, freie Belegung (`AC_*` in `src/z_port.h`) |
| `src/z_port.c` | Einstellungen (`z-vita.cfg`), Zoom, Haken für Befehle, Hauptmenü und Levelende |
| `tools/make_font.py` | erzeugt `src/z_font.h` aus DejaVu Sans Bold |

- Das Menü hält das Spiel an (eigene Schleife in `z_port_frame`), Hintergrund ist `z_gl_replay()`. Zeichnen zwischen `z_ovl_begin/end` wird nicht aufgezeichnet.
- Im Spiel steht nur Paxrisen als Ersteller; der KI-Hinweis gehört auf GitHub.
- **Auswahl nach Befehl:** Das Originalspiel wählt die Einheit nach jedem Befehl selbst ab. Fünf Befehlsfunktionen: 0x4416b0, 0x441940, 0x441bf0,
  0x441d80, 0x441f50. `ordered()` stellt die Auswahl auf Wunsch wieder her. Standard aus, weil man sonst vor dem Anklicken eigener Gebäude abwählen muss.
- **Levelende:** 0x437170; [0x622ddc] = Verlierer+1, [0x58592a] = erster Aufruf, [0x622c7a] = Level. Testen: Skriptaktion `f,4228f0` (Sieg), `f,422850` (Niederlage).
- **Medaillen:** 25 (8 Bronze, 8 Silber, 8 Gold, 1 Diamant), `ux0:data/Z/medals.txt`: eine Kennung je Zeile, dazu `resets/orders/wins/streak N`.
- **Laden:** `z_slurp()` liest ganze Dateien auf einmal (vorher 1-KB-Häppchen), Ordner werden einmal aufgelistet, damit Fehlversuche nichts kosten
  (ein Levelstart probiert mehrere hundert Pfade). "Intro überspringen" sperrt nur `e_intro.*`; `e_intro2` wird gebraucht.
- Linux-Skriptaktionen neu: `b,maske,bilder` Vita-Tasten, `t,x,y` Touch, `g,adresse,...` Werte zeigen, `f,adresse` Spielfunktion rufen.

## v0.6
- **Videos:** Kopf der `.jvi`: Bildzahl bei 0x54, Bilddauer in ms bei 0x56 (80-84). Alle Tonspuren sind rund 6 s länger als das Bild (Nachlauf), also gilt die Bilddauer.
  Das Spiel zählt feste Schritte und lief nach Ladepausen auseinander. Jetzt: ausgegebene Tonproben -> [0x681570] (Haken 0x4318f0), Schritt genau bei Fälligkeit (`imp_SDL_GetTicks`).
- **Klicks:** (1) Im Original-Modus lag Eintrag 2 der Klicktabelle (moderne Minikarte) unsichtbar über dem Spielfeld; `mapset()` schaltet ihn nur ein, wenn der Zeiger
  auf unserer Karte ist. (2) Das Spiel wertet Klicks erst im nächsten Bild und mit der dann aktuellen Mausposition aus: nach Drücken/Loslassen hält `z_hold` weitere
  Ereignisse zurück, und der Zeiger steht die ersten 0,25 s eines Drucks still. Geprüft: 4 Zoomstufen x 2 Oberflächen, Abweichung höchstens 3 Pixel.
- **Menügrafik:** Texturnummern des Spiels: Knöpfe [0x4a5f6c], Rahmen links/breit/rechts [0x4a60e4]/[0x4a60e0]/[0x4a60dc], Infofeld [0x4a5f68]; Schriften [0x6815cc] groß,
  [0x6816d8] mittel, [0x6816d0] klein (Aufbau siehe `line()` in `z_menu.c`). Nichts davon liegt im Repo, alles kommt zur Laufzeit aus den Dateien des Nutzers.
- **Hauptmenü:** 0x427310; Zeilenmaße 0x475e94 (Beginn), 0x475e60 (Abstand), 0x475e34 (Höhe) werden nur während des Zeichnens verkleinert.
