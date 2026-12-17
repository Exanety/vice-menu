#!/bin/sh
# Rebuild everything in /home/claude/re/out/completeness from the game files (decoded JSON goes to /tmp/dec).
set -e
S=$(dirname "$0"); RE=${RE:-/home/claude/re}; T=$RE/tools/re; X=$RE/x; D=${D:-/tmp/dec}
mkdir -p $D
python3 $S/psin2.py $T/cat/catalog_shop_sp.zmt     $D/catalog_shop_sp.json
python3 $S/psin2.py $X/catalog_price_sp.zmt        $D/catalog_price_sp.json
python3 $S/psin2.py $T/cat/catalog_awards_sp.zmt   $D/catalog_awards_sp.json
python3 $S/psin2.py $T/cat/catalog_unlocks_sp.zmt  $D/catalog_unlocks_sp.json
python3 $S/psin2.py $X/catalog_rank_definitions_sp.zmt $D/catalog_rank_definitions_sp.json
python3 $S/psin2.py $T/cat/kit_settings.zmt        $D/kitset.json
python3 $S/psin2.py $T/shop_swatches.zmt           $D/swatch.json
python3 $S/psin2.py $T/cat/kitped_definitions.zmt  $D/kitped.json 890aca98
python3 $S/psin2.py $T/cat/outfittagcatalogue.zmt  $D/otc.json 9e7a91d4
python3 $S/psin2.py $T/cat/metapeds.zmt            $D/metapeds.json dd77771e
python3 $S/psin2.py $T/pedgarmentpresets_v2.zmt    $D/gp.json 8419ab01
python3 $S/mpmodels.py $X/metaped_models.zmt       $D/mpm.json
python3 $S/build_flags.py
python3 $S/build_extra.py
# 0.12.0: kit groups' styles ("Hat 3 (like Army Cap)") and the inventory of MetaPed drawables in the name list
python3 $S/kit_styles.py $D/kitset.json $RE/catalog_all.json $RE/text_en_all.json $S/../kit_styles.json
python3 $S/metaped_drawables.py $RE/tools/bin/names.txt.gz $S/../metaped_drawables.json
# 0.12.0: the NPC kit pieces (kind 4) from the ped kit files (character_kits_streamed.rpf, decoded .#kit files in $KITS)
KITS=${KITS:?set KITS to the folder of .#kit files extracted from packs.rpf/f06b207fe115dd02.rpf}; REPO=$(cd $S/../../../.. && pwd)
python3 $S/npc_kits.py $KITS $REPO/src/wardrobe_catalog.inc $RE/tools/bin/names.txt.gz $REPO/data/peds.txt $S/../npc_kit_items.json \
    --categories $REPO/research/wardrobe/metaped_categories.txt
