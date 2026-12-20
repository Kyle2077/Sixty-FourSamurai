// One HD draw command per fighter block. Keep the original software polygon,
// hit tests, callbacks and snapshots intact. A tagged backup is drawn if the
// optional D3D resources cannot be created. No per-triangle CPU skinning.
namespace haoh_pose {
static bool push(u32 id,u16 flags,const float* obj,const ss60::View& half) {
    // Poppy and some alternate hands use 0x10 without the fighter lighting bit.
    const bool companion=id>=0x25f9fd && id<=0x25fb31;
    const bool newCast=(id>=0x13154e && id<=0x1319c3) || (id>=0x131c7f && id<=0x131deb);
    const bool shiki=(id>=0x1319ca && id<=0x131ad4) || id==0x131b05;
    if(!fighter_toon() || !g_settings.enhanced || !(flags&(id>=0x13119d?0x18:8)) ||
       (!companion && !newCast && !shiki && (id<0x130ba0 || id>0x13154d)) ||
       std::strcmp(g_game.name,"sams64") || netplay_active() || savestate_skip_video()) return false;
    static const bool dump=std::getenv("SS64_DUMP_HD")!=nullptr;
    if(g_video_cfg.headless && !dump) return false;

    const int side=(flags>>8)&1;
    // The first halfword is the fighter ID. Style and costume are separate
    // from identity. Read live colors from this draw's player palette bank.
    const u32 player=0x8003DBD0u+side*0x2D8;
    const unsigned fighter=mem_r16(player);
    if(!haoh_has_block(id,fighter))return false;
    const u32 pal=side?((m_paletteState3d>>8)&0x3f)*0x80:0;
    auto emit=[&](std::vector<HdTri>& list,const float* m){
        HdTri t{};
        t.texIndex=0xff;t.texPageSmall=side|(newCast?fighter<<8:0); // Draw markers only. The Kazamas share belt packets.
        t.palOffset=id;
        t.colorIndex=pal;
        t.clip_l=g_view_left;t.clip_r=g_view_right;t.clip_t=g_view_top;t.clip_b=g_view_bottom;
        const float sx=(flags&0x40)?m_modelscalez/256.f:1.f;
        const float sy=(flags&0x40)?m_modelscaley/256.f:1.f;
        const float sz=(flags&0x40)?m_modelscalex/256.f:1.f;
        const float* p=m_projectionMatrix;
        float data[21]={
          m[0]*sx,m[4]*sy,m[8]*sz,m[12],
          m[1]*sx,m[5]*sy,m[9]*sz,m[13],
          m[2]*sx,m[6]*sy,m[10]*sz,m[14],
          p[0],p[5],p[8],p[9],p[10],p[14],g_view_offx,g_view_offy,float(pal)};
        static_assert(sizeof(t.v)>=sizeof(data));
        memcpy(t.v,data,sizeof(data));list.push_back(t);
    };
    float mv[16];
    if(m_dl_upload&0x400)matmul4(mv,m_cameraMatrix,obj);
    else memcpy(mv,obj,sizeof(mv));
    emit(g_hd_tris,mv);
    if(half.draw)emit(ss60::tris,half.mv);
    static const bool trace=std::getenv("SS64_TEST_HAOH_LOG")!=nullptr;
    if(trace)fprintf(stderr,"[haoh] %u P%d %06X %04X mid=%d pal=%x style=%u palette=%u\n",
                     hw_frame_number(),side+1,id,flags,half.draw,pal,mem_r8(player+9),mem_r8(player+13));
    return true;
}
}
