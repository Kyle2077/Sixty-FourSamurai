#pragma once
// A stable identity for each folded mesh from maple.leaves. No ambient spawns.
namespace grove {
struct Origin {float x,z,y,r;};
inline constexpr Origin origin[]={
#include "maple_origins.h"
};
inline constexpr unsigned size=sizeof(origin)/sizeof(origin[0]);
struct Pose {float x,y,z,cell,qx,qy,qz,qw;};
inline Pose poses[size]{};
inline unsigned revision=0;
inline float cx(int i){return i<32?-1400.f+400.f*(i%8):-1200.f+800.f*(i-32);}
inline float cz(int i){return i<32?1200.f-800.f*(i/8)+(i==24?120.f:0.f):1800.f;}
inline int locate(float x,float z){
    return z>=1600?32+int((x+1600)/800):int((x+1600)/400)+8*(3-int((z+1600)/800));
}
}
