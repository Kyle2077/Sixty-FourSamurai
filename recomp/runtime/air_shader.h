R"AIR(
// Camera ray common to the perspective mesh and the distant 2D backdrop.
float3 airRay(float2 ndc){
    return float3((ndc+viewProj.zw)/max(viewProj.xy,.001),-1);
}
float forwardScatter(float3 dir){
    float mu=saturate(dot(dir,airDir.xyz));
    float q=mu*mu; q*=q;
    // Broad aureole, with a softer shoulder around the source.
    return glow.w*q*(.27+.73*q*q*q);
}
// Integral of 2^-max(0,h) along a ray, including the saturated layer
// below the mist base. Use the midpoint limit for near-horizontal rays.
float columnMass(float h){
    return min(h,0)+1.442695*(1-exp2(-max(0,h)));
}
float lowDensity(float start,float finish){
    float d=abs(finish-start);
    float m=abs(columnMass(finish)-columnMass(start))/max(d,.001);
    return d<.015 ? exp2(-max(0,.5*(start+finish))) : saturate(m);
}
float3 scatter(float3 base,float3 dir,float amount,float low){
    float3 inscatter=haze.rgb*(1+.10*low)+glow.rgb*forwardScatter(dir);
    float bright=smoothstep(.63,1.,max(base.r,max(base.g,base.b)));
    return saturate(lerp(base,inscatter,amount*(1-.66*bright)));
}
float4 inAir(float4 color,float4 pixel,float h,float z,uint part){
    if(haze.w<=0 || zone.x>0 || part==1u || color.a<.999)return color;
    float3 ray=airRay(float2(pixel.x*invTarget.x*2-1,1-pixel.y*invTarget.y*2)*float2(wide,1));
    z=max(z,1e-6);
    float len=length(ray);
    // Clear band around the playable area. No fog on feet or contact shadows.
    float path=max(0,z-.033)*len;
    float begin=lerp(floorPlane.w,h,saturate(.033/z));
    float low=lowDensity((begin-mistBand.z)*mistBand.x,(h-mistBand.z)*mistBand.x)*airDir.w;
    float optical=path*(haze.w+mistBand.y*low);
    float amount=min(.64,1-exp2(-1.442695*optical))*smoothstep(.031,.051,z);
    if(part==2u)amount=min(.20,amount*.37);
    return float4(scatter(color.rgb,ray/len,amount,low),color.a);
}
float3 distantAir(float3 b,float2 ndc){
    // The panorama has no depth buffer. Follow the camera horizon and
    // preserve the luminous sky while softening distant silhouettes.
    float3 dir=normalize(airRay(ndc));
    float alt=airDir.w>0 ? dot(dir,floorPlane.xyz) : dir.y;
    float horizon=exp2(-abs(alt)*6.3);
    float valley=1-smoothstep(-.11,.12,alt);
    float amount=mistBand.w*(.23+.51*horizon+.36*valley);
    return scatter(b,dir,amount,valley);
}
)AIR"
