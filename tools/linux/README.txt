re-gruntz for Linux

A new engine for Gruntz (Monolith Productions, 1999). It brings no game files: you need the folder of your own
installation (with GRUNTZ.REZ, GRUNTZ.VRZ, GRUNTZ.ZZZ and the *.FNT files).

1. Unpack the archive to a folder you may write to, for example ~/Games/re-gruntz.
   Settings, save games and logs are kept there, beside the programs.
2. Copy the folder of your installed game to this computer. The names of the files have to be spelled as above,
   in capitals: Linux tells upper from lower case. The game's files are only read.
3. Start ./re-gruntz-launcher, choose that folder and press Play.

Without the launcher:  ./gruntz -data ~/Games/Gruntz

Needed: a 64-bit system with glibc 2.28 or newer (Debian 10, Ubuntu 20.04, Fedora 29, SteamOS 3 or later) and
X11 or Wayland. Take the archive for your processor: x86_64 for PCs, aarch64 for ARM. SDL2 is built into the
programs. The button that opens a folder dialog uses zenity or kdialog; without them type or paste the path.

The music plays through TimGM6mb.sf2, which has to stay beside gruntz.

An update: unpack the new archive over the old folder. Your settings and save games stay.

Manual, source and bug reports: https://github.com/maluramichael/re-gruntz
Licences: LICENSE, NOTICE, THIRD_PARTY.md, SDL2-LICENSE.txt, OFL-Archivo.txt (font of the launcher) and
TimGM6mb-LICENSE.txt (SoundFont, GPL-2).
