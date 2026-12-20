// SS64 offline HD interpolation. Keep the native HD triangles and the interpolated
// triangles separate. Never run a second simulation or invoke effect capture twice.
namespace ss60 {
struct Pose { float obj[16], cam[16]; };
struct View { float mv[16], obj[16]; bool draw=false; };
using Key = std::tuple<u32,u16,u16,u32,int>;
static std::map<Key,Pose> previous, current;
static std::map<Key,int> instances;
static std::vector<HdTri> tris;
static u32 stamp=~0u, lastTick=0, lastPart=~0u, lastSelect=0;
static unsigned matched=0, blocks=0;
static bool stage=false, enabled=false, adjacent=false;
static const bool trace=std::getenv("SS64_LOG_60")!=nullptr;

static bool requested() {
    static const bool dump=std::getenv("SS64_DUMP_HD")!=nullptr;
    return g_settings.fights_60fps && g_settings.enhanced && !netplay_active()
        && (!g_video_cfg.headless || dump) && !savestate_skip_video()
        && !std::strcmp(g_game.name,"sams64");
}
static bool live(u32 f) {
    // The stage flag can drop to 0 when a fight moves to another area.
    const u32 select=hw_read32(0x8006A87Cu);
    const u8 flag=hw_read8(0x8000DF28u);
    const bool playing=hw_read8(0x8006A503u)==1 && !(g_game.debug_view && g_game.debug_view());
    const bool selecting=select && select!=lastSelect;
    if(!playing) stage=false;
    else if(flag==2 || flag==3) stage=true;
    else if(selecting) stage=false;
    lastSelect=select;
    const u32 part=hw_read32(0x8006A444u);
    const bool hp=int32_t(hw_read32(0x8003DDD4u))>0 && int32_t(hw_read32(0x8003E0ACu))>0;
    // Some arenas never raise the stage flag. Require two consecutive
    // advances of the fight clock with a stable select timer to confirm play.
    const bool step=lastPart<30 && part==(lastPart+1)%30;
    const bool gap=f<stamp || f-stamp>12;
    static u32 pending=0;
    if(stage || !playing || flag!=0 || selecting || !hp || gap ||
       hw_read32(0x8006A48Cu)==0) pending=0;
    else if(step){
        if(pending && f>pending && f-pending<12) stage=true;
        pending=f;
    }else if(part!=lastPart) pending=0;
    if(!stage || !hp || gap) lastTick=0;
    else if(step) lastTick=f;
    lastPart=part;
    if(trace && (f%120<2))
        fprintf(stderr,"[ss60-gate] %u play=%d flag=%d stage=%d hp=%d part=%u last=%u\n",f,playing,flag,stage,hp,part,lastTick);
    return stage && hp && lastTick && f-lastTick<12;
}
static void start(u32 f) {
    if(stamp==f) return;
    const bool active=requested() && live(f);
    adjacent=enabled && active && f==stamp+2;
    enabled=active;
    stamp=f;
    previous.clear();
    if(adjacent) previous.swap(current);
    current.clear(); instances.clear(); tris.clear(); matched=blocks=0;
}
// Polar decomposition of the midpoint of two near-rigid transforms.
// Never blend a large cut, a handedness change, or a scaled basis.
float dot(const float *a,const float *b) {return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
bool halfway(const float* a,const float* b,float* out) {
    std::copy_n(b,16,out);
    if (memcmp(a,b,16*sizeof(float))==0) return true;
    for(int j=0;j<12;j+=4){
        if(std::abs(dot(a+j,a+j)-1)>.01f || std::abs(dot(b+j,b+j)-1)>.01f ||
           std::abs(a[12+j/4]-b[12+j/4])>.02f) return false;
    }
    auto det3=[](const float *x){
        return x[0]*(x[5]*x[10]-x[6]*x[9])+x[1]*(x[6]*x[8]-x[4]*x[10])+x[2]*(x[4]*x[9]-x[5]*x[8]);
    };
    if(det3(a)*det3(b)<.97f) return false;
    float r[16];
    for(int i=0;i<16;++i) r[i]=(a[i]+b[i])*.5f;
    for(int k=0;k<5;++k) {
        float c[12]{};
        for(int j=0;j<3;++j) {
            auto x=r+4*((j+1)%3), y=r+4*((j+2)%3);
            for(int i=0;i<3;++i) c[j*4+i]=x[(i+1)%3]*y[(i+2)%3]-x[(i+2)%3]*y[(i+1)%3];
        }
        float det=dot(r,c);
        // A relative turn larger than about 134 degrees is ambiguous.
        if(std::abs(det)<.15f) return false;
        for(int j=0;j<12;++j) r[j]=.5f*(r[j]+c[j]/det);
    }
    std::copy_n(r,16,out);
    return true;
}
static View prepare(u32 rom,u16 flags,const float* obj,int mount) {
    View v;
    if(!enabled) return v;
    Key key{rom,flags,m_paletteState3d,m_dl_upload,mount<<20};
    const int occurrence=instances[key]++;
    std::get<4>(key)+=occurrence;
    Pose& p=current[key];
    std::copy_n(obj,16,p.obj); std::copy_n(m_cameraMatrix,16,p.cam);
    ++blocks;
    if(!adjacent) return v;
    float cam[16];
    std::copy_n(obj,16,v.obj); std::copy_n(p.cam,16,cam);
    auto it=previous.find(key);
    // New or unmatched effects draw at the current transform.
    if(it!=previous.end() && halfway(it->second.cam,p.cam,cam) &&
       halfway(it->second.obj,p.obj,v.obj)) ++matched;
    if(m_dl_upload & 0x400) matmul4(v.mv,cam,v.obj);
    else std::copy_n(v.obj,16,v.mv);
    v.draw=true;
    return v;
}

// Use the original, still unclipped triangle. Re-evaluate the facing, lighting
// and wide projection with its half-step transform, including newly visible faces.
static void project(const View& v, const polygon& p, u16 flags) {
    if(p.n!=3 || tris.size()>200000) return;
    float eye[4], normal[4];
    vecmatmul4(eye,v.mv,p.vert[0].worldCoords);
    if(eye[2]>0) return;
    if(flags&0x10) {
        vecmatmul4(normal,v.mv,p.faceNormal);
        if(vecDotProduct(eye,normal)>=0) return;
    }
    ClipVert clip[10];
    for(int i=0;i<3;++i) {
        const polyVert& a=p.vert[i];
        float c[4];
        if(i) vecmatmul4(eye,v.mv,a.worldCoords);
        vecmatmul4(c,m_projectionMatrix,eye);
        float l=a.light;
        if((flags&8) && m_lightStrength>0 && !p.arc) {
            vecmatmul4(normal,v.obj,a.normal);
            if(vecDotProduct(normal,normal)>0.000001f) {
                normalize(normal);
                l=std::clamp(-vecDotProduct(normal,m_lightVector)*m_lightStrength*16384.0f,0.0f,255.0f);
            }
        }
        vecmatmul4(normal,v.mv,a.normal);
        clip[i]={c[0],c[1],c[2],c[3],{a.texCoords[0],a.texCoords[1],l,normal[0],normal[1],normal[2]}};
        if((p.surface>=4 && p.surface<=6) || p.surface==28 || p.surface==35){
            clip[i].p[6]=(p.bx+32768.f*a.worldCoords[2])/3240.f;
            clip[i].p[7]=(p.bz+32768.f*a.worldCoords[0])/(p.surface==4?1620.f:3240.f);
        }
    }
    HdVert h[10];
    const int n=project_hd(h,clip,3,g_view_offx,g_view_offy);
    if(n<3) return;
    HdTri t{};
    hd_material(t,&p);
    t.clip_l=g_view_left; t.clip_t=g_view_top; t.clip_r=g_view_right; t.clip_b=g_view_bottom;
    for(int j=1;j+1<n;++j) {
        t.v[0]=h[0]; t.v[1]=h[j]; t.v[2]=h[j+1];
        tris.push_back(t);
    }
}
static bool midpoint(u32 f) {
    return adjacent && stamp+1==f && matched && !tris.empty() &&
        !g_hd_tris.empty() && requested();
}
static bool present() {
    const u32 f=hw_frame_number();
    const bool mid=midpoint(f);
    if(trace && enabled)
        fprintf(stderr,"[ss60] %u %s %u/%u tris=%zu native=%zu\n",f,
                mid?"mid":"native",matched,blocks,tris.size(),g_hd_tris.size());
    return mid;
}
} // namespace ss60
