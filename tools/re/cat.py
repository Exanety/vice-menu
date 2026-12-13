from psin import load
import struct,sys,json,os
d,S,B,secs=load(sys.argv[1] if len(sys.argv) > 1 else 'cat/catalog_sp.zmt')  # usage: cat.py catalog_sp.zmt [items.json]
def blk(ref):
    if not ref: return None
    bi=(ref&0xFFF)-1; off=ref>>20
    t,o,n=B[bi]; return t,o+off
def u32(o): return struct.unpack_from('<I',d,o)[0]
def u64(o): return struct.unpack_from('<Q',d,o)[0]
def arr82(o):
    ref=u64(o); cnt=struct.unpack_from('<H',d,o+8)[0]
    if not ref or not cnt: return None,0
    t,p=blk(ref); return p,cnt
items=[]
for i,(t,o,n) in enumerate(B):
    if t==0x101:
        for k in range(n//104):
            p=o+k*104
            key=u32(p); v=p+8
            it=dict(key=key, f0=u64(v), id=u32(v+8), h12=u32(v+12), h16=u32(v+16), h20=u32(v+20), bits=u64(v+24), f32=u64(v+32), h40=u32(v+40), h44=u32(v+44))
            a,c=arr82(v+48); it['tags']=[(u32(a+8*j),u32(a+8*j+4)) for j in range(c)] if a else []
            a,c=arr82(v+64); it['comp']=[(u64(a+16*j),u32(a+16*j+8)) for j in range(c)] if a else []
            a,c=arr82(v+80); it['h80']=[u32(a+4*j) for j in range(c)] if a else []
            items.append(it)
print(len(items))
json.dump(items,open(sys.argv[2] if len(sys.argv) > 2 else 'items.json','w'))
for it in items[:8]: print({k:(hex(v) if isinstance(v,int) else v) for k,v in it.items()})
