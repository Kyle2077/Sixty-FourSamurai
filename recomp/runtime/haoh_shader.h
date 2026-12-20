// HD-only Haohmaru pass. POS.w is material, ATTR.xyz is the normal,
// ATTR.w / AUX.x are UV and AUX.yzw are the local sculpt coordinates.
const char* kHaohShader=R"HAOH(
cbuffer PoseData:register(b3){
 float4 rowX,rowY,rowZ,proj,depthOff,bank,thighX,thighY,thighZ;
};
struct HIn {float4 p:POS;float4 a:ATTR;float4 b:AUX;};
struct HOut {float4 pos:SV_Position;float h:TEXCOORD3;float3 n:NORMAL;float eyeDepth:TEXCOORD4;float2 uv:TEXCOORD0;float3 local:TEXCOORD1;nointerpolation uint mat:TEXCOORD2;};
HOut hvs(HIn i){
 HOut o;
 float4 p=float4(i.p.xyz/32768.0,1.0);
 float3 eye=float3(dot(rowX,p),dot(rowY,p),dot(rowZ,p));
 float3 normal=float3(dot(rowX.xyz,i.a.xyz),dot(rowY.xyz,i.a.xyz),dot(rowZ.xyz,i.a.xyz));
 if(i.p.w==22 && bank.y!=0){
   float k=saturate((i.p.y+7)/14);
   float3 center=float3(rowX.w,rowY.w,rowZ.w);
   float3 X=lerp(float3(rowX.x,rowY.x,rowZ.x),float3(thighX.x,thighY.x,thighZ.x),k);
   float3 Y=lerp(float3(rowX.y,rowY.y,rowZ.y),float3(thighX.y,thighY.y,thighZ.y),k);
   float3 Z=lerp(float3(rowX.z,rowY.z,rowZ.z),float3(thighX.z,thighY.z,thighZ.z),k);
   float3 pos=p.x*X+p.y*Y+p.z*Z;
   float curve=sqrt(max(1e-12,dot(p.xyz,p.xyz))/max(1e-12,dot(pos,pos)));
   eye=center+pos*min(curve,9.);
   normal=i.a.x*X+i.a.y*Y+i.a.z*Z;
 }
 float w=-eye.z;
 float2 xy=eye.xy*proj.xy+eye.z*proj.zw+float2(1,-1)*depthOff.zw*w/256.0;
 o.pos=float4(xy.x/wide,xy.y,(eye.z*depthOff.x+depthOff.y+w)*0.5,w);
 o.h=0; if(casting>0)o.pos=castPoint(eye,o.h);
 o.n=normal;o.eyeDepth=-eye.z;
 o.uv=float2(i.a.w,i.b.x);o.mat=(uint)i.p.w;o.local=i.b.yzw;
 return o;
}
float3 swatch(uint index){
 return resolve((uint(bank.x)+index)&2047u).rgb;
}
float3 haohTex(float2 uv){
 float2 b=floor(uv-.5), f=frac(uv-.5);
 float3 acc=0;float cov=0;
 [unroll]for(int k=0;k<4;k++){
  int2 ofs=int2(k&1,k>>1);
  uint c=texel(0,false,(int)b.x+ofs.x,(int)b.y+ofs.y);
  float wt=(ofs.x?f.x:1-f.x)*(ofs.y?f.y:1-f.y);
  if(c){acc+=swatch(c)*wt; cov+=wt;}
 }
 if(cov<.05)discard;
 return acc/max(cov,.05);
}
float gaussH(float x){return exp(-x*x);}
)HAOH"
#include "haoh_cel.h"
R"HAOH(
float4 hps(HOut i,out float4 mask:SV_Target1):SV_Target0{
 mask=0;
 uint m=i.mat;
 if(casting>0){
    if((m==0 || m==7 || m==8 || m==9 || m==21) && !texel(0,false,(int)i.uv.x,(int)i.uv.y))discard;
    return float4(density(i.h),0,0,1);
 }
 float3 N=i.n*rsqrt(max(dot(i.n,i.n),.00001));
 if(N.z<0)N=-N;
 float d=dot(N,normalize(float3(-.35,.68,.75)));
 float gloss=pow(saturate(dot(N,normalize(float3(-.35,.68,1.75)))),18);
 float light=.69+.19*d+.18*smoothstep(-.12,.14,d)+.05*smoothstep(.52,.68,d);
 float rim=pow(saturate(1-N.z),4)*saturate(.48+.6*N.x+.42*N.y);
 float u=i.uv.x,t=i.uv.y;
 float X=i.local.x,Y=i.local.y,Z=abs(i.local.z);
 float3 c=0;
 if(m==0 || m==7 || m==8 || m==9 || m==21){
   c=haohTex(i.uv);
   if(m==8)light=.86+.17*d;
   if(m==7){c*=float3(.985,.968,.955);gloss*=.5;}
   if(m==21){light=.88+.31*d;gloss*=2.1;rim*=1.4;c+=float3(.022,.022,.032);}
   if(m==9){
    float weight=smoothstep(-30,-15,Y)*(1-smoothstep(3,16,Y));
    float shade=gaussH((Y+9.5+.38*Z-.26*X)/6);
    float3 skin=lerp(swatch(0xc3),swatch(0xb0),smoothstep(-.25,.81,d));
    c=lerp(c,skin*(1-.125*shade),weight*.49);
   }
 }else if(m==10 || m==11 || m==22){
   float black;
   if(m==10){
    float phase=6*u+1.16+.19*sin(2*u+.7);
    float spike=abs(frac(phase/6.283185+.5)-.5)*2;
    float brush=t-.91*spike-.105+.014*sin(101*u+t*9)+.013*sin(170*u);
    float aa=max(.009,fwidth(brush)*.5);
    black=smoothstep(-aa,aa,brush);
   }else black=smoothstep(.761,.779,t+.009*sin(6*u+1)+.005*sin(12*u));
   c=lerp(swatch(5),swatch(0x35),black)*(1+.033*cos(9*u+t));
   c*=m==22?.86+.14*smoothstep(.13,.54,t):.77+.215*smoothstep(0,.19,t);
   gloss*=.12;rim*=.54;
 }else if(m==12||m==14||m==4){
   c=swatch(0x30); gloss*=.1;
 }else if(m==2||m==13||m==15){
   c=swatch(0x43)*float3(1,1.23,1.42);
   c*=m==13?.89+.11*cos(t*33+u*2):.93+.065*cos(4*u+t*4)+.07*cos(u+5*t);
   gloss*=.22;
 }else if(m==18){
   float band=abs(frac(t*1.32/6.283185+.5)-.5)*2;
   float wrap=abs(frac(u/3.141593+.5)-.5)*2;
   c=lerp(swatch(0x79),swatch(0x70),1-smoothstep(.48,.57,band+.98*wrap));
 }else if(m==19){c=swatch(0x65);gloss*=2;}
 else if(m==16 || m==17 || m==20){
   c=lerp(swatch(0xce),swatch(0xb0),smoothstep(-.2,.7,d));
   light=.83+.155*d+.07*smoothstep(.12,.45,d);
   float k=abs(frac((X-3)/6+.5)-.5)*6;
   float r=abs(frac((X-.43*Y-3)/6+.5)-.5)*6;
   if(i.local.z>0){
    c*=1-.115*gaussH((r-3)/1.08)*gaussH((Y+5.5)/5)*smoothstep(2,6,i.local.z);
    c*=1+.066*gaussH(k/1.72)*gaussH((Y-.25)/1.3)-.09*gaussH((Y-2.4)/1.5)*smoothstep(1.5,3,k);
   }
   if(m==20)c*=1-.26*gaussH(u/.59)*smoothstep(-1,2,Y)-.32*gaussH(t/.75)*smoothstep(-8,0,Y);
   if(m==17)c*=.965-.105*(gaussH((t-.46)/.023)+.75*gaussH((t-.63)/.023));
   c*=1-.13*(1-smoothstep(-17,-11,Y));gloss*=.3;rim*=.3;
 }else c=swatch(5);
 if(bank.w>0)return float4(celColor(i,c,N,mask),1);
 if(scene>0){
    float3 base=c*lerp(1.,light,.26)+swatch(1)*(.045*gloss);
    return float4(lightSurface(base,N,1,rcp(max(i.pos.w,1e-6)),0),1);
 }
 return float4(saturate(c*light+swatch(1)*(.065*gloss+.12*rim)),1);
}
)HAOH";
