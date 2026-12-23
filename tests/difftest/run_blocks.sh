#!/usr/bin/env bash
# Abschnittstest. Aufruf aus dem Repo-Ordner: tests/difftest/run_blocks.sh /pfad/Z.exe [laeufe]
set -e
EXE=$1; N=${2:-30}; J=$(nproc); G=${GEN:-gen_blk}
U=$(python3 -c "import unicorn,os;print(os.path.dirname(unicorn.__file__))")
[ -n "$GEN" ] || python3 tools/recomp_z.py "$EXE" gen_blk --block
mkdir -p build; O=$(mktemp -d build/b.XXXXXX)
F="-DZTEST -DZ_FIXED_IMG=0x31230000 -O1 -fno-strict-aliasing -fwrapv -ffp-contract=off -w -Isrc -I$G -I$U/include"
ls $G/*.c tests/difftest/blocktest.c | xargs -P"$J" -I{} sh -c "gcc $F -c {} -o $O/\$(basename {} .c).o"
gcc -o build/blocktest $O/*.o -L"$U/lib" -l:libunicorn.so.2 -Wl,-rpath,"$U/lib" -lm
for i in $(seq 0 $((J-1))); do ./build/blocktest "$EXE" "$N" "$i" "$J" > "build/blk_$i.txt" 2>&1 & done; wait || true
grep -h Teil build/blk_*.txt; grep -h FEHLER build/blk_*.txt | head -30 || true
python3 - "$J" <<'P'
import sys,os
c=[open('build/bcov_%d.bin'%i,'rb').read() for i in range(int(sys.argv[1]))]
b=bytes(map(max,*c)) if len(c)>1 else c[0]
print('Abschnittstest: %d Bytes gleich'%sum(b))
if os.path.exists('build/cov.bin'):
    a=open('build/cov.bin','rb').read(); m=bytes(map(max,a,b)); print('Beide Tests zusammen: %d von 447715 Bytes (%.1f %%)'%(sum(m),sum(m)/4477.15)); open('build/cov_all.bin','wb').write(m)
P
