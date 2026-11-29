#!/usr/bin/env python3
"""Regenerate the private comparison data (build/oracle, build/mean-prepared, ...).

Runs every original-code oracle generator with its default outputs; generators
with a required --case/--table choice run once per choice. Generators whose
inputs do not exist yet fail and are retried until no further progress
(fixpoint), so no manual dependency order is needed.

Everything is written below build/ (original binary data never leaves it).
Usage: tools/regen_oracle.py [--jobs N] [--only NAME...] [--log FILE]
"""
import argparse, concurrent.futures as cf, json, re, subprocess, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PY = ROOT / 'build/venv/bin/python'
DEMO = ROOT / 'build/corpus/win95/demo-1997/Slam Tilt Demo (Windows, 1996) - SLAMTILT'
SKIP = {'oracle_trace.py'}  # needs a live WineDbg process
# Base trajectories: everything else builds on these.
BASE = [[f'tools/pirate_full_tick_oracle.py', '--table', t, *args, '--output', f'build/oracle/{t}-{suffix}']
        for t in ('space', 'demon', 'mean')
        for suffix, args in (('full-game', ['--steps', '12000', '--complete-game', '--flippers', '--lamps']),
                             ('full-tick', ['--steps', '1200', '--auto-launch', '--flippers', '--lamps']))]
# Pirate keeps its older 1000-step layout (analysis/traces/pirate-full-*.json, states_sha256 checked).
BASE += [['tools/pirate_full_tick_oracle.py', '--steps', '12000', '--complete-game', '--flippers', '--lamps',
          '--output', 'build/oracle/pirate-full-game'],
         ['tools/pirate_full_tick_oracle.py', '--steps', '1000', '--output', 'build/oracle/pirate-full-tick'],
         ['tools/pirate_full_tick_oracle.py', '--steps', '10000', '--output', 'build/oracle/pirate-full-10000'],
         ['tools/pirate_full_tick_oracle.py', '--steps', '1000', '--flippers', '--output', 'build/oracle/pirate-full-input']]
BASE.append(['tools/pirate_full_tick_oracle.py', '--steps', '12000', '--complete-game', '--lamps',
             '--output', 'build/oracle/pirate-complete-game-lamps-ready'])
EXTRA = [
    # Delays: clock_award_capture tick - clock_bank_armed - 220 in the tracked traces.
    ['tools/demon_banks_oracle.py', '--case', 'kickback-on'],
    ['tools/demon_banks_oracle.py', '--case', 'kickback-off'],
    ['tools/demon_banks_oracle.py', '--case', 'clock-award-0', '--index', '0', '--delay', '17'],
    ['tools/demon_banks_oracle.py', '--case', 'clock-award-1', '--index', '1', '--delay', '0'],
    ['tools/demon_banks_oracle.py', '--case', 'clock-award-2', '--index', '2', '--delay', '1'],
    ['tools/demon_banks_oracle.py', '--case', 'clock-award-3', '--index', '3', '--delay', '7'],
    ['tools/demon_banks_oracle.py', '--case', 'clock-award-4', '--index', '4', '--delay', '5'],
    ['tools/demon_banks_oracle.py', '--case', 'clock-award-5', '--index', '5', '--delay', '3'],
    ['tools/demon_banks_oracle.py', '--case', 'clock-award-6', '--index', '6', '--delay', '19'],
    ['tools/demon_banks_oracle.py', '--case', 'clock-award-7', '--index', '7', '--delay', '9'],
    ['tools/demon_banks_oracle.py', '--case', 'clock-award-8', '--index', '8', '--delay', '21'],
    ['tools/demon_banks_oracle.py', '--case', 'clock-award-9', '--index', '9', '--delay', '2'],
    ['tools/demon_banks_oracle.py', '--case', 'clock-award-10', '--index', '10', '--delay', '22'],
    ['tools/demon_banks_oracle.py', '--case', 'clock-award-11', '--index', '11', '--delay', '14'],
    ['tools/pirate_natural_plank_oracle.py', '--case', 'natural-plank-rope', '--candidate',
     'build/oracle/pirate-plank-natural-rope/frozen-candidate.json', '--boundary', 'pirate-plank-rope-boundary.json', '--expect-rope', '--continuation', 'off'],
    ['tools/pirate_natural_plank_oracle.py', '--case', 'natural-plank-two-ropes', '--candidate',
     'build/oracle/pirate-plank-natural-two-ropes/frozen-candidate.json', '--boundary', 'pirate-plank-two-ropes-boundary.json', '--expect-rope', '--continuation', 'off'],
    ['tools/pirate_natural_plank_oracle.py', '--case', 'natural-plank-nudge', '--candidate',
     'build/oracle/pirate-plank-nudge-recovery/frozen-candidate.json', '--boundary', 'pirate-plank-nudge-boundary.json', '--expect-rope'],
    ['tools/demon_modes_oracle.py', '--case', 'bat'],
    ['tools/demon_modes_oracle.py', '--case', 'grave'],
    ['tools/demon_modes_oracle.py', '--case', 'meatball'],
    ['tools/demon_modes_oracle.py', '--case', 'zombie'],
    ['tools/demon_modes_oracle.py', '--case', 'witch'],
    ['tools/demon_modes_oracle.py', '--case', 'twice'],
    ['tools/demon_modes_oracle.py', '--case', 'vampires'],
    ['tools/space_multiball_rewards_oracle.py', '--case', 'alien'],
    ['tools/space_missions_oracle.py', '--case', 'blam-guard'],
    ['tools/space_multiball_oracle.py', '--case', 'alien'],
    ['tools/pirate_legal_feedback_oracle.py', '--search', 'build/oracle/pirate-legal-feedback-search.json', '--boundary', 'pirate-legal-feedback-boundary.json'],
    ['tools/pirate_legal_feedback_oracle.py', '--search', 'build/oracle/pirate-natural-feedback-search.json', '--boundary', 'pirate-natural-feedback-boundary.json', '--tail-steps', '1200'],
    ['tools/pirate_campaign_finite_probe.py'],
    ['tools/pirate_campaign_magnets_probe.py'],
    ['tools/reborn_retail_oracle.py', '--table', 'pirate', '--steps', '15600', '--inputs',
     'analysis/traces/pirate-natural-crocodile-game.json', '--output', 'build/reborn-playtest/pirate/croc-oracle.json'],
]


