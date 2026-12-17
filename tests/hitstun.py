"""SS64 offline chain checks. Run python tests/hitstun.py [build tag] from the integrated tree."""
from concurrent.futures import ThreadPoolExecutor
import os
import re
import subprocess
import sys
from inputs import root, script

# Each tuple checks the defender's reaction at the specified frame. Native
# special blocks still chip, so HP changes alone cannot identify a true combo.
cases = {
    'haoh-fast': ([2720, 2730, 2764], {2738:'right'}, [(2753,0x44),(2789,0x46)]),
    'gen-fast': ([2720, 2764, 2822], {2744:'left',2804:'right'}, [(2743,0x46),(2803,0x65),(2861,0x7a)]),
    'haoh-late': ([2720, 2730, 2765], {2738:'right'}, [(2753,0x44),(2791,0x126)]),
    'gen-late2': ([2720, 2765], {2744:'left'}, [(2743,0x46),(2805,0x125)]),
    'gen-late3': ([2720, 2764, 2823], {2744:'left',2804:'right'}, [(2803,0x65),(2863,0x123)]),
    'haoh-stop': ([2720, 2730], {2738:'right'}, [(2753,0x44),(2783,0x10f)]),
    'gen-stop': ([2720], {2744:'left'}, [(2743,0x46),(2789,0x10f)]),
    'gen-stop2': ([2720, 2758], {2744:'left',2798:'right'}, [(2797,0x65),(2841,0x10f)]),
    # Finish 236+B on the turn itself and on either side of it.
    **{f'gen-turn-{n}-fast': ([2720,2758,2797+n], {2744:'left',2798:'right'},
                              [(2797,0x65),(2849,0x7a)]) for n in (1,2,3)},
    'gen-turn-no-b': ([2720,2758,2799], {2744:'left',2798:'right'}, [(2797,0x65),(2841,0x10f)]),
    'gen-turn-wrong': ([2720,2758,2799], {2744:'left',2798:'right'}, [(2797,0x65),(2841,0x10f)]),
    'gen-turn-no-diag': ([2720,2758,2799], {2744:'left',2798:'right'}, [(2797,0x65),(2841,0x10f)]),
}

def controls(gen, times, guard, name=''):
    steps = {2620:'p1right',2690:''}
    for i, t in enumerate(times):
        if gen:
            forward = 'p1left' if i == 1 else 'p1right'
            steps.update({t-8:'p1down', t-4:'p1down,'+forward, t:forward+',p1b2'})
        else:
            steps[t] = 'p1b1' if i < 2 else 'p1b2'
        steps[t+4] = ''
    if name == 'gen-turn-no-b':
        steps[2799] = 'p1right'
    elif name == 'gen-turn-wrong':
        steps[2795], steps[2799] = 'p1down,p1left', 'p1left,p1b2'
    elif name == 'gen-turn-no-diag':
        del steps[2795]
    s = script('4244' if gen else '0', [])
    p1 = p2 = ''
    for f in sorted(set(steps) | set(guard)):
        p1 = steps.get(f, p1)
        if f in guard:
            p2 = 'p2' + guard[f]
        s += str(f) + '=' + ','.join(filter(None,(p1,p2))) + ';'
    return s

def run(name):
    gen = name.startswith('gen')
    times, guard, expected = cases[name]
    watch = '3dbd1,3dbd9,3dc42,3dc43,3df1a,3df1b,3df4b,3e0ae,3e0af'
    log = dest / (name+'.log')
    env = dict(os.environ, BURIKI_WATCH=watch)
    env.pop('BURIKI_POKE',None)
    with log.open('wb') as file:
        subprocess.run([str(exe),'--roms',str(root/'lab/buildLocal/roms'),'--headless','--no-sound',
                        '--no-nvram','--frames','2880','--input-script',controls(gen,times,guard,name)],
                       cwd=dest,env=env,stderr=file,timeout=240,check=True)
    events = {}
    for f,a,v in re.findall(r'\[watch\] frame (\d+): 80([0-9A-F]+) = ([0-9A-F]+)',log.read_text(errors='replace')):
        events.setdefault(int(f),{})[int(a,16)] = int(v,16)
    ram = {}
    frames = {}
    rin = False
    for f in range(2880):
        ram.update(events.get(f,{}))
        if f >= 2720:
            frames[f] = (ram[0x3df1a]*256+ram[0x3df1b],ram[0x3df4b])
            rin |= (ram[0x3dc42],ram[0x3dc43]) == (0x85,0xb0)
    ok = (ram[0x3dbd1],ram[0x3dbd9]) == (2 if gen else 0,0)
    actual = [(f,hex(frames[f][0])) for f,_ in expected]
    ok &= all(frames[f][0] == action for f,action in expected)
    if name.endswith('fast'):
        ok &= all(frames[f][1] == 6 for f in range(expected[0][0],expected[-1][0]+1))
    if name.startswith('gen-turn-'):
        ok &= rin == name.endswith('fast')
    print('PASS' if ok else 'FAIL', name, actual, flush=True)
    return ok

if __name__ == '__main__':
    tag = sys.argv[1] if len(sys.argv)>1 else 'live'
    exe = (root/'lab/buildLocal' if tag=='live' else root/'lab'/('build'+tag))/'SamuraiShodown64.exe'
    dest = root/'lab'/'chain-tests'/tag
    dest.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(4) as pool:
        results = list(pool.map(run, sys.argv[2:] or cases))
    sys.exit(0 if all(results) else 1)
