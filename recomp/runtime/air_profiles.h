// Air profiles for the R3 offline renderer. Lengths are in camera units
// (32768 stage units = 1). All colors follow the R2 display-space palette.
namespace air {
struct Weather {
    float tint[3], extinction;       // long-distance scattering
    float thickness, low, level, sky; // half-density height, low mist, base altitude, backdrop mix
    float light[3], gain;           // forward scattering color and intensity
};
static Weather choose(unsigned stage,unsigned round,bool gate){
    const bool late=round>=1;
    switch(stage){
    case 14: // Foggy Passage: pale mist in the valley, thinner on distant timbers.
        return {{.68f,.80f,.79f},6.1f,.012f,13.f,-.005f,.49f,{.76f,.87f,.80f},.13f};
    case 28: // Garden seen through the open panels. No fog in the house.
        return {{.44f,.65f,.48f},3.5f,.006f,5.f,0.f,.31f,{.57f,.78f,.55f},.11f};
    case 10: // Mist sits below the bridge. Keep the deck and ropes clear.
        if(late)return {{.18f,.50f,.37f},5.0f,.009f,9.f,-.006f,.39f,{.46f,.95f,.53f},.28f};
        return {{.97f,.52f,.24f},5.4f,.011f,10.f,-.006f,.38f,{1.f,.76f,.37f},.41f};
    case 3:
        if(gate && late)return {{.19f,.32f,.49f},5.0f,.0065f,21.f,.0006f,.29f,{.34f,.59f,1.f},.26f};
        if(gate)return {{.88f,.51f,.28f},4.6f,.0055f,12.f,0.f,.27f,{1.f,.75f,.45f},.24f};
        if(late)return {{.14f,.24f,.41f},4.5f,.005f,17.f,.0004f,.24f,{.31f,.56f,.97f},.24f};
        return {{.64f,.39f,.24f},3.9f,.004f,10.f,0.f,.23f,{1.f,.64f,.32f},.18f};
    case 15:return {{.67f,.82f,.97f},4.3f,.006f,11.f,.0004f,.26f,{.80f,.92f,1.f},.16f};
    case 2:return {{.73f,.42f,.24f},4.6f,.006f,10.f,0.f,.26f,{1.f,.64f,.30f},.22f};
    default:return {{.56f,.62f,.73f},3.4f,.005f,6.f,0.f,.18f,{.95f,.92f,.86f},.12f};
    }
}
// Locate the brightest part of the bridge sky in the original background
// layer before the HUD, particles or fighters are composited. Sample a coarse
// grid, not the output render target. Confidence fades as the sun leaves view.
static void skySource(const HdLayers& L,Consts& c){
    float sx=0,sy=0,sum=0;
    int span=std::min(L.margin,int(256*(c.wide-1)));
    for(int y=2;y<170;y+=4)for(int x=-span+2;x<512+span;x+=4){
        const uint32_t rgb=L.below[y*L.width+L.margin+x];
        float r=float((rgb>>16)&255),g=float((rgb>>8)&255),b=float(rgb&255);
        float e=std::max(0.f,(c.roundIndex>0?g+.20f*r:.56f*r+.44f*g)-204.f)/51;
        float w=e*e;
        sx+=w*x;sy+=w*y;sum+=w;
    }
    if(sum<.01f)return;
    const float confidence=std::min(1.f,sum/40.f);
    const float u=((sx/sum)/256-1+c.viewProj[2])/c.viewProj[0];
    const float v=(1-(sy/sum)/224+c.viewProj[3])/c.viewProj[1];
    const float norm=1.f/std::sqrt(1+u*u+v*v);
    float ray[3]={u*norm,v*norm,-norm};
    for(int k=0;k<3;++k)c.airDir[k]+=(ray[k]-c.airDir[k])*confidence;
}
static void set(Consts& c,const HdLayers& L,unsigned stage,bool gate){
    if(c.zone[0] && !c.zone[1])return;
    auto p=choose(stage,unsigned(c.roundIndex),gate);
    if(stage==2 && c.boardAxis[3]==3)
        p={{.48f,.64f,.46f},3.4f,.006f,6.f,0.f,.19f,{1.f,.93f,.65f},.16f};
    for(int i=0;i<3;++i){c.haze[i]=p.tint[i];c.glow[i]=p.light[i];}
    c.haze[3]=p.extinction; c.glow[3]=p.gain;
    c.mistBand[0]=1.f/p.thickness;c.mistBand[1]=p.low;c.mistBand[2]=p.level;c.mistBand[3]=p.sky;
    // A missing floor must not borrow the orientation of the previous shot.
    if(c.viewProj[0]<=.01f || c.viewProj[1]<=.01f || !std::isfinite(c.floorPlane[3])){
        c.viewProj[0]=c.viewProj[1]=2.f;c.viewProj[2]=c.viewProj[3]=0;
        c.airDir[0]=-.44f;c.airDir[1]=.37f;c.airDir[2]=-.82f;
        c.mistBand[1]=0;c.glow[3]*=.4f;
    }else{
        c.airDir[0]=c.lamp[0];c.airDir[1]=c.lamp[1]*.54f;c.airDir[2]=c.lamp[2];
        c.airDir[3]=1;
    }
    if(stage==10)skySource(L,c);
    float n=std::sqrt(c.airDir[0]*c.airDir[0]+c.airDir[1]*c.airDir[1]+c.airDir[2]*c.airDir[2]);
    for(int k=0;k<3;++k)c.airDir[k]/=std::max(n,.001f);
}
}
