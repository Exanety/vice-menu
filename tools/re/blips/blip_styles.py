"""Lists GTA VI's blip styles: the icon, colour and size each one draws, from the game's own data.

  python blip_styles.py blip_data.zmt main_colortable.zmt names.txt [more_names.txt ...]

Extract the two files with vicerpf (tools/bin/vicerpf, run from the game folder):
  vicerpf extract data.rpf -o out -r -p '*blip_data*'         -> data/ui/loose/map/data/blip_data.zmt
  vicerpf extract data.rpf -o out -r -p '*main_colortable*'   -> data/ui/loose/main_colortable.zmt
names.txt: tools/bin/names.txt.gz unpacked (and any other name lists). Names are matched by joaat, so a style,
icon or colour no list names prints as its hash; candidate names are tried from the lists' words with the
prefixes the game uses (blip_style_, blip_, blip_modifier_, color_). See research/map/BLIPS.md.

blip_data.zmt (PSIN): block 0x100 is the icon table (name hash -> definition), 0x102 the style table (name hash
-> parent style + a list of components); component 7c8747c8 is the icon, dee924e6 the colour (a colour name hash),
bc99cbff the size. main_colortable.zmt: block 0x100, name hash -> 4 RGBA colours (normal, then the colour-blind modes).
"""
import os, re, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from psin import load

def joaat(s):
    h = 0
    for c in s.lower().encode('latin-1', 'ignore'):
        h = (h + c) & 0xFFFFFFFF; h = (h + (h << 10)) & 0xFFFFFFFF; h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF; h ^= h >> 11; return (h + (h << 15)) & 0xFFFFFFFF

def main():
    blip, coltab, lists = sys.argv[1], sys.argv[2], sys.argv[3:]
    d, S, B, _ = load(blip)
    icons, styles = {}, {}
    for t, o, n in B:
        if t == 0x100:
            for i in range(n // 16): icons[struct.unpack_from('<I', d, o + i * 16)[0]] = 1
        if t == 0x102:
            for i in range(n // 40): styles[struct.unpack_from('<I', d, o + i * 40)[0]] = o + i * 40 + 8
    cd, CS, CB, _ = load(coltab)
    colours = {}
    for t, o, n in CB:
        if t == 0x100:
            for i in range(n // 20): colours[struct.unpack_from('<I', cd, o + i * 20)[0]] = cd[o + i * 20 + 4:o + i * 20 + 8].hex().upper()
    names, words = {}, set()
    for path in lists:
        for line in open(path, encoding='latin-1'):
            n = line.strip()
            if not n: continue
            names.setdefault(joaat(n), n)
            for w in re.split(r'[/_\.\-\s]+', n.lower()):
                if 1 <= len(w) <= 20 and re.fullmatch(r'[a-z0-9]+', w): words.add(w)
    targets = set(icons) | set(styles) | set(colours)
    for w in words:
        for p in ('blip_style_', 'blip_', 'blip_modifier_', 'color_'):
            h = joaat(p + w)
            if h in targets: names[h] = p + w
    nm = lambda h: names.get(h, '%08x' % h)
    def at(ref):
        bi = (ref & 0xFFF) - 1
        if ref == 0 or bi < 0 or bi >= len(B): return None
        t, o, n = B[bi]; return t, o + (ref >> 20)
    def field(t, o, member):
        return o + [m[1] for m in S[t][1] if m[0] == member][0]
    def effective(h):
        icon = colour = size = None; chain = []; seen = set()
        while h and h not in seen and h in styles:
            seen.add(h); chain.append(nm(h)); b = styles[h]
            parent = struct.unpack_from('<I', d, b)[0]
            cnt = struct.unpack_from('<I', d, b + 8)[0]; arr = at(struct.unpack_from('<Q', d, b + 16)[0])
            for i in range(cnt if arr else 0):
                x = at(struct.unpack_from('<Q', d, arr[1] + 8 * i)[0])
                if not x: continue
                t, o = x
                if t == 0x7c8747c8 and icon is None: icon = struct.unpack_from('<I', d, field(t, o, 0xf4e53011))[0]
                if t == 0xdee924e6 and colour is None: colour = struct.unpack_from('<I', d, field(t, o, 0xf4e53011))[0]
                if t == 0xbc99cbff and size is None: size = round(struct.unpack_from('<f', d, field(t, o, 0xf4e53011))[0], 2)
            h = parent
        return icon, colour, size, chain
    print('%-42s %-26s %-24s %-8s %-5s %s' % ('style', 'icon', 'colour', 'RGBA', 'size', 'inherits'))
    for h in sorted(styles, key=nm):
        if re.fullmatch(r'[0-9a-f]{8}', nm(h)): continue
        i, c, s, ch = effective(h)
        print('%-42s %-26s %-24s %-8s %-5s %s' % (nm(h), nm(i) if i else '-', nm(c) if c else '-',
              colours.get(c, '') if c else '', s if s is not None else '-', ' > '.join(ch[1:])))
    print('\nicons named: ' + ' '.join(sorted(nm(h) for h in icons if not re.fullmatch(r'[0-9a-f]{8}', nm(h)))))

if __name__ == '__main__':
    main()
