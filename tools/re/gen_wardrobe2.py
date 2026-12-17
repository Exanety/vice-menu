"""Builds src/wardrobe_catalog.inc from the game's item catalog (catalog_sp) and its English text, base game and story
pack (0.11.0: the story pack's text names 120 pieces the base text didn't). Optional data, in --data:
  overrides.json      per-item gender / category / name fixes (the 0.11.0 audit of every piece)
  display_names.json  per-category names for men and for women ("Swim & Dive Tops" for Jason, "Bras & Bikini Tops" for Lucia)
  flags.json          per-item flags: how the game hands the piece out (shop, award, unlock, never sold)
  extra_items.json    pieces outside the catalog (kit table, story outfit sets, phone cases): kExtras
  kit_styles.json     each kit group's style from its catalog pieces (kit_styles.py): "Hat 3 (like Army Cap)"
  kit_pins.json       per item outside the catalog: up to two ped models whose kit defines it (kKitPins)
  kit_record_holders.json  kit table / story pieces whose item holds no record of its own: the item that does
  npc_kit_items.json  NPC kit pieces outside the catalog and the kit table (kind 4), from the ped kit files
                      (wardrobe_audit/scripts/npc_kits.py):
                      [{"item": "XXXXXXXX", "pack": "XXXXXXXX", "gender": "male"|"female", "drawable": family_body_index
                        (e.g. "costumeanimal_mr1_004"; names it "Animal Costume 5" and picks category and group), and
                        optionally "category", "name", "variant" ("style 2"), "group" (a kThemes name, or null for
                        the drawable's / name's own), "also_groups" (more kThemes names: a costume's head), "alts"
                        (other items for the same look and pack, best first: kKitAlts, tried in game when a key
                        loads or shows nothing)}]
The Extra Pieces groups that gather pieces across categories (Novelty Masks, Tactical & Military Gear...) come from
wardrobe_audit/scripts/piece_names.py: kThemes and kThemeItems.
usage: python3 gen_wardrobe2.py catalog_all.json text_en_all.json OUT.inc [--data DIR]
"""
import json, os, sys, collections

args = sys.argv[1:]
data = None
if '--data' in args:
    i = args.index('--data'); data = args[i + 1]; del args[i:i + 2]
zh_path = None
if '--zh' in args:
    i = args.index('--zh'); zh_path = args[i + 1]; del args[i:i + 2]
cat_path, text_path, out_path = args
A = json.load(open(cat_path)); T = json.load(open(text_path))
Z = json.load(open(zh_path)) if zh_path else {}  # the game's own Simplified Chinese for the same text keys
import re
NAT = lambda t: [int(x) if x.isdigit() else x for x in re.split(r'(\d+)', t.lower())]  # "Tattoo 2" before "Tattoo 10"
MARK = re.compile(r'~[a-z_]+~')
def ztext(v):
    if not v or not v.startswith('0x'): return ''
    return MARK.sub('', Z.get('0x' + v[2:].upper(), ''))
zh_names = {}
RAW = json.load(open(os.path.join(os.path.dirname(os.path.abspath(cat_path)), 'labels_raw.json'))) if zh_path else {}  # label text keys
M, F = 'BA83522E', '207EC4AF'
CL, CO = 'C2286F01', 'B9B40A57'
def opt(name, default):
    if not data: return default
    p = os.path.join(data, name)
    return json.load(open(p)) if os.path.exists(p) else default
EX = opt('extra_items.json', {}); OV = opt('overrides.json', {}); DN = opt('display_names.json', {}); FL = opt('flags.json', {}); RN = opt('renames.json', {})
KS = opt('kit_styles.json', {}); NK = opt('npc_kit_items.json', []); RH = opt('kit_record_holders.json', {}); KP = opt('kit_pins.json', {})
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'wardrobe_audit', 'scripts'))
import piece_names as PN  # noqa: E402

