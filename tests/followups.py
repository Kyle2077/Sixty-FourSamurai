"""Offline P1/P2 checks for the 46 unscaled 9205 blocks."""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from inputs import script, root

out = root / 'lab' / 'followups'
cases = {
    'slash': (0x7b5f3, 25, [2740, 2746, 2758, 2770, 2794, 2798, 2806, 2824]),
    'bust': (0x7b5f3, 25, [2758, 2798, 2806]),
    'hunt': (0x7ba6f, 14, [2780, 2792, 2796, 2798, 2800, 2804]),
    'jar': (0x7b8ee, 7, [3050, 3054, 3058, 3060, 3064, 3188]),
    'hunt2': (0x7ba6f, 14, [3194, 3198, 3202]),
}

def command(t, move):
    keys = script('0', [move]).split('2406=;')[1]
    return re.sub(r'(27\d\d)=', lambda m: str(int(m[1])+t-2720)+'=', keys)

def inputs(name):
    s = script('0' if name == 'jar' else '424', [])
    if name in ('bust', 'jar'):
        s = s.replace('1800=p1b1,p2b1;1806=;', '1800=p1right;1808=;1840=p1b1,p2b1;1846=;')
    if name == 'jar':
        # Break the jar, then repeat the follow-up at two different timings.
        return s + ''.join(command(*pair) for pair in [
            (2720,'214A'), (2840,'214A'), (2876,'214B'), (2906,'6AB'), (2936,'421AB'),
            (3000,'214A'), (3020,'214B'), (3130,'214A'), (3160,'214B')])
    if name == 'hunt2':
        s = s[:s.index('1510=')]+'1510=p2left;1516=;1528=p2down;1534=;'+s[s.index('1700='):]
        return s + command(3120,'214A').replace('p1','p2') + '3150=p2b2;3154=;'
    if name == 'hunt':
        return s + command(2720,'236A') + '2750=p1b2;2754=;'
    return s + command(2720,'6236B') + '2760=p1left,p1b2;2764=;'

def run(name):
    start, count, frames = cases[name]
    d = out / tag / name
    d.mkdir(parents=True, exist_ok=True)
    samples = [f for t in frames for f in (t,t+1)]
    env = dict(os.environ, SS64_DUMP_HD='1', SS64_TRACE_FX='1',
               SAMS_PRACTICE='g1=1,timer=1', SAMS_OBJDUMP='.:'+','.join(map(str,samples)),
               BURIKI_WATCH='3dbd3,3deab,3dc42,3dc43,3df1a,3df1b')
    if tag == 'before':
        env['SS64_ORIGINAL_FOLLOWUPS'] = '1'
    args = [str(root/'lab/buildLocal/SamuraiShodown64.exe'), '--roms', str(root/'lab/buildLocal/roms'),
            '--no-sound','--headless','--no-nvram','--frames',str(max(frames)+40),
            '--input-script',inputs(name),'--dump-dir','.', '--dump-frames',','.join(map(str,frames))]
    with (d/'run.log').open('wb') as log:
        subprocess.run(args, stderr=log, cwd=d, env=env, timeout=420, check=True)
    def events(folder):
        return [l for l in (folder/'run.log').read_text(errors='ignore').splitlines()
                if l.startswith(('[watch]', '[fx]'))]
    log = events(d)
    seen = {int(l.split()[2],16) for l in log if l.startswith('[fx]') and
            int(l.split()[1])>=2720 and bool(int(l.split()[3],16)&256)==name.endswith('2')}
    assert set(range(start,start+count*7,7)) <= seen, (name, sorted(map(hex,seen)))
    if tag != 'before':
        ref = out/'before'/name
        assert log == events(ref), name
        meshes = list(ref.glob('*.obj'))
        assert meshes, name
        for mesh in meshes:
            for suffix in ('.obj','.parts','.pal'):
                assert mesh.with_suffix(suffix).read_bytes() == (d/mesh.name).with_suffix(suffix).read_bytes(), mesh
        for ext in ('png','bmp'):
            changed = [f for f in frames if (d/f'frame_{f:05d}.{ext}').read_bytes()
                       != (ref/f'frame_{f:05d}.{ext}').read_bytes()]
            assert changed, (name,ext)
            print(name,ext,changed,flush=True)
    print(tag,name,count,'models OK',flush=True)

if __name__ == '__main__':
    tag = sys.argv[1]
    with ThreadPoolExecutor(3) as pool:
        list(pool.map(run, sys.argv[2:] or cases))
