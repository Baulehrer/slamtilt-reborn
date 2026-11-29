# Slamtilt Reborn

**Mean Machines · The Pirate · Ace of Space · Night of the Demon**

The four classic Slam Tilt pinball tables, running the original game code, on today's computers. With a menu in the spirit of the original, highscores, options and controller support.

You need your own original game files. The downloads contain none.

![Main menu: choose one of the four tables](docs/screenshots/main-menu.png)

## Download

[Version 1.8.1 downloads](https://github.com/Baulehrer/slamtilt-reborn/releases/tag/v1.8.1)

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

Start the game and choose **Import** (or press **F2**). Select your CD image, an archive, the disk images or a folder – or drop them onto the window. The import tells you for every table whether it worked.

- **PC version:** the game CD or a CD image (ISO, BIN/CUE), an archive (ZIP, 7z, RAR), or simply `MAIN.DAT` and the table files.
- **Amiga version (v1.224):** the five game disks as ADF or DMS (also inside a ZIP), or a WHDLoad / hard-disk install.

[Supported releases](docs/supported-media.md). Your files stay on your computer.

## Controls

| Key | Action |
| --- | --- |
| Left / Right Shift | Flippers |
| Enter | Launch ball |
| Alt / Space | Nudge |
| F1 | New game |
| Esc | Options (in a table) |
| F10 | Back to the main menu |

In the main menu: arrow keys select a table, **Enter** starts it, **O** opens the options, **F2** imports your files.

Gamepads work in the menu and on all tables. [Controller guide](docs/controllers.md)

| Mean Machines | The Pirate |
| --- | --- |
| ![Mean Machines](docs/screenshots/mean-machines.png) | ![The Pirate](docs/screenshots/the-pirate.png) |
| **Ace of Space** | **Night of the Demon** |
| ![Ace of Space](docs/screenshots/ace-of-space.png) | ![Night of the Demon](docs/screenshots/night-of-the-demon.png) |

## Options

Display, visual effects, DMD, audio, controls and general settings – changes show immediately; **Apply** saves them, **Cancel** restores the previous settings.

![Options menu](docs/screenshots/options-menu.png)

## What's new in 1.8

- **1.8.1:** fixes a crash in Mean Machines (and possible ones in Night of the Demon and Ace of Space) when certain DMD animations start.
- **Same view on all four tables:** the original scrolling camera and nudge shake now on every table. Prefer to see the whole table? Options → Display → View → "Whole table".
- **Smooth motion** (Options → Display) now scrolls the table smoothly too on 120 Hz and faster displays.

[Full changelog](CHANGELOG.md) · [Build from source](docs/building.md)
