<!-- From Gamen0ut's pull request #57 (0.10.1). -->
# Jason & Lucia relationship

Game build 1.0.2.1 (larp), 2026-12-09.

- Read: `call 0x90E741FD01D39097` (no arguments) -> float: **69**.
- Set: `call 0xE511D254B392363D 70 0` alone -> still 69: refused.
- oakboat/gta6master (MIT, src/player_progress.cpp): the relationship object is a pointer at image + 0x0A94B7A8; it keeps
  a high bound (+0x188), a low bound (+0x18C) and a blocked byte (+0x191). Set = widen the bounds to take the value, clear
  the byte, call 0xE511D254B392363D (points, 0), restore all three at once (the value stays); 250 ms later the grade
  0x3F29BC097139E9E0 (grade) with the byte cleared (grade: <21 -> 0, <61 -> 1, <86 -> 2, else 3); check the read.
- Peeked on this game (image 0x7FFB7A300000): object 0x10856EE10; +0x188 = 69 (high), +0x18C = 22 (low), +0x191 = 0,
  then 2 at +0x194 (the grade, 69 -> 2). So the story allowed 22..69 here, which is why 70 was refused.

## In the menu (src/relationship.cpp, Player > Relationship), 2026-12-09 02:12
Set 70, 24, 0 and 100: each read back exactly 250 ms later, with grades 2, 1, 0, 3; the player saw it in game.
