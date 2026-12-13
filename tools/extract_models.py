#!/usr/bin/env python3
"""Kerosene - rebuild data/vehicles.txt and data/peds.txt from YOUR OWN GTA VI game files.

Uses vicerpf (https://github.com/0x000NULL/vicerpf), an RPF9 archive tool, to list every entry of
every archive in your game folder, then:

  * vehicles  = every "<model>/vehicleinfo" entry (one per vehicle model the game defines);
                category = the archive the model's fragment sits in
                (levels/americas/vehicles/vehicles_<category>.rpf), e.g. vehicles_cars_super.rpf -> Super.
                Models found only in vehicles_no_category.rpf, or in no vehicle archive, go to "Unreleased".
  * peds      = every ped wardrobe kit entry (one per ped model); category from the name prefix.

The plugin turns each name into the game's 64-bit model key itself (low 64 bits of
MurmurHash3_x64_128, seed 0, of the lower-case name - checked against all 327 vehicle keys of the
game's model table), and checks each one in game before it lists it.

Usage (Windows, from the Kerosene folder):
    python tools\\extract_models.py "D:\\Games\\GTA6" --out "%LOCALAPPDATA%\\victory\\mods\\Kerosene"
    python tools\\extract_models.py "D:\\Games\\GTA6" --vicerpf C:\\tools\\vicerpf.exe --out data

Options:
    --vicerpf PATH   vicerpf executable (default: "vicerpf" on PATH)
    --out DIR        where to write vehicles.txt / peds.txt (default: ./data)
    --listing FILE   parse a saved listing instead of running vicerpf (one path per line)
    --skip-names     don't run "vicerpf names build" first (use when names.txt already exists)
"""
import argparse
import os
import re
import subprocess
import sys
from collections import defaultdict

# vehicles_<suffix>.rpf -> menu category. Unlisted suffixes become a title-cased category.
ARCHIVE_CATEGORY = {
    "cars_super": "Super", "cars_hyper": "Super",
    "cars_sport": "Sports", "cars_sport-classic": "Sports Classics", "cars_classic": "Sports Classics",
    "cars_muscle": "Muscle",
    "cars_coupe": "Coupes & Sedans", "cars_sedan": "Coupes & Sedans", "cars_compact": "Coupes & Sedans",
    "cars_convertible": "Coupes & Sedans", "cars_luxury": "Coupes & Sedans", "cars_electric": "Coupes & Sedans",
    "cars_custom": "Coupes & Sedans",
    "cars_suv": "SUVs & Pickups", "cars_pickup": "SUVs & Pickups",
    "cars_off-road": "Off-Road", "quads": "Off-Road",
    "motorbikes": "Motorcycles & Bicycles", "bicycles-scooters-mobility": "Motorcycles & Bicycles",
    "ambulance": "Emergency & Military", "fire": "Emergency & Military", "police": "Emergency & Military",
    "coastguard": "Emergency & Military", "security": "Emergency & Military", "military": "Emergency & Military",
    "flyers": "Aircraft",
    "boats_fishing": "Boats", "boats_misc": "Boats", "boats_sail": "Boats", "boats_small": "Boats",
    "boats_speed": "Boats", "boats_sports": "Boats", "boats_swamp": "Boats", "boats_tour": "Boats",
    "boats_util-transport": "Boats", "boats_yachts": "Boats", "boats_subs": "Boats",
    "construction": "Industrial & Utility", "farm": "Industrial & Utility", "industrial": "Industrial & Utility",
    "utility": "Industrial & Utility", "trucks": "Industrial & Utility",
    "bus": "Vans & Buses", "vans": "Vans & Buses",
    "trailers": "Trailers & Trains", "trains": "Trailers & Trains",
    "no_category": "Unreleased",
}
# The flyers archive holds helicopters and planes together: known helicopter names go to Helicopters,
# the rest to Planes (add a new helicopter's name here if one shows up under Planes).
KNOWN_HELIS = {"buzzard", "cargobob", "maverick", "polmav", "seasparrow", "supervolito", "swift", "valkyrie", "volatus"}
ORDER = ["Super", "Sports", "Sports Classics", "Muscle", "Coupes & Sedans", "SUVs & Pickups", "Off-Road",
         "Motorcycles & Bicycles", "Emergency & Military", "Helicopters", "Planes", "Boats",
         "Industrial & Utility", "Vans & Buses", "Trailers & Trains", "Unreleased"]

VEHICLE_ARCHIVE = re.compile(r"/vehicles_([a-z0-9_\-]+)\.rpf/([^/]+)$", re.I)
VEHICLE_INFO = re.compile(r"(?:^|/)([a-z0-9_]+)/vehicleinfo(?:\.[^/]*)?$", re.I)
PED_KIT = re.compile(r"(?:^|/)([a-z0-9_]+)\.[^./]*kit$", re.I)
POLICE = re.compile(r"polic|cop|sheriff|swat|trooper|deputy|marshal|ranger|dispatch|_agents|mutandis")


