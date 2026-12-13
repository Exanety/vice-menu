import struct,mmap,re,itertools
def joaat(s):
    h=0
    for c in s.encode():
        h=(h+c)&0xffffffff; h=(h+(h<<10))&0xffffffff; h^=h>>6
    h=(h+(h<<3))&0xffffffff; h^=h>>11; h=(h+(h<<15))&0xffffffff
    return h
f=open('g/game_scarlett_master.exe','rb'); m=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
known=set()
for t in re.findall(r'<BehaviourFlags>(.*?)</BehaviourFlags>',open('meta/combatbehaviour.meta').read()): known|=set(t.split())
words=open('cands.txt').read().split() if __import__('os').path.exists('cands.txt') else []
cand=known|set(words)
hm={joaat(n):n for n in cand}
off=0x62e6b10; out=[]
while True:
    h,v,p=struct.unpack_from('<IiI',m,off)
    if h==0 and v==-1: break
    out.append((v,h)); off+=12
    if len(out)>400: break
for v,h in out: print(v,hex(h),hm.get(h,'?'))
print(len(out),'entries', sum(1 for v,h in out if h in hm),'named')
