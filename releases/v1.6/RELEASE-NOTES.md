# Slamtilt Reborn 1.6

Import from almost any original medium: Windows CD images (ISO, BIN/CUE, including the German/EU CD), ZIP/7z/RAR archives, Amiga v1.224 disk sets in any naming, DMS images and WHDLoad installs. A new import assistant reports per table and per source whether the import worked, and why not. The main menu and options are now styled like the original Slam Tilt menu.

Bring your own original game files. No original game files are included. See the [supported media](https://github.com/Baulehrer/slamtilt-reborn/blob/main/docs/supported-media.md).

- **Windows:** installer or portable ZIP (unsigned; Windows may warn).
- **Linux x86-64:** AppImage or TAR.XZ.
- **Browser:** one HTML file for Chrome, Edge, Vivaldi or Brave, with the same import of all media.
- **Linux ARM64 preview:** for Raspberry Pi and Batocera.

**Known gap:** the Pirate acceptance case "nudge" has no valid reference run for 1.6, so its comparison test (`pirate_acceptance_native_sdl`) fails. The "tilt" and "multiball" acceptance cases are unaffected. This concerns the test data only, not the game.

Check `SHA256SUMS` after downloading.
