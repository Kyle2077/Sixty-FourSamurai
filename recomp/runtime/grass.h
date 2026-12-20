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
// Roots, random sequence and silhouette are fixed per strip or courtyard cell.
// Keep the unrotated points so seasons and interpolated views share one mesh.
struct Point { float x,y,z,tip,tint; };
struct Blade { Point v[5]; };
struct Builder {
    std::vector<Blade>& blades;
    unsigned seed;
    bool maple;
    float rand01(){
        seed=seed*1664525u+1013904223u;
        return float(seed>>8)/16777216.f;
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
            blades.push_back({{
                {u-wx,y,v-wz,0,tone*.78f},
                {u+wx,y,v+wz,0,tone},
                {u+.26f*bx-.69f*wx,y+.62f*h,v+.26f*bz-.69f*wz,.58f,tone*.84f},
                {u+.26f*bx+.69f*wx,y+.62f*h,v+.26f*bz+.69f*wz,.58f,tone*1.09f},
                {u+bx,y+h,v+bz,1,tone}
            }});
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
struct Garden {
    std::vector<HdTri>& buffer;
    const float* mv;
    bool maple,spring,frost;

    // Reject only if the first plane that would clip the blade removes
    // every point. Mixed cases keep the original intersections and order.
    static bool outside(const ClipVert (&points)[5]){
        unsigned any=0,all=0x7f;
        for(const auto& p:points){
            const float x=p.x*(1.f/HD_WIDE_CLIP);
            const unsigned code=(p.w<.000001f) | ((-x>p.w)<<1) | ((x>p.w)<<2) |
                ((-p.y>p.w)<<3) | ((p.y>p.w)<<4) | ((-p.z>p.w)<<5) | ((p.z>p.w)<<6);
            any|=code;
            all&=code;
        }
        return (all & (any & -any))!=0;
    }

    void draw(const std::vector<Blade>& blades){
        HdTri t{};
        t.surface=7;
        t.palOffset=frost?0x47f:maple?0x470:0x450;
        t.clip_l=g_view_left;t.clip_r=g_view_right;t.clip_t=g_view_top;t.clip_b=g_view_bottom;
        auto emit=[&](const HdVert& a,const HdVert& b,const HdVert& c){
            t.v[0]=a;t.v[1]=b;t.v[2]=c;
            buffer.push_back(t);
        };
        for(const auto& blade:blades){
            ClipVert f[5];
            bool inside=true;
            for(int i=0;i<5;++i){
                auto [x,y,z,tip,tint]=blade.v[i];
                if(frost){x=-x;z=-z;}
                else if(spring){float old=x;x=-z;z=old;}
                float p[]={x/32768,y/32768,z/32768,1},e[4],c[4];
                vecmatmul4(e,mv,p);vecmatmul4(c,m_projectionMatrix,e);
                f[i]={c[0],c[1],c[2],c[3],{tip,tint,0,0,1,0}};
                // Match project_hd's wide X scale and all seven clip planes.
                inside &= c[3]>=0.000001f && fabsf(c[0]*(1.f/HD_WIDE_CLIP))<=c[3] &&
                          fabsf(c[1])<=c[3] && fabsf(c[2])<=c[3];
            }
            HdVert h[10];
            static constexpr int faces[][3]={{0,1,2},{2,1,3},{2,3,4}};
            if(inside){
                // Project five distinct points instead of nine triangle corners.
                for(auto& v:f)v.x*=1.f/HD_WIDE_CLIP;
                project_clipped_hd(h,f,5,g_view_offx,g_view_offy);
                for(const auto& face:faces)emit(h[face[0]],h[face[1]],h[face[2]]);
            }else{
                if(outside(f))continue;
                // At an edge, keep the original triangle order and clip each fan.
                for(const auto& face:faces){
                    const ClipVert tri[]={f[face[0]],f[face[1]],f[face[2]]};
                    const int n=project_hd(h,tri,3,g_view_offx,g_view_offy);
                    for(int i=2;i<n;++i)emit(h[0],h[i-1],h[i]);
                }
            }
        }
    }
};
static void plant(int court,int line,const float* mv,const ss60::View& half,bool spring,bool frost){
    struct Mesh { std::vector<Blade> blades; bool built=false; };
    static Mesh cells[32],strips[sizeof(edges)/sizeof(edges[0])];
    const bool maple=line>=0;
    auto& mesh=maple?strips[line]:cells[court];
    if(!mesh.built){
        const unsigned seed=671u+unsigned(31*court+line)*21991u;
        Builder{mesh.blades,seed,maple}.grow(court,line);
        mesh.built=true;
    }
    const auto first=g_hd_tris.size();
    Garden{g_hd_tris,mv,maple,spring,frost}.draw(mesh.blades);
    if(!half.draw)return;
    // An unchanged view has the same projection, clipping and palette in
    // both buffers. Copy only this patch, preserving its submission order.
    if(!memcmp(mv,half.mv,sizeof(half.mv))){
        ss60::tris.insert(ss60::tris.end(),g_hd_tris.begin()+first,g_hd_tris.end());
    }else{
        Garden{ss60::tris,half.mv,maple,spring,frost}.draw(mesh.blades);
    }
}
#else
// No placement data generated yet. Keep native grass cards and the HD floor.
static int strip(u32){return -1;}
static void plant(int,int,const float*,const ss60::View&,bool,bool){}
#endif
} // namespace sedge
