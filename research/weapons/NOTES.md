# Weapons: Give All, the carry limits and Loadouts (2026-12-05, game 1.0.2.1)

Problem: Give All Weapons (0.8.x) kept equipping melee weapons and throwing the old ones out, one after another, and
took a long time to finish. This is why, from the game's code (offline disassembly of game_scarlett_master.exe, PE timestamp
1794606036), and what 0.9.0 does about it.

## The carry limits
A character's weapon inventory (CInventory + 0x190) holds three carry limits, filled from a constant table at
RVA 0x0616ED20 = (0, 2, 2, 2, 2, 1, 1, 50) plus a 50 written by RVA 0x0CDFDB0:

| offset | what | default | most |
| --- | --- | --- | --- |
| +0x234 | long guns (carry class 3) | 2 (+0x23C) | 50 (+0x24C) |
| +0x238 | handguns (carry class 2) | 2 (+0x240) | 50 (+0x250) |
| +0x244 | the third kind (carry class 1) | 1 (+0x248) | none |

- Room check, RVA 0x1614B50: reads the weapon's carry class (`[[item+0x28]+0x10]+0x30`), counts what is carried of
  that class (RVA 0x0D52A40) and compares with the limit above (`sub edi,[rsi+0x234 / 0x238 / 0x244]`). Class 1 is
  only counted for items the check at RVA 0x1138050 accepts. Only protagonist / mission inventories are limited
  (RVA 0x4FD5EE0).
- Long-gun setter RVA 0x1AAC8D0 (native INVENTORY::_SET_LONGARM_CARRY_LIMIT 0x8534B36C6846E0EF, body RVA 0x4AA1460:
  inventory lookup RVA 0x0B44D50 on the manager at RVA 0x0A922BD8, then the setter on +0x190). Handgun setter RVA
  0x1AACA00 (no native). Both clamp to the "most" field and, when the new limit is lower than what is carried,
  remove the extra weapons (RVA 0x2EC0D10, reason 0x8F86DE4F). No setter exists for the third kind.
- The game's community docs describe the same: 2 handguns, 2 long guns, 1 melee.

## The give
VI_GIVE_ITEM_TO_PED_ASYNC (0xF6B90B9A3B4F8493, body RVA 0x192CE10, request built at RVA 0x192DA80):
the native's 48-byte block after the ped is {guid 16 bytes, item, count mode / count, reason, landing}.
- landing low half (RVA 0x192DE36): 0 -> request +0x28 = {equip 1, selector 1}; 1 -> {1, 2}; 2 -> request +0x81 = 1
  (skip the room check) with no selector (the submit RVA 0x2EE4C60 then uses 2 * !skip = 0).
  The game's own default selector, when none is given, is 2: the pickup behaviour.
- landing high half -> request +0x7C, what to do when the room check fails (RVA 0x2EE4C2C -> 0x5D192E0):
  0 refuse, 1 drop the weapon in that place as a world pickup (RVA 0x5BB2730), 2 remove it (RVA 0x2EC0C50).
- Kerosene 0.8.x gave with landing 1 (selector 2, the pickup behaviour). letilav0/VISE submits the same request
  with selector 1 and reports no drops ("slots full?" at worst); KillianG/gta6-cheat-menu (loadout path) reports a
  weapon past the limit "goes to your inventory without being equipped".
- So the melee trail: each new melee took the one place melee has, and the game dropped the old one, like picking
  one up in the world. With ~30 melee weapons that is ~30 drops. Each give also waited up to a second after the
  game had already answered, so the list took minutes.

## First try (0.9.0 test build 1, tested in game 2026-12-05): did NOT work
- Raised the three limits to 50 and gave every weapon with landing 0. Result: still exactly 2 assault rifles and
  2 pistols carried, and the melee loop got no better ("equipping and throwing them all out on loops").
- So the numbers are not what decides what you carry: the weapons sit on fixed places on the body (the ped weapon
  component's 18-entry attach map at +0x1410 +0x88; VISE lists 18 attach points, waistband = 13), 2 + 2 + 1.
- The melee loop is the equip animation ("take the new one, throw the old one") queued once per give: gives come
  every few frames, the animation takes about a second, and the old weapon still counts as owned until it plays,
  so a check right after the give never sees it go.

## Second try (test build 2, tested in game 2026-12-05): Give All with landing 2 (store)
- The melee loop stopped (nothing equipped, nothing thrown). But the wheel still showed 2 rifles and 2 pistols and
  couldn't scroll: the wheel is the body's 2 + 2 + 1 places, nothing else. "Give all" can't fit, so it was dropped.

## What 0.9.0 ships: Loadouts (src/weapons.cpp), tested in game 2026-12-06: works
- Removal: WEAPON::_REMOVE_PED_WEAPONS_OF_TYPE (0xEA2BB98924C11E6C, body RVA 0x4AA5F00 -> 0x2EE6AD0) walks the ped's
  weapon items and, for the FIRST one whose carry class matches and that has a body object (item +0x38, so only
  weapons on the body), calls RVA 0x2EC0D10 with reason 0x8F86DE4F -> 0x1794D60 -> the remove transaction
  (0x114A4C0, the same one _REMOVE_WEAPON_FROM_PED_BY_GUID submits). Removed, not dropped, not stored.
  _REMOVE_ALL_PED_WEAPONS_OF_CATEGORY (0xB6BD7F776A5B4AEC -> 0x2EE6D30) does the same for every item of the class,
  stored ones too, so it isn't used.
- Carry class per weapon: the lookup at RVA 0x0081790 (item definition by hash, a read-only table search) and
  [[def + 0x28] + 0x10] + 0x30, exactly what the room check reads (carry.cpp weaponClass, sig-checked, SEH).
- Kinds: group Melee -> melee, Throwables -> throwable, else class 3 long gun, 2 handgun, 1 melee place; unknown
  class falls back on the group (Pistols / Revolvers handgun, Tools & Other not placed, the rest long gun).
- Carried = WEAPON::IS_PED_CARRYING_WEAPON (body RVA 0x4AA7F90 -> carried-set lookup 0x1AEEA60).
- Equip a loadout, per kind it names (long guns, handguns, melee): if anything you carry of that kind isn't in it,
  remove by class until none is left (each removal waits up to 45 frames for something to go; a removal that takes
  another kind gives it straight back and stops); then give each weapon with landing 0 (equip where there's room);
  if it still isn't carried after 30 frames, landing 1 with no-room mode 2 (Fit::SwapRemove: the game replaces one
  and removes it, RVA 0x5D193E1 -> 0x2EC0C50). Throwables: given with landing 0 (no removal). Full ammo; first long
  gun (else handgun) in hand.
- Single weapon from Give Weapons: landing 0, then SwapRemove. Never the drop.
- carry.cpp raise / restore stay for the lab only.

## Checked in game (2026-12-06)
- Presets, saved loadouts and the builder equip as listed; nothing lands on the ground, no throw animations; the
  wheel shows the loadout.

## Still open (research)
- `loadout` (lab): each carried weapon's kind and carry class, e.g. which class melee weapons have (1 expected).
- `carry` (lab): the three limits. `carry on|off`.
- `wfit HASH 0|1|2|3`: one give with each landing (1 = the pickup swap, dropping when full; 3 = swap removing).

Credit: letilav0/VISE (MIT) docs/re-deep/inventory-weapons-combat-1.0.2.1 for the limit fields and the request
layout; KillianG/gta6-cheat-menu (MIT) for the in-game behaviour past the limit. Rechecked here against the binary.
