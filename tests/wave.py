"""HD replay probes for both Lotus chains and the two Suichuha styles."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import os
import statistics
import subprocess
import sys
from fire import move
from inputs import root, script


def replay(case):
    lotus = case in ('lotus', 'awake')
    right = case == 'p2'
    s = script('6666', [])
    if lotus or case == 'bust':
        s = s.replace('1800=p1b1,p2b1;1806=;', '1800=p1right;1808=;1840=p1b1,p2b1;1846=;')
    if right:
        pick = ''.join(f'{1510+i*18}=p2right;{1516+i*18}=;' for i in range(5))
        s = s[:s.index('1510=')] + pick + s[s.index('1700='):]
    if lotus:
        s += '3370=p1right;3430=;'
        if case == 'awake':
            s += '3460=p1down;3466=;3474=p1down;3478=p1down,p1b1,p1b2;3486=;'
            commands = [(120,'6236A'),(154,'B'),(195,'B'),(244,'B'),(300,'B'),(354,'6236AB')]
        else:
            commands = [(0,'6236A'),(34,'B'),(76,'6236B')]
        s += ''.join(move(3460+n, cmd) for n,cmd in commands)
        frames = [f+(120 if case=='awake' else 0) for f in (3536,3544,3552,3558,3562,3566,3572,3576,3580,3586)]
    else:
        if case == 'stock':
            s += move(2920,'4214A')
        keys = move(3460,'63214AB')
        if right:
            keys = keys.replace('p1','p2').replace('right','L').replace('left','right').replace('L','left')
        s += keys
        frames = [3532,3534,3542,3550,3558,3562,3566,3574,3580,3586,3590,3596,3600,
                  3610,3618,3622,*range(3629,3643,2),3646,3656,3664,3674,3686,3694]
    env = dict(os.environ, SS64_TRACE_GEKKO='1', SS64_PROFILE_JETS='1', SS64_DUMP_HD='1',
               SAMS_PRACTICE='timer=1,h1=1,h2=1,g1=1,g2=1')
    env.pop('SS64_ORIGINAL_WATER_WAVE', None)
    d = root/'lab'/'wave'/tag/case
    d.mkdir(parents=True,exist_ok=True)
    exe = (root/'lab/buildLocal' if tag=='live' else root/'lab'/('build'+tag))/'SamuraiShodown64.exe'
    args = [str(exe),'--roms',str(root/'lab/buildLocal/roms'),'--headless','--no-sound','--no-nvram',
            '--input-script',s,'--frames',str(3970 if case=='awake' else 3800),
            '--dump-dir','.','--dump-frames',','.join(map(str,frames))]
    with (d/'run.log').open('wb') as log:
        subprocess.run(args,cwd=d,env=env,stderr=log,timeout=300,check=True)
    lines = (d/'run.log').read_text(errors='ignore').splitlines()
    assert not any('failed' in s or 'unavailable' in s for s in lines if s.startswith('[hd]'))
    assert all((d/f'frame_{n:05d}.png').is_file() for n in frames)
    jets = [s.split() for s in lines if s.startswith('[gekko]')]
    assert all(int(j[2])==int(right) for j in jets),case
    expected = 1 if lotus else 8
    assert Counter(int(j[5]) for j in jets)==Counter({n:expected for n in range(23 if lotus else 31)}),case
    assert max(Counter(j[1] for j in jets).values())==expected,case
    times = [s.split() for s in lines if s.startswith('[jet-gpu]')]
    peak = [float(row[-2]) for row in times if row[2]=='8']
    print(case,len(jets),'samples',len(peak),'peak frames',
          f'{statistics.median(peak):.3f} ms median' if peak else '',flush=True)


if __name__=='__main__':
    tag = sys.argv[1] if len(sys.argv)>1 else 'live'
    with ThreadPoolExecutor(4) as pool:
        list(pool.map(replay,sys.argv[2:] or ['lotus','awake','slash','bust','stock','p2']))
