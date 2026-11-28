#!/usr/bin/env python3
"""Mean race minigame: lifted original code in slamslice vs. the Original.

Replays the natural legal-input route (analysis/traces/mean-race-natural-original.json,
found by search in the Original Retail context; entry at tick 13436) and compares
every tick of ball/lifecycle/lamp/pose/global state, all SFX/music requests and
every engine +0x94 tracker period call against the Original reference
(tools/reborn_retail_oracle.py --table mean --inputs ...).
"""
import json,os,subprocess,sys,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
    slamslice,prepared,dat,route,reference=map(Path,sys.argv[1:6])
    ref=json.loads(reference.read_text());n=ref['tick_count']
    assert json.loads(route.read_text())['inputs']==ref['inputs'],'Reference built from a different route'
    assert ref['pitch_calls'],'Route never reaches the race minigame'
    with tempfile.TemporaryDirectory() as w:
        trace,audio=Path(w)/'trace.json',Path(w)/'audio.json'
        env=dict(os.environ,SDL_VIDEO_DRIVER='dummy',SDL_AUDIO_DRIVER='dummy')
        subprocess.run([slamslice,'mean',prepared,dat,'--trace',trace,'--audio','--audio-trace',audio,'--frames',str(n//4),
                        '--presentation','--replay-only','--replay',route],check=True,env=env,stdout=subprocess.DEVNULL)
        actual=json.loads(trace.read_text());sound=json.loads(audio.read_text())
    for vector in ['states','lifecycle','highscore_sha256','lamp_sha256','ball_pool_sha256','poses','globals']:
        extra=len(ref[vector])-n
        if actual[vector]!=ref[vector][:n+extra]:
            first=next(i for i,(a,b) in enumerate(zip(actual[vector],ref[vector])) if a!=b)
            sys.exit(f'{vector} differs at {first}')
    assert sound['events']==[e for e in ref['audio_events'] if e[0]<n],'audio requests differ'
    assert [list(e) for e in sound['period_events']]==ref['pitch_calls'],'engine pitch calls differ'
    print(f'Mean race route {n} steps: state, {len(sound["events"])} audio requests, {len(ref["pitch_calls"])} pitch calls identical to Original')
if __name__=='__main__':main()
