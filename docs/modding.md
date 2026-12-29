# Making mods

A mod is a folder. It can replace pictures, sounds and texts of the game, change its levels, bring new Battlez maps, and change how the game plays with a script in Lua. You need no compiler, and nothing in your game folder is ever changed.

Engine version: 0.10
Lua API version: 1

## Install and order

Put the folder of the mod into `mods/`, beside the program (for `Gruntz.app` on macOS beside the game data, usually `~/Games/gruntz`). "Install a mod (.zip)" in the launcher does it for you. Open the page **Mods** of the launcher, tick the mod and press Play. The upper mod wins when two bring the same file or text, or change the same spot of a level; the page lists these conflicts.

![The page Mods of the launcher](images/launcher-mods.png)

The launcher writes the order to `mods/load_order.txt`, one folder per line. You can edit the file by hand:

```
my-pictures
health-bars
# <folder>   switched off
```

- "Play with mods" on the same page (`load_mods` in `options.ini`) switches all of them off at once: the game as it is on the CD.
- Network games always run without mods, so that every player has the same game.
- Hidden runs, recordings, the autopilot and the showcase have no mods. For tests, `-mods <folder>` loads the mods of any folder that has a `load_order.txt`, also in a hidden run (but not in the showcase), and `-mods none` loads none.
- What was loaded, what was left out and why is in `gruntz.log`.
- Installing a new version of the engine or removing it leaves `mods/` alone.

## Files of a mod

```
mods/
  load_order.txt
  my-mod/
    mod.ini        name, version, script (optional)
    data/          files that replace or join those of the game
    levels/        changes to levels, written by the level editor
    texts.txt      texts of the game
    main.lua       the script named in mod.ini
```

### data/

The path below `data/` is the path in the archives of the game. `data/GAME/SOUNDZ/TREASURE.WAV` replaces the sound `GAME/SOUNDZ/TREASURE.WAV`. Upper and lower case do not matter. Programs that open REZ archives show these paths.

| What | Format |
|---|---|
| Pictures | `.PID` as in the game, or a `.PNG` with the name of the `.PID` it replaces |
| Sounds and voices | `.WAV` |
| Animations | `.ANI` |
| Whole levels | `.WWD`. To change a level of the game use `levels/` instead |
| Music | `.XMI` |

- A PNG has 8 bits per channel and is not interlaced. It is shown at the anchor of the picture it replaces, so keep its upper left corner in mind when the size changes. Team colours do not reach a PNG, use a PID for the pictures of Gruntz.
- A new `.WWD` in `data/GAME/BATTLEZ/` joins the list of Battlez maps.
- Fonts (`.FNT`) and movies lie outside of the archives, a mod cannot replace them.
- The numbers of tools, toys and enemies (damage, times) are in the engine, not in a file. A script can change health, tools, toys and items.

### levels/

The [level editor](editor.md) changes a level of the game and saves only the differences here, one text file per level. Several mods can change the same level, and nothing of the original is passed on with the mod. `gruntz -editor my-mod -level 5` starts it, `editor.md` describes the format.

### texts.txt

One text per line, `<number> = <text>`, saved as UTF-8. The number is the one in the string table of `Gruntz.exe`, any resource viewer shows it. `\n` starts a new line. The fonts of the game have the Latin letters only.

```
33068 = Time for a break
```

## mod.ini

```ini
[mod]
name = Health bars
version = 1.0
description = Shows the health of every Grunt.
min_engine = 0.10
script = main.lua
api = 1
```

| Key | Meaning |
|---|---|
| `name` | shown in the launcher and in saved games, without it the name of the folder |
| `version` | your version |
| `author` | you |
| `description` | one or two sentences for the launcher |
| `min_engine` | engine version the mod needs, an older engine leaves the whole mod out |
| `script` | the Lua file, leave it out for a mod without a script |
| `api` | Lua API version the script is written for, needed with `script` |

