#pragma once
// Only contacts from the automatic shadow/torso detectors reach this pass.
namespace powder {
using shadow_steps::Vec;
using snowbank::side;
constexpr float pitch=3240.f/side;
static float unit(float x){return std::max(0.f,std::min(1.f,x));}
struct Burst {
    Vec point[24],axis;
    float mass,force,scale;
    unsigned born,seed;
    int type;
};
static Burst cloud[16];
static int count=0;
static bool active=false;
static unsigned prev=0,round=~0u,stage=~0u;
static void begin(unsigned arena,bool winter){
    active=false;
    unsigned now=soil::tick,r=hw_read32(0x8006a4a8);
    if(!winter){stage=~0u;return;}
    if(now<prev || now-prev>5 || round!=r || stage!=arena){
        count=0;std::memset(snowbank::marks,0,sizeof(snowbank::marks));
        snowbank::changes={0,0,side,side};++snowbank::revision;
    }
    prev=now;round=r;stage=arena;
    static unsigned disabledRevision=~0u;
    if(!sun::environment()){
        if(count || snowbank::revision!=disabledRevision){
            count=0;std::memset(snowbank::marks,0,sizeof(snowbank::marks));
            snowbank::changes={0,0,side,side};
            disabledRevision=++snowbank::revision;
        }
        return;
    }
    const auto& f=snowbank::picture;
    if(!f.depth[2] || !snowbank::loadSamples())return;
    float dummy[16]={};
    auto& v=soil::view;
    v.capture(f.cell[0].m,dummy);
    if(!v.valid)return;
    v.base=v.eye({-f.center[0],0,-f.center[2]});
    v.k=f.depth[0];v.w=f.depth[1];
    active=true;soil::enabled=plane::picture.valid;
    int out=0;
    for(int i=0;i<count;i++)if(now-cloud[i].born<41)cloud[out++]=cloud[i];
    count=out;
}
static float profile(bool slam,float u,float v){
    if(!slam)v*=1.f+.17f*u+.23f*std::exp(-18*(u-.26f)*(u-.26f));
    return std::sqrt(u*u+v*v);
}
static void hit(int player,int type,Vec eye,Vec direction,float length,float force){
    auto& view=soil::view;
    Vec p=view.world(eye),axis=view.worldDir(direction);axis.y=0;
    axis=axis.len()>.000001f?axis*(1.f/axis.len()):Vec{0,0,1};
    const bool slam=type>=3,kick=type==2,minor=type==4;
    float scale=std::clamp(length*32768.f/170.f,.82f,1.22f);
    if(!slam)axis=axis*-1;
    if(kick)p=p+axis*(18*scale);
    const float a=(slam?(minor?76:110):kick?52:36)*scale;
    const float b=(slam?(minor?42:59):kick?17:19)*scale;
    const int radius=int((a*1.42f+7)/pitch);
    int cx=int(p.x/pitch+side/2),cz=int(p.z/pitch+side/2);
    Burst q{};q.born=soil::tick;q.seed=ss60::stamp*2654435761u+unsigned(player*367+type*47);
    q.type=type;q.force=force*(minor?.64f:1);q.axis=axis;q.scale=scale;
    soil::Rng rand{q.seed};
    int cells=0,picked=0;float mass=0;
    for(int j=std::max(0,cx-radius);j<=std::min(side-1,cx+radius);j++)
    for(int i=std::max(0,cz-radius);i<=std::min(side-1,cz+radius);i++){
        const float x=(j+.5f-side/2)*pitch,z=(i+.5f-side/2)*pitch;
        Vec dp={x-p.x,0,z-p.z};
        float u=dp.dot(axis)/a,v=(dp.z*axis.x-dp.x*axis.z)/b;
        float dist=profile(slam,u,v)+.047f*rand.signedRand();
        if(dist>1.32f)continue;
        if(dist<1)++cells;
        int at=j*side+i;
        const auto src=snowbank::source[at];
        const float depth=src.depth*(56.f/255);
        if(src.coverage<115 || depth<.85f)continue;
        auto& t=snowbank::marks[at];
        float amount=unit((depth-.75f)/7)*(src.coverage/255.f)*(1-.84f*t.packed/255.f);
        if(dist<1){
            mass+=amount;
            // Reservoir sample the loose snow under the actual contact patch.
            if(rand.u()<amount){
                int k=picked<24?picked:int(rand.u()*(picked+1));
                if(k<24)q.point[k]={x,depth*(1-.62f*t.packed/255.f),z};
                picked++;
            }
        }
    }
    q.mass=mass/std::max(cells,1);
    bool emit=q.mass>.043f && picked;
    if(soil::trace())fprintf(stderr,"[powder] %u player=%d type=%d x=%.1f z=%.1f axis=%.2f,%.2f snow=%.3f samples=%d emit=%d\n",q.born,player,type,p.x,p.z,axis.x,axis.z,q.mass,picked,int(emit));
    // Pressure needs snow but does not require enough loose powder to spray.
    if(mass<=0)return;
    // A rounded depression with a displaced lip. Never add height on bare ice.
    rand.state=q.seed+3277;
    for(int j=std::max(0,cx-radius);j<=std::min(side-1,cx+radius);j++)
    for(int i=std::max(0,cz-radius);i<=std::min(side-1,cz+radius);i++){
        int at=j*side+i;
        auto src=snowbank::source[at];
        if(src.coverage<115 || src.depth<4)continue;
        Vec dp={(j+.5f-side/2)*pitch-p.x,0,(i+.5f-side/2)*pitch-p.z};
        float u=dp.dot(axis)/a,v=(dp.z*axis.x-dp.x*axis.z)/b;
        float dist=profile(slam,u,v)+.046f*rand.signedRand();
        if(dist>1.32f)continue;
        float pack=unit((1-dist)*3.6f)*(minor?.36f:slam?.8f:kick?.61f:.75f);
        float push=unit(1-std::abs(dist-1.09f)*4.5f)*(kick?unit(.5f+u):.68f);
        auto& t=snowbank::marks[at];
        t.packed=(unsigned char)(t.packed+(255-t.packed)*pack);
        t.rim=(unsigned char)std::min(255.f,t.rim*(1-pack)+push*239);
    }
    // marks[j*side+i] uses z as texture X and x as texture Y.
    snowbank::changes.include(cz,cx,radius);
    ++snowbank::revision;
    if(!emit)return;
    for(int k=picked;k<24;++k)q.point[k]=q.point[k%picked];
    if(count==16){std::move(cloud+1,cloud+16,cloud);--count;}
    cloud[count++]=q;
}
static void draw(){
    const auto& view=soil::view;
    const auto& proj=snowbank::picture.p;
    for(int i=0;i<count;++i){
        const auto& q=cloud[i];
        bool slam=q.type>=3,kick=q.type==2;
        float t=(soil::tick-q.born+.52f)/59.43f,fill=std::sqrt(q.mass);
        const float power=q.force*(.66f+.34f*fill);
        soil::Rng r{q.seed+7541u};
        int clouds=int((slam?64:kick?26:21)*fill+1);
        int grains=int((slam?125:kick?61:43)*fill+2);
        for(int j=0;j<clouds+grains;++j){
            bool grain=j>=clouds;
            Vec start=q.point[j%24];
            float u=r.u(),v=r.u(),b=r.u(),w=r.u(),seed=139*r.u(),s=r.signedRand();
            float angle=kick?(grain?.78f:.58f)*s:j*2.39996f+s*.43f;
            Vec dir=q.axis*std::cos(angle)+Vec{-q.axis.z,0,q.axis.x}*std::sin(angle);
            float rise,travel,radius,rot,stretch,age,alpha;
            if(grain){
                float vy=(slam?278+620*u:kick?206+541*u:137+328*u)*power;
                age=t*1430/vy;
                if(age>=1)continue;
                rise=t*(vy-1430*t);
                travel=t*(slam?310+544*v:kick?286+473*v:141+312*v)*power;
                radius=(1.53f+4.73f*b*b*b)*(.7f+.3f*power);
                stretch=.53f+.55f*w;rot=seed+s*11*t;
                alpha=(.81f+.18f*u)*unit((1-age)*6);
            }else{
                float life=(slam?.36f+.29f*v:kick?.28f+.22f*v:.20f+.16f*v)*(.73f+.27f*power);
                age=t/life;
                if(age>=1)continue;
                float spread=(1-std::exp(-(kick?7.7f:10.f)*t))*power;
                float speed=.18f+.82f*b;
                travel=(slam?242:kick?181:106)*speed*spread;
                rise=(slam?12+119*u*u:kick?10+136*u*speed:5+32*u)*spread+age*4;
                radius=(slam?26:13)+(slam?75:kick?53:38)*std::sqrt(age)*(.65f+.5f*w);
                stretch=kick?.57f+.34f*u:slam?.38f+.4f*u:.33f+.29f*w;
                rot=(kick?.52f:.22f)*s+.45f*age*s;
                alpha=(.79f+.23f*b)*(.60f+.40f*fill)*(1-age)*(1-age)*(1+1.75f*age);
            }
            if(alpha<.012f || dust_frame::n==dust_frame::maxDots)continue;
            Vec pos=start+(dir*travel+Vec{0,rise,0})*q.scale;
            Vec eye=view.eye(pos);
            if(eye.z>=-.002f)continue;
            float inv=-1/eye.z,z=.5f+.5f*(-view.k+view.w*inv);
            if(z<0 || z>1)continue;
            float rad=radius*q.scale*inv/32768;
            dust_frame::list[dust_frame::n++]={{eye.x*proj[0]*inv-proj[2],eye.y*proj[1]*inv-proj[3],z,eye.z},
                {rad*proj[0],rad*proj[1],stretch,rot},{age,seed,alpha,(rise+3)/radius},
                {u,grain?1.f:0.f,kick?1.f:0.f,1.f}};
        }
    }
    std::sort(dust_frame::list,dust_frame::list+dust_frame::n,[](const auto& a,const auto& b){return a.pos[3]<b.pos[3];});
    if(soil::trace() && dust_frame::n)fprintf(stderr,"[drift] %u %u\n",soil::tick,dust_frame::n);
}
}
