# Third-party knowledge and notices

re-gruntz contains no code from the original game executable and ships no game data. File formats and game rules were worked out from the game's own data files and from the open projects below. Each source file names the place it relied on.

## anvil

The shared engine code (logging, timeline, background mode, settings menu, lobby server core, the launcher) comes from [anvil](https://github.com/maluramichael/anvil) (Apache-2.0, same author), fetched by CMake on a fixed tag (`FetchContent_Declare(anvil ...)` in `CMakeLists.txt`). The macOS build links [SDL2](https://www.libsdl.org/) (zlib license) through anvil::sdl and uses the Apple system frameworks AudioToolbox and CoreAudio; nothing of that is part of the Windows build. The Linux archive has SDL2 built into the programs, with its license in `SDL2-LICENSE.txt`. `Gruntz.app` (`tools/make-app-mac.sh`) contains copies of sdl2-compat and SDL3 from Homebrew (both zlib license), their license texts are in `Contents/Resources/licenses`.

## TinySoundFont and TimGM6mb (Linux only)

Linux has no synthesizer of the system, so the Linux build fetches one and its sounds (`cmake/LinuxMusic.cmake`, pinned by checksum). Neither is part of this repository, of the Windows build or of the macOS build.

- [TinySoundFont](https://github.com/schellingb/TinySoundFont) (MIT, Copyright (C) 2017-2025 Bernhard Schelling), one header compiled into the Linux programs. Its license text is below.
- `TimGM6mb.sf2` (GPL-2, Copyright 2004 Tim Brechbill, 2010 David Bolton), a General MIDI SoundFont, from the Debian package [timgm6mb-soundfont](https://tracker.debian.org/pkg/timgm6mb-soundfont). The build puts it next to the program, which reads it as a data file. Whoever passes on a Linux build together with this file has to follow the GPL-2 for the file. The Linux archive (`tools/linux_package.py`) therefore carries the file unchanged, with the licence and its source in `TimGM6mb-LICENSE.txt` ([tools/linux/TimGM6mb-LICENSE.txt](tools/linux/TimGM6mb-LICENSE.txt)).

License of TinySoundFont:

```
Copyright (C) 2017-2025 Bernhard Schelling
Based on SFZero, Copyright (C) 2012 Steve Folta (https://github.com/stevefolta/SFZero)

Permission is hereby granted, free of charge, to any person obtaining a copy of this
software and associated documentation files (the "Software"), to deal in the Software
without restriction, including without limitation the rights to use, copy, modify, merge,
publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons
to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR
PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.
```

## Archivo and stb_truetype

`re-gruntz-launcher.exe` comes from anvil's `launcher_ui`. It embeds the [Archivo](https://github.com/Omnibus-Type/Archivo) fonts (SIL Open Font License 1.1, the setup and the Linux archive carry the license text as `OFL-Archivo.txt`) and draws them with [stb_truetype](https://github.com/nothings/stb) (public domain).

## Lua

The scripts of mods ([docs/modding.md](docs/modding.md)) run in [Lua](https://www.lua.org/) 5.4, built into the engine from the copy in anvil (`third_party/lua`). Licensed under MIT:

```
Copyright (C) 1994-2026 Lua.org, PUC-Rio.

Permission is hereby granted, free of charge, to any person obtaining
a copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sublicense, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

## Dizgruntled

<https://github.com/Dizgruntled/Dizgruntled>, an open-source TypeScript remake of Gruntz. Its tile tables, tile toggle rules, grunt values, level names, sound and voice tables served as the reference for the C++ tables in `engine/game/`, `engine/audio/sound_table.*`, `engine/anim/` and `engine/frontend/`. Licensed under MIT:

```
MIT License

Copyright (c) 2022 Dizgruntled

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## gruntz-unityverse

<https://github.com/n1ght4ngel19/gruntz-unityverse>, a Unity remake of Gruntz (MIT, Copyright (c) 2022 Hadházi Levente). Read as a second opinion on game rules and menu layout; no code or assets taken.

## OpenClaw libwap

<https://github.com/pjasicek/OpenClaw>, a Captain Claw reimplementation (GPL-3.0). Captain Claw uses the same WAP32 engine as Gruntz. Only format knowledge (field layout of REZ, WWD, PID, ANI, PAL, XMI) was used, written down in our own words and verified against the Gruntz archives; no code was copied.

## tomalla5120x/gruntz

<https://github.com/tomalla5120x/gruntz>, a source reconstruction of the original executable. Read for background only (engine history, libraries used); nothing was taken from it.

## Format descriptions

- Deflate and zlib: RFC 1951 and RFC 1950.
- PCX: the public ZSoft format description.
- XMI (Miles Extended MIDI): public descriptions as cited in `docs/module-audio.md`.

Gruntz is a trademark of its respective owners. You need an original copy of the game to use this engine.
