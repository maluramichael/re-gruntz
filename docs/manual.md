# Manual

re-gruntz is an unofficial fan-made engine for Gruntz. It brings no game files, you play with your own copy of the game.

You need Windows XP SP3 (32 bit) or newer and your own copy of Gruntz. Nothing else has to be installed. For [macOS](#macos) and [Linux](#linux) see below.

## Setup

1. Download `re-gruntz-setup.exe` from the [latest release](https://github.com/maluramichael/re-gruntz/releases/latest) (or the artifact of the latest build run) and start it.
2. Pick your Gruntz folder, the one with `GRUNTZ.REZ` and `GRUNTZ.VRZ`. The setup checks the game version (CD 1.00 and patch 1.01 are known).
3. It installs re-gruntz for your user only to `%LOCALAPPDATA%\Programs\re-gruntz` (or a folder you choose) without admin rights and adds a Start menu entry. Your Gruntz installation is not changed.

The setup is not signed, so Windows SmartScreen warns on the first start: "More info", then "Run anyway". Every release setup is checked statically for XP (x86, subsystem 5.1, only imports that XP SP3 has); it has not been run on XP hardware for every release. Details, also for a silent install: [installer.md](installer.md).

Without installing: unpack `re-gruntz-<version>-portable.zip` of the release anywhere you can write to, start `re-gruntz-launcher.exe` and pick your Gruntz folder.

## Launcher

The Start menu entry opens the launcher. There you pick the Gruntz folder and set the game, picture, sound and online options, then press Play.

![The launcher of re-gruntz](images/launcher.png)

Mods go into the folder `mods` beside the program. The page "Mods" lists them with their description: tick them, and sort them with the most important one at the top. [Making mods](modding.md) shows how to build one. Network games run without mods.

Every setting has a control, developer switches stay on the command line. Files and pages: [launcher.md](launcher.md).

## In the game

- The keys follow the original: pages of the side bar on A, S, D, F, G, groups on the digit keys, forts on H and Tab, map points on Space, the numeric keypad grabs items from the Grunt Machine.
- The arrow keys and the screen edge scroll.
- Battlez against computer players is under Single Player. When an enemy comes close to your fort, a warning appears and your warlord calls out.
- After a defeat a dialog names the reason and offers Replay Level or Quit (Statz in Battlez). After a win the booty screen takes up to three clicks: end the warpstone flight, area statistics (when the whole area is won), leave.
- More than eight levels in the `Custom` folder are paged with "More Levelz".
- F10 opens the menu with the settings and saved games. For testers: with "Cheats" ticked in the launcher (page Game), its tab Cheats jumps into any level.
- The window can be resized freely: the picture keeps its proportions and a larger or wider window shows more of the level (at least 640x480 pixels). Pixels are scaled by whole factors where that does not shrink the picture much. Around the 640x480 menus the free space shows a blurred, darkened copy of the menu, or plain black.
- Alt+Enter switches between window and fullscreen, the choice is kept in `gruntz.ini` next to the program.
- Ctrl+F11 shows the frame rate, and in a network game the latency: small, detailed, off. Level and corner are also in the F10 menu (tab Picture) and in the launcher (page Picture).
- In a level, a click into the game keeps the mouse inside it so scrolling at the edge works in a window too. Alt+Tab and the menus release it.

### Playing over the network

- MULTIPLAYER, HOST: type your name and click a map. Your game is in the list of open games until the match starts.
- MULTIPLAYER, JOIN: click a game in the list, or type the address of the host and press CONNECT.
- **Chat:** Enter opens a line, in the lobby and during the match. Type, Enter sends it to all players, Esc closes it. While the line is open your keys only type.
- **In the same home network** the host's game shows up in the list by itself, marked LAN, also with the lobby server off. No address and no router setting is needed. If Windows asks whether the game may use the network, allow it. On a Mac allow it under System Settings, Privacy & Security, Local Network; if it is on there and the game still says that macOS blocks it, quit and restart the app you started the game from.
- **Hosting over the internet:** forward TCP port 28800 (or the port you set in the launcher) to your computer in your router. Without it your game is in the list, but nobody can connect. Players who join have nothing to set up.
- The list comes from a small server that only shows who hosts, the match runs directly between the players. While you host, the server passes your internet address on to the games of players who open the list; the game does not show it. The launcher, page Online, has the server as a setting, `none` turns the online list off.
- **Anonymous match report**, off unless you tick it on the Online page: after a network game you host, a small record (players, minutes, ping, how it ended, version, system, no names or addresses) goes to that server, only to find problems. [Example and reason](module-netz.md#anonymous-match-report-gru-7184).

The full list of mouse actions, keys, tools and toys: [handbuch-steuerung.md](handbuch-steuerung.md) (German).

## Settings, saves and the log

`gruntz.ini` (all settings), `launcher.ini` (game folder and port), `progress.ini`, `savegame.txt` and `gruntz.log` lie beside the program (on macOS with `Gruntz.app`, in the game folder), so a copied folder keeps everything with it.

Versions up to 0.11.0 had a second settings file, `options.ini`. The first start of a newer version takes its values over into `gruntz.ini` and renames it to `options.ini.old`, which you can delete. An older version started after that begins with its default options.

If that folder cannot be written, for example under `Program Files` or on a read-only disk, they go to the user folder instead: `%APPDATA%\re-gruntz` on Windows, `~/Library/Application Support/re-gruntz` on macOS, `~/.config/re-gruntz` (or `$XDG_CONFIG_HOME/re-gruntz`) on Linux. Files that are already beside the program are read from there until the first change. Nothing is moved, and a file that is once in the user folder stays the one that counts.

If the game ends right after Play, the launcher says so and offers to open the log.

## macOS

re-gruntz also builds natively for macOS on Apple Silicon (clang and SDL2 through [anvil](https://github.com/maluramichael/anvil), no Wine or other compatibility layer). There is no download yet, you build it yourself:

1. `brew install cmake sdl2`, then `sh tools/build-mac.sh`.
2. Copy the data files of your installation (`GRUNTZ.REZ`, `GRUNTZ.VRZ`, `GRUNTZ.ZZZ`, `*.FNT`, `Gruntz.exe`, `MOVIEZ/`) to `~/Games/gruntz`, and `sh tools/build-mac.sh -i` installs the program beside them.
3. Start `gruntz`: without arguments it opens the main menu.

`sh tools/build-mac.sh -a` builds `Gruntz.app` with its own icon and SDL inside and puts it into `/Applications`. Details: [macos.md](macos.md).

## Linux

For x86_64 take `re-gruntz-linux-x86_64.tar.gz` of the [latest release](https://github.com/maluramichael/re-gruntz/releases/latest), unpack it, start `re-gruntz-launcher` and choose the folder of your installation. `README.txt` in it says more.

Or build it yourself:

1. Install cmake, a C++ compiler and SDL2 with its headers, then `sh tools/build-linux.sh`.
2. Copy the data files of your installation to `~/Games/gruntz` (the same as on macOS, spelled exactly like that), and `sh tools/build-linux.sh -i` installs the programs beside them.
3. Start `re-gruntz-launcher` and press Play.

Details: [linux.md](linux.md).
