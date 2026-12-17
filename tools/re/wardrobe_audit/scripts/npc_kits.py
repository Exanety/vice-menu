"""NPC kit pieces: decodes the game's ped kit files (`.#kit`, packs/base/data/character_kits_streamed.rpf) and writes
wardrobe_audit/npc_kit_items.json, the pieces NPC kits put on that the Wardrobe's catalog (kItems) and Extra Pieces
(kExtras) don't have, for gen_wardrobe2.py (kind 4).

A kit file is a paged resource (`PRD0`, version 0x7a) whose virtual base 0x50000000 is file offset 0 once decoded:
  0x20  u32 root block number (1-based)
  0x28  u64 struct table   (32 bytes each: name hash, signature, flags, 0, u64 member table, u32 size, u16 0, u16 count)
  0x30  u64 enum table     (32 bytes each: name hash, signature, u64 value table (16 bytes per value), u32 count)
  0x38  u64 block table    (16 bytes each: struct name hash, u32 byte size, u64 address)
  0x48  u16 structs, u16 enums, u16 blocks, u16 -
Members are 16 bytes: u32 name hash, u32 offset, u8 type, u8 sub, u16 element member index, u32 extra (a struct's
hash, an inline array's count, or a map's key / value member indexes). Types: 0x05 struct, 0x07 pointer, 0x11 bool,
0x14 s32, 0x15 u32, 0x21 float, 0x4a u32 hash, 0x4f u64 hash, 0x50 inline array, 0x5c array (u32 count, u32 capacity,
u64 reference), 0x60 u8 enum, 0x65 u32 enum, 0x71 map (u64 -, u64 reference, u16 count, u16 capacity: nodes are the
block's struct). References inside the data are (offset << 20) | block number (1-based), not addresses.

The root (8dcb4cf5) holds piece definitions (f795e8ba, 88 bytes) and outfits (a9d57751, 80 bytes):
  definition: 65121749 item id, 080eec39 parent item id (a child takes its parent's drawables: the tag variants the
              catalog and the outfits use), ebacf18c records (37e52277, 184 bytes), b53667be MetaPed category,
              12f85293 tags (map: tag group -> tag values)
  record:     3eaddcd7 pack (joaat "base" 44e21c90 or a style), 46d26d93 tint (ARGB), e7cb9e1b asset (147fdab5):
              41acf8eb drawable (name64 of e.g. "costumeanimal_mr1_004_regular_ws00_full"), d689b17f / 9d1000d8
              material hashes, b70a22c1 texture map; 1d52bc91 a slot hash, 83698d93 hashes
  outfit:     65121749 outfit name, fb5bb20d pieces (67e54cb2: 65121749 item, 3eaddcd7 pack), 3cba3fe6 weight
Item ids are global: one item has the same drawables in every kit that defines it. The game's own piece key is
(item, pack, body): an outfit's (item, pack) is what the game itself puts on an NPC, and the Wardrobe's extra pieces
are worn the same way (wardrobe.cpp extraKey).

File names are name64 (MurmurHash3 x64 128, seed 0, low 64 bits) of the lower-case ped model name (a few are plain).

usage: python3 npc_kits.py KIT_DIR wardrobe_catalog.inc names.txt.gz peds.txt OUT.json [--peds-json peds.json]
       [--categories research/wardrobe/metaped_categories.txt]
"""
import collections
import gzip
import json
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import piece_names as PN  # noqa: E402

BASE_PACK = 0x44E21C90  # joaat("base")
NAT = lambda t: [int(x) if x.isdigit() else x for x in re.split(r'(\d+)', t)]

# ---- hashes ------------------------------------------------------------------------------------------------------
M64 = (1 << 64) - 1


def _rotl(x, r):
    return ((x << r) | (x >> (64 - r))) & M64


def _fmix(k):
    k ^= k >> 33
    k = (k * 0xff51afd7ed558ccd) & M64
    k ^= k >> 33
    k = (k * 0xc4ceb9fe1a85ec53) & M64
    return k ^ (k >> 33)


