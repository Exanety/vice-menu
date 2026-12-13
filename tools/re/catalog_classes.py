"""Which item classes the game's catalog holds, and how many carry a gender tag (only clothing does).

Usage: python tools/re/catalog_classes.py items.json
items.json comes from cat.py (catalog_sp.zmt). Checked for 0.10.0: clothing 4,859 + cosmetic 1,452 = the 6,311 items
of src/wardrobe_catalog.inc, so the Wardrobe lists every piece the game has.
"""
import collections
import json
import sys


def joaat(s):
    h = 0
    for c in s.lower().encode():
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    return (h + (h << 15)) & 0xFFFFFFFF


NAMES = {joaat(n): n for n in ("clothing", "cosmetic", "vehiclemod", "weapon_mod", "document", "collectible", "consumable",
                               "vehicle", "weapon", "Property", "Ammo")}
MALE, FEMALE = 0xBA83522E, 0x207EC4AF

items = json.load(open(sys.argv[1] if len(sys.argv) > 1 else "items.json"))
count = collections.Counter(it["h16"] for it in items)
gendered = collections.Counter(it["h16"] for it in items if {a for a, _ in it["tags"]} & {MALE, FEMALE})
print(f"{len(items)} items")
for cls, n in count.most_common():
    print(f"  {cls:08X} {NAMES.get(cls, '?'):12s} {n:6d}  gender-tagged {gendered.get(cls, 0)}")
