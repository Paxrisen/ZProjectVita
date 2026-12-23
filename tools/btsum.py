import subprocess,bisect,collections,sys
L=sorted((int(l.split()[0],16),l.split()[2]) for l in subprocess.run(['nm','build/z_linux'],capture_output=True,text=True).stdout.splitlines() if len(l.split())==3 and l.split()[1] in 'tT')
a=[x[0] for x in L];c=collections.OrderedDict()
for l in open(sys.argv[1]):
    if not l.startswith('BT '):continue
    p=l.split();ch=[L[bisect.bisect(a,int(x,16)-1)-1][1] for x in p[4:]];ch=[x for x in ch if x.startswith('f_')][::-1]
    k=' '.join(ch);c.setdefault(k,[0,p[1],p[2],p[3]]);c[k][0]+=1
for k,v in c.items():print(v,k)
