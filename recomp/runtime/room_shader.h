R"ROOM(
// All coordinates below are in the local texture charts of the moving parts.
// Using the existing interpolated UVs keeps near/far meshes, doors, clipped
// triangles and SS60 poses registered without a second projection path.
float4 roomField(float2 p){
    return woodField.Sample(woodSampler,p/128.);
}
float roomEdge(float x,float period){
    return abs(frac(x/period+.5)-.5)*period;
}
float relief(float d){
    return .60+.40*smoothstep(.025,.27,d)+.094*(1-smoothstep(.03,.18,abs(d-.32)));
}
float3 rushMat(float2 p,float3 straw,float3 dye,float width){
    // p.x crosses the long fabric bindings. The short edges are unbound.
    float4 yarn=roomField(p);
    float edge=roomEdge(p.x,32.);
    float end=roomEdge(p.y,64.);
    float3 reeds=straw*(.977+.85*(yarn.b-.5)+.19*(yarn.a-.5));
    reeds*=.87+.13*smoothstep(0.,3.,min(edge,end));
    float2 q=abs(frac(p*float2(.625,.625))-.5);
    float diamond=1-smoothstep(.025,.112,abs(q.x+q.y-.35));
    float seam=1-smoothstep(.025,.105,abs(edge-1.06));
    float3 brocade=dye*(.87+.42*(yarn.b-.5)) + straw*(.17*diamond+.24*seam);
    float3 result=lerp(brocade,reeds,smoothstep(1.24-width,1.24+width,edge));
    return result*relief(min(edge,end));
}
float3 paperScreen(float2 p,float3 paper,float3 frame,float3 panel){
    // Five columns by seven rows, inset paper, lacquered rails and a kickboard.
    float2 e=abs(p-float2(32,45));
    float2 d=float2(roomEdge(p.x-2,12),roomEdge(p.y-3,12));
    float grid=min(min(d.x,d.y)-.94,min(28.7-e.x,40.6-e.y));
    float w=roomField(p*.68).a;
    float g=roomField(d.x<d.y?p:p.yx).g;
    float3 timber=frame*(.91+.91*(g-.5));
    float3 sheet=paper*(.91+.27*saturate(p.y/88.)+.28*(w-.5));
    sheet*=.74+.26*smoothstep(0.,1.75,grid);
    float3 bars=timber*(.79+.42*smoothstep(-1.1,-.4,grid));
    bars+=paper*.091*(1-smoothstep(.03,.24,abs(grid+.35)));
    float3 screen=lerp(bars,sheet,smoothstep(-.115,.115,grid));
    float base=min(28.-e.x,13.9-abs(p.y-110.8));
    float3 plinth=panel*(.99+.75*(roomField(p.yx).g-.5));
    plinth*=.54+.46*smoothstep(0.,2.,base);
    float3 lower=lerp(timber,plinth,smoothstep(-.14,.14,base));
    lower*=relief(roomEdge(p.y-92.,36.));
    return p.y>89.5 ? lower : screen;
}
float3 roomSurface(VO i,float3 original){
    uint id=(uint)(i.n.w+.5);
    uint pal=i.q.x&0x7ffu;
    uint page=(i.q.y>>16)&15u;
    uint bank=pal|(((uint)(i.a.z/16.)&15u)<<12);
    float2 uv=i.a.yx*1024.;
    float2 aa=max(.042,.47*fwidth(uv));
    float4 sample0=roomField(uv);
    float grain=sample0.g-.5;
    float paper=sample0.a-.5;
    float3 hi=resolve(bank+1u).rgb;
    float3 mid=resolve(bank+3u).rgb;
    float3 result=original;
    switch(id){
    case 11u:{
        float2 p=uv-float2(pal==0x470u?640:832,0);
        bool across=p.x>32 && p.x<160 && (p.y<32 || p.y>96);
        float2 q=across?float2(p.y,p.x-32.):p;
        if(!across && p.x>32 && p.x<160)q.y-=32;
        float3 border=resolve(bank+8u).rgb*float3(.72,.81,1.);
        float3 sill=resolve(bank+4u).rgb*(1.+.99*(roomField(uv.yx).g-.5))*relief(8.-abs(uv.y-680.));
        result=pal==0x460u ? sill : rushMat(q,lerp(mid,hi,.62),border,across?aa.y:aa.x);
        break;
    }
    case 12u:{
        if(pal==0x460u){
            float rim=max(abs(uv.x-832.),abs(uv.y-736.));
            float3 timber=resolve(bank+14u).rgb*(1.03+grain);
            result=lerp(resolve(bank+7u).rgb*(1.+.52*paper),timber,smoothstep(22.,23.,rim))*relief(abs(rim-23.));
            break;
        }
        // A pair of atlas islands surrounds the hatch. Retain the opening and
        // its original depth coverage, even when the movable board is gone.
        float2 p=uv-(page==13u?float2(656,224):float2(496,176));
        float3 plank=mid*(1.+.93*(sample0.r-.5));
        if(page==8u && uv.y>350){ result=plank; break; }
        bool upper=page==13u;
        // The outer four texels overlap the next board. Finish both bindings
        // inside that overlap so the edge cannot jump at the LOD split.
        if(p.x<4 || p.x>124){ result=plank; break; }
        bool central=p.x>=32 && p.x<=96;
        bool crossRow=upper?(p.y>=64 && p.y<96):(p.y>=64 && p.y<96 && p.x<64);
        bool longMat=upper?(central && p.y>=32 && p.y<64):
                    (p.x>=64 && p.x<96 && p.y>=64);
        bool side=upper?(!central && p.y>=96):
                    ((p.x<32 && p.y<32) || (p.x>=96 && p.y<96));
        if(crossRow || longMat || side){
            bool rotated=crossRow || (upper && longMat);
            float2 q=rotated?p.yx:p;
            if(upper && longMat)q.y-=32;
            if(side){
                q.x=p.x<32?(p.x-4.)*(32./28.):(p.x-96.)*(32./28.);
                if(!upper)q.y+=32.;
            }
            if(crossRow)q.y=clamp((q.y-4.)*(128./120.),0.,128.);
            result=rushMat(q,resolve(bank+10u).rgb,resolve(bank+8u).rgb,rotated?aa.y:aa.x);
            break;
        }
        if(central && (upper?p.y>=96:p.y<64)){
            float2 q=abs(p-float2(64,upper?128:0));
            result=resolve(bank+7u).rgb*(1.+.86*grain)*relief(min(32.-q.x,abs(q.y-24.)));
            break;
        }
        result=plank;
        break;
    }
    case 13u:{
        float edge=min(uv.x,384.-uv.x);
        float3 plank=mid*(1.+1.02*(sample0.r-.5));
        result=lerp(resolve(bank+15u).rgb*(1.+grain),plank,smoothstep(12.,12.4,edge))*relief(abs(edge-12.));
        break;
    }
    case 14u:{
        if(pal==0x400u){ result=original*(1.+.70*grain); break; }
        if(pal==0x550u){
            // Use the game's live dial as an inlay, including its calligraphy.
            float tone=original.r/max(hi.r,.001);
            float ink=1.-smoothstep(.49,.63,tone);
            float3 maple=lerp(resolve(bank+13u).rgb,mid,smoothstep(.79,.905,tone));
            float3 inlay=lerp(maple,resolve(bank+10u).rgb,ink);
            result=inlay*(1.+(.75-.49*ink)*grain);
            break;
        }
        result=mid*(1.+.92*(sample0.r-.5));
        break;
    }
    case 15u:{
        // The lower clock chamber has large, framed square panels.
        float2 p=uv-float2(8,448);
        float2 dist=abs(frac(p/124.)-.5)*124.;
        float d=max(dist.x,dist.y);
        float3 facing=lerp(mid,original,.32)*(1.+.44*paper+.28*grain);
        float3 band=resolve(bank+7u).rgb*(1.+.78*(roomField(dist.x>dist.y?p:p.yx).g-.5));
        result=lerp(facing,band,smoothstep(54.,54.35,d))*relief(abs(d-54.))*relief(62.-d);
        break;
    }
    case 16u:{
        if(pal==0x450u || pal==0x4a0u)
            { result=paperScreen(uv-float2(pal==0x450u?0:64,672),mid,resolve(bank+10u).rgb,resolve(bank+14u).rgb); break; }
        if(pal==0x4f0u){ result=resolve(bank+5u).rgb*(1.+(roomField(uv.yx).g-.5))*relief(6.-abs(uv.y-344.)); break; }
        // Preserve the side painting. Rebuild the beams above the shoji.
        if(pal==0x430u || (pal==0x4c0u && uv.x>125)){
            float2 p=uv-float2(pal==0x430u?64:128,pal==0x430u?608:320);
            float rail=min(roomEdge(p.x,32.),roomEdge(p.y,32.));
            float3 red=resolve(bank+5u).rgb*(.18+.85*saturate(p.y/64.))*(1.+.43*paper);
            float3 trim=resolve(bank+2u).rgb*(.65+.64*grain);
            result=lerp(trim,red,smoothstep(1.12,1.35,rail))*(.73+.27*smoothstep(1.,3.,rail));
            break;
        }
        result=original*(1.+.39*paper+.31*grain);
        break;
    }

    case 17u:{
        if(pal==0x4c0u && uv.x<640)
            { result=paperScreen(uv-float2(576,0),mid,resolve(bank+10u).rgb,resolve(bank+9u).rgb); break; }
        if(pal==0x440u || pal==0x4c0u)
            { result=lerp(original,mid,.49)*(1.+.93*grain)*relief(roomEdge(uv.x-2.,15.)); break; }
        if(pal==0x4f0u){ result=mid*(1.+1.07*(sample0.r-.5)); break; }
        if(pal==0x4d0u){
            float2 p=float2(uv.x>380?uv.x-384.:uv.x,uv.y);
            float joint=min(abs(p.x-64.)-2.3,min(abs(p.y-17.)-5.,abs(p.y-30.)-3.));
            joint=min(joint,abs(p.y-61.)-2.4);
            if(p.y>62 && uv.x<380){
                float d=roomEdge(p.x,6.4);
                float w=clamp(aa.x,.14,1.45);
                float rail=min(abs(p.y-81.),abs(p.y-115.));
                float3 dark=lerp(resolve(bank+6u).rgb,mid*.88,1.-smoothstep(1.,2.,rail));
                result=lerp(hi*(1.+grain),dark,smoothstep(.96-w,.96+w,d));
                break;
            }
            float3 plaster=resolve(bank+10u).rgb*(1.+.48*paper)*(.57+.43*smoothstep(0.,6.,joint));
            result=lerp(mid*(1.+grain),plaster,smoothstep(-.16,.16,joint));
            break;
        }
        result=original*(1.+.83*grain);
        break;
    }
    case 18u:{ // Ship. The recessed deck and the raised sections have different texel densities.
        float2 p=uv;
        if(page==0u)p+=float2(640,-370);
        if(p.x<400.)p=(p-float2(272,16))*(128./96.);
        float4 oak=roomField(p);
        float seam=roomEdge(p.x,16.);
        float ends=roomEdge(p.y+floor(p.x/16.)*43.,128.);
        float2 pin=float2(seam-1.62,ends-2.1);
        float nail=1.-smoothstep(.27,.49,length(pin));
        float wear=smoothstep(.38,.68,oak.a);
        float3 timber=resolve(bank+8u).rgb*(.99+1.12*(oak.r-.5)+.068*wear);
        timber=lerp(timber,dot(timber,float3(.22,.67,.11)).xxx,.085);
        result=lerp(timber,mid*.57,nail*.85);
        break;
    }
    case 19u:{ // Preserve the ship's original emblem and add woven wool and a bound edge.
        float2 p=uv-float2(448,575.5);
        float edge=60.2-max(abs(p.x),abs(p.y));
        float along=abs(p.x)>abs(p.y)?p.y:p.x;
        float stitch=roomEdge(along,1.33);
        float border=(1.-smoothstep(.10,.24,abs(edge-1.04)))*smoothstep(.05,.24,stitch);
        float3 wool=original*(1.04+1.13*(sample0.b-.5)+.14*paper);
        float nap=roomEdge(along,1.6);
        wool+=resolve(bank+6u).rgb*.28*(1.-smoothstep(.18,.45,nap))*saturate(2.-edge);
        wool+=resolve(bank+5u).rgb*(.11*max(0.,sample0.b-.45)+.48*border);
        result=wool*relief(edge);
        break;
    }
    case 20u:{ // Alternating grain on the kimono room's square parquet.
        if(pal==0x460u){
            result=original*(1.+.97*(roomField(uv.yx).r-.5));
            break;
        }
        float2 p=uv-float2(0,uv.y>755 && uv.y<882 && uv.x>894?756.:0.);
        float2 square=frac(p/64.)*64.;
        float2 d=min(square,64.-square);
        bool turn=fmod(floor(p.x/64.)+floor(p.y/64.),2.)>.5;
        float2 q=turn?p.yx:p;
        float4 cut=roomField(q);
        float seam=min(d.x,d.y);
        float inlay=1.-smoothstep(.04,.22,abs(seam-1.44));
        float3 base=lerp(original,turn?resolve(bank+7u).rgb:hi,.24);
        float3 oak=base*(1.025+1.29*(cut.g-.5)+.18*paper);
        oak+=hi*(.12*inlay+.043*smoothstep(.51,.64,cut.g));
        result=oak*relief(seam*1.08);
        break;
    }
    case 21u:{ // Harbour. Preserve the irregular outline of the wooden boardwalk.
        float3 dry=resolve(bank+11u).rgb;
        float wood=1.-smoothstep(.54,.82,original.r/max(.001,dry.r));
        // One tile spans 800 world units. The two chart banks overlap by
        // a few texels, and the waterfront strip is rotated a quarter turn.
        float2 q=uv.x>=790.?float2(735.-uv.y,uv.x-800.):uv-float2(544.,544.);
        float4 soil=roomField(q*(128./187.5));
        float3 sand=lerp(original,dry,.66)*(1.+1.31*(soil.r-.5)+.14*(soil.b-.5));
        float2 board=uv.x<740.?uv:uv.yx;
        float3 planks=lerp(original,resolve(bank+2u).rgb,.32)*(1.08+1.35*(roomField(board*.68).g-.5));
        result=lerp(sand,planks,wood);
        break;
    }
    case 22u:{ // Mottled calcite and dark veins, following the native cave pattern.
        float4 rock=roomField(uv*.48);
        float patina=saturate((original.g-mid.g*.62)/max(.001,mid.g*.5));
        float3 moss=resolve(bank+11u).rgb;
        float3 stone=lerp(moss,hi,patina);
        float vein=smoothstep(.605,.78,rock.a);
        result=lerp(original,stone,.33)*(1.+.93*(rock.b-.5)+.39*paper);
        result=lerp(result,hi,vein*.22*patina);
        break;
    }
    case 23u:{ // Riveted square panels beneath the first cellar.
        float2 p=uv-float2(133.,133.);
        float2 d=abs(frac(p/float2(124.67,123.)+.5)-.5)*float2(124.67,123.);
        float inset=min(d.x,d.y);
        float4 metal=roomField(uv*.78);
        float3 face=lerp(original,mid,.26)*(1.+.37*(metal.r-.5)+.65*(metal.b-.5));
        float3 bar=resolve(bank+15u).rgb*(1.03+.5*(metal.g-.5));
        float3 panel=lerp(bar,face,smoothstep(5.4,5.85,inset))*relief(abs(inset-5.55));
        float corner=max(d.x,d.y);
        float2 stud=d-5.;
        float radius=length(stud);
        float3 joint=resolve(bank+11u).rgb*(1.15+.55*(metal.b-.5));
        joint=lerp(joint,resolve(bank+13u).rgb*(1.-.22*(stud.x+stud.y)),1.-smoothstep(1.,1.4,radius));
        result=lerp(joint*relief(abs(radius-1.49)),panel,smoothstep(8.7,9.1,corner));
        break;
    }
    case 24u: // Gilt medallion.
    case 25u: // Painted seal.
    case 26u:{ // Ivory relief.
        // Follow the original painting through every fade. Derivatives provide
        // a narrow relief along the live silhouette, never outside the mesh.
        float tone=dot(original,float3(.26,.62,.12));
        float ridge=clamp((ddx(tone)*.52+ddy(tone))*.76,-.17,.17);
        float4 rock=roomField(uv*.58);
        float veins=rock.a-.5;
        float reliefTone=.83*(rock.b-.5)+.30*veins;
        float3 trim=original;
        if(id==24u){
            float gold=saturate((original.r-original.b)*2.);
            trim*=1.+reliefTone*.77+.17*(sample0.r-.5);
            trim+=original*gold*(.105+.19*smoothstep(.48,.69,rock.b));
        }else if(id==25u){
            trim*=1.+reliefTone*.74+.36*(sample0.r-.5);
        }else{
            trim*=1.+reliefTone*.73+.16*(sample0.r-.5);
            trim=lerp(trim,hi,.18*smoothstep(.6,.8,rock.a));
        }
        result=trim*(1.+ridge);
        break;
    }
    }
    return result;
}
)ROOM"
