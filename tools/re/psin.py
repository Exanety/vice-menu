import struct,sys
def load(path):
    d=open(path,'rb').read()
    secs={};p=0
    while p+8<=len(d):
        n=struct.unpack('>I',d[p+4:p+8])[0]
        if n<8 or p+n>len(d): break
        secs[d[p:p+4]]=(p,n); p+=n
    o,n=secs[b'LSCH']; body=d[o+8:o+n]
    hdrs=[];q=0
    while q+32<=len(body) and body[q+16:q+24]==b'\xaa'*8:
        hdrs.append((struct.unpack_from('<I',body,q)[0],struct.unpack_from('<I',body,q+24)[0],struct.unpack_from('<H',body,q+30)[0]))
        q+=32
    structs={}
    for name,sz,cnt in hdrs:
        mems=[]
        for _ in range(cnt):
            nm,off=struct.unpack_from('<II',body,q); ty=body[q+8]; sub=body[q+9]; refi,extra=struct.unpack_from('<HI',body,q+10)
            mems.append((nm,off,ty,sub,refi,extra)); q+=16
        structs[name]=(sz,mems)
    blocks=[];p=8;hs=[]
    while p+16<=len(d) and d[p+8:p+16]==b'\xaa'*8:
        hs.append(struct.unpack_from('<II',d,p)); p+=16
    at=(8+16*len(hs)+15)//16*16
    for t,n in hs:
        blocks.append((t,at,n)); at=(at+n+15)//16*16
    return d,structs,blocks,secs
if __name__=='__main__':
    d,structs,blocks,secs=load(sys.argv[1])
    print('blocks',len(blocks),[ (hex(t),n) for t,_,n in blocks[:40]])
    for k,(sz,m) in structs.items():
        print('struct',hex(k),'size',sz)
        for mm in m: print('   ',hex(mm[0]),'off',mm[1],'ty',mm[2],'sub',mm[3],'ref',mm[4],'extra',hex(mm[5]))
