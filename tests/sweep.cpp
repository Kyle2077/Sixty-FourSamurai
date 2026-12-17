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
std::vector<u8> m_texturerom(0x1000000);
#include "../recomp/runtime/hd3d.h"
#include "../recomp/runtime/sweep145.h"
#include "../recomp/runtime/blade_material.h"
using V=sweep145::Vec;
static V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
int main(){
 for(int i=0;i<6;i++){
  std::ifstream f("lab/buildLocal/roms/sams64/002-vt0"+std::to_string(i+1)+"a."+std::to_string(17+i),std::ios::binary);
  std::vector<u16> v(0x200000);if(!f.read((char*)v.data(),0x400000))return 2;
  for(size_t j=0;j<v.size();++j)m_vertsrom[(i/3)*0x600000+j*3+i%3]=v[j];
 }
 std::ifstream tex("lab/buildLocal/roms/sams64/002-tx02a.14",std::ios::binary);
 if(!tex.read((char*)m_texturerom.data()+0x400000,0x400000))return 3;
 // The material-only moves must keep every original position.
 int matched=0,vertices=0;
 for(u32 id=0;id<0x80000;++id){
  const auto* b=m_vertsrom.data()+id*3;
  u32 a[]={b[0],b[1],b[3],b[4]}, n[]={b[6],b[7],b[9],b[10]};
  for(auto& x:a)x|=u32(b[2])<<16;
  const auto* p=blade_mesh::select(id,a,n);
  auto in=[&](u32 start,u32 end){return id>=start && id<=end && (id-start)%7==0;};
  if(bool(p)!=(in(0x4792,0x4825)||in(0x486b,0x4913)||in(0x7b7ba,0x7b7dd)||in(0x7bad1,0x7baed)
                ||in(0x7b5f3,0x7b69b)||in(0x7ba6f,0x7baca)||in(0x7b8ee,0x7b918))){
   printf("unexpected selection %06X\n",id);return 10;
  }
  if(!p)continue;
  if(!blade::active(p->phase)||arc_opacity(p->phase)<=0||arc_opacity(p->phase)>1)return 11;
  ++matched;
  float lo=1,hi=0;
  for(int k=0;k<4;++k){
   auto* face=m_vertsrom.data()+3*a[k];
   for(u32 i=0;i<n[k];++i){
    const int count=face[0]==0x96 ? 1 : 3;
    for(int j=0;j<count;++j){
     auto* q=face+3+6*j;
     polyVert v{};
     for(int c=0;c<3;++c)v.worldCoords[c]=s16(q[c])/32768.f;
     for(int c=0;c<2;++c)v.texCoords[c]=s16(q[c+4])/32768.f;
     const auto original=v;
     p->shade(v);
     if(memcmp(v.worldCoords,original.worldCoords,sizeof(v.worldCoords)))return 12;
     for(auto u:v.texCoords)if(!(u>=0 && u<=1))return 13;
     lo=std::min(lo,v.texCoords[0]);hi=std::max(hi,v.texCoords[0]);
     ++vertices;
    }
    face+=6+6*count;
   }
  }
  if(hi-lo<.5f){printf("flat shading at %06X\n",id);return 14;}
 }
 printf("Material-only: %d blocks, %d unchanged vertex positions\n",matched,vertices);
 if(matched!=104)return 15;
 for(int i=0;i<7;i++){
  int x=i<5 ? i : i+5;
  if(arc_opacity(blade::hunt+x)!=arc_opacity(blade::hunt+x+(i<5?5:2)))return 18;
 }
 // Offline only. Probe the unassigned 9205 ranges.
 const u32 candidates[][2]={{0x7c130,2}};
 for(auto& range:candidates){
  unsigned ok=0;
  for(u32 i=0;i<range[1];i++){
   const auto* b=m_vertsrom.data()+(range[0]+7*i)*3;
   u32 a[]={b[0],b[1],b[3],b[4]}, n[]={b[6],b[7],b[9],b[10]};
   for(auto& x:a)x|=u32(b[2])<<16;
   sweep145::Sweep test;
   if(test.build(a,n))++ok;
  }
  printf("Probe only %06X: %u/%u buildable\n",range[0],ok,range[1]);
 }
 int hits=0,flips=0,colors[6]={},superHits=0;
 double superMin=100,superMax=0,superArea=0;
 double minratio=100,maxratio=0,avg=0;
 for(u32 id=0;id<0x080000;++id){
  auto* b=m_vertsrom.data()+id*3;
  u32 a[4]={b[0],b[1],b[3],b[4]},n[4]={b[6],b[7],b[9],b[10]};
  for(auto& x:a)x|=u32(b[2])<<16;
  const auto* s=sweep145::select(id,a,n);
  const bool super=id>=0x7b322 && id<=0x7b4c6 && (id-0x7b322)%7==0;
  if(bool(s)!=(super || (id>=0x07ADF7 && id<=0x07B1E7 && (id-0x07ADF7)%7==0))) {printf("bad id %x\n",id);return 4;}
  if(!s)continue;
  if(super){
   if(s->phase!=tenha::first+superHits || custom_palette(s->phase) || arc_opacity(s->phase)<=0 || arc_opacity(s->phase)>=1)return 16;
   ++superHits;
  }else{
   if(s->phase<32||s->phase>37)return 5;
   colors[s->phase-32]++;
   ++hits;
  }
  double before=0,after=0;
  for(int k=0;k<4;k++)for(u32 j=0;j<n[k];++j){
   const auto* p=m_vertsrom.data()+a[k]*3+j*24+3;
   V q[3];
   for(auto& v:q){v={float(s16(p[0])),float(s16(p[1])),float(s16(p[2]))};p+=6;}
   before+=cross(q[1]-q[0],q[2]-q[0]).norm();
  }
  V prev={}; int bad=0;
  for(int f=0;f<s->faces();f++){
   polyVert v[3]{},w[3]{};s->triangle(v,f,0,256,256,256);s->triangle(w,f,64,256,256,256);
   V q[3];
   for(int k=0;k<3;k++){
    if(super){
     const float row=v[k].texCoords[0]*32768, col=v[k].texCoords[1]*1024;
     if(!(row>=19631 && row<=21552) || col<s->texStart-.01f || col>arc_end(s->phase)+.01f)return 17;
    }
    for(auto x:v[k].texCoords)if(!(x>=0&&x<=1))return 6;
    for(int j=0;j<3;j++)if(!std::isfinite(v[k].worldCoords[j])||std::abs(v[k].worldCoords[j])>.1f||w[k].worldCoords[j]!=v[k].worldCoords[j])return 7;
    q[k]=V{v[k].worldCoords[0],v[k].worldCoords[1],v[k].worldCoords[2]}*32768.f;
   }
   V normal=cross(q[1]-q[0],q[2]-q[0]);after+=normal.norm();
   // One collapsed triangle per band at each end of the ribbon.
   if((f<2*s->bands() && !(f&1)) || (f>=s->faces()-2*s->bands() && (f&1)))continue;
   if(f>0){
    if(dot(normal,prev)<0||normal.norm()<.00001f)bad++;
    prev=normal;
   }
  }
  if(bad || after<=before){printf("model %06X flips %d area %.2fx\n",id,bad,after/before);flips+=bad;}
  if(super){
   superMin=std::min(superMin,after/before);superMax=std::max(superMax,after/before);superArea+=after/before;
   continue;
  }
  minratio=std::min(minratio,after/before);maxratio=std::max(maxratio,after/before);avg+=after/before;
 }
 printf("Matched %d. Slots",hits);for(int n:colors)printf(" %d",n);
 printf(". Area min %.2f mean %.2f max %.2f. Flips %d\n",minratio,avg/hits,maxratio,flips);
 printf("Tenha %d. Area min %.2f mean %.2f max %.2f\n",superHits,superMin,superArea/superHits,superMax);
 return hits!=145||flips||minratio<=1||superHits!=61||superMin<=1;
}
