# Changelog

## 2.0.0 — not released yet

- **One window for everything.** Start menu, menu during play (Esc or Start), import, options and all four tables now belong to one program, `slamtilt-reborn`. It shares its menus with the other Reborn ports. Settings, imported tables, records and statistics of earlier versions are kept.
- **Five looks** for the picture: Original, Retro, Retro Plus, Enhanced and Enhanced Plus, with adjustable glow. F10 changes them during play.
- **Widescreen:** table and display side by side use the whole width of a 16:9 screen.
- **Packages:** one program with everything built in, now also for macOS (preview). Start scripts with `--config FILE` keep working.
- **Browser version:** the same menus as everywhere, also in Firefox. The original files have to be imported once more.
- **Fix: display with Amiga data** has its amber colour. In Ace of Space it was one magenta area, on the other tables it had wrong colours.
- **Fix: crash in Night of the Demon** with "Unsupported Pirate call 0x40762c" when certain transitions of the display started. All of these transitions are included now and were compared with the original program.
- **Fix: white spots with Amiga data** on some lamps of Mean Machines, The Pirate and Ace of Space. Import the disks again to get rid of them; older imports keep working.
- **Fix: CUE files** also work if the image file beside them was renamed.
- A flipper held while a game ends no longer sticks.

## 1.8.1 — 2026-11-29

- **Fix: Mean Machines crashed during play** with "Unsupported Pirate call 0x41c82c" as soon as certain DMD animations started. The cause was a gap in the translated original code: display callbacks that the original hands to its display service were never translated. All 60 such callbacks (46 Mean, 8 Night of the Demon, 6 Ace of Space) are now included, so these tables no longer stop at a rarely seen animation.

## 1.8 — 2026-11-29

- **Same view on all four tables:** Mean Machines, Ace of Space and Night of the Demon now use the original scrolling camera (Retail 409350) and the visible nudge shake, like The Pirate. New option Options → Display → View: "Original camera" (default, 320×400 like the original) or "Whole table" (all 600 rows, the previous behaviour of these three tables), for all four tables.
- **Smooth motion** now also covers the camera of The Pirate: the table scrolls between the original pixels instead of in whole-pixel steps. With the option off, the picture is unchanged.

## 1.7 — 2026-11-29

- **Smooth motion** (Options → Display, off by default): on high-refresh displays (120 Hz and more) the ball moves between the original pixels. The table is drawn four times supersampled, the ball position uses the exact time between two 5 ms physics steps, and the zoom camera follows it smoothly. Physics, highscores and replays are unchanged; with the option off, the picture is identical to 1.6. CRT scanlines stay one per original row.
- README: current screenshots of the main menu, options and controls.

## 1.6 — 2026-11-29

- **New main menu in the spirit of the original Slam Tilt menu:** chrome logo, four gold table buttons with live table previews on a steel plate, a PC/Amiga badge per table and a button row for highscores, options, import, help, credits and quit. The 1.5 demo-style menu and the MENU.DAT-based classic menu are retired.
- **Options in the same style:** steel plate, gold tabs, sliders and buttons. All settings are unchanged.
- **New import assistant:** it explains which files are needed, accepts files, folders or drag and drop, and reports per table and per source (PC/Amiga) whether the import worked, with a plain reason when it did not.
- **Many more original media:** Windows CD images (ISO, BIN/CUE, including the German/EU CD whose files sit inside its setup program), ZIP/7z/RAR archives and demos; Amiga v1.224 disk sets in any order and naming (TOSEC, BTTR, DLM and its variants, 68040 fix, Delirium, HD Ninja), DMS disk images, ZIPs of ADFs, and WHDLoad/hard-disk installs (LHA, ZIP), including packed game programs. A known bad TOSEC disk 4 is named in the report. See [supported media](docs/supported-media.md).
- Import works per table: a damaged file never replaces existing data; intact tables are still imported.
- Release packages include static libarchive, liblzma and zlib for the archive formats.

## 1.5 — 2026-11-28

