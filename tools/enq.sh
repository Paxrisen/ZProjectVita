#!/bin/bash
# enq.sh "script" bild f_a f_b ... : zeigt, wie viele Zeichenauftraege (0x49c640) jede aufgerufene Unterfunktion anfuegt
S="$1"; F=$2; shift 2
python3 - "$@" > /tmp/enq.gdb <<'P'
import re,sys,glob
src={}
for f in glob.glob('gen/z_*.c'):
    for m in re.finditer(r'^void (f_\w+)\(void\)\{(.*?)^\}',open(f).read(),re.S|re.M):src[m.group(1)]=m.group(2)
L=[]
for r in sys.argv[1:]:
    for c in re.findall(r'\b(f_\w+)\(\);',src[r]):
        if c not in L:L.append(c)
print('set pagination off\nset confirm off\nbreak plat_swap if frame==%s\nrun >/dev/null 2>&1\ndelete'%'$FR')
for c in L:print('break %s\ncommands\nsilent\nprintf "E %s %%d\\n",*(int*)(0x31230000+0x9c640)\ncont\nend'%(c,c))
print('break plat_swap\ncont\nquit')
P
sed -i "s/\$FR/$F/" /tmp/enq.gdb
Z_SCRIPT="$S" timeout 120 gdb -q -batch -x /tmp/enq.gdb build/z_linux 2>/dev/null | grep "^E " | python3 -c "
import sys
L=[l.split()[1:] for l in sys.stdin];p=None
for n,v in L:
    v=int(v)
    if p and v!=p[1]:print(p[0],p[1],'->',v)
    p=(n,v)
print('ende',p)"
