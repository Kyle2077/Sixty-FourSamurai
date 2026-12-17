"""Isolated fire and smoke replays with no audio or NVRAM writes."""
from inputs import root,script
from concurrent.futures import ThreadPoolExecutor
import os,subprocess,sys,re

# Times relative to a neutral stance. Multiple inputs in a row probe followups.
cases={
 'sBase':[(0,'236A'),(180,'236B'),(370,'623A'),(570,'623B'),(780,'63214AB')],
 'sStock':[(0,'4214A'),(150,'4214A'),(310,'4214A'),(470,'4214B'),(660,'236B'),(860,'623B')],
 'bBase':[(0,'236B'),(185,'214A'),(350,'214B'),(540,'4214B'),(730,'63214AB')],
 'sNormal':[(0,'A'),(70,'B'),(150,'AB'),(240,'3B'),(340,'2B'),(440,'8~AB'),(580,'66B'),(740,'46B'),(760,'B'),(780,'B')],
 'bSpecial':[(0,'4214B'),(185,'6236A'),(213,'B'),(241,'6236B'),(440,'63214AB')],
 'bDouble':[(0,'22AB'),(145,'222AB'),(305,'A'),(466,'B'),(630,'6236A'),(648,'B'),(665,'B'),(685,'6236B')],
 'bSix':[(0,'6236A'),(26,'B'),(45,'6236B'),(215,'623A'),(240,'B'),(266,'623B'),(480,'6236A'),(520,'B'),(556,'6236B')],
 'sNearAlt':[(0,'6236C'),(28,'6236B'),(50,'6236B'),(80,'6236B'),(110,'6236B'),(340,'63214AB')],
 'bFury':[(0,'22AB'),(122,'222AB'),(270,'A'),(432,'B'),(560,'66'),(670,'236B')],
 'pFire':[(0,'236B'),(190,'623A'),(380,'63214AB')],
 'bRoad266':[(0,'22AB'),(120,'6236A'),(148,'B'),(210,'B'),(266,'6236B'),(328,'6236AB'),(394,'22AB')],
}
def move(t,cmd):
    seq=script('0',[cmd]).split('2406=;')[1]
    return re.sub(r'(27\d\d)=',lambda m:f'{int(m[1])+t-2720}=',seq)
def run(name):
    right=name.startswith('p')
    seq=cases[name]
    t=2920
    s=script('666',[])
    if name.startswith('b'):
        s=s.replace('1800=p1b1,p2b1;1806=;','1800=p1right;1808=;1840=p1b1,p2b1;1846=;')
    if right:
        s=s[:s.index('1510=')]+''.join(f'{1510+18*i}=p2right;{1516+18*i}=;' for i in range(4))+s[s.index('1700='):]
    if name in ('sNearAlt','bRoad266'):
        s+='2830=p1right;2890=;'
    inputs=''.join(move(t+n,cmd) for n,cmd in seq)
    if name=='bFury' or 'Road' in name:
        inputs=re.sub(r'(\d+)=p1down;\d+=;\d+=p1down,p1b1,p1b2;\d+=;',lambda m:''.join(f'{int(m[1])+t}={k};' for t,k in [(0,'p1down'),(6,''),(14,'p1down'),(18,'p1down,p1b1,p1b2'),(26,'')]),inputs)
    if name=='bFury':
        inputs=inputs[:inputs.index('3042=')]+''.join(f'{3042+t}={k};' for t,k in [(0,'p1down'),(4,''),(8,'p1down'),(12,''),(16,'p1down'),(20,'p1down,p1b1,p1b2'),(26,'')])+inputs[inputs.index('3190='):]
    if name=='bDouble':inputs=inputs.replace('2920=p1down;2924=;2928=p1down,p1b1,p1b2;2936=;', '2920=p1down;2926=;2934=p1down;2938=p1down,p1b1,p1b2;2946=;')
    if right:inputs=inputs.replace('p1','p2').replace('right','L').replace('left','right').replace('L','left')
    s+=inputs
    d=root/'lab'/'fire'/tag/name
    d.mkdir(parents=True,exist_ok=True)
    env=dict(os.environ,SS64_TRACE_FX='1',SS64_TRACE_EFFECT_ALPHA='1',SS64_DUMP_HD='1',SAMS_PRACTICE='timer=1,h1=1,h2=1,g1=1,g2=1',BURIKI_WATCH='3dbd3,3dc42,3dc43,3dc57,3deab,3df1a,3df1b,3df2f,3e0ae,3dd85')
    stop=t+seq[-1][0]+(380 if seq[-1][1]=='63214AB' else 190)
    frames=list(range(t+40,stop,38))
    args=[str(exe),'--roms',str(root/'lab/buildLocal/roms'),'--no-sound','--headless','--no-nvram','--frames',str(stop),'--input-script',s,'--dump-dir','.','--dump-frames',','.join(map(str,frames))]
    with (d/'run.log').open('wb') as f:subprocess.run(args,cwd=d,env=env,stderr=f,timeout=360,check=True)
    print(name,'done',flush=True)
if __name__=='__main__':
    tag=sys.argv[1]
    exe=(root/'lab/buildLocal' if tag=='live' else root/'lab'/('build'+tag))/'SamuraiShodown64.exe'
    with ThreadPoolExecutor(4) as pool:list(pool.map(run,sys.argv[2:] or cases))
