#include <cstdlib>
#pragma once
// The local X/Z axes of each plank point across/along the bridge. Transform
// the fighters and the camera independently so a pan cannot generate wind.
namespace mist {
struct V {
    float x,y,z,w;
    float dot(float a,float b,float c)const{return x*a+y*b+z*c;}
};
struct View {
    V along,up,across,eye,lens,depth;
    bool valid=false;
    void set(const float* m,int cell,const float* p,float ox,float oy){
        if(valid || p[0]<=0 || p[5]<=0)return;
        along={m[8],m[9],m[10]}; up={m[4],m[5],m[6]}; across={m[0],m[1],m[2]};
        auto origin=[&](V v){return -32768*v.dot(m[12],m[13],m[14]);};
        eye={origin(along)+1400-400*(cell%8),origin(up),origin(across)+(cell<8?400:-400)};
        lens={p[0],p[5],p[8]-ox/256,p[9]+oy/256};
        depth={p[10],p[14]};
        valid=true;
    }
    template<class P> V world(P p,float r)const{
        return {eye.x+32768*along.dot(p.x,p.y,p.z),eye.y+32768*up.dot(p.x,p.y,p.z),
                eye.z+32768*across.dot(p.x,p.y,p.z),r};
    }
};
inline View current{},half{},picture{};
inline V hit[2]{};
inline unsigned stamp=~0u;
inline bool sensing=false;
inline int mode(){
    static const int value=getenv("MIST_MODE")?atoi(getenv("MIST_MODE")):2;
    return value;
}
}
