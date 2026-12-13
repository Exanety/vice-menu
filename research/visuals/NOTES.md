# Visuals (ESP) research (2026-12-05, game 1.0.2.1, ViceHook 0.3.1)

Shipped in 0.8.0 as Main menu > Visuals (src/visuals.cpp, on the engine). This file is what shaped it and what's next.

## How ViceHook draws (vicehook-main/src/overlay.cpp)
- GTA VI has no script draw natives. ViceHook draws a 2D overlay: a click-through, layered, topmost window
  (class `ViceHookOverlay`) owned by the game window, painted with Direct2D/DirectWrite into a DIB and shown with
  UpdateLayeredWindow, on its own thread. It hides when the game isn't the foreground window or is minimised.
- Primitives: `drawRect`, `drawText` (Segoe UI semibold), `drawImage` (PNG etc.). No lines, circles or polygons.
  Lines are drawn as dots (one rect each, max 24 per tracer). The list is rebuilt every frame; no item limit.
- Cost: every text item creates a DirectWrite text format per paint, so text is the expensive item. Visuals keep
  labels to one line per entity. Sim count: menu open 614 draw calls; every visual on in the sim scene (5 peds,
  3 vehicles) adds ~425.

## Capture
- Because the overlay is a separate window, a capture of the game's own picture (OBS Game Capture, or Window
  Capture of the game window with the WGC method) never contains Kerosene. Display capture, screenshots
  (PrintScreen, Snipping Tool) and screen sharing do.
- Hide From Capture: SetWindowDisplayAffinity(overlay, WDA_EXCLUDEFROMCAPTURE = 0x11) from the same process
  (src/ui.cpp, re-applied every 2 s as ViceHook can recreate the window). Windows 10 2004+. Untested in game:
  check OBS Display Capture, PrintScreen and Discord screen share while the menu is open.
- Clean Recording Mode (existing) still hides all drawing; visuals follow it unless "Show In Clean Mode".

## Calls used (all proven in game before 0.8 unless marked)
GET_SCREEN_COORD_FROM_WORLD_COORD (NPC marker), own projection fallback from GET_FINAL_RENDERED_CAM_COORD / ROT /
FOV, GET_PED_NEARBY_PEDS / VEHICLES (+ GET_CLOSEST_* ring fallback), GET_ENTITY_HEALTH / MAX_HEALTH, IS_PED_IN_COMBAT,
IS_WAYPOINT_ACTIVE + _GET_WAYPOINT_COORDS (Teleport to Waypoint), GET_CLOCK_HOURS / MINUTES (verified-high),
IS_PLAYER_FREE_AIMING (corroborated only: crosshair "Only When Aiming", EXP), GET_PLAYER_WANTED_LEVEL through the
engine's build-table id with the player index (the NativeDB says it takes an entity; the sim flags it when the Info
Panel's Wanted line is on: compare with the HUD stars and fix whichever is wrong).

## Natives that fault
- GET_CLOSEST_VEHICLE 0xC9BAE7E4AD0BA2FC faulted (0xC0000005) right after load (ViceHook.log 2026-12-05 07:04:23)
  and the game stayed black after the loading screen. Earlier launch crashes match: the nearby scans fell back to it
  whenever the game's list was empty. Not used any more unless the nearby list can't be read. GET_CLOSEST_PED is
  treated the same way (same pattern, never proven).
- Visuals now wait 10 s after the player ped is valid (and again after a respawn or switch) before any call.
- Spreading through other peds' nearby lists (GET_PED_NEARBY_PEDS / VEHICLES on a non-player ped) is new in 0.8:
  if ViceHook.log ever shows `native 0x8173B594DC070A03` or `0x05DEF27D30079634` faulted, that's it.

## Skeletons (Ped ESP > Skeleton)
- No natives: the ped's object (metaped::pedObject), its skeleton (virtual +0xA8) and two game routines Body Shape already
  uses, signature-checked: bone index by name hash 0x000746E0 and world position 0x04FB4F10. Read from the disassembly:
  both only read. The second takes the object-space translation from the pose buffer, the parent matrix at skeleton +8
  (its w lanes hold size - 1 and the map tile) and gives absolute world metres; a bone with no posed slot is worked out.
- Bone names: the joaat hashes of skel_head, neck0, spine3, pelvis, l/r upperarm, forearm and hand are all constants in the game's code.
- Tested outside the game with those two routines run from the game image on made-up peds (missing bones, bad pointers,
  a moved routine). Not yet seen in game: ViceHook.log says "skeletons: first ped: bones found ... hips N m from its
  position"; N should be under about 0.3.

## Unverified geometry
- Ped box: entity position -1.0 m (feet) to +0.85 m (head top), width 0.42 x height. Check in game that boxes fit
  standing peds; adjust the two offsets if not.
- Vehicle box: a box of a fixed size per kind (vehicles.txt category), turned with the vehicle's heading, origin
  -0.6 m. GET_MODEL_DIMENSIONS would give real sizes (the game's scripts call it) but takes a model argument whose
  width (32 vs 64-bit key) isn't checked: test with `native 0x2FAB58182347222A <key> &0 &1` before using it.

## Next (not in 0.8)
- Real lines and circles: add drawLine / drawEllipse to ViceHook's overlay (D2D DrawLine / DrawEllipse), then a
  ViceHook release. Would make tracers, skeletons and a round radar cheap.
- Pickups / objects ESP: no proven object scan yet.
- Hide visuals while the pause menu or a cutscene is up: needs a proven IS_PAUSE_MENU_ACTIVE / cutscene check.
