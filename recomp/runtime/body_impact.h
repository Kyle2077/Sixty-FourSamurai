#pragma once
// Native poses only. The two shoulder and hip joint pairs rotate with the
// torso. Weapons, loose clothing, feet and hands are not contact sensors.
struct ImpactState {
    bool seen=false,armed=false,down=false;
    float lastHeight=0;
};
static ImpactState falls[2];
static void impact(int i){
    auto& state=falls[i];
    const auto& b=pose[i];
    const Leg& l=b.leg[0];const Leg& r=b.leg[1];
    if(!b.center.ok || !l.hip.ok || !r.hip.ok || !b.shoulder[0].ok || !b.shoulder[1].ok ||
       !l.knee.ok || !l.foot.ok || !r.knee.ok || !r.foot.ok){
        state=ImpactState{};return;
    }
    const float length=((l.hip.p-l.knee.p).len()+(l.knee.p-l.foot.p).len()+
                        (r.hip.p-r.knee.p).len()+(r.knee.p-r.foot.p).len())*.5f;
    if(length<.0001f || b.center.y.len()<.5f){state=ImpactState{};return;}
    Vec up=b.center.y*(1.f/b.center.y.len());
    Vec hip=(l.hip.p+r.hip.p)*.5f;
    Vec top=(b.shoulder[0].p+b.shoulder[1].p)*.5f;
    auto height=[&](Vec p){return (p-b.center.p).dot(up)/length;};
    const float pelvis=height(hip),chest=height(top);
    const float bottom=std::min(pelvis,chest);
    const float drop=state.lastHeight-bottom;
    // A flat or inverted torso must approach the ground at speed.
    // Unlock a reduced second burst only after both ends visibly leave the floor.
    if(pelvis>.65f && chest>pelvis+.36f)state.down=false;
    if(bottom>.54f)state.armed=true;
    const bool low=bottom<.255f && chest<.55f && chest-pelvis<.36f;
    const bool hit=state.seen && state.armed && low && drop>.07f;
    const int kind=hit?(state.down?4:3):0;
    if(hit){
        Vec h=hip-up*(pelvis*length),s=top-up*(chest*length);
        // Begin nearer the end that touches first. Spread along the torso.
        float weight=std::max(.12f,std::min(.88f,.5f+(pelvis-chest)*1.45f));
        Vec p=h+(s-h)*weight,axis=s-h;
        if(axis.len()<.08f*length)axis=b.shoulder[1].p-b.shoulder[0].p;
        float force=std::max(.76f,std::min(1.18f,.66f+drop));
        if(mist::sensing)mist::hit[i]=mist::current.world(p,kind==3?force:.55f*force);
        else if(powder::active)powder::hit(i,kind,p,axis,length,force);
        else if(canopy::active)canopy::hit(i,kind,p,axis,length,force);
        else soil::slam(i,kind,p,axis,length,force);
        state.down=true;state.armed=false;
    }
    if(soil::trace())fprintf(stderr,"[body] %u %u %d %.4f %.4f %.4f %.4f %d %d\n",hw_frame_number(),ss60::stamp,i,pelvis,chest,drop,length*32768,kind,int(state.armed));
    state.seen=true;state.lastHeight=bottom;
}
