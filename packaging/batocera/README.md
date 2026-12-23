# Batocera

For a 64-bit Batocera on a PC or a Raspberry Pi 4 or 5. This is a preview for the Raspberry Pi: the program runs in an
emulated ARM system, but nobody has tested it on the board yet.

1. Extract `Slamtilt-Reborn-linux-x86_64.tar.xz` or `Slamtilt-Reborn-linux-arm64.tar.xz` and rename the folder to
   `/userdata/system/slamtilt-reborn`.
2. Copy `Slamtilt-Reborn.sh` to `/userdata/roms/ports/` and make it executable.
3. Put your original files into `/userdata/roms/ports/slamtilt-data`: `MAIN.DAT` and the files of the tables, or the
   five disks of the Amiga version 1.224.
4. Refresh the list of games and start Slamtilt from the Ports.

The first start imports the files. Settings and scores are in `/userdata/saves/SlamTiltNative/SlamTilt`. To import
again, start once with `SLAMTILT_REIMPORT=1`. Mappings for unusual gamepads belong into `gamecontrollerdb.txt` in the
folder of the program.

`CABINET.md` describes a pinball cabinet with a second screen for the display.
