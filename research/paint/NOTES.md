# Vehicle paint & mods research (started 2026-12-04, game 1.0.2.1)

## What's known before the in-game trace
- No GTA V-style colour setter exists: the game's native handlers are laid out in name order, and nothing with
  (vehicle, int, int) sits where SET_VEHICLE_COLOURS / SET_VEHICLE_CUSTOM_*_COLOUR would sort. The unnamed
  natives in that gap all take (vehicle, bool) (disassembly shows `!= 0`), so they're switches, not colours.
- 6,829 natives, ~4,700 unnamed (ScriptHook VI NativeDB). "No native" means "not named yet".
- Getters that do exist: GET_VEHICLE_COLOURS 0x9CD285459F2C40F9 (vehicle, int*, int*),
  GET_NUMBER_OF_VEHICLE_COLOURS 0xED2A9000E44053EB.
- Vehicles have a named-component system. The game scripts pass these name hashes (joaat) into:
  - 0x5F92584040AFFA8B (vehicle, name) -> int, 176 call sites in 51 programs: alarm, dirt, truckbed,
    propset_exterior, bonnet, wear, livery, tracker, boost, suspension, cargo
  - 0xBAF45734DD937C4E (vehicle, name), 110 sites / 49 programs, sorts just before REMOVE_VEHICLE_ASSET
    (so probably REMOVE_VEHICLE_<something>): dirt, livery, tracker, integrated_tracker, advanced_tracker, cargo
  - 0x84DF289BC5755C43 (int) -> int: exhaust, livery, spoiler
  - "wraps" goes to 0x015459341C6A1F83 (int, int) -> bool with player_story000_00 (an ownership/unlock check?)
- 0xAD1695F626AD9EE8 (vehicle, int, int), 1 call site, sorts just before SET_VEHICLE_MOD_KIT:
  ScriptHook VI's best guess is SET_VEHICLE_MOD_COLOR_2 (perfect signature match).
- Story mode has 14 mod shops (Cosmetics: respray with paint types, customizable + curated liveries, plates;
  Bodywork, Wheels, Interior, Performance, Pro Builds). The shop previews every option on the car as you scroll,
  so its script calls the setters: that's what the trace catches.

## In-game session 1: trace the mod shop
First try (990 `trace 0xID` lines) froze the game: one MinHook apply per line (all threads suspended each
time), then per-call argument logging on every vehicle native, traffic included. Don't trace hundreds of
natives with arguments.
Now: ViceHook's count mode (one hook pass, counters only) in four timed phases (idle, respray, liveries +
plates, wheels + bodywork + interior). Natives counted in a phase but not at idle are the candidates; step 2
traces only those few with arguments.

## Session 1 result (18:00, Coastal Auto Care, Jason's car)
Customization runs through the item database / inventory (ITEMDATABASE_* prices, slots, fill-outs;
INVENTORY_GET_INVENTORY_ITEM / _CHILD / GET_CHILDREN_IN_SLOT_COUNT) plus the component getter 0x5F92 (36k calls
in the livery phase). The preview never calls _INVENTORY_EQUIP_ITEM_WITH_GUID or INVENTORY_GET_GUID_FROM_ITEMID.
Vehicle-taking writers that appear only in the shop: 0x0E0FD900737C79F8 (veh, int, any, any*) [0,2,226,62],
0xA94B764BC661FD57 (veh, any*) [0,25,84,43], 0xD4FDD90280068F62 (veh, int, bool, bool, any, int) [0,0,0,28];
[idle, respray, liveries, wheels+bodywork] calls. Step 2 traces ~40 candidates with arguments.

## Session 2 result (18:07, step 2 trace with arguments)
Parts / liveries (plain hashes, callable):
- 0x5F92584040AFFA8B(vehicle, slotHash) -> itemHash fitted in that slot (0 = empty)
- 0xF8D9720AB9633C40(vehicle, itemHash): fit an item
- 0xBAF45734DD937C4E(vehicle, itemHash): remove an item
Each preview step: remove the 6 previous items, fit 6 new ones. Jason's car slots -38467381, -1394179322,
-1769654767, 2136082792, 1513980709, 86449193 held -1938343803, 882818528, -23462944, 209263163, 2106421356,
-1377654745 (the first set the shop removed).
Respray: 0xA94B764BC661FD57(vehicle, ptr) and 0x0E0FD900737C79F8(vehicle, hash, ptr, ptr): data blocks, contents
not in the trace. Paint needs a look at those blocks.
Test: test_apply.cmd / test_revert.cmd (ViceConsole.run) fit one preview set, then put the originals back.

