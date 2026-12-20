// High-resolution 3D: the triangles the 3D hardware drew this frame, recorded by video3d.cpp
// in full precision so hd3d.cpp can redraw them on the GPU at any resolution.
#pragma once
namespace grove {
struct Cell {float m[16];};
struct Frame {
    Cell cell[44]; // 36 forest floor patches, 8 hedge sections
    float p[4],depth[4],center[4]; // depth[3] identifies the spring village
};
inline Frame current{},half{},picture{};
// The spring village uses the same layout rotated 90 degrees. Match ROM
// blocks, not just the stage number (winter also renders under stage 2).
constexpr unsigned springBase=0xdf421,autumnBase=0xe9fa8;
inline bool springBlock(unsigned id){
    return id>=springBase-40*7 && id<=springBase+151*7 && (id-(springBase-40*7))%7==0;
}
inline bool springFloor(unsigned id,float& x,float& z){
    int n=(int(id)-int(springBase))/7;
    if(n<0)n+=40;
    if(n>=84 && n<92)n-=20;
    if(n>=64 && n<68)n=35-(n-64);
    if(n>=68 && n<72)n=n==68?44:40+(71-n);
    if(n>=56 && n<60)n-=20;
    if(n>=76 && n<80)n-=40;
    if(n<32){
        x=-1200+800*(n/8)-(n==24?120:0);z=-1400+400*(n%8);
    }else if(n<36){
        x=-1800;z=-1200+800*(n-32);
    }else if(n<40){
        x=-1200+800*(n-36);z=1800;
    }else if(n<=50){
        // Outer bank, including two narrow corners and alternate LODs.
        static constexpr int bank[][2]={{-2200,-1200},{-2200,-400},{-2200,400},
            {-2800,400},{-2200,1200},{-2670,1260},{-2000,1800},{-2000,1800},
            {-1810,2340},{-1160,2200},{-1160,2553}};
        x=bank[n-40][0];z=bank[n-40][1];
    }else return false;
    return true;
}
// The winter mesh uses snowbank::picture for its floor, leaving the
// first 36 grove cells free for scenery. Keep the constant buffer layout.
inline int hedgeCell(int section){return section<8 ? 36+section : section-8;}
inline int hedge(unsigned id){
    // Near and distant versions of the boundary, then the outer row.
    if(id<0xea2e2 || id>0xea3c9 || (id-0xea2e2)%7)return -1;
    int n=int((id-0xea2e2)/7);
    if(n<4)return n;
    if(n>=15 && n<19)return n-15;
    return n>=30?n-26:-1;
}
inline int slot(unsigned id){
    constexpr unsigned first=0xe9fa8-40*7;
    if(id<first || id>0xea225 || (id-first)%7)return -1;
    int n=int((id-first)/7)-40;
    if(n<0)n+=40;
    if(n<36)return n;
    // The east-side hedge has two LODs, and a second pair once broken.
    if(n>=64 && n<=67)return 35-(n-64);
    if(n>=84 && n<=87)return 35-(n-84);
    if(n>=40 && n<=43)return 36+(n-40);
    if(n>=68 && n<=71)return 39-(n-68);
    if(n>=88 && n<=91)return 39-(n-88);
    return -1;
}
}
#include "maple_state.h"
#include "snow_state.h"
namespace snowbank {
// Use one visible winter cell as the camera origin for each presentation.
// The near and far LODs share the same centers.
inline grove::Frame current{},half{},picture{};
inline bool cell(unsigned id,float& x,float& z){
    constexpr unsigned base=0xf4b34;
    if(id<base-40*7 || id>=base+36*7 || (id-base+40*7)%7)return false;
    int n=(int(id)-int(base))/7;
    if(n<0)n+=40;
    if(n>=36)return false;
    x=n<32?1400-400*(n%8):-1800;
    z=n<32?-1200+800*(n/8)-(n==24?120:0):-1200+800*(n-32);
    return true;
}
}
namespace dust_frame {
struct Particle {float pos[4],shape[4],params[4],tint[4];};
constexpr unsigned maxDots=576;
inline Particle list[maxDots]{};
inline unsigned n=0;
}
#include <stddef.h>
#include <stdint.h>

struct HdVert {
    float x, y;     // window position in the 512x512 3D buffer (fractional, as MAME computes it);
                    // x can lie outside 0..512: polygons are kept for a view up to 4x wider (widescreen)
    float z;        // depth 0..1 (MAME window z; smaller = nearer, depth test is "less")
    float w;        // clip-space w (> 0 after clipping), for perspective-correct interpolation
    float s, t;     // texture coordinates (0..1 per 1024 texels, before scroll/page math)
    float nx, ny, nz;  // interpolated in camera space
    float boardU,boardV;  // stage-space UVs, independent of the native UVs
    float light;    // lighting value 0..255 (selects one of 16 brightness palettes: light / 16)
};

