# Mehrspieler

## Was in der GOG-Fassung steckt
- Vollständiger Netzmodus für **zwei Spieler** (Rot gegen Blau) samt Lobby, Texten in allen Sprachen und fünf eigenen Karten:
  Auswahlliste -> Level 2, 28, 31, 27, 29 (Tabelle `0x4936e0`). Level 26 liegt bei, ist aber nicht in der Liste.
- Er ist abgeschaltet: `[0x62b3a2]` (Mehrspieler erlaubt) und `[0x5849fb]` (Lobby öffnen) werden im Spiel nie auf 1 gesetzt, es gibt keinen Menüpunkt.
- Original-Verbindung: UDP Port 34343, Adresse der Gegenstelle aus `IP.txt`.
- **Gleichschritt**: beide rechnen dasselbe Spiel, übertragen werden nur Befehle (max. 16 je Paket, je 44 Byte). Ein Befehl gilt 20 Schritte später,
  ein Rechner wartet, wenn die Gegenstelle 20 Schritte zurückliegt. Verlorene Pakete werden im Original nicht wiederholt.

| Adresse | Bedeutung |
|---|---|
| `0x622dc4` | Mehrspieler läuft; `0x622dc2` eigener Spieler (0 Rot = Host, 1 Blau) |
| `0x4d0786` | 1 verbinden, 2 Verbindung weg, 3 Rollen verteilt, 4/5 Karte gewählt, 6 bereit |
| `0x64d7c4` | Bildschirm: 0x13 Level, 0x1c Warten, 0x1d Kartenwahl, 0x1e Laden, 0x1f Bereit, 4/0x18 Auswertung, 7 Hauptmenü |
| `0x680cc8` | Netzzustand 3 Hallo, 4 Los ziehen, 2 läuft |
| `0x681018` / `0x680d20` | eigener / fremder Spielschritt; Paket 0x2f8 Byte ab `0x681018` |
| `0x681320` | Los; im Original immer gleich, hier Host 2, Gast 1 |
| `0x46c030`, `0x46c170`, `0x46c510` | verbinden, empfangen, Bildschritt mit Senden |
| `0x45ebd0`, `0x45ed60`, `0x45f070` | Befehl einreihen, fällige Befehle ausführen, Befehl anwenden |

## Umsetzung
- `src/z_net.c`: Winsock-Ersatz mit verlustfreier Verbindung (jedes Datagramm enthält alle unbestätigten Nachrichten), Ablauf, Verbindungsverlust.
- `src/z_vnet.c`: Ad-hoc, gleiches WLAN, Internet mit Code (STUN, UPnP); aus RAP-Vita übernommen. Eigener Netzfaden.
- Verzögerung: `IMMVAR` in `recomp_z.py` ersetzt die 20 durch `z_delay`: 5 Schritte (0,3 s) lokal, 10 über das Internet. Muss auf beiden Seiten gleich sein.
- Start nur aus dem Hauptmenü: Vita-Menü -> Mehrspieler. Der Host wählt die Karte. Medaillen zählen im Mehrspieler nicht.

## Chat (`src/z_chat.c`)
- Nichts hält das Spiel an: Fenster und Tastatur sind Einblendungen in `z_overlay`, die Eingabe wird in `z_input` abgezweigt. Ist die Tastatur offen, gehören ihr
  Tasten, Steuerkreuz und linker Stick; rechter Stick (Karte) und Touch neben der Tastatur steuern weiter das Spiel.
- Aufruf: SELECT+R Chat, SELECT+L Mikrofon, die zwei Knöpfe oben in der Mitte, Vita-Menü -> Mehrspieler oder eigene Tastenbelegung (auch "Sprechen (halten)").
- Text: bis 60 Zeichen, eigenes Paket `PK_SIDE+SD_CHAT` mit Sitzung und Nummer, wird alle 300 ms wiederholt, bis `SD_ACK` kommt.
- Sprache: Mikrofon 16 kHz -> 8 kHz mu-law, 256 Byte je 32 ms, Stille wird nicht gesendet, 0,11 s Vorrat beim Empfänger, Spielton wird dabei leiser.
  Das Mikrofon wird erst beim ersten Einschalten geöffnet und am Ende der Partie geschlossen.
- Test: `tests/chat/sprache.c` (Sprachweg mit schwankender Laufzeit und Verlust); im Linux-Programm liefert das Mikrofon einen 400-Hz-Ton.

## Test am PC
Zwei Programme verbinden sich über 127.0.0.1: `Z_NET=35000,35001[,Verlust%]` und `Z_NET=35001,35000`, Skriptaktion `100:n` startet die Lobby.
`Z_GLEICH=1` schreibt je Spielschritt eine Prüfsumme über alle Einheiten, `Z_MPENDE=n` lässt Rot in Schritt n gewinnen.
Ergebnis: alle fünf Karten mit Zufallsklicks auf beiden Seiten, verschiedenen Oberflächen und Zoomstufen, bis 15 % Paketverlust: je rund 1900 Schritte ohne Abweichung.
Geprüft auch: Sieg/Niederlage, zweite Partie danach, Abbruch der Gegenstelle. **Nicht geprüft:** die echte Funkverbindung (nur auf zwei Vitas möglich).
