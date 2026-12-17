"""SS64 Slash Genjuro Sanrensatsu. Replays don't write NVRAM or play audio."""
from inputs import root, script
from concurrent.futures import ThreadPoolExecutor
import os, sys, re, subprocess

def slash_chain(times, block):
    s=script('4244',[])+'2620=p1right;2690=;'
    if block:s+='2708=p2right;'
    for t,direction in zip(times,('p1right','p1left','p1right')):
        for n,buttons in ((t-8,'p1down'),(t-4,'p1down,'+direction),
                          (t,direction+',p1b2'),(t+4,'')):
            keys=','.join(filter(None,(buttons,'p2right' if block else '')))
            s+=f'{n}={keys};'
    return s

def replay(name):
    d=root/'lab'/'sanren'/tag/name
    d.mkdir(parents=True,exist_ok=True)
    times=[2720,2758,2799]
    if name=='late':times=[2720,2764,2822]
    if name=='stop':times=times[:1]
    if name=='two':times=times[:2]
    s=slash_chain(times,name=='guard')
    if name=='far':s=s.replace('2620=p1right;', '2620=p1left;')
    if name=='bust':s=s.replace('1800=p1b1,p2b1;1806=;','1800=p1right;1808=;1840=p1b1,p2b1;1846=;')
    if name=='normal':s=script('4244',['B','236A'])
    delay=0
    if name=='p2':
        delay=400
        s=s[:s.index('1510=')]+s[s.index('1510='):s.index('1564=')].replace('p1','p2')+s[s.index('1700='):s.index('2620=')]+s[s.index('2620='):].replace('p1','p2').replace('right','R').replace('left','right').replace('R','left')
        s=re.sub(r'(2[678]\d\d)=',lambda m:str(int(m[1])+delay)+'=',s)
    base=0x3dbd0+0x2d8*(name=='p2')
    watch=[base+i for i in [1,3,9,0x72,0x73,0x74,0x75,0x76,0x77,0x7b,0x80,0x81,0x82,0x83,0x84,0x85,0x86,0x87,0x8b,0x255,0x257]]+[0x3dc43,0x3df1b,0x3df1a,0x3e0ae,0x3e0af]
    env=dict(os.environ,SS64_TRACE_SANREN='1',SS64_DUMP_HD='1',SS64_TRACE_FX='1',BURIKI_WATCH=','.join('%x'%i for i in sorted(set(watch))))
    frames=[n+delay for n in (2744,2745,2746,2748,2752,2756,2760,2764,2768,2770,2774,2780,2798,2799,2800,2804,2808,2812,2816,2820,2822,2824,2828,2834,2846,2848,2850,2852,2854,2856,2858,2860,2862,2864,2868,2872,2876)]
    exe=(root/'lab/buildLocal' if tag=='live' else root/'lab'/('build'+tag))/'SamuraiShodown64.exe'
    args=[str(exe),'--roms',str(root/'lab/buildLocal/roms'),'--headless','--no-sound','--no-nvram','--frames',str(2912+delay),'--input-script',s,'--dump-dir','.','--dump-frames',','.join(map(str,frames))]
    with (d/'run.log').open('wb') as log:
        subprocess.run(args,cwd=d,env=env,stderr=log,timeout=300,check=True)
    lines=(d/'run.log').read_text(errors='ignore').splitlines()
    cuts=[s.split() for s in lines if s.startswith('[cut]')]
    sweeps=[s.split() for s in lines if s.startswith('[sweep]')]
    arc=[s.split() for s in lines if s.startswith('[rin]')]
    first=name not in ('bust','guard','normal')
    second=name not in ('bust','stop','far','normal')
    last=second and name!='two'
    assert all(x[2]==('P2' if name=='p2' else 'P1') for x in cuts+sweeps+arc),name
    # First intact card, before the split by nine animation updates.
    onset={'fast':(2745,2799),'late':(2745,2805),'p2':(3146,3200),'guard':(None,2799),'far':(2753,None)}
    for index,active in enumerate((first,second),1):
        if active and name in onset:
            start=next(int(x[1]) for x in cuts if int(x[3])==index)
            assert start==onset[name][index-1],(name,index,start)
        # The 3D packet is submitted one frame before its card is displayed.
        group=[x for x in sweeps if int(x[3])==index]
        poses=[0x07B973+7*i for i in (0,1,2,2,3,3,4,5)]
        assert [int(x[4],16) for x in group]==(poses if active else []),(name,index,group)
        if active:
            card=next(int(x[1]) for x in cuts if int(x[3])==index)
            assert [int(x[1]) for x in group]==list(range(card-1,card+15,2)),name
            direction=(1 if index==1 else -1)*(-1 if name=='p2' else 1)
            assert all(int(x[5])==direction for x in group),(name,group)
        ages=[int(x[4]) for x in cuts if int(x[3])==index]
        expected=[i//2 for i in range(32)] if active else []
        if name=='far' and active:expected[18:18]=[9,9]  # empty split pose
        assert ages==expected,(name,index,ages)
    assert [int(x[3]) for x in arc]==(list(range(1,11)) if last else []),name
    models=[0x07B6DA+7*i for i in (1,3,4,5,7,9,11,12,14,15)]
    assert [int(x[4],16) for x in arc]==(models if last else []),name
    assert all((d/f'frame_{n:05d}.png').is_file() for n in frames)
    print(name,len(cuts),len(sweeps),len(arc),flush=True)

if __name__=='__main__':
    tag=sys.argv[1] if len(sys.argv)>1 else 'live'
    with ThreadPoolExecutor(4) as pool:list(pool.map(replay,sys.argv[2:] or ['fast','late','guard','p2','stop','two','bust','far','normal']))
