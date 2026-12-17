"""Rebuilds the human part of data/peds.txt (and the built-in copy in src/models_default.inc) by category.

Usage: python tools/gen_ped_categories.py [--dump peds.json] [--names names.txt.gz] [--write]
(defaults: tools/bin/peds.json and tools/bin/names.txt.gz, the same place as tools/gen_animals.py's name list)

Sources:
  * the current data/peds.txt: every model it lists stays (the Animals/<Class>/<Habitat> lines are kept as they are:
    tools/gen_animals.py writes those), except the old a_c_* animals (REMOVED below), which the game doesn't have;
  * peds.json from DurtyFree's gta-vi-data-dumps (https://github.com/DurtyFree/gta-vi-data-dumps, game build 1.0.2.1):
    2,714 ped records, 331 with their model name. Each record's Hash is joaat32(model name). Its Personality,
    RelationshipGroup and DefaultWeaponLoadout fields help put mission peds where they belong (a mission ped with a
    gang personality is a gang member, one in the cop group is police);
  * the Vice Viewer VI name list (names.txt.gz, the game's public file names): every name and name part in it is
    hashed with joaat32 and matched against the dump's unnamed records. A match is a ped model of 1.0.2.1, so any the
    list lacks is added.
Without --write it prints the categories and what would change.

Categories come from the model name (prefix and words) and the dump, never from the category a model had before,
so running this again gives the same file. Rules, first match wins: arcade machine game characters (ag_), player
models, celebrity cameos, story characters (cs_), mannequins, the dump's cop / coast guard / military / gang /
prisoner / bouncer / stripper data, then the words of the name (swat, tactical, navy, security, firefighter, dj,
golfer, beach, construction, driver, shopkeeper, bartender, tattoo...), then the prefix (a_m_ / a_f_ ambient, s_
service, g_ gangs, m_ story missions, ie_ random events, ex_ exploration, the rest mission and other). The ESP's
ped groups (src/visuals.cpp pedInfo) and the selftest (Ambient Male first) use these names: keep them in step.
"""
import argparse
import gzip
import json
import os
import re
import sys
from collections import Counter, OrderedDict

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
DEF_DUMP = os.path.join(ROOT, "tools", "bin", "peds.json")
DEF_NAMES = os.path.join(ROOT, "tools", "bin", "names.txt.gz")

# The order the categories show in (the menu lists them in the order of their first line).
ORDER = [
    "Player & Protagonists", "Story Characters", "Celebrities & Cameos", "Arcade Games", "Police & Law", "SWAT & Tactical",
    "Military & Coast Guard", "Security & Guards", "Fire & Medical", "Gangs", "Criminals & Prisoners",
    "Ambient Male", "Ambient Female", "Beach & Water", "Sports & Fitness", "Nightlife & Entertainment",
    "Service & Workers", "Shops & Retail", "Food & Drink", "Tattoo & Salons", "Trades & Labor", "Drivers & Transport",
    "Story Missions", "Random Events", "Exploration & Secrets", "Mission & Other", "Mannequins",
]

# The talent (cs_tal_*) cameos and other cameos, with the names shown. Only names that are known go here: Kodak Black
# (cs_tal_kb) is confirmed in game, Sexyy Red (cs_tal_sr, the only female talent head: cs_tal_sr_head_fr1_...) is very
# likely; the others keep a neutral name until someone sees who they are.
CAMEOS = OrderedDict([
    ("cs_tal_kb", "Kodak Black"),
    ("cs_tal_sr", "Sexyy Red"),
    ("cs_tal_bu", "Cameo (BU)"),
    ("cs_tal_dj_bd", "Cameo (DJ BD)"),
    ("cs_tal_dj_sj", "Cameo (DJ SJ)"),
    ("cs_tal_sk", "Cameo (SK)"),
    ("cs_jimmy_de_santa", "Jimmy De Santa"),  # Michael's son from GTA V
])

