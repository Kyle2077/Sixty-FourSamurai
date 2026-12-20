cbuffer CastPose : register(b3){
 float4 Xr,Yr,Zr,Proj,Depth,Bank,Xh,Yh,Zh;
};
cbuffer Reference : register(b4){float4 refPal[256];};
Texture2D<float4> guide:register(t8);
Texture2D<float4> under:register(t9);
SamplerState brush:register(s6);
struct ActorIn {float4 p:POS;float4 a:ATTR;float4 b:AUX;float4 c:SMOOTHN;float4 d:JOINT;};
struct ActorOut {
 float4 pos:SV_Position;float2 uv:TEXCOORD0;float3 loc:TEXCOORD1;
 float3 normal:TEXCOORD2;float3 tuned:TEXCOORD3;float h:TEXCOORD4;float dist:TEXCOORD5;
 nointerpolation float tag:TEXCOORD6;
};
float3 rotateA(float3 v){return float3(dot(Xr.xyz,v),dot(Yr.xyz,v),dot(Zr.xyz,v));}
float3 rotateB(float3 v){return float3(dot(Xh.xyz,v),dot(Yh.xyz,v),dot(Zh.xyz,v));}
ActorOut cvs(ActorIn vert){
 ActorOut o;
 float3 p=vert.p.xyz;
 float3 A=float3(Xr.w,Yr.w,Zr.w)*32768.;
 float3 B=float3(Xh.w,Yh.w,Zh.w)*32768.;
 float3 eye=A+rotateA(p);
 int block=(int)Bank.z;
 if(block==0x142 && Bank.y>0){
    eye=lerp(B+rotateB(vert.d.xyz),eye,vert.c.w);
    // Recover the moving strand in head coordinates for profile clearance.
    float3 delta=eye-B;
    float3 q=delta.x*Xh.xyz+delta.y*Yh.xyz+delta.z*Zh.xyz;
    float y=q.y;
    float fine=vert.p.w;
    float cap=9.08+(.014+.011*smoothstep(0.,8.,10.-y))*(y-10.5)*(y-10.5);
    cap+=fine*(3.6*smoothstep(9.,17.,y)-2.1);
    float f=smoothstep(.74,.985,abs(Zh.z))*smoothstep(-11.,5.,y)*smoothstep(0.,13.,31.-y);
    float pull=log(1.+exp((q.x-cap)*.81))/.81+(1.-smoothstep(5.,11.,q.x))*3.48*smoothstep(0.,10.,20.-y);
    eye+=rotateB(float3(-pull,0.,sign(q.z)*fine*2.4)*f);
 }
 if((block==0xe24||block==0xe32)&&Bank.y>0){
    float side=block==0xe24?-1.:1.;
    float fly=vert.p.w-3.;
    float t=p.y, s=1.-t;
    float3 P=A+rotateA(float3(4.7,9.3,0.));
    float3 joint=B+rotateB(float3(.75,0.,0.));
    float3 Q=joint+rotateA(float3(6.+1.9*fly,11.,(-.66-3.18*fly)*side));
    float3 S=joint+rotateB(float3(-2.3+2.2*fly,-9.,(2.65-3.55*fly)*side));
    float3 T=B+rotateB(float3(7.+fly,-23.+6.*fly,(-3.7-.5*fly)*side));
    float3 lateral=normalize(lerp(float3(Xr.z,Yr.z,Zr.z),float3(Xh.z,Yh.z,Zh.z),t))*side;
    float3 depth=normalize(lerp(float3(Xr.x,Yr.x,Zr.x),float3(Xh.x,Yh.x,Zh.x),t));
    float thick=(2.39*s+3.33*s*t)*min(1.,s*6.)*(1.-.785*fly);
    eye=P*s*s*s+3.*Q*s*s*t+3.*S*s*t*t+T*t*t*t+thick*(lateral*p.x+depth*p.z);
 }
 // The visor interpolates between the two approved tilt extremes.
 if(block==0x3c6)eye+=rotateA(vert.d.xyz)*saturate((Zr.y-.095)/.572);
 if((block==0x41a||block==0x421)&&Bank.y>0&&vert.c.w>.5)
    eye=B+rotateB(vert.d.xyz);
 eye/=32768.;
 float w=-eye.z;
 float2 xy=eye.xy*Proj.xy+eye.z*Proj.zw+float2(1,-1)*Depth.zw*w/256.;
 o.pos=float4(xy.x/wide,xy.y,(eye.z*Depth.x+Depth.y+w)*.5,w);
 o.h=0;if(casting>0)o.pos=castPoint(eye,o.h);
 o.dist=w;o.normal=rotateA(vert.a.xyz);o.tuned=rotateA(vert.c.xyz);
 o.loc=vert.b.yzw;o.uv=float2(vert.a.w,vert.b.x);o.tag=vert.p.w;
 return o;
}
static float3 L,aim;
static int k;
static float yaw,facing,headTilt;
static const int mode=3;
static const float3 trial=float3(.97,1.,1.);
float3 dye(uint slot){return resolve(((uint)Bank.x+slot)&2047).rgb;}
float3 atlasColor(float2 st){
 float2 p0=floor(st-.5), f=frac(st-.5);
 float3 col=0;
 [unroll]for(int j=0;j<4;j++){
   int2 offset=int2(j&1,j>>1);
   int2 co=int2(p0)+offset;
   uint slot=texel(PAGE,false,co.x,co.y);
   col+=refPal[slot].rgb*(offset.x?f.x:1.-f.x)*(offset.y?f.y:1.-f.y);
 }
 return col;
}
