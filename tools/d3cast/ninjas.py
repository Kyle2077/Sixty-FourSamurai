from pathlib import Path
import os,sys,subprocess,re
from concurrent.futures import ThreadPoolExecutor
root=Path(os.environ['D3ROOT'])
lab=Path(os.environ['D3LAB'])
sys.path.insert(0,str(Path(__file__).resolve().parents[3]/'tests'))
from inputs import script
def run(name):
    mode=not name.endswith('-off')
    p1,p2=name[:2]
    sel={'a':'444','h':'4266','s':'424','x':''}
    keys=script(sel[p1],['AB','8~AB','214A' if p1=='a' else '236B'])
    if p2!='x':
        # P2 starts two steps to the left of P1.
        buttons={'6':'right','4':'left','2':'down'}
        p2keys=''.join(f'{f}=p2{buttons[b]};{f+6}=;' for f,b in zip(range(1588,1700,18),{'a':'4','h':'6266','s':'624'}[p2]))
        keys=keys.replace('1700=',p2keys+'1700=')
    folder=lab/sys.argv[2]/name
    folder.mkdir(parents=True,exist_ok=True)
    frames='2708,2709,2764,2858,2984,3008' if 's' in name[:2] else '2709,2710,2773,2877,3001'
    length=3030
    if p2=='s':
        # Shiki's stage opens with a longer scripted exchange.
        length=4350
        frames='2709,3200,3404,3640,3755,3900,4050,4190,4300'
        keys=re.sub(r'(\d+)=',lambda m:str(int(m[1])+560 if int(m[1])>=2720 else int(m[1]))+'=',keys)
    elif p1=='s':
        frames+=',2873,2875'
    args=[sys.argv[1],'--roms',str(root/'roms'),'--headless','--no-sound','--no-nvram','--frames',str(length),'--input-script',keys,'--dump-dir','.','--dump-frames',frames]
    for k,v in [('enhanced_graphics',1),('hd_characters',1),('haoh_d3',int(mode)),('fights_60fps',1)]:
        args.extend(['--set',f'{k}={v}'])
    env=dict(os.environ,SS64_DUMP_HD='1',SS64_LOG_60='1',SS64_TEST_HAOH_LOG='1',BURIKI_WATCH='3dbd1,3dea9',SAMS_DROP_SNDCMD='01')
    with (folder/'run.log').open('wb') as out:
        subprocess.run(args,cwd=folder,env=env,stdout=out,stderr=out,timeout=200,check=True)
    log=(folder/'run.log').read_text(errors='replace')
    print(name,[l for l in log.splitlines() if 'RAM fingerprint' in l or '[D3]' in l][:10],flush=True)
    assert '[stop] reached' in log and not re.search('error X|unknown setting|HD draw failed|HD capture failed|CRASH|FATAL',log,re.I)
    assert all((folder/f'frame_{int(i):05d}.png').is_file() for i in frames.split(','))
    if mode:
        for side,player in enumerate([p1,p2],1):
            if player=='x':continue
            parts={'a':['1311FF','25F9FD'],'h':['1313C6','131413','13141A','131421'],
                   's':['1319CA','1319FB','131A17','131A10','131A2C','131A3A','131A41','131A48','131A4F']}
            for part in parts[player]:
                assert re.search(f'P{side} {part} .*mid=1',log),(side,part)
            if player=='s':
                if p2=='s':assert 'P2 131B05' in log
                else:assert 'P1 131AB1' in log and 'P1 131ABF' in log
            assert 'actor '+{'a':'4','h':'5','s':'6'}[player]+' GPU ready' in log
    else:assert '[D3] actor' not in log
    return re.search(r'RAM fingerprint (\w+)',log)[1]
with ThreadPoolExecutor(2) as pool:
    result=dict(zip(sys.argv[3:],pool.map(run,sys.argv[3:])))
for key,fp in result.items():
    if key+'-off' in result:
        assert fp==result[key+'-off']
        d=lab/sys.argv[2]
        for f in (d/key).glob('frame_*.bmp'):
            assert f.read_bytes()==(d/(key+'-off')/f.name).read_bytes()
            assert f.with_suffix('.png').read_bytes()!=(d/(key+'-off')/f.with_suffix('.png').name).read_bytes()
        print(key,'matched RAM and software, different GPU frames')
