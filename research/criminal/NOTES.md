<!-- From Gamen0ut's pull request #55 (0.10.1). -->
# Criminal profile research (2026-12-09, larp, game 1.0.2.1)

Goal: read and change Jason's / Lucia's criminal profile, including coming back from Irredeemable.

## Source: oakboat/gta6master (MIT), src/player_progress.cpp `set_criminal_record`
Characters are joaat("jason") 0x257E5BAC / joaat("lucia") 0x2FE5AF54 (plain ints, not entities).
- level  `0x6FD083FFCF8D1155(character) -> int`: the game's values **2 / 4 / 5 / 7** = oakboat's levels 0 / 1 / 2 / 3.
- state  `0x8E7E5529D775CC9F(character) -> int`; when it's 3, oakboat first calls reset `0xB99BA0E3611EFFBB(character, 0)`.
- transition `0x708516B9C4A33070(character, action, 16-byte zero vector)`, one step every 1.5 s, at most 6 steps, 20 s timeout:
  up (current below the target): action 0xA03E7082; down: 0x6D9937B9 when the current value is 4, else 0x5BF31C91.
- fallback after 6 steps: score `0x4FA3A918D3A62600(character, float)`, scores -85 / -56 / -26 / 0 for levels 0..3.
oakboat says the transitions follow "the same incremental event path as PS5"; its level names are its own.

## Read (00:59, ViceConsole `call`, read only)
Jason: level 2, state 0. Lucia: level 5, state 0.

## The game's names (2026-12-09, in-game check-in screen + wiki)
Jason showed **Psycho**, Lucia **Hardened**. With oakboat's scores (lower = more violent):
| value | score | profile |
|---|---|---|
| 2 | -85 | Psycho |
| 4 | -56 | Violent |
| 5 | -26 | Hardened |
| 7 | 0 | Professional |
| ? | | Irredeemable (wiki: "permanently", "no way back"; not in oakboat's map; maybe the state native's 3) |
So oakboat's "up" action 0xA03E7082 moves toward **Professional**; its "down" actions move toward Psycho.

## Step 1 (01:02): Jason one step toward Professional
`call 0x708516B9C4A33070 0x257E5BAC 0xA03E7082 0 0` (the vector as two zero cells): level 2 -> **4** three seconds later, state 0.
In game the check-in icon showed **Violent** after step 1.
## Steps 2-4 (01:02): chaining and the other direction (Jason)
- 0xA03E7082: 4 -> **5** (Hardened).
- 0x5BF31C91 (toward Psycho, oakboat's choice when the value isn't 4): 5 -> **4** (Violent).
- 0xA03E7082: 4 -> **5** (Hardened) again. State stayed 0 throughout. Each step lands within 3 s.
Not tried: 0x6D9937B9 (oakboat's toward-Psycho action from 4), Professional (7), Irredeemable (value unknown; the wiki says
permanent: only on a throwaway save), the score fallback 0x4FA3A918D3A62600.

## In the menu (src/criminal.cpp, Player > Criminal Profile), 2026-12-09 01:15-01:22
Jason's list (Professional .. Psycho, no wrap, applied with Enter) and its steps checked in game. **Lock** checked in game: during a
rampage the game moved Jason Professional -> Hardened 6 times (01:19-01:22); each time Kerosene stepped him back within ~1.5 s
("moved to Hardened while locked: back to Professional", then "is Professional after 1 step(s)").
Lucia: read only so far (not playable yet in this save), her changes are untested.

## Irredeemable try (2026-12-09 04:41-04:45, throwaway save slot, lock off)
Jason 7 -> 5 -> 4 (0x5BF31C91 twice) -> 2 (0x6D9937B9). From Psycho (2), one more 0x5BF31C91 and one more 0x6D9937B9:
level stays **2**, state native stays **0**. The step actions bottom out at Psycho: Irredeemable isn't one more step.
It's probably set by the game's own scripts (a story or crime event), maybe through the state native or the score
fallback 0x4FA3A918D3A62600 (not tried). Still N/A in the menu.

## Kill-event spam (2026-12-09 05:01-05:08, throwaway slot)
The game reports crimes through the step native with its own action hashes and the victim entity (trace from 04:47,
ViceTrace.log): 1211995997 (0x483D975D, most frequent, probably a kill), -978583652, -1277608113, -302307120, -878863110,
-956391111. Sent 0x483D975D 120 times for Jason with no victim (vector 0, 0): level stayed **2**, state **0**, nothing
in game. Irredeemable isn't reached that way: either it needs the victim entity, or it's another trigger altogether.
Next: name the action hashes, try one with a real victim entity, look for what sets the state native.

## Irredeemable found (2026-12-10, larp, throwaway slot)
Lead from PR #34 (ACDevkit/Kerosene, worldsmith by worldsmithh, GPL-3.0, core/src/character.rs): the profile has a
**value** (float, read 0xDBC5FD94E329B1B7, set 0x4FA3A918D3A62600) whose band gives the level (0x6FD083FFCF8D1155:
2/4/5/7), and a separate **condition** (read 0x8E7E5529D775CC9F, set 0xB99BA0E3611EFFBB (character, cond)):
0 normal, 1-2 "Psycho (cracked)", **3 Irredeemable**, which overrides the level shown.
- Before: Jason level 7, cond 0, value 0.0; Lucia level 5, cond 0, value -25.0.
- `call 0xB99BA0E3611EFFBB 0x257E5BAC 3` -> cond reads 3, level still 7; **the check-in icon showed Irredeemable**.
- `call 0xB99BA0E3611EFFBB 0x257E5BAC 0` -> cond 0, level 7; **icon back to Professional**. Both ways work at once.
- So steps and kill-event spam could never reach it: it isn't a step, it's the condition. Our code's "state 3 reset" was
  clearing Irredeemable all along.
- Save / reload after the round trip: Jason still Professional. Not tested yet: what cond 1 / 2 look like; Lucia.
