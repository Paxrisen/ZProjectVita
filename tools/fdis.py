#!/usr/bin/env python3
"""Knappe Disassembly genau einer Funktion: fdis.py Z.exe adresse [von] [bis]"""
import subprocess,sys,re
o=subprocess.run(['python3','tools/zdis.py',sys.argv[1],sys.argv[2],'1500'],capture_output=True,text=True).stdout.splitlines()
r=[]
for l in o:
    if re.search(r'^\w+ int3',l):break
    l=re.sub(r'(byte|dword|word|qword) ptr ',lambda m:{'byte':'b','word':'w','dword':'d','qword':'q'}[m.group(1)],l)
    l=re.sub(r'   ; dw=\w+ f=(\S+) d=\S+',r'  ;f=\1',l)
    if l.split()[1:2]==['nop']:continue
    r.append(l[2:])
a=int(sys.argv[3]) if len(sys.argv)>3 else 0;b=int(sys.argv[4]) if len(sys.argv)>4 else 400
print(len(r));print('\n'.join(r[a:b]))