def name64(s):
    """MurmurHash3 x64 128 (seed 0) of the lower-case name, low 64 bits: banshee -> 4892be1f9e76de37."""
    data = s.lower().encode()
    n = len(data)
    h1 = h2 = 0
    c1, c2 = 0x87c37b91114253d5, 0x4cf5ad432745937f
    for i in range(n // 16):
        k1 = int.from_bytes(data[i * 16:i * 16 + 8], 'little')
        k2 = int.from_bytes(data[i * 16 + 8:i * 16 + 16], 'little')
        k1 = (_rotl((k1 * c1) & M64, 31) * c2) & M64
        h1 ^= k1
        h1 = (((_rotl(h1, 27) + h2) & M64) * 5 + 0x52dce729) & M64
        k2 = (_rotl((k2 * c2) & M64, 33) * c1) & M64
        h2 ^= k2
        h2 = (((_rotl(h2, 31) + h1) & M64) * 5 + 0x38495ab5) & M64
    t = data[n // 16 * 16:]
    if len(t) > 8:
        h2 ^= (_rotl((int.from_bytes(t[8:], 'little') * c2) & M64, 33) * c1) & M64
    if t:
        h1 ^= (_rotl((int.from_bytes(t[:8], 'little') * c1) & M64, 31) * c2) & M64
    h1 ^= n
    h2 ^= n
    h1 = (h1 + h2) & M64
    h2 = (h2 + h1) & M64
    h1, h2 = _fmix(h1), _fmix(h2)
    return (h1 + h2) & M64


# ---- the resource ------------------------------------------------------------------------------------------------
class Kit:
    VBASE = 0x50000000
    SZ = {0x11: 1, 0x60: 1, 0x14: 4, 0x15: 4, 0x21: 4, 0x4a: 4, 0x65: 4, 0x4f: 8, 0x07: 8, 0x5c: 16, 0x71: 24}

    def __init__(self, path):
        d = self.d = open(path, 'rb').read()
        if d[0x10:0x14] != b'0DRP':
            raise ValueError('not a PRD0 resource')
        self.root_block = struct.unpack_from('<I', d, 0x20)[0]
        ps, pe, pb = struct.unpack_from('<QQQ', d, 0x28)
        ns, ne, nb = struct.unpack_from('<HHH', d, 0x48)
        self.S = {}
        for i in range(ns):
            h, _, _, _, mp, sz, _, nm = struct.unpack_from('<IIIIQIHH', d, ps - self.VBASE + i * 32)
            mems = []
            for k in range(nm):
                q = mp - self.VBASE + k * 16
                n, off = struct.unpack_from('<II', d, q)
                refi, extra = struct.unpack_from('<HI', d, q + 10)
                mems.append((n, off, d[q + 8], d[q + 9], refi, extra))
            self.S[h] = (sz, mems)
        self.B = []
        for i in range(nb):
            t, n, p = struct.unpack_from('<IIQ', d, pb - self.VBASE + i * 16)
            self.B.append((t, p - self.VBASE, n))

    def at(self, ref):
        bi = (ref & 0xFFFFF) - 1
        if not ref or bi < 0 or bi >= len(self.B):
            return None, None
        t, o, _ = self.B[bi]
        return t, o + (ref >> 20)

    def esz(self, m):
        return self.S[m[5]][0] if m[2] == 5 else self.SZ[m[2]]

    def struct(self, h, o):
        out = {}
        for m in self.S[h][1]:
            if m[0] != 0x100:  # 0x100: an array's or map's element type, not a member
                out['%08x' % m[0]] = self.val(m, o + m[1], self.S[h][1])
        return out

    def val(self, m, o, mems):
        d = self.d
        _, _, ty, _, refi, extra = m
        if ty == 0x05:
            return self.struct(extra, o)
        if ty == 0x50:
            e = mems[refi]
            return [self.val(e, o + k * self.esz(e), mems) for k in range(extra)]
        if ty == 0x5c:
            cnt, _, ref = struct.unpack_from('<IIQ', d, o)
            _, p = self.at(ref)
            if p is None:
                return []
            e = mems[refi]
            return [self.val(e, p + k * self.esz(e), mems) for k in range(cnt)]
        if ty == 0x71:
            ref = struct.unpack_from('<Q', d, o + 8)[0]
            cnt = struct.unpack_from('<H', d, o + 16)[0]
            t, p = self.at(ref)
            if p is None:
                return []
            return [self.struct(t, p + k * self.S[t][0]) for k in range(cnt)]
        if ty == 0x07:
            t, p = self.at(struct.unpack_from('<Q', d, o)[0])
            return self.struct(t, p) if t in self.S else None
        if ty in (0x4a, 0x15, 0x65):
            return struct.unpack_from('<I', d, o)[0]
        if ty == 0x4f:
            return struct.unpack_from('<Q', d, o)[0]
        if ty == 0x14:
            return struct.unpack_from('<i', d, o)[0]
        if ty == 0x21:
            return struct.unpack_from('<f', d, o)[0]
        if ty in (0x11, 0x60):
            return d[o]
        return d[o:o + self.SZ.get(ty, 4)].hex()

    def root(self):
        t, o, _ = self.B[self.root_block - 1]
        return self.struct(t, o)


def read_kit(path, outfits=None):
    """(definitions {item: (parent, category, [(pack, tint, drawable, mat1, mat2, textures)])}, outfit pieces [(item, pack)]).
    outfits: a list each outfit's [(item, pack)] is added to."""
    r = Kit(path).root()
    defs, used = {}, []
    for g in r.get('05269a03', []):
        for d in g['593bc9c3']:
            recs = []
            for x in d['ebacf18c']:
                a = x['e7cb9e1b']
                tex = tuple(sorted((m['6098a50e'], tuple(sorted(str(v) for v in (m['063fa3f2'] or {}).values()))) for m in a['b70a22c1']))
                recs.append((x['3eaddcd7'], x['46d26d93'], a['41acf8eb'], a['d689b17f'], a['9d1000d8'], tex))
            defs[d['65121749']] = (d['080eec39'], d['b53667be'], recs)
    for g in r.get('9bcf5f90', []):
        for o in g['593bc9c3']:
            used += [(e['65121749'], e['3eaddcd7']) for e in o['fb5bb20d']]
            if outfits is not None:
                outfits.append([(e['65121749'], e['3eaddcd7']) for e in o['fb5bb20d']])
    return defs, used


# ---- names -------------------------------------------------------------------------------------------------------
def drawable_names(names_gz, wanted):
    """name64 -> drawable name, for the drawable hashes in `wanted`, from the name list (any file name: base name
    without extension and LOD suffix)."""
    out = {}
    for line in gzip.open(names_gz, 'rt', errors='replace'):
        b = line.strip().lower().rsplit('/', 1)[-1]
        if not b:
            continue
        for c in {b, b.split('.')[0], b.split('.')[0].split('+')[0]}:
            h = name64(c)
            if h in wanted and h not in out:
                out[h] = c
    return out


def model_names(peds_txt, peds_json, names_gz):
    names = set()
    for line in open(peds_txt):
        if '|' in line:
            names.add(line.strip().split('|')[1].lower())
    if peds_json and os.path.exists(peds_json):
        for p in json.load(open(peds_json)):
            for k in ('Name', 'ModelName'):
                if p.get(k):
                    names.add(p[k].lower())
    for line in gzip.open(names_gz, 'rt', errors='replace'):
        b = line.strip().lower().rsplit('/', 1)[-1]
        if b.endswith('.#kit'):
            names.add(b[:-5])
    return {'%016x' % name64(n): n for n in names}


def load_catalog(inc):
    """kItems' ids and kExtras' (item, pack) of a wardrobe_catalog.inc, without the NPC kit pieces (kind 4) an earlier
    run added: the script gives the same result before and after the catalog is rebuilt."""
    s = open(inc, encoding='utf-8').read()
    a = s.index('kItems[] = {')
    items = {int(m, 16) for m in re.findall(r'\{0x([0-9A-F]{8})u,', s[a:s.index('};', a)])}
    a = s.index('kExtras[] = {')
    extras = {(int(i, 16), int(p, 16)) for i, p, k in
              re.findall(r'\{0x([0-9A-F]{8})u, 0x([0-9A-F]{8})u, -?\d+, \d+, \d+, \d+, (\d+)\}', s[a:s.index('};', a)])
              if k != '4'}
    return items, extras


def load_categories(path):
    out = {}
    if path and os.path.exists(path):
        for line in open(path):
            p = line.split()
            if not line.startswith('#') and len(p) >= 3 and p[2] != '?':
                out[int(p[1], 16)] = p[2]
    return out


# MetaPed category (without alt / proxy / base) -> Wardrobe category key (gen_wardrobe2.py's).
METAPED_TO_WARDROBE = {
    'tshirts': 'T-Shirts & Tops', 'tanktops': 'T-Shirts & Tops', 'tops': 'T-Shirts & Tops', 'shirts': 'Shirts',
    'sweatshirts': 'Sweatshirts', 'hoodies': 'Hoodies', 'jackets': 'Jackets & Coats', 'coats': 'Jackets & Coats',
    'gilets': 'Vests & Gilets', 'vests': 'Vests & Gilets', 'bras': 'Bras & Bikini Tops', 'lingerie': 'Bras & Bikini Tops',
    'swimsuit': 'Bodysuits & Swimsuits', 'dress': 'Dresses & Jumpsuits', 'fullbody': 'Coveralls & Unitards',
    'costume': 'Coveralls & Unitards', 'pants': 'Pants', 'bottoms': 'Pants', 'shorts': 'Shorts', 'skirts': 'Skirts',
    'undies': 'Bikini Bottoms & Leggings', 'shoes': 'Shoes', 'boots': 'Shoes', 'socks': 'Socks', 'hats': 'Hats & Caps',
    'helmets': 'Helmets', 'masks': 'Masks', 'wraps': 'Masks', 'bandanas': 'Masks', 'shades': 'Glasses',
    'goggles': 'Glasses', 'specs': 'Glasses', 'headphones': 'Headphones & Earbuds', 'necklaces': 'Necklaces & Chains',
    'neckwear': 'Necklaces & Chains', 'watches': 'Watches', 'bracelets': 'Bracelets', 'rings': 'Rings',
    'gloves': 'Gloves', 'backpacks': 'Bags', 'bagstraps': 'Bags', 'bags': 'Bags', 'armortorso': 'Body Armor',
    'armorleg': 'Body Armor', 'armorarm': 'Body Armor', 'armorloadout': 'Body Armor', 'piercings': 'Piercings & Earrings',
}
# Not clothing: the base look (head, eyes, hair, body...), animals, and the game's hidden helper meshes.
BASE_LOOK = {'heads', 'eyes', 'hair', 'beard', 'teeth', 'fingernails', 'toenails', 'eyecaps', 'eyebrows', 'brows',
             'lashes', 'body', 'feet', 'hands', 'tags'}
NOT_PIECE = re.compile(r'^(cr[a-z]_|legacyped|invisible_|gore)|hiddenpoly|_nude')  # animals, stand-ins, hidden meshes
NOT_PIECE_FAMILY = re.compile(  # the family's own part (piece_names.own_family): base-look parts
    r'^(head|eyes|eyecaps|teeth|tongue|hair(?!accessor)|beard|stubble|chops|mustache|goatee|brows|lashes|body|feet|'
    r'hand|fingernails|toenails|chesthair|armpithair|genitalhair|leghair|legacy|scmouth|specialcase|piercinginv|gore)')
DRAWABLE = re.compile(r'^(?P<family>[a-z0-9_]+?)_(?P<body>[mf][rbok]1)_(?P<index>\d{3})(?:_(?P<rest>.*))?$')
BODY_NOTE = {'mb1': 'big body', 'fb1': 'big body', 'mo1': 'old body', 'fo1': 'old body'}

TACTICAL_MODELS = re.compile(r'swat|tactical|military|army|soldier|nationalguard')
POLICE_MODELS = re.compile(r'police|cop(s|sc)?_|sheriff|trooper|highwaypatrol|security|guard_prison|prison_guard|'
                           r'securityguard|bodyguard|lplsecurity')
GEAR_CATEGORIES = {'Body Armor', 'Helmets', 'Gloves', 'Other', 'Masks', 'Glasses', 'Vests & Gilets'}


def wardrobe_category(metaped, family):
    """The piece's own noun first (a shirt in the game's bra slot is still a shirt), then its MetaPed category."""
    m = METAPED_TO_WARDROBE.get(re.sub(r'^(alt|proxy|base)', '', metaped or ''), 'Other')
    if PN.family_known(family) and PN.family_category(family) != 'Other':
        return PN.family_category(family)
    return m


def main():
    args = sys.argv[1:]
    opts = {}
    for k in ('--peds-json', '--categories'):
        if k in args:
            i = args.index(k)
            opts[k] = args[i + 1]
            del args[i:i + 2]
    kit_dir, inc, names_gz, peds_txt, out_path = args
    items, extras = load_catalog(inc)
    have_items = items | {i for i, _ in extras}
    mcat = load_categories(opts.get('--categories'))
    models = model_names(peds_txt, opts.get('--peds-json'), names_gz)

    defs = {}                               # item -> (parent, category, records)
    users = collections.defaultdict(set)    # (item, pack) -> kit files whose outfits put it on
    holders = collections.defaultdict(set)  # (item, pack) -> kit files that define it (an outfit may not use it)
    definers = collections.defaultdict(set)  # item -> kit files that define it
    kit_size = collections.Counter()         # kit file -> how many items it defines
    files = sorted(os.listdir(kit_dir))
    outfits = []                            # every outfit's [(item, pack)]
    for f in files:
        d, used = read_kit(os.path.join(kit_dir, f), outfits)
        for k, v in d.items():
            defs.setdefault(k, v)
        for key in used:
            users[key].add(f)
        for k, v in d.items():
            definers[k].add(f)
            kit_size[f] += 1
            for r in v[2]:
                holders[(k, r[0])].add(f)
    for key, fs in holders.items():  # every defined look is a piece, used by an outfit or not
        if key not in users:
            users[key] = set()
    print(len(files), 'kits,', len(defs), 'piece definitions,', len(users), 'keys', file=sys.stderr)

    def owner(item, pack):
        """(the item whose record an (item, pack) loads, that record): its own, or its parent's (a child takes its
        parent's drawables). In game (0.12.0, Vodka): a key must name the item that holds the record. An outfit's item
        with no record of its own (a tag variant) never loads by key ("not loaded after 6 s"), and its family's top item
        (a parent the game never puts on anyone, e.g. SWAT Torso Armor 31BA4B84) is taken but shows nothing."""
        seen = set()
        while item in defs and item not in seen:
            seen.add(item)
            parent, _, recs = defs[item]
            for r in recs:
                if r[0] == pack:
                    return item, r
            if recs:
                return None, None
            item = parent
        return None, None

    def record(item, pack):
        return owner(item, pack)[1]

    def look(item, pack):
        """(record holder, (pack, drawable, tint signature)) of a key, or (None, None). A holder whose record has no
        drawable of its own is a tint variant (the colours an NPC outfit puts on: an animal costume's AE55C064, tint
        FF191919): its drawable is its nearest ancestor's for that pack (else the base pack's), and its tint and texture
        overrides make it a look of its own."""
        holder, r = owner(item, pack)
        if not r:
            return None, None
        sig = () if r[2] else (r[1], r[5])
        d, it, seen = r[2], holder, set()
        while not d and it in defs and it not in seen:
            seen.add(it)
            it = defs[it][0]
            if it not in defs:
                break
            recs = defs[it][2]
            pr = next((x for x in recs if x[0] == pack), None) or next((x for x in recs if x[0] == BASE_PACK), None)
            if pr:
                d = pr[2]
        return (holder, (pack, d, sig)) if d else (None, None)

    def depth(item):
        n, seen = 0, set()
        while item in defs and defs[item][0] and item not in seen:
            seen.add(item)
            n += 1
            item = defs[item][0]
        return n

    def category_of(item):
        seen = set()
        while item in defs and item not in seen:
            seen.add(item)
            if defs[item][1]:
                return defs[item][1]
            item = defs[item][0]
        return 0

    wanted = set()
    for (item, pack) in users:
        h, lk = look(item, pack)
        if lk:
            wanted.add(lk[1])
    dnames = drawable_names(names_gz, wanted)
    print(len(wanted), 'drawables,', len(dnames), 'named', file=sys.stderr)

    # One piece per drawable and pack (the pack picks the drawable's look; items that differ only in tags or material
    # hashes look alike). The catalog's and Extra Pieces' own keys first, so a kit piece that looks like one of them
    # isn't listed twice.
    def ident(lk):
        return (lk[1], lk[0], lk[2])
    known = set()
    for i in items:
        lk = look(i, BASE_PACK)[1]
        if lk:
            known.add(ident(lk))
    for i, p in extras:
        lk = look(i, p or BASE_PACK)[1]
        if lk:
            known.add(ident(lk))

    pieces = {}  # ident -> (score, item, pack, drawable name, MetaPed category, kit files, other keys' items)
    keyed = {}   # (owner item, pack) -> [kit files whose outfits put it on, ident, drawable name, MetaPed category]
    skipped = collections.Counter()
    for (item, pack), fs in users.items():
        if item in have_items:
            skipped['in the catalog or Extra Pieces'] += 1
            continue
        own_item, lk = look(item, pack)
        if not lk:
            skipped['no record' if not record(item, pack) else 'no drawable up its family'] += 1
            continue
        if own_item in have_items:
            skipped['in the catalog or Extra Pieces'] += 1
            continue
        dn = dnames.get(lk[1])
        if not dn:
            skipped['drawable not in the name list'] += 1
            continue
        m = DRAWABLE.match(dn)
        cat = mcat.get(category_of(own_item), '')
        if NOT_PIECE.search(dn) or not m or NOT_PIECE_FAMILY.match(PN.own_family(m.group('family'))) or \
                re.sub(r'^(alt|proxy|base)', '', cat) in BASE_LOOK:
            skipped['not clothing'] += 1
            continue
        if m.group('body') in ('mk1', 'mi1'):
            skipped['child body'] += 1
            continue
        k = ident(lk)
        if k in known:
            skipped['looks like a catalog / Extra Pieces piece'] += 1
            continue
        e = keyed.setdefault((own_item, pack), [set(), k, dn, cat])
        e[0] |= set(fs)
    # Each look's keys: the record holders its outfits' items resolve to. The key the most outfits reach (what the
    # game itself puts on NPCs), then the most specific holder (a tag variant over its family's top item), then the
    # most kits.
    cands = collections.defaultdict(list)
    used_look = collections.Counter()
    for (own_item, pack), (fs, k, dn, cat) in keyed.items():
        used_look[k] += len(fs)
    for (own_item, pack), (fs, k, dn, cat) in keyed.items():
        if k[2] and not used_look[k]:
            continue  # a tint variant no NPC outfit puts on
        score = (len(fs), depth(own_item), len(holders.get((own_item, pack), ())), pack == BASE_PACK, -own_item)
        cands[k].append((score, own_item, pack, dn, cat, fs or holders.get((own_item, pack), set())))
    print('skipped', dict(skipped), file=sys.stderr)
    # Each look gets its best key whose item no other look has taken where it can (several items carry the same
    # drawable and packs): Spawn by Hash and the save files name a piece by its item.
    taken = set()
    for k in sorted(cands, key=lambda k: max(cands[k])[0], reverse=True):
        cs = sorted(cands[k], reverse=True)
        pick = next((c for c in cs if c[1] not in taken), cs[0])
        taken.add(pick[1])
        # the others, best first: Kerosene tries them in turn when a key loads nothing or shows nothing
        pieces[k] = pick + ([c[1] for c in cs if c[1] != pick[1]][:3],)
    print(len(pieces) - len({v[1] for v in pieces.values()}), 'looks share their item with another look', file=sys.stderr)

    # One row per piece: named after its drawable family and number ("Tactical Helmet 1"), "style N" when the same
    # piece (family, body, number) comes in several drawables or looks.
    rows = []
    row_of = {}  # look ident -> its row
    byp = collections.defaultdict(list)
    # Costume heads: an animal costume has no head of its own; the outfits that put one on put a novelty mask with it.
    # Each costume look -> the head look its outfits use most (both as listed keys), so the Wardrobe puts both on.
    def listed(item, pack):
        lk = look(item, pack)[1]
        return lk and ident(lk) in pieces and ident(lk)
    head_of = {}
    pairs = collections.defaultdict(collections.Counter)
    for o in outfits:
        ks = [listed(i, p) for i, p in o]
        cs = [k for k in ks if k and dnames.get(k[0], '').startswith('costumeanimal_')]
        hs = [k for k in ks if k and dnames.get(k[0], '').startswith('masksnovelty_')]
        for c in cs:
            for h in hs:
                pairs[c][h] += 1
    for c, cnt in pairs.items():
        head_of[c] = cnt.most_common(1)[0][0]
    heads = {}  # head look ident -> the costume look it belongs to
    for c, h in head_of.items():
        heads.setdefault(h, c)
    print(len(head_of), 'costumes with a head', file=sys.stderr)
    for k, (score, item, pack, dn, cat, fs, alts) in pieces.items():
        m = DRAWABLE.match(dn)
        fam = m.group('family')
        byp[(PN.own_family(fam), m.group('body'), m.group('index'))].append((dn, item, pack, cat, fs, alts, k))
    for (fam, body, idx) in sorted(byp):
        looks = sorted(byp[(fam, body, idx)], key=lambda x: (x[0], x[2] != BASE_PACK, -len(x[4]), x[2], x[1]))
        for n, (dn, item, pack, cat, fs, alts, k) in enumerate(looks):
            mdl = sorted((models.get(f, f) for f in fs), key=lambda n: (bool(re.fullmatch(r'[0-9a-f]{16}', n)), n))  # named models first
            var = []
            if body in BODY_NOTE:
                var.append(BODY_NOTE[body])
            if len(looks) > 1:
                var.append('style %d' % (n + 1))
            head = k in heads
            wc = wardrobe_category(cat, fam)
            t = PN.theme_of_family(fam)
            group = PN.THEMES[t] if t is not None else None
            if group is None and wc in GEAR_CATEGORIES and mdl:
                tac = sum(bool(TACTICAL_MODELS.search(x)) for x in mdl)
                pol = sum(bool(POLICE_MODELS.search(x)) for x in mdl)
                if tac * 2 > len(mdl):
                    group = 'Tactical & Military Gear'
                elif (tac + pol) * 2 > len(mdl):
                    group = 'Police & Security Gear'
            rows.append({
                'item': '%08X' % item, 'pack': '%08X' % pack, 'gender': 'male' if body[0] == 'm' else 'female',
                'drawable': '%s_%s_%s' % (fam, body, idx), 'drawable_full': dn, 'body': body,
                'metaped_category': cat or ('%08x' % category_of(item)), 'category': wc,
                'name': PN.piece_name(fam, idx), 'variant': ', '.join(var), 'group': group,
                'model_count': len(mdl), 'models': mdl[:8],
            })
            if alts:
                rows[-1]['alts'] = ['%08X' % a for a in alts]
            row_of[k] = rows[-1]
            if head:
                rows[-1]['also_groups'] = ['Costumes']
    # a costume's head named after it ("Animal Costume 1 Head (style 2)"), and the costume told which head is its own
    for c, h in head_of.items():
        cr, hr = row_of.get(c), row_of.get(h)
        if not cr or not hr:
            continue
        cr['with'] = '%s:%s' % (hr['item'], hr['pack'])
        if heads.get(h) == c:
            hr['name'] = cr['name'] + ' Head'
            hr['variant'] = ', '.join(x for x in [cr['variant'], 'costume head'] if x)
    rows.sort(key=lambda x: (x['category'], x['gender'], x['drawable'], NAT(x['variant'])))
    # The Extra Pieces from the kit table and the story outfit sets (kinds 1 and 2) whose own item holds no record for
    # their pack: the item that does (a parent), for the Wardrobe to put them on by (kit_record_holders.json).
    holders_out = {}
    for i, p in extras:
        h = owner(i, p or BASE_PACK)[0]
        if h is not None and h != i:
            holders_out['%08X:%08X' % (i, p)] = '%08X' % h
    with open(os.path.join(os.path.dirname(out_path) or '.', 'kit_record_holders.json'), 'w') as f:
        json.dump(holders_out, f, indent=0, sort_keys=True)
    print(len(holders_out), 'kit table / story pieces put on by their record holder', file=sys.stderr)

    # Kit pins (0.12.0, in game and in the executable: RE_REPORT): a kit piece's item is known to the game only while a kit
    # that defines it is registered, and a piece's own request never loads that kit. Kerosene registers one by asking for
    # the look of the ped model the kit belongs to (a kit file is named by the model's key). For every item a listed
    # piece can go on by: up to two kits, a named ped model's first, then one whose outfits put the item on, then the
    # kit that defines the most items (one pin then serves many pieces).
    used_by = collections.defaultdict(set)
    for (i, p), fs in users.items():
        used_by[i] |= fs
    want_items = set()
    for r in rows:
        want_items.add(int(r['item'], 16))
        want_items.update(int(a, 16) for a in r.get('alts', []))
    want_items.update(int(h, 16) for h in holders_out.values())
    want_items.update(i for i, p in extras)
    pins = {}
    for i in sorted(want_items):
        ks = definers.get(i)
        if not ks:
            continue
        best = sorted(ks, key=lambda f: (f not in models, f not in used_by[i], -kit_size[f], f))[:2]
        # a kit file is named by the model's key, a few by the model's name itself
        pins['%08X' % i] = [f if re.fullmatch(r'[0-9a-f]{16}', f) else '%016x' % name64(f) for f in best]
    with open(os.path.join(os.path.dirname(out_path) or '.', 'kit_pins.json'), 'w') as f:
        json.dump(pins, f, indent=0, sort_keys=True)
    print(len(pins), 'items with kit pins,', len({k for v in pins.values() for k in v}), 'kits', file=sys.stderr)
    with open(out_path, 'w') as f:
        f.write('[\n' + ',\n'.join(json.dumps(r, sort_keys=False) for r in rows) + '\n]\n')
    cnt = collections.Counter(r['group'] for r in rows)
    print(len(rows), 'pieces;', dict(cnt), file=sys.stderr)
    print(dict(collections.Counter(r['category'] for r in rows)), file=sys.stderr)


if __name__ == '__main__':
    main()
