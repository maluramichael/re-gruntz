> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** Probably all 36 levels. Our autopilot solves every one of them, but nobody has played them all by hand yet.
>
> **Testers and helpers wanted.** Do you remember how Gruntz played? Pick a level, play it next to the original and tell us what is off: the timing of tools and hazards, damage, enemies, or the texts and voices in your language. You need your copy of the game, no code. [How to help with testing](https://github.com/maluramichael/re-gruntz/blob/master/docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-gruntz).

Gruntz 0.10.0 brings a Linux download, a portable zip for Windows, mods with a level editor, and network games you can find without typing an address.

![The launcher](https://raw.githubusercontent.com/maluramichael/re-gruntz/v0.10.0/docs/images/launcher.png)

**Downloads**
- `re-gruntz-setup.exe`: the installer for Windows XP and later.
- `re-gruntz-0.10.0-portable.zip`: Windows without an installer. Unpack it, start `re-gruntz-launcher.exe`, choose your Gruntz folder.
- `re-gruntz-linux-x86_64.tar.gz`: new. Unpack it, start `re-gruntz-launcher`, choose your Gruntz folder. Needs glibc 2.28 or newer (Debian 10, Ubuntu 20.04, Fedora 29, SteamOS 3 or later).

**Mods**
- Folders in `mods` beside the program replace pictures, sounds and texts, change levels, or change the game with Lua scripts. Tick and sort them on the page Mods of the launcher. [How to make a mod](https://github.com/maluramichael/re-gruntz/blob/v0.10.0/docs/modding.md).
- A [level editor](https://github.com/maluramichael/re-gruntz/blob/v0.10.0/docs/editor.md): start `gruntz -editor my-mod -level 5`, change tiles and values, save the difference as a mod.
- Network games run without mods.

**Network games**
- Everybody in a match needs 0.10.0, it does not play with 0.9.0.
- Open games show up in a list, games in your home network without any address.
- The host can pick a level from the `Custom` folder.
- The game remembers your player name.
- Ctrl+F11 shows the frame rate and the latency.
- An anonymous match report can help us find problems. It is off unless you tick it on the Online page.
- On a Mac the game says when macOS blocks the home network.

**Launcher**
- The pages were reorganised. The teleporter for testers is now "Cheats" on the page Game, then F10 in the game, tab Teleporter.
- The launcher also runs on Linux.

**Fixes and small things**
- The F10 menu sits on the playfield and no longer covers the side bar.
- Battlez: a full goo well of any team starts cooking when an oven gets free.
- Battlez: a saved match comes back with the opponents it was saved with.
- A missing game file is now named.
- `gruntz.log` starts with your version and system, please send it with a bug report.
- The menu background draws about four times faster.
- The window has the Gruntz icon.

You need your own copy of Gruntz. No game data is included. The setup is not signed, so Windows SmartScreen warns on the first start.

You can find all our games on [games.devnetik.de](https://games.devnetik.de).
