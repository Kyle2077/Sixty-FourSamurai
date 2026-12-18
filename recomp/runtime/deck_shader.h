R"OAK(
Texture2D<float4> woodField : register(t4);
SamplerState woodSampler : register(s4);
float4 planks(VO i) {
    float4 field=woodField.Sample(woodSampler,i.a.xy);
    float t=field.r,rough=field.a;
    float3 lo=resolve(0x408u).rgb;
    float3 mid=resolve(0x405u).rgb;
    float3 hi=resolve(0x401u).rgb;
    // Sample the live palette including the hardware fades. The same grain
    // therefore turns olive at night, even without the R2 light pass.
    float3 wood=lerp(lo*.35,mid,saturate((t-.03)/.495));
    wood=lerp(wood,hi*1.19,saturate((t-.525)/.43));
    float value=dot(wood,float3(.24,.66,.1));
    wood=lerp(wood,value.xxx,.215);
    wood*=.52+.48*smoothstep(.04,.21,t);
    float3 U=lamp.w>0 ? normalize(floorPlane.xyz) : float3(0,.985,.171);
    float3 T=boardAxis.w>0 ? boardAxis.xyz : float3(1,0,0);
    T=normalize(T-U*dot(U,T));
    float3 B=cross(T,U);
    float2 slope=field.gb*2-1;
    float3 N=normalize(U+1.32*(T*slope.x+B*slope.y));
    float3 L=lamp.w>0?normalize(lamp.xyz):normalize(float3(.61,.92,-.38));
    float ndl=dot(N,L);
    float diff=ndl-dot(U,L);
    float wear=saturate(1-rough);
    float3 result=wood;
    if(scene>0){
        result=lightSurface(wood,N,2,rcp(max(i.pos.w,1e-6)),0);
        float3 eye=float3((float2(i.pos.x*invTarget.x*2-1,1-i.pos.y*invTarget.y*2)*wide+
                            viewProj.zw)/max(viewProj.xy,.001),-1);
        float3 V=lamp.w>0 ? normalize(-eye) : float3(0,0,1);
        float3 H=normalize(L+V);
        float spec=pow(saturate(dot(N,H)),lerp(12,90,wear))*wear;
        float grazing=pow(1-saturate(dot(N,V)),3);
        float3 lightColor=roundIndex>=1 ? float3(.63,.84,.65) : float3(1.,.75,.39);
        float glint=(spec*.37+wear*grazing*.19)*smoothstep(.03,.38,t);
        result+=lightColor*glint*saturate(hi.g*2.4);
    }
    result*=1+clamp(diff,-.84,.55)*(scene>0?.64:.36);
    if(lamp.w>0)result=receive(result,i.pos.xy,i.height);
    return float4(saturate(result),1);
}
)OAK"