cats = [  # (game item type, category key, group 0 clothing / 1 hair & body)
(0xe1452659,'T-Shirts & Tops',0),(0x290b0496,'Shirts',0),(0xdba10e76,'Sweatshirts',0),(0x5e5f46bd,'Hoodies',0),
(0x6f58734f,'Jackets & Coats',0),(0x74f87004,'Vests & Gilets',0),(0x341eab3c,'Bras & Bikini Tops',0),(0x918a2899,'Bodysuits & Swimsuits',0),
(0x983d1002,'Dresses & Jumpsuits',0),(0xcbd6dce3,'Coveralls & Unitards',0),(0x53215604,'Pants',0),(0x192cc69e,'Shorts',0),
(0x782a5093,'Skirts',0),(0xf49ea382,'Bikini Bottoms & Leggings',0),(0xd6d02f82,'Leggings',0),(0xce9d7306,'Shoes',0),(0xeb0a5f65,'Socks',0),
(0x851ebbd3,'Hats & Caps',0),(0x47d7c9da,'Helmets',0),(0x4d4c7f4,'Masks',0),(0x3d13303b,'Glasses',0),(0x84c9a47f,'Headphones & Earbuds',0),
(0xd6f7c02e,'Necklaces & Chains',0),(0x4a82d6bd,'Watches',0),(0x2fc8935f,'Bracelets',0),(0x1385e609,'Rings',0),(0x9989398b,'Gloves',0),
(0x9d0e96c2,'Bags',0),(0x1d2c5001,'Body Armor',0),(0x857a36bb,'Outfits & Uniforms',0),(0xef6bca4d,'Other',0),(0x8ff18f5,'Other',0),
(0xa8d87f11,'Hairstyles',1),(0xa666bb3d,'Hair Color',1),(0x7c51462a,'Facial Hair',1),(0x46495ae7,'Facial Hair & Brow Color',1),
(0x33f2e126,'Eyebrows',1),(0x4bdd4939,'Makeup',1),(0x2610e645,'Nails',1),(0x81da4472,'Tattoos',1),(0xc1e65ee,'Piercings & Earrings',1),
(0xae8a68c5,'Grills',1),(0x2282608f,'Chest Hair',1),(0xb1c1625e,'Other',1),(0x475d5f3f,'Other',1)]
keys = []; kidx = {}; tcat = {}
for t, l, g in cats:
    if (l, g) not in kidx: kidx[(l, g)] = len(keys); keys.append((l, g))
    tcat['%08X' % t] = (l, g)
def key_of(name, group):
    if (name, group) not in kidx:  # a new category from the audit
        kidx[(name, group)] = len(keys); keys.append((name, group))
    return kidx[(name, group)]

def text(v):
    if v is None: return ''
    if v.startswith('0x'): return T.get('0x' + v[2:].upper(), '')
    return v
FLAG_BITS = {'Locked': 1, 'Award': 2, 'Not sold': 4, 'Story': 8, 'Never unlocked': 16}  # flags.json's labels
strs = ['']; si = {'': 0}
def S(s):
    if s not in si: si[s] = len(strs); strs.append(s)
    return si[s]
out = []; stats = collections.Counter()
for a in A:
    if a['cls'] not in (CL, CO) and a['id'] not in OV: continue
    ov = OV.get(a['id'], {})
    if a['type'] not in tcat and 'category' not in ov: stats['no category'] += 1; continue
    l, g = tcat.get(a['type'], (None, None))
    if 'category' in ov:
        l = ov['category']; g = ov.get('group', g if g is not None else 0)
        for (kl, kg) in keys:
            if kl == l: g = kg; break
    L = a['labels']
    name = text((L.get('00DCA6E6') or L.get('1E32A1BB') or [None])[0])
    var = text((L.get('73186832') or [None])[0])
    if ov.get('name'): name = ov['name']
    if ov.get('variant') is not None: var = ov['variant']
    rn = RN.get(a['id'])
    if rn:  # the audit's display fixes: tattoo design before its stage, nail lengths, duplicates numbered, text markup
        name = rn.get('name', name); var = rn.get('variant', var)
    # Chinese, from the same text keys (the game's own translation), with the same fixes
    LR = RAW.get(a['id'], {})
    nraw = (LR.get('00DCA6E6') or LR.get('1E32A1BB') or [None])[0]; vraw = (LR.get('73186832') or [None])[0]
    zn, zv = ztext(nraw), ztext(vraw)
    if ov.get('name') and not zn: zn = ztext('0x' + a['id'])  # outfits whose id is their text key ("Nightwear")
    if rn and rn.get('why', '').startswith('tattoo'):
        zn, zv = ztext((LR.get('1E32A1BB') or [None])[0]), ztext((LR.get('00DCA6E6') or [None])[0])
    elif rn and rn.get('why', '').startswith('nail length'):
        zv = {'Short': '短甲', 'Long': '长甲'}.get(rn.get('variant'), zv)
    elif rn and '#' in (rn.get('variant') or ''):
        zv = (zv + ' ' if zv else '') + '#' + rn['variant'].rsplit('#', 1)[1]
    if zn:
        zh_names[a['id']] = zn + ('（' + zv + '）' if zv and zv != zn else '')
    name = name or ''; var = var or ''
    if var == name: var = ''
    if not name and var: name, var = var, ''  # a piece with only a colour/style text (an outfit called "Nightwear")
    tags = {t.split(':')[0] for t in a['tags']}
    gender = 1 if M in tags else 2 if F in tags else 0
    if 'gender' in ov: gender = {'m': 1, 'f': 2, 'u': 0}[ov['gender']]
    flags = 0
    for lab in FL.get(a['id'], {}).get('labels', []):
        flags |= FLAG_BITS.get(lab, 0)
    stats['named' if name else 'unnamed'] += 1
    stats['moved'] += bool(ov.get('parts'))
    c = key_of(l, g)
    pc = key_of(ov['parts'], g) if ov.get('parts') else c  # moved for the menu, but takes off / replaces as its game type
    out.append((c, name, var, int(a['id'], 16), gender, flags, pc))
