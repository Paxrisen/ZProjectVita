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
