#pragma once
#include <cstring>
#include "game.h"
#include "frontend/settings.h"
#include <cmath>
namespace sun {
inline bool allowed(){
    static const bool ss64=!std::strcmp(g_game.rom_folder,"sams64");
    return ss64 && g_settings.enhanced_stages;
}
inline bool enabled(){return allowed() && g_settings.stage_lighting;}
inline bool airOn(){return allowed() && g_settings.stage_air;}
inline bool environment(){return allowed() && g_settings.stage_effects;}
inline bool wood(){return allowed() && g_settings.hd_stages;}
inline float light[4]{};
inline unsigned stamp=~0u;
inline void observe(const float* v,float power,unsigned f){
    float n=std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
    if(n<.00001f)return;
    for(int i=0;i<3;++i)light[i]=v[i]/n;
    light[3]=power;
    stamp=f;
}
}
