#!/usr/bin/env python3
"""Rebuild the frozen native search candidates below build/ from tracked traces.

The original searches are not rerun: their accepted legal-input routes are
recorded in analysis/traces. The oracle generators then re-execute these
routes in original code; tools/regen_oracle.py checks that the resulting
states/timing/lifecycle hashes equal the tracked ones.
"""
import json, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
T = ROOT / 'analysis/traces'

# candidate path -> (tracked trace, field used for the native candidate length)
CANDIDATES = {
    'build/oracle/pirate-natural-croc/frozen-candidate.json': ('pirate-natural-crocodile-game.json', 'source_native_steps'),
    'build/oracle/pirate-natural-plank/frozen-candidate.json': ('pirate-natural-plank-game.json', 'source_native_steps'),
    'build/oracle/pirate-legal-cave/candidate.json': ('pirate-legal-cave-game.json', None),
    'build/oracle/pirate-magna-key-search/best-candidate.json': ('pirate-magna-key-reward.json', None),
    'build/oracle/pirate-plank-natural-rope/frozen-candidate.json': ('pirate-natural-plank-rope.json', 'source_native_steps'),
    'build/oracle/pirate-plank-natural-two-ropes/frozen-candidate.json': ('pirate-natural-plank-two-ropes.json', 'source_native_steps'),
    'build/oracle/pirate-plank-nudge-recovery/frozen-candidate.json': ('pirate-natural-plank-nudge.json', 'source_native_steps'),
    'build/demon-legal-candidate.json': ('demon-legal-game-rewards.json', None),
    # verify_pirate_acceptance.CASES: case -> sweep policy index
    'build/oracle/pirate-acceptance-sweep/policy-5.json': ('pirate-acceptance-nudge.json', 'source_steps'),
    'build/oracle/pirate-acceptance-sweep/policy-7.json': ('pirate-acceptance-tilt.json', 'source_steps'),
    'build/oracle/pirate-acceptance-sweep/policy-8.json': ('pirate-acceptance-multiball.json', 'source_steps'),
}
FEEDBACK_SEARCH = 'build/oracle/pirate-legal-feedback-search.json build/oracle/pirate-natural-feedback-search.json'


def seed(target, trace, steps_key):
    d = json.loads((T / trace).read_text())
    c = dict(inputs=d['inputs'], diagnostic_shots=d.get('diagnostic_shots', []),
             tick_count=d.get(steps_key) or d.get('source_policy', {}).get('steps') or d['tick_count'])
    if 'source_policy' in d:
        c['policy'] = d['source_policy']
    if target == 'build/demon-legal-candidate.json':
        # The tracked trace continues past the candidate (initials, F1).
        end = next(m['tick'] for m in d['milestones'] if m['label'] == 'first_natural_score')
        c.update(tick_count=end, inputs=[e for e in d['inputs'] if e['tick'] < end])
    if 'acceptance-sweep' in target:
        # The sweep's own milestone digest is not tracked; the original run
        # is checked against the tracked trace hashes instead.
        c['result'] = dict(status='TWO_FINITE_GAMES', milestones=d['milestones'])
    out = ROOT / target
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(c, separators=(',', ':')) + '\n')
    return out


def seed_feedback_search():
    """Policies of the tracked legal-feedback traces, split by the boundary that lists them."""
    outs = []
    for name, boundary in (('legal', 'pirate-legal-feedback-boundary.json'), ('natural', 'pirate-natural-feedback-boundary.json')):
        cases = json.loads((ROOT / 'analysis' / boundary).read_text())['cases']
        policies = [json.loads((T / f'pirate-{c}.json').read_text())['source_policy'] for c in cases]
        out = ROOT / f'build/oracle/pirate-{name}-feedback-search.json'
        out.write_text(json.dumps(dict(policies=policies), separators=(',', ':')) + '\n')
        outs.append(out)
    return outs


def seed_planet_success():
    """Steering keys added on top of the planet-rewards prefix, up to six levels complete."""
    d = json.loads((T / 'space-planet-success-rewards.json').read_text())
    old = json.loads((ROOT / 'build/oracle/space-modes/planet-rewards.json').read_text())
    end = next(m['tick'] for m in d['milestones'] if m['label'] == 'six_levels_complete')
    known = [json.dumps(e, sort_keys=True) for e in old['inputs']]
    inputs = []
    for e in d['inputs']:
        k = json.dumps(e, sort_keys=True)
        if k in known: known.remove(k)
        elif e['tick'] < end: inputs.append(e)
    out = ROOT / 'build/oracle/space-planet-success/candidate.json'
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(dict(inputs=inputs, tick_count=end), separators=(',', ':')) + '\n')
    return out


def main(names):
    if (ROOT / 'build/oracle/space-modes/planet-rewards.json').exists() and (not names or any('planet' in n for n in names)):
        print(seed_planet_success().relative_to(ROOT))
    if not names or any(n in FEEDBACK_SEARCH for n in names):
        for out in seed_feedback_search():
            print(out.relative_to(ROOT))
    for target, (trace, key) in CANDIDATES.items():
        if not names or any(n in target for n in names):
            print(seed(target, trace, key).relative_to(ROOT))


if __name__ == '__main__':
    main(sys.argv[1:])
