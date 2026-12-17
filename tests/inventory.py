"""Audit the scoped candidate set against local VT data and archived P1 traces."""
from pathlib import Path
import csv,collections
import numpy as np
from inputs import moves
root=Path(__file__).resolve().parents[1]
out=root/'docs'
reuse=root/'lab/legacy/Trails-Opacity/lab/reuse'
legacy=list(csv.reader((reuse/'trail-inventory.csv').open(encoding='utf-8-sig')))[1:]
old={int(l[1],16):l for l in legacy}
assert len(legacy)==len(old)==305
more='66A 66B 66AB 8~A 9~B 33B 6A 2A 4B 2B 236A 214A 623A 421B 421A CD'.split()
who={'0':'霸王丸','44':'娜可露露','66':'莉姆露露','2444':'橘右京','424':'色','4244':'牙神幻十郎','444':'加尔福特','666':'风间火月','6666':'风间苍月','4266':'服部半藏','42':'柳生磐马'}
labels={}
def bank(lo,hi,name):
    assert (hi-lo)%7==0
    for id in range(lo,hi+1,7):
        assert id not in labels
        labels[id]=name
bank(0x03d202,0x03d279,'弧月斩')
bank(0x07adf7,0x07b1e7,'145 块批处理')
bank(0x07b322,0x07b4c6,'霸王丸·天霸封神斩 4632+AB')
bank(0x07b6da,0x07b74a,'光翼刃')
bank(0x07b862,0x07b8e7,'辻风')
for i in range(8):
    first=0x07b91f+42*i
    bank(first,first+35,f'通用第{i+1}组')
bank(0x4792,0x4825,'橘右京·胧刀 236+B')
bank(0x486b,0x4913,'橘右京·细雪 214+A')
bank(0x7b7ba,0x7b7dd,'橘右京·燕返 空中236+B')
bank(0x7bad1,0x7baed,'色·露祓 236+A')
bank(0x7b5f3,0x7b655,'色·天咆轮·阳 / 沙喇 623+B')
bank(0x7b65c,0x7b69b,'色·天咆轮·阴 / 双鹫 623+B → 4+B')
bank(0x7ba6f,0x7baca,'色·雫狩 236+A → B')
bank(0x7b8ee,0x7b918,'罗刹霸王丸·连环刚破追加 214+A → 214+B')
assert len(labels)==413 and len(labels.keys()-old.keys())==125
allids=sorted(old.keys()|labels.keys())
def fmt(n):return f'0x{n:06X}'
hits=collections.defaultdict(list)
for code,name in who.items():
    for suffix,seq in [('',moves),('more',more)]:
        path=reuse/(code+'base'+suffix)/'run.log'
        for l in path.read_text(errors='ignore').splitlines():
            if not l.startswith('[fx]'):continue
            _,frame,model,flag,mat,page,addr=l.split()
            i=int(model,16)
            k=(int(frame)-2720)//124
            if i not in allids or int(flag,16)&256 or not 0<=k<len(seq):continue
            hits[i].append(f'{name} {seq[k]} @{frame} ({path.parent.name})')
rom=np.vstack([np.stack([np.fromfile(root/f'lab/buildLocal/roms/sams64/002-vt0{i+1}a.{17+i}',dtype='<u2') for i in range(j,j+3)],axis=1) for j in [0,3]]).ravel()
rows=[]
for i in allids:
    h=rom[3*i:3*i+21].astype(int)
    addr=(h[0]+65536*h[2])*3
    assert h[6] and addr+9<=len(rom)
    t,a,b=map(int,rom[addr:addr+3])
    row,col=map(int,rom[addr+7:addr+9]//32)
    if i in old:assert [a,b,row,col]==[int(x,16) for x in old[i][2:4]]+list(map(int,old[i][4:6]))
    elif 0x7b322<=i<=0x7b4c6:assert (t,a,b)==(4,0x9285,0x4000)
    elif i>=0x7b6da:assert (t,a,b)==(4,0x8206,0x4000)
    else:
        material=0x8204 if 0x486b<=i<=0x4913 and (i-0x486b)//7%5==1 else 0x9206
        assert t in (4,14) and (a,b)==(material,0x4000)
    n=0
    uniform=True
    for q in (0,1,3,4):
        p=(h[q]+65536*h[2])*3
        for _ in range(h[q+6]):
            n+=1
            typ,mat,page=map(int,rom[p:p+3])
            uniform &= (typ,mat,page)==(4,a,b)
            assert typ in (4,14,36,46,5,15,135,151,215,199,134,150,182,198,214), (hex(i),typ)
            p+=6+(1 if typ>=128 else 3)*(9 if typ in [5,15,135,151,215,199] else 6)
    if 0x7b322<=i<=0x7b4c6:assert uniform
    status='已接入' if i in labels else '待核对'
    label=labels.get(i,'')
    rows.append([status,label,fmt(i),f'0x{a:04X}',f'0x{b:04X}',row,col,n,'是' if uniform else '否','旧清单' if i in old else f'补录第{a&15}页',' | '.join(hits[i])])
assert len(rows)==430 and sum(r[0]!='已接入' for r in rows)==17
print(len(rows),collections.Counter(r[0] for r in rows),'nonuniform',sum(r[8]=='否' for r in rows))
for file,part in [('models.csv',rows),('pending.csv',[r for r in rows if r[0]!='已接入'])]:
    with (out/file).open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.writer(f,lineterminator="\n")
        w.writerow(['合并版状态','归类','模型编号','首面材质','子页','原始首顶点行','原始首顶点列','面数','全为同材质子页的04面','来源','历史22轮P1脚本输入窗口及帧号（只作线索）'])
        w.writerows(part)
for group in sorted(set(r[1] for r in rows)):
    subset=[r for r in rows if r[1]==group]
    print(group or 'unknown',len(subset),sum(bool(r[-1]) for r in subset),[r[-1][:60] for r in subset if r[-1]][:1])