# The pieces the game files give no name at all: numbered per category, so the menu shows "Tattoo 3 (no name in the
# game)" instead of a hex id.
SING = {'Tattoos': 'Tattoo', 'Nails': 'Nails', 'Makeup': 'Makeup', 'Outfits & Uniforms': 'Outfit Slot', 'Hairstyles': 'Hairstyle',
        'T-Shirts & Tops': 'Top', 'Bikini Bottoms & Leggings': 'Bikini Bottoms', 'Dresses & Jumpsuits': 'Dress', 'Shorts': 'Shorts',
        'Hats & Caps': 'Cap', 'Other': 'Piece'}
num = collections.Counter()
for k, r in enumerate(sorted(out, key=lambda x: x[3])):
    if r[1]: continue
    cname = keys[r[0]][0]
    num[cname] += 1
    j = out.index(r)
    out[j] = (r[0], '%s %d' % (SING.get(cname, cname), num[cname]), 'no name in the game', r[3], r[4], r[5], r[6])
out.sort(key=lambda x: (x[0], NAT(x[1]), NAT(x[2]), x[3]))
esc = lambda s: s.replace('\\', '\\\\').replace('"', '\\"')
# Extra pieces (0.11.0): customization the game has outside the 6,311 catalog pieces, from its kit tables and story
# outfit sets (MetaPed items loaded by key: item, pack), and the phone cases (inventory items in the phone's slot).
# kind: 1 a story outfit piece, 2 a piece from the game's kit table, 3 a phone case
SINGX = {'Hats & Caps': 'Hat', 'Glasses': 'Glasses', 'Shoes': 'Shoe', 'Helmets': 'Helmet', 'Watches': 'Watch',
         'Headphones & Earbuds': 'Headphones', 'Masks': 'Mask', 'Bags': 'Bag'}
extras = []
gnum = collections.Counter()
bag_names = {}
for b in EX.get('wearable_bags', []):
    for k in b.get('metaped_keys') or []:
        bag_names[k['item']] = b.get('name') or ''
for x in EX.get('story_only_pieces', []):
    if not x['kind'].startswith('clothing'): continue  # the base-look parts (head, body, face, hair) are never offered
    g = 1 if x['gender'] == 'male' else 2
    who = '/'.join(x['characters'])
    gnum[('story', who)] += 1
    extras.append((int(x['id'], 16), 0x44E21C90, -1, '%s Story Piece %d' % (who, gnum[('story', who)]), 'from a story outfit set', g, 1))
xthemes = {}  # (item, pack) -> theme indexes of an extra piece
older_var = {}  # (item, pack) -> the variant a kit piece had before its style (0.11.0), to keep the string pool's order
for x in EX.get('kit_metaped_items', []):
    g = 1 if x['gender'] == 'male' else 2
    lc = 'Bags' if x['item'] in bag_names else x.get('likely_category')
    c = kidx.get((lc, 0), -1) if lc else -1
    if x['item'] in bag_names and bag_names[x['item']]:
        nm = bag_names[x['item']]
    else:
        gnum[(lc, g)] += 1
        nm = '%s %d' % (SINGX.get(lc, 'Kit Piece'), gnum[(lc, g)])
    pk = x.get('pack_name') or ''
    var = '' if pk == 'Base' else ('pack ' + pk if len(pk) == 8 and all(ch in '0123456789ABCDEF' for ch in pk) else pk.capitalize())
    st = KS.get(x.get('group') or '') if x['item'] not in bag_names else None  # its group's style (kit_styles.json)
    if st:
        older_var[(int(x['item'], 16), int(x['pack'], 16))] = var
        var = 'like ' + st + (', ' + var if var else '')
        th = PN.themes_of_name(st, lc)
        if th: xthemes[(int(x['item'], 16), int(x['pack'], 16))] = th
    extras.append((int(x['item'], 16), int(x['pack'], 16), c, nm, var, g, 2))
