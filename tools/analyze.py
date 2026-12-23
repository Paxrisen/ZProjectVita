#!/usr/bin/env python3
"""Statische Analyse der Z.exe: Funktionen finden, Befehle zaehlen, Importaufrufe, Sprungtabellen.
Aufruf: analyze.py Z.exe [bericht.txt]"""
import pefile,sys,collections,bisect
import capstone as cs
from capstone import x86 as X
p=pefile.PE(sys.argv[1]);B=p.OPTIONAL_HEADER.ImageBase
t=p.sections[0];T0=B+t.VirtualAddress;code=t.get_data()[:t.Misc_VirtualSize];T1=T0+len(code)
img=p.get_memory_mapped_image()
rd=lambda va:int.from_bytes(img[va-B:va-B+4],'little')
intext=lambda v:T0<=v<T1
iat={i.address:(d.dll.decode(),(i.name or b'#%d'%(i.ordinal or 0)).decode()) for d in p.DIRECTORY_ENTRY_IMPORT for i in d.imports}
rel=sorted(B+r.rva for b in p.DIRECTORY_ENTRY_BASERELOC for r in b.entries if r.type==3)
relset=set(rel)
md=cs.Cs(cs.CS_ARCH_X86,cs.CS_MODE_32);md.detail=True
ins={};funcs={B+p.OPTIONAL_HEADER.AddressOfEntryPoint};jt={};bad=[];indirect=collections.Counter()
imp=collections.Counter()
def walk(start):
    st=[start]
    while st:
        a=st.pop()
        while intext(a) and a not in ins:
            i=next(md.disasm(code[a-T0:a-T0+16],a,1),None)
            if i is None: bad.append(a);break
            ins[a]=i;m=i.mnemonic;n=a+i.size;op=i.operands
            if m=='call':
                if op[0].type==X.X86_OP_IMM:
                    if intext(op[0].imm): new.append(op[0].imm)
                elif op[0].type==X.X86_OP_MEM and op[0].mem.disp in iat and not op[0].mem.base: imp[iat[op[0].mem.disp]]+=1
                else: indirect['call']+=1
            elif m=='jmp':
                if op[0].type==X.X86_OP_IMM: a=op[0].imm;continue
                if op[0].type==X.X86_OP_MEM:
                    mm=op[0].mem
                    if mm.disp&0xffffffff in iat: imp[iat[mm.disp]]+=1
                    elif mm.index and mm.scale==4 and intext(mm.disp):
                        k=mm.disp;tab=[]
                        while k in relset and intext(rd(k)) and (not tab or k not in tabstart): tab.append(rd(k));k+=4
                        jt[mm.disp]=tab;tabstart.add(mm.disp);st+=tab
                    else: indirect['jmp']+=1
                else: indirect['jmp']+=1
                break
            elif m.startswith('j') or m.startswith('loop'): st.append(op[0].imm)
            elif m in('ret','retf','int3','hlt','ud2'): break
            a=n
tabstart=set();done=set();new=list(funcs)
def drain():
    while new:
        f=new.pop()
        if f in done: continue
        done.add(f);funcs.add(f);walk(f)
drain()
# Funktionszeiger aus Relokationen (vtables, Rueckrufe)
while True:
    c=[rd(r) for r in rel if intext(rd(r)) and rd(r) not in ins and not any(s<=rd(r)<s+4*len(v) for s,v in jt.items())]
    c=[x for x in c if x not in done and (x%16==0 or code[x-T0-1]in(0xcc,0xc3,0xc2))]
    if not c: break
    new.append(c[0]);drain()
cov=sum(i.size for i in ins.values());tb=sum(4*len(v) for v in jt.values())
# Luecken
gaps=[];e=T0
for a in sorted(ins):
    if a>e: gaps.append((e,a-e))
    e=max(e,a+ins[a].size)
real=[(a,n) for a,n in gaps if any(b not in(0xcc,0x90) for b in code[a-T0:a-T0+n]) and not any(s<=a+3<s+4*len(v)+4 for s,v in jt.items())]
out=open(sys.argv[2],'w') if len(sys.argv)>2 else sys.stdout
P=lambda *a:print(*a,file=out)
P('Funktionen',len(funcs),'Befehle',len(ins),'Codebytes',cov,'von',len(code),'Sprungtabellen',len(jt),'ungueltig',len(bad),'indirekt',dict(indirect))
P('unerklaerte Luecken',len(real),sum(n for _,n in real),[(hex(a),n) for a,n in sorted(real,key=lambda x:-x[1])[:25]])
h=collections.Counter(i.mnemonic for i in ins.values())
P('Mnemonics:',' '.join(f'{k}:{v}' for k,v in h.most_common()))
P('Praefixe fs/gs:',sum(1 for i in ins.values() if i.prefix[1] in(0x64,0x65)))
P('Importaufrufe:');[P(f'  {v:4} {k[0]} {k[1]}') for k,v in imp.most_common()]
P('nie direkt aufgerufen:',[v for a,v in iat.items() if v not in imp])
