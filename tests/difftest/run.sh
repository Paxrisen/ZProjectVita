#!/usr/bin/env bash
# Aufruf aus dem Repo-Ordner: tests/difftest/run.sh /pfad/Z.exe [laeufe]
set -e
EXE=$1; N=${2:-60}; J=$(nproc)
U=$(python3 -c "import unicorn,os;print(os.path.dirname(unicorn.__file__))")
python3 tools/recomp_z.py "$EXE" gen --ohne-haken   # danach fuer das Spiel neu erzeugen
mkdir -p build/x
F="-DZTEST -DZ_FIXED_IMG=0x31230000 -O1 -fno-strict-aliasing -fwrapv -ffp-contract=off -w -Isrc -Igen -I$U/include"
ls gen/*.c tests/difftest/difftest.c | xargs -P"$J" -I{} sh -c "gcc $F -c {} -o build/x/\$(basename {} .c).o"
gcc -o build/difftest build/x/*.o -L"$U/lib" -l:libunicorn.so.2 -Wl,-rpath,"$U/lib" -lm
for i in $(seq 0 $((J-1))); do ./build/difftest "$EXE" "$N" "$i" "$J" > "build/diff_$i.txt" 2>&1 & done; wait || true
grep -h Teil build/diff_*.txt; grep -h FEHLER build/diff_*.txt | head -40 || true
python3 - "$J" <<'P'
import sys
c=[open('build/cov_%d.bin'%i,'rb').read() for i in range(int(sys.argv[1]))]
m=bytes(max(x) for x in zip(*c)); print('Code insgesamt als gleich bestaetigt: %d Bytes (%.1f %%)'%(sum(m),100*sum(m)/447715)); open('build/cov.bin','wb').write(m)
P
