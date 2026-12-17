<p align="center"><img src="screenshots/banner-jubilee.jpg" alt="A Jubilee in GTA VI with the VICE main menu open" width="100%"></p>

# VICE Menu

A story-mode mod menu for **GTA VI** (Xbox Series build **1.0.2.1**) running under a PC port such as Vodka or larp.
Offline only.

**VICE Menu is a modified version of [Kerosene](https://github.com/ACDevkit/Kerosene) 0.12.1-alpha by ACDevkit and its
contributors.** Most of what it can do is their work. VICE Menu adds a new look, a reorganised menu and the features
below. It isn't made or supported by the Kerosene team, so please don't send them bugs you find here.

![Player, Vehicle and the main menu](screenshots/player.png)
![Ped ESP and its colours](screenshots/esp.png)
![World, Teleport and the NPC Inspector](screenshots/world.png)
![Vehicle options, Handling and Screen Effects](screenshots/vehicle.png)

*These pictures show the menu drawn outside the game, not gameplay. In the banner, the menu was added on top of a game
screenshot.*

## What's different from Kerosene

- **A new menu:** black and pink, with tabs on Q / E, headings inside the tabs and a search that lists results as you type.
- **Fewer rows:** related options share one dropdown, and the box shows what's on. Sliders sit on the same line as their
  switch, like Noclip and its speed.
- **Colour picker:** pick any ESP or paint colour with the mouse.
- **Ped ESP skeletons**, with the ped types, labels and style each in one place.
- **Handling:** grip, drift, brakes, handbrake, steering and ride height.
- **No update check:** VICE Menu never goes online.
- **Screen Effects:** the game's own drunk, camera, arcade and story looks.
- **Jetpack, Rewind Time, Flying Car, slow motion** while aiming or on a kill, waves and flood, time-lapse days, and
  skipping cutscenes and fail screens.
- **Prone, Auto-Walk, Portals, Drive on Water, Time Follows You** and a **Flashmob** for the people around you.
- **More actions:** super jump, damage immunity, engine and doors, quick vehicle moves, orders for nearby peds,
  auto-teleport to your waypoint and a closer third-person camera.

Rows marked **EXP** use parts of the game that haven't been fully checked, so they may do nothing.

## Install it

VICE Menu needs the same script hook as Kerosene, so start from a working Kerosene install.

1. Install [Kerosene](https://github.com/ACDevkit/Kerosene) for your port and check that its menu opens.
2. Download the zip from [Releases](https://github.com/Exanety/vice-menu/releases/latest).
3. Close the game. Copy everything inside the zip's `mods` folder into the port's `mods` folder, replacing files. Your
   settings and outfits stay.
4. Start the game.

The file keeps the name `Kerosene.asi` because VICE Menu replaces Kerosene: only one of them can run. Don't run
Kerosene's `update.bat` afterwards, since it can put the original menu back. To go back yourself, reinstall Kerosene.

## Build it yourself

GitHub builds each release from this source, and you can do the same:

1. Install [Visual Studio](https://visualstudio.microsoft.com) 2022 or newer (Community is free) with
   **Desktop development with C++**.
2. Run `build.bat`. It makes `build\Kerosene.asi`.
3. Put it in the port's `mods` folder, and copy everything in `data` into `mods\Kerosene`.

## Open it

| Port | Key |
|---|---|
| Vodka, larp, LarpCity, MiniXS | F4 |
| Nerr | F5 |
| darner | F6 |
| VIctory | F7 |

On a controller it's RB + d-pad left (R1 + left on PlayStation). You can change the keys in Settings > Hotkeys.

## Credits

- **[Kerosene](https://github.com/ACDevkit/Kerosene)** by ACDevkit and its contributors: the menu this is built on.
  [Its README](docs/KEROSENE-README.md) and [changelog](docs/KEROSENE-CHANGELOG.md) name who made what.
- **[ViceHook](https://github.com/0x000NULL/vicehook)**: the script hook it runs on.
- **[GrandTheftMenu](https://github.com/APOTHEKKER/GrandTheftMenu)**: its feature list gave the idea for some of the
  added features. No code was taken from it.
- **WorkshopVI-Trainer**, **worldsmith by worldsmithh**, **x3Vice** and **Menyoo DX12**: ideas and native hashes for the newer options. No code was
  taken from them.
- **Banner:** the [Jubilee screenshot](https://gta.wiki/w/File:Jubilee-GTAVI-FrontQuarter.png) is by Monkeypolice188 on GTA
  Wiki. Grand Theft Auto VI is © Rockstar Games, so the MIT licence doesn't cover that picture.
- Everything else is in [THIRD-PARTY.txt](THIRD-PARTY.txt) and in the menu under Settings > About.

## Licence

[MIT](LICENSE), the same as Kerosene. Not affiliated with Rockstar Games or Take-Two Interactive. No game files are
included.
