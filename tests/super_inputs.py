"""Compare the executed action and command selector against vanilla 4632+AB replays."""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from inputs import root, script

# Fighter, selection, native Slash/Bust action and command selector.
cases = [(0, '0', (0x80d5, 0x80d5), 0x44), (2, '4244', (0x26, 0x24), 0x44),
         (3, '2444', (0x27, 0x27), 0x43)]

def run(args):
    (fighter, who, actions, selector), bust, enabled, new, power, side = args
    cmd = '236BC' if new else '4632AB'
    name = f'{fighter}-{bust}-on{enabled}-{cmd}-pow{power}-p{side}'
    s = script(who, [cmd]).replace('2720=', '2620=p1right;2682=;2720=')
    if fighter == 3 and not new:  # Ukyo's original motion needs neutral after back.
        s = s.replace('2724=p1right;', '2722=;2724=p1right;')
    if bust:
        s = s.replace('1800=p1b1,p2b1;1806=;', '1800=p1right;1808=;1840=p1b1,p2b1;1846=;')
    if side == 2:
        s = s.replace('1700=', '1530=p1left,p2right;1536=;1700=')
        start = s.index('2620=')
        s = s[:start] + s[start:].replace('p1','p2').replace('right','left')
    base = 0x3dbd0 + (side-1)*0x2d8
    watch = ','.join('%x' % (base+i) for i in (1,9,0x5b,0x72,0x73,0x22f,0x2b1,0x2b3))
    env = dict(os.environ, SAMS_PRACTICE=f'g1={power},g2={power},timer=1', BURIKI_WATCH=watch)
    log = out/(name+'.log')
    with log.open('wb') as f:
        subprocess.run([str(exe), '--roms', str(root/'lab/buildLocal/roms'), '--headless', '--no-sound',
                        '--no-nvram', '--frames', '2790', '--set', f'supers_236bc={enabled}',
                        '--input-script', s], cwd=out, env=env, stderr=f, check=True, timeout=160)
    state = {}
    seen = set()
    for line in log.read_text(errors='replace').splitlines():
        m = re.match(r'\[watch\] frame (\d+): 80([0-9A-F]+) = ([0-9A-F]+)', line)
        if not m: continue
        frame, addr, value = int(m[1]), int(m[2],16)-base, int(m[3],16)
        state[addr] = value
        if frame >= 2720:
            seen.add((state[0x72]*256+state[0x73], state[0x5b]))
    actual = (actions[bust], selector) in seen
    ok = (state[1],state[9]) == (fighter,bust) and actual == bool(power and new == enabled)
    print('PASS' if ok else 'FAIL', name, 'super' if actual else 'no super',
          '' if ok else (state, sorted(seen)), flush=True)
    return ok

if __name__ == '__main__':
    tag = sys.argv[1] if len(sys.argv)>1 else 'live'
    exe = (root/'lab/buildLocal' if tag=='live' else root/'lab'/('build'+tag))/'SamuraiShodown64.exe'
    out = root/'lab'/'super-input'/tag
    out.mkdir(parents=True,exist_ok=True)
    jobs = [(c,b,e,n,1,1) for e,n in ((1,1),(1,0),(0,0),(0,1)) for c in cases for b in (0,1)]
    jobs += [(cases[0],0,1,1,1,2), (cases[0],0,1,1,0,1)]
    with ThreadPoolExecutor(5) as pool:
        results = list(pool.map(run,jobs))
    print(sum(results), '/', len(results))
    sys.exit(0 if all(results) else 1)
