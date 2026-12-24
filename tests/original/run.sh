#!/usr/bin/env bash
# Baut build/z_original (originaler Maschinencode im Emulator). Vorher tools/build_linux.sh. Aufruf aus dem Repo-Ordner.
set -euo pipefail
U=$(python3 -c "import unicorn,os;print(os.path.dirname(unicorn.__file__))"); mkdir -p build/uc
python3 - <<'P'
import re
h=open('gen/z_funcs.h').read(); f=re.findall(r'void f_([0-9a-f]+)\(void\);',h); o=re.findall(r'void o_([0-9a-f]+)\(void\);',h); s=set(o)
t='#include "z_rt.h"\nvoid z_uc_call(u32);\n'
t+=''.join('void %s_%s(void){z_uc_call(0x%x);}\n'%('o' if a in s else 'f',a,int(a,16)-0x400000) for a in f)
t+='const u32 z_hookrva[]={%s};const int z_nhooks=%d;\n'%(','.join('0x%x'%(int(a,16)-0x400000) for a in o),len(o)); open('build/uc/stubs.c','w').write(t)
P
F="-DZ_FIXED_IMG=0x31230000 -O2 -fno-strict-aliasing -fwrapv -w -Isrc -Igen -I$U/include"
gcc $F -c build/uc/stubs.c -o build/uc/stubs.o; gcc $F -c tests/original/uc.c -o build/uc/uc.o
gcc -no-pie -o build/z_original build/uc/*.o build/l/z_table.o build/l/z_{chat,core,gl,input,libc,menu,net,png,port,sdl,ui}.o build/l/plat_linux.o -L"$U/lib" -l:libunicorn.so.2 -Wl,-rpath,"$U/lib" -l:libGL.so.1 -l:libEGL.so.1 -l:libvorbisfile.so.3 -l:libz.so.1 -lm
