<div align="center">

<img src="docs/images/banner.jpg" alt="Gruntz, open-source engine written in C++" width="100%">

# re-gruntz

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-gruntz)
[![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-gruntz)
[![Join the Discord](https://malura.de/assets/badge/discord.svg)](https://malura.de/go/discord?ref=re-gruntz)
<!-- links:end -->
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)

**An open-source engine for Gruntz (1999), written from scratch in C++.**

Little clay creatures, tools, toys and traps, 32 levels and a battle for the goo.<br>
Bring your own copy of the game, the engine does the rest.

**[Download](https://github.com/maluramichael/re-gruntz/releases/latest)** · [Manual](docs/manual.md) · [Help test](docs/testing.md) · [Build it](docs/building.md) · [Progress](docs/progress.md)

</div>

> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** Probably all 36 levels. Our autopilot solves every one of them, but nobody has played them all by hand yet.
>
> **We need testers and helpers.** [Play a bit and tell us what breaks](docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-gruntz).

## Testers wanted

Do you remember how Gruntz played? Pick a level, play it next to the original and tell us what is off: the timing of tools and hazards, damage, enemies, or the texts and voices in your language. You need your copy of the game, no code. [How to help with testing](docs/testing.md)

## What you get

- **The whole campaign**: four training levels and 32 levels in eight areas.
- **Battlez and multiplayer**: matches against computer players and over the network, and custom levels from your `Custom` folder.
- **The original feel**: start screens, sounds and first walks are compared level by level with the running original.
- **Modern screens**: freely resizable window, fullscreen, more of the level on larger windows, sharp pixels.
- **A launcher** with a control for every setting. No admin rights needed.
- **Windows XP and later**, and it builds natively for macOS on Apple Silicon.

## Status

<!-- status:start -->
**Features: 158 of 158 (100 %).** Data 3/3, Display 7/7, Interface 13/13, Menu 13/13, Rules 19/19, Objects 17/17, Tools 21/21, Toys 10/10, Powerups 7/7, Curses 4/4, Items 6/6, Combat 4/4, AI 16/16, Flow 8/8, Sound 5/5, Multiplayer 3/3, Extras 2/2. As of 2026-12-11 15:42, details in [docs/progress.md](docs/progress.md).

**Same as the original (start screen and sound at level start): 36 of 36 levels.** See [docs/original-vergleich.md](docs/original-vergleich.md).

**Same as the original (first walk order, tile reached and travel time): 35 of 36 levels.** See [docs/original-vergleich.md](docs/original-vergleich.md).

**Autopilot solves 36 of 36 levels with real player commands (automated run, not played by hand).** See [docs/durchspielen.md](docs/durchspielen.md).

![Progress](docs/progress.svg)
<!-- status:end -->

These numbers count features with a passing test, not how close the game feels to the original.

Not tried: a real Windows XP machine for every release. The setup only knows game versions 1.00 (CD) and 1.01 (patch). There is no macOS download yet.

## Screenshots

<!-- gallery:start -->
<table>
<tr>
<td width="50%"><img src="docs/images/menu.jpg" alt="Main menu"><br>Main menu</td>
<td width="50%"><img src="docs/images/level1.jpg" alt="Level 1, the grunts arrive"><br>Level 1, the grunts arrive</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/level6.jpg" alt="Level 6 (area 2)"><br>Level 6 (area 2)</td>
<td width="50%"><img src="docs/images/level13.jpg" alt="Level 13 (area 4)"><br>Level 13 (area 4)</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/level21.jpg" alt="Level 21 (area 6)"><br>Level 21 (area 6)</td>
<td width="50%"><img src="docs/images/level29.jpg" alt="Level 29 (area 8)"><br>Level 29 (area 8)</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/battlez-menu.jpg" alt="Battlez: choose a map"><br>Battlez: choose a map</td>
<td width="50%"><img src="docs/images/battlez-setup.jpg" alt="Battlez Setup: opponents"><br>Battlez Setup: opponents</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/battlez-rumble.jpg" alt="Battlez: Rumble in the Rockz"><br>Battlez: Rumble in the Rockz</td>
</tr>
</table>
<!-- gallery:end -->

The pictures are from the engine itself and show data of the original game.

## Get started

1. Download `re-gruntz-setup.exe` from the [latest release](https://github.com/maluramichael/re-gruntz/releases/latest).
2. Point it to your Gruntz folder, the one with `GRUNTZ.REZ` and `GRUNTZ.VRZ`.
3. Start the launcher and press Play.

The setup is not signed, so Windows SmartScreen warns: "More info", then "Run anyway". Everything else is in the [manual](docs/manual.md).

## Documentation

| Document | What is in it |
|---|---|
| [Manual](docs/manual.md) | setup, launcher, keys, macOS |
| [Building](docs/building.md) | tools, command line, tests, folders |
| [Architecture](docs/architecture.md) | how the engine is built |
| [Installer](docs/installer.md), [macOS](docs/macos.md) | setup and release, the Mac build |
| [Documentation index](docs/README.md) | plan, modules, comparison with the original (mostly German) |
| [Sources](THIRD_PARTY.md) | other projects and their licenses |

Bugs, questions, ideas: [open an issue](https://github.com/maluramichael/re-gruntz/issues/new/choose) or come to the [Discord](https://malura.de/go/discord?ref=re-gruntz).

## Contributors

Playing a level and writing down what is off counts as much as code. Everyone who helps gets a place here.

AI tools are welcome, for code, texts and research. The same rules hold as without them: you have run it, you can explain it, and the code is written for this engine, not pasted from a decompiler.

<!-- contributors: one <td> per person, GitHub login and what they did (code, testing, translation, research). Ask first. -->
<table>
<tr>
<td align="center"><a href="https://github.com/maluramichael"><img src="https://github.com/maluramichael.png?size=96" width="72" height="72" alt="maluramichael"><br><sub><b>maluramichael</b></sub></a><br><sub>code</sub></td>
<td align="center"><a href="docs/testing.md"><b>You?</b></a><br><sub>testing, code,<br>translation</sub></td>
</tr>
</table>

## More reverse engineering projects

| Project | Game | What it is |
|---|---|---|
| [re-evermore](https://github.com/maluramichael/re-evermore) | Secret of Evermore (SNES, 1995) | A new C++ engine that converts your own ROM once and then runs on its own data. |
| [secret-of-evermore-re](https://github.com/maluramichael/secret-of-evermore-re) | Secret of Evermore (SNES, 1995) | Reverse-engineering notes, labels and ROM extraction tools. |
| [re-sacredgold](https://github.com/maluramichael/re-sacredgold) | Sacred Gold (2004) | A from-scratch C++ engine that reads the original game data. |
| [re-silver](https://github.com/maluramichael/re-silver) | Silver (1999) | A from-scratch C++ engine that reads the original game data. |
| [re-nfsu](https://github.com/maluramichael/re-nfsu) | Need for Speed Underground (2003) | A from-scratch C++ engine that reads the original game data. |
| [re-stta](https://github.com/maluramichael/re-stta) | Starship Troopers: Terran Ascendancy (2000) | The game rebuilt function by function into a native executable. |
| [stta-community-patch](https://github.com/maluramichael/stta-community-patch) | Starship Troopers: Terran Ascendancy (2000) | Unofficial patch that restores missing menu texts and fixes the mouse and the startup crash. |
| [azeroth-survivors-re](https://github.com/maluramichael/azeroth-survivors-re) | World of Warcraft 1.12.1 | A survivors roguelite running on a from-scratch WoW 1.12.1 client engine (Rust + Bevy). |
| [dll-proxy-generator](https://github.com/maluramichael/dll-proxy-generator) | Any Windows game | A tool that creates a proxy DLL sitting between a game and the original DLL. |

## Legal

This repository contains no code from the original programs and no game files; the banner and the screenshots show artwork of the original game. Gruntz and its trademarks belong to their respective rights holders. This project is not affiliated with or endorsed by them.

Licensed under Apache-2.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE); please credit Michael Malura (malura.de) when you use this code. Built on [anvil](https://github.com/maluramichael/anvil). File formats and rules were worked out from the game data and from open projects, see [THIRD_PARTY.md](THIRD_PARTY.md).
