<!-- From Gamen0ut's pull request #58 (0.10.1). -->
# Six stars (feature/locks, idea 18) - research

## 2026-12-10, larp 1.0.2.1
- The "6 Stars" switch (cap to 6 + VI_RAISE_PLAYER_WANTED_LEVEL(me, 6), retried every second) left the player at 5
  stars, logging "wanted level 5 (cap 5)" every second; each retry clears and raises again = "Crime reported" spam.
- SET_MAX_WANTED_LEVEL(6) does set the cap (GET_MAX_WANTED_LEVEL reads 6) when the player isn't wanted; during the
  switch's retries it read 5 (the game puts it back while wanted?).
- _SET_MAX_WANTED_LEVEL_2 (0xEA51341D15921F32): _2(6) -> GET_MAX reads 1; _2(1) -> 1; _2(0) -> 0. Not a 6-star cap
  (bool-like or clamped?). Restored with SET_MAX_WANTED_LEVEL(5).
- Thresholds GET_WANTED_LEVEL_THRESHOLD(1..6) = 1, 400, 1000, 5000, 9500, **17011**. After VI_RAISE(me, 6) with the cap at 6:
  GET_WANTED_SCORE = **17010**, level 5: the raise stops exactly 1 point under the 6-star threshold. A cop kill didn't
  move the score (still 17010) and no REPORT_CRIME / VI_RAISE / SET_MAX call was traced from the scripts; a second
  raise with the cap already at 6: still 17010 / 5. Something clamps the score under the 6th threshold.
- The user got a real 6th star by playing on 2026-12-09 (throwaway slot): the game can get there; how is unknown.
- Natives that may matter: REPORT_CRIME(int) 0xF787567009FC7988 (GTA V: player, crime, threshold), SET_WANTED_LEVEL_DIFFICULTY,
  REPORT_POLICE_SPOTTED_PLAYER.

## Next
- Find the score in memory (lab memfind 17010 with the level 5 nearby) and see whether it can be written past 17011.
- Trace REPORT_CRIME / everything wanted-related while the player earns a real 6th star.

## Solved (2026-12-10, larp): the score cap
- A natural run (crimes from 0, then cops) with SET_MAX_WANTED_LEVEL / _SET_MAX_WANTED_LEVEL_2 / VI_RAISE / REPORT_CRIME /
  0xBB220F6518A9D70E traced: at the 6th star a game script (thread 57) called **SET_MAX_WANTED_LEVEL(6)** and
  **_SET_MAX_WANTED_LEVEL_2(20000)**, nothing else of the traced set. GET_MAX_WANTED_LEVEL 5 -> 6, score 17111, level 6.
- **_SET_MAX_WANTED_LEVEL_2 is the wanted score cap** (that's why 6 gave 1 star earlier: a cap of 6 points). With the
  default cap the score stops at 17010, one under the 6-star threshold 17011: hence every raise / write stopping at 5.
- Crime state (KillianG's lookup): score +0x5F28, level +0x5F2C; writes past 17010 were clamped back at once (cap), and
  +0x5F30 / the crime event records (+0x18B8 / +0x6118: score, then 0x00FF00<level>) didn't lift it.
- Criminal status tier (PR #34's 0xBB220F6518A9D70E with 0x9326A70C) read 0 before and after, wanted or not: no effect.
- **Clean test:** from 0 stars / score 0: SET_MAX_WANTED_LEVEL 6, _SET_MAX_WANTED_LEVEL_2 20000, VI_RAISE_PLAYER_WANTED_LEVEL
  me 6 -> level 6, score 17011, **6 stars on the HUD**.
- CLEAR_PLAYER_WANTED_LEVEL during an active chase only dropped to 5 (the police still had the crime); Never Wanted on/off
  got to 0.
