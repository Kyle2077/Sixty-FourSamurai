#pragma once
namespace canopy {
using shadow_steps::Vec;
using grove::origin;
using grove::size;
static bool tracing(){static const bool log=std::getenv("LEAF_LOG")!=nullptr;return log;}
static bool active=false;
static unsigned now=0,roundID=~0u;
struct Flight {
    float x=0,z=0,yaw=0,dx=0,dz=0,peak=0,span=0,spin=0,bend=0,phase=0;
    unsigned born=0;
    int event=0;
};
static Flight leaf[size];
static bool inScene=false;
static float clamp(float x,float a,float b){return std::max(a,std::min(b,x));}
static void pack(unsigned id,float x,float h,float z,float yaw,float tilt,float axis){
    // First yaw around the vertical axis, then rock around a horizontal axis.
    float c=std::cos(tilt*.5f),s=std::sin(tilt*.5f),a=std::sin(yaw*.5f),b=std::cos(yaw*.5f);
    float i=std::cos(axis)*s,k=std::sin(axis)*s;
    x=clamp(x,-1560,1560);z=clamp(z,-1560,1960);
    if(x<-1180 && z<-1340)z=-1340;
    int slot=grove::locate(x,z);
    grove::poses[id]={x-grove::cx(slot),h+origin[id].y,z-grove::cz(slot),float(slot),
                      i*b-k*a,c*a,k*b+i*a,c*b};
}
static void begin(bool stage){
    unsigned t=hw_frame_number();
    active=false;
    if(!stage){inScene=false;return;}
    const unsigned round=hw_read32(0x8006a4a8);
    static bool animated=false;
    const bool enabled=sun::environment();
    bool reset=!inScene || t<now || round!=roundID || animated!=enabled;
    animated=enabled;
    if(t==now && !reset)return;
    now=t;roundID=round;inScene=true;
    bool dirty=reset;
    unsigned flying=0,settled=0;
    for(unsigned i=0;i<size;++i){
        auto& a=leaf[i];
        if(reset){
            a={origin[i].x,origin[i].z};
            pack(i,a.x,0,a.z,0,0,0);continue;
        }
        if(!a.event)continue;
        dirty=true;
        const float seconds=(now-a.born+.55f)/59.43f;
        float u=clamp(seconds/a.span,0,1);
        const float v=1-u;
        // Rapid lift, air drag, a slower fluttering descent, then a short skid.
        float arc=4*u*v*(1.29f-.58f*u);
        const float wave=std::sin(11*u+a.phase);
        const float swing=arc*(.085f*wave+.035f*std::sin(19*u+a.phase));
        const float drag=(1-v*v*v)*.78f+u*.22f;
        float tilt=arc*(a.bend+.56f*std::sin(9*u+a.phase));
        float h=a.peak*arc*(1+.09f*wave);
        h=std::max(h,origin[i].r*std::abs(std::sin(tilt))*.92f);
        float yaw=a.yaw+a.spin*drag+.38f*arc*wave;
        float slide=clamp((seconds-a.span)/.127f,0,1);
        float dist=drag+.055f*slide*(2-slide);
        float x=a.x+dist*a.dx-swing*a.dz,z=a.z+dist*a.dz+swing*a.dx;
        if(slide>=1){
            if(tracing())fprintf(stderr,"[leaf-rest] %u %u %u %d %.2f %.2f %.2f %.2f\n",now,i,a.born,a.event,a.x,a.z,x,z);
            a.x=x;a.z=z;a.yaw=yaw;a.event=0;++settled;
        }else ++flying;
        pack(i,x,h,z,yaw,tilt,a.phase+u*2.5f);
    }
    if(dirty)++grove::revision;
    if(tracing() && (t%10==0 || reset)){
        unsigned moved=0;unsigned fingerprint=2166136261u;
        for(unsigned i=0;i<size;++i){
            if(!leaf[i].event && (std::abs(leaf[i].x-origin[i].x)>.5f || std::abs(leaf[i].z-origin[i].z)>.5f))++moved;
            auto& q=grove::poses[i];
            fingerprint=(fingerprint^unsigned((q.x+grove::cx(int(q.cell))+2000)*128))*16777619u;
            fingerprint=(fingerprint^unsigned((q.z+grove::cz(int(q.cell))+2000)*128))*16777619u;
        }
        fprintf(stderr,"[leaf-map] %u %u %u %u %08X\n",now,round,flying,moved,fingerprint);
    }
    if(tracing() && dirty)fprintf(stderr,"[leaf-frame] %u %u %u %u %u\n",now,round,flying,settled,unsigned(reset));
    static const bool still=std::getenv("MAPLE_STILL")!=nullptr;
    active=enabled && !still;
}
static bool align(){
    // Recover the stage coordinate system from any visible floor cell.
    for(int j=0;j<36;++j){
        const int cell=(j+12)%36;
        const float* m=grove::picture.cell[cell].m;
        if(m[15]<.5f)continue;
        const float proj[16]={};
        auto& a=soil::view;
        a.capture(m,proj);
        if(!a.valid)continue;
        a.base=a.eye({-grove::cx(cell),0,-grove::cz(cell)});
        return true;
    }
    return false;
}
static void hit(int player,int type,Vec eye,Vec direction,float length,float force){
    if(!active)return;
    const auto& view=soil::view;
    const Vec p=view.world(eye);
    Vec d=view.worldDir(direction);d.y=0;
    d=d.len()>.00001f?d*(1/d.len()):Vec{0,0,1};
    const bool kick=type==2,slam=type>=3;
    if(!slam)d=d*-1;
    const float scale=clamp(length*32768/170,.84f,1.2f);
    const float rad=(slam?(type==4?142:205):kick?119:84)*scale;
    unsigned n=0;
    for(unsigned i=0;i<size;++i){
        auto& a=leaf[i];
        float x=a.x-p.x,z=a.z-p.z;
        if(a.event)continue;
        float along=d.x*x+d.z*z;
        if(slam){
            float alongBody=clamp(along,-74*scale,74*scale);
            x-=d.x*alongBody;z-=d.z*alongBody;
        }else if(kick && along<-28*scale)continue;
        float dist=std::sqrt(x*x+z*z);
        if(dist>=rad)continue;
        soil::Rng rng{(i+1)*2654435761u+now*2246822519u+unsigned(type*113+player*37)};
        const float weight=1-dist/rad;
        if(rng.u()>.24f+.98f*weight)continue;
        const float angle=(kick?std::atan2(d.z,d.x):std::atan2(z,x))+
                          rng.signedRand()*(kick?.59f:.42f);
        const float energy=(.48f+.64f*weight)*(.74f+.5f*rng.u())*scale*(slam?force:1);
        const float travel=(slam?226:kick?209:83)*energy;
        const float peak=(slam?177:kick?127:56)*energy*(.56f+.75f*rng.u());
        float newX=clamp(a.x+std::cos(angle)*travel*1.055f,-1558,1558);
        float newZ=clamp(a.z+std::sin(angle)*travel*1.055f,-1558,1958);
        if(newX<-1180 && newZ<-1340)newZ=-1340;
        a.dx=(newX-a.x)/1.055f;a.dz=(newZ-a.z)/1.055f;
        if(a.dx*a.dx+a.dz*a.dz<36)continue;
        a.span=clamp(.064f*std::sqrt(peak)*(.85f+.33f*rng.u()),.25f,1.04f);
        a.peak=peak;a.spin=rng.signedRand()*(slam?7.5f:kick?6.3f:3.7f);
        a.bend=rng.signedRand()*(slam?3.9f:kick?3.45f:2.2f);
        a.phase=6.2831853f*rng.u();a.born=now;a.event=type;++n;
        if(tracing())fprintf(stderr,"[leaf-up] %u %u %d %d %.2f %.2f %.2f %.2f %.2f\n",now,i,player,type,a.x,a.z,a.dx,a.dz,peak);
    }
    if(tracing())fprintf(stderr,"[leaf-hit] %u %d %d %u %.2f %.2f %.3f %.3f\n",now,player,type,n,p.x,p.z,d.x,d.z);
}
}