for x in EX.get('phone_cases', []):
    g = 1 if x['gender'] == 'male' else 2
    extras.append((int(x['id'], 16), 0, -1, x['name'] or 'Phone Case', x.get('variant') or '', g, 3))
# NPC kit pieces (kind 4): MetaPed items only the game's ped kits use, named from their drawable.
have = {(r[0], r[1]) for r in extras}
kit_alts = []  # (item, pack, another item for the same look and pack)
kit_with = []  # (item, pack, the piece the game's outfits put on with it: an animal costume's head)
in_catalog = {r[3] for r in out}
for x in NK:
    it, pk = int(x['item'], 16), int(x.get('pack') or '44E21C90', 16)
    if (it, pk) in have or it in in_catalog: continue  # one item can come in several packs (looks)
    have.add((it, pk))
    fam, idx = (x.get('drawable') or '').rsplit('_', 2)[0::2] if x.get('drawable', '').count('_') >= 2 else ('', '0')
    lc = x.get('category') or (PN.family_category(fam) if fam else 'Other')
    nm = x.get('name') or (PN.piece_name(fam, idx) if fam else 'NPC Kit Piece')
    th = [PN.THEMES.index(x['group'])] if x.get('group') in PN.THEMES else \
        ([PN.theme_of_family(fam)] if fam and PN.theme_of_family(fam) is not None else PN.themes_of_name(nm, lc))
    g = 1 if x['gender'] == 'male' else 2
    th = th + [PN.THEMES.index(t) for t in x.get('also_groups', []) if t in PN.THEMES and PN.THEMES.index(t) not in th]
    if th: xthemes[(it, pk)] = th
    for a in x.get('alts', []):
        kit_alts.append((it, pk, int(a, 16)))
    if x.get('with'):
        wi, wp = x['with'].split(':')
        kit_with.append((it, pk, int(wi, 16), int(wp, 16)))
    extras.append((it, pk, kidx.get((lc, 0), kidx.get((lc, 1), -1)), nm, x.get('variant') or '', g, 4))
# kit table and story pieces whose own item holds no record: the item that does (npc_kits.py), tried first in game
for r in extras:
    h = RH.get('%08X:%08X' % (r[0], r[1]))
    if h and r[6] in (1, 2):
        kit_alts.append((r[0], r[1], int(h, 16)))
extras.sort(key=lambda r: (r[6], r[2], r[5], NAT(r[3]), NAT(r[4]), r[0]))
# The string pool in 0.11.0's order first (the extras' names and variants, then the catalog's), the strings added since
# (kit styles, NPC kit pieces) after them: the catalog rows keep their string numbers, so a rebuild diffs small.
for i, p_, c, n, v, g, k in extras:
    if k != 4: S(n); S(older_var.get((i, p_), v))
# Extra Pieces groups across categories: catalog pieces by name (piece_names.THEME_RULES), extras by their style or drawable.
themed = []  # (theme, item, pack, 1 an extra / 0 a catalog piece)
for c, n, v, i, g, fl, pc in out:
    for t in PN.themes_of_name(n, keys[c][0], keys[c][1]): themed.append((t, i, 0, 0))
for r in extras:
    for t in xthemes.get((r[0], r[1]), []): themed.append((t, r[0], r[1], 1))

