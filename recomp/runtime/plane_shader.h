R"PL(
Texture2D<float> silhouettes : register(t2);
SamplerState planeSampler : register(s3);
float4 castPoint(float3 p,out float h) {
    h=max(0,dot(floorPlane,float4(p,1)));
    float3 q=p-h*lamp.xyz;
    float2 xy=q.xy*viewProj.xy+q.z*viewProj.zw;
    return float4(xy.x/wide,xy.y,-q.z*.5,-q.z);
}
float density(float h){
    return .82+.18*(1-smoothstep(0,.0018,h))-.26*smoothstep(.012,.030,h);
}
float3 receive(float3 base,float2 px,float h) {
    float weight=1-smoothstep(.00046,.00165,abs(h));
    if(weight<=0)return base;
    float2 uv=px*invTarget;
    float2 du=float2(1.45/1024.,0),dv=float2(0,1.45/768.);
    float s=silhouettes.SampleLevel(planeSampler,uv,0)*4;
    s+=2*(silhouettes.SampleLevel(planeSampler,uv+du,0)+silhouettes.SampleLevel(planeSampler,uv-du,0)
         +silhouettes.SampleLevel(planeSampler,uv+dv,0)+silhouettes.SampleLevel(planeSampler,uv-dv,0));
    s+=silhouettes.SampleLevel(planeSampler,uv+du+dv,0)+silhouettes.SampleLevel(planeSampler,uv-du-dv,0)
      +silhouettes.SampleLevel(planeSampler,uv+du-dv,0)+silhouettes.SampleLevel(planeSampler,uv-du+dv,0);
    float3 tint=scene==15?float3(1.17,1.03,.76):float3(1.07,1.,.84);
    return base*(1-tint*(s/16)*lamp.w*weight);
}
)PL"