# Other names worth showing. The two player models by the dump's PlayerPersonality (player_lucia / player_jason); the
# characters of the arcade machine games (ag_*): the name list has americasminigame000/arcade_beatemup, arcade_twinstick
# ("twin_stick_shooter") and arcade_indiepuzzle ("puzzle_adventure"), so beu, tss and pag are those games; the beuz
# models use the dump's standard_zombie component set.
NAMES = {
    "player_story000_00": "Lucia (Player Model)", "player_story000_01": "Jason (Player Model)",
    "ag_beu_player01_m_00": "Beat 'Em Up: Player 1", "ag_beu_player02_f_00": "Beat 'Em Up: Player 2",
    "ag_beu_player03_m_00": "Beat 'Em Up: Player 3", "ag_beu_bosses_f_00": "Beat 'Em Up: Boss (Female)",
    "ag_beu_bosses_m_00": "Beat 'Em Up: Boss (Male)", "ag_beu_f_00": "Beat 'Em Up: Female", "ag_beu_m_00": "Beat 'Em Up: Male",
    "ag_beuz_f_00": "Beat 'Em Up: Zombie (Female)", "ag_beuz_m_00": "Beat 'Em Up: Zombie (Male)",
    "ag_beuz_m_01": "Beat 'Em Up: Zombie (Male) 2", "ag_tss_player01_m_00": "Twin-Stick Shooter: Player 1",
    "ag_tss_player02_f_00": "Twin-Stick Shooter: Player 2", "ag_tss_m_00": "Twin-Stick Shooter: Male",
    "ag_pag_m_00": "Puzzle Adventure: Male",
}
NAMES.update(CAMEOS)

# From an old name list; the game says these don't exist (checked in game), and neither the dump nor the name list has them.
REMOVED = {"a_c_alligator_01", "a_c_bat_01", "a_c_crawfish_01", "a_c_goosecanada_01", "a_c_parrot_01", "a_c_turkeywild_01"}

# Story characters whose job puts them with the others of that job.
CS_JOBS = {"cs_deputy_giordano": "Police & Law", "cs_deputy_preci": "Police & Law", "cs_dirtycop_01": "Police & Law",
           "cs_dirtycop_02": "Police & Law", "cs_fire_marshal": "Fire & Medical"}

# Words in model names: each pattern is searched in every word of the name (the parts between underscores) and every
# pair of neighbouring words, so ^ anchors a word start and $ a word end.
WORDS = [
    ("Military & Coast Guard", r"coastguard|navy|army|military|soldier|^marine$|^marines$"),
    ("SWAT & Tactical", r"swat|tactical"),
    ("Police & Law", r"polic|sheriff|deputy|trooper|ranger|dispatch|dirtycop|^cops?$|^copsc$|mmcops|mutandis"),
    ("Security & Guards", r"security(?!reception)|^guard|guard$|guard_|bouncer|bodyguard|golfmarshal|warden"),
    ("Fire & Medical", r"firefight|^emt$|paramedic|medicalstaff|lifeguard|^fire_?marshal"),
    ("Criminals & Prisoners", r"prisoner|^priso$|criminal|robber|thief|scammer"),
    ("Nightlife & Entertainment", r"^dj|clubdj|stripclub|dancer|musician|nightlife|nine1nine|starlet"),
    ("Beach & Water", r"beach|swim|nudist|scuba|(?<!truck)surf|bikini|fishing"),
    ("Sports & Fitness", r"golfer|cyclist|tennis|fitness|motocross|mountainbiker|yoga|basketball|hiker|raceway|"
                         r"activewear|jogger|skater|bodybuilder|motorcyclesport"),
    ("Trades & Labor", r"construction|contractor|factory|farmworker|dockworker|warehouseworker|logging|landscaper|"
                       r"sanitation|municipal|utilities|industrialcleaner|genmech|scrapyard|junkyard|cattlerancher|"
                       r"migrantworker|bridgeoperator|cemeterycaretaker"),
    ("Drivers & Transport", r"driver|pilot|airline|flightschool|ferry|taxi|towtruck|tollbooth|airfieldoperator|"
                            r"helipadoperator|chauffeur"),
    ("Shops & Retail", r"shopkeeper|shopelectronics|shopliquor|ammunation|pawnshop|jewelrystore|clothingshop|carrentalstaff|"
                       r"gasstation"),
    ("Food & Drink", r"barstaff|bartender|barista|barhipster|kitchenstaff|restaurant|waitingstaff|waitstaff|delicafe|"
                     r"delistaff|burgershot|tacobomb|waffles|pollodiablo|fastfood|foodtruck|concessionstaff|winerystaff"),
    ("Tattoo & Salons", r"tattoo|salon|barber|clipfade|cutz$|spastaff"),
]
WORDS = [(c, re.compile(p)) for c, p in WORDS]
# which word rules apply to which kind of model: ambient people only get the themes, never jobs
AMBIENT_RULES = {"Criminals & Prisoners", "Nightlife & Entertainment", "Beach & Water", "Sports & Fitness"}
AMBIENT_ONLY = {"Beach & Water"}  # beach club staff stay with the service workers
# themes and jobs that only service (s_) and gang (g_) models get by their words: a mission ped keeps its mission
JOB_RULES = {"Beach & Water", "Sports & Fitness", "Nightlife & Entertainment", "Trades & Labor", "Drivers & Transport",
             "Shops & Retail", "Food & Drink", "Tattoo & Salons"}