// These material charts use native UVs on both original and SS60 frames.
// The IDs are shared with room_shader.h, independent of the arena number.
namespace rooms {
enum : uint8_t { Inn=11, House, Cellar, Clock, Chimes, InnWall, HouseWall,
    Ship, Rug, Gallery, Harbour, Grotto, Vault, Gold, Seal, Ivory };
inline bool tagged(unsigned id){return id>=Inn && id<=Ivory;}
inline bool wall(unsigned id){return id==InnWall || id==HouseWall;}
inline bool terrain(unsigned id){return id>=Harbour && id<=Ivory;}
inline bool additional(unsigned id){
    return id==1 || id==8 || id==9 || id==13 || id==33 || id==26 || id==27;
}
inline unsigned floorFor(unsigned id){
    return id==11 ? Inn : id==28 ? House : id==13 ? Cellar : id==16 ? Clock : id==6 ? Chimes : 0;
}
}

struct HdTri {
    HdVert v[3];
    uint8_t surface;  // 0 exempt, 1 fighters, 2 environment, 3 native shadow, 4 deck, 5 yard, 6 stone, 7 grass, 8 card, 9 platform edge, 10 distant bridge, 11-26 rooms/terrain, 27 outdoor inn, 28 forest floor, 30 native hedge, 35 winter floor, 40-59 bridge railing cells
    uint8_t flat;          // 1 = flat shaded (no texture, no light): colour = palOffset + colorIndex
    uint8_t tex4bpp, texIndex, blend, arc_phase; // 0 = ordinary polygon
    uint8_t echo, echo_alpha, effect_alpha, gekko_side;
    uint16_t texPageSmall, colorIndex;
    uint32_t palOffset;
    uint16_t texscrollx, texscrolly, tex_mask_x, tex_mask_y;
    int16_t clip_l, clip_t, clip_r, clip_b;   // inclusive scissor in buffer pixels (MAME cliprect)
};

// Copy the triangles drawn since the 3D buffer was last cleared (= this frame's 3D picture)
// for display. Called when a frame is finished, before the vblank clear.
void video3d_hd_snapshot(bool clearAfter);
// Query the same 3D presentation decision while drawing the HD back layers.
bool video3d_hd_midpoint(void);
// Triangles drawn since the last 3D clear (diagnostics).
void video3d_live_tri_count(size_t* n);
// The last snapshot, in draw order. Stays valid while the game is paused.
namespace hemp { inline grove::Frame current{},half{},picture{}; }
const HdTri* video3d_hd_tris(size_t* count);
// How many times wider than the arcade's 4:3 picture the last frame's 3D view was (1 = not widescreen).
// The games' culling hooks use it to let the game send the models in the widescreen margins.
float hd3d_wide_factor(void);
// The 3D texture ROM (16 pages of 1024x1024 bytes) for uploading to the GPU.
const uint8_t* video3d_texture_rom(size_t* size);

namespace koyoku {
constexpr unsigned first_phase=64;
constexpr float opacity[]={.42f,.62f,.74f,.79f,.78f,.78f,.77f,.75f,.72f,
                           .69f,.64f,.59f,.53f,.46f,.35f,.24f,.12f};
constexpr unsigned count=sizeof(opacity)/sizeof(*opacity);
constexpr bool active(unsigned phase) { return phase-first_phase<count; }
}

// Material-only phases. The mesh, triangle order and model transform stay intact.
namespace blade {
constexpr unsigned oboro=81, snow=oboro+22, swallow=snow+25, dew=swallow+6;
constexpr unsigned rising=dew+5, back=rising+15, hunt=back+10, jar=hunt+14, end=jar+7;
constexpr bool active(unsigned phase){return phase>=oboro && phase<end;}
constexpr bool thin(unsigned phase){return phase>=snow && phase<swallow;}
constexpr unsigned bright(unsigned phase){return phase>=jar ? 0x101 : phase>=dew ? 0xa0 : 0x70;}
constexpr unsigned dark(unsigned phase){return phase>=jar ? 0x105 : phase>=dew ? 0x90 : 0xe0;}
inline float opacity(unsigned phase){
    constexpr float strokes[]={.47f,.67f,.74f,.76f,.64f,.48f,.30f,
                              .46f,.66f,.73f,.76f,.63f,.46f,.29f,
                              .44f,.62f,.72f,.78f,.74f,.62f,.45f,.26f};
    constexpr float cuts[]={.53f,.71f,.72f,.53f,.31f};
    constexpr float air[]={.51f,.69f,.76f,.73f,.58f,.35f};
    constexpr float low[]={.54f,.76f,.73f,.56f,.34f};
    if(phase< snow)return strokes[phase-oboro];
    if(phase< swallow)return cuts[(phase-snow)%5];
    if(phase< dew)return air[phase-swallow];
    if(phase< rising)return low[phase-dew];
    constexpr float up[]={.46f,.62f,.72f,.77f,.78f,.76f,.74f,.76f,.78f,.74f,.68f,.59f,.49f,.37f,.23f};
    constexpr float down[]={.55f,.70f,.78f,.77f,.73f,.66f,.56f,.46f,.34f,.21f};
    constexpr float twin[]={.52f,.69f,.76f,.73f,.62f,.46f,.27f};
    constexpr float strike[]={.51f,.70f,.78f,.74f,.62f,.44f,.25f};
    if(phase< back)return up[phase-rising];
    if(phase< hunt)return down[phase-back];
    if(phase< jar){
        // Two simultaneous seven-pose sequences. The ROM stores 5+5, then 2+2.
        const unsigned n=phase-hunt;
        return twin[n<10 ? n%5 : 5+n%2];
    }
    return strike[phase-jar];
}
}

