#!/usr/bin/env python3
"""Compare a table of the application with the programs that were checked against the original.

Both play the same recorded inputs. Balls, flippers, display, scores, sounds and the last picture must be equal."""
import argparse
import json
import os
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GAME = ROOT / 'build/corpus/win95/_dokumente/Slam_Tilt_Win_RIP_EN/Game Files/SLAMTILT/DAT'
PREPARED = {
    'mean': (ROOT / 'build/corpus/win95/demo-1997/Slam Tilt Demo (Windows, 1996) - SLAMTILT/DAT', ROOT / 'build/mean-prepared'),
    'pirate': (ROOT / 'build/imported/pirate-retail', ROOT / 'build/imported/pirate-retail/pirate-prepared'),
    'space': (GAME, ROOT / 'build/oracle/space-full-game'),
    'demon': (GAME, ROOT / 'build/oracle/demon-full-game'),
}


def schedule(steps, seed):
    """A player who launches, hits at a changing rhythm and nudges. A game is running from the beginning."""
    inputs = []
    tick, turn = 200 + seed * 4, 0
    while tick < steps - 200:
        if turn % 4 == 0:
            inputs += [{'tick': tick, 'action': 'enter', 'down': True}, {'tick': tick + 20, 'action': 'enter', 'down': False}]
        side = ('left', 'right')[(turn + seed) % 2]
        hold = 24 + (turn * 7 + seed * 5) % 40
        inputs += [{'tick': tick + 60, 'action': side, 'down': True}, {'tick': tick + 60 + hold, 'action': side, 'down': False}]
        if turn % 9 == 5:
            inputs.append({'tick': tick + 130, 'action': ('nudge_left', 'nudge_right', 'nudge_up')[(turn // 9 + seed) % 3], 'down': True})
        tick += 150 + (turn * 13 + seed * 3) % 90
        turn += 1
    return sorted(inputs, key=lambda e: e['tick'])


def pixels(path):
    from PIL import Image
    return Image.open(path).convert('RGB')


def compare(args, seed, folder):
    folder.mkdir()
    data, prepared = PREPARED[args.table]
    if args.amiga:
        data = args.amiga / args.table
        prepared = data / f'{args.table}-prepared'
    dat = data / f'{args.table.upper()}.DAT'
    steps = args.steps // 4 * 4
    replay = folder / 'replay.json'
    inputs = schedule(steps, seed)
    replay.write_text(json.dumps({'inputs': inputs}))
    new, picture = folder / 'new.json', folder / 'new.ppm'
    probe = list(map(str, [args.probe, ROOT / 'analysis/table-profiles.json', args.table, data, prepared, replay, steps, new, picture]))
    # Where this game ends, the next one begins a little later.
    subprocess.run(probe, check=True)
    over = next((i for i, phase in enumerate(json.loads(new.read_text())['phase']) if phase == 0), None)
    if over is not None and over + 700 < steps:
        inputs.append({'tick': over + 401, 'action': 'new_game', 'down': True})
        replay.write_text(json.dumps({'inputs': sorted(inputs, key=lambda e: e['tick'])}))
    # The old programs draw at twice the size here, without effects.
    settings = folder / 'share/SlamTiltNative/SlamTilt'
    settings.mkdir(parents=True)
    (settings / 'options.json').write_text(json.dumps({
        'version': 1, 'window_width': 1280, 'window_height': 800, 'fullscreen': False, 'dmd_position': 3, 'dmd_size': 0.5,
        'overlay_x': 0.0, 'overlay_y': 0.0, 'smooth': False, 'smooth_motion': False, 'original_camera': True, 'zoom': 1.0,
        'volume': 1.0, 'aspect': 0, 'color': 0, 'visual': {'preset': 0, 'bloom': 0, 'sharpness': 0, 'saturation': 1}}))
    env = dict(os.environ, XDG_DATA_HOME=str(folder / 'share'), SDL_AUDIO_DRIVER='dummy', SLAM_ASSET_SOURCE='amiga' if args.amiga else 'windows',
               SLAM_TABLE_PROFILES=str(ROOT / 'analysis/table-profiles.json'))
    old_env = dict(env, SDL_VIDEO_DRIVER='offscreen', SDL_RENDER_DRIVER='software')
    old, audio, shot = folder / 'old.json', folder / 'old-audio.json', folder / 'old.bmp'
    frames = ['--frames', str(steps // 4), '--replay', replay, '--capture', shot, '--audio-trace', audio]
    if args.table == 'pirate':
        command = [args.viewer, dat, '--pirate-play', prepared, *frames, '--trace-output', old, '--full-state-trace', '--windowed']
    else:
        command = [args.slice, args.table, prepared, dat, *frames, '--trace', old, '--presentation', '--persist-options', '--windowed', '--audio']
    both = [subprocess.Popen(list(map(str, command)), env=old_env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT),
            subprocess.Popen(probe, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)]
    for process in both:
        output = process.communicate()[0].decode(errors='replace')
        if process.returncode:
            raise SystemExit(f'{args.table} {seed}: {process.args[0]} failed: {output[-800:]}')
    a, b = json.loads(old.read_text()), json.loads(new.read_text())
    pirate = args.table == 'pirate'
    wanted = {
        'balls': (a['ball_pool_sha256'], b['ball_pool_sha256']),
        'display': (a['dmd_sha256'] if pirate else [g['dmd_sha256'] for g in a['globals']], b['dmd_sha256']),
        'scores': (a['highscore_sha256'], b['highscore_sha256']),
        'phase': ([row[0] for row in a['lifecycle']], b['phase']),
        'sounds': ([e[1:] for e in json.loads(audio.read_text())['events']], [e[1:] for e in b['audio']]),
    }
    if not pirate:
        wanted['flippers'] = (a['poses'], b['poses'])
    for name, (before, now) in wanted.items():
        before, now = before[-len(now):] if name != 'sounds' else before, now
        if before != now:
            first = next((i for i, (x, y) in enumerate(zip(before, now)) if x != y), min(len(before), len(now)))
            raise SystemExit(f'{args.table} {seed}: {name} differ from entry {first} of {len(before)}/{len(now)}')
    left, right = pixels(shot), pixels(picture)
    assert left.size == (1280, 800), f'unexpected picture {left.size}'
    if pirate:
        # This program takes no options here: display above, table 520x650 and smoothed. Compared with some tolerance.
        left, right = left.crop((379, 149, 899, 799)).resize((80, 100), 4), right.resize((80, 100), 4)
        differing = [(x, y) for y in range(100) for x in range(80)
                     if max(abs(a - b) for a, b in zip(left.getpixel((x, y)), right.getpixel((x, y)))) > 40]
    else:
        left = left.crop((320, 0, 960, 800)).resize((320, 400), 0)
        differing = [(x, y) for y in range(400) for x in range(320) if left.getpixel((x, y)) != right.getpixel((x, y))]
    if differing:
        raise SystemExit(f'{args.table} {seed}: {len(differing)} pixels differ, first at {differing[0]}')
    phases = sorted(set(b['phase']))
    return f'{args.table} {seed}: {steps} steps equal, game over at {over}, {len(b["audio"])} sounds, phases {phases}, camera at {b["top"]:.0f}'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--probe', type=Path, required=True)
    parser.add_argument('--slice', type=Path, required=True)
    parser.add_argument('--viewer', type=Path, required=True)
    parser.add_argument('--table', choices=PREPARED, required=True)
    parser.add_argument('--steps', type=int, default=24000)
    parser.add_argument('--seeds', type=int, default=2)
    parser.add_argument('--amiga', type=Path, help='Folder of an import from the Amiga disks, to be used instead of the PC files')
    parser.add_argument('--keep', type=Path, help='Folder for the files of the comparison')
    args = parser.parse_args()
    if args.keep:
        args.keep.mkdir(parents=True)
    with tempfile.TemporaryDirectory(prefix='slam-table-app-') as name:
        name = args.keep or name
        for seed in range(args.seeds):
            print(compare(args, seed, Path(name) / str(seed)))


if __name__ == '__main__':
    main()
