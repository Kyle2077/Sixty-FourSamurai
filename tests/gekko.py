"""Exercise native Sogetsu summons, then cast Gekko. No RAM edits or NVRAM writes."""
from concurrent.futures import ThreadPoolExecutor
import os
import subprocess
import sys
from inputs import root, script
from fire import move

def replay(name):
    level, button = int(name[0]), name[1]
    out = root/'lab'/'gekko-replay'/tag/name
    out.mkdir(parents=True, exist_ok=True)
    # Do not force full POW. It fills all three slots on the first summon.
    keys = script('6666', []) + ''.join(move(2820+i*140, '4214A') for i in range(level))
    keys += move(3300, '6236'+button)
    powered = bool(level and button == 'B')
    start = 3346 if powered else 3338
    samples = [3298, start+8, start+20, start+28, start+38, start+50]
    env = dict(os.environ, SS64_DUMP_HD='1', SS64_TRACE_GEKKO='1',
               SS64_TRACE_EFFECT_ALPHA='1', SAMS_PRACTICE='timer=1,h1=1,h2=1')
    env.pop('SS64_ORIGINAL_GEKKO', None)
    exe = (root/'lab/buildLocal' if tag=='live' else root/'lab'/('build'+tag))/'SamuraiShodown64.exe'
    args = [str(exe), '--roms', str(root/'lab/buildLocal/roms'), '--headless', '--no-sound',
            '--no-nvram', '--input-script', keys, '--frames', '3430', '--dump-dir', '.',
            '--dump-frames', ','.join(map(str,samples))]
    with (out/'run.log').open('wb') as log:
        subprocess.run(args, cwd=out, env=env, stderr=log, check=True, timeout=240)
    lines = (out/'run.log').read_text(errors='ignore').splitlines()
    poses = [s.split() for s in lines if s.startswith('[gekko]')]
    assert [int(s[5]) for s in poses]==list(range(23)), name
    assert int(poses[0][1])==start and poses[0][3]==('856E' if powered else '855C'), name
    scale = (.4,.8,.7,1.)[level if powered else 0]
    assert all(float(s[6])==scale for s in poses), name
    def balls(frame):
        return sum(0x5450<=int(s.split()[2],16)<0x5514 for s in lines
                   if s.startswith(f'[effect-alpha] {frame} '))
    assert balls(3298)==level and balls(3420)==(0 if powered else level), name
    assert not any('Gekko unavailable' in s for s in lines)
    assert all((out/f'frame_{n:05d}.png').exists() for n in samples)
    print(name,scale,balls(3298),balls(3420),flush=True)

if __name__=='__main__':
    tag = sys.argv[1] if len(sys.argv)>1 else 'live'
    with ThreadPoolExecutor(4) as pool:
        list(pool.map(replay,sys.argv[2:] or ['0B','1B','2B','3B','1A','2A','3A','0A']))
