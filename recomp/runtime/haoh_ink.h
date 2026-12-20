R"INK(
Texture2D<float4> heroMask:register(t5);
Texture2D<float> inkTiles:register(t10);
float3 inked(float3 rgb,float2 at){
    // Use the same scrolled UV and clamped border as the nine mask taps.
    // Include adjacent tiles so the line outside the silhouette survives.
    [branch] if(inkGrid.x>0){
        float4 nearby=inkTiles.GatherRed(sp,saturate(at)*inkGrid.xy);
        [branch] if(!any(nearby>0))return rgb;
    }
    float4 p=heroMask.SampleLevel(sp,at,0);
    float3 g=p.xyz/max(.001,p.w);
    bool face=abs(g.z*255.-195.)<.65;
    float lineWidth=clamp(out_h/850.,.84,2.4);
    float2 px=lineWidth/float2(out_w,out_h);
    static const float2 dirs[8]={float2(1,0),float2(-1,0),float2(0,1),float2(0,-1),
        float2(.707,.707),float2(-.707,.707),float2(.707,-.707),float2(-.707,-.707)};
    float ink=0;
    [unroll] for(int j=0;j<8;j++){
        float4 q=heroMask.SampleLevel(sp,at+dirs[j]*px,0);
        float edge=abs(q.w-p.w);
        ink=max(ink,edge*(p.w>.5?.75:.95));
        if(min(p.w,q.w)>.92){
            float3 h=q.xyz/q.w;
            float dz=frac(h.x-g.x+.5)-.5;
            bool join=abs(h.z-g.z)>.0025;
            bool seam=abs(h.y-g.y)>.052;
            bool neck=abs(h.y-.3)<.04 && abs(g.y-.3)<.04 && (face||abs(h.z*255.-195.)<.65);
            if(!neck && join && dz>.021)ink=max(ink,.87);
            if(!neck && join && seam && dz>0.)ink=max(ink,.66);
            if(!face && !join && seam && h.y>g.y && g.y>.16)ink=max(ink,.56);
        }
    }
    return lerp(rgb,float3(.06,.029,.064),ink);
}
)INK"
