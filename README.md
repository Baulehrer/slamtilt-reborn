# Slamtilt Reborn

The four pinball tables of *Slam Tilt* (1996), on the computers of today: Mean Machines, The Pirate, Ace of Space and Night
of the Demon. The rules and the ball follow the original program exactly.

![Start menu](docs/screenshots/start-menu.png)

| | |
|---|---|
| ![Mean Machines](docs/screenshots/game-1.png) | ![The Pirate](docs/screenshots/game-2.png) |
| ![Ace of Space](docs/screenshots/game-3.png) | ![Night of the Demon](docs/screenshots/game-4.png) |
| ![The menu in the game](docs/screenshots/game-menu.png) |  |

## Features

- All four tables with their rules, minigames, animations, music and highscores, for one to eight players.
- Start menu and a menu in the running game, with keyboard, mouse or gamepad, in English and German.
- Five looks: Original, Retro, Retro Plus (a curved television), Enhanced and Enhanced Plus, always at the full
  resolution of your screen.
- Original 4:3, whole pixels, or widescreen 16:9 with table and display side by side.
- The table scrolls with the ball as in the original, or is shown as a whole. Smooth motion for fast screens.
- Plays the data of the PC version and of the Amiga version.
- For [arcade cabinets](packaging/batocera/CABINET.md): upright screen and a separate display.

## Download

All packages are on the [releases page](../../releases).

| System | Package |
|---|---|
| Windows 10 or newer | `windows-x86_64-setup.exe` (installer) or `windows-x86_64-portable.zip` |
| Linux | `linux-x86_64.AppImage`: make it executable and start it, or `linux-x86_64.tar.xz` |
| Linux on ARM64, for example Raspberry Pi | `linux-arm64.AppImage` or `linux-arm64.tar.xz` |
| macOS 11 or newer | `macos-preview.zip`: a preview, so far only tested on the virtual Macs of GitHub |
| Browser | `web.html`: one file for a current Firefox, Chrome or Edge |

The programs are not signed, so Windows and macOS warn about them. On Windows choose **More info**, then **Run anyway**;
on macOS allow the program under **System Settings → Privacy & Security**.

The browser version needs no installation and no server: open the file and play. Settings, saved games and imported files
stay in your browser, nothing is uploaded.

## Your game files

Original game data is **not included**. You need one of these:

- **PC version:** the CD or an image of it (ISO, BIN/CUE), an archive (ZIP, 7z, RAR), or `MAIN.DAT` and the files of the
  tables.
- **Amiga version (1.224):** the five disks as ADF or DMS files, also in a ZIP, or an installed copy for hard disk or
  WHDLoad.

Click **Game files** in the start menu or drop the files on the window. The import tells you for every table whether it
worked. Your files are never changed. [List of tested releases](docs/supported-media.md)

## Controls

| | Keyboard | Gamepad |
|---|---|---|
| Left, right flipper | Left, right Shift | LB, RB |
| Launch the ball, new game | Enter | A or RT |
| Nudge left, right, up | Left Alt, right Alt, Space | D-pad or left stick, B |
| Specials of a table | Left, right Ctrl | X, Y |
| New game or more players | F1–F8 |  |
| Menu | Esc | Start |
| Next look, fullscreen | F10, F11 | |

Everything can be changed in the menu under **Controls**. [More about the controls](docs/controllers.md)

## Build it yourself

You need CMake 3.25, Python 3 and a compiler for C++20.

```sh
cmake -B build/static -DREBORN_STATIC=ON
cmake --build build/static --parallel --target slamtilt-reborn
build/static/slamtilt-reborn
```

More in [docs/BUILDING.md](docs/BUILDING.md).

## Licence

The port's own code is under the [MIT licence](LICENSE). The rules of the tables in `build/generated` were made from the
original program. They, the original game and the pictures of it in the screenshots belong to their owners and are not
covered by the licence. Libraries keep their own free licences, see [LICENSES](LICENSES).

## More Reborn ports

[Enemy Reborn](https://github.com/Baulehrer/enemy-reborn) ·
[Hillsea Lido Reborn](https://github.com/Baulehrer/hillsea-lido-reborn) ·
[Pinkie Reborn](https://github.com/Baulehrer/pinkie-reborn) ·
[Universal Warrior Reborn](https://github.com/Baulehrer/universal-warrior-reborn) ·
[Reborn Kit](https://github.com/Baulehrer/reborn-kit)
