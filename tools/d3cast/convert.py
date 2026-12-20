"""Translate the final head-local paint programs to separate SM5 pixel shaders."""
import os,re,sys
from pathlib import Path
here=Path(__file__).resolve().parent
runtime=here.parents[1]/'recomp/runtime'
lab=Path(os.environ['D3LAB'])
shared=(here/'cast.hlsl').read_text(encoding='utf-8-sig')
for who in (sys.argv[1] if len(sys.argv)>1 else 'nguahsroky'):
    raw=(lab/(who+'.glsl')).read_text()
    src=raw[raw.index('float sat(' if who in 'naroky' else 'const vec3 '):]
    src=src[:src.rindex(' frag=')]
    src=re.sub('uniform [^;\\n]+;','',src)
    src=src.replace('void main(){','''float4 cps(ActorOut pin,out float4 outline:SV_Target1,out float4 faceTag:SV_Target2):SV_Target0{
 outline=0;faceTag=0;
 float2 uv=pin.uv;
 L=pin.loc;k=int(Bank.z);
 float3 n=pin.normal,E=pin.tuned;
 yaw=CAST_YAW;
 aim=float3(-Zr.z,-Yr.x,Zr.x);headTilt=Zr.y;
 facing=Bank.y>0?Zh.x:Zr.x;
 ''').replace('CAST_YAW',{'g':'Xr.x','u':'k==0x8c?saturate((-Yr.x-.12)/.52):pin.tag','n':'pin.tag','a':'pin.tag','h':'pin.tag','s':'pin.tag','r':'pin.tag','o':'pin.tag','k':'pin.tag','y':'pin.tag'}[who])
    program=shared
    if who in 'rok':
        head={'r':'0xca2','o':'0x74d','k':'0x571'}[who]
        src=src.replace('bool head=k==0x74d;','')
        src=src.replace('if(mode==3){','bool head=k=='+head+'; if(mode==3){')
        for tex,offset in [('guide',''),('orn','.5+')]:
            src=src.replace('textureLod('+tex+',uv/1024.,0.)','guide.SampleLevel(brush,float2(uv.x/1024.,'+offset+'clamp(uv.y,.5,1023.5)/2048.),0.)')
        if who=='o':
            program=program.replace(' eye/=32768.;',(here/'sogetsu.hlsl').read_text()+'\n eye/=32768.;')
            start=src.index('      if(passID')
            end=src.index('   }else if(id<48)',start)
            src=src[:start]+'''      if(Bank.w==1. && head && x>17. && y<39.)discard;
      if(Bank.w==2. && (k==0x79a||head&&x>17.&&y<39.)){
         float4 fg=under.Load(int3(pin.pos.xy,0));
         if(fg.a>9./32.){
            float feature=1.-smoothstep(.23,.64,fg.r);
            float opacity=lerp(k==0x79a?.22*smoothstep(9.,15.,fg.a*32.):.11,.95,feature);
            D=lerp(D,fg.rgb,opacity);
         }
      }
'''+src[end:]+' if(head && g==8.)faceTag=float4(D,saturate(x/32.));\n'
        src=src.replace('k==0xcf6','(k==0xcf6||k==0xdac)').replace('k==0xc9b','(k==0xc9b||k==0xcfd)')
    if who=='y':
        src=src.replace('vec2(10.)','vec2(10.,10.)')
        src=src.replace('int id=int(', 'bool head=k==0x922; int id=int(')
        src=src.replace('k==0x94c', '(k==0x94c||k==0x953||k==0x961||k==0x96f||k==0x9b5)')
        src=src.replace('k==0x937', '(k==0x937||k==0x95a||k==0x968||k==0x976)')
    if who=='a':
        src=re.sub(r' ivec2 slot=.*\n','',src)
        src=src.replace('texelFetch(ids,slot,0).r','texel(PAGE,false,int(uv.x),int(uv.y))')
        src=src.replace('textureLod(atlas,texUV,0.).rgb','atlasColor(uv)').replace('textureLod(guide,texUV,0.)','guide.SampleLevel(brush,texUV,0.)')
        src=src.replace('bool head=k==0x1ff;','').replace('if(mode==3){','bool head=k==0x1ff;\n if(mode==3){')
    if who=='s':
        src=src.replace('if(mode==3){','bool head=k==0xa17;\n if(mode==3){')
        # Reuse the approved mesh for the game's facial expression swaps.
        src=src.replace('bool head=k==0xa17;', 'bool head=k==0xa17||(k>=0xa80&&k<=0xa9c)||k==0xb05;')
        src=src.replace('if(k==0xa17){','if(head){').replace('obi=k==0x9ca','obi=k==0x9ca||k==0xa33')
        src=src.replace('||k>=0xaa3;', '||(k>=0xa56&&k<=0xa79)||k>=0xaa3;')
        src=src.replace(' if(y<3.6||x<10.)return D;', ''' if((k==0xa80||k==0xa9c)&&w<.86&&abs(y-top+.045)<.33*bell(w/.86))D=y>top-.18?milk:terra;
 if(y<3.6||x<10.)return D;''')
        src=src.replace(' float topLid=', ''' if(k==0xa8e||k==0xa9c||(k==0xa80&&u>0.)){
    float lid=6.67-.123*t+.328*max(0.,t-3.1);
    float width=bell((b-5.)/3.51);
    if(abs(V-brow)<.209*bw)D=ink;
    if(V>lid&&V<lid+.61*width)D=warm;
    if(abs(V-lid)<.237*width)D=ink;
    return D;
 }
 float topLid=''')
        src=src.replace('if(length(p-vec2(.407', '''if(k==0xb05)D=lerp(float3(.103,.11,.148),float3(.865,.88,.91),saturate(dot(D,float3(.26,.67,.07))*1.55));
       if(length(p-vec2(.407''')
        # One packed texture holds both the dye guide and the two ornaments.
        src=src.replace('textureLod(guide,uv/1024.,0.)','guide.SampleLevel(brush,float2(uv.x/1024.,clamp(uv.y,.5,1023.5)/2048.),0.)')
        src=src.replace('textureLod(orn,uv/1024.,0.)','guide.SampleLevel(brush,float2(uv.x/1024.,.5+clamp(uv.y,.5,1023.5)/2048.),0.)')
    if who=='h':
        src=src.replace('if(mode==3){','bool head=k==0x3c6;\n if(mode==3){')
        src=re.sub(r'\bflash\b','shineGold',src)
    src=src.replace('textureLod(atlas,uv/1024.,0.).rgb','atlasColor(uv)').replace('textureLod(guide,uv/1024.,0.)','guide.SampleLevel(brush,uv/1024.,0.)')
    src=src.replace('textureLod(atlas,pos/1024.,0.).r','guide.SampleLevel(brush,pos/1024.,0.).a')
    src=src.replace('texelFetch(ids,ivec2(uv.xy)&1023,0).r','texel(PAGE,false,int(uv.x),int(uv.y))').replace('texelFetch(ids,ivec2(pos)&1023,0).r','texel(PAGE,false,int(pos.x),int(pos.y))')
    src=src.replace('vec3 c=atlasColor(uv);','if(casting>0)return float4(density(pin.h),0,0,1);\\n vec3 c=atlasColor(uv);')
    if who=='u':
        src=src.replace('if(underPass){','if(k==0x8c){').replace('frag=vec4(a/12.,y/40.,D.r,tag);','faceTag=vec4(a/12.,y/40.,D.r,tag);').replace('   return;','')
        src=src.replace('texelFetch(behind,ivec2(gl_FragCoord.xy),0)','under.Load(int3(pin.pos.xy,0))')
    src=re.sub(r'\bline\b','stroke',src)
    src=re.sub(r'\bvec[234]\(([01]\.)\)',r'(\1)',src)
    src=re.sub(r'^const vec','static const vec',src,flags=re.M)
    for old,new in [('vec','float'),('mix(','lerp('),('fract(','frac('),('\\n','\n')]:src=src.replace(old,new)
    text=('#define PAGE '+{'n':'0','g':'1','u':'1','h':'2','s':'12','r':'13','o':'3','k':'3','y':'12','a':'(Bank.z>=61440.?14:2)'}[who]+'\n#define LOW_FRINGE\n#define NO_BLUSH\n'+program+src+'''
 // Apply live player dyes relative to the approved palette, including hit flashes.
 float3 live=dye(id),base=refPal[id].rgb;
 float3 shift=live-base;
 float change=smoothstep(.105,.36,length(shift));
 float3 skinSample=dye(SKIN_SLOT);
 bool flash=skinSample.b>skinSample.r*1.16 || skinSample.g>skinSample.r*1.16 || min(skinSample.g,skinSample.b)>.90;
 if(id>0 && g!=8. && !head && g!=3. && g!=2.)
    D=lerp(D,saturate(D+shift),change);
 if(flash)D=lerp(D,live,.78);
 if(scene==3 && roundIndex>=1)D*=float3(.80,.865,.945);
 else if(scene==3 || (scene==10 && roundIndex<1))D*=float3(1.035,.953,.868);
 else if(scene==10)D*=float3(.92,1.,.88);
 else if(scene==15)D*=float3(.97,1.,1.05);
 outline=float4(frac(pin.dist*64.),g/10.,float(head?195:(k&255))/255.,1.);
 return float4(saturate(D),1.);
}
'''.replace('SKIN_SLOT',{'n':'145','a':'74','s':'38','r':'6','o':'8','k':'8'}.get(who,'5')))
    if who=='n':text=text.replace('bool head=k==0xd0c;','').replace('if(mode==3){','bool head=k==0xd0c;\n if(mode==3){')
    # Give the face its own outline ID so the jaw separates from neck and fringe.
    if who in 'roky':text=text.replace('head?195:', 'head?(g==8.?195:196):')
    (runtime/('cast_'+who+'.h')).write_text('// Generated by tools/d3cast/convert.py\nR"CAST(\n'+text+')CAST"\n')