def required_choices(script):
    """Static parse: some generators run work at import, so never execute --help."""
    m = re.search(r"add_argument\('(--case|--table)',\s*choices=\[([^\]]+)\][^)]*required=True", script.read_text())
    return (m.group(1), re.findall(r"'([^']+)'", m.group(2))) if m else None


def jobs(only, extra_only=False):
    if extra_only:
        return [list(j) for j in EXTRA]
    result = [list(j) for j in BASE]
    for script in sorted((ROOT / 'tools').glob('*oracle*.py')):
        name = script.name
        if name in SKIP or name == 'pirate_full_tick_oracle.py' or (only and not any(o in name for o in only)):
            continue
        choice = required_choices(script)
        if choice:
            result += [[f'tools/{name}', choice[0], c] for c in choice[1]]
        elif 'required' not in script.read_text():
            result.append([f'tools/{name}'])
    return result + [list(j) for j in EXTRA]


def run(cmd, log):
    t = time.time()
    p = subprocess.run([str(PY), *cmd], cwd=ROOT, capture_output=True, text=True, timeout=7200)
    tail = (p.stdout + p.stderr).strip().splitlines()[-3:]
    log.write(json.dumps(dict(cmd=cmd, rc=p.returncode, s=round(time.time() - t, 1), tail=tail)) + '\n'); log.flush()
    return p.returncode == 0


def prepare_mean():
    if (ROOT / 'build/mean-prepared/pe-data.bin').exists():
        return
    work = ROOT / 'build/mean-demo-import'
    subprocess.run([ROOT / 'tools/slamimport', DEMO / 'SLAMTILT.EXE', DEMO / 'DAT', work], check=True)
    for d in ('mean-prepared', 'mean-minigame-prepared'):
        (work / d).rename(ROOT / 'build' / d)
    subprocess.run(['rm', '-rf', str(work)], check=True)


def main():
    a = argparse.ArgumentParser(); a.add_argument('--jobs', type=int, default=4); a.add_argument('--only', nargs='*')
    a.add_argument('--extra-only', action='store_true', help='Only the explicit EXTRA jobs')
    a.add_argument('--log', type=Path, default=ROOT / 'build/oracle/regen.log'); a = a.parse_args()
    prepare_mean()
    subprocess.run([str(PY), '-I', str(ROOT / 'tools/seed_oracle_candidates.py')], check=True, stdout=subprocess.DEVNULL)
    # Generators also rewrite analysis/ (gitignored, no history): keep a copy
    # and report every changed evidence file afterwards.
    snapshot = ROOT / f'build/analysis-before-{time.strftime("%Y%m%d-%H%M%S")}'
    subprocess.run(['cp', '-a', str(ROOT / 'analysis'), str(snapshot)], check=True)
    a.log.parent.mkdir(parents=True, exist_ok=True)
    pending = jobs(a.only, a.extra_only); rounds = 0
    with a.log.open('a') as log:
        while pending:
            rounds += 1
            with cf.ThreadPoolExecutor(a.jobs) as ex:
                ok = dict(zip(map(tuple, pending), ex.map(lambda c: run(c, log), pending)))
            failed = [list(c) for c, good in ok.items() if not good]
            print(f'round {rounds}: {len(pending) - len(failed)} ok, {len(failed)} failed', flush=True)
            if len(failed) == len(pending):
                break
            pending = failed
    for c in pending:
        print('FAILED', ' '.join(c))
    diff = subprocess.run(['diff', '-rq', str(snapshot), str(ROOT / 'analysis')], capture_output=True, text=True).stdout
    changed = [l for l in diff.splitlines() if l]
    print(f'analysis/: {len(changed)} changed (previous copy: {snapshot.relative_to(ROOT)})')
    for l in changed:
        print('  ', l.replace(str(ROOT) + '/', ''))
    return 1 if pending else 0


if __name__ == '__main__':
    sys.exit(main())
