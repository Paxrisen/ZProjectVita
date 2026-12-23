#!/usr/bin/env python3
"""Zu Adressen die enthaltende Funktion nennen: fof.py adresse ..."""
import re,bisect,sys
f=sorted(int(m,16) for m in re.findall(r'\bf_([0-9a-f]{6})\(void\)',open('gen/z_funcs.h').read()))
for x in sys.argv[1:]:print(x,'in',hex(f[bisect.bisect(f,int(x,16))-1]))
