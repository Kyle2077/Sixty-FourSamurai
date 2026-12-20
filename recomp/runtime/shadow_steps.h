#pragma once
// Only the packet bindings know which fighter is being drawn.
// There are no cycle lengths, animation indices, or character-specific thresholds.
namespace shadow_steps {
struct Vec {
    float x,y,z;
    Vec operator-(Vec a)const{return {x-a.x,y-a.y,z-a.z};}
    Vec operator+(Vec a)const{return {x+a.x,y+a.y,z+a.z};}
    Vec operator*(float a)const{return {x*a,y*a,z*a};}
    float dot(Vec a)const{return x*a.x+y*a.y+z*a.z;}
    float len()const{return std::sqrt(dot(*this));}
};
}
#include "soil.h"
#include "maple_motion.h"
#include "snow_contact.h"
namespace shadow_steps {
struct Block {
    bool ok=false;
    Vec p{},x{},y{};
    void take(const float* m){
        ok=true;p={m[12],m[13],m[14]};x={m[0],m[1],m[2]};y={m[4],m[5],m[6]};
    }
};
struct Leg {Block hip,knee,foot,shadow;};
// Native body parts in display-list order vary by fighter. Identify a rig
// from its pelvis packet, then bind each joint to that player. The two legs
// each contain a thigh, calf and shoe at offsets -14, -7 and 0.
struct Rig {u32 root,otherRoot,shoes[2],shoulders[2];};
constexpr Rig rigs[]={
    {0x130ba0,0,{0x130bed,0x130c02},{0x130bae,0x130bca}}, // Haohmaru
    {0x130cfe,0,{0x130d52,0x130d67},{0x130d13,0x130d28}}, // Nakoruru
    {0x130f0b,0x131015,{0x130f74,0x130f89},{0x130f19,0x130f2e}}, // Genjuro
    {0x13103f,0,{0x131054,0x1310a1},{0x131062,0x131077}}, // Ukyo
    {0x13119d,0,{0x1311c7,0x1311b2},{0x1311ea,0x1311d5}}, // Galford
    {0x13138e,0,{0x1313a3,0x1313b8},{0x1313cd,0x1313e2}}, // Hanzo
    {0x13154e,0,{0x1315b0,0x13159b},{0x131578,0x131563}}, // Kazuki
    {0x131715,0,{0x13172a,0x13173f},{0x131769,0x131754}}, // Sogetsu
    {0x1318dc,0,{0x1318f1,0x131906},{0x131929,0x13193e}}, // Hanma
    {0x1319ca,0,{0x1319df,0x1319f4},{0x131a1e,0x131a02}}, // Shiki
    {0x131c7f,0,{0x131c94,0x131ce1},{0x131ca9,0x131cbe}}, // Rimururu
    {0x131df2,0,{0x131e69,0x131e54},{0x131e15,0x131e00}}, // Yuga
    {0x131f5e,0,{0x131fe3,0x131fce},{0x131fab,0x131f73}}, // Gandara
    {0x1321b8,0,{0x13221a,0x132205},{0x1321c6,0x1321db}}, // Kuroko
};
struct Body {Block center,shoulder[2];Leg leg[2];const Rig* rig=nullptr;};
static Body pose[2];
static int owner=-1;
static void clear(){for(auto& a:pose)a=Body{};owner=-1;}
static void capture(u32 id,u16 flags,const float *m){
    for(const auto& r:rigs)if(id==r.root || id==r.otherRoot){
        owner=(flags>>8)&1;
        pose[owner].rig=&r;
        pose[owner].center.take(m);
        return;
    }
    // Kuroko's leg packets do not carry the usual fighter bit.
    int side=(flags&8)?((flags>>8)&1):owner;
    if(side<0 || !pose[side].rig)return;
    auto& a=pose[side];const auto& r=*a.rig;
    for(int j=0;j<2;++j){
        Leg& g=a.leg[j];u32 ankle=r.shoes[j];
        if(id==r.shoulders[j])a.shoulder[j].take(m);
        if(id==ankle)g.foot.take(m);
        if(id==ankle-7)g.knee.take(m);
        if(id==ankle-14)g.hip.take(m);
    }
}
// Some fighters only have knee shadows. Project the native joints directly
// onto the same shadow plane, also keeping mirror matches independent.
static void projectShadows(){
    auto& floor=plane::picture;
    Vec up{floor.up[0],floor.up[1],floor.up[2]};
    for(auto& b:pose){
        b.center.y=up;b.center.p=b.center.p-up*(b.center.p.dot(up)+floor.offset);
        for(auto& g:b.leg){
            g.shadow.y=up;g.shadow.ok=g.foot.ok;
            g.shadow.p=g.foot.p-up*(g.foot.p.dot(up)+floor.offset);
        }
    }
}
// Positive x faces the opponent. Normalize all distances by the measured leg length.
struct Sample {float h,x,flat;};
struct Tracker {
    bool valid=false,loaded=false,ready=true,active=false;
    Sample prev{};
    // Walk and D can move sideways relative to the opponent. Measure
    // shoe travel in the snow chart, not against the moving camera.
    Vec anchor{},lastFoot{};
    bool placed=false;
    bool snowStep(u32 action,Vec p,const Sample& s,float leg){
        Vec at=soil::view.world(p);at.y=0;
        // D and down+D begin with a hop, then switch actions while held.
        const bool side=action==0x138 || action==0x13c || action==0x16a || action==0x16e;
        bool moving=action==0x10e || action==0x10f || side;
        bool land=moving && placed && s.h<.285f && s.flat>.77f &&
            (at-anchor).len()>.40f*leg && (at-lastFoot).len()<.096f*leg;
        if(!placed || !moving || land)anchor=at;
        lastFoot=at;placed=true;
        return land;
    }
    float minHeight=0,back=0;
    int update(Sample a,bool running){
        const float dh=a.h-prev.h, dx=a.x-prev.x, roll=a.flat-prev.flat;
        int event=0;
        if(!running){loaded=false;ready=true;}
        else if(valid){
            // A low rear leg already planted during acceleration can push off,
            // but entering the run must not stamp the same foot again.
            if(!active && prev.x<-.5f && prev.h<.28f && a.x<-.5f && a.h<.28f){
                loaded=true;ready=false;minHeight=std::min(prev.h,a.h);
            }
            if(!loaded){
                back=std::min(back,a.x);
                if(a.x-back>.16f || a.h>.30f)ready=true;
                // Once the descending ankle settles, a heel-down or toe-running
                // stance can take load. A vertical passing toe alone is insufficient.
                // A long shin can flatten the foot while the ankle is still
                // descending. Detect weight transfer once it sweeps behind the hip.
                const bool sweep=a.flat>.79f && a.x<-.32f && a.h<.29f;
                const bool settle=sweep || a.h<.11f || (a.h<.29f && roll<.02f);
                if(ready && settle && dh<.010f && dx<-.025f){
                    loaded=true;ready=false;minHeight=a.h;event=1;
                }
            }else{
                minHeight=std::min(minHeight,a.h);
                // Require both a loaded heel rising and a trailing foot rolling off.
                const bool rise=a.h-minHeight>.012f && dh>.009f;
                // Heavy strides lift a flat heel without passing through vertical.
                const bool heel=prev.flat>.90f && a.flat<.96f && a.h>.25f && dh>.045f;
                const bool push=std::min(a.x,prev.x)<-.36f && (a.flat<.12f || heel) && roll<-.025f;
                if(rise && push){loaded=false;back=a.x;event=2;}
                else if(a.h>.43f || a.x>.12f){loaded=false;ready=true;}
            }
        }
        active=running;prev=a;valid=true;return event;
    }
};
#include "body_impact.h"
static Tracker tracks[2][2];
static u32 last=~0u;
static const Rig* previous[2]{};

static void present(bool mid){
    const u32 stamp=ss60::stamp;
    if(mid)return;
    if(stamp==last || !soil::enabled)return;

    // A missing or repeated display list is not a new step. Keep stance
    // through short video gaps and clear only on discontinuity or scene exit.
    if(stamp<last || stamp-last>4){
        for(auto& pair:tracks)for(auto& t:pair)t=Tracker{};
        for(auto& a:falls)a=ImpactState{};
    }
    if(!pose[0].center.ok || !pose[1].center.ok)return;
    for(int i=0;i<2;++i){
        if(previous[i]!=pose[i].rig){
            for(auto& t:tracks[i])t=Tracker{};
            falls[i]=ImpactState{};
            previous[i]=pose[i].rig;
        }
    }
    last=stamp;
    projectShadows();
    const auto& ground=plane::picture;
    for(int i=0;i<2;++i){
        // Share the regular-roster gate for both forms of ground interaction.
        if((canopy::active || powder::active) && (!pose[i].rig || pose[i].rig>=rigs+11))continue;
        impact(i);
        Vec forward=pose[1-i].center.p-pose[i].center.p;
        if(forward.len()<.0001f)continue;
        forward=forward*(1.f/forward.len());
        const u32 actor=0x8003dbd0u+0x2d8*i;
        const u32 action=mem_r32(actor+0x70);
        const bool run=action==0x168;
        for(int j=0;j<2;++j){
            const Leg& a=pose[i].leg[j];auto& track=tracks[i][j];
            if(!a.shadow.ok || !a.foot.ok || !a.knee.ok || !a.hip.ok){track=Tracker{};continue;}
            float length=(a.hip.p-a.knee.p).len()+(a.knee.p-a.foot.p).len();
            if(length<.0001f)continue;
            Vec up=a.shadow.y*(1.f/a.shadow.y.len());
            Sample s{(a.foot.p-a.shadow.p).dot(up)/length,
                    (a.shadow.p-pose[i].center.p).dot(forward)/length,
                    a.foot.y.dot(up)};
            int event=track.update(s,run);
            // Project the forefoot offset onto the original ankle shadow.
            Vec offset=(a.foot.x*(event==2?.23f:.13f)-a.foot.y*.105f)*length;
            Vec p=a.shadow.p+offset-up*offset.dot(up);
            if(p.z>=0)continue;
            const auto* proj=ground.projection;
            float x=(1+p.x*proj[0]/(-p.z)-proj[2])*256;
            float y=(1-p.y*proj[1]/(-p.z)+proj[3])*256;
            if(powder::active && track.snowStep(action,p,s,length*32768.f))event=1;
            if(event && powder::active)powder::hit(i,event,p,forward,length,1);
            else if(event && canopy::active)canopy::hit(i,event,p,forward,length,1);
            else if(event)soil::emit(i,j,event,p,forward,length);
            if(soil::trace())fprintf(stderr,"[auto] %u %u %d %d %x %.5f %.5f %.5f %d %d %.3f %.3f %.2f %.2f\n",
                hw_frame_number(),stamp,i,j,action,s.h,s.x,s.flat,int(track.loaded),event,x*2.5f,y*1.875f,length*32768,forward.x);
        }
    }
}
}
