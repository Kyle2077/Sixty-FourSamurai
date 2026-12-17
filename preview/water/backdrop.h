// Preview-only stage, deliberately separate from the effect.
#pragma once
constexpr const char* backdrop=R"FX(
struct BG{float4 pos:SV_Position;float2 uv:TEXCOORD0;};
BG stageVS(uint id:SV_VertexID){
    BG o; o.uv=float2(id==2?3:-1,id==1?3:-1);o.pos=float4(o.uv,.999,1);return o;
}
float4 stagePS(BG i):SV_Target{
    float2 uv=i.uv*float2(skyAspect.w,1);
    float2 rayUV=uv/eyeScale.w;
    float3 ray=(rightTime.xyz*rayUV.x+skyAspect.xyz*rayUV.y)*.21-eyeScale.xyz;
    float3 pos=centerHeight.xyz+eyeScale.xyz/.21;
    float3 hit=pos-ray*pos.y/min(-.00001,ray.y);
    float z=dot(hit,normalize(eyeScale.xyz*float3(1,0,1)));
    float t=rightTime.w;
    float2 v=uv;v.x+=.29*rightTime.z;
    float3 c=lerp(float3(.98,.71,.43),float3(.24,.29,.46),smoothstep(.24,1.06,v.y));
    float bright=length(v-float2(-.71,.685));
    c+=float3(.23,.13,.03)*exp(-3*bright);
    c=lerp(c,float3(1,.965,.76),1-smoothstep(.093,.097,bright));
    float cloud=fb(v*float2(3,32));
    c=lerp(c,float3(1,.87,.74),.29*smoothstep(.56,.79,cloud));
    for(int j=0;j<4;j++){
        float x=v.x+j*37;
        float ridge=.28-.128*j+.34*abs(v.x)+.48*(fb(float2(x*2,45))-.29)+.088*noise(float2(x*14,3))+.04*noise(float2(x*70,7));
        float3 ink=lerp(float3(.58,.39,.35),float3(.095,.116,.19),j/3.);
        ink+=float3(.19,.114,.055)*saturate((ridge-v.y)*3);
        c=lerp(c,ink,smoothstep(-.002,.003,ridge-v.y));
    }
    // Low water and distant glints below the hills.
    if(v.y<.015){
        float g=fb(v*float2(8,140));
        float shine=exp(-6*abs(v.x+.71+.37*(g-.5)));
        c=lerp(float3(.21,.19,.235),float3(.46,.34,.32),g)+float3(.67,.41,.145)*shine*smoothstep(.36,.64,g);
    }
    if(z> -1.78 && ray.y<0){
        float2 stone=hit.xz*float2(1.9,3.8);
        stone.x+=floor(stone.y)*.5;
        float2 d=abs(frac(stone)-.5);
        float q=fb(hit.xz*12);
        float seams=smoothstep(.484,.497,max(d.x,d.y)+q*.007);
        float3 tile=float3(.155,.149,.183)+float3(.062,.052,.048)*hash(floor(stone));
        c=(tile+q*.057+.027*noise(hit.xz*84))*(1-.41*seams);
        c+=float3(.18,.115,.08)*smoothstep(.0,1.8,-z)*(.76+.5*q);
        float r=length(hit.xz);
        float a=smoothstep(.0,.1,t)*(1-smoothstep(.32,.81,t));
        c+=float3(-.06,.22,.42)*exp(-r*5)*a*(.55+q);
    }
    c*=1-.19*dot(i.uv,i.uv);
    c+=(hash(i.pos.xy)-.5)*.012;
    return float4(c,1);
}
)FX";
