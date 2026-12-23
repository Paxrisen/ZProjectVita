#!/usr/bin/env bash
# Spielt die Schritte von patcher.ps1 unter Linux nach: tests/patcher_linux.sh Z.exe
set -euo pipefail
cd "$(dirname "$0")/.."; D=$PWD/build/patcher/Z-Vita-Patcher/data; W=$(mktemp -d); mkdir -p "$W/gen" "$W/obj"
python3 -I -c "
import sys,runpy,capstone
sys.argv=['recomp_z.py','$1','$W/gen']; runpy.run_path('$D/recomp_z.py',run_name='__main__')" | tail -2
F="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -mthumb -O2 -fno-strict-aliasing -fwrapv -ffp-contract=off -w -I$D -I$W/gen -c"
ls "$W"/gen/z_*.c | xargs -P2 -I{} sh -c "arm-vita-eabi-gcc $F {} -o $W/obj/\$(basename {} .c).o"
arm-vita-eabi-gcc -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -mthumb -nostdlib -nostartfiles -Wl,-q -Wl,-z,nocopyreloc "$D/obj/z_pre.o" "$D/obj/z_main.o" "$W"/obj/*.o -lgcc "$D/obj/z_post.o" -o "$W/z.elf"
vita-elf-create "$W/z.elf" "$W/z.velf"; vita-make-fself -c "$W/z.velf" "$W/eboot.bin"
vita-mksfoex -s TITLE_ID=ZVIT00001 -s APP_VER=01.00 Z-Vita "$W/param.sfo"
S=$D/pkg/sce_sys; a=(); for f in icon0.png pic0.png livearea/contents/bg.png livearea/contents/startup.png livearea/contents/template.xml; do a+=(-a "$S/$f=sce_sys/$f"); done
vita-pack-vpk -s "$W/param.sfo" -b "$W/eboot.bin" "${a[@]}" build/Z-Vita_1.0_patchertest.vpk
diff -rq "$W/gen" gen | grep -v bericht || true; arm-vita-eabi-size "$W/z.elf" build/vita/zvita; echo "$W"
