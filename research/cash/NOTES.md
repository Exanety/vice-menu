# Cash research (2026-12-05, game 1.0.2.1)

Goal: Unlimited / set cash. 2026-12-05: the balance can be read, and (see "Writing it" at the end) it can be set by
calling the game's own inventory functions, found by two other projects the same evening. The read ships as
Player > Cash (EXP, `player::walletRecord`); Add Cash / Set Cash (EXP, `src/wallet.cpp`) shipped in 0.9.0 and were tested in game (larp, GIMZZY).
The sections below this line are the earlier attempts, kept as they were.

## What works
- The story wallet is inventory item 0x7C407083, slot 0xF8248DC6, under the active character's tree
  (7B78A969 > ED7F9A66 > wallet; character slot D07C7F8D). Record +0x30 = quantity = the cash on screen.
- Read: _INVENTORY_GET_INVENTORY_ID_FROM_PED -> INVENTORY_GET_GUID_FROM_ITEMID(inv, zero, item, slot, out) ->
  INVENTORY_GET_INVENTORY_ITEM(inv, guid, out, FALSE) (returns a copy). Lab: `wallet`. Menu: Player > Cash.
- Snapshot diff (lab `tree`, tools\re\invdiff.py): spending 33 changed 7C407083@F8248DC6 q 2480 -> 2447.

## What doesn't
- SET_PED_MONEY / GET_PED_MONEY: a separate 16-bit carried-cash field (999999 -> 16959), never touches the wallet.
- STAT_ID_*: not keyed by joaat of the name. STAT_ID_IS_VALID faulted (0xC0000005) and froze the game. `statscan`
  was removed from the lab for 0.8.0 (code archived, see below).
- A shop purchase (clean trace, 2962 -> 2959) adds a worn wardrobe item and debits the wallet through the
  transaction natives 0x6798EC4CB000A1CB, 0xEA985A67AAF84F7A, 0x61AFCD525911DC6C, 0xDB7F6CAE1493F80E,
  0xC18C6FA3D796192A, 0xCF585BE8C3E5AD49, 0x7DD4B79896E5E480 (opaque 64-bit handles and data blocks). No named
  inventory write native is called, so there is nothing to replay.
- Memory poke: `walletfind` (private RW memory, 11.7 GB in ~8 s) found only the probe's own stack copy of the GUID
  (two hits at 0x4853BFxxxx, no item/quantity fields after it). The game doesn't keep the GUID inline. `walletfind2`
  (item 7C407083 with the quantity 0x20 later, all memory types) froze the game; a private-only retry crashed it.
  Dropped: it's risky and a write wouldn't show whether the HUD or save accept it.

## If picked up again
Trace the transaction natives' data blocks during a purchase (peek the blocks) to see if a sale or reward can be
built, or wait for those natives to get names. Reading the balance for an on-screen display is safe.

## Register robbery trace (2026-12-05, 05:40-05:54)
Counts during a register robbery (3,363 -> 4,238, +875) showed the shop purchase natives 6798 / EA98 once each
(they also appear at idle, so they are generic), DB7F polled 12 times, and no 61AF / C18C / CF58 / 7DD4.
Traced with arguments: 0xEF0DACEE0FEC2E10(slot, 0x81DBF0B9, amount) was called with 450, 300, 300, 110, 15, 15;
450 + 300 + 110 + 15 = 875 = the payout. 0x06400395719392FD(slot) followed for slots 0..4 (collect).
Replayed from a plugin during the robbery (lab: native EF0D 0 0x81DBF0B9 5000, then native 0640 0), both ran with no
fault and the cash rose by only the normal 422 (4,238 -> 4,660): they do not credit the wallet outside the script.
A second trace of 15 rarely-called robbery natives (F797, 0307, 5259, 3BFB, 63DA, 3478, DBEA, 3F09, 0F6E, B6F2,
BA77 and others) showed only entity / item handle calls, none with the payout amount (4,660 -> 4,949, +289).
The payout credit was not found. Parked as N/A.

## Removed lab code (0.8.0 cleanup, 2026-12-05)
`walletfind`, `walletfind2`, `walletset`, `walletset2` and `statscan` froze or crashed the game and were removed from
`src/lab.cpp` before release. Their code (the scanChunk / findGuid / findItemQty scanners, peek32 / poke32 and the
command bodies) is kept, not built, in `lab_memscan_archive.cpp.txt` in this folder. Don't run them again.

