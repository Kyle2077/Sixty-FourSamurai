#pragma once
// Shot in the outdoor inn's coordinates. An existing stationary scenery packet
// provides a camera transform even while the terrain tiles are being culled.
namespace soil {
using shadow_steps::Vec;
static bool trace(){static const bool log=std::getenv("FOOT_LOG")!=nullptr;return log;}
struct Frame {
    Vec base{},a{},up{},b{};
    float k=0,w=0,projection[4]{};
    bool valid=false;int priority=100;
    void capture(const float *m,const float *p){
        base={m[12],m[13],m[14]};a={m[0],m[1],m[2]};up={m[4],m[5],m[6]};b={m[8],m[9],m[10]};
        k=p[10];w=p[14];
        valid=std::abs(a.len()-1)<.02f && std::abs(up.len()-1)<.02f && std::abs(b.len()-1)<.02f;
    }
    Vec worldDir(Vec d)const{return {d.dot(a),d.dot(up),d.dot(b)};}
    Vec world(Vec p)const{return worldDir(p-base)*32768.f;}
    Vec eye(Vec v)const{return base+(a*v.x+up*v.y+b*v.z)*(1.f/32768.f);}
};
struct Burst {Vec origin,back; float size; u32 born,seed;bool kick;int impact=0;float force=1;};
static Frame native,half,view;
static Burst bursts[16]{};
static int count=0;
static u32 tick=0;
static bool enabled=false;
static void clear(){native=half=Frame{};}
// When a module exits the frustum, reconstruct the same origin using another
// rigid part. Offsets measured in stage coordinates, independent of the camera.
static void capture(u32 id,const float* m,const ss60::View& sub,const float* p,float ox,float oy){
    struct Ref {u32 id;Vec offset;};
    constexpr Ref references[]={
        {0x2ba2c3,{0,0,0}}, {0x2ba2ca,{0,0,560}},
        {0x2ba2ed,{-20,-680,480}}, {0x2ba2e6,{-20,-680,80}},
        {0x2ba309,{-40,-740,940}}, {0x2ba2a7,{-40,-600,-500}},
        {0x2ba2a0,{-40,-600,-1080}}, {0x2ba2fb,{-40,-600,1080}}
    };
    // Looking away from the inn can cull all eight facades at once.
    // Each outdoor ground row spans 800 units, with 400-unit columns.
    // Column 4 and the centre share packets across different positions;
    // never use those ambiguous packets as an absolute origin.
    int rank=0;
    Vec offset{};
    if(id>=0x2ba054 && id<=0x2ba1f1 && (id-0x2ba054)%7==0){
        const int cell=(id-0x2ba054)/7, row=cell/10, col=cell%10;
        if(col==4)return;
        rank=8+cell;
        offset={-200.f+800.f*row,-920.f,-1720.f+400.f*(col+(col>4))};
    }else{
        for(auto ref:references){
            if(id==ref.id){offset=ref.offset;break;}
            ++rank;
        }
        if(rank==8)return;
    }
    auto accept=[&](Frame& f,const float* matrix){
        if(f.priority<=rank || p[0]<=0 || p[5]<=0)return;
        Frame next;
        next.capture(matrix,p);
        if(!next.valid)return;
        next.base=next.eye(offset*-1.f);
        next.priority=rank;
        next.projection[0]=p[0];next.projection[1]=p[5];
        next.projection[2]=p[8]-ox/256;next.projection[3]=p[9]+oy/256;
        f=next;
    };
    accept(native,m);
    if(sub.draw)accept(half,sub.mv);
}
static void start(bool mid) {
    const u32 f=hw_frame_number();
    view=mid?half:native;
    static const bool disable=std::getenv("DUST_OFF")!=nullptr;
    const bool active=!disable && view.valid && sun::wood() && sun::environment() && !netplay_active() &&
         hw_read8(0x8006a30d)==12 && g_settings.enhanced && !savestate_skip_video();
    enabled=active && plane::picture.valid;
    if(!active || f<tick || f-tick>5)count=0;
    tick=f; dust_frame::n=0;
    int out=0;
    for(int i=0;i<count;++i)if(f-bursts[i].born<(bursts[i].impact?44u:32u))bursts[out++]=bursts[i];
    count=out;
}
static void emit(int player,int foot,int type,Vec p,Vec forward,float length) {
    static const char* only=std::getenv("DUST_ONLY");
    if(!enabled || (only && *only!='0'+type))return;
    Vec back=view.worldDir(forward)*-1.f;back.y=0;
    if(back.len()<.1f)return;
    back=back*(1.f/back.len());
    if(count==16){std::move(bursts+1,bursts+16,bursts);--count;}
    Burst& q=bursts[count++];
    q={view.world(p),back,length*32768.f/170.f,tick,ss60::stamp*2654435761u+u32(player*137+foot*739+type*1571),type==2};
    if(soil::trace())fprintf(stderr,"[dust] %u %u %d %d %d %.2f %.2f %.2f %.3f %.3f\n",tick,ss60::stamp,player,foot,type,q.origin.x,q.origin.y,q.origin.z,back.x,back.z);
}
static void slam(int player,int type,Vec p,Vec axis,float length,float force){
    if(!enabled || std::getenv("NO_IMPACT"))return;
    Vec dir=view.worldDir(axis);dir.y=0;
    dir=dir.len()>.00001f?dir*(1.f/dir.len()):Vec{0,0,1};
    if(count==16){std::move(bursts+1,bursts+16,bursts);--count;}
    Burst& b=bursts[count++];
    b={view.world(p),dir,length*32768.f/170.f,tick,ss60::stamp*2654435761u+u32(17+player*143),false,type,force};
    if(soil::trace())fprintf(stderr,"[slam] %u %u %d %d %.2f %.2f %.2f %.3f\n",tick,ss60::stamp,player,type,b.origin.x,b.origin.y,b.origin.z,force);
}
struct Rng {
    u32 state;
    float u(){state=state*1664525u+1013904223u;return float(state>>8)*(1.f/16777216.f);}
    float signedRand(){return u()*2-1;}
};
static void drawList(){
    if(!enabled || !count)return;
    const auto& floor=plane::picture;
    auto* proj=floor.projection;
    for(int i=0;i<count;++i){
        const Burst& q=bursts[i];
        const bool kick=q.kick,slam=q.impact!=0,minor=q.impact==4;
        const float power=q.force*(minor?.60f:1.f);
        const float t=(tick-q.born+.65f)/59.43f;
        Rng r{q.seed};
        const float phase=r.u()*6.2831853f;
        const int clouds=slam?(minor?26:54):kick?21:23,grit=slam?(minor?18:46):kick?25:22;
        for(int j=0;j<clouds+grit;++j){
            const bool grain=j>=clouds;
            const float u=r.u(),v=r.u(),l=r.u(),z=r.u(),s=r.signedRand(),k=r.signedRand(),seed=r.u()*143.f;
            const float angle=kick?(grain?.67f:.48f)*s : phase+2.39996f*j+.34f*s;
            const Vec axis=q.back*std::cos(angle)+Vec{-q.back.z,0,q.back.x}*std::sin(angle);
            float radius,alt,travel,alpha,stretch,rot,age,shade;
            float along=0;
            if(slam){
                // Impact front, low rolling eddies, a few higher lobes and ballistic grains.
                // The flat patch has a long axis in the direction of the falling body.
                along=(minor?35.f:52.f)*r.signedRand();
                if(grain){
                    const float vy=(170.f+485.f*u)*power;
                    const float vx=(218.f+446.f*v)*power;
                    alt=3+t*(vy-1390*t);if(alt<0)continue;
                    age=std::min(.99f,t*1390.f/vy);
                    travel=12+vx*t;
                    radius=.94f+2.1f*l*l;stretch=.55f+.5f*z;
                    alpha=(.65f+.29f*v)*std::min(1.f,7.f*(1.f-age))*(minor?.68f:1.f);
                    rot=seed+9*t*k;shade=u;
                }else{
                    const bool low=j%3==0;
                    const float life=(low?.29f+.16f*l:.43f+.245f*l)*(minor?.65f:1.f);
                    age=t/life;if(age>=1)continue;
                    const float drag=1-std::exp(-(low?13.f:8.4f)*t);
                    const float speed=low?.62f+.46f*v:.27f+.73f*v;
                    travel=14.f+(low?161.f:180.f)*power*speed*drag;
                    alt=4.f+(low?8.f+14.f*u:11.f+58.f*u*u)*power*(1-std::exp(-7.8f*t))+age*7.f;
                    radius=(15.f+8.f*z+(low?35.f:53.f)*std::sqrt(age)*(.65f+.51f*l))*(.66f+.34f*power);
                    stretch=low?.27f+.18f*u:.49f+.37f*u;
                    rot=(low?.16f:.38f)*k+.52f*k*age;
                    const float fade=1-age;
                    alpha=(minor?.38f:.68f)*(.72f+.41f*z)*fade*fade*(1+1.90f*age);
                    shade=.27f*v+.56f*u+.17f*z;
                }
            }else if(grain){
                // Dark soil crumbs: ballistic flight under gravity.
                const float vy=(kick?180.f:92.f)+(kick?420.f:310.f)*u;
                const float vx=(kick?225.f:115.f)+(kick?421.f:342.f)*v;
                alt=2.f+t*(vy-1320.f*t);if(alt<0)continue;
                age=1320.f*t/vy;
                travel=6.f+vx*t;
                radius=1.0f+1.55f*l*l;stretch=.60f+.48f*z;
                alpha=(.56f+.39f*v)*std::min(1.f,6.f*(1.f-age));
                rot=seed+9*t*k;shade=u;
            }else{
                // Each lobe decelerates independently. The pressure wave is
                // radial and low. The toe fan rises as it falls behind.
                const bool base=kick && j<6;
                const float life=base?.205f+.115f*l:(kick?.32f:.245f)+(kick?.16f:.125f)*l;
                age=t/life;if(age>=1)continue;
                const float drag=1-std::exp(-(kick?7.2f:9.2f)*t);
                const float speed=base?(.018f+.23f*v):(kick?(.21f+.79f*(j-6+v)/(clouds-6)):(.42f+.58f*v));
                travel=(kick?3.f:6.f)+(kick?177.f:113.f)*speed*drag;
                const float rise=1-std::exp(-6.7f*t);
                alt=3.f+(base?(6.f+16.f*u):kick?(7.f+speed*(48.f+75.f*u)):(6.f+23.f*u))*rise+6*age;
                radius=(kick?10.f:11.f)+v*7.f+(kick?46.f:39.f)*std::sqrt(age)*(.60f+.64f*z);
                stretch=base?.54f:kick?(.55f+.46f*u):(.38f+.31f*z);
                rot=(kick?.31f:.12f)*k+(kick?.65f:.38f)*k*age;
                const float fade=1-age;
                alpha=(base?.48f:kick?.71f:.80f)*(.68f+.44f*u)*fade*fade*(1+1.55f*age);
                shade=.34f*v+.52f*u+.14f*z;
            }
            if(alpha<.012f)continue;
            Vec pos=q.origin+(q.back*along+axis*travel+Vec{0,alt,0})*q.size;
            Vec e=view.eye(pos);
            if(e.z>=-.002f || dust_frame::n>=dust_frame::maxDots)continue;
            float inv=-1.f/e.z;
            const float d=.5f+.5f*(-view.k+view.w*inv);
            if(d<0 || d>1)continue;
            float rad=radius*q.size;
            auto& m=dust_frame::list[dust_frame::n++];
            m={{e.x*proj[0]*inv-proj[2],e.y*proj[1]*inv-proj[3],d,e.z},
               {rad*proj[0]*inv/32768.f,rad*proj[1]*inv/32768.f,stretch,rot},
               {age,seed,alpha,alt/radius},
               {shade,grain?1.f:0.f,kick?1.f:0.f,0.f}};
        }
    }
    std::sort(dust_frame::list,dust_frame::list+dust_frame::n,[](const auto& a,const auto& b){return a.pos[3]<b.pos[3];});
    if(soil::trace())fprintf(stderr,"[grit] %u %d %u %d\n",tick,count,dust_frame::n,view.priority);
}
}