A mod with pictures or sounds alone needs no `mod.ini`.

## Scripts

Every mod has a Lua 5.4 of its own. The script is loaded anew each time a level starts. It registers functions for events:

```lua
engine.register_handler("on_pickup", function(id, item)
    if grunt.mine(id) and item == "COIN" then
        ui.notice("Coins: " .. game.coins(), 2000)
    end
end)
```

- `engine.random(m, n)` gives random numbers (in the place of `math.random`), `engine.log(...)` and `print(...)` write to `gruntz.log`, `engine.api` is the Lua API version.
- There is no access to files, programs, the network or the clock of the computer.
- An error, an endless loop (more than 2 million instructions per event) or more than 48 MB of memory stops this mod for the rest of the level. The reason is in the log, the game and the other mods go on.
- When several mods listen to an event, the lowest in the load order comes first and the top one last.

### Saved games

The engine saves the orders of the player and plays them again when a game is loaded. What a mod changes or orders is saved in the same way, so it is there after loading, even without the mod. The variables of the script are **not** saved: after loading, the script starts anew with `on_level_start(level, true)`, so read what you need from the game there. Going back to a checkpoint also gives `on_level_start(level, true)`, but the script and its variables go on.

A saved game only loads with the same changes from `levels/` it was played with. A mod that replaces whole levels or animations through `data/` can change how a saved game plays back: the game says so when the mods differ from those it was saved with.

## Events

| Event | When |
|---|---|
| `on_level_start(level, resumed)` | before the first step. `level` is the archive path, `resumed` is true after loading and after going back to a checkpoint |
| `on_level_end(result)` | once per start: `"won"`, `"lost"` or `"left"` |
| `on_tick(ms)` | every 100 ms of the level, `ms` is its time. What the mod drew before is gone |
| `on_key(name)` | a key was pressed: `A` to `Z`, `0` to `9`, `F1` to `F12`, `Num0` to `Num9`, `Space`, `Tab`, `Enter`, `Backspace`. The game still gets it, so take one it does not use, such as `B`, `E`, `J`, `K`, `L`, `N`, `O`, `Q`, `U`, `W` or `X` |
| `on_pickup(id, item)` | a Grunt picked something up |
| `on_tool_used(id, tool, x, y)` | a Grunt used its tool on a tile |
| `on_grunt_died(id, cause)` | a Grunt dies, `cause` is for example `SINK`, `HOLE` or `EXPLODE` |
| `on_checkpoint()` | a checkpoint was reached |

## Lua API

Positions are tiles, counted from 0 in the upper left corner of the level. `id` is the number of a Grunt, it stays the same for the whole level. Functions that read return `nil` when there is no such thing, functions that change something return whether it worked. A wrong type of argument is an error and stops the mod.

### game

| Function | Returns |
|---|---|
| `game.level()` | archive path of the level |
| `game.name()` | name of the level |
| `game.time()` | time of the level in milliseconds |
| `game.state()` | `"running"`, `"won"` or `"lost"` |
| `game.is_battle()` | true in Battlez |
| `game.coins()` | coins collected |
| `game.letters()` | letters of WARP collected |
| `game.width()` | width of the level |
| `game.height()` | height of the level |
| `game.tile(x, y)` | number of the tile, -1 outside |
| `game.item_at(x, y)` | item on the ground |
| `game.grunt_at(x, y)` | Grunt on the tile |
| `game.put_item(x, y, item)` | puts an item on the ground |

### grunt

