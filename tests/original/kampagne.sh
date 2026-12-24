#!/usr/bin/env bash
# Ganze Kampagne mit Zufallsklicks in Uebersetzung und Original; Spielstand alle 50 Bilder vergleichen.
# Aufruf: tests/original/kampagne.sh spielordner [bilder je level] [original-oberflaeche 0|1]
set -uo pipefail
cd "$(dirname "$0")/../.."; D=$(realpath "$1"); N=${2:-500}; O=${3:-1}; T=$(mktemp -d)
for v in linux original; do ( W=$T/$v; mkdir -p "$W"; cp -rs "$D/." "$W/"; rm -f "$W"/auto* "$W"/save* "$W"/z-vita.* "$W"/medals.txt; printf 'skipintro=1\noriginal=%s\n' "$O" > "$W/z-vita.cfg"
  Z_EXE=$D/Z.exe Z_ZEIT=1798000000 Z_PRUEF=50 Z_DATA=$W/ Z_LEVELBILDER=$N Z_KETTE=$T/$v%d.ppm Z_SCRIPT="60:c,480,113;150:c,480,412;230:c,43,33" build/z_$v > "$T/$v.log" 2>&1; echo "$v Ende $?" ) & done; wait
grep -a ^PRUEF "$T/linux.log" > "$T/a"; grep -a ^PRUEF "$T/original.log" > "$T/b"; echo "Vergleiche: $(wc -l < "$T/a") / $(wc -l < "$T/b"), hoechstes Level $(awk '{print $4}' "$T/a" | sort -n | tail -1)"
if cmp -s "$T/a" "$T/b"; then echo "ALLES GLEICH"; else echo "ERSTER UNTERSCHIED:"; diff "$T/a" "$T/b" | head -4; fi; echo "$T"
