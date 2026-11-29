#!/usr/bin/env python3
"""Import every original medium in the local corpus with `slamimport --media`.

Checks the per-table result for each medium and that all media yield the same
imported data as each other (per table for Windows, per set for Amiga).
Media that are not present locally are skipped. With --doc, writes
docs/supported-media.md from the results.
"""
import argparse, filecmp, json, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
W, A = ROOT / 'win95', ROOT / 'amiga'
ALL = ['mean', 'pirate', 'space', 'demon']
D = 'Slam Tilt v1.224 (1996)(21st Century)(AGA)(Disk {} of 5){}.adf'

# name, platform, description, paths, expected {table: state}, note
CASES = [
    ('uk-cd', 'windows', 'Windows CD (UK, 1997) – ISO image', [W / 'uk-1997/Slam Tilt Pinball (Windows CD, EN) - SLAM_TILT.ISO'], 'imported', ''),
    ('eu-cd', 'windows', 'Windows CD (EU/German, 1996) – BIN/CUE image', [W / 'germany-1996'], 'imported', 'Game files are read from the setup program on the CD.'),
    ('us-7z', 'windows', 'Windows (US, 1996) – 7z archive', [W / 'usa-expert-1997/Slam Tilt Pinball (PC, 1996) - Slam_Tilt_Pinball_1996.7z'], 'imported', ''),
    ('rip-zip', 'windows', 'Windows installed game – ZIP', [W / '_dokumente/Slam_Tilt_Win_RIP_EN.zip'], 'imported', ''),
    ('rom-zip', 'windows', 'Windows CD contents – ZIP', [W / '_dokumente/Slam_Tilt_Win_ROM_EN.zip'], 'imported', ''),
    ('cdgamer', 'windows', 'Windows demo (CD Gamer 03/1997) – ZIP', [W / 'cd-gamer-03-1997/SLAMTILT.ZIP'], {'mean': 'imported'}, 'Demo: Mean Machines only.'),
    ('demo-rar', 'windows', 'Windows demo (1996) – RAR', [W / 'demo-1997/Slam Tilt Demo (Windows, 1996) - SLAMTILT.rar'], {'mean': 'imported'}, 'Demo: Mean Machines only.'),
    ('resurrection', 'windows', 'Slam Tilt Resurrection (Genios, 1999) – ISO', [W / 'das-original-1999/SlamTilt Resurrection (Genios budget) - STR Demon.iso'], {}, 'A different game; reported as not supported.'),
    ('bttr', 'amiga', 'Amiga v1.224, 5 ADFs (BTTR) – ZIP', [A / 'retail/BTTR-v1.224-ADF/BTTR-SlamTilt-5ADF.zip'], 'imported', ''),
    ('dlm', 'amiga', 'Amiga v1.224, 5 ADFs (DLM)', [A / 'historical-mods/DLM'], 'imported', ''),
    ('dlm-alt', 'amiga', 'Amiga v1.224, alternate DLM disk 1', [A / 'historical-mods/DLM-alt', *(A / 'historical-mods/DLM' / D.format(i, '[h DLM]') for i in range(2, 6))], 'imported', ''),
    ('68040', 'amiga', 'Amiga v1.224, 68040 fix disk 1', [A / 'historical-mods/68040-DigitalCorruption', *(A / 'historical-mods/DLM' / D.format(i, '[h DLM]') for i in range(2, 6))], 'imported', ''),
    ('dms', 'amiga', 'Amiga disk 1 as DMS + ADFs 2–5', [A / 'patches/DC-STFIX/DC-STFIX.DMS', *(A / 'historical-mods/DLM' / D.format(i, '[h DLM]') for i in range(2, 6))], 'imported', ''),
    ('tosec', 'amiga', 'Amiga v1.224 (TOSEC) disk 1 + other disks', [A / 'retail/ADF-v1.224-TOSEC' / D.format(1, ''), *(A / 'historical-mods/DLM' / D.format(i, '[h DLM]') for i in range(2, 6))], 'imported', ''),
    ('tosec-bad', 'amiga', 'Amiga TOSEC disk 4 (bad dump)', [A / 'retail/ADF-v1.224-TOSEC'], 'damaged', 'The common TOSEC disk 4 has two wrong bytes; the report says to use another copy.'),
    ('delirium', 'amiga', 'Amiga v1.224 (Delirium)', [A / 'historical-mods/delirium-crack'], 'imported', ''),
    ('hdninja', 'amiga', 'Amiga HD Ninja repack (5 ADFs)', [A / 'historical-mods/HD-Ninja'], 'imported', ''),
    ('whd22', 'amiga', 'Amiga WHDLoad install v2.2 – LHA', [A / 'whdload/jst-2.2/SlamTilt_v2.2_AGA_1151_JST.lha'], 'imported', ''),
    ('whd36', 'amiga', 'Amiga WHDLoad install v3.6 – LHA', [A / 'whdload/full-3.6/SlamTilt_v3.6_AGA_1151.lha'], 'imported', ''),
    ('bttr-hd', 'amiga', 'Amiga hard-disk install (BTTR) – ZIP', [A / 'historical-mods/BTTR-HD/SlamTiltHD.zip'], 'imported', ''),
]


