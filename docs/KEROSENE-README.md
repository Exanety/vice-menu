> This is the README of [Kerosene](https://github.com/ACDevkit/Kerosene) 0.10.2-alpha, the menu VICE Menu is built on, kept here for its install notes and credits. Its downloads, `install.bat` and `update.bat` are for Kerosene itself, not for VICE Menu.

# Kerosene v0.10.2-alpha

<p align="center">
  <img src="https://github.com/user-attachments/assets/eb4a60bf-39e7-4843-a749-6da4acd803c0" alt="Kerosene.gg" width="55%">
</p>

<p align="center">
  <img src="https://github.com/user-attachments/assets/161b9acf-558c-43f5-8660-17a0b750fb2b" alt="Kerosene menu: main menu, Player, Vehicle Mods, Vehicle Spawner and Menu Settings" width="100%">
</p>

<p align="center">
  <a href="https://www.youtube.com/watch?v=_8GTZNQ_laI"><b>▶ Watch the Kerosene 0.9.0 showcase</b></a>
</p>

A story-mode menu for **GTA VI** (Xbox Series build **1.0.2.1**) running under **VIctory**, **foxhound**,
**darner**, **larp** (listed as CNF, including forks of it such as GIMZZY's build, **larp-amd**, **Nerr**, **MiniXS**, LarpCity and **bandaid**),
**Ocean Drive** or **Vodka**, built on the **ViceHook** SDK. Offline only.

**[Download the latest release](https://kerosene.gg/download/)** · [kerosene.gg](https://kerosene.gg) · **Source:** [GitHub](https://github.com/ACDevkit/Kerosene) (mirror: [git.kerosene.gg/ACDevKit/Kerosene](https://git.kerosene.gg/ACDevKit/Kerosene))

**Community:** [Discord](https://discord.gg/sDN7XhsYy7) · [Fluxer](https://fluxer.gg/FzUNNmdM) · [YouTube](https://www.youtube.com/@GetKerosene) · [X](https://x.com/KEROSENEGG)

| Your build | You download |
|---|---|
| **VIctory**, **foxhound**, **Ocean Drive**, **darner** | [`Kerosene-<version>-victory-darner.zip`](https://kerosene.gg/download/victory-darner) |
| **larp** (CNF) and its forks: GIMZZY's build, **larp-amd**, **Nerr**, **MiniXS**, LarpCity, **bandaid**; also **Vodka** | `Kerosene-<version>-larp.zip` from [kerosene.gg/download](https://kerosene.gg/download/) |

Not sure? Download either one and run `install.bat`: it finds your game and tells you if it's the wrong zip.

**New in 0.10.2: every controller with nothing to install, WASD with the menu open, darner fixed, a simpler installer,
update.bat, Vehicle Mods, MiniXS and bandaid.**
- **Controllers:** Xbox, PlayStation (DualShock 4, DualSense, Edge) and Switch Pro pads, USB or Bluetooth, work the menu
  under every layer, with labels that match the pad. In the game, no DS4Windows or Steam Input: the larp zip adds
  `SDL3.dll` where larp has none, and under VIctory, foxhound, Ocean Drive and darner a pad the layer can't read is shown
  to it as an Xbox pad. The d-pad no longer moves the game while the menu is open.
- **Keyboard:** with the menu open only its own keys are kept from the game, so **WASD still walks and drives**; in the
  driver's seat W and S are the throttle and brake on every layer.
- **darner v2026.12.08.01+** loads mods only with `DARNER_MODS=1`: `install.bat` adds it
  ([#60](https://github.com/ACDevkit/Kerosene/issues/60)).
- **Installer:** double-click it and pick [1] Find my game for me or [2] I'll paste the folder.
- **Updater:** from now on, `update.bat` (in the zip and in every install's `Kerosene` folder) updates every copy of
  Kerosene on your PC to the newest release, checked against its SHA-256 list (see [Install](#install)).
- **New layers:** **MiniXS** and **bandaid** (larp forks, menu on **F4**; see [Install](#install)).
- **Vehicle Mods** (Vehicle Options > Vehicle Mods): custom paint in any colour, live, from the game's own paints, and
  nitrous with Unlimited Nitrous (EXP) ([PR #23](https://github.com/ACDevkit/Kerosene/pull/23) by [Marek-Codex](https://github.com/Marek-Codex)).
- **Hotkeys under larp:** the menu moved from F5 to **F4** (clean recording F3, Ghost Observer F1): F5 is larp's force
  on-foot toggle, so opening the menu stopped W and S driving ([#43](https://github.com/ACDevkit/Kerosene/issues/43),
  [#39](https://github.com/ACDevkit/Kerosene/issues/39); [PR #49](https://github.com/ACDevkit/Kerosene/pull/49) by
  [Marek-Codex](https://github.com/Marek-Codex)). Nerr keeps F5 and gets keys of its own.

**New in 0.10.1: Nerr and Vodka, Play as Nearest NPC and Saved NPCs.** The larp zip works on Nerr and on
[Vodka](https://github.com/skuza-oss/vodka), and `install.bat` finds both by itself; under Vodka the menu opens with **F4**
(see [Install](#install)). **Peds > Play as Nearest NPC** takes over a person in the street (Restore Original Character
brings you back), **Copy Nearest NPC** makes you a copy of anyone near you, **Peds > Saved NPCs** keeps twenty people with their exact outfit, to spawn again or become,
and **Saved Character Looks** keeps the model looks you star (from [woxa99](https://github.com/woxa99)'s pull request #20).
**Player > Add Cash** now works from $0 and pays the character you control. **Unlimited Focus**, **Infinite Fuel** and
cars that start without the Key Cloner, **Criminal Profile** and **Relationship** editing with locks, up to **6 stars**
with a wanted lock, **Lock Cash / BuckMe** and a working **Reveal Map** come from Gamen0ut, lixiangwuxian, Kyuhl and
woxa99's pull requests. Also fixed: a freeze, then a crash, under Nerr when a
Bluetooth controller disconnected.

**New in 0.10.0: Addons.** Other plugins can now add their own pages to Kerosene's menu. Drop an addon's `.asi` next
to `Kerosene.asi` and its pages show under **Addons** on the main menu; making your own takes one C header and two
functions (see [Addons](#addons), [docs/ADDONS.md](docs/ADDONS.md) and [kerosene.gg/addons](https://kerosene.gg/addons/)).
The addon API is by [NaVAWU](https://github.com/NaVAWU).

Also new: the menu shows in full screen again; **Body Shape** for Jason and Lucia (body sliders, size, face, clothes fit
and bounce); the **Wardrobe works on any ped** (NPCs, spawned peds, a model you became) and lists the game's whole
catalog, unowned pieces included; **Character Looks**; **Simplified Chinese**; **No Ragdoll** holds against explosions;
**310 animals** by class and habitat, with **controls to attack, jump, call and fly** as one; **Run Speed** goes up to
5x; a tidier Player page with Cash & Bank on its own page; the Police Stockade and Tempesta spawn with their bodies
again. Everything is in the [changelog](CHANGELOG.md).

## Install

**Easy way:** download the zip for your emulator (below), extract it (right-click, *Extract All*) and double-click
**`install.bat`**. It asks first: **[1] Find my game for me** (recommended: it finds your emulator's folder, VIctory,
foxhound, Ocean Drive, darner, larp and its forks, Nerr and MiniXS included, or Vodka, and asks before installing) or
**[2] I'll paste the folder** (paste or drag in the folder you start the game from, the one with its `.exe`, and it
works out where that emulator loads mods from). It copies Kerosene in, moves any second copy of Kerosene or ViceHook out so nothing runs twice, and saves whatever it
replaces in a `Kerosene-backup` folder. It's a plain batch file (open it in Notepad to read it):
no admin rights, no internet. Or install by hand (below).

**Updating (0.10.2 and newer):** double-click **`update.bat`**, in the zip and in the `Kerosene` folder of every install
(close the game first). It finds every copy of Kerosene on your PC (where `install.bat` puts it, and every folder
`install.bat` installed into), shows each one's version and asks before changing anything. Older copies get the newest
release from [GitHub](https://github.com/ACDevkit/Kerosene/releases) (git.kerosene.gg, its mirror, if GitHub is down): only
the zip they need is downloaded, checked against the release's SHA-256 list, and that release's own `install.bat` puts
it in, so your settings, bookmarks and outfits stay and the old files go to `Kerosene-backup`. It never installs
anywhere new unless you paste a folder (`update.bat "<folder>"`), never downgrades, and `update.bat /check` only shows
what it would do. It only downloads: nothing about you or your PC is sent. Coming from 0.10.1 or older, install 0.10.2
once with `install.bat`; `update.bat` does it from then on. Running `install.bat` from a new zip still works too.

Installing by hand:

1. Download `Kerosene-<version>-victory-darner.zip` from [kerosene.gg/download/victory-darner](https://kerosene.gg/download/victory-darner)
   (under larp / CNF, GIMZZY's build, larp-amd, Nerr, MiniXS or Vodka: `Kerosene-<version>-larp.zip`, see below).
2. Open your emulator's mods folder (paste the path into Explorer's address bar):
   - VIctory, foxhound or Ocean Drive: `%LOCALAPPDATA%\victory\mods` (Ocean Drive loads mods from there, not from its own folder)
   - darner: `%LOCALAPPDATA%\darner\mods`
3. Copy everything in the zip's `mods` folder into it, replacing files:
   - `ViceHook.dll`: ViceHook (the `larp-support` build, reports 0.3.2), the script hook Kerosene runs on
   - `Kerosene.asi`
   - the folder `Kerosene` (`banner.png`, the `.txt` lists, `pricedown\`, `themes\` and `locales\`)

   **darner v2026.12.08.01 and newer** load the mods folder only with `DARNER_MODS=1`: with darner closed, add that
   line to `%LOCALAPPDATA%\darner\darner-settings.txt` (`install.bat` does it for you, keeping your other settings).
   That's darner's home for every darner, wherever `darner.exe` is (the game's folder, say). A Windows environment
   variable doesn't work, since darner clears its own at start; with another DARNER FOLDER picked in darner's F1 menu or
   `DARNER_HOME` set, the mods folder and `darner-settings.txt` are in that folder. Starting darner with its scripts
   (`Play-Darner.cmd`)? `install.bat "<that folder>"` adds the line to that folder's `darner-settings.txt` as well. If a darner update resets its settings, add it again
   ([#60](https://github.com/ACDevkit/Kerosene/issues/60)).
4. Start the game. A notification says "Kerosene ... ready" and names the menu key: **F7** under VIctory,
   **F6** under darner (darner uses F7 itself), **F4** under larp, GIMZZY's build, larp-amd, LarpCity, MiniXS and bandaid
   (larp uses F5 to F10 itself), **F5** under Nerr (it uses F1 to F4), **F4** under Vodka (it uses F5 to F10). Change keys in Menu Settings > Hotkeys. Themes: Menu Settings > Accent Color (see `themes\README.txt`).

**larp (CNF)** has no mods folder of its own, so it has its own download, `Kerosene-<version>-larp.zip`, laid out
like larp's folder. The same zip works on **GIMZZY's larp build**, on **larp-amd** (iceboerg00's AMD fork of larp) and on
**larp 1.2.4** (gamingwithhomie's release), tested in game (GIMZZY's: menu, controller and keyboard; larp-amd on an
NVIDIA PC; larp 1.2.4: windowed and Alt+Enter full screen, keyboard and controller):

1. Copy the zip's `bin` and `mods` folders into larp's folder (the one with `series-x.cmd`, or `play.cmd` in GIMZZY's
   build; larp-amd uses `series-x.cmd`), so you get
   `larp\bin\xinput1_4.dll` (a small loader) and `larp\mods\ViceHook.dll`, `Kerosene.asi` and `Kerosene\`.
   If larp's `bin` folder has no `SDL3.dll`, also copy the zip's `sdl3\SDL3.dll` into it, so larp reads PlayStation and
   Switch pads (never over a `SDL3.dll` that's already there; `install.bat` does this for you).
2. Start the game as usual (`series-x.cmd`, or `play.cmd` in GIMZZY's build) and press **F4** (F5 is larp's own
   force on-foot toggle, F7 its first-person view).

Copy only the zip's files into it: copying another larp's `bin` over GIMZZY's build replaces its own `larp.exe` and
scripts (its `play.cmd` then stops with "not an option: recording_threads").

**Nerr** keeps larp's layout one folder down, in `Nerr-Windows-x64\runtime`, and the larp zip works there: `install.bat`
finds Nerr by itself (or drag the `Nerr-Windows-x64` folder onto it). By hand, copy the zip's `bin` and `mods` folders
into `Nerr-Windows-x64\runtime` (not into `Nerr-Windows-x64` itself) and leave Nerr's `runtime\mods\Menyoo` alone.
Start the game from Nerr Launcher and press **F5**. Nerr uses F1 to F4, F7 (Menyoo) and F9 itself, so Kerosene's keys
there are its own: menu F5, clean recording F8, Ghost Observer Home. Leave Nerr's own "Load local DLL and ASI mods" off: Kerosene
starts through its own loader. Tested in game on Nerr 4.0 r5: menu, noclip, wardrobe, model change, vehicle spawning.

Keep **one** copy of Kerosene in the mods folder. Two copies (an older `.asi`, a renamed or repackaged one, or
ViceHook loaded twice) made every action happen twice before 0.9.1: two cars per spawn, every message twice. From
0.9.1 only one copy runs; an older copy is stopped and a notification names its file, so you can delete it
(*Menu Settings > Diagnostics > One Copy Check* shows the state).

**Vodka** (skuza's fork of larp, with `vodka.exe` and `vodka-launcher.exe`) uses the larp zip too (0.10.1, the port by
[woxa99](https://github.com/woxa99), [pull request #20](https://github.com/ACDevkit/Kerosene/pull/20)). Vodka has no
`bin` folder: it loads `xinput1_4.dll` from beside `vodka.exe`. `install.bat` finds Vodka by itself (from the Vodka
launcher's settings, a running Vodka, or by looking around your Desktop, Downloads, Games and drives) and puts the
loader there. By hand:

1. Close the game and copy the zip's `bin\xinput1_4.dll` (the file, not the `bin` folder) and its `mods` folder beside
   `vodka.exe`, so you get `vodka\xinput1_4.dll` and `vodka\mods\ViceHook.dll`, `Kerosene.asi` and `Kerosene\`. Vodka
   ships neither, and its updater leaves both alone. Keep a copy of any other mod's `xinput1_4.dll` first.
2. Press Play in the Vodka launcher, then **F4** (Vodka uses F5 to F10 itself: on foot, cursor, first person,
   camera, HUD, menu).

To remove Kerosene from Vodka, delete `xinput1_4.dll` and the `mods` folder beside `vodka.exe`.

**MiniXS** (`MiniXS.exe`, a fork of larp, usually in the game's own folder) loads its mods by itself from
`%LOCALAPPDATA%\larp\mods`, so it needs no loader: only the zip's `mods` folder contents go there (`ViceHook.dll`,
`Kerosene.asi` and `Kerosene\`). `install.bat` finds it once that folder exists, or run `install.bat minixs` (either
zip). The menu is on **F4** there (clean recording F2, Ghost Observer Home, First Person End): MiniXS keeps F1 and F10 (its
menu), F3 (its panel), F5 (force on-foot), F6 (mouse), F7 (first person), F8 (camera auto-center) and F12 (screenshot).

**bandaid** (dasidk/bandaid, a fork of larp you build from source) runs `target\release\bandaid.exe` from its own folder.
Like Vodka it has no `bin` folder, so the larp zip's loader goes beside `bandaid.exe` (`target\release\xinput1_4.dll`) and
`mods\` next to it (`target\release\mods`). `install.bat` finds it, or run `install.bat "<bandaid's folder>"`. Kerosene
runs as larp there (menu on **F4**; bandaid keeps larp's F5 to F10). A `cargo clean` deletes `target\` and Kerosene with
it: run `install.bat` again after one. larp built from source (`target\release\larp.exe`) is installed the same way.

`INSTALL.txt` in each zip has the same steps (and `install.bat` does them for you), plus updating, uninstalling and what to check if the menu doesn't open. To remove Kerosene from larp, delete `bin\xinput1_4.dll` and the `mods` folder (under Nerr: `runtime\bin\xinput1_4.dll`, and Kerosene's files in `runtime\mods`, not `Menyoo`).

**Linux:** Kerosene is Windows-only, but a Linux user has run it on **larp** under Wine/Proton. larp's folder sits inside its Wine prefix, so install the larp zip there as usual: `~/.local/share/larp/pfx/drive_c/users/steamuser/AppData/Local/larp` (copy the zip's `bin` and `mods` folders into it). The other launchers are untested on Linux; the same idea should apply, with their `mods` folder inside the launcher's Wine prefix (`%LOCALAPPDATA%\victory\mods` becomes `.../drive_c/users/steamuser/AppData/Local/victory/mods`), but nobody has confirmed it.

## Features

- **Spawning:** all 327 vehicles of the game in its own categories, 20 police, coast guard, military and taxi versions
  (Police Lowline, Stanier, Buffalo, Granger, Lurepredator...), and 2,535 peds, plus a player model changer (become
  any ped and keep control), **Play as Nearest NPC** (take over a person in the street and switch back, 0.10.1), **Copy Nearest NPC**
  (become a copy of anyone near you, a story scene's cast too, 0.10.1), **Saved NPCs** (twenty people kept with their exact outfit, spawned again whenever you like, 0.10.1) and **Saved
  Character Looks** (star a model's look with Right in Character Looks, spawn or become it later, 0.10.1). 310 of the peds are animals, by class (mammals, birds, reptiles, fish...) and habitat
  (land, water, sky); as one you can attack, jump, call and, as a bird, fly (Animal Controls, 0.10.0).
  Every vehicle goes to a clear spot (never into another car), one at a time with Despawn Previous, or parked side by
  side up to a limit without it. Spawned vehicles come without a tracker (No Trackers, on by default), and Vehicle
  Options > Remove Tracker takes it off any car you're in. They start without the Key Cloner too (No Key Needed), and
  Vehicle Options has Unlock (No Key), Refuel and Infinite Fuel (0.10.1). **Vehicle Mods** (0.10.2): custom paint in
  any colour, live as you pick it (matched to the nearest of the game's ~4,000 own paints, primary and secondary, 13
  presets, Restore Original Paint), nitrous fitted or taken off, and Unlimited Nitrous
- **Player and weapons:** god mode, No Ragdoll (explosions included), Run Speed up to 5x, Unlimited Focus and Refill Focus (0.10.1), invisibility, the wanted level up to 6 stars with a lock, Jason's and Lucia's **Criminal Profile** and their **Relationship** (set and lock them, 0.10.1), Noclip, First Person (even in vehicles), cash and bank (with Lock Cash and Lock BuckMe), every weapon by name, infinite ammo, explosive / incendiary rounds, one-hit kills, **Loadouts**
- **Bodyguards:** armed guards that follow you, ride with you and stay and fight, and never turn on you (police outfits can't be guards in this game)
- **Wardrobe:** the game's whole 6,311-piece clothing catalog by name, for anyone: Jason and Lucia from their wardrobe,
  and since 0.10.0 any other ped (NPCs, peds you spawn, a model you became) on its live look. Put any piece on, owned or
  not, or take any piece off where they stand, see everything they wear (an NPC's own clothes too), Take Off Everything, Stay
  Undressed, Put Clothes Back, saved outfits, and copy a look between you and an NPC (the path for any ped by [nvianin](https://github.com/nvianin)).
  **Character Looks** puts any of a model's own looks on it, even ones the game never picks (Mandy's look 1; by
  [dschmidt10](https://github.com/dschmidt10)). **Body Shape** (0.10.0, EXP) reshapes Jason and Lucia: Body Fat and
  Body Muscle, 36 body sliders (chest, belly, hips and butt, legs, arms, back), Body Size, 30 face sliders, Clothes Fit
  and Bounce, each character with their own (from the [Modmee Character Editor](https://github.com/Modmee/modmee-character-editor))
- **NPC Inspector:** scan nearby peds, then freeze, clone, arm, swap outfits, **dress them** (Clothing: the whole
  wardrobe for that ped), make them flee / attack, or **play as them** (Play As Selected Ped, 0.10.1)
- **Director tools:** freecam, Ghost Observer, Clean Recording Mode for OBS, slow-mo, time of day, every
  weather type of the game (set at once and kept), rain, wind and snow (EXP), Speedometer, Visuals and Game Minimap Blips
- **World:** Clear Area, Reveal Map (0.10.1), freeze traffic, riots, teleport bookmarks, 1,414 named Locations, 1,424 scenario animations.
  Every teleport lands you on the ground (or the water), never under it
- **Languages:** English and Simplified Chinese (Menu Settings > Language), translated by [xuanwoa](https://github.com/xuanwoa)
- **Addons:** other people's pages in the menu. Drop an addon's `.asi` next to `Kerosene.asi` and it shows under
  **Addons**, switched on and off in Addon Settings, with every call guarded (see [Addons](#addons))
- Custom themes (`themes\*.ini`), keyboard and Xbox / PlayStation pads

Every feature, with its status, is in [docs/FEATURES.md](docs/FEATURES.md).

## Translation

Kerosene ships in English (US) and **Simplified Chinese** (简体中文), translated by [xuanwoa](https://github.com/xuanwoa) (0.10.0, [pull request #15](https://github.com/ACDevkit/Kerosene/pull/15)).
English is the default. To switch, open **Menu Settings > Language**, pick 简体中文 and restart the game (it's saved
as `language=zh-CN` in `Kerosene\settings.ini`). Menus, descriptions, notifications, ESP and overlay labels and the
names of vehicles, peds, weapons, places, animations and wardrobe items are translated; anything that isn't yet
shows in English.

To add or update a translation, follow [docs/TRANSLATING.md](docs/TRANSLATING.md). Translation changes should
keep game-facing identifiers such as model names, hashes and location IDs unchanged.

## Addons

An addon adds its own pages to Kerosene's menu: a separate `.asi`, made by anyone, whose pages show under **Addons**
on the main menu (0.10.0, the addon API by [NaVAWU](https://github.com/NaVAWU),
[pull request #30](https://github.com/ACDevkit/Kerosene/pull/30)).

- **Install one:** copy its `.asi` into your mods folder next to `Kerosene.asi`, then start the game (or press
  **Insert** to reload plugins) and open **Addons**. Delete the file to remove it.
- **Addons > Addon Settings:** switch each addon on or off (it's remembered), see its status and last error, rescan,
  and set limits. An addon that crashes is caught; three crashes in 30 seconds switch it off until you switch it on
  again.
- **Only install addons you trust:** an addon is native code running inside the game, like any plugin.
- **Make one:** a single C header (`include/kerosene_addon.h`) and two exported functions. Add buttons, switches,
  numbers, lists and text prompts, keep settings between sessions, add vehicles, peds, places and themes to Kerosene's
  lists, run code every frame, and hear about spawns, teleports and Turn Everything Off. Start with the two examples in
  `examples\` (double-click their `build.bat`) and [docs/ADDONS.md](docs/ADDONS.md) (also at
  [kerosene.gg/addons](https://kerosene.gg/addons/)): installing, a first addon in a few minutes, how it works and the
  full reference.

## Controls

| | Keyboard | Pad (Xbox / PlayStation) |
|---|---|---|
| Open / close | F7 (F6 under darner, F4 under larp and its forks and Vodka, F5 under Nerr)* | RB + d-pad left (R1 + left) |
| Move | Up / Down (or Num 8 / 2) | d-pad |
| Change value / page long lists | Left / Right (Num 4 / 6) | d-pad left / right |
| Select | Enter (Num 5) | A (cross) |
| Back | Backspace (Num 0) | B (circle) |
| Ghost Observer on / off | F9 (F1 under larp, Home under Nerr and MiniXS, F2 under Vodka)* | |
| Noclip on / off | F11* | |
| First Person on / off | F5 (F12 under larp, Nerr and Vodka, End under MiniXS: they have their own on F7)* | |
| Clean recording mode | F8 (F10 under darner, F3 under larp and Vodka, F2 under MiniXS)* | |
| Noclip | WASD (where the camera looks), Space/E up, Ctrl/Q down, Shift fast, Alt slow | left stick, triggers |
| Freecam | WASD, Space/E up, Ctrl/Q down, Shift fast, Alt slow, mouse or arrows look, Z/X zoom | left stick, triggers, right stick look |

\* Hotkeys can be changed in Menu Settings > Hotkeys (press a row, then the new key) or in `Kerosene\settings.ini`
(`menu_key`, `clean_key`, `ghost_key`, `noclip_key`, `first_person_key`: F1-F12, Home, End, Page Up, Page Down, Delete, Num * / - +, Scroll Lock,
Pause, or `auto`). darner uses F1-F3, F7 and F8 for its own menus; larp F5 (force on-foot), F6 (lets the mouse go), F7
(its first-person view), F8 (vehicle camera auto-center), F9 and F10 (GIMZZY's build also F2); Nerr F1 to F4 (settings,
FPS advisor, performance and pipeline panels), F6, F7 (Menyoo), F9 (mouse) and F10; MiniXS F1, F3, F5 to F8, F10 and F12;
Vodka F5 to F10. Those can't be Kerosene hotkeys there, and a saved key that is one of them goes back to automatic with a
notification; ViceHook uses ` and Insert.
Pads, under every layer, USB or Bluetooth, with nothing to install (0.10.2): Xbox pads (and anything Steam Input,
DS4Windows or an 8BitDo in X mode shows as one), PlayStation pads (DualShock 4, DualSense, DualSense Edge) and Switch Pro
controllers (8BitDo pads in Switch mode too); under larp and its forks also every other pad the layer reads through
`SDL3.dll`.
- **In the menu:** Kerosene reads PlayStation and Switch Pro pads itself (read only: the layer's own reading, rumble and
  light bar are untouched), and the button labels follow the pad (cross / circle / R1 on a PlayStation pad). While the
  menu is open the game doesn't get the d-pad, A and B, whichever way the layer reads the pad.
- **In the game:** a larp without `SDL3.dll` (plain larp's package has none) gets the official one from the larp zip, so
  larp reads PlayStation and Switch pads itself; a layer's own `SDL3.dll` is never replaced. Under a layer that only reads
  Xbox pads (VIctory, foxhound, Ocean Drive, darner), Kerosene shows your pad to it as an Xbox pad, inside the game: only
  when the layer doesn't already read the pad itself (Kerosene checks what the game gets), only in an empty slot, and never
  while a real Xbox pad, DS4Windows or Steam Input is connected. In-game prompts then show Xbox buttons, and rumble isn't
  passed on to the pad yet. `pad_emulation=0` in `settings.ini` turns it off.

**Menu not showing in full screen?** Fixed in 0.10.0: install the whole zip, `ViceHook.dll` included (the old ViceHook
picked the game's window once at start and could keep the menu hidden in larp's full screen). The new ViceHook.log
starts with an `overlay: ready` line; if the menu still doesn't show, its `overlay:` lines say why: send the log with
your report.

**Pad works in the game but not in the menu?** Fixed in 0.10.2: a PlayStation or Switch Pro pad reached the menu only
when the layer read it through `SDL3.dll`, so under VIctory, foxhound, Ocean Drive, darner and some larp builds it did
nothing there. Kerosene now reads those pads itself. Its log says how pads reach the menu (`pads:` lines); send it with
your report if one still doesn't. `tests\pads\run-pads-test.cmd live` shows what Kerosene reads from your pad without
the game.

**Keyboard while the menu is open (0.10.2):** only the keys the menu uses (arrows, numpad 0 2 4 5 6 8, Enter, Backspace
and the menu key) are kept from the game, so you can still walk, drive and fly with WASD and the rest while it's open.
Typing in a text box, setting a hotkey, freecam and noclip keep every key, as before. `menu_keys_only=0` in
`settings.ini` keeps the whole keyboard from the game while the menu is open (0.10.1's way). In the driver's seat, W
and S are the throttle and brake on every layer, menu open or not: where a layer (MiniXS, say) leaves them as the left
stick, Kerosene adds the triggers itself, and leaves a layer that already gets them right alone (`keyboard_driving=0`
turns this off).

Text prompts (bookmark names, searches, coordinates): type, Enter saves, Esc cancels.

## Badges

- **(no badge)**: built on natives that were checked in the running game (by ViceMenu, ViceHook or ScriptHook VI).
- **EXP**: built on natives that exist in your build but whose GTA VI arguments haven't been confirmed in game.
  They're on by default; *Menu Settings > Experimental Options* locks them.
- **N/A**: no native for it exists in 1.0.2.1 yet. The row explains why and names the working alternative.

*Menu Settings > Diagnostics* checks every feature's natives live in your game.

## Known limits (alpha)

These need a native function GTA VI 1.0.2.1 doesn't have, or one nobody has found yet. The rows are in the menu,
marked **N/A**, and say what to use instead. The full list, with the reasons, is in [docs/KNOWN-LIMITS.md](docs/KNOWN-LIMITS.md).

- Liveries and part upgrades (engine power and top speed work; custom paint and nitrous are in Vehicle Mods since 0.10.2).
- Playing a single animation clip. On Jason and Lucia, hairstyles, hair colour, makeup and tattoos can be changed
  but not taken off. Clothing on NPCs, spawned peds and models (0.10.0) is EXP: a piece made for another body may not show,
  and the game can dress an ambient ped again when it reloads it.
- Aborting a mission or skipping a checkpoint directly, hiding the game's own HUD, revealing the map.
- Cash is EXP, for game build 1.0.2.1 only, wallet up to $20,000; Set BuckMe is greyed out. See [research/cash/NOTES.md](research/cash/NOTES.md).
- Vehicle Spawner > Placement > On the Road is EXP (the game's road nodes, not yet checked in game); Beside You is the default.
- World: Clear Area works; Spare Story Missions and the game's own `CLEAR_AREA` flags aren't confirmed in game, and densities, Peds Flee, No Random Police and Gravity are EXP.
- Body Shape is EXP and for Jason and Lucia only (never a model you became); don't run it together with the Modmee
  Character Editor itself.
- Bodyguards: police outfits can't be guards (the game turns them on you when you're wanted). See [research/bodyguards/POLICE.md](research/bodyguards/POLICE.md).
- larp only: larp can stop with "GPU device removed"; the fix is the NVIDIA driver setting 0x001abc0f. larp's own first person (F7) and Kerosene's First Person (F12 there) are two ways to one view: use one. See [research/larp/NOTES.md](research/larp/NOTES.md).

## Building from source

1. Install [Visual Studio](https://visualstudio.microsoft.com) 2022 or newer (Community is free) or the Build
   Tools, with the **Desktop development with C++** workload.
2. Double-click `build.bat`. It finds the compiler, builds against the ViceHook SDK in `sdk\vicehook`, and writes
   `build\Kerosene.asi`.

`release.bat` does the same, then makes the two install zips in `dist\` (`Kerosene-<version>-victory-darner.zip`, and
`Kerosene-<version>-larp.zip` laid out for larp, which also covers Nerr and Vodka), each with `install.bat` and
`update.bat`, and `dist\Kerosene-<version>-SHA256SUMS.txt`, their SHA-256 list. Attach all three to the release
(`tools\publish_release.ps1`): `update.bat` only installs a release whose zips it can check against that list. It expects the `ViceHook.dll` to ship at `build\ViceHook.dll`, or `VICEHOOK_DLL`,
and ViceHook's loader at `build\xinput1_4.dll`, or `VICEHOOK_LOADER`. The loader already finds `mods\` beside
`vodka.exe`;
[`release/vicehook-vodka-loader.patch`](release/vicehook-vodka-loader.patch) (for ViceHook's `larp-support` checkout,
optional) also stops it from ever taking a `mods\ViceHook.dll` in the folder above Vodka's. To build against another
ViceHook SDK, set `VICEHOOK_SDK` to the folder with `inc\natives.h`. The version lives in `src\version.h`: bump it
and add a `CHANGELOG.md` entry for every build you hand out.

How the code is organised, the data files and the research notes are in [docs/DEVELOPING.md](docs/DEVELOPING.md). Writing your own menu pages as an addon: [docs/ADDONS.md](docs/ADDONS.md); the examples are in `examples\`.

## Credits

- [ViceHook](https://github.com/0x000NULL/vicehook) (MIT): the script hook Kerosene runs on. Its SDK headers ship in
  `sdk\vicehook` (with its licence and notices). The zip's `ViceHook.dll` and larp loader are built from the
  [`larp-support`](https://github.com/ACDevkit/vicehook/tree/larp-support) branch: upstream 0.3.2 (which merged the
  darner support, [pull request #3](https://github.com/0x000NULL/vicehook/pull/3)) plus larp support and SDL 3 pads
  (read from what the layer itself reads, so a controller that drops can't stall the game),
  offered upstream as a pull request.
- ScriptHook VI's GTA VI NativeDB (CC BY 4.0): native names and signatures, through ViceHook's `natives.h`.
- ViceViewerVI / OpenVI-CE public name list (MIT): model names.
- vicerpf: archive tool used by the data scripts in `tools/`.
- [arcalone](https://github.com/arcalone) ([issue #13](https://github.com/ACDevkit/Kerosene/issues/13)): found why Take
  Off Everything failed and the game's MetaPed removal routine and base-body layers behind the new one, and tested it.
- [nvianin](https://github.com/nvianin) ([issue #1](https://github.com/ACDevkit/Kerosene/issues/1)): the CMetaPed
  load-and-equip path (item key, all-LOD mask, loading, RemoveMetaPedItem, ped checks) behind the wardrobe for NPCs,
  spawned peds and models, tested under larp, and the crash to avoid with the game's own async equip.
- [dschmidt10](https://github.com/dschmidt10) ([pull request #26](https://github.com/ACDevkit/Kerosene/pull/26)): Character
  Looks, any ped in one of its model's own looks, tested in game. The game routines and their order come from the
  [Protagonist Swap Mod](https://github.com/Sweet-Victory/protagonist-swap-mod) by Sweet-Victory (GPL-3.0-or-later;
  Kerosene's `looks.cpp` is its own code calling the game).
- [lemonteaau](https://github.com/lemonteaau) ([pull request #16](https://github.com/ACDevkit/Kerosene/pull/16)): No Ragdoll that holds against explosions, and the
  high-fall recovery, tested in game.
- [NaVAWU](https://github.com/NaVAWU) ([pull request #30](https://github.com/ACDevkit/Kerosene/pull/30)): the addon API
  (`include/kerosene_addon.h`, `src/addons.cpp`, `docs/ADDONS.md`, the two examples and their simulator test).
- [woxa99](https://github.com/woxa99) ([pull request #20](https://github.com/ACDevkit/Kerosene/pull/20)): the Vodka port
  (Vodka's keys, the layer, the loader change in `release/vicehook-vodka-loader.patch`), Play as Nearest NPC, Saved
  Character Looks, Select Nearest Ped on the Clothing page, the addresses behind Add Cash from $0, Unlimited Focus, the idea of Saved NPCs, the Right action on menu rows and the game-session check in `state.ini` (0.10.1). Vodka itself is by
  [skuza](https://github.com/skuza-oss/vodka).
- [Gamen0ut](https://github.com/Gamen0ut) (pull requests [#54](https://github.com/ACDevkit/Kerosene/pull/54),
  [#55](https://github.com/ACDevkit/Kerosene/pull/55), [#56](https://github.com/ACDevkit/Kerosene/pull/56),
  [#57](https://github.com/ACDevkit/Kerosene/pull/57), [#58](https://github.com/ACDevkit/Kerosene/pull/58)): No Key Needed,
  Refuel and Infinite Fuel; Irredeemable and the Criminal Profile lock; Refill Focus and the natives behind Unlimited
  Focus; Relationship; the Wanted Level page, 6 stars, Lock Wanted Level, Lock Cash and Lock BuckMe. Each checked in game
  with its research notes (0.10.1).
- [lixiangwuxian](https://github.com/lixiangwuxian) ([pull request #35](https://github.com/ACDevkit/Kerosene/pull/35)): the
  Criminal Profile research (the temperament score, its bands and the game's own setter) and the profile editor (0.10.1).
- [Kyuhl](https://github.com/Kyuhl) ([pull request #48](https://github.com/ACDevkit/Kerosene/pull/48)): Reveal Map, by
  finding the game's one fog map in the running game (0.10.1).
- [Marek-Codex](https://github.com/Marek-Codex) ([pull request #49](https://github.com/ACDevkit/Kerosene/pull/49), co-author):
  found that larp's F5 (force on-foot) and F8 (camera auto-center) clashed with Kerosene's menu and clean-recording keys,
  the cause of W and S not driving after the menu ([#43](https://github.com/ACDevkit/Kerosene/issues/43),
  [#39](https://github.com/ACDevkit/Kerosene/issues/39)), and moved larp's keys to F4 / F3 / F1 (0.10.2); and
  ([pull request #23](https://github.com/ACDevkit/Kerosene/pull/23), co-author) live custom paint from the game's paint
  catalog and nitrous through the four-cell mod-item fit (0.10.2, Vehicle Mods).
- [Modmee](https://github.com/Modmee) ([Modmee Character Editor](https://github.com/Modmee/modmee-character-editor),
  GPL-3.0-or-later, used with its author's permission): how Body Shape works, the body controls, size, the pose hook,
  face shape, clothes fit, bounce and standing height. Kerosene's `bodyshape.cpp` is its own code written from it.
- KLVS and Z-ROX: the research and data the Modmee Character Editor is built on (the body-control store, the setter and
  the bone look-up).
- SixNG by holdmysocks, the library behind OpenVI by TheoBIET (GPL-3.0): the game's own
  names of the body controls.
- [xuanwoa](https://github.com/xuanwoa) ([pull request #15](https://github.com/ACDevkit/Kerosene/pull/15)): the translation system (`src/i18n.cpp`, `data/locales`,
  `docs/TRANSLATING.md`, `tools/validate_locales.py`) and the Simplified Chinese translation.
- [wangziyi12939](https://github.com/wangziyi12939): an independent zh-CN implementation shared on pull request #15
  (CJK text width and wrapping, non-Latin titles in the normal font), which the Chinese wrapping follows.
- [GTA VI Landmarks Data](https://map.gtadb.org) (CC BY 4.0) by gtadb.org and contributors: the positions in
  `locations.txt`. Changes: reformatted for Kerosene, regions and categories added, only places with a position kept.
- [KillianG/gta6-mod-sdk](https://github.com/KillianG/gta6-mod-sdk) and [letilav0/VISE](https://github.com/letilav0/VISE)
  (MIT): how to reach the wallet (Add / Set Cash, BuckMe); VISE and KillianG's gta6-cheat-menu: the weapon carry limits
  behind Loadouts; VISE: the vehicle mod component the `vmod` probe reads, and the petrol natives behind Refuel and Infinite
  Fuel (0.10.1).
- worldsmith by worldsmithh and the worldsmith contributors (GPL-3.0-or-later, used as research, no code taken): how to pay
  a character's own inventory through the game's transaction, behind Add Cash from $0 and for the character you control
  (0.10.1; the 1.0.2.1 addresses found by woxa99).
- [ChuangHoward902/first-person-native](https://github.com/ChuangHoward902/first-person-native) (MIT): the camera fields
  and call behind First Person.
- [openrage](https://github.com/ragetools/openrage) (MIT): the blip natives and names behind Game Minimap Blips.
- [oakboat/gta6master](https://github.com/oakboat/gta6master) (MIT): the `CLEAR_AREA` flags and the ambient ped density
  native used by World; the unlock behind No Key Needed, the way the Relationship is set past the story's range, and the
  scores Criminal Profile picks (0.10.1).

Each finding was checked against the game exe, and Kerosene's code is its own; `release\THIRD-PARTY.txt` has the details.

Not affiliated with Rockstar Games or Take-Two. Story mode only; Kerosene never touches online play. This repository
contains no game files: the scripts in `tools/` read your own copy.

## Licence

Kerosene is MIT-licensed (`LICENSE`), copyright (c) 2026 ACDevkit and the Kerosene contributors. The official source is
[github.com/ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) (mirrored at [git.kerosene.gg/ACDevKit/Kerosene](https://git.kerosene.gg/ACDevKit/Kerosene)) and the official site is [kerosene.gg](https://kerosene.gg).
Forks and rebuilds are welcome under the MIT terms: keep the copyright and permission notice in `LICENSE`, and keep the
third-party credits above and in `release\THIRD-PARTY.txt`, which carry their own terms (the NativeDB and the landmarks
data need attribution under CC BY 4.0). Third-party parts keep their own licences.
