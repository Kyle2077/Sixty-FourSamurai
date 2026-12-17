#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>
#include <cstdint>
#include <fstream>
#include <string>
using u16=uint16_t;using u8=uint8_t;using s16=int16_t;using u32=uint32_t;
struct polyVert{float worldCoords[4],texCoords[2];};
std::vector<u16> m_vertsrom(0xc00000);
struct {const char* rom_folder;}g_game={"sams64"};
u32 hw_frame_number(){return 0;}
#include "../recomp/runtime/normal_trails.h"
int main(){
 for(int i=0;i<6;i++){
  std::ifstream f("lab/buildLocal/roms/sams64/002-vt0"+std::to_string(i+1)+"a."+std::to_string(17+i),std::ios::binary);
  std::vector<u16> v(0x200000);if(!f.read((char*)v.data(),0x400000))return 2;
  for(size_t j=0;j<v.size();++j)m_vertsrom[(i/3)*0x600000+j*3+i%3]=v[j];
 }
 for(int i=0;i<48;i++){
  u32 id=normal_fx::first+i*7;const auto* b=m_vertsrom.data()+id*3;
  u32 a[4]={b[0],b[1],b[3],b[4]},n[4]={b[6],b[7],b[9],b[10]};
  for(auto& x:a)x|=u32(b[2])<<16;
  auto* s=normal_fx::select(id,a,n,0);if(!s)return 3;
  const float test[3]={43,8,-285}, zero[3]={};
  bool changed=i/6==1||i/6==2||i/6==3;
  if(changed!=(s->profile>=0))return 9;
  if(changed){
   if(s->strip.empty() || s->axis!=1)return 10;
   for(float z:{-350.f,-285.f,-220.f,0.f}){
    const float anchor[3]={0,0,z};
    auto arc=[&](float t,float u){return s->crescent(s->profile,t,u,anchor);};
    for(float t:{0.f,1.f}){
     auto tip=arc(t,0),edge=arc(t,1);
     if(std::abs(tip.y-edge.y)>.001f||tip.x!=edge.x||arc(.5f,1).y<=tip.y)return 11;
    }
    for(int k=1;k<s->segments;k++){
     float t=float(k)/s->segments;
     if(arc(t,0).y<=arc(t,1).y)return 12;
     for(float u:{0.f,1.f})if(arc(t,u).x<=arc(t-1.f/s->segments,u).x)return 13;
    }
   }
  }
  if((s->thrust>=0)!=(i/6==6))return 14;
  if(s->ribbon()){
   for(int f=0;f<s->segments*2*s->bands;++f){
    polyVert v[3]{},o[3]{};
    s->triangle(v,f,test,i/6);s->triangle(o,f,zero,i/6);
    for(int k=0;k<3;++k){
     for(auto x:v[k].texCoords) if(!(x>=0 && x<=1))return 15;
     for(int j=0;j<3;++j){
      float x=v[k].worldCoords[j];
      if(!std::isfinite(x)||std::abs(x)>0.1f)return 5;
      if(s->profile<0 && s->thrust<0 && v[k].texCoords[0]<=.24f && x!=o[k].worldCoords[j])return 6;
     }
     if(s->profile<0 && s->thrust<0 && v[k].worldCoords[2]>o[k].worldCoords[2]+.002f)return 7;
    }
   }
  }else{
   for(auto& n:s->nodes){
    polyVert v{};v.worldCoords[s->axis]=n.p.x/32768.f;v.worldCoords[2]=n.p.y/32768.f;
    s->apply(v,test);
    for(int j=0;j<3;++j)if(!std::isfinite(v.worldCoords[j]))return 8;
   }
  }
  for(auto& v:s->strip.empty()?s->nodes:s->strip)if(!std::isfinite(v.out.x+v.out.y)||v.u<0||v.u>1||v.t<0||v.t>1)return 4;
 }
 puts("48/48 valid geometry, 18 crescent profiles plus 6 thrusts OK");
}
