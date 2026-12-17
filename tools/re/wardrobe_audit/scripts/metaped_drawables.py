"""Inventory of the game's MetaPed clothing drawables, from the public name list (Vice Viewer VI, names.txt.gz).

Every <family>_<body>_<index>_..._full.#dr / .#dr name is one piece the game can draw: this lists them per family and
body with a readable name, the Wardrobe category and the Extra Pieces group (piece_names.py). It is the target list for
the pieces outside the catalog: a piece goes on a ped by its MetaPed key (item, pack), and item ids are opaque (not a
hash of the drawable name; checked against every catalog and kit item with joaat / FNV over 1.4 million name forms), so
a drawable can only be listed in the Wardrobe once a game table gives its item id (kit_settings' item table, the story
outfit sets, the ped kits in packs/base/data/character_kits_streamed.rpf, or metaped_models).

usage: python3 metaped_drawables.py names.txt.gz OUT.json
"""
import collections
import gzip
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from piece_names import THEMES, family_name, family_category, theme_of_family  # noqa: E402

BODY = re.compile(r'^([a-z0-9_]+?)_(mr1|fr1|mb1|fb1|mo1|fo1|mk1|mi1|mc1|fc1|msk1|fsk1)_(\d{3})(?:_|$)')
NOT_CLOTHING = re.compile(r'(^|_)(head|hand|feet|teeth|eyes|tagname)$|^legacypedworld|^hc_')


def main(names, out):
    fam = collections.defaultdict(lambda: collections.defaultdict(set))
    with gzip.open(names, 'rt', errors='ignore') as f:
        for line in f:
            p = line.split('\t')[0].strip()
            if not p.endswith('.#dr'):
                continue
            stem = p.replace('\\', '/').split('/')[-1][:-4].split('+')[0]
            m = BODY.match(stem)
            if m and not NOT_CLOTHING.search(m.group(1)):
                fam[m.group(1)][m.group(2)].add(m.group(3))
    rows = []
    for k in sorted(fam):
        t = theme_of_family(k)
        rows.append({'family': k, 'name': family_name(k), 'category': family_category(k),
                     'group': THEMES[t] if t is not None else None,
                     'bodies': {b: sorted(v) for b, v in sorted(fam[k].items())}})
    by = collections.Counter()
    for r in rows:
        for b, v in r['bodies'].items():
            by[(r['group'] or '-', b)] += len(v)
    summary = {'families': len(rows),
               'pieces': {b: sum(len(r['bodies'].get(b, [])) for r in rows) for b in ('mr1', 'fr1')},
               'by_group': {g: {'mr1': by[(g, 'mr1')], 'fr1': by[(g, 'fr1')]} for g in THEMES}}
    json.dump({'_doc': __doc__.split('\n\n')[1], 'summary': summary, 'families': rows}, open(out, 'w'), indent=1)
    print(json.dumps(summary, indent=1))


if __name__ == '__main__':
    main(*sys.argv[1:3])
