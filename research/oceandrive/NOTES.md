# Ocean Drive: running ViceHook and Kerosene under it

Ocean Drive (by SpaYco, https://oceanport.site) is a launcher (`OceanDrive.exe`) and a VIctory-based runtime (`victory.exe`) for
the Xbox Series files of GTA VI. Looked at 2026-12-06 with its package (`BUILD.txt`: source revision 88b17e0; its README
mentions releases up to 0.1.5). Its credits list VIctory, foxhound, fxceless's fork and many other VIctory forks.

## Why VIctory's install works

- `victory.exe` runs the title with `run --execute`; `load_mods()` in `source\apps\victory\src\main.rs` calls `LoadLibraryW`
  on every `*.dll` in `%LOCALAPPDATA%\victory\mods` before the title starts. That is the folder VIctory and foxhound use, so
  ViceHook.dll loads from there and then loads the `.asi` plugins beside it. Ocean Drive's own folder has no mods folder
  and loads nothing from it.
- The title is the same build (Xbox Series 1.0.2.1, hash b99f876b...), and images are named `victory-image-*`.
- The process is `victory.exe`, so Kerosene's layer detection falls back to VIctory (menu F7, label "VIctory").
- The launcher keeps F1 for its settings (and F2 for a diagnostics capture in the diag build).

## Controllers

Tested 2026-12-06: a PlayStation pad was not read until DS4Windows was running, which shows it as an Xbox pad. `victory.exe`
loads `SDL3.dll` at run time from `VICTORY_SDL_PATH`'s folder or its own, and the package has no `SDL3.dll`, so there is no
SDL in the process for ViceHook's SDL pad support to hook. Xbox pads, and anything DS4Windows or Steam Input shows as one, are the
way, as under VIctory.

## Status

Tested in game with the unchanged `Kerosene-<version>-victory-darner.zip`: works. Ocean Drive patches the game image (1440p
output) and runs its own input relay; Kerosene's byte-checked features (First Person, cash) verify the game's code before use
and turn themselves off when it differs.
