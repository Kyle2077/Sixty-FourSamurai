#pragma once
namespace garden {
// Draw the seven lobes as separate left/right fans. All points on a side
// progress from the valley to the tip, so translucent teeth never double up.
static void closeLeaf(std::vector<GpuVert>& out,float x,float y,float size,
                      float angle,float fold,float gold,float opacity){
    const float c=cosf(angle),s=sinf(angle);
    const P red=mix({.93f,.078f,.017f},{1,.30f,.027f},gold);
    auto vertex=[&](float u,float v,P rgb,float length,float rib){
        float a=fold*(u+.23f*v*v)+.14f*(1-fold)*v;
        out.push_back({x+size*(a*c-v*s),(y+size*(a*s+v*c))*512/448,.5f,1,
                       rgb.x,rgb.y,rgb.z,opacity,length,rib,0,32});
    };
    for(int n=-3;n<=3;++n){
        const float theta=.667f*n+.029f*sinf(5.f*n);
        const float dx=sinf(theta),dy=-cosf(theta);
        const float length=.51f-.024f*n*n+.023f*sinf(n*2.f);
        for(int side:{-1,1}){
            const float shade=(side==1?.96f:1.14f)+.08f*sinf(theta+.7f);
            auto v=[&](float t,float w){
                const P amber={1.f,.50f,.058f};
                const P color=mix(red,amber,.48f*(1-t)+.14f*t*t)*shade;
                float curl=.055f*t*t*sinf(2.1f*n+angle);
                vertex(length*(dx*t-dy*(w*side+curl)),.102f+length*(dy*t+dx*(w*side+curl)),color,t,w);
            };
            constexpr float edge[][2]={{.31f,.107f},{.49f,.164f},{.47f,.132f},
                {.655f,.158f},{.62f,.117f},{.812f,.115f},{.775f,.072f},{1,0}};
            for(int j=0;j<7;++j){
                v(0,0);v(edge[j][0],edge[j][1]);v(edge[j+1][0],edge[j+1][1]);
            }
        }
    }
    vertex(-.011f,.098f,red,.15f,0);vertex(.011f,.098f,red,.15f,0);
    vertex(.034f,.392f,red*.78f,1,0);
}
static void foreground(std::vector<GpuVert>& out,int scroll,float wide){
    if(breeze::frontCount){
        // Original 144 x 128 sprites. Order of poses is 3,2,0,8,4,9,7.
        struct Pose{float angle,fold,gold;};
        constexpr Pose pose[]={{3.68f,.21f,.42f},{},{3.42f,.66f,.23f},{3.29f,.96f,.18f},
            {3.55f,.96f,.10f},{},{},{3.54f,.90f,.75f},{3.94f,.66f,.28f},{3.86f,.26f,.85f}};
        for(unsigned i=0;i<breeze::frontCount;++i){
            const auto l=breeze::front[i];
            const auto p=pose[l.pose];
            closeLeaf(out,scroll+l.x+l.size*.5f,l.y+l.size*4/9,l.size,p.angle,p.fold,p.gold,.73f);
        }
        if(logGarden)fprintf(stderr,"[front] %u opening %u\n",hw_frame_number(),breeze::frontCount);
        return;
    }
    // A short flight of two or three leaves every 5 to 7 fight seconds. The HUD
    // composites afterwards. No new game objects, RNG calls or landing event.
    constexpr unsigned start[]={102,281,482};
    unsigned t=breeze::ticks%642;
    for(unsigned j=0;j<3;++j){
        const unsigned k=j+breeze::round+3*(breeze::ticks/642);
        const unsigned count=2+(k&1);
        if(t<start[j] || t-start[j]>=56+7*(count-1))continue;
        const float side=(k&1)?-1.f:1.f;
        for(unsigned i=0;i<count;++i){
            const unsigned age=t-start[j]-7*i;
            if(age>=56)continue;
            float u=age/55.f;
            float phase=2.4f*k+1.86f*i+u*6.283185f;
            float lane=i==0?0.f:i==1?45.f:-32.f;
            float x=256+side*(256*wide-124+lane+97*u+21*sinf(phase));
            float y=-38+530*u+11*sinf(phase*2);
            float fold=.19f+.81f*std::abs(cosf(phase));
            float size=(56+6*cosf(2.4f*k))*(i==0?1.f:i==1?.75f:.63f);
            closeLeaf(out,x+scroll,y,size,3.68f+.7f*sinf(phase),fold,
                      .45f+.41f*cosf(phase),(.58f-.065f*i)*sat((y-52)/54)*sat((410-y)/60));
            if(logGarden)fprintf(stderr,"[front] %u fight %u tick %u leaf %u/%u xy %.1f %.1f\n",
                hw_frame_number(),k,breeze::ticks,i+1,count,x,y);
        }
        break;
    }
}
}
