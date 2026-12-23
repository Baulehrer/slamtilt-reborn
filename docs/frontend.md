# The program for players

`slamtilt-reborn` (sources in `src/app`) plays all four tables in one window. Start menu, menu of the running
game, import and picture looks come from the [Reborn Kit](https://github.com/Baulehrer/reborn-kit) that all Reborn
ports share.

| File | Contents |
| --- | --- |
| `app.cpp` | Menus and the loop between menu and table |
| `table.cpp` | One interface for the four table engines: keys in; picture, display and sounds out |
| `library.cpp` | The imported tables, their records and statistics |
| `controls.cpp` | Keys, buttons, stick and trigger become actions of the table |
| `sound.cpp` | Music and effects |

The tables take steps of their own fixed length. The picture never influences them.

## Options

```sh
slamtilt-reborn --import-only FILE...   # import without a window: disks, a CD image or a folder
slamtilt-reborn --check                 # play every imported table for a moment without a window
slamtilt-reborn --data FOLDER           # keep settings, imports and records somewhere else
```

## Checks

- `table_app_*` play random games with this program and with the earlier programs for single tables: balls,
  flippers, display, scores, sounds and the last picture must be the same.
- `display_transitions_original` compares the transitions of the display with the original program.
- `controls` covers keys, buttons, stick, trigger and changed assignments.
- `mean_retail_import_acceptance`, `dat_only_import` and `amiga_import` import real media and play.

`slamslice`, `slamview` and the `slam*-setup` programs are tools for development. They are not in the packages.
