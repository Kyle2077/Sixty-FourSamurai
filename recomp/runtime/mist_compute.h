R"MIST(
cbuffer Bridge : register(b0) {
 float4 along,up,across,eye,lens,depth;
 float4 refEye,refLens,refUp;
 float4 clockData; // elapsed, delta, mix with source, impulse enable
 float4 hit[2],contact[2];
};
Texture3D<float4> volume : register(t0);
Texture3D<float4> eddies : register(t1);
Texture3D<float> ambient : register(t2);
RWTexture3D<float> nextAmbient : register(u1);
SamplerState linearClamp : register(s0);
SamplerState wrapNoise : register(s1);
RWTexture3D<float4> next : register(u0);
static const float3 extent=float3(4352,1024,2880);
static const float3 corner=float3(-2176,-192,-1440);
float3 coords(float3 p){return (p-corner)/extent;}
float4 wind(float3 p){return eddies.SampleLevel(wrapNoise,p/48,0)-.5;}

// Semi-Lagrangian transport of density and local displacement velocity.
// Only obstacle impulses are transient. Wind and buoyancy continue after a hit.
[numthreads(8,4,4)]
void evolve(uint3 id : SV_DispatchThreadID){
 uint nx,ny,nz;next.GetDimensions(nx,ny,nz);
 float3 uv=(id+.5)/float3(nx,ny,nz);
 float3 p=uv*extent+corner;
 float t=clockData.x,dt=clockData.y;
 float3 q=p-float3(t*99,0,t*36);
 float4 a=wind(q/float3(421,164,335)+float3(0,t*.08,0));
 float4 b=wind(q/float3(167,79,156)+a.yzx*.95+float3(0,-t*.15,t*.085));
 float4 c=wind(q/float3(73,43,64)+b.yzx*.82+float3(-t*.22,t*.13,0));
 float4 w=a+.53*b+.25*c;
 float side=smoothstep(645,1020,abs(p.z));
 float tide=.5+.5*sin(.73*t+.0026*p.x+.0017*p.z+1.8*a.g);
 float pool=1-smoothstep(-20,208,p.y-104*w.x-53*tide-75*side);
 float high=1-smoothstep(0,182,abs(p.y-174-193*w.y-95*tide));
 float cloud=smoothstep(-.17,.36,w.z+.19*tide-.12);
 float ribbon=1-smoothstep(15,127,p.y-95*w.g-35*tide-67*b.x);
 float nearDeck=1-smoothstep(155,565,abs(p.z-75*w.y));
 float source=pool*(.23+1.18*cloud)+high*cloud*(.11+.43*tide)+side*.13*high;
 source=source*(.53+.59*nearDeck)+ribbon*(.64+2.33*nearDeck)*(.76+.89*b.z);
 source+=nearDeck*high*.66*smoothstep(.05,.44,w.x+.5*c.g);
 source*=clamp(1+1.17*b.x+.65*c.y,.16,1.78);
 float3 windV=float3(99+90*w.g,22*w.b+40*side,36+69*w.r);
 float4 old=volume.SampleLevel(linearClamp,uv,0);
 float4 adv=volume.SampleLevel(linearClamp,coords(p-(windV+old.xyz)*dt),0);
 float3 vel=adv.xyz*exp(-2.65*dt);
 float rho=lerp(adv.w,source,clockData.z);
 // The reference density is driven solely by environmental wind. The
 // second density evolves with the very same source plus impact momentum.
 float clearAir=ambient.SampleLevel(linearClamp,coords(p-windV*dt),0);
 nextAmbient[id]=clamp(lerp(clearAir,source,clockData.z),0,4.4);
 if(clockData.w>0){
  [unroll]for(int h=0;h<2;h++)if(hit[h].w>0){
     float3 d=p-hit[h].xyz;
     float v=dot(d,d*float3(1,2.5,1));
     float f=exp2(-v/101000.);
     vel+=hit[h].w*f*float3(d.x,68,d.z)*rsqrt(2500+dot(d.xz,d.xz))*1890;
     rho*=1-.94*exp2(-v/52500.);
     rho+=1.05*hit[h].w*saturate(f-exp2(-v/40000.));
  }
 }
 vel*=min(1,1540*rsqrt(1+dot(vel,vel)));
 if(p.y<28)vel.y=max(vel.y,0);
 next[id]=float4(vel,clamp(rho,0,4.4));
}