- New name: **Slamtilt Reborn**.
- **All four tables now run the original Retail game code.** Mean Machines no longer uses the native rebuild: PC (EXE or DAT-only) and Amiga imports give a context that matches the original over a complete game. Original multiplayer (F1-F8), all sounds and the original highscore table are now built in automatically. **Mean data imported before 1.5 must be re-imported (F2).** Existing Mean highscores are migrated automatically.
- Mean Machines race minigame: fixed two crashes on entry (a missing engine table pointer and missing original routines). The engine pitch now follows the car speed as in the original.
- Pirate: the cannon is now checked step for step against the original on a naturally played route.
- Test suite: outdated expectations updated after the tracker became sample-exact and the setup switched to DAT-only import; all 253 tests pass.
- Original F11/F12 keys: small/large score panel and table zoom.
- Removed: the native Mean rebuild (`MeanSimulation`), its rule modules and about 240 rebuild-specific tests.
- New main menu in 90s Amiga demo style: copper raster bars, parallax starfield, chrome logo, sine scroller and an original pixel font. The original-artwork menu remains selectable as "Classic".
- New menu screens: table select with preview, PC/Amiga data source, games played, time played and best scores; Hall of Fame; help; credits.
- Attract mode: after 30 seconds without input the menu cycles through the logo, highscores, table previews and credits.
- English/Deutsch selectable under Options → General.
- Fixes: preference files are flushed to disk before replacement; a lost audio device now silences sound instead of ending the game; GPU effect failures restore render state and fall back to plain rendering; a failing highscore save is no longer retried every frame; per-frame timing samples no longer accumulate during normal play.
- Faster rendering: lamp, flipper, contact and score textures are uploaded only when they change; the Mean debug DMD is drawn as one texture.
- GPU effects: bloom is added in linear light; scanlines fade out at low zoom levels to avoid moiré.

## 1.4 — 2026-11-01

- Improved tracker voice continuity across music banks, jingles and queued music changes on all four tables.
- Corrected a Mean Machines instrument-volume transition.
- Expanded sample-exact comparisons against controlled Windows Retail tracker and mixer scenarios, including trace-derived sound pairs and music on all four tables.

These checks do not establish complete gameplay, physical audio output or Amiga playback parity. Original game data is not included.

## 1.3 — 2026-11-01

- Improved STIM pitch slides and vibrato timing for all four tables, especially Mean Machines, The Pirate and Night of the Demon.
- Expanded original tracker and mixer comparisons across table music and changing voices.

Audio matches tested original scenarios closely, but full-song, sample-exact and original Amiga playback parity remain unverified. Windows and ARM64 checks use Wine and QEMU rather than physical hardware. No original game files are included.

## 1.2 — 2026-10-31

- Corrected table music startup positions and expanded checks of music transitions and sound effects against the Windows original.
- Improved STIM sample timing for all four tables with a Slam Tilt-specific libxmp correction.
- Improved Mean sound handling and several table-specific gameplay and audio paths.
- Expanded original-data import, display options and controller-related checks.

Original game data is not included. Audio and gameplay comparisons cover tested scenarios; complete original parity has not been established. Windows and ARM64 validation uses Wine and QEMU rather than physical hardware.

## 1.1 — 2026-10-29

- Main menu returns to the original metal logo and table switches, with a Reborn subtitle and table preview. Options use matching colors and controls.
- Native gamepad support across the menu and all four tables, saved button mappings, trigger pull/release and safer focus/hotplug handling. Keyboard controls remain available.
- Batocera launcher bootstrap and controller documentation. ARM64 remains a preview; physical Raspberry Pi/Batocera hardware is not yet verified.
- Browser download reduced to about 3 MB through internal compression, still one offline HTML file. Fixed Vivaldi's collapsed 4×4 gameplay canvas. Tested in Chromium, Vivaldi and Brave.
- Space and Demon upload lamp textures only when their visible frame changes; verified states and screenshots remain identical.
- Smaller Windows installer using solid LZMA compression; installation remains unsigned and per-user.
- Optional XZ native archives and developer profiling tools. Shared-engine/LTO experiments are opt-in and are not enabled in standard downloads.

No original game data is included. Existing imported data and settings remain supported. Windows checks use Wine; ARM64 checks use QEMU, not physical hardware. Firefox and Safari are unverified.

## 1.0 — 2026-10-28

Initial public release: all four native tables, user DAT/ADF import, configurable display/DMD/audio/input, Windows packages, Linux AppImage, ARM64 preview and single-file browser preview.
