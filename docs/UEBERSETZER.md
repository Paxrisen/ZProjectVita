# Übersetzer x86 -> C

## Prinzip
- Jede Originalfunktion wird `void f_<adresse>(void)`. Register liegen in `cpu`, innerhalb der Funktion in lokalen Variablen;
  vor/nach Aufrufen wird gesichert/geladen. xmm-Register bleiben in `cpu.x[]`. Der Stapel ist der echte Spielstapel (`esp`).
- Zeiger = echte 32-Bit-Zeiger. Konstanten mit Relokation werden zu `IMG+offset`, das Abbild darf überall liegen.
- Rücksprungadressen werden nur im Test geschrieben (`RA`), sonst nur `esp` angepasst.
- Bedingungen werden direkt aus dem flag-setzenden Befehl gebildet; einzelne Flags nur, wenn sie wirklich gebraucht werden.
- Indirekte Aufrufe: `z_call_ind(ziel)` sucht in `z_functab` (Offset zur Basis), Import-Slots enthalten ihre eigene Adresse.

## Ergebnis (GOG-EXE)
1.589 Funktionen, 129.342 übersetzte Befehle, 233 Sprungtabellen, keine ungeklärten Lücken (Rest: Byte-Tabellen, Füllbytes).
15 Befehle bewusst nicht übersetzt (lösen `z_trap` aus): `__report_gsfailure`-Routinen (0x47271e, 0x47286f) und
unerreichbare Bytes hinter einem Aufruf ohne Rückkehr (0x42c424).

## Tests (Original in unicorn gegen Übersetzung auf x86-64)
- Beide Tests zusammen: 413.983 von 447.715 Codebytes mit gleichem Ergebnis bestätigt (92,5 %).
  Keine Abweichung außer an den 15 oben genannten Stellen.
- Vom Rest sind rund 45 % `call`/`ret` selbst (der Abschnittstest hält davor an). Jede vorkommende Befehlsart ist mindestens
  einmal bestätigt, außer `movsw` (1x) und Befehlen der Absturzroutinen.
- Gegenprobe mit absichtlich eingebauten Fehlern: 43 von 55 veränderten Funktionen erkannt. Der Rest braucht seltene
  Werte (z. B. Gleichstand, negative 16-Bit-Zahlen) oder Abschnitte, die mit Zufallswerten nicht erreichbar sind.
- **Nicht** geprüft: Verhalten auf dem ARM-Prozessor selbst (Rundung, Denormals) und Tempo.
- Tempo-Ideen für später: xmm lokal halten, `cvtdq2ps` nur für das unterste Element, weniger Register sichern.
