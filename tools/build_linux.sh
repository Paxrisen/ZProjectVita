#!/usr/bin/env bash
# Linux-Testprogramm: tools/build_linux.sh  (vorher recomp_z.py Z.exe gen) -> build/z_linux
set -e; mkdir -p build/l
F="-DZ_FIXED_IMG=0x31230000 -O1 -g -fno-omit-frame-pointer -fno-strict-aliasing -fwrapv -ffp-contract=off -Isrc -Igen $ZDEF"
for f in gen/*.c $(ls src/z_*.c | grep -v z_vnet) src/plat_linux.c; do o=build/l/$(basename $f .c).o; if [ ! -f $o ] || [ $f -nt $o ] || [ src/z_rt.h -nt $o ] || [ \( src/z_host.h -nt $o -o src/z_port.h -nt $o \) -a "${f#src}" != "$f" ]; then echo $f; fi; done \
 | xargs -r -P"$(nproc)" -I{} sh -c "w=-w; case {} in src/*) w='-Wall -Wno-unused-result -Wno-format-truncation -Wno-pointer-to-int-cast';; esac; gcc $F \$w -c {} -o build/l/\$(basename {} .c).o"
gcc -no-pie -o build/z_linux build/l/*.o -l:libGL.so.1 -l:libEGL.so.1 -l:libvorbisfile.so.3 -l:libz.so.1 -lm
