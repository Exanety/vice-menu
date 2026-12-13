import sys
from PIL import Image, ImageDraw, ImageFont
W,H=1920,1080
FONT='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
_img={}
def render(src,dst,crop):
    bg=Image.new('RGBA',(W,H)); d=ImageDraw.Draw(bg)
    for y in range(H):
        t=y/H; d.line([(0,y),(W,y)],fill=(int(235*(1-t)+40*t),int(120*(1-t)+50*t),int(95+95*t),255))
    layer=Image.new('RGBA',(W,H),(0,0,0,0))
    def flush():
        nonlocal bg, layer
        bg=Image.alpha_composite(bg,layer); layer=Image.new('RGBA',(W,H),(0,0,0,0))
    for line in open(src,encoding='utf-8',errors='replace'):
        p=line.rstrip('\n').split(' ')
        if p[0]=='R':
            x,y,w,h=[float(v) for v in p[1:5]]; c=int(p[5],16)
            ov=Image.new('RGBA',(W,H),(0,0,0,0)); ImageDraw.Draw(ov).rectangle([round(x*W),round(y*H),round((x+w)*W)-1,round((y+h)*H)-1],fill=((c>>24)&255,(c>>16)&255,(c>>8)&255,c&255))
            flush(); bg=Image.alpha_composite(bg,ov)
        elif p[0]=='T':
            x,y,size=[float(v) for v in p[1:4]]; c=int(p[4],16); a=int(p[5]); s=' '.join(p[6:])
            px=max(6,int(size*H)); f=ImageFont.truetype(FONT,int(px*0.93))
            ov=Image.new('RGBA',(W,H),(0,0,0,0)); ImageDraw.Draw(ov).text((x*W,y*H+1.079*px),s,font=f,fill=((c>>24)&255,(c>>16)&255,(c>>8)&255,c&255),anchor=['ls','ms','rs'][a])
            flush(); bg=Image.alpha_composite(bg,ov)
        elif p[0]=='I':
            path=p[1]; x,y,w,h,o=[float(v) for v in p[2:7]]
            if path not in _img: _img[path]=Image.open(path).convert('RGBA')
            im=_img[path].resize((max(1,round(w*W)),max(1,round(h*H))),Image.LANCZOS)
            flush(); bg.alpha_composite(im,(round(x*W),round(y*H)))
    flush()
    bg.crop(crop).save(dst)
menu=(20,40,560,770)
for n in sys.argv[1:]:
    crop=(0,0,W,H) if n.startswith('08') else menu
    render(f'run/{n}.txt',f'run/{n}.png',crop)
