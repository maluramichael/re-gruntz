> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** Probably all 36 levels. Our autopilot solves every one of them, but nobody has played them all by hand yet.
>
> **Testers and helpers wanted.** Do you remember how Gruntz played? Pick a level, play it next to the original and tell us what is off: the timing of tools and hazards, damage, enemies, or the texts and voices in your language. You need your copy of the game, no code. [How to help with testing](https://github.com/maluramichael/re-gruntz/blob/master/docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-gruntz).

re-gruntz now has a teleporter into every level for testers, and it handles damaged game files safely.

![The launcher with its new art](https://raw.githubusercontent.com/maluramichael/re-gruntz/v0.9.0/docs/images/launcher.png)

**For testers**
- Tick "Teleporter for testers" on the Workshop page of the launcher, press F10 in the game and open the tab Teleporter. It takes you into any level, also from within a level.
- Winning a level reached that way leaves your progress as it is.
- What to look at and how to report it: [Help us test](https://github.com/maluramichael/re-gruntz/blob/v0.9.0/docs/testing.md).

**Launcher**
- New art, composed from the pictures of the game.
- It remembers the size of its window.
- It comes up above other windows when it starts.

**Damaged files**
- Damaged game files, levels, films and saves no longer crash or hang the game or take all your memory.
- They are refused, and where the game cannot go on it says why. A damaged film just ends.

**Recording**
- `-showcase-nomusic` runs the autopilot window and its video without music. Effects and voices stay, films play silent.

**macOS and Linux (build it yourself, no download)**
- On macOS the launcher is now built along with the game.
- The code now builds on Linux with clang and plays music there. Linux is new, treat it as experimental.

You need your own copy of Gruntz. No game data is included. The setup is not signed, so Windows SmartScreen warns on the first start.

You can find all our games on [games.devnetik.de](https://games.devnetik.de).
