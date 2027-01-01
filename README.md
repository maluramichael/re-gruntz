<div align="center">

<img src="docs/images/banner.jpg" alt="Gruntz, unofficial fan-made engine written in C++" width="100%">

# re-gruntz

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-gruntz)
[![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-gruntz)
[![Join the Discord](https://malura.de/assets/badge/discord.svg)](https://malura.de/go/discord?ref=re-gruntz)
<!-- links:end -->
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
[![Listed on Decomp Buddy](https://decompbuddy.com/badge.svg)](https://decompbuddy.com/games/gruntz-re-gruntz-pc-windows)
[![Listed on PlayPorted](https://playported.com/badge.svg)](https://playported.com/ports/3489-gruntz/)

**An unofficial fan-made engine for Gruntz (1999), open source and written from scratch in C++.**

Built by fans of the game, with no connection to the original developers or publishers.

Little clay creatures, tools, toys and traps, 32 levels and a battle for the goo.<br>
Bring your own copy of the game, the engine does the rest.

**[Download](https://github.com/maluramichael/re-gruntz/releases/latest)** · [Manual](docs/manual.md) · [Help test](docs/testing.md) · [Build it](docs/building.md) · [Progress](docs/progress.md) · [Roadmap](https://github.com/maluramichael/re-games) · [All our games](https://games.devnetik.de)

</div>

> [!NOTE]
> **This is an unofficial fan project.** It is not affiliated with or endorsed by the original developers or publishers. All game names and trademarks belong to their owners.
>
> The engine is new C++ code, written from scratch. This repository contains no game files: the engine reads your own copy of the game.

> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** Probably all 36 levels. Our autopilot solves every one of them, but nobody has played them all by hand yet.
>
> **Testers and helpers wanted.** Do you remember how Gruntz played? Pick a level, play it next to the original and tell us what is off: the timing of tools and hazards, damage, enemies, or the texts and voices in your language. You need your copy of the game, no code. [How to help with testing](docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-gruntz).

## What you get

- **The whole campaign**: four training levels and 32 levels in eight areas.
- **Battlez and multiplayer**: matches against computer players and over the network, with a list of open games to join, and custom levels from your `Custom` folder, Battlez maps also for network games.
- **The original feel**: start screens, sounds and first walks are compared level by level with the running original.
- **Anonymous match report, off by default**: only if you tick it in the launcher, the host of a network game sends players, minutes, ping, how it ended, version and system, no names or addresses, only to find problems ([example and reason](docs/module-netz.md#anonymous-match-report-gru-7184)).
- **Modern screens**: freely resizable window, fullscreen, more of the level on larger windows, sharp pixels.
- **Mods**: replace pictures, sounds and texts, change levels in the [level editor](docs/editor.md), or change the game with Lua scripts. Tick and sort them in the launcher ([how to make one](docs/modding.md)).
- **A launcher** with a control for every setting. No admin rights needed.
- **Windows XP and later**, and it builds natively for macOS on Apple Silicon and for Linux, launcher included.

## Status

<!-- status:start -->
**160 of 160 known features tested.** As of 29 Dec 2026, details in [docs/progress.md](docs/progress.md).

<p align="center">
<picture>
<source media="(prefers-color-scheme: dark)" srcset="docs/progress-dark.svg">
<img src="docs/progress.svg" alt="160 of 160 known features tested" width="100%">
</picture>
</p>
<!-- status:end -->

Take these numbers with a grain of salt. "Known" is our own list of what the game can do, and we have surely missed things. "Tested" means an automated test passes, not that it feels like the original. Found something that is not on the list? Tell us.

Still missing: a test on a real Windows XP machine for every release. The setup only knows game versions 1.00 (CD) and 1.01 (patch). There is no download for macOS yet, you build it yourself.

## Your ideas wanted

This is our own engine, so we can build whatever we want. Tell us what you would love to see, on [Discord](https://malura.de/go/discord?ref=re-gruntz) or as an [issue](https://github.com/maluramichael/re-gruntz/issues/new/choose). No idea is too weird.

The goal: as close to the original as we can get, with cool extras you can switch on if you like, and everything open to extend. What we are aiming for:

- **More for mods**: tell us what your mod needs and cannot do yet.
- **Modern systems**: today's screens, controls and hardware.
- **Quality of life**: the small things you always missed back then.
- **Runs everywhere**: from Windows XP up to current Windows, plus Linux and macOS.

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

No installer wanted? Unpack the `portable.zip` of the release instead and pick your Gruntz folder in its launcher.

The setup is not signed, so Windows SmartScreen warns: "More info", then "Run anyway". Everything else is in the [manual](docs/manual.md).

### What you need

- **Windows**: 64 bit Windows 10 and Windows 11 work, and so does Windows XP.
- **Linux** (x86_64): take the `.tar.gz` of the [latest release](https://github.com/maluramichael/re-gruntz/releases/latest), or [build it yourself](docs/linux.md).
- **macOS** (Apple Silicon): no download yet, [build it yourself](docs/macos.md).
- **The game**: your own copy, version 1.00 (CD) or 1.01 (patch).
- **If something fails**: `gruntz.log` lies beside the program (on macOS with `Gruntz.app`, in the game folder; if that folder cannot be written, in the [user folder](docs/manual.md#settings-saves-and-the-log)). Its first lines say which version and system you have, the last `step:` line where the start stopped. Send it with the [issue form](https://github.com/maluramichael/re-gruntz/issues/new/choose) or on [Discord](https://malura.de/go/discord?ref=re-gruntz).

## Documentation

| Document | What is in it |
|---|---|
| [Manual](docs/manual.md) | setup, launcher, keys, macOS, Linux |
| [Making mods](docs/modding.md) | folders, files, Lua events and functions |
| [Building](docs/building.md) | tools, command line, tests, folders |
| [Architecture](docs/architecture.md) | how the engine is built |
| [Installer](docs/installer.md), [macOS](docs/macos.md), [Linux](docs/linux.md) | setup and release, the Mac and the Linux build |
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

## More games

Gruntz is one of the classics we write fan engines for. You can find all of them on [games.devnetik.de](https://games.devnetik.de). The [roadmap](https://github.com/maluramichael/re-games) shows what works in which game and what is planned.

## Legal

This repository contains no code from the original programs and no game files; the banner and the screenshots show artwork of the original game. Gruntz and its trademarks belong to their respective rights holders. This project is not affiliated with or endorsed by them.

Licensed under Apache-2.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE); please credit Michael Malura (malura.de) when you use this code. Built on [anvil](https://github.com/maluramichael/anvil). File formats and rules were worked out from the game data and from open projects, see [THIRD_PARTY.md](THIRD_PARTY.md).
