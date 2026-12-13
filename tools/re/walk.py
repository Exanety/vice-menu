import struct,json,glob,os,sys
from dec import Doc,SZ
D={int(k):v for k,v in json.load(open('dicts.json')).items()}
def collect(doc, h, o, seen, out, depth=0):
    if depth>12: return
    sz,mems=doc.S[h]
    for m in mems:
        nm,off,ty,sub,refi,extra=m
        if nm==0x100: continue
        p=o+off
        walkval(doc,m,mems,p,seen,out,depth)
def walkval(doc,m,mems,p,seen,out,depth):
    nm,off,ty,sub,refi,extra=m; d=doc.d
    if ty in (74,75,77,21):
        v=struct.unpack_from('<I',d,p)[0]
        if v in D: out.add(D[v])
    elif ty==5: collect(doc,extra,p,seen,out,depth+1)
    elif ty==7:
        ref=struct.unpack_from('<Q',d,p)[0]
        if ref and ref not in seen:
            seen.add(ref); bi=(ref&0xFFF)-1
            if 0<=bi<len(doc.B):
                t=doc.B[bi][0]
                if t in doc.S: collect(doc,t,doc.at(ref),seen,out,depth+1)
    elif ty in (82,92,80):
        e=mems[refi]
        if ty==82: ref=struct.unpack_from('<Q',d,p)[0]; cnt=struct.unpack_from('<H',d,p+8)[0]; q=doc.at(ref)
        elif ty==92: cnt=struct.unpack_from('<I',d,p)[0]; ref=struct.unpack_from('<Q',d,p+8)[0]; q=doc.at(ref)
        else: cnt=extra; q=p
        if q is None: return
        es=doc.elemsize(e) if e[2]!=7 else 8
        for k in range(min(cnt,5000)): walkval(doc,e,mems,q+k*es,seen,out,depth+1)
