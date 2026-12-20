R"INN(
// One stage-space field shared by every soil tile. Keep the original four
// palette samples at plank edges so they retain their native silhouettes.
float3 innRoad(inout VO i,float3 original){
    float2 uv=i.n.xy;
    float4 m=woodField.Sample(woodSampler,uv);
    float dx=woodField.Sample(woodSampler,uv,int2(1,0)).a-woodField.Sample(woodSampler,uv,int2(-1,0)).a;
    float dy=woodField.Sample(woodSampler,uv,int2(0,1)).a-woodField.Sample(woodSampler,uv,int2(0,-1)).a;
    float3 up=lamp.w>0?normalize(floorPlane.xyz):normalize(float3(0,.985,.17));
    float3 right=normalize(boardAxis.xyz);
    float3 N=normalize(up-1.22*(right*dx+cross(right,up)*dy));
    float3 L=lamp.w>0?normalize(lamp.xyz):normalize(float3(-.71,.97,-.1));
    float3 soil=resolve(0x613u).rgb;
    float3 lightSand=resolve(0x61eu).rgb;
    float3 base=lerp(soil*float3(.87,.78,1.07),lightSand*float3(.99,.96,1.34),saturate(m.b));
    float3 gravel=lerp(dot(base,float3(.3,.57,.13)).xxx,base,.38);
    base=lerp(base,gravel,.80*m.g);
    base*=clamp(1+1.47*(m.r-.52),.33,1.65);
    base*=1+clamp(dot(N,L)-dot(up,L),-.38,.31)*.77;
    float plank=0;
    if((i.q.x&65535u)==0x580u){
        float2 tc=i.a.yx*1024+float2((i.q.z&16383u)>>5,((i.q.z>>16)&16383u)>>5)-.5;
        float2 off=frac(tc);int2 ij=int2(floor(tc));
        [unroll]for(int n=0;n<4;++n){
            int2 loc=ij+int2(n&1,n>>1);
            uint index=texel(8,true,loc.x,loc.y);
            if(index>=10u)plank+=((n&1)?off.x:1-off.x)*((n&2)?off.y:1-off.y);
        }
    }
    i.n=float4(up,2);
    return lerp(base,original,saturate(plank*1.55));
}
)INN"
