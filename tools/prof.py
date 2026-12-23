#!/usr/bin/env python3
"""Auswertung von build/prof.txt (Z_PROF=bild build/z_linux ...)"""
import subprocess,bisect,collections
L=sorted((int(l.split()[0],16),l.split()[2]) for l in subprocess.run(['nm','build/z_linux'],capture_output=True,text=True).stdout.splitlines() if len(l.split())==3 and l.split()[1] in 'tT')
a=[x[0] for x in L];c=collections.Counter();n=0
for l in open('build/prof.txt'):
    v=int(l,16);n+=1;c['extern' if v>L[-1][0]+100000 else L[bisect.bisect(a,v)-1][1]]+=1
print(n,'ms');print(c.most_common(22))