rows = [(c, S(n), S(v), i, g, fl, pc) for c, n, v, i, g, fl, pc in out]
xrows = [(i, p_, c, S(n), S(v), g, k) for i, p_, c, n, v, g, k in extras]
with open(out_path, 'w', encoding='utf-8') as f:
    f.write("// GENERATED by tools/re/gen_wardrobe2.py from the game's item catalog (catalog_sp) and its English text (base game\n"
            "// and story pack), with the 0.11.0 audit's fixes. %d clothing and cosmetic items in %d categories. Do not edit by hand.\n"
            % (len(out), len(keys)))
    f.write('// {key, group, name for men, name for women}\nstatic const CatCategory kCats[] = {\n')
    for l, g in keys:
        d = DN.get(l, {})
        f.write('    {"%s", %d, "%s", "%s"},\n' % (esc(l), g, esc(d.get('m', l)), esc(d.get('f', l))))
    f.write('};\nstatic const char* const kStr[] = {\n')
    for s in strs: f.write('    "%s",\n' % esc(s))
    f.write('};\n// {item, category, name, variant, gender (0 any, 1 men, 2 women), flags (1 locked behind an award, 2 given by an award, 4 sold in no shop, 8 in a story outfit, 16 never unlocked),\n'
            '//  the category it takes off and replaces as (its game type: differs from the category for the audit\'s moves)}\n')
    f.write('static const CatItem kItems[] = {\n')
    for c, n, v, i, g, fl, pc in rows: f.write('    {0x%08Xu, %d, %d, %d, %d, %d, %d},\n' % (i, c, n, v, g, fl, pc))
    f.write('};\n')
    f.write('// Extra pieces outside the catalog: {item, pack (0 the default), category (-1 none), name, variant, gender (1 men, 2 women),\n'
            '//  kind (1 a story outfit piece, 2 a piece from the game\'s kit table, 3 a phone case, 4 an NPC kit piece)}\n')
    f.write('static const ExtraItem kExtras[] = {\n')
    for i, p_, c, n, v, g, k in xrows: f.write('    {0x%08Xu, 0x%08Xu, %d, %d, %d, %d, %d},\n' % (i, p_, c, n, v, g, k))
    f.write('};\n')
    f.write('// Extra Pieces groups across categories (tools/re/wardrobe_audit/scripts/piece_names.py); a piece stays in its own category.\n')
    f.write('static const char* const kThemes[] = {%s};\n' % ', '.join('"%s"' % esc(t) for t in PN.THEMES))
    f.write('// {item, pack (an extra piece\'s, 0 for a catalog piece), group (kThemes), 1 an extra piece (kExtras) / 0 a catalog piece}\n')
    f.write('static const ThemeItem kThemeItems[] = {\n')
    for t, i, p_, x in themed: f.write('    {0x%08Xu, 0x%08Xu, %d, %d},\n' % (i, p_, t, x))
    f.write('};\n')
    f.write('// NPC kit pieces: other items for the same look and pack, best first (npc_kits.py). The Wardrobe tries them in turn\n'
            '// when a piece\'s own key loads nothing or shows nothing. {item, pack, other item}\n')
    f.write('static const KitAlt kKitAlts[] = {\n')
    for i, p_, a in sorted(kit_alts): f.write('    {0x%08Xu, 0x%08Xu, 0x%08Xu},\n' % (i, p_, a))
    if not kit_alts: f.write('    {0u, 0u, 0u},\n')
    f.write('};\n')
    f.write('// NPC kit pieces the game\'s outfits always put on with another (an animal costume and its head). {item, pack, with item, with pack}\n')
    f.write('static const KitWith kKitWith[] = {\n')
    for i, p_, wi, wp in sorted(kit_with): f.write('    {0x%08Xu, 0x%08Xu, 0x%08Xu, 0x%08Xu},\n' % (i, p_, wi, wp))
    if not kit_with: f.write('    {0u, 0u, 0u, 0u},\n')
    f.write('};\n')
    f.write('// Kit pins: the ped models (keys) whose kit defines an item outside the catalog (npc_kits.py). The game knows a kit\n'
            '// piece only while such a kit is registered; the Wardrobe asks for the model\'s look to register it. {item, model key}\n')
    f.write('static const KitPin kKitPins[] = {\n')
    pins_rows = sorted((int(i, 16), int(m, 16)) for i, ms in KP.items() for m in ms)
    for i, m in pins_rows: f.write('    {0x%08Xu, 0x%016Xull},\n' % (i, m))
    if not pins_rows: f.write('    {0u, 0ull},\n')
    f.write('};\n')
# Locale lines: en-US (the template translators start from) and zh-CN from the game's own Chinese.
loc_out = os.path.splitext(out_path)[0] + '_locale.json'
en_lines = {}
for c, n, v, i, g, fl, pc in out:
    en_lines['%08X' % i] = n + (' (' + v + ')' if v else '')
json.dump({'en': en_lines, 'zh': zh_names}, open(loc_out, 'w', encoding='utf-8'), ensure_ascii=False)
print(len(extras), 'extras', collections.Counter(r[6] for r in extras))
print(len(themed), 'group entries', {PN.THEMES[t]: n for t, n in sorted(collections.Counter(t for t, *_ in themed).items())},
      'of them extras', sum(r[3] for r in themed))
print(len(out), 'items', len(keys), 'categories', dict(stats))
