#pragma once
namespace fog_capture {
using namespace ::mist;
static void snapshot(bool mid){
    picture=mid && half.valid?half:current;
    if(!current.valid || mid || stamp==ss60::stamp || mode()!=2)return;
    using namespace shadow_steps;
    if(ss60::stamp<stamp || ss60::stamp-stamp>4)
        for(auto& f:falls)f=ImpactState{};
    stamp=ss60::stamp;
    if(plane::picture.valid)projectShadows();
    for(int i=0;i<2;i++){
        hit[i]={};
        if(plane::picture.valid){
            sensing=true;impact(i);sensing=false;
        }
        if(getenv("MIST_LOG") && hit[i].w>0)
            fprintf(stderr,"[impact] %u player %d center %.1f %.1f %.1f power %.2f\n",
               hw_frame_number(),i,hit[i].x,hit[i].y,hit[i].z,hit[i].w);
    }
}
}
