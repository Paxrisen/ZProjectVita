#!/usr/bin/env python3
"""Disassembly mit Importnamen/Strings. dis.py Z.exe adresse [anzahl] | dis.py Z.exe xref importname|adresse"""
import pefile,capstone,sys
p=pefile.PE(sys.argv[1]);B=0x400000;m=bytes(p.get_memory_mapped_image()).ljust(p.OPTIONAL_HEADER.SizeOfImage,b'\0')
iat={i.address:(i.name or b'ws_%d'%(i.ordinal or 0)).decode() for d in p.DIRECTORY_ENTRY_IMPORT for i in d.imports}
md=capstone.Cs(3,4)
def note(s):
    import re;r=[]
    for h in re.findall(r'0x[0-9a-f]{6}\b',s):
        v=int(h,16)
        if v in iat:r.append(iat[v])
        elif 0x474000<=v<0x4a6000:
            z=m[v-B:v-B+60].split(b'\0')[0]
            if len(z)>2 and all(31<c<127 for c in z):r.append(repr(z.decode()))
            else:
                import struct;r.append('dw=%x f=%g d=%g'%(struct.unpack_from('<I',m,v-B)[0],struct.unpack_from('<f',m,v-B)[0],struct.unpack_from('<d',m,v-B)[0]))
    return '   ; '+', '.join(r) if r else ''
def show(a,n):
    for i in md.disasm(m[a-B:a-B+n*8],a,n):print('%x %s %s%s'%(i.address,i.mnemonic,i.op_str,note(i.op_str)))
if sys.argv[2]=='xref':
    t=sys.argv[3];v=[a for a,n in iat.items() if n==t];v=v[0] if v else int(t,16)
    b=v.to_bytes(4,'little');k=m.find(b,0x1000)
    while 0<=k<0x73400:print(hex(k+B));k=m.find(b,k+1)
    for k in range(0x1000,0x73335):
        if m[k] in(0xe8,0xe9) and (k+5+int.from_bytes(m[k+1:k+5],'little',signed=True))==v-B:print('call',hex(k+B))
else: show(int(sys.argv[2],16),int(sys.argv[3]) if len(sys.argv)>3 else 60)
