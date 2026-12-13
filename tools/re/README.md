# Data generators for the Wardrobe and Animations menus

These rebuild `src/wardrobe_catalog.inc` and `src/animations_data.inc` from the game's files. Paths at the top of
each script point at the analysis workspace they were run in; adjust them to your extraction folder.

1. Extract with vicerpf (`tools/bin/vicerpf`):
   - `pack/story000/story000.rpf/data/itemdatabase/catalog_sp.rpf/catalog_sp.zmt` (item catalog, PSIN)
   - `data.rpf/data/scenario/info/*.zmt` and `data.rpf/data/scenario/conditionalanims/*.zmt`
   - the English text tables (`data.rpf/8410e9bb60b98d7e.rpf`, converted to JSON)
2. `cat.py` decodes the catalog items (`items.json`); `dec.py` decodes the whole catalog (`cat_sp.json`), whose
   map `50b297c8` holds each item's localisation labels.
3. `gen_wardrobe.py` writes the wardrobe catalog (names, colours, categories, gender tags).
4. `walk.py` + the scenario step in the session notes write `scen.json`; `gen_scen.py` writes the animation list.

`psin.py` / `dec.py` are a small PSIN (PSO v122) reader: block table, LSCH schema, arrays (types 82/92),
sorted maps (type 113: { u64, u64 ref, u16 count }), hash pools (type 77).

`catalog_classes.py items.json` lists the catalog's item classes (clothing, cosmetic, vehiclemod...) and which carry a
gender tag: a check that the Wardrobe has every piece (0.10.0: clothing + cosmetic = the 6,311 items).
