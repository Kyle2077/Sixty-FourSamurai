R"SNOW(
float4 winterGround(VO i){
    float2 uv=i.a.xy;
    float4 f=woodField.Sample(woodSampler,uv);
    float2 du=float2(3./4096.,0),dv=du.yx;
    float4 e=woodField.Sample(woodSampler,uv+du);
    float4 w=woodField.Sample(woodSampler,uv-du);
    float4 n=woodField.Sample(woodSampler,uv+dv);
    float4 s=woodField.Sample(woodSampler,uv-dv);
    float2 track=imprint.SampleLevel(woodSampler,uv,0);
    f.a=pressedHeight(f.a,track);
    e.a=pressedHeight(e.a,imprint.SampleLevel(woodSampler,uv+du,0));
    w.a=pressedHeight(w.a,imprint.SampleLevel(woodSampler,uv-du,0));
    n.a=pressedHeight(n.a,imprint.SampleLevel(woodSampler,uv+dv,0));
    s.a=pressedHeight(s.a,imprint.SampleLevel(woodSampler,uv-dv,0));
    float2 slope=11.8*float2(e.a-w.a,n.a-s.a);
    float2 grain=float2(e.r-w.r,n.r-s.r);
    float2 beam=normalize(float2(-.85,.53));
    float3 N=normalize(float3(-slope-.26*grain,1));
    float light=dot(N.xy,beam);
    float face=dot(N,normalize(float3(beam,.65)));
    float pebble=f.r-.5;
    float d=56*f.a;
    float frost=saturate(f.g);
    float3 powder=lerp(float3(.55,.735,.94),float3(.938,.981,1),saturate(.59+.96*light+.25*pebble));
    powder+=float3(.13,.095,.066)*pebble+.068*smoothstep(.59,.92,face);
    powder-=float3(.16,.118,.063)*(1-N.z);
    powder+=.05*smoothstep(4,16,d);
    float basin=saturate(56*(e.a+w.a+n.a+s.a-4*f.a));
    powder-=float3(.098,.077,.049)*basin;
    float3 U=dot(floorPlane.xyz,floorPlane.xyz)>.5?floorPlane.xyz:float3(0,.985,.171);
    float3 ray=normalize(airRay(float2(i.pos.x*invTarget.x*2-1,1-i.pos.y*invTarget.y*2)*float2(wide,1)));
    float grazing=pow(saturate(1+dot(ray,U)),3.4);
    float3 ice=lerp(float3(.122,.30,.572),float3(.37,.70,.89),saturate(.46+1.42*pebble));
    float veins=woodField.Sample(woodSampler,uv+float2(.0007,-.0009)).b;
    ice*=1-.22*veins;
    ice=lerp(ice,float3(.79,.96,1),.72*f.b);
    ice+=float3(.28,.34,.36)*grazing*saturate(.76+.65*pebble+dot(grain,beam));
    powder=lerp(powder,powder*float3(.47,.645,.86)+ice*.064,track.x);
    powder+=float3(.095,.074,.046)*track.y;
    frost*=1-.57*smoothstep(.63,.99,track.x)*(1-smoothstep(.5,3,d));
    float3 color=lerp(ice,powder,frost);
    color-=float3(.069,.114,.129)*saturate((e.g+w.g+n.g+s.g)*.5-1.6*frost);
    if(scene==2)color*=float3(1.03,.978,.924);
    if(lamp.w>0){
        float2 px=i.pos.xy;
        if(i.height>0){
            float3 eye=ray*(-i.eyeZ/ray.z)-lamp.xyz*i.height;
            float2 p=(eye.xy*viewProj.xy+eye.z*viewProj.zw)/(-eye.z);
            px=(.5+.5*p*float2(1/wide,-1))/invTarget.xy;
        }
        color=receive(color,px,0);
    }
    return inAir(float4(saturate(color),1),i.pos,i.height,i.eyeZ,0);
}
)SNOW"
