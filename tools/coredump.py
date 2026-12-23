import sys,struct,zlib
d=open(sys.argv[1],'rb').read()
if d[:2]==b'\x1f\x8b':
    o=zlib.decompressobj(31);r=b''
    try:r=o.decompress(d)
    except Exception as e:print('unvollstaendig',e)
    d=r
open(sys.argv[2],'wb').write(d);print(len(d),d[:4])
ph,=struct.unpack_from('<I',d,28);n,=struct.unpack_from('<H',d,44)
segs=[]
for i in range(n):
    t,off,va,pa,fs,ms,fl,al=struct.unpack_from('<8I',d,ph+32*i)
    if t==4:
        p=off
        while p<off+fs and p+12<len(d):
            ns,ds,ty=struct.unpack_from('<3I',d,p);nm=d[p+12:p+12+ns].split(b'\0')[0];q=p+12+((ns+3)&~3);b=d[q:q+ds];p=q+((ds+3)&~3)
            print('NOTE',nm,hex(ty),ds)
            if b'THREAD_INFO' in nm:
                c,=struct.unpack_from('<I',b,4);o=8
                for _ in range(c):
                    sz,=struct.unpack_from('<I',b,o);uid,=struct.unpack_from('<I',b,o+4);name=b[o+8:o+40].split(b'\0')[0]
                    print('  thr',hex(uid),name,'stop',hex(struct.unpack_from('<I',b,o+0x74)[0]),'st',hex(struct.unpack_from('<H',b,o+0x30)[0]),'pc',hex(struct.unpack_from('<I',b,o+0x9c)[0]));o+=sz
            if b'THREAD_REG_INFO' in nm:
                c,=struct.unpack_from('<I',b,4);o=8
                for _ in range(c):
                    sz,uid=struct.unpack_from('<II',b,o);print('  reg',hex(uid),' '.join('%x'%x for x in struct.unpack_from('<16I',b,o+8)));o+=sz
            if b'MODULE_INFO' in nm:
                c,=struct.unpack_from('<I',b,4);o=8
                for _ in range(c):
                    ns_,=struct.unpack_from('<I',b,o+0x48-0) if 0 else (0,)
                    name=b[o+0x24:o+0x44].split(b'\0')[0];sg,=struct.unpack_from('<I',b,o+0x4c);o2=o+0x50;L=[]
                    for k in range(sg):
                        sz=struct.unpack_from('<I',b,o2)[0];L.append((hex(struct.unpack_from('<I',b,o2+8)[0]),hex(struct.unpack_from('<I',b,o2+16)[0])));o2+=20
                    o2+=16
                    print('  mod',name,L);o=o2
                    if sg>4:break
    elif t==1:segs.append((va,off,fs,ms))
print(len(segs))
