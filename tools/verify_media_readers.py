#!/usr/bin/env python3
"""Media reader checks with synthetic containers (no original game data).

Builds small ZIP, 7z, ISO 9660, raw 2352-byte CD images, a nested container,
an uncompressed DMS disk image and damaged/hostile inputs, then checks what
`slamimport --scan` reports.
"""
import hashlib, io, json, os, shutil, struct, subprocess, sys, tempfile, zipfile
from pathlib import Path


def scan(tool, *paths):
    r = subprocess.run([tool, '--scan', *map(str, paths)], capture_output=True, text=True, check=True)
    return json.loads(r.stdout)


def sha(b):
    return hashlib.sha256(b).hexdigest()


def raw_cd(iso):
    """Cooked ISO -> MODE1/2352 raw sectors (sync, header, data, zero EDC/ECC)."""
    out = bytearray()
    for lba in range(len(iso) // 2048):
        out += b'\x00' + b'\xff' * 10 + b'\x00' + bytes([0, 2, 0, 1]) + iso[lba * 2048:(lba + 1) * 2048] + bytes(288)
    return bytes(out)


def dms_none(adf):
    """DMS with 80 uncompressed (mode 0) tracks; track checksum = byte sum."""
    out = bytearray(b'DMS!' + bytes(52))
    for t in range(80):
        data = adf[t * 11264:(t + 1) * 11264]
        hdr = b'TR' + struct.pack('>HHHHHBBHH', t, 0, len(data), len(data), len(data), 0, 0, sum(data) & 0xffff, 0)
        out += hdr + b'\0\0' + data
    return bytes(out)


def main():
    tool = Path(sys.argv[1]).resolve()
    bsdtar = shutil.which('bsdtar')
    with tempfile.TemporaryDirectory() as tmp:
        w = Path(tmp)
        payload = {'GAME/DAT/MEAN.DAT': os.urandom(70000), 'GAME/DAT/MAIN.DAT': os.urandom(61480),
                   'GAME/README.TXT': b'skipped'}
        src = w / 'src'
        for name, data in payload.items():
            (src / name).parent.mkdir(parents=True, exist_ok=True)
            (src / name).write_bytes(data)
        want = {sha(payload['GAME/DAT/MEAN.DAT']), sha(payload['GAME/DAT/MAIN.DAT'])}

        def found(report):
            return {f['sha256'] for f in report['files']}

        # Folder
        assert found(scan(tool, src)) == want
        # ZIP, also with a path-traversal entry that must be ignored
        z = w / 'game.zip'
        with zipfile.ZipFile(z, 'w', zipfile.ZIP_DEFLATED) as f:
            for name, data in payload.items():
                f.writestr(name, data)
            f.writestr('../../evil.dat', b'x' * 60000)
        r = scan(tool, z)
        assert found(r) == want and not any('evil' in x['path'] for x in r['files']), r
        # Nested: ZIP inside ZIP
        outer = w / 'outer.zip'
        with zipfile.ZipFile(outer, 'w') as f:
            f.write(z, 'inner/game.zip')
        assert found(scan(tool, outer)) == want
        if bsdtar:
            # 7z and ISO 9660, then the ISO as raw MODE1/2352 sectors
            for fmt, name in [('7zip', 'game.7z'), ('iso9660', 'game.iso')]:
                subprocess.run([bsdtar, '--format', fmt, '-cf', w / name, '-C', src, 'GAME'], check=True)
                assert found(scan(tool, w / name)) == want, name
            (w / 'game.bin').write_bytes(raw_cd((w / 'game.iso').read_bytes()))
            assert found(scan(tool, w / 'game.bin')) == want
        # DMS (uncompressed tracks) -> ADF
        adf = bytearray(901120)
        adf[0:4] = b'DOS\0'
        adf[5000:5100] = os.urandom(100)
        (w / 'disk.dms').write_bytes(dms_none(bytes(adf)))
        r = scan(tool, w / 'disk.dms')
        assert [x['sha256'] for x in r['files']] == [sha(bytes(adf))], r
        # Damaged DMS track -> reported, nothing kept
        bad = bytearray((w / 'disk.dms').read_bytes())
        bad[56 + 20 + 6000] ^= 0xff
        (w / 'bad.dms').write_bytes(bad)
        r = scan(tool, w / 'bad.dms')
        assert not r['files'] and any('damaged' in p for p in r['problems']), r
        # Truncated archive -> reported
        (w / 'broken.zip').write_bytes(z.read_bytes()[:500])
        r = scan(tool, w / 'broken.zip')
        assert r['problems'], r
        # Missing path -> reported
        r = scan(tool, w / 'nothing-here')
        assert r['problems'] and not r['files'], r
    print('PASS media readers: folder, zip, nested zip, 7z, iso, raw bin, dms, damaged inputs')


if __name__ == '__main__':
    main()
