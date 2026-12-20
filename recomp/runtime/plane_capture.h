#pragma once
#include <vector>
#include <utility>
#include <cmath>
#include <cstdint>
namespace plane {
struct Vertex {float x,y,z,u,v; unsigned tex;};
struct Shot {
    float up[3]{},right[3]{},projection[4]{},offset=0;
    bool valid=false,axes=false;
    std::vector<Vertex> body, backup;
    void clear(){valid=axes=false;body.clear();backup.clear();}
    void block(bool blob,bool stage,const float* m,const float* p,float ox,float oy){
        // The camera already includes pitch. The first level piece also contains the
        // world's yaw, unlike the view matrix (yaw is baked into the object packet).
        if(stage && !axes && m[5]>.55f && std::abs(m[4])<.25f){
            float len=std::sqrt(m[8]*m[8]+m[9]*m[9]+m[10]*m[10]);
            if(len>.01f){for(int k=0;k<3;k++)right[k]=m[8+k]/len;axes=true;}
        }
        if(!blob || valid || m[5]<.35f || p[0]<=0 || p[5]<=0)return;
        const float n=std::sqrt(m[4]*m[4]+m[5]*m[5]+m[6]*m[6]);
        offset=0;
        for(int k=0;k<3;k++){up[k]=m[4+k]/n;offset-=up[k]*m[12+k];}
        projection[0]=p[0];projection[1]=p[5];projection[2]=p[8]-ox/256;projection[3]=p[9]+oy/256;
        valid=true;
    }
};
inline Shot current,half,picture;
// Flat shadow blocks for all fighters, including the alternate LODs.
inline bool shadow(unsigned id){return id>=0x24a97b && id<=0x24af47 && (id-0x24a97b)%7==0;}
inline void snapshot(bool mid,bool clearAfter){
    auto& s=mid?half:current;
    // At 30 fps the same native display list can be presented twice.
    // Retain it until the actual vblank clear, just like g_hd_tris.
    if(clearAfter) std::swap(picture,s);
    else picture=s;
}
}
