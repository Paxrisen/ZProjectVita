#!/usr/bin/env bash
# Stresstest unter Linux: tools/monkey.sh spielordner bilder start1 start2 ...
D=$1; N=$2; shift 2
for i in "$@"; do W=$(mktemp -d /tmp/mk.XXXX); cp -rs "$D"/. "$W"/
 (Z_DATA=$W/ Z_EXE=$D/Z.exe Z_MONKEY=$i Z_SCRIPT="60:c,480,120;$N:q" timeout 1500 build/z_linux > "$W/log.txt" 2>&1; echo "Lauf $i rc $? $(tail -1 "$W/log.txt" | cut -c1-80) $W $(grep -hE 'ABBRUCH|GL-Fehler|Aufruf ins' "$W/log.txt" | head -3)") &
 while [ "$(jobs -r | wc -l)" -ge "$(nproc)" ]; do sleep 1; done
done; wait
