# larp (listed as CNF): running ViceHook and Kerosene under it

larp is a Windows layer for the Xbox Series files of GTA VI (a Rust program, `bin\larp.exe`, started by
`series-x.cmd` / `series-s.cmd`; the game folder in `game-dir.txt`, settings in `options.ini`). On leaderboards it
is listed as **CNF** (its author's handle). Looked at 2026-12-05 with the build packed that day (`BUILD.txt`:
commit 57b0877).

## How it runs the game (from its package, log and cached images)

- Like VIctory, it patches the title and loads it through the Windows loader (`LoadLibraryExW`) as
  `cache\images\larp-image-<hash>.dll`; the game is `larp-image-b99f876b74d4a77f.dll` (120 MB file, 176 MB
  mapped). Its other images (the title's DLLs: Bink, the BVH builder, libHttpClient, FidelityFX) are small.
- The game image keeps everything ViceHook uses (checked offline on the cached file):
  - PE32+, build stamp 1794606036 (Xbox Series 1.0.2.1);
  - the CodeView record names `game_scarlett_master.pdb`, so ViceHook 0.3.2's PDB-name check finds it;
  - the native handler scan finds 6,820 natives (the same as under VIctory), `PLAYER_PED_ID` at +0x4504480 with
    its prologue unpatched (ViceHook's tick hook goes there);
  - the game's TLS reads still go through `gs:[0x58]` (about 53,000 sites); larp patches the TLS index
    ("static TLS: redirected"), which ViceHook's TLS-slot search already handles.
- The title's threads are normal Windows threads of `larp.exe` (it pins them to the better cores).
- Controllers are read through SDL3 (`bin\SDL3.dll`), not XInput: DualSense, DualShock 4 and Xbox pads.
- It uses F9 (performance panel), F10 (its settings menu) and Alt+Enter.

## What was missing: a way in

larp loads no mods folder and documents no plugin hook. `larp.exe` imports `xinput1_4.dll` (not a KnownDLL), so
Windows looks in `bin\` first. ViceHook's `larp-support` branch adds `loader/xinput1_4.cpp`: built as
`xinput1_4.dll` and put in `bin\`, it hands every XInput export (names, and the unnamed ordinals 100-104 and 108
SDL asks for) to the system's DLL, and loads `<larp>\mods\ViceHook.dll`, which then loads the `.asi` plugins beside
it as usual. It writes `mods\ViceHookLoader.log`. Without `mods\ViceHook.dll` it only passes XInput through.

The loader was built with MinGW to check its export table (names and ordinals match the system DLL). It could
not be run here (Wine does not start in this sandbox).

## Kerosene

- Knows larp by its program's name (`larp*.exe`). The automatic hotkeys under larp are **F4** menu, **F3** clean,
  **F1** Ghost Observer, F11 noclip, **F12** First Person since 0.10.2 (PR #49 by Marek-Codex; issues #43, #39), and
  `F2/F5/F6/F7/F8/F9/F10` are reserved. larp's keys, read in larp-amd's source on 2026-12-06 (v2026.12.06-amd-4.5,
  `crates/larp-hle/src/modules/gameinput.rs` and `gameinput/mnk.rs`): F6 lets the mouse go (mouse and keyboard mode,
  `darner_mouse` / `LARP_MNK`), F7 its first-person view (`first_person`, saved in larp's own settings; 4.3 and
  later), F9 its performance panel, F10 its settings menu; diagnostics builds only: F7 frame capture, F8 the pass
  recorder. GIMZZY's build: F2 lets the mouse go. larpcity/larp added F5 (`FORCE_ON_FOOT_MODE`: W and S stay the stick
  in a vehicle, commit `eca5641`) and F8 (vehicle camera auto-center, `4494143`) in `gameinput/mouse.rs` on 2026-12-06;
  LarpCity, MiniXS, Vodka and bandaid have them. With the menu on F5 every opening flipped force on-foot, so after an
  odd number of openings W and S stopped driving while A and D still steered (#43, #39; MiniXS in 0.10.2's testing).
  Nerr (runtime\bin\larp.exe, "Nerr Launcher.exe" two folders up) keeps F1-F4, F7 and F9, so it has its own keys:
  F5 / F8 / Home / F11 / F12 (its larp.exe has no force on-foot text, 2026-12-10). MiniXS (read in Androtim/MiniXS,
  2026-12-10: F1 and F10 menu, F3 panel, F5 force on-foot, F6 mouse, F7 first person, F8 auto-center, F12
  screenshot): F4 / F2 / Home / F11 / End. Before 0.9.1 the menu was on F7 and Ghost Observer on F6; from 0.9.1 to
  0.10.1 they were F5 and F4 (clean F8). Menu Settings > Hotkeys > Emulator says "larp (CNF)", "Nerr (larp)",
  "MiniXS (larp)" or "bandaid (larp)". A saved key that is one of the layer's goes back to automatic with a notification.
- larp's first person holds the camera's view mode at 2 from the title's camera selector (title+0x8317A0, the mode
  at +0x98 of the object from title+0x5073C20). Kerosene's First Person asks for the same view through the camera
  component's request (+0xA8): while larp's is on, Kerosene's Off can't win. The First Person row says so under larp.
- Its data folder is `mods\Kerosene` next to `Kerosene.asi`, as everywhere.

## First run in game (2026-12-05)

- Works: the loader loads ViceHook; ViceHook finds `larp-image-b99f876b74d4a77f.dll`, binds 6,820 natives, hooks
  the tick on PLAYER_PED_ID and loads Kerosene; the overlay draws on larp's window; the menu (keyboard), noclip
  (keyboard), Ghost Observer / freecam and vehicle spawning work. The game's TLS slot under larp is 14.
- Broken: no controller in Kerosene. larp saw only a DualSense (DS4Windows closed), through SDL; XInput saw
  nothing, so the menu's d-pad and noclip's sticks did nothing.
- Fix (ViceHook `larp-support`, commit "Pads: read the layer's SDL 3 gamepads too"): when SDL3.dll is loaded in
  the process, ViceHook opens the gamepads SDL sees (larp imports SDL_OpenGamepad, SDL_GetGamepadButton,
  SDL_GetGamepadAxis, SDL_UpdateGamepads, ...: polled, not events) and merges them with XInput pads; it hooks
  SDL_GetGamepadButton so the menu's d-pad, A and B don't also reach the game. Kerosene's noclip and freecam read
  sticks and triggers through ViceHook's new `getPadState` (looked up, so older ViceHook builds still load).

- Second run: crashed at once when ViceHook hooked SDL_GetGamepadButton (larp: "execute 0x0" from
  ViceHook.dll's detour, called by larp's input thread). The hook helper stored the original only after enabling
  the hook, so larp's thread, which polls that function all the time, called through a null original in between.
  Fixed: the original is stored before the hook goes live (other ViceHook hooks already did it that way).

- Third run: menu, pad, noclip, freecam, spawning and driving worked for a few minutes, then larp stopped with
  exit 0x887A0005 (DXGI_ERROR_DEVICE_REMOVED). larp's log: "host GPU device removed" in its own submission of 32
  command lists, no breadcrumbs (DRED unsupported); ViceHook's log has nothing at that moment (last line: Max
  Performance, 20 s before). This is larp's GPU path (its known "CNF keeps crashing on some PCs"; a manual fix is
  posted with its download), not a fault in ViceHook or Kerosene: neither touches larp's D3D12 device. Two
  precautions anyway: ViceHook's overlay now renders in software (a hardware Direct2D target read every repaint
  back from the GPU, 33 MB a frame at 4K), and its SDL gamepads are forgotten once SDL shuts down.

## GIMZZY's larp build (2026-12-05)

A fork of larp by GIMZZY (GPL-3.0; source offered with its download), listed on leaderboards on its own. Its
package: `play.cmd` (a menu: Series X / S, resolution, the ultrawide mod, the NVIDIA setting 0x001abc0f that fixes
the "GPU device removed" crash) instead of `series-x.cmd`; extra `options.ini` keys (`recording_threads`,
`audio_gain`, `audio_reverb`, `keyboard`, `mouse_sensitivity`); saves and logs in `%APPDATA%\GimzzyLarp`; mouse and
keyboard play ported from darner (F2 frees the mouse, F10 settings); Streamline frame generation; optional
`bin\dxgi.dll` (VI-Ultrawide) and `bin\mfg\MFGUnlocker.dll`.

What matters for Kerosene, checked in its files before testing: the program is still `bin\larp.exe` (so Kerosene's
larp detection and hotkeys apply), it still imports `xinput1_4.dll` (so the loader works), it maps the game as
`larp-image-*`, and it reads pads through SDL 3. Its keyboard comes through raw input (`GetRawInputData`), which
ViceHook doesn't block, so the menu's arrow keys could have reached the game too; in the test it didn't get in the
way.

Tested in game with the unchanged 0.8.1 larp zip: the loader, ViceHook, Kerosene, the menu with keyboard and
controller, and the rest "as expected". One install mistake seen: copying plain larp's whole `bin` over GIMZZY's
replaced its `larp.exe` and scripts, and its `play.cmd` then stopped with "not an option: recording_threads". Copy
only the zip's files.

## Status in 0.8.1

Shipped in Kerosene 0.8.1-alpha (ViceHook from `larp-support`) as its own download, `Kerosene-0.8.1-alpha-larp.zip` (the other one is
`Kerosene-0.8.1-alpha-victory-darner.zip`):
the same build laid out like larp's folder (`bin\xinput1_4.dll`, `mods\`), with its own `INSTALL.txt`
(`release\INSTALL-larp.txt`). Tested in game under larp: the loader, ViceHook,
Kerosene, the menu with a DualSense (larp reads it through SDL; DS4Windows closed), noclip and the freecam with the
sticks and triggers, Ghost Observer, spawning and driving. Not tested yet: Alt+Enter full screen with the overlay,
the model changer, Xbox pads under larp (they should work through both XInput and SDL).

Ideas for later: read the game's TLS slot from its loader entry (`LDR_DATA_TABLE_ENTRY.TlsIndex`, x64 +0x6E), as
ViceHook's author suggested on pull request #3, instead of searching for it; ask larp's author for a plugin folder,
which would make the xinput1_4.dll loader unnecessary.

## Test install

`C:\Projects\vicehook-darner\larp_test.cmd` (local, not committed) builds ViceHook + the loader from the `larp-support`
branch and Kerosene, and installs them into larp: `bin\xinput1_4.dll`, `mods\ViceHook.dll`, `mods\Kerosene.asi`,
`mods\Kerosene\`. Undo: delete `bin\xinput1_4.dll` and `mods\`.

## larp-amd (2026-12-06)

iceboerg00's AMD fork of larp (https://github.com/iceboerg00/larp-amd, GPL-3.0). Looked at with its package packed that
day (`BUILD.txt`: "larp.exe built 2026-12-05 ... commit f6954fc"), plus the repo's releases page (2026.12.05-amd-4.2 marked
Latest, 4.3 test 1 as a pre-release).

Checked in its files before testing: the program is `bin\larp.exe` (a second copy sits in the package root); both copies
import `xinput1_4.dll` and `SDL3.dll`, so the loader and the SDL pad reading apply unchanged; `bin\launch.ps1` starts it
(`series-x.cmd` / `series-s.cmd`), reads `game-dir.txt` and `options.ini`, and rejects unknown `options.ini` keys; the package
has no mods folder of its own. The release notes ask to keep the file name `larp.exe` (AMD's driver caches shaders per exe name),
so Kerosene's `larp*.exe` detection and hotkeys hold. Its 4.3 test notes list a first-person view on F7, which is Kerosene's
menu key under larp.

Tested in game with the unchanged larp zip (`bin\xinput1_4.dll`, `mods\`): works, on an NVIDIA PC. The fork's AMD-only fixes
(amdxc64 crashes on RX 6000 / 9000, descriptor heap, wave lanes) were not exercised.
