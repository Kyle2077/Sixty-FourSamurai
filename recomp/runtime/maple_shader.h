R"MP(
Texture2D<float> leafContact : register(t6);
float3 forestGround(inout VO i){
    bool spring=boardAxis.w==3;
    float2 uv=(spring?float2(1-i.a.y,i.a.x):i.a.xy)*float2(3240./4260.,1);
    if(spring)uv=1-abs(1-uv);
    float4 leafbed=woodField.Sample(woodSampler,uv);
    float dx=woodField.Sample(woodSampler,uv,int2(1,0)).a-woodField.Sample(woodSampler,uv,int2(-1,0)).a;
    float dy=woodField.Sample(woodSampler,uv,int2(0,1)).a-woodField.Sample(woodSampler,uv,int2(0,-1)).a;
    float3 up=lamp.w>0?normalize(floorPlane.xyz):normalize(float3(0,.985,.17));
    float3 side=normalize(boardAxis.xyz+float3(.0001,0,0));
    float3 L=lamp.w>0?normalize(lamp.xyz):normalize(float3(-.71,.97,-.1));
    float3 N=normalize(up-1.6*(side*dx+cross(side,up)*dy));
    float3 loam=lerp(float3(.24,.115,.053),float3(.55,.305,.117),saturate(.53+1.7*(leafbed.a-.49)));
    float3 moss=lerp(float3(.135,.195,.065),float3(.455,.483,.115),saturate(.46+1.6*(leafbed.a-.49)));
    float3 base=lerp(loam,moss,leafbed.g);
    if(spring){
        float t=saturate(.5+1.85*(leafbed.a-.49));
        float3 earth=lerp(float3(.22,.134,.047),float3(.55,.376,.118),t);
        float3 turf=lerp(float3(.061,.197,.028),float3(.375,.574,.081),t);
        base=lerp(earth,turf,smoothstep(.02,.72,leafbed.g+.095));
    }
    base*=clamp(.99+1.72*(leafbed.r-.53),.32,1.75);
    base*=1.+clamp(dot(N,L)-dot(up,L),-.4,.29)*.76;
    if(boardAxis.w==2)base*=1.-.69*leafContact.SampleLevel(woodSampler,uv,0);
    i.n=float4(N,2);
    i.a.z=0;
    return base;
}
)MP"