def joaat(s):
    h = 0
    for c in s.lower().encode():
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    return (h + (h << 15)) & 0xFFFFFFFF


assert joaat("ag_beuz_f_00") == 0x9388BA6A

PED_NAME = re.compile(r"^(a|cs|csb|ig|s|g|u|m|mp|cmp|ci|cr[a-z]|ag|ex|player|ie|csc|css|cti|com|con|fro|ft|ho|aft|sfh|"
                      r"sws|shops)_[a-z0-9_]+$")


def names_from_list(path, wanted):
    """joaat-match every name, file base name and name part of the Vice Viewer VI list against `wanted` hashes."""
    found = {}
    recent = set()  # the list is sorted, so repeats are close together; a small window keeps memory low

    def test(s):
        if s in recent:
            return
        if len(recent) > 100000:
            recent.clear()
        recent.add(s)
        h = joaat(s)
        if h in wanted:
            found.setdefault(h, set()).add(s)

    # whole names and base names, and every part of a name that starts with a ped model prefix, with each ending
    with gzip.open(path, "rt", encoding="utf-8", errors="replace") as f:
        for line in f:
            if line.startswith("#"):
                continue
            for part in re.split(r"[/\\]", line.split("\t")[0].strip().lower()):
                base = re.sub(r"\.[#a-z0-9_]+$", "", part)  # .#ft .#dr .ymt ...
                for s in (part, base, base.split(".")[0], re.sub(r"(\+hi|\+lo|\+hidr|_lod\w*|_hi|_lo)$", "", base)):
                    test(s)
                for t in re.findall(r"[a-z0-9_]+", part):
                    w = t.split("_")
                    for i in range(len(w)):
                        if PED_NAME.match(w[i] + "_x"):
                            for k in range(i + 2, len(w) + 1):
                                test("_".join(w[i:k]))
    out = {}
    for h, cands in found.items():
        good = sorted(c for c in cands if PED_NAME.match(c))  # "contact" and the like hash the same by chance
        if good:
            out[h] = good[0]
    return out


def classify(n, rec):
    """The category of human model n; rec is its peds.json record (or None)."""
    rec = rec or {}
    pers = rec.get("Personality") or ""
    rel = rec.get("RelationshipGroup") or ""
    loadout = rec.get("DefaultWeaponLoadout") or ""
    words = n.split("_")

    def hit(cat):
        rx = dict(WORDS)[cat]
        return any(rx.search(w) for w in words) or any(rx.search("_".join(words[i:i + 2])) for i in range(len(words) - 1))

    if n.startswith("ag_"):
        return "Arcade Games"
    if n.startswith("player_") or "_player" in n:
        return "Player & Protagonists"
    if n in CAMEOS:
        return "Celebrities & Cameos"
    if n in CS_JOBS:
        return CS_JOBS[n]
    if n.startswith("cs_"):
        return "Story Characters"
    if n.startswith("shops_") and "mannequin" in n:
        return "Mannequins"
    ambient = n.startswith("a_")
    if not ambient:
        # what the game's own data says about the ped
        if pers == "coastguard":
            return "Military & Coast Guard"
        if pers == "military":
            return "Military & Coast Guard"
        if rel == "cop" or loadout == "lo_police_officer" or pers == "dirty_cop":
            return "SWAT & Tactical" if hit("SWAT & Tactical") else "Police & Law"
        if pers.startswith("gang_") or rel.startswith("rel_gang_"):
            return "Gangs"
        if n.startswith("g_") and "security" not in n:
            return "Gangs"
        if pers == "bouncer" or rel == "rel_guard":
            return "Security & Guards"
        if pers == "prisoner":
            return "Criminals & Prisoners"
        if pers == "stripper":
            return "Nightlife & Entertainment"
    if pers == "criminal":
        return "Criminals & Prisoners"
    if ambient and pers == "sporty":
        return "Sports & Fitness"
    for cat, _ in WORDS:
        if ambient and cat not in AMBIENT_RULES or not ambient and cat in AMBIENT_ONLY:
            continue
        if not ambient and not n.startswith(("s_", "g_")) and cat in JOB_RULES:
            continue  # mission peds keep their mission; a few job words in them aren't enough
        if hit(cat):
            return cat
    if n.startswith("a_m_"):
        return "Ambient Male"
    if n.startswith("a_f_"):
        return "Ambient Female"
    if n.startswith("s_"):
        return "Service & Workers"
    if n.startswith("g_"):
        return "Security & Guards" if "security" in n else "Gangs"
    if n.startswith("m_"):
        return "Story Missions"
    if n.startswith("ie_"):
        return "Random Events"
    if n.startswith("ex_"):
        return "Exploration & Secrets"
    return "Mission & Other"


