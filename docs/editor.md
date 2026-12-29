# Level editor and level mods

The editor changes the original levels and saves what is different as a mod. It never writes data of the original game: a mod holds only the tiles and values you changed, so you can pass it on. Your own copy of the game stays untouched.

![The editor with a selected grunt](images/editor.jpg)

## Start

```
gruntz -editor my-mod -level 5
```

`-editor` takes the name of the mod (letters, digits, `-` and `_`, without a name `my-mod`), `-level` a number or a path in the archive like `GAME/BATTLEZ/FANTASY ISLANDZ`. A mod that already changes this level is continued. There is no control for it in the launcher, it is a tool for people who build mods. It always shows the level of the original game with the changes of this one mod, files that other mods replace do not count. What else a mod can hold is in [modding.md](modding.md).

| Input | |
|---|---|
| Left click | select the object there, again on the same spot: the next one below it. Without an object: the tile |
| Right click | select the tile |
| Arrow keys | scroll |
| Click on a value at the right | edit it. Enter takes it, Tab takes it and goes on to the next, Esc drops it |
| Mouse wheel | scroll the list of values |
| Delete | remove the selected object |
| Ctrl+Z, Ctrl+Y | undo, redo |
| Ctrl+S | save |
| Esc | leave, with unsaved changes after a second Esc |

Orange boxes are objects the game does not draw: triggers, switches, way points, starting points. Green values differ from the original. The names of the values are those of the WWD format as [engine/assets/world.h](../engine/assets/world.h) reads it. What a value means depends on the object, see [module-game.md](module-game.md).

The game is not running in the editor. To try a change, save and start the game normally: a new mod is switched on at once, unless mods as a whole are switched off on the page Mods of the [launcher](launcher.md).

## Files

```
mods/
  load_order.txt              one mod per line, the top one wins, "# my-mod" is switched off
  my-mod/
    mod.ini                   [mod] name, version, author, description
    levels/
      AREA1_WORLDZ_LEVEL1.diff
```

The folder `mods` lies beside the program, `-mods <folder>` names another one. A level file is plain text:

```
re-gruntz level diff 1
level AREA1/WORLDZ/LEVEL1.WWD
original c26a7f7b
tile 20 15 = 45
object 1 x = 628
object 123#2 smarts = 1
remove 77
add 1000000
object 1000000 logic = InGameIcon
```

| Line | |
|---|---|
| `original` | checksum of the level the changes were made for. Another one is only noted in `gruntz.log` |
| `tile x y = number` | tile of the main plane, -1 is empty |
| `object id value = ...` | one value of an object |
| `remove id`, `add id` | object removed, or new. New ids start at 1000000, those of the original end at 36097 |

Ids are not unique in the original: 46 of the 61 levels use some of them for up to four objects. `123#2` is the second object with the id 123 in the order of the file.

Several mods can change the same level. Where they change the same tile or value, the one further up in `load_order.txt` wins. New objects of all mods are kept. The launcher lists such levels as a conflict. A file with a mistake is left out as a whole and named with its line in `gruntz.log`.

## Where mods do not count

- **Network games** always use the original level, because all players have to calculate the same.
- **Hidden runs** (`-script`, `-shot`, `-headless`, `-background`), `-record`, `-replay`, `-solve` and `-showcase` play the original. `-mods` switches the mods on again, except in the showcase, which never uses any.
- **Saved games** replay your commands, so they only load with the same changes in the level. With other mods "Load Game" does nothing and the reason stands in `gruntz.log`.

## In the code

| | |
|---|---|
| `engine/mods/object_fields.*` | the values of an object by name, for the diff and the inspector |
| `engine/mods/level_diff.*` | read, write, merge and apply a diff |
| `engine/mods/level_files.*` | the files of the diffs in the folder of a mod |
| `engine/mods/mod_set.*` | folders, `load_order.txt`, `mod.ini`, all mods together |
| `engine/editor/level_document.*` | original, diff, undo and redo. Every change goes through it |
| `engine/editor/inspector.*`, `level_editor.*` | the panel, and mouse, keys and picture of the editor |
| `app/editor.cpp` | window, and hidden runs with `-script` (`ckey 83` is Ctrl+S) |

Tests: `tests/test_mods.cpp`, `tests/test_editor.cpp`.
