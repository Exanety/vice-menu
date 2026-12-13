# Map fog-of-war research (2026-12-05, game 1.0.2.1)

Goal: World > Reveal Map (clear the pause map's fog). Result: N/A in 0.8.0. The menu row says why.

## The natives (NativeDB 1794606036)
- `SET_MINIMAP_FOW_REVEAL_COORDINATE(Vector3, Hash)` 0xA99134918CCB7BFD, corroborated. 3 cells: x,y packed in one
  cell, z in the next, then the hash. In GTA V it took only the point; in GTA VI it also takes a fog-map hash.
- `RESET_MINIMAP_FOW(Hash)` 0x9388A28D14C34CC7, corroborated.
- `_SET_MINIMAP_FOW_SHOULD_UPDATE(BOOL, Hash)` 0x0815AC2C9CD55EF4, guide name only.
- Related, untested: `_SET_MINIMAP_ZONE(Hash)` 0x439336FF59A81362 (guide name). Its hash may be the same kind of id.

## What was tried
- In game, GTA VI's pause map does show unexplored areas: darker / less transparent, not a black fog.
- Lab `fow HASH` (reveals every 25 m over a 600 m square around you, then SHOULD_UPDATE(TRUE, HASH)):
  `0`, `world`, `leonida`, `MAP_WORLD` (joaat of the names), in several fogged places. None cleared anything.
- `trace count 10` in ViceConsole.run: three windows (10.1 s, 3.2 s, 15.5 s; ~137,000 calls to 400+ natives) in
  free roam, walking and driving into unexplored areas. None of the three fog natives, and not `_SET_MINIMAP_ZONE`,
  was called by any game script. The fog is cleared by the engine itself, so the scripts can't show the hash.
  (Natives the scripts did call constantly: _0x433592D1FAC6828F, _0x41BD4E31917C5AEF, IS_LAW_INCIDENT_ACTIVE,
  IS_INCIDENT_VALID, inventory natives.)

## If picked up again
1. Find a script that does call these: a mission or a map-unlock moment (new island, a story area opening). Trace
   only the three ids with arguments during that moment (`trace 0xA99134918CCB7BFD` etc., never a wildcard).
2. Look for the hash in the game's data: string search the minimap / fog files in the .rpf for names that could be
   joaat'd (map, region, island names), then try each with `fow NAME`.
3. Check whether the reveal is a no-op because the point needs a real z, or the cell layout differs: try
   `fow 0 300 25` standing on the ground in the open, then compare a nearby unexplored edge before and after.
4. `fowreset HASH` re-fogs that map, including what you explored: test only on a throwaway save.

Lab: `fow HASH [R] [STEP]`, `fowreset HASH` (src/lab.cpp). HASH is 0x..., decimal, or a name (joaat).

## Solved (2026-12-09, Kyuhl, pull request #48; in Kerosene 0.10.1)
`SET_MINIMAP_FOW_REVEAL_COORDINATE` looks the fog map up by hash in the fog manager's table and silently does nothing for
a hash that isn't there, which is why every name tried above did nothing. Read from the running game (1.0.2.1), the
table holds a single fog map, **0x36548962** (its name isn't known). Reveals on it clear the pause map's fog (checked in
game: points 20-25 m apart, then the whole map), followed by `_SET_MINIMAP_FOW_SHOULD_UPDATE(TRUE, 0x36548962)`.
The cleared fog is kept in the save; `RESET_MINIMAP_FOW` can only fog the whole map again, explored parts included.
World > Reveal Map sends a point every 25 m over x -10500..3800, y -8700..9600 (about 420,000), on the worker fiber with
a few milliseconds of calls a frame, and asks for a second press first.
