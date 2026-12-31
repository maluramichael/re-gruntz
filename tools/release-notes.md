> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** Probably all 36 levels. Our autopilot solves every one of them, but nobody has played them all by hand yet.
>
> **Testers and helpers wanted.** Do you remember how Gruntz played? Pick a level, play it next to the original and tell us what is off: the timing of tools and hazards, damage, enemies, or the texts and voices in your language. You need your copy of the game, no code. [How to help with testing](https://github.com/maluramichael/re-gruntz/blob/master/docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-gruntz).

Gruntz 0.12.0 is for level builders and for tidier installs: paint your own tiles and gruntz in the level editor, one settings file, and it works when the program folder is read-only.

![The level editor with a bridge switch selected](https://raw.githubusercontent.com/maluramichael/re-gruntz/v0.12.0/docs/images/editor.jpg)

## New since 0.11.0

**Downloads**
- `re-gruntz-setup.exe`: the installer for Windows XP and later.
- `re-gruntz-0.12.0-portable.zip`: Windows without an installer. Unpack it, start `re-gruntz-launcher.exe`, choose your Gruntz folder.
- `re-gruntz-linux-x86_64.tar.gz`: Linux. Unpack it, start `re-gruntz-launcher`, choose your Gruntz folder. Needs glibc 2.28 or newer (Debian 10, Ubuntu 20.04, Fedora 29, SteamOS 3 or later).

**Level editor** ([how to use it](https://github.com/maluramichael/re-gruntz/blob/master/docs/editor.md))
- Paint tiles, place tools, toys, items and dangers, and add your own gruntz and enemies from palettes.
- Connect a switch with its bridge or pyramid by clicking. Start it with `re-gruntz.exe -editor my-mod -level 5`.

**Settings, folders and the installer**
- All settings are now in one file, `gruntz.ini`. The first start takes over your old `options.ini` and renames it to `options.ini.old`. An older version started after that begins with its default options.
- If the program folder cannot be written (for example under `Program Files`), settings, saves and the log go to your user folder. If the game ends right after Play, the launcher offers to open the log.
- Folder names with any letters work, also letters outside the code page of your Windows.
- The setup lets you choose where to install.

**Small things**
- The F10 menu has the tabs Game, Picture, Sound, Controls, Saves and Cheats. The teleporter for testers is on Cheats.
- A film file that is cut short is now skipped as a whole.
- Under the hood, window, sound and films now run on code we share with our other games. If something looks or sounds different, please tell us.
- Rolling balls, kitchen slime and knockback were measured against the original: they take the same time.

Everybody in a network match should use the same version.

You need your own copy of Gruntz. No game data is included. The setup is not signed, so Windows SmartScreen warns on the first start.

You can find all our games on [games.devnetik.de](https://games.devnetik.de).
