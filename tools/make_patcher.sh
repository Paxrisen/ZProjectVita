#!/usr/bin/env bash
# Baut build/Z-Vita-Patcher_<ver>.zip. Vorher muss die normale Vita-Fassung gebaut sein (build/vita).
# Im Paket: Uebersetzer, eigener Code als fertige Objektdatei, LiveArea. KEIN Spielcode; der entsteht erst beim Nutzer aus dessen Z.exe.
set -euo pipefail
cd "$(dirname "$0")/.."
V=1.0; CC=arm-vita-eabi-gcc; L=$(dirname "$($CC -print-libgcc-file-name)"); A=$VITASDK/arm-vita-eabi/lib
O=build/vita/CMakeFiles/zvita.dir; P=build/patcher/Z-Vita-Patcher; rm -rf build/patcher; mkdir -p $P/data/obj $P/data/pkg $P/data/py
arm-vita-eabi-ld -r -o $P/data/obj/z_pre.o $L/crti.o $L/crtbegin.o $A/crt0.o
arm-vita-eabi-ld -r -o $P/data/obj/z_post.o $L/crtend.o $L/crtn.o
# was der uebersetzte Code und die Startdateien von aussen brauchen, muss schon in z_main.o liegen
arm-vita-eabi-nm $O/gen/*.obj | awk '$1=="U"{print $2}' | sort -u > build/patcher/u1; arm-vita-eabi-nm $O/gen/*.obj | awk 'NF==3{print $3}' | sort -u > build/patcher/d1
arm-vita-eabi-nm $P/data/obj/z_pre.o $P/data/obj/z_post.o | awk '$1=="U"{print $2}' | sort -u > build/patcher/u2
US=$( (comm -23 build/patcher/u1 build/patcher/d1; cat build/patcher/u2; printf '%s\n' __aeabi_ldivmod __aeabi_uldivmod __aeabi_l2d __aeabi_l2f __aeabi_ul2d __aeabi_d2lz __aeabi_f2lz __aeabi_idivmod __aeabi_uidivmod memcpy memset memmove) | grep -vE '^(__TMC_END__|_init|_fini|_start|__exidx|__(preinit|init|fini)_array)' | sort -u | sed 's/^/-u /' | tr '\n' ' ')
LIBS=$(sed 's/.*-o zvita//' $O/link.txt)
arm-vita-eabi-ld -r -o $P/data/obj/z_main.o $US -L$A -L$L $O/src/*.obj --start-group $LIBS -lgcc -lc -lpthread $(ls $A/libSce*_stub.a | grep -E 'Sce(LibKernel|Iofilemgr|Processmgr|KernelThreadMgr|Sysmem|Rtc|Net|NetCtl|KernelModulemgr|KernelDmacMgr)_stub\.a') --end-group
cp tools/recomp_z.py src/z_rt.h $P/data/
[ -d build/whl ] || pip download -q --no-deps --platform win_amd64 --only-binary=:all: --python-version 312 -d build/whl capstone==5.0.9 pefile==2024.8.26
for w in build/whl/*.whl; do python3 -m zipfile -e "$w" $P/data/py; done
rm -rf $P/data/py/capstone/include $P/data/py/include
cp patcher/data/patcher.ps1 patcher/data/entpacken.py $P/data/; cp patcher/*.bat patcher/LIESMICH_README.txt THIRD-PARTY-NOTICES.md $P/; cp -r pkg/sce_sys $P/data/pkg/
# Sicherung: kein uebersetzter Spielcode im Paket
if arm-vita-eabi-nm $P/data/obj/z_main.o | grep -qE ' [Tt] [fo]_4[0-9a-f]{5}$' && arm-vita-eabi-nm $P/data/obj/z_main.o | grep -E ' [Tt] f_4' | awk '{print $3}' | while read f; do grep -qhE "^void $f\(void\)" src/*.c || { echo "Spielcode im Paket: $f"; exit 1; }; done; then :; fi
(cd build/patcher && rm -f ../Z-Vita-Patcher_$V.zip && zip -qr -9 ../Z-Vita-Patcher_$V.zip Z-Vita-Patcher)
ls -la build/Z-Vita-Patcher_$V.zip
