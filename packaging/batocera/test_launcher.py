#!/usr/bin/env python3
"""Runs the start script for Batocera with a stand-in for the game."""
import json
import os
from pathlib import Path
import subprocess
import tempfile

LAUNCHER = Path(__file__).with_name('Slamtilt-Reborn.sh').resolve()
STUB = '''#!/usr/bin/env python3
import json, os, sys
from pathlib import Path
with open(os.environ['STUB_LOG'], 'a') as log:
    log.write(json.dumps({'args': sys.argv[1:], 'mapping': os.environ.get('SDL_GAMECONTROLLERCONFIG_FILE')}) + '\\n')
if '--import-only' in sys.argv:
    if os.environ.get('STUB_IMPORT_FAIL'):
        sys.exit(1)
    saves = Path(os.environ['XDG_DATA_HOME']) / 'SlamTiltNative/SlamTilt'
    saves.mkdir(parents=True, exist_ok=True)
    (saves / 'frontend.json').write_text('{}')
else:
    sys.exit(int(os.environ.get('STUB_GAME_EXIT', '0')))
'''


def main():
    with tempfile.TemporaryDirectory() as folder:
        base = Path(folder)
        home, data, saves = base / 'the program', base / 'original data', base / 'saves/SlamTiltNative/SlamTilt'
        (home / 'bin').mkdir(parents=True)
        data.mkdir()
        app = home / 'bin/slamtilt-reborn'
        app.write_text(STUB)
        app.chmod(0o755)
        log = base / 'calls'
        env = dict(os.environ, SLAMTILT_HOME=str(home), SLAMTILT_DATA=str(data), XDG_DATA_HOME=str(base / 'saves'), STUB_LOG=str(log))
        for name in ['SDL_GAMECONTROLLERCONFIG_FILE', 'SLAMTILT_REIMPORT']:
            env.pop(name, None)

        def run(*args, code=0, **extra):
            log.write_text('')
            done = subprocess.run(['bash', LAUNCHER, *args], env={**env, **extra}, capture_output=True, text=True, timeout=20)
            assert done.returncode == code, (done.returncode, done.stderr)
            return [json.loads(line) for line in log.read_text().splitlines()]

        # A failed import opens the menu and is repeated.
        assert len(run(STUB_IMPORT_FAIL='1')) == 2 and not (saves / 'batocera-imported').exists()
        calls = run('--table', 'mean')
        assert [call['args'] for call in calls] == [['--import-only', str(data)], ['--fullscreen', '--table', 'mean']]
        assert len(run()) == 1
        assert len(run(SLAMTILT_REIMPORT='1')) == 2
        # Another folder is imported, a missing one is not.
        other = base / 'other data'
        other.mkdir()
        assert len(run(SLAMTILT_DATA=str(other))) == 2
        assert len(run(SLAMTILT_DATA='')) == 1
        assert len(run(SLAMTILT_DATA=str(base / 'none'))) == 1
        # What the player imported in the menu stays.
        (saves / 'batocera-imported').unlink()
        assert len(run()) == 1
        (home / 'gamecontrollerdb.txt').write_text('mapping\n')
        assert run()[0]['mapping'] == str(home / 'gamecontrollerdb.txt')
        run(STUB_GAME_EXIT='9', code=9)
        app.unlink()
        assert run(code=2) == []
    print('The start script for Batocera works')


if __name__ == '__main__':
    main()
