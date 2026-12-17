"""Water material regression with the original Gekko. See gekko.py for the HD jet."""
from inputs import root,script
from fire import move
from concurrent.futures import ThreadPoolExecutor
import os,sys,subprocess

cases={
 'keepB':[(0,'623B'),(196,'6236B')],
 'moonA':[(0,'623A'),(196,'6236A')],
 'float':[(0,'236A'),(196,'236B'),(396,'63214AB')],
 'bWave':[(0,'236A'),(200,'236B'),(400,'8~236A'),(620,'8~236B'),(850,'63214AB')],
 'hide':[(0,'214A'),(190,'214B'),(380,'214C'),(580,'8~214C')],
 'stock':[(0,'4214A'),(190,'4214A'),(380,'4214A'),(580,'236A'),(810,'623B')],
 'bLotus':[(0,'6236A'),(34,'B'),(76,'6236B'),(310,'623A'),(332,'B'),(364,'623B')],
 'pWater':[(0,'623B'),(200,'236B'),(420,'4214A'),(620,'63214AB')],
 'nearB':[(0,'623B'),(244,'6236B')],
 'bFull':[(0,'22AB'),(120,'6236A'),(154,'B'),(195,'B'),(244,'B'),(300,'B'),(354,'6236AB')],
 'bAir':[(0,'8~214C'),(205,'8~236B'),(420,'6236B')],
 'pKeep':[(0,'6236B'),(220,'236A')],
 'hideC':[(0,'214C'),(220,'8~214C'),(450,'214A')],
 'normal':[(0,'B'),(120,'AB'),(260,'2AB'),(410,'8~B'),(590,'66B')],
}
def replay(name):
    seq=cases[name]
    right=name.startswith('p')
    t=2920
    s=script('6666',[])
    if name.startswith('b'):
        s=s.replace('1800=p1b1,p2b1;1806=;','1800=p1right;1808=;1840=p1b1,p2b1;1846=;')
    if right:
        s=s[:s.index('1510=')]+''.join(f'{1510+18*i}=p2right;{1516+18*i}=;' for i in range(5))+s[s.index('1700='):]
    if name.startswith(('bLotus','bFull','near')):s+='2830=p1right;2890=;'
    keys=''.join(move(t+n,cmd) for n,cmd in seq)
    if name=='bFull':keys=keys.replace('2920=p1down;2924=;2928=p1down,p1b1,p1b2;2936=;', '2920=p1down;2926=;2934=p1down;2938=p1down,p1b1,p1b2;2946=;')
    if right:keys=keys.replace('p1','p2').replace('right','L').replace('left','right').replace('L','left')
    d=root/'lab'/'water'/tag/name
    d.mkdir(parents=True,exist_ok=True)
    env=dict(os.environ,SS64_TRACE_FX='1',SS64_TRACE_EFFECT_ALPHA='1',SS64_DUMP_HD='1',SAMS_PRACTICE='timer=1,h1=1,h2=1,g1=1,g2=1',BURIKI_WATCH='3dbd3,3dc42,3dc43,3dc57,3deab,3df1a,3df1b,3df2f,3e0ae,3dd85')
    stop=t+seq[-1][0]+(370 if seq[-1][1]=='63214AB' else 195)
    frames=list(range(t+16,stop,10 if name in ('keepB','nearB','moonA') else 20))
    args=[str(exe),'--roms',str(root/'lab/buildLocal/roms'),'--no-sound','--headless','--no-nvram','--frames',str(stop),'--input-script',s+keys,'--dump-dir','.','--dump-frames',','.join(map(str,frames))]
    # Keep the KF1 control images meaningful, including the original trailing spray.
    env['SS64_ORIGINAL_GEKKO']='1'
    env['SS64_ORIGINAL_WATER_WAVE']='1'
    with (d/'run.log').open('wb') as f:subprocess.run(args,cwd=d,env=env,stderr=f,timeout=350,check=True)
    print(name,'done',flush=True)
if __name__=='__main__':
    tag=sys.argv[1]
    exe=(root/'lab/buildLocal' if tag=='live' else root/'lab'/('build'+tag))/'SamuraiShodown64.exe'
    with ThreadPoolExecutor(4) as pool:list(pool.map(replay,sys.argv[2:] or cases))