def same_tree(a, b):
    c = filecmp.dircmp(a, b, ignore=['data.json', 'amiga-import.json'])
    def walk(c):
        if c.left_only or c.right_only or c.diff_files or c.funny_files:
            return False
        return all(walk(s) for s in c.subdirs.values())
    return walk(c)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('slamimport', type=Path)
    p.add_argument('--doc', action='store_true')
    a = p.parse_args()
    results, failures = [], []
    reference = {}
    with tempfile.TemporaryDirectory() as tmp:
        for name, platform, label, paths, expected, note in CASES:
            if not all(x.exists() for x in paths):
                print(f'SKIP {name}: medium not present')
                continue
            out = Path(tmp) / name
            r = subprocess.run([a.slamimport, '--media', out, *paths], capture_output=True, text=True, timeout=900)
            try:
                report = json.loads(r.stdout)
            except ValueError:
                failures.append(f'{name}: no report ({r.stderr[-300:]})')
                continue
            got = {t['table']: t['state'] for t in report['tables']}
            want = {t: expected for t in ALL} if isinstance(expected, str) else expected
            if got != want:
                failures.append(f'{name}: expected {want}, got {got} {[t["detail"] for t in report["tables"]][:1]} {report["problems"][:2]}')
            for t in report['tables']:
                if t['state'] != 'imported':
                    continue
                key = (platform, t['table'])
                if key not in reference:
                    reference[key] = (name, t['data'])
                elif not same_tree(reference[key][1], t['data']):
                    failures.append(f'{name}: {t["table"]} differs from {reference[key][0]}')
            results.append((platform, label, got, note, report))
            print(f'{"OK  " if got == want else "FAIL"} {name}: {got or report["problems"][:1]}')
    if a.doc:
        write_doc(results)
    if failures:
        print('\n'.join(failures))
        sys.exit(1)
    print(f'PASS import media matrix: {len(results)} media')


def write_doc(results):
    names = {'mean': 'Mean Machines', 'pirate': 'The Pirate', 'space': 'Ace of Space', 'demon': 'Night of the Demon'}
    lines = ['# Supported original media', '',
             'Choose **Import Data** in the menu and select a CD image, an archive, disk images or a folder. '
             'You can also select several files at once (for example five ADFs). '
             'The import finds the game files by their content, so file names and folder layout do not matter.', '',
             '## What you need', '',
             '- **PC version:** `MAIN.DAT` plus the table files `MEAN.DAT`, `PIRATE.DAT`, `SPACE.DAT`, `DEMON.DAT` – '
             'or simply the CD image (ISO, BIN/CUE) or an archive (ZIP, 7z, RAR) that contains them.',
             '- **Amiga version (v1.224):** the five game disks as ADF or DMS files, or a ZIP of them, '
             'or a WHDLoad/hard-disk install (LHA or ZIP).', '',
             '## Tested releases', '', '| Release | Tables | Note |', '| --- | --- | --- |']
    for platform, label, got, note, report in results:
        tables = ', '.join(names[t] for t in ALL if got.get(t) == 'imported') or '–'
        lines.append(f'| {label} | {tables} | {note} |')
    lines += ['', 'Not supported: IPF disk images (SPS), Amiga demo disks, CD32 versions and "Slam Tilt Resurrection" (a different game).', '']
    (ROOT / 'docs/supported-media.md').write_text('\n'.join(lines))


if __name__ == '__main__':
    main()
