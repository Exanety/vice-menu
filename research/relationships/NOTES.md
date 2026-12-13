# Ped relationships and wanted tuning (2026-12-05, game 1.0.2.1)

Goal (planned for 0.8.0, not built): a Relationships page (how civilians, police and gangs feel about you: Respect,
Like, Neutral, Dislike, Hate, Companion; Everyone Hates / Likes Me; nearest ped's group and attitude; a group
discovery log; Reset to the recorded originals) and Wanted Tuning rows (difficulty, max level). This is the ped AI
attitude system, not the Jason / Lucia relationship meter.

Status: nothing tested in game yet, nothing built. Dropped from 0.8.0 after Reveal Map and cash both turned out N/A:
test first, build only on a pass.

## The natives (NativeDB 1794606036; none verified in GTA VI)
| Native | Id | Cells | Confidence |
|---|---|---|---|
| SET_RELATIONSHIP_BETWEEN_GROUPS(int rel, Hash a, Hash b) | 0xC8A5C85240DA1476 | 3 | corroborated |
| GET_PED_RELATIONSHIP_GROUP_HASH(ped) | 0x9D26A0FB82422FB7 | 2 | corroborated |
| GET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH(ped) | 0xE84E1C71BD022F0F | 2 | corroborated |
| GET_RELATIONSHIP_BETWEEN_PEDS(a, b) | 0xF1508EDE145A52C5 | 4 | corroborated |
| SET_PED_RELATIONSHIP_GROUP_HASH(ped, hash) | 0x7D62226D37F58B53 | 3 | corroborated |
| SET_RELATIONSHIP_GROUP_AFFECTS_WANTED_LEVEL(hash, bool) | 0x72B764C3DFEE0542 | 2 | inferred-medium |
| ADD_RELATIONSHIP_GROUP / REMOVE_RELATIONSHIP_GROUP | 0xD6A6DBC9C781CF9A / 0x54C6C25D4945DBBB | | inferred / corroborated |
| SET_WANTED_LEVEL_DIFFICULTY(player, float) | 0x6A7ECA88BD1256CE | 3 | inferred-medium |
| RESET_WANTED_LEVEL_DIFFICULTY(player) | 0x7174F351F9D2EB0E | 2 | corroborated |
| SET_MAX_WANTED_LEVEL(int) / GET_MAX_WANTED_LEVEL() | 0x11DC91E6D75B42D3 / 0x1D4867B52FB3052E | | verified-high / corroborated (Never Wanted uses them) |
| SUPPRESS_CRIME_THIS_FRAME(player, crime, int, int, int) | 0x2A828C7687AE881B | 6 | corroborated; crime ids unknown |

No GET_RELATIONSHIP_BETWEEN_GROUPS or CLEAR_RELATIONSHIP_BETWEEN_GROUPS in the table: originals can only be read per
ped (GET_RELATIONSHIP_BETWEEN_PEDS on a ped of that group), and a restore has to set a value back, not clear it.
GTA V values: 0 Companion, 1 Respect, 2 Like, 3 Neutral, 4 Dislike, 5 Hate, 255 none (unconfirmed for VI).

## Warning sign
`trace count 10` in free roam (same windows as research/map): the game's scripts never called any relationship or
wanted-difficulty native. They called IS_LAW_INCIDENT_ACTIVE (~75/s), IS_INCIDENT_VALID (~60/s),
_GET_CRIME_DISPATCH_TYPE_FOR_PLAYER, _GET_TIME_SINCE_LAST_SEEN_BY_LAW and GET_PLAYER_WANTED_LEVEL. GTA VI's police
may run on law incidents rather than relationship groups: those natives are the better lead for wanted features.

## First tests (lab.run; read only, safe)
```
native 0x9D26A0FB82422FB7 me
native 0xE84E1C71BD022F0F me
native 0x1D4867B52FB3052E
```
Real-looking 32-bit hashes from the first two = the group getter works. Then, near police (restart the game to undo):
```
native 0x9D26A0FB82422FB7 me
native 0xC8A5C85240DA1476 5 0xA49E591C $r
```
0xA49E591C is GTA V's `COP` group (a guess for VI). Cops attacking you unprovoked = the setter works.
To read a cop's real group, the lab `native` command needs `$ped` support (a nearby ped as two cells): add it first.

## Design kept for when the tests pass
Old path (kerosene.h + natives) like world.cpp. Every 2 s scan nearby peds, register each new group, record its
attitude to you and yours to it (GET_RELATIONSHIP_BETWEEN_PEDS both ways) before changing anything, then apply the
chosen preset both ways and re-assert it (scripts reset groups). Only groups with a recorded original are changed.
Reset / Turn Everything Off restores each recorded pair. Original 255 restores as Neutral (logged). Name hashes by
joaat of GTA V group names (PLAYER, CIVMALE, CIVFEMALE, COP, SECURITY_GUARD, ARMY, GANG_*, AMBIENT_GANG_*, DEALER,
...) for the readout; unknown hashes show as hex and are logged by the discovery action.
