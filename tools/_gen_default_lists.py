"""Builds the default data/vehicles.txt and data/peds.txt shipped with Kerosene.

Inputs (not shipped): the 327 vehicle names (every "<name>/vehicleinfo" entry in the public
ViceViewerVI/OpenVI-CE name list) and the ped kit names (".#kit" entries). Categories here are a
best guess from the names; tools/extract_models.py replaces them with the exact archive categories
read from your own game files. The shipped peds.txt has since been rebuilt by tools/gen_ped_categories.py
(categories from the names and the 1.0.2.1 data dump) and tools/gen_animals.py (animals).
"""
import sys, re
veh = [l.strip() for l in open(sys.argv[1]) if l.strip()]
kits = [l.strip() for l in open(sys.argv[2]) if l.strip()]
extra_peds = sys.argv[3].split(",") if len(sys.argv) > 3 else []

V = {
 "Super": "infernus2 cheetah2 tempesta zorrusso emerus thrax italirsx furia",
 "Sports": "banshee buffalo buffalo6 carbonizzare comet7 coquette coquette4 drafter elegy futo growler jugular neon paragon penumbra penumbraff raiden schafter3 sultan vectre vstr sugoi",
 "Sports Classics": "cometretro coquette2 sentinelclassic2 manana",
 "Muscle": "buccaneer chino dominator dominator7 dominator9 dominatorclassic gauntlet4 gauntlet5 hermes impaler5 impaler6 phoenix ruiner slamvan stallion tulip tulip2 vamos vigero3 deviant hustler picador",
 "Coupes & Sedans": "emperor intruder primo schafters stanier stanier55 stanierg2 tailgater2 zion2 fr36 windsor2 asterope2 willard",
 "SUVs & Pickups": "baller2 baller8 cavalcade3 dubsta granger granger3600lx xls toros jubilee aleutian astron gresleyxt landstalker2 patriot3 rancher bobcatxl yosemite yosemite1500 bison bison1800 bison3800 bison4 bison900 walton",
 "Off-Road": "mesa rebel riata riataclassic sandking_4dr sandkingxt kamacho caracara4x4 hellion outlaw dominatorbuggy blazer4 verus bfinjection4",
 "Motorcycles & Bicycles": "bmx cruiser scorcher tribike fcr enduro manchez sanchez lectro nightblade2 esskey cliffhanger double",
 "Emergency & Military": "ambulance ambulance2 firetruk2 riot stockade polmav coastguard apc rhino",
 "Helicopters": "buzzard cargobob maverick polmav seasparrow supervolito swift valkyrie volatus",
 "Planes": "dodo duster duster2 jet jet2 lazer mallard mammatus nimbus shamal",
 "Boats": "dinghy kayak marquis seashark squalo inflatableflamingo inflatabletowring pontoon seaenchantress coastguard airgator swamp",
 "Industrial & Utility": "benson biff bulldozer crane digger dump flatdeck forklift hauler mule packer phantom3 rubble telehandler tiptruck towtruck tractor2 furrowtc2350 muckspreader spreader sprayer airtug ripley caddy caddy2 golfcarthotrod",
 "Vans & Buses": "airbus boxville burrito bus2 coach journey minivan rentalbus rumpo shuttle speedo taco youga2 yougaxl",
 "Trailers & Trains": "baletrailer graintrailer freighttrailer quadtrailer freight freightcar freightgrain tankercar train traincar2 metrotrain2",
}
order = ["Super","Sports","Sports Classics","Muscle","Coupes & Sedans","SUVs & Pickups","Off-Road",
         "Motorcycles & Bicycles","Emergency & Military","Helicopters","Planes","Boats",
         "Industrial & Utility","Vans & Buses","Trailers & Trains","Unreleased & Uncategorised"]
cat_of = {}
for c, s in V.items():
    for n in s.split():
        cat_of.setdefault(n, []).append(c)
unknown_named = [n for n in cat_of if n not in veh]
assert not unknown_named, unknown_named          # every listed name must be a real vehicle
out = ["# Kerosene vehicle list: category|model name  (64-bit key = low 64 bits of MurmurHash3_x64_128(seed 0) of the",
       "# lower-case name, computed by the plugin). Default categories are a best guess from the names;",
       "# run tools/extract_models.py on your game folder for the exact archive categories.",
       "# Optional third column overrides the key: category|name|0x0123456789ABCDEF"]
count = 0
for c in order:
    names = sorted(n for n in veh if c in cat_of.get(n, [])) if c != order[-1] else \
            sorted(n for n in veh if n not in cat_of or n.startswith("trailer"))
    if c == "Trailers & Trains":
        names = sorted(set(names) | {n for n in veh if n.startswith("trailer")})
    if c == order[-1]:
        names = sorted(n for n in veh if n not in cat_of and not n.startswith("trailer"))
    for n in names:
        out.append(f"{c}|{n}"); count += 1
open("vehicles.txt", "w").write("\n".join(out) + "\n")
placed = {l.split("|")[1] for l in out if not l.startswith("#")}
assert placed == set(veh), set(veh) - placed
print("vehicles:", len(veh), "lines:", count)

police = re.compile(r"polic|cop|sheriff|swat|trooper|deputy|marshal|ranger|dispatch|_agents|mutandis")
def ped_cat(k):
    if "player" in k: return "Player & Protagonists"
    if re.match(r"^cr[a-z]_", k) or k.startswith("a_c_"): return "Animals"
    if police.search(k): return "Police & Law"
    if k.startswith("cs_"): return "Story Characters"
    if k.startswith("g_"): return "Gangs"
    if k.startswith("a_m_"): return "Ambient Male"
    if k.startswith("a_f_"): return "Ambient Female"
    if k.startswith("s_"): return "Service & Workers"
    return "Mission & Other"
porder = ["Player & Protagonists","Story Characters","Police & Law","Gangs","Animals","Ambient Male",
          "Ambient Female","Service & Workers","Mission & Other"]
peds = sorted(set(kits) | set(extra_peds))
rows = {c: [] for c in porder}
for k in peds: rows[ped_cat(k)].append(k)
pout = ["# Kerosene ped list: category|model name. Built from the ped wardrobe kit names in the public",
        "# GTA VI name list; not every kit is a spawnable model, so the plugin checks each one in game",
        "# (IS_MODEL_A_PED with the full 64-bit key) and hides the ones the game rejects.",
        "# player_story000_00 is the protagonist model (its key 0x6B13B6B43F959856 is confirmed in game)."]
for c in porder:
    for k in rows[c]: pout.append(f"{c}|{k}")
open("peds.txt", "w").write("\n".join(pout) + "\n")
print("peds:", len(peds), {c: len(v) for c, v in rows.items()})
