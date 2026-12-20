// Deterministic curved leaves in model space. Shared by the native and
// interpolated views. A plant is never rotated to face the camera.
namespace sedge {
#if __has_include("grass_roots.h")
#include "grass_roots.h"
static int strip(u32 id) {
    if(id<0xea305 || id>0xea3ad || (id-0xea305)%7) return -1;
    int n=(id-0xea305)/7;
    if(n>=15)n-=15;
    return n<10 && edges[n][0].h ? n : -1;
}
static float profile(int x) {
    // Sample the original 4bpp silhouette in page zero. No extra texture.
    static const auto silhouette=[]{
        std::array<float,256> a{};
        for(int u=0;u<256;++u){
            int v=801;
            while(v<862 && !(15 & (m_texturerom[v*512+u/2]>>(4*(u&1))))) ++v;
            a[u]=.38f+.62f*(862-v)/61;
        }
        return a;
    }();
    return silhouette[x&255];
}
struct Garden {
    std::vector<HdTri>& buffer;
    const float* mv;
    unsigned seed;
    bool maple,spring,frost;
    float rand01(){
        seed=seed*1664525u+1013904223u;
        return float(seed>>8)/16777216.f;
    }
    ClipVert point(float x,float y,float z,float tip,float tint){
        if(frost){x=-x;z=-z;}
        else if(spring){float old=x;x=-z;z=old;}
        float p[]={x/32768,y/32768,z/32768,1},e[4],c[4];
        vecmatmul4(e,mv,p);vecmatmul4(c,m_projectionMatrix,e);
        return {c[0],c[1],c[2],c[3],{tip,tint,0,0,1,0}};
    }
    void tri(const ClipVert& a,const ClipVert& b,const ClipVert& c){
        ClipVert f[]={a,b,c}; HdVert h[10];
        const int n=project_hd(h,f,3,g_view_offx,g_view_offy);
        if(n<3)return;
        HdTri t{}; t.surface=7; t.palOffset=frost?0x47f:maple?0x470:0x450; // 0x47f selects the frosted blade ramp
        t.clip_l=g_view_left;t.clip_r=g_view_right;t.clip_t=g_view_top;t.clip_b=g_view_bottom;
        for(int i=2;i<n;++i){
            t.v[0]=h[0];t.v[1]=h[i-1];t.v[2]=h[i];
            buffer.push_back(t);
        }
    }
    void tuft(float x,float y,float z,float size,int column){
        const float scale=size*(.74f+.37f*rand01());
        const float wind=(rand01()-.5f)*.42f;
        const float angle=rand01()*6.2832f;
        const int count=maple?19:24;
        for(int k=0;k<count;++k){
            float a=angle+k*2.39996f, dx=cosf(a),dz=sinf(a);
            float r=rand01(),spread=r*size*(maple?.21f:.46f);
            float h=scale*profile(column+k*3)*(1.18f-.42f*r)*(.79f+.48f*rand01());
            float w=(maple?2.4f:1.65f)*(.64f+.81f*rand01());
            float lean=(.1f+r*.65f)*h;
            float bx=dx*lean+wind*h, bz=dz*lean;
            float wx=-dz*w,wz=dx*w;
            float u=x+dx*spread,v=z+dz*spread;
            float tone=.68f+.56f*rand01()+.10f*dx;
            auto p=point(u-wx,y,v-wz,0,tone*.78f);
            auto q=point(u+wx,y,v+wz,0,tone);
            auto l=point(u+.26f*bx-.69f*wx,y+.62f*h,v+.26f*bz-.69f*wz,.58f,tone*.84f);
            auto m=point(u+.26f*bx+.69f*wx,y+.62f*h,v+.26f*bz+.69f*wz,.58f,tone*1.09f);
            auto t=point(u+bx,y+h,v+bz,1,tone);
            tri(p,q,l);tri(l,q,m);tri(l,m,t);
        }
    }
    void grow(int court,int line){
        if(maple){
            const Root* path=edges[line];
            for(int i=1;i<10 && path[i].h;++i){
                auto a=path[i-1],b=path[i];
                int count=int(hypotf(b.x-a.x,b.z-a.z)/22+.5f);
                for(int j=0;j<count;++j){
                    float f=(j+.15f+.7f*rand01())/count;
                    tuft(a.x+(b.x-a.x)*f,a.y,a.z+(b.z-a.z)*f,a.h,i*63+j*13);
                }
            }
        }else{
            for(auto p:clumps)if(p.slot==court)
                tuft(p.x,-2,p.z,p.h,2*p.x+p.z);
        }
    }
};
static void plant(int court,int line,const float* mv,const ss60::View& half,bool spring,bool frost){
    unsigned seed=671u+unsigned(31*court+line)*21991u;
    Garden{g_hd_tris,mv,seed,line>=0,spring,frost}.grow(court,line);
    if(half.draw)Garden{ss60::tris,half.mv,seed,line>=0,spring,frost}.grow(court,line);
}
#else
// No placement data generated yet. Keep native grass cards and the HD floor.
static int strip(u32){return -1;}
static void plant(int,int,const float*,const ss60::View&,bool,bool){}
#endif
} // namespace sedge
