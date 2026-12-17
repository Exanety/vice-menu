"""The style of each kit-table group, for the names of the kit pieces outside the catalog (Extra Pieces).

kit_settings' item table (6620474a/b3378752: kit item bfafa398, group fd072ccf, MetaPed item 65121749, pack 3eaddcd7)
puts each MetaPed item in a group; most groups mix catalog pieces with pieces outside the catalog, and the catalog
pieces of a group are one style (every Army Cap, every Raffia Panama Hat). A group's style is its catalog pieces' most
common English name when at least half of them have it, else the words their names end with ("Bucket Hat"). The
generator shows it after a kit piece's number: "Hat 3 (like Army Cap)", which Spawn by Hash's name search finds too.

usage: python3 kit_styles.py kitset.json catalog_all.json text_en_all.json OUT.json
"""
import collections
import json
import sys

GENERIC = {'Cap', 'Hat', 'Shades', 'Shoes', 'Sneakers', 'Boots', 'Sandals', 'Mask', 'Helmet', 'Glasses'}
CLOTHING = ('C2286F01', 'B9B40A57')


def style(names):
    c = collections.Counter(names)
    top, n = c.most_common(1)[0]
    if len(names) >= 2 and n * 2 >= len(names):
        return top
    words = [x.split() for x in names]
    suf = []
    for k in range(1, min(len(w) for w in words) + 1):
        if len({tuple(w[-k:]) for w in words}) != 1:
            break
        suf = words[0][-k:]
    s = ' '.join(suf)
    return s if s and s not in GENERIC else None


def main(kitset, catalog, text, out):
    T = json.load(open(text))
    rows = json.load(open(kitset))['6620474a']['b3378752']
    cat = {int(x['id'], 16): x for x in json.load(open(catalog)) if x['cls'] in CLOTHING}

    def name(x):
        v = (x['labels'].get('00DCA6E6') or x['labels'].get('1E32A1BB') or [None])[0]
        if v and v.startswith('0x'):
            v = T.get('0x' + v[2:].upper())
        return v or None

    groups = collections.defaultdict(list)
    for r in rows:
        if r['fd072ccf'] and r['65121749'] in cat:
            n = name(cat[r['65121749']])
            if n:
                groups[r['fd072ccf']].append(n)
    res = {}
    for g, names in sorted(groups.items()):
        s = style(names)
        if s:
            res['%08X' % g] = s
    json.dump(res, open(out, 'w'), indent=1, ensure_ascii=False, sort_keys=True)
    print(len(res), 'kit groups with a style of', len(groups), 'with catalog pieces')


if __name__ == '__main__':
    main(*sys.argv[1:5])