// Tenha Fuzinzan uses the Kogetsuzan shader with a different texture strip.
// Each line is one playback sequence (117..11D). Keep the finish fading
// even when the next slash is already visible.
namespace tenha {
constexpr unsigned first=blade::end;
struct Pose { float opacity; unsigned end; };
constexpr Pose poses[]={
    {.62f,605},{.78f,733},{.79f,605},{.72f,605},{.62f,605},{.46f,605},{.29f,605},
    {.52f,733},{.72f,605},{.80f,733},{.78f,605},{.72f,733},{.62f,605},{.49f,605},{.36f,605},{.23f,605},
    {.52f,733},{.72f,605},{.80f,733},{.78f,605},{.72f,733},{.62f,605},{.49f,605},{.36f,605},{.23f,733},
    {.60f,605},{.80f,733},{.78f,605},{.68f,733},{.48f,605},{.27f,733},
    {.48f,605},{.63f,605},{.73f,733},{.78f,605},{.80f,733},{.78f,605},{.72f,733},{.61f,605},{.48f,605},{.33f,605},{.19f,733},
    {.48f,733},{.64f,605},{.76f,733},{.80f,605},{.76f,733},{.68f,605},{.59f,605},{.47f,605},{.40f,605},{.53f,733},{.68f,605},{.78f,733},
    {.80f,736},{.76f,605},{.66f,733},{.51f,605},{.36f,733},{.21f,605},{.11f,733}
};
constexpr unsigned count=sizeof(poses)/sizeof(*poses);
static_assert(count==61 && first+count<=256);
constexpr bool active(unsigned phase){return phase-first<count;}
}
// The last stroke of Tsujikaze and the Renkan Goha finisher share
// seven meshes and palette slots. Only the latter gets the extra light.
namespace seiko {
constexpr unsigned first=tenha::first+tenha::count;
constexpr unsigned count=7;
static_assert(first+count<=256);
constexpr bool active(unsigned phase){return phase-first<count;}
}
constexpr bool arc_reversed(unsigned phase){return phase==12 || phase==tenha::first+54;}
constexpr bool custom_palette(unsigned phase){return phase>=32 && !tenha::active(phase);}

// Palette slots for the normal library and each stroke of Tsujikaze.
inline unsigned arc_color(unsigned phase) {
    static constexpr unsigned char wind[]={1,2,3,4,5, 1,2,3,4,5,5,6,6, 1,2,3,4,5,6,6};
    if(seiko::active(phase))return wind[13+phase-seiko::first];
    if(phase>=40 && phase<60)return wind[phase-40];
    return phase>=32 && phase<38?phase-31:0;
}
// A second crest at the rising strike, then a rapid fade over the last few poses.
inline float arc_opacity(unsigned phase) {
    if(seiko::active(phase)){
        constexpr float finish[]={.45f,.72f,.84f,.84f,.65f,.41f,.20f};
        return finish[phase-seiko::first];
    }
    if(tenha::active(phase))return tenha::poses[phase-tenha::first].opacity;
    if(blade::active(phase))return blade::opacity(phase);
    if(koyoku::active(phase))return koyoku::opacity[phase-koyoku::first_phase];
    static constexpr float wind[]={.51f,.82f,.89f,.75f,.46f, .56f,.86f,.88f,.81f,.68f,.61f,.46f,.30f,
                                  .40f,.70f,.82f,.76f,.58f,.36f,.19f};
    if(phase>=40 && phase<60)return wind[phase-40];
    static constexpr float normal[]={.76f,.88f,.87f,.77f,.59f,.31f};
    if(phase>=32 && phase<38)return normal[phase-32];
    static constexpr float a[]={0,.79f,.78f,.73f,.67f,.59f,.48f,.38f,.33f,
                                  .51f,.68f,.78f,.80f,.74f,.64f,.50f,.36f,.21f,.11f};
    return phase<sizeof(a)/sizeof(*a) ? a[phase] : 0;
}
inline float arc_end(unsigned phase) {
    if(tenha::active(phase))return float(tenha::poses[phase-tenha::first].end);
    static constexpr float t[]={0,736,605,733,605,733,605,605,733,605,733,605,736,605,733,605,605,605,605};
    return phase<sizeof(t)/sizeof(*t) ? t[phase] : 0;
}
bool video3d_has_arc();
uint8_t video3d_arc_sample(int index, uint16_t* color);