## Writing it (2026-12-05, evening): the game's own inventory functions
Two MIT projects for this exact build (PE timestamp 0x6AF783D4 = 1794606036) reach the wallet without a native and
without scanning: KillianG/gta6-mod-sdk (`src/game/wallet.cpp`, `docs/build-6AF783D4.md`) and letilav0/VISE
(`plugins/vise-menu/src/scarlett_runtime.cpp`). Both say the same thing:
- The wallet is the inventory item with type 0x7C407083 ("currency_cash") in the cash currency bucket 0x96F2DE61
  (VISE also lists bank 0x545AA73A and stash 0xA1768710) on the local player's ped. In memory its quantity is an int64
  at item+0x18, and item+0x38 points to the item definition whose +8 is the type hash. (Our `INVENTORY_GET_INVENTORY_ITEM`
  record is a copy with a different layout, quantity at +0x30; that is what Player > Cash reads.)
- Finding the item without scanning: ped = entity_from_handle(*(player info + 0x9C)); check ped+0x0C / +0x10 with
  the game's "inventory ready" function, get the currency definition by hash, then walk the ped's inventory with the
  game's for-each, an in-place callback object that looks each element's item list up by type. No GUID or memory search.
- Functions (RVAs, this build only): player info 0x0AB56E38, entity_from_handle 0x050AB0D0, ready 0x00129270,
  currency definition 0x03338D40, for-each 0x02EB7360, item lookup 0x02EB6CA0, callback copy 0x008D04C0 / destroy
  0x00004380, balance getters bank 0x00B7C910 / stash 0x00B7C990 / cash 0x00B7C9E0 / total 0x00B7CA30, HUD "wallet
  updated" message 0x00B7CA60 (int64 total, cash, stash, bank). VISE uses 0x02EDE700 (local inventory) and 0x02EB7310
  (find first) for the same walk.
- KillianG's notes: after the write, re-read the four getters and post the HUD message (as the game's own wallet-changed
  handler 0x00B7C840 does); the HUD counter itself still only redraws on a real transaction. Amounts capped at 2e9.
  VISE caps at 999,999,999.
