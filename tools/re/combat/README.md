# Combat enums of game build 1794606036 (Xbox Series 1.0.2.1)

`behaviour_flags_1794606036.txt` is the game's own `BehaviourFlags` enum (the ids SET_PED_COMBAT_ATTRIBUTES takes),
read from `game_scarlett_master.exe` at 0x62E6B10: entries of { u32 joaat(name, case kept), s32 value, u32 pad },
ended by { 0, -1 }. Names come from `common.rpf/data/ai/combatbehaviour.meta` (every flag the game's combat
profiles use) and GTA V's flag names (`cands.txt`); `?` is a value whose name isn't known. 

`combat_flags.py` rebuilds the list (needs the game's `combatbehaviour.meta` and the exe; paths at the top).

Other enums found the same way (joaat of the name, value right after it):
- CombatMovement: 0 CM_Stationary, 1 CM_Defensive, 2 CM_WillAdvance, 3 CM_WillRetreat
- CombatAbility: 0 Poor, 1 Average, 2 Professional
- AttackRanges: 0 Near, 1 Medium, 2 Far, 3 VeryFar
- TargetLossResponse: 0 ExitTask, 1 NeverLoseTarget, 2 SearchForTarget
- CombatFloats (SET_COMBAT_FLOAT): 7 BulletReactionChance, 8 ChanceOfLastManFleeFromCombat, 12 DisarmWhenShotChance,
  30 MaxShootingDistance, 35 MinDistanceFromTargetForLastManFlee, 44 MinimumDistanceToTarget,
  48 PinnedDownHeavilySuppressedAmount, 50 PinnedDownModeratelySuppressedAmount, 55 StartStandAndFireDistance,
  61 TriggerChargeTime_Far, 62 TriggerChargeTime_Near, 69 StumbleOnShotAtChance, 81 BlindFireChance

Why guards ran: the GUARD / GUARD_PRO / GUARD_AMATEUR / Police profiles in combatbehaviour.meta have
CanBeOverwhelmed (15) and a ChanceOfLastManFleeFromCombat of 0.1-0.3, and nothing set DisableFleeFromCombat (43).
The GTA V ids Kerosene used before 0.6.6 point at unrelated flags in this build (46 is not AlwaysFight; that is 7).
