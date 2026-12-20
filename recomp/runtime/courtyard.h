R"YARD(
// R,G,B are independent intensity-weighted material coverages. Blending
// before palette evaluation keeps grass and mineral hues out of the soil.
float4 courtyard(VO i) {
    float2 uv=i.a.xy;
    float4 p=woodField.Sample(woodSampler,uv);
    float dx=woodField.Sample(woodSampler,uv,int2(1,0)).a-woodField.Sample(woodSampler,uv,int2(-1,0)).a;
    float dy=woodField.Sample(woodSampler,uv,int2(0,1)).a-woodField.Sample(woodSampler,uv,int2(0,-1)).a;
    float3 U=lamp.w>0?normalize(floorPlane.xyz):float3(0,.985,.171);
    float3 T=boardAxis.w>0?boardAxis.xyz:float3(1,0,0);
    T=normalize(T-U*dot(T,U));
    float3 N=normalize(U-2.55*(T*dx+cross(T,U)*dy));
    float3 L=lamp.w>0?normalize(lamp.xyz):normalize(float3(-.71,.97,-.1));
    float3 rock=resolve(0x441u).rgb;
    float3 earth=resolve(0x452u).rgb;
    float3 leaf=lerp(resolve(0x45bu).rgb,resolve(0x45au).rgb,.36);
    // Damp stone, compacted dirt, grass. Resolve live stage colors
    // independently of the R2 light toggle, including round transitions.
    rock=lerp(rock,dot(rock,float3(.22,.63,.15)).xxx,.23)*1.28;
    earth=lerp(earth,dot(earth,float3(.22,.63,.15)).xxx,.14)*1.32;
    leaf=leaf*float3(1.34,1.70,1.46)+earth*.074;
    if(i.n.w>5.5){
        // The second area reuses palette 440 with a different layout.
        float3 slab=resolve(0x446u).rgb;
        rock=lerp(slab,dot(slab,float3(.22,.63,.15)).xxx,.18)*1.23;
        earth=resolve(0x44cu).rgb*.55;
        leaf=lerp(resolve(0x441u).rgb,resolve(0x442u).rgb,.32)*float3(1.03,1.24,1.16);
    }
    float3 base=p.r*rock+p.g*earth+p.b*leaf;
    float3 result=base;
    float stone=p.r/max(.08,p.r+p.g+p.b);
    float smoothness=stone*smoothstep(.28,.68,p.a);
    float delta=dot(N,L)-dot(U,L);
    if(scene>0){
        result=lightSurface(base,N,2,rcp(max(i.pos.w,1e-6)),0);
        float3 eye=float3((float2(i.pos.x*invTarget.x*2-1,1-i.pos.y*invTarget.y*2)*wide+
                            viewProj.zw)/max(viewProj.xy,.001),-1);
        float3 V=lamp.w>0?normalize(-eye):float3(0,0,1);
        float3 H=normalize(L+V);
        float spec=pow(saturate(dot(N,H)),19);
        float grazing=pow(1-saturate(dot(N,V)),4);
        // Only Firefly changes from sunset to moonlight.
        float3 lightColor=scene==3 ? (roundIndex>=1?float3(.48,.69,1.):float3(1.,.78,.56))
                                   : float3(1.,.97,.92);
        result+=lightColor*saturate(rock.g*2.)*smoothness*(.14*spec+.064*grazing);
    }
    result*=1+clamp(delta,-.69,.43)*(scene>0?.66:.37);
    if(lamp.w>0)result=receive(result,i.pos.xy,i.height);
    return float4(saturate(result),1);
}
)YARD"