// During an impact, integrate the original world-space plume only where
// the ray intersects the neighborhood of an actual contact. Elsewhere the
// reference view keeps its own pace, even while the camera is zooming.
float4 scatter(float3 p,float rho,float lit,float path,float distance){
    float3 q=coords(p);
    float edge=min(min(q.x,1-q.x),min(q.z,1-q.z));
    float mask=smoothstep(0,.11,edge)*smoothstep(.0,.1,q.y)*(1-smoothstep(.80,1,q.y));
    float3 drift=p-float3(99,0,36)*clockData.x;
    float4 roll=wind(drift/float3(132,58,95)+float3(0,-clockData.x*.22,0));
    float4 curl=wind(drift/float3(46,28,45)+roll.xyz*1.55);
    float feather=saturate(.53+1.15*roll.w+.86*curl.x);
    float extinction=rho*(.15+1.95*feather)*path*mask*smoothstep(180,610,distance);
    float T=exp2(-1.442695*extinction);
    float3 light=lerp(float3(.48,.60,.65),float3(.91,.97,.94),
        saturate(.72-.43*lit+.00078*p.y+.12*rho+.29*curl.r));
    return float4(light*(1-T),T);
}
[numthreads(8,8,1)]
void march(uint3 id : SV_DispatchThreadID){
 uint nx,ny,nz;next.GetDimensions(nx,ny,nz);
 float2 ndc=((id.xy+.5)/float2(nx,ny)-.5)*float2(2*eye.w,-2);
 // The integration grid follows the quiet opening view. Only the
 // disturbance is sampled along the live ray through the actual bridge.
 float3 ray=float3((ndc+refLens.zw)/refLens.xy,-1);
 float3 rd=float3(.999969*ray.x,dot(ray,refUp.xyz),dot(ray,float3(0,-refUp.z,refUp.y)));
 float3 liveRay=float3((ndc+float2(2*eye.w*refEye.w,0)+lens.zw)/lens.xy,-1);
 float3 liveD=float3(dot(liveRay,along.xyz),dot(liveRay,up.xyz),dot(liveRay,across.xyz));
 float ratio=clamp(eye.y*max(.02,-rd.y)/(refEye.y*max(.02,-liveD.y)),.32,3.6);
 float step=depth.z/nz;
 float path=length(rd)*step*.00225;
 float livePath=length(liveD)*step*ratio*.00225;
 float influence=0;
 [unroll]for(int h=0;h<2;h++)if(contact[h].w>0){
    float3 toHit=contact[h].xyz-eye.xyz;
    float t=max(0,dot(toHit,liveD)/dot(liveD,liveD));
    float3 delta=toHit-t*liveD;
    float dist=length(delta*float3(1,1.8,1));
    influence=max(influence,(1-smoothstep(190,510,dist))*smoothstep(0,1,contact[h].w));
 }
 float4 quiet=float4(0,0,0,1),impact=quiet;
 const float3 offset=float3(-.028,.103,.015);
 [loop]for(uint j=0;j<nz;j++){
    float distance=(j+.5)*step;
    float3 p=refEye.xyz+distance*rd;
    float3 q=coords(p);
    float4 s=scatter(p,ambient.SampleLevel(linearClamp,q,0),
        ambient.SampleLevel(linearClamp,q+offset,0),path,distance);
    quiet.rgb+=s.rgb*quiet.a;
    quiet.a*=s.a;
    [branch]if(influence>0){
        float3 live=eye.xyz+distance*ratio*liveD;
        float3 uv=coords(live);
        float4 plume=scatter(live,volume.SampleLevel(linearClamp,uv,0).w,
            volume.SampleLevel(linearClamp,uv+offset,0).w,livePath,distance*ratio);
        impact.rgb+=plume.rgb*impact.a;
        impact.a*=plume.a;
    }
    next[uint3(id.xy,j)]=lerp(quiet,impact,influence);
 }
}
)MIST"
