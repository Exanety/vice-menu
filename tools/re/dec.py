import struct,sys,json
from psin import load
SZ={1:1,16:1,17:1,96:1,18:2,19:2,32:2,97:2,20:4,21:4,33:4,74:4,75:4,77:4,98:4,22:8,23:8,48:8,50:8,7:8,12:8,79:8,101:8,49:16,51:16,52:16,82:16,92:16,117:16,113:24,53:48,54:64}
class Doc:
    def __init__(s,path):
        s.d,s.S,s.B,s.secs=load(path)
    def at(s,ref):
        if not ref: return None
        bi=(ref&0xFFF)-1
        if bi<0 or bi>=len(s.B): return None
        t,o,n=s.B[bi]; return o+(ref>>20)
    def struct(s,h,o,depth=0):
        sz,mems=s.S[h]; out={}
        i=0
        while i<len(mems):
            m=mems[i]
            if m[0]==0x100: i+=1; continue
            elem=mems[m[4]] if m[2] in (80,82,92,113,117) else None
            out['%08x'%m[0]]=s.val(m,o+m[1],mems,depth)
            i+=1
        return out
    def elemsize(s,e):
        if e[2]==5: return s.S[e[5]][0]
        return SZ.get(e[2],4)
    def val(s,m,o,mems,depth):
        nm,off,ty,sub,refi,extra=m; d=s.d
        if ty==5: return s.struct(extra,o,depth+1)
        if ty in (82,92,80):
            e=mems[refi] if ty!=80 else mems[refi]
            if ty==82: ref=struct.unpack_from('<Q',d,o)[0]; cnt=struct.unpack_from('<H',d,o+8)[0]; p=s.at(ref)
            elif ty==92: cnt=struct.unpack_from('<I',d,o)[0]; ref=struct.unpack_from('<Q',d,o+8)[0]; p=s.at(ref)
            else: cnt=extra; p=o
            if p is None: return []
            es=s.elemsize(e)
            return [s.val(e,p+k*es,mems,depth+1) for k in range(cnt)]
        if ty==113:
            ref=struct.unpack_from('<Q',d,o+8)[0]; cnt=struct.unpack_from('<H',d,o+16)[0]; p=s.at(ref)
            e=mems[refi+1] if False else None
            # node struct = the block's type
            if p is None: return {}
            bi=(ref&0xFFF)-1; nt=s.B[bi][0]; nsz=s.S[nt][0]
            return [s.struct(nt,p+k*nsz,depth+1) for k in range(cnt)]
        if ty in (74,75,77,21): return struct.unpack_from('<I',d,o)[0]
        if ty==20: return struct.unpack_from('<i',d,o)[0]
        if ty==33: return round(struct.unpack_from('<f',d,o)[0],5)
        if ty==1 or ty==17: return d[o]
        if ty==16: return struct.unpack_from('<b',d,o)[0]
        if ty==18: return struct.unpack_from('<h',d,o)[0]
        if ty==19: return struct.unpack_from('<H',d,o)[0]
        if ty in (96,): return d[o]
        if ty==97: return struct.unpack_from('<H',d,o)[0]
        if ty==98: return struct.unpack_from('<I',d,o)[0]
        if ty in (22,23,7,12,79,101): return struct.unpack_from('<Q',d,o)[0]
        n=SZ.get(ty,4); return 'x'+d[o:o+n].hex()
    def root(s,h):
        for (t,o,n) in s.B:
            if t==h: return s.struct(h,o)
if __name__=='__main__':
    D=Doc(sys.argv[1]); h=int(sys.argv[2],16)
    r=D.root(h); json.dump(r,open(sys.argv[3],'w'))
