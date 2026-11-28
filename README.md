# Slamtilt Reborn

**Mean Machines · The Pirate · Ace of Space · Night of the Demon**

The four classic Slam Tilt pinball tables, running the original game code, on today's computers. With a new demo-style menu, highscores, options and controller support.

You need your own original game files. The downloads contain none.

![Main menu](docs/screenshots/main-menu.png)

## Download

[Version 1.5 downloads](https://github.com/Baulehrer/slamtilt-reborn/releases/tag/v1.5)

| Download | How to start |
| --- | --- |
| Windows installer | Run `setup.exe`. |
| Windows portable ZIP | Unzip, run `bin/slamtilt.exe`. |
| Linux AppImage | Make it executable and start it. |
| Linux TAR.XZ | Unpack, run `./slamtilt-reborn`. |
| Browser (single HTML file) | Open it in Chrome, Edge, Vivaldi or Brave. |
| Linux ARM64 preview | For Raspberry Pi and Batocera. Unpack, run `./slamtilt-reborn`. |

Windows may warn because the files are not signed.

## Your game files

Start the game and choose **Import Data** (or press **F2**).

- **PC version:** the `DAT` folder with `MAIN.DAT` and the table files (`MEAN.DAT`, `PIRATE.DAT`, `SPACE.DAT`, `DEMON.DAT`).
- **Amiga version:** the five disk images (ADF) of the retail release v1.224. [Supported disks](docs/amiga-adf-import.md)

Your files stay on your computer.

## Controls

| Key | Action |
| --- | --- |
| Left / Right Shift | Flippers |
| Enter | Launch ball |
| Alt / Space | Nudge |
| F1 | New game |
| Esc | Options |

Gamepads work in the menu and on all tables. [Controller guide](docs/controllers.md)

| Mean Machines | The Pirate |
| --- | --- |
| ![Mean Machines](docs/screenshots/mean-machines.png) | ![The Pirate](docs/screenshots/the-pirate.png) |
| **Ace of Space** | **Night of the Demon** |
| ![Ace of Space](docs/screenshots/ace-of-space.png) | ![Night of the Demon](docs/screenshots/night-of-the-demon.png) |

![Options](docs/screenshots/options-menu.png)

## What's new in 1.5

- New name and a new main menu in classic Amiga demo style.
- Mean Machines now also runs the original game code, including the car race minigame.
- Highscore hall, table info, attract mode, English and German menus.
- Many fixes and faster rendering.

[Full changelog](CHANGELOG.md) · [Build from source](docs/building.md)
