<!-- From lixiangwuxian's pull request #35 (0.10.1). -->
# Criminal Profile / Temperament research (2026-12-09, game 1.0.2.1)

Goal: View, modify, and lock Jason's and Lucia's Criminal Profile stage (Professional, Hardened, Violent, Psycho, Irredeemable; issue #18).

## How the game stores it
- Internal name: `Temperament` (`joaat("temperament") = 0xB3D8D3F0`, persistent script thread `ptTemperament`, UI sprites `blip_emoji_temperament_*`).
- Managed by a C++ singleton (`*(base + 0x0A94B7A8)` on build `0x6AF783D4` / `1794606036`), NOT in `CStatsDataMgr` and NOT in `CPedAttribute`.
- Per-protagonist entries live in a Swiss-table (`mgr + 0x148` group count, `mgr + 0x150` groups, stride `0x170` per slot) keyed by:
  - Jason: `joaat("jason") = 0x257E5BAC` (`charHash = joaat("player_jason") = 0x072B3FF4`)
  - Lucia: `joaat("lucia") = 0x2FE5AF54` (`charHash = joaat("player_lucia") = 0xD058819F`)
- Key fields on each `CTemperament` object (slot + `0x08`):
  - `+0x144` (`float`): current score, clamped to `[-100.0, +10.0]` (`cfg + 0x20`, `cfg + 0x24`).
  - `+0x148` (`int32`): lock/state flag; `3` = permanently locked Irredeemable (`0` = normal).
- `ScoreToTier` (RVA `0x051CCC70`) maps the float score to tier indices using `cfg + 0x28/+0x30`:
  - `score > -11.0f` (`-10.9` .. `+10.0`): tier `7` (Professional)
  - `-41.0f < score <= -11.0f`: tier `5` (Hardened)
  - `-71.0f < score <= -41.0f`: tier `4` (Violent)
  - `score <= -71.0f` (`-100.0` .. `-71.0`): tier `2` (Psycho)
  - `state == 3`: Irredeemable (overrides normal tier progression until cleared)

## Script natives (all present in `sdk/vicehook/inc/natives.h` under `PLAYER`)
Because the game exposes direct script natives for every getter and setter, Kerosene does not need hardcoded memory offsets or direct writes:

| Hash | Impl RVA (1.0.2.1) | Signature | Behavior |
|---|---|---|---|
| `0xDBC5FD94E329B1B7` | `0x04516290` | `float (int charKey)` | Reads `*(float*)(obj + 0x144)` |
| `0x4FA3A918D3A62600` | `0x0450FB70` | `void (Hash charKey, float value)` | Writes `*(float*)(obj + 0x144)` |
| `0x6FD083FFCF8D1155` | `0x045162C0` | `int (Hash charKey)` | Calls `ScoreToTier(*(float*)(obj + 0x144))` |
| `0x8E7E5529D775CC9F` | `0x045162F0` | `int (int charKey)` | Reads `*(int32_t*)(obj + 0x148)` |
| `0xB99BA0E3611EFFBB` | `0x0450FBE0` | `void (int charKey, int state)` | Writes `*(int32_t*)(obj + 0x148)` |

## In-game verification (2026-12-09, larp, build 1794606036)
- Initial reads matched the in-game pause menu:
  - Jason (`0x257E5BAC`): `0xDBC5FD94E329B1B7 -> 0xC2C80000 (-100.0f)`, `0x6FD083FFCF8D1155 -> 2 (Psycho)`, `0x8E7E5529D775CC9F -> 0`.
  - Lucia (`0x2FE5AF54`): `0xDBC5FD94E329B1B7 -> 0xC1C80000 (-25.0f)`, `0x6FD083FFCF8D1155 -> 5 (Hardened)`, `0x8E7E5529D775CC9F -> 0`.
- Calling `0x4FA3A918D3A62600(0x257E5BAC, +10.0f)`:
  - Immediately returned `0x41200000 (+10.0f)` and tier `7 (Professional)`, remained stable across subsequent ticks, and updated the pause menu Criminal Profile display to Professional immediately.