Why our earlier tries failed: we looked for the item in raw memory (froze the game) or through natives that only read.
What `src/wallet.cpp` does: the same walk, behind a build check and a 12-byte signature check of every function
(KillianG's bytes), every call under SEH, the item's type checked before the write, the write read back, the HUD
message posted; a fault turns it off for the session. Add changes the first cash stack by the difference between the
game's cash getter and the target, so Set also works if the cash is split over stacks.
To test (lab, in game, story mode): `wallet` (logs the inventory read and the game getter), `wallet add 1000`,
`wallet set 50000`; each logs before / after and re-reads through the natives. Spend something to see the HUD redraw.
Not done: bank and stash buckets (their hashes are VISE's, not tried), the HUD refresh without a purchase.

## In game, 2026-12-05 16:00-16:12 (larp)
- `wallet add N` and `wallet set N` work: the inventory natives, the game's cash getter and the Player > Cash row all follow
  (7,666 -> 8,666 -> ... -> 50,000 -> 500,000). Kerosene first allowed up to 2,000,000,000 (KillianG's cap); see the wallet limit below.
- The on-screen cash display shows the new amount after a shop or purchase. No refresh trigger is known: the HUD "wallet
  updated" message (0x00B7CA60) is posted and the counter still waits. `item 0x7C407083 100` (VI_GIVE_ITEM_TO_PED_ASYNC)
  reports ok but adds nothing (cash stayed 500,000), so cash isn't given that way.
- Not built: sending the player into a shop and back to refresh the display. It can't be proven safe from here (shop scripts,
  missions, wanted level, streaming) and it teleports the player; the cash is already correct, only the display lags.
- Next, if wanted: find the game's own cash-display request (the shop and the pause menu show cash) or the wallet-changed
  handler 0x00B7C840 (arguments unknown; needs disassembly), then call that after a change.
- Empty wallet (2026-12-05 16:30): at $0, `wallet add` and `wallet set` did nothing; with any money back in the wallet they worked
  again. The likely cause is that the game removes the cash item when it reaches 0, so there is nothing to change (the log's
  reason line was not captured). Kerosene now refuses to set below $1 and says "get some money any normal way first" when it
  finds no cash item. Purchases after an edit were reported as failing once during the session, after the pointless
  `item 0x7C407083 100` give; with money in the wallet again the user reported everything working. Not reproduced since.

## The wallet limit and BuckMe (2026-12-05 16:45)
- In game on larp: `wallet set 20000` and then buying cash-priced things works; `wallet set 100000` (and the earlier 500,000) makes
  purchases do nothing, and setting 20000 again fixes it. Cause: GTA VI caps pocket cash at $20,000 per character, so a larger
  wallet breaks the shop code. Public guides agree (allthings.how, PC Gamer, gamebrief.net, gfinity): cash buys up to about
  $1,000 in stores, anything bigger is charged to BuckMe (the bank account); a lost wallet is lost on Wasted / Busted; the
  BuckMe checking limit starts at $15,000 and rises by chapter ($100k, $500k, $2M).
- So Kerosene's wallet cap is 20,000 (`wallet::kWalletCap`); Add Cash cuts at it and says so. Earlier "purchases fail" reports at
  500,000 were this, not the `item` give.
- BuckMe is one of the other two buckets (VISE: Bank 0x545AA73A, Stash 0xA1768710; KillianG calls the 0x00B7C990 getter "what the HUD
  calls the bank"). `wallet bank add N` / `wallet stash add N` (lab) write item+0x18 of that bucket's cash item (the same walk,
  another currency definition) and log all four game balances, so one test shows which getter and which in-game number move.
  Not done: whether the game accepts a BuckMe above its current tier limit, and whether big purchases then clear.

## BuckMe (Bank bucket), tested 2026-12-05
- `wallet bank add 5000` in game: the bank getter (0x00B7C910) and the total (0x00B7CA30) rose by exactly 5,000; the cash getter
  didn't move. The Bank bucket holds **two stacks**: the first is BuckMe (big purchases drained it), the second (about 1.5 million
  in this save) looks like a savings account. The bank getter and the total include both.
- `wallet bank set N` changes only the first stack, so the game's bank total differs from N by whatever the second stack holds.
  That is expected, and why the Player > BuckMe row reads the first stack, not the getter.
- `wallet stash add 5000` did nothing: the Stash bucket has no cash item in this save ("no cash item"), so there is nothing to write.
- Kerosene (0.9.0): Player > BuckMe (info), BuckMe Amount, Add BuckMe, Set BuckMe, all EXP, same checks as cash, capped at 999,999,999
  (`wallet::kBuckMeCap`, VISE's figure). The lab log now lists every stack of the container: `wallet: bank add 5000: 2 item(s) [37315,1500000], ...`.
- Not tested: whether the game's bank screens, ATMs and shops accept a BuckMe above the account's tier limit; test with `wallet bank set 999999999`
  then a big purchase, then `wallet bank set 100000` if anything misbehaves.
- Result (2026-12-05 16:58, larp): `wallet bank set 100000` -> `set 999999999` -> `set 100000` all ok. Log: stacks [87315,1500000] -> [100000,1500000]
  -> [999999999,1500000] -> [100000,1500000]; the game's bank getter followed (1,601,900 -> 1,001,501,899 -> 1,601,900; it also counts
  1,900 that sit in neither stack) and the total with it. After the last step an expensive tattoo was bought fine. Not yet bought with the
  balance at 999,999,999, and the bank screens/ATM weren't checked.
- Menu test (17:01): Set BuckMe 999,999,999 and 100,000,000 set the first stack exactly (87,715 -> 999,999,999 -> 100,000,000), but the game's bank
  balance also counts the 1.5M second stack and 1,900 held in neither stack, so it read 101,501,900 and looked like an "add". Fixed the same day:
  for the bank, Add/Set now work on the game's own bank getter. Set changes the first stack by (amount - getter), and when the amount is lower than
  the other stacks hold it lowers them too (each keeps at least 1); the 1,900 outside the stacks can't be changed, so a set below about 1,900 +
  stacks is refused. The Player > BuckMe row now shows the getter (the same number as the game).
- 17:08: after Set BuckMe 999,999,999 the game's getters read bank 999,999,999 (stacks [999998098,1]) but the user saw about 1.9 billion on every
  screen (about double). Suspect: the HUD "wallet updated" message (0x00B7CA60) adds to the shown bank. It is no longer posted for bank
  changes (wallet still posts it). If the screens still double, the cause is elsewhere; compare Set BuckMe $100,000 (does it show 100,000 or 200,000?).