| Function | Returns |
|---|---|
| `grunt.count()` | how many Gruntz there are, of all teams |
| `grunt.id(n)` | the n-th of them, from 1 |
| `grunt.team(id)` | team, 0 to 3. Enemies in Questz have one too |
| `grunt.mine(id)` | true for a Grunt of the player |
| `grunt.x(id)` | column |
| `grunt.y(id)` | row |
| `grunt.health(id)` | health, 20 is full |
| `grunt.stamina(id)` | stamina, 20 is full |
| `grunt.tool(id)` | tool |
| `grunt.toy(id)` | toy |
| `grunt.powerup(id)` | running powerup |
| `grunt.alive(id)` | false while it dies |
| `grunt.busy(id)` | true while it walks, works or plays |
| `grunt.set_health(id, health)` | sets the health, 1 to 20 |
| `grunt.give_tool(id, tool)` | gives a tool, `""` takes it away |
| `grunt.give_toy(id, toy, spell)` | gives a toy. `spell` is for the `SCROLL`: 1 freeze, 2 heal, 3 raise the dead, 4 make everyone play, 5 teleport, 6 rolling balls. In Battlez the spell is always random |

### player

Orders go to the selected Gruntz of the player, as if they were clicked.

| Function | Returns |
|---|---|
| `player.selected(n)` | the n-th selected Grunt, from 1 |
| `player.select(id, add)` | selects a Grunt, with `add` as well as the others |
| `player.move(x, y)` | walk there |
| `player.use(x, y)` | use the tool there, or attack |
| `player.toy(x, y)` | use the toy there |
| `player.stop()` | stop |
| `player.center(x, y)` | moves the picture there |

### ui

Pixels count from the upper left corner of the play field. What you draw stays until the next `on_tick`, so draw there. Colours are numbers such as `0xFF8000`, they can be left out. At most 256 drawings per mod.

| Function | Effect |
|---|---|
| `ui.text(x, y, text, color)` | a line of text |
| `ui.rect(x, y, width, height, color)` | a filled rectangle |
| `ui.grunt_text(id, text, color)` | a text over a Grunt |
| `ui.grunt_bar(id, value, full, color)` | a bar over a Grunt |
| `ui.notice(text, ms)` | the message at the top of the play field, 5 seconds if `ms` is left out |
| `ui.width()` | width of the play field |
| `ui.height()` | height of the play field |

## Items

The names for `game.put_item`, `grunt.give_tool` and `grunt.give_toy`, and those the events use.

- Tools: `BOMB`, `BOOMERANG`, `BRICK`, `CLUB`, `GAUNTLETZ`, `GLOVEZ`, `GOOBER`, `GRAVITYBOOTZ`, `GUNHAT`, `NERFGUN`, `ROCK`, `SHIELD`, `SHOVEL`, `SPRING`, `SPY`, `SWORD`, `TIMEBOMB`, `TOOB`, `WAND`, `WELDER`, `WINGZ`
- Toys: `BABYWALKER`, `BEACHBALL`, `BIGWHEEL`, `GOKART`, `JACKINTHEBOX`, `JUMPROPE`, `POGOSTICK`, `SCROLL`, `SQUEAKTOY`, `YOYO`
- Powerups: `GHOST`, `SUPERSPEED`, `INVULNERABILITY`, `CONVERSION`, `DEATHTOUCH`, `ROIDZ`, `REACTIVEARMOR`
- Curses: `BLACKSCREEN`, `MINICAM`, `RANDOMCOLORZ`, `SCREENSHAKE`
- Others: `COIN`, `MEGAPHONEZ`, `HEALTH1`, `HEALTH2`, `HEALTH3`, `STOPWATCH`, `TOYBOX`, `SECRETW`, `SECRETA`, `SECRETR`, `SECRETP`

The warpstone belongs to its level and cannot be given.

## Examples

- [health-bars](examples/health-bars): a script that draws, reads keys and shows a message.
- [own-texts](examples/own-texts): another text, no script.

Copy one of the folders into `mods/` and change it.

## What stays the same

Within one Lua API version, functions, events and arguments are only added, never removed or changed. A break raises the version, and a script for a newer version is left out instead of failing. `min_engine` names the engine version in which something you use was added. `tests/test_mods_interface.cpp` holds this page against the engine.