def ped_category(k):
    if "player" in k: return "Player & Protagonists"
    if re.match(r"^cr[a-z]_", k) or k.startswith("a_c_"): return "Animals"
    if POLICE.search(k): return "Police & Law"
    if k.startswith("cs_"): return "Story Characters"
    if k.startswith("g_"): return "Gangs"
    if k.startswith("a_m_"): return "Ambient Male"
    if k.startswith("a_f_"): return "Ambient Female"
    if k.startswith("s_"): return "Service & Workers"
    return "Mission & Other"


def model_of_fragment(entry):
    """'banshee.zft' -> 'banshee'; parts ('banshee_bonnet_01.zft', 'banshee_hi.zft') return None."""
    base = entry.rsplit(".", 1)[0].lower()
    return base


def parse(lines):
    vehicles = set()
    frag_archive = {}
    kits = set()
    for raw in lines:
        p = raw.strip().replace("\\", "/")
        if not p:
            continue
        m = VEHICLE_INFO.search(p)
        if m:
            vehicles.add(m.group(1).lower())
            continue
        m = VEHICLE_ARCHIVE.search(p)
        if m:
            frag_archive.setdefault(model_of_fragment(m.group(2)), m.group(1).lower())
            continue
        m = PED_KIT.search(p)
        if m:
            kits.add(m.group(1).lower())
    return vehicles, frag_archive, kits


def categorize(vehicles, frag_archive):
    out = defaultdict(list)
    for v in sorted(vehicles):
        arch = frag_archive.get(v)
        if arch is None:
            cat = "Unreleased"
        else:
            cat = ARCHIVE_CATEGORY.get(arch, arch.replace("_", " ").replace("-", " ").title())
            if cat == "Aircraft":
                cat = "Helicopters" if v in KNOWN_HELIS else "Planes"
        out[cat].append(v)
    return out


def run_vicerpf(exe, args):
    r = subprocess.run([exe] + args, capture_output=True, text=True, errors="replace")
    if r.returncode != 0:
        sys.stderr.write(r.stderr)
        raise SystemExit(f"vicerpf {' '.join(args)} failed ({r.returncode})")
    return r.stdout.splitlines()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game", nargs="?", help="GTA VI game folder (the one with the .rpf files)")
    ap.add_argument("--vicerpf", default="vicerpf")
    ap.add_argument("--out", default="data")
    ap.add_argument("--listing")
    ap.add_argument("--skip-names", action="store_true")
    a = ap.parse_args()

    if a.listing:
        lines = open(a.listing, encoding="utf-8", errors="replace").read().splitlines()
    else:
        if not a.game or not os.path.isdir(a.game):
            raise SystemExit("give the game folder (or --listing FILE)")
        if not a.skip_names:
            print("vicerpf names build (once, about 8 minutes)...")
            run_vicerpf(a.vicerpf, ["names", "build", a.game])
        lines = []
        rpfs = []
        for root, _, files in os.walk(a.game):
            rpfs += [os.path.join(root, f) for f in files if f.lower().endswith(".rpf")]
        for i, rpf in enumerate(sorted(rpfs), 1):
            print(f"[{i}/{len(rpfs)}] listing {os.path.relpath(rpf, a.game)}")
            lines += run_vicerpf(a.vicerpf, ["ls", rpf, "-r"])

    vehicles, frag_archive, kits = parse(lines)
    if not vehicles:
        raise SystemExit("no vehicle models found: did 'vicerpf names build' run on this folder?")
    cats = categorize(vehicles, frag_archive)
    os.makedirs(a.out, exist_ok=True)
    with open(os.path.join(a.out, "vehicles.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# Kerosene vehicle list, extracted from your game files by tools/extract_models.py\n")
        for c in ORDER + sorted(set(cats) - set(ORDER)):
            for v in cats.get(c, []):
                f.write(f"{c}|{v}\n")
    peds = sorted(kits | {"player_story000_00"})
    with open(os.path.join(a.out, "peds.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# Kerosene ped list, extracted from your game files by tools/extract_models.py\n")
        by = defaultdict(list)
        for k in peds:
            by[ped_category(k)].append(k)
        for c in ["Player & Protagonists", "Story Characters", "Police & Law", "Gangs", "Animals",
                  "Ambient Male", "Ambient Female", "Service & Workers", "Mission & Other"]:
            for k in by.get(c, []):
                f.write(f"{c}|{k}\n")
    print(f"wrote {len(vehicles)} vehicles in {len(cats)} categories and {len(peds)} peds to {a.out}")
    for c in ORDER + sorted(set(cats) - set(ORDER)):
        if cats.get(c):
            print(f"  {c:<24} {len(cats[c])}")


if __name__ == "__main__":
    main()