## Session 3 result (18:14): parked
From a plugin (Kerosene lab, outside the shop, Jason's car, the same entity reference the shop used), 0x5F92 /
0xBAF4 / 0xF8D9 ran without a fault but did nothing: the reads returned no value (the result cell kept the
argument) and the car didn't change. They likely only work while the shop script has the car in its
customization state. Paint (0xA94B, data block) was never callable. Parked as N/A, 2026-12-04.
Next idea if this is picked up again: trace what the shop calls when it opens (puts the car into that state),
or look at the 0xA94B data block with ViceHook's peek during a respray.
The lab `shot` command froze the game under darner: don't use it there.

## Session 4 result (18:45): shop-open trace, no switch found
Four counts (outside idle, enter, shop menu idle, exit). Nothing vehicle-taking appears only on shop entry/exit.
In the shop menu phase: START_NEW_SCRIPT_WITH_NAME_HASH (1 call), _INVENTORY_GET_FULL_INVENTORY_ITEM_DATA,
FREEZE_ENTITY_POSITION, SET_ENTITY_VISIBLE, GET_PLAYERS_LAST_VEHICLE, _IS_TRACKED_ENTITY_VISIBLE.
Conclusion: the shop starts its own script, which owns the customization state. Next step if resumed: trace
START_NEW_SCRIPT_WITH_NAME_HASH with arguments (script name hash), then try launching that script. Stopped 2026-12-04.
Scripts and logs removed; changelog/README/menu text updated to say why paint/parts/wardrobe are N/A.

## What VISE and others found (2026-12-05) and the `vmod` probe
Sources: letilav0/VISE `docs/re-deep/vehicle-paints-cosmetics-1.0.2.1.md`, `docs/re-shards/vehicles-customization-1.0.2.1.md`,
`plugins/vise-menu/src/scarlett_runtime.cpp` and `trainer.cpp`.
- Agrees with our notes: the GTA V colour / mod setters are gone (58 confirmed absent); paint, liveries, tints, wheels,
  plates and parts are mod items from the item database, fitted with 0xF8D9720AB9633C40 and removed with
  0xBAF45734DD937C4E; 0x5F92584040AFFA8B reads the item in a slot.
- New: the argument layout is Vehicle (two cells), u32 item hash, and for the fit a BOOL (false): four cells. The shop's trace
  shows (vehicle, item), and our session-3 plugin test most likely sent three cells for the fit (not recorded). The slot hashes: PAINT1_COLOUR 0xFDB508CB, PAINT2_COLOUR 0x96853611,
  PAINT3_COLOUR 0x5A3D8325, 0x32A87BF6 (secondary), BOOST 0xCF237743, TRACKER 0x8C570222. Paint items carry component
  trait 0x03 (type 0xC679DB7E) pointing at a paint hash in the paint catalog (0x0A922F70); 0xCC9674C536710C5C
  (_GET_PURCHASABLE_PAINT_RGB, item hash, r*, g*, b*) turns a paint item into its colour. 0x6641A3E95C5A9BCF applies a
  whole preset. Item hashes known to work as mod items: NITROUS_BOOST_BASIC 0x587B20F4, trackers 0x8BC8BE8D, 0x3A402C7E,
  0xBCD8A25F, 0x2147F71C, 0x6CFDDD3E. No paint item hash has been published.
- Caution: VISE's trainer only implements nitrous and trackers (its README says "paints" but no paint code exists) and
  gives no in-game proof that the fit works from a plugin. Our session 3 saw the natives do nothing outside the shop.
- Their reader of the slot is not the native: the game's own functions 0x007BA630 (entity from guid) / 0x00D35050 (vehicle
  from guid), +0x9C = ecs handle, 0x04E681D0 (mod component from ecs handle) and 0x01244DC0 (out*, ecs handle, slot hash).
  If the component is missing the natives silently do nothing, which is what we saw.
Probe, `src/vehmods.cpp` + lab `vmod` (read only unless you pass add / remove): logs whether the car has a mod component
and each slot read through the game's function and through the native. Run it sitting in (1) Jason's own car and (2) a
car spawned from Kerosene. If the component pointer is 0 for a car, the natives can't work on that car (then the fix is
getting the game to create the component, e.g. `SET_VEHICLE_MOD_KIT`, 0x3A33F4F946FA55EE, vehicle, kit id). If it exists,
`vmod add 0x587B20F4` (nitrous) is the first fit to try; the log shows the slot before and after.
Parts and paint stay N/A in the menu until that probe passes.

## 0.10.2: Vehicle Mods (PR #23 by Marek-Codex)
- Paint: `vmods::paints()` walks the mod-item catalog once (g_ModItemCatalog RVA 0x0AB83EB8: +0x14 count, +0x18
  offsets into g_ItemDatabaseBase 0x0AB83EC0; an entry is a mod item when +0x19 == 1, +0x20 is its hash, +0x10 its
  meta with the slot at +0x0C), keeps the items in PAINT1/2/3 or 0x32A87BF6 whose 0xAC7E989CA0303B7A slot agrees and
  whose 0xCC9674C536710C5C returns an RGB. Inside SEH, at most 3 tries, guarded by the 1.0.2.1 build check. About 4,000
  paints in 1.0.2.1 (the log gives the count per slot).
- `vmods::nearestPaint(slot, r, g, b)`: squared RGB distance. The secondary uses 0x96853611 and falls back to
  0x32A87BF6.
- Fit: read the current item, remove it (0xBAF45734DD937C4E), fit (0xF8D9720AB9633C40, vehicle, item, false), check
  0.4 s later; a slot read that returns the slot hash itself means unknown. Original items of the four paint slots are
  kept for Restore Original Paint (last car painted only).
- Nitrous (VISE, static research): _HAS_NITROUS 0xCAC43A3DF62352DD, IS_NITROUS_ACTIVE 0x6A3A984C13B3B0E7,
  _SET_NITROUS_LEVEL 0xF8608BD96BB7A1E7 (vehicle, 0..1; our NativeDB names this hash TASK::SET_NEXT_DESIRED_MOVE_STATE,
  same RVA 0x4A907B0; VISE's disassembly says nitrous), _OVERRIDE_NITROUS_CAPACITY 0x20040CD6E8318D64. Unlimited
  Nitrous fits NITROUS_BOOST_BASIC 0x587B20F4 in BOOST 0xCF237743 when missing, overrides the capacity to 100 if the
  part doesn't take within 1 s, and sets the level to 1.0 every 0.25 s. Marked EXP until tested in game.
- Still N/A: liveries and performance parts (each model's kit items, not mapped).