def read_lines(path):
    raw = open(path, encoding="utf-8", newline="").read()
    nl = "\r\n" if "\r\n" in raw else "\n"
    return raw.replace("\r\n", "\n").split("\n"), nl


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dump", default=DEF_DUMP)
    ap.add_argument("--names", default=DEF_NAMES)
    ap.add_argument("--write", action="store_true")
    a = ap.parse_args()

    peds_path = os.path.join(ROOT, "data", "peds.txt")
    lines, nl = read_lines(peds_path)
    header = []
    for l in lines:
        if not l.startswith("#"):
            break
        header.append(l)
    rows = [l for l in lines if l and not l.startswith("#")]
    animals = [l for l in rows if l.startswith("Animals") and l.split("|")[1] not in REMOVED]
    old = OrderedDict()
    for l in rows:
        if not l.startswith("Animals"):
            old[l.split("|")[1].strip()] = l.split("|")[0]
    animal_names = {l.split("|")[1] for l in animals}

    dump = json.load(open(a.dump, encoding="utf-8"))
    by_hash = {r["Hash"]: r for r in dump}
    named = {r["Name"] for r in dump if r.get("Name")}
    unnamed = {r["Hash"] for r in dump if not r.get("Name")}
    matched = names_from_list(a.names, unnamed) if os.path.exists(a.names) else {}
    if not matched:
        print("note: no name list at", a.names, "- only the dump's own names are used", file=sys.stderr)
    game = named | set(matched.values())

    humans = set(old) | {n for n in game if n not in animal_names and not re.match(r"^cr[a-z]_", n)}
    humans -= REMOVED
    added = sorted(humans - set(old))
    cats = {n: classify(n, by_hash.get(joaat(n))) for n in humans}

    out = list(header)
    for c in ORDER:
        for n in sorted(x for x in humans if cats[x] == c):
            out.append(f"{c}|{n}||name={NAMES[n]}" if n in NAMES else f"{c}|{n}")
    stray = sorted(set(cats.values()) - set(ORDER))
    assert not stray, stray
    out += animals

    count = Counter(cats.values())
    print("categories:")
    for c in ORDER:
        print(f"  {count[c]:5d}  {c}")
    print(f"  {len(animals):5d}  Animals (kept from peds.txt)")
    print("models:", len(humans) + len(animals), "humans:", len(humans), "animals:", len(animals))
    print("dump: %d records, %d named, %d unnamed of which %d named from the name list, %d left unnamed"
          % (len(dump), len(named), len(unnamed), len(matched), len(unnamed) - len(matched)))
    print("added:", ", ".join(f"{n} ({'dump name' if n in named else 'name list'}, {cats[n]})" for n in added) or "none")
    print("removed:", ", ".join(sorted(REMOVED & (set(old) | {l.split('|')[1] for l in rows}))) or "none")
    moved = Counter((old[n], cats[n]) for n in old if n in cats and old[n] != cats[n])
    for (f, t), k in sorted(moved.items(), key=lambda x: -x[1]):
        print(f"  moved {k:4d}  {f} -> {t}")
    if not a.write:
        return
    open(peds_path, "w", encoding="utf-8", newline="").write(nl.join(out) + nl)

    # the built-in fallback copy
    p = os.path.join(ROOT, "src", "models_default.inc")
    src = open(p, encoding="utf-8", newline="").read()
    nl2 = "\r\n" if "\r\n" in src else "\n"
    s = src.replace("\r\n", "\n")
    i = s.index("static const char* const kDefaultPeds[] = {")
    j = s.index("};", i)
    chunks, cur = [], "   "
    for e in (l for l in out if l and not l.startswith("#")):
        item = ' "' + e.replace("\\", "\\\\").replace('"', '\\"') + '",'
        if len(cur) + len(item) > 118:
            chunks.append(cur)
            cur = "   "
        cur += item
    chunks.append(cur)
    s = s[:i] + "static const char* const kDefaultPeds[] = {\n" + "\n".join(chunks) + "\n" + s[j:]
    open(p, "w", encoding="utf-8", newline="").write(s.replace("\n", nl2))
    print("wrote data/peds.txt and src/models_default.inc")


if __name__ == "__main__":
    main()
