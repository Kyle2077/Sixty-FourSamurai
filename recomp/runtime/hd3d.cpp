// High-resolution renderer (Direct3D 11). Redraws the 3D triangles the hardware drew this frame
// (recorded by video3d.cpp) at the output resolution, then composites them with the 2D layers.
//
// It follows the software renderer's rules exactly: the same texture page/wrap/scroll maths, the
// same 16-bit colour value (palette offset + texel, 16 brightness palettes, blend bit), the same
// depth test, the same "colour 0 is see-through" rule and the same 50% blend of translucent pixels into
// the 3D drawn before them (nothing over empty 3D; video3d.cpp). Only the resolution changes, plus optional
// texture smoothing and anti-aliasing.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "hd3d.h"
#include <cmath>
#include "mist_frame.h"
#include "video.h"
#include "gekko_frame.h"
#include "../../preview/water/jet.h"
#include "../../preview/water/material.h"
#include <string>
#include <memory>
#include <new>
#include "koyoku_profile.h"
#include "trail_opacity.h"
#include "frontend/settings.h"
#include "frontend/frontend.h"
#include "hw.h"
#include "netplay.h"
#include "sun.h"
#include "plane_capture.h"
#include "video_layers.h"
#include "frontend/hd_hook.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_4.h>
#include <d3dcompiler.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "snow_read.h"
namespace {

template <class T> void release(T*& p) { if (p) { p->Release(); p = nullptr; } }

ID3D11Device* g_dev = nullptr;
ID3D11DeviceContext* g_ctx = nullptr;
bool g_failed = false;

ID3D11Texture2D* g_tex_rom = nullptr;        ID3D11ShaderResourceView* g_srv_rom = nullptr;
ID3D11Texture2D* g_tex_pal = nullptr;        ID3D11ShaderResourceView* g_srv_pal = nullptr;
ID3D11Texture2D* g_tex_below = nullptr;      ID3D11ShaderResourceView* g_srv_below = nullptr;
ID3D11Texture2D* g_tex_over = nullptr;       ID3D11ShaderResourceView* g_srv_over = nullptr;
ID3D11Texture2D* g_rt_ms = nullptr;          ID3D11RenderTargetView* g_rtv_ms = nullptr;
ID3D11Texture2D* g_ds_ms = nullptr;          ID3D11DepthStencilView* g_dsv_ms = nullptr;
ID3D11Texture2D* g_rt_res = nullptr;         ID3D11ShaderResourceView* g_srv_res = nullptr;
int g_rt_w = 0, g_rt_h = 0, g_rt_samples = 0, g_requested_samples = 0;

ID3D11VertexShader* g_vs3d = nullptr;  ID3D11PixelShader* g_ps3d = nullptr;  ID3D11InputLayout* g_il3d = nullptr;
ID3D11VertexShader* g_vsfs = nullptr;  ID3D11PixelShader* g_pscomp = nullptr;
ID3D11PixelShader* g_ps2x = nullptr;     // Scale2x pass (smoothed edges)
// Smoothed edges: each 2D layer at 2x, then 4x (render targets, made when first needed). [layer][0 = 2x, 1 = 4x]
ID3D11Texture2D* g_up_tex[2][2] = {};  ID3D11RenderTargetView* g_up_rtv[2][2] = {};  ID3D11ShaderResourceView* g_up_srv[2][2] = {};
ID3D11Buffer* g_vb = nullptr; size_t g_vb_cap = 0;
ID3D11Buffer* g_cb = nullptr;
ID3D11RasterizerState* g_rs = nullptr;
ID3D11DepthStencilState* g_dss_3d = nullptr;  ID3D11DepthStencilState* g_dss_off = nullptr;
ID3D11DepthStencilState* g_dss_3d_blend = nullptr;   // translucent triangles (now the same as g_dss_3d unless SAMS_BLEND_NODEPTH)
ID3D11DepthStencilState* g_echo_equal = nullptr;
ID3D11BlendState* g_depth_only = nullptr;
float g_hd_wide = 1.0f;   // the last frame's widescreen factor (hd3d_wide_factor)
ID3D11BlendState* g_bs_off = nullptr;
ID3D11BlendState* g_bs_3dblend = nullptr;   // translucent triangles: "over" (half of the 3D there; alpha 0.5 over empty)
bool mame_blend() { static const bool on = getenv("BURIKI_MAME_BLEND_DEPTH") != nullptr; return on; }
ID3D11SamplerState* g_samp_point = nullptr;  ID3D11SamplerState* g_samp_linear = nullptr;
ID3D11SamplerState* g_samp_linear_clamp = nullptr;

struct GpuVert {
    float x, y, z, w;          // buffer px, depth, clip w
    float s, t, light, pad;
    float nx,ny,nz,surface;
    uint32_t p0, p1, p2, p3;   // packed per-triangle parameters (see shader)
};

struct Consts {
    float out_w, out_h, xscroll, enable3d;
    uint32_t palbase, smooth_tex, smooth_2d;
    float wide;                // 1 = the arcade's 4:3 view; 4/3 = 16:9 (more of the scene at the sides)
    float lay_m, lay_w;        // 2D layer textures: column of screen x = 0, texture width
    float mame_blend;          // 1: MAME's translucency (env BURIKI_MAME_BLEND_DEPTH), blended with the 2D picture
    uint32_t mode2d;           // 0 the screen filter (smooth_2d), 1 sharp, 2 bilinear, 3 smooth scaling, 4 smoothed edges
    float trail_scale, scene, roundIndex, casting;
    float nativeSun[4],floorPlane[4],viewProj[4],lamp[4],invTarget[4],boardAxis[4];
    float haze[4],mistBand[4],glow[4],airDir[4],zone[4];
    float inkGrid[4];
};

const char* kShader3D = R"(
Texture2DArray<uint> rom : register(t0);
Texture2D<float4> pal : register(t1);
cbuffer C : register(b0) { float out_w, out_h, xscroll, enable3d; uint palbase, smooth_tex, smooth_2d; float wide; float lay_m, lay_w, mame_blend; uint mode2d; float trail_scale,scene,roundIndex,casting; float4 nativeSun,floorPlane,viewProj,lamp; float2 invTarget; float inkOn,inkPad; float4 boardAxis,haze,mistBand,glow,airDir,zone; };
)"
#include "air_shader.h"
R"(
struct VI { float4 p : POS; float4 a : ATTR; float4 n : NORMAL; uint4 q : PARAMS; };
 )"
#include "plane_shader.h"
R"(
struct VO { float4 pos : SV_Position; float height : TEXCOORD6; float eyeZ : TEXCOORD7; float4 a : ATTR; float4 n : NORMAL; nointerpolation uint4 q : PARAMS; };
Buffer<float4> leafPose : register(t5);
float3 rollLeaf(float3 v,float4 q){
    return v+2*cross(q.xyz,cross(q.xyz,v)+q.w*v);
}
cbuffer MapleView : register(b1) { float4 treeRows[176]; float4 lens,depthCoef,cellOrigin; };
Texture2D<float2> imprint:register(t12);
float pressedHeight(float depth,float2 track){
    return depth*(1-.84*track.x)+min(depth*.67,.079)*track.y*(1-track.x);
}
Texture2D<float4> iceHeight : register(t4);
SamplerState iceSamp : register(s4);
VO vs(VI i) {
    VO o;
    if(i.n.w==36){
        float depth=56*pressedHeight(iceHeight.SampleLevel(iceSamp,i.a.xy,2.35).a,
            imprint.SampleLevel(iceSamp,i.a.xy,0))-.65;
        float3 p=float3(i.p.x,depth,i.p.z)-cellOrigin.xyz;
        float3 e=treeRows[3].xyz+(treeRows[0].xyz*p.x+treeRows[1].xyz*p.y+treeRows[2].xyz*p.z)/32768.;
        float w=-e.z;
        float2 ndc=e.xy*lens.xy+e.z*lens.zw;
        o.pos=float4(ndc.x/wide,ndc.y,(e.z*depthCoef.x+depthCoef.y+w)*.5,w);
        o.height=depth/32768.;o.eyeZ=w;o.n=i.n;o.a=i.a;o.q=i.q;
        return o;
    }
    if((i.n.w>28.5 && i.n.w<30.5) || i.n.w==33){
        bool shrub=i.n.w>29.5;
        float4 at=float4(0,0,0,i.p.w);
        if(!shrub){
            at=leafPose[i.q.x*2];
            float4 q=leafPose[i.q.x*2+1];
            i.p.xyz=at.xyz+rollLeaf(i.p.xyz,q);
            i.n.xyz=rollLeaf(i.n.xyz,q);
        }
        int j=(int)at.w*4;
        // An airborne tip can be visible after its ground cell leaves the frustum.
        if(!shrub && treeRows[j+3].w<.5 && at.y>10 && depthCoef.z>0){
            int slot=(int)at.w;
            float cx=slot>=32?-1200+800*(slot-32):-1400+400*(slot%8);
            float cz=slot>=32?1800:1200-800*(slot/8)+(slot==24?120:0);
            i.p.xyz+=float3(cx,0,cz)-cellOrigin.xyz;
            j=((int)depthCoef.z-1)*4;
        }
        float3 x=treeRows[j].xyz, y=treeRows[j+1].xyz, z=treeRows[j+2].xyz;
        float3 e=treeRows[j+3].xyz+(x*i.p.x+y*i.p.y+z*i.p.z)/32768.;
        float w=-e.z;
        float2 ndc=e.xy*lens.xy+e.z*lens.zw;
        o.pos=float4(ndc.x/wide,ndc.y,(e.z*depthCoef.x+depthCoef.y+w)*.5,w);
        if(treeRows[j+3].w<.5)o.pos=float4(0,0,-2,1);
        o.height=i.p.y/32768.;o.eyeZ=w;
        o.n=float4(x*i.n.x+y*i.n.y+z*i.n.z,i.n.w);
        o.a=i.a;
        if(!shrub)o.a.w=saturate((at.y-i.q.y*.001)/24);
        o.q=i.q;
        return o;
    }
    float w = i.p.w;
    float nx = (i.p.x / 256.0 - 1.0) / wide, ny = 1.0 - i.p.y / 256.0;
    o.pos = float4(nx * w, ny * w, i.p.z * w, w);
    o.height=0; o.eyeZ=w;
    if(casting>0)o.pos=castPoint(i.p.xyz,o.height);
    else if((lamp.w>0 || airDir.w>0) && (i.n.w==2 || (i.n.w>=4 && i.n.w<30.5))){
        float3 eye=float3((float2(nx*wide,ny)+viewProj.zw)*w/viewProj.xy,-w);
        o.height=dot(floorPlane,float4(eye,1));
    }
    o.a = i.a; o.n=i.n;
    o.q = i.q;
    return o;
}
// q.x: palOffset(16) | colorIndex<<16     q.y: texPageSmall(16) | texIndex<<16 | flags<<24 (1 flat, 2 4bpp, 4 blend)
// q.z: texscrollx | texscrolly<<16         q.w: tex_mask_x | tex_mask_y<<16
uint texel(uint page, bool bpp4, int ti, int si) {
    ti &= 1023; si &= 1023;
    if (bpp4) {
        uint idx = (uint)si * 512u + ((uint)ti >> 1);
        uint b = rom.Load(int4(idx & 1023u, idx >> 10, page, 0));
        return (ti & 1) ? ((b >> 4) & 15u) : (b & 15u);
    }
    return rom.Load(int4(ti, si, page, 0));
}
float4 resolve(uint c16) {
    // MAME composite: colour 0 (low 11 bits) is see-through; bit 11 = 50% blend.
    if ((c16 & 0x7ffu) == 0u) return float4(0, 0, 0, 0);
    float4 c = pal.Load(int3(((c16 & 0xf7ffu) | palbase) & 255u, (((c16 & 0xf7ffu) | palbase) >> 8) & 255u, 0));
    return float4(c.rgb, (c16 & 0x800u) ? 0.5 : 1.0);
}
// The 3D target holds premultiplied colour (rgb already times alpha): anti-aliasing resolves an edge pixel to the
// polygon's colour times its coverage (the target is cleared to 0, 0, 0, 0), and the composite adds it as such.
float4 premul(float4 c) { return float4(c.rgb * c.a, c.a); }
 )"
#include "sun_shader.h"
#include "deck_shader.h"
#include "courtyard.h"
R"(
float4 shade(VO i) {
    uint palOffset = i.q.x & 0xffffu, colorIndex = i.q.x >> 16;
    uint flags = i.q.y >> 24;
    if (flags & 1u) return premul(resolve((palOffset + colorIndex) & 0xffffu));
    // perspective-correct s, t, light (the GPU did the divide)
    float sC = i.a.x, tC = i.a.y, rC = i.a.z;
    uint page = (i.q.y >> 16) & 15u, pageSmall = i.q.y & 0xffffu;
    bool bpp4 = (flags & 2u) != 0u, blend = (flags & 4u) != 0u;
    // Unused upper q.x on textured triangles stores peak alpha and strip direction.
    // Common slashes have continuous strip coordinates and a per-side arcade palette.
    if ((flags & 128u)!=0u) {
        // Material-only trails use the active character bank for both colours.
        if((flags & 32u)!=0u){
            float u=saturate(sC), t=saturate(tC);
            bool thin=(flags & 64u)!=0u;
            float d=thin ? abs(2.0*u-1.0) : u;
            float3 lightDye=resolve((palOffset+i.q.z)&0x7ffu).rgb;
            float3 darkDye=resolve((palOffset+i.q.w)&0x7ffu).rgb;
            float rim=thin ? 1.0-smoothstep(.04,.62,d)
                           : 1.0-smoothstep(0,.14+min(.18,fwidth(u)*.65),abs(d-.18));
            float streak=1.0-smoothstep(0,.052,abs(d-.42-.08*t));
            float fade=.25+.75*smoothstep(0,.12,min(t,1.0-t));
            float coverage=fade*((thin ? .38 : .22)+.54*(1.0-d)+.32*rim);
            float3 dye=lerp(lightDye,darkDye,.12+.78*smoothstep(.15,1,d));
            float3 rgb=lerp(saturate(dye*1.18),float3(1,1,1),.68*rim+.17*streak);
            return premul(float4(rgb,saturate(colorIndex/255.0*coverage*trail_scale)));
        }
        // Koyokujin keeps its original brush texture. Its red ramp is shared
        // by both players, so use its intensity to shade the owner's sash hue.
        if ((flags & 16u)!=0u) {
            uint slot=144u+uint(clamp(rC+.5,0.0,10.0));
            float3 dye=resolve((palOffset+slot)&0x7ffu).rgb;
            float3 bright=resolve((palOffset+144u)&0x7ffu).rgb;
            float radius=i.q.z/65536.0, halfSpan=i.q.w/65536.0;
            float u=saturate(.045+.92*(radius-length(i.a.xy)));
            float taper=smoothstep(0,.20,1.0-abs(atan2(tC,sC))/halfSpan);
            float rim=1.0-smoothstep(0.0,.10,abs(u-.21));
            float sheen=1.0-smoothstep(0.0,.036,abs(u-.44));
            float coverage=taper*smoothstep(0.0,.085,u)*(1.0-u)*(.91+.42*u+.29*rim);
            float3 rgb=lerp(dye,bright,.40+.55*rim);
            rgb=lerp(saturate(rgb*1.14),float3(1,1,1),.55*rim+.12*sheen);
            return premul(float4(rgb,saturate((colorIndex/255.0)*coverage*trail_scale)));
        }
        float u=saturate(sC), t=saturate(tC);
        uint stepIndex=(colorIndex>>8u);
        float a=(colorIndex&255u)/255.0;
        float rim=1.0-smoothstep(0.0,0.073,abs(u-0.14));
        float filament=1.0-smoothstep(0.0,0.037,abs(u-0.32-0.18*t));
        float coverage=smoothstep(0.0,0.065,u)*(1.0-u)*(.82+.60*u+.30*rim+.11*filament);
        float fade=saturate((u-.24)/.76);
        float soft=lerp(.10,.43,smoothstep(0.0,.8,fade));
        coverage*=smoothstep(0.0,soft,min(t,1.0-t));
        coverage*=1.0-.38*smoothstep(0.0,.88,fade);
        float glint=1.0-smoothstep(0.0,.055,abs(u-.52-.09*t));
        coverage*=1.0+.14*glint;
        float3 base=resolve((palOffset+stepIndex)&0x7ffu).rgb;
        // Seikozan: layer a hot white core and two crossing gold filaments
        // over the owner's weapon colours. Drive glints from the animation
        // pose so hit-stop, pausing and replay all freeze the same instant.
        if(i.q.z!=0u){
            float phase=(i.q.z-1u)/6.0;
            float span=saturate((t-.12)/.76);
            float taper=smoothstep(.02,.17,min(span,1.0-span));
            float focus=1.0-smoothstep(0,.29,abs(span-(.86-.68*phase)));
            float core=1.0-smoothstep(.003,.030,abs(u-.138));
            float line1=1.0-smoothstep(.003,.016,abs(u-.25-.23*span));
            float line2=1.0-smoothstep(.002,.012,abs(u-.52+.27*span-.09*phase));
            float gold=(.74*line1+.56*line2)*taper;
            // Sparse, tapered sparks inside the trailing edge.
            float lane=span*18.0+phase*2.0;
            float seed=frac(floor(lane)*.618034);
            float dx=frac(lane)-.5;
            float dy=u-(.40+.43*seed+.11*dx);
            float spark=saturate(1.0-abs(dx)*3.7-abs(dy)*64.0)*taper;
            float heat=saturate(.65*rim+.38*filament+.19*glint+gold+.30*focus*rim);
            float3 amber=lerp(base,float3(1.0,.72,.19),heat);
            float3 hot=lerp(amber,float3(1.0,.99,.85),saturate(core+.32*rim+.34*gold+spark));
            float strength=coverage*(.93+.16*focus)+.35*core+.60*gold+.91*spark;
            return premul(float4(hot,saturate(a*strength*trail_scale)));
        }
        float3 warm=lerp(base,float3(1.0,0.93,0.73),.74*rim+.20*filament+.12*glint);
        return premul(float4(warm,saturate(a*coverage*trail_scale)));
    }
    bool arc=(flags & 8u)!=0u;
    float arcAlpha=0.0, arcRim=0.0;
    if (arc) {
        float firstRow=pageSmall==0x4000u ? 19631.0 : 17583.0;
        float u=saturate((sC*32768.0-firstRow)/1921.0);
        if ((flags & 16u)!=0u) u=1.0-u;
        float endT=(flags & 64u) ? 736.0 : ((flags & 32u) ? 733.0 : 605.0);
        float tip=saturate((endT-tC*1024.0)/10.0);
        arcRim=saturate(1.0-abs(u-0.14)*9.0);
        arcAlpha=(colorIndex/255.0)*saturate(u*14.0)*(1.0-u)*(0.84+0.55*u+0.34*arcRim)*tip;
    }
    float S = sC * 1024.0 + (float)(((i.q.z >> 16) & 0x3fffu) >> 5);
    float T = tC * 1024.0 + (float)((i.q.z & 0x3fffu) >> 5);
    uint sub = (pageSmall & 0xc000u) >> 14;
    float hoff = (float)((pageSmall & 0x3f80u) >> 7), voff = (float)(pageSmall & 0x7fu);
    float maskx = (float)(i.q.w & 0xffffu), masky = (float)(i.q.w >> 16);
    // Use the unlit bank for opaque fighters, retaining native flashes and palette swaps.
    if(scene>0 && i.n.w>.5 && i.n.w<1.5) rC=0;
    uint lightval = (uint)(rC / 16.0);
    uint lightbits = (lightval & 15u) << 12;
    if (!smooth_tex) {
        if (sub & 2u) { T = fmod(T, maskx) + 8.0 * hoff; S = fmod(S, masky) + 8.0 * voff; }
        uint e = texel(page, bpp4, (int)T, (int)S);
        if (e == 0u) discard;                       // texel 0: nothing drawn, no depth write
        float4 c=resolve(((palOffset + e) & 0x7ffu) | lightbits | (blend ? 0x800u : 0u));
        if (arc) { c.a=saturate(arcAlpha*trail_scale); c.rgb=lerp(c.rgb, float3(1.0,0.95,0.74),0.45*arcRim); }
        return premul(c);
    }
    // Smooth textures: bilinear over the 4 nearest texels, each resolved through the palette,
    // with transparent texels weighted out. Keeps the same page/wrap rules per texel.
    float fT = T - 0.5, fS = S - 0.5;
    float bT = floor(fT), bS = floor(fS);
    float wT = fT - bT, wS = fS - bS;
    // Repainted 4bpp surfaces still need all four native cutout taps.
    // stageCoverage excludes mixed walls, decals, and blended geometry.
    [branch] if((i.q.y & (1u<<22))!=0u){
        float coverage=0;
        [unroll] for(int j=0;j<4;++j){
            float wt=((j&1)?wT:1.0-wT)*((j>>1)?wS:1.0-wS);
            if(texel(page,true,(int)(bT+(j&1)),(int)(bS+(j>>1)))!=0u)coverage+=wt;
        }
        if(coverage<.5)discard;
        return float4(0,0,0,1);
    }
    float4 acc = 0; float cov = 0;
    [unroll] for (int k = 0; k < 4; k++) {
        float tt = bT + (k & 1), ss = bS + (k >> 1);
        if (sub & 2u) { tt = fmod(fmod(tt, maskx) + maskx, maskx) + 8.0 * hoff; ss = fmod(fmod(ss, masky) + masky, masky) + 8.0 * voff; }
        float wk = ((k & 1) ? wT : 1.0 - wT) * ((k >> 1) ? wS : 1.0 - wS);
        uint e = texel(page, bpp4, (int)tt, (int)ss);
        if (e != 0u) {
            float4 c = resolve(((palOffset + e) & 0x7ffu) | lightbits | (blend ? 0x800u : 0u));
            if (c.a > 0) { acc += float4(c.rgb, 1) * wk; cov += wk; }
            else { acc.w += 0; }
        }
    }
    if (arc) {
        if (cov < 0.001) discard;
        float3 warm=lerp(acc.rgb/cov,float3(1.0,0.95,0.74),0.45*arcRim);
        return premul(float4(warm,saturate(arcAlpha*saturate(cov)*trail_scale)));
    }
    if (cov < 0.5) discard;
    // Translucent: 50% of this colour (premultiplied), laid over the 3D target by g_bs_3dblend: half of the 3D
    // there, or, where the target is empty, alpha 0.5, so the composite mixes it with the 2D picture. A black one
    // adds nothing (WR's shadow meshes past the floor's edge), but still writes depth. As the software renderer.
    // MAME's rule (env BURIKI_MAME_BLEND_DEPTH): written as it is (alpha 0.5, no blend state), black included.
    float3 rgb = acc.rgb / cov;
    if (blend && mame_blend < 0.5 && max(rgb.r, max(rgb.g, rgb.b)) <= 0.0) return float4(0, 0, 0, 0);
    return premul(float4(rgb, blend ? 0.5 : 1.0));
}
 )"
#include "room_shader.h"
#include "inn_shader.h"
#include "maple_shader.h"
#include "snow_shader.h"
R"(
float4 ps(VO i,out float4 mask:SV_Target1) : SV_Target0 {
    mask=0;
    if(casting>0){
        if((i.q.y&32)==0 && !texel(i.q.y&15,(i.q.y&16)!=0,(int)(i.a.y*1024),(int)(i.a.x*1024)))discard;
        return float4(density(i.height),0,0,1);
    }
    if(i.n.w>34.5)return winterGround(i);
    if(i.n.w>32.5){
        // Directional fibre streaks follow the helical strands. Fade out
        // unresolved yarn detail before it can flicker in the wide shot.
        float yarn=i.a.x*7+i.a.y*.57;
        float fine=1-smoothstep(.15,.64,fwidth(yarn));
        float thread=sin(yarn*6.283185+1.6*sin(i.a.y*2+i.a.x*12.566));
        float3 N=normalize(i.n.xyz);
        float3 L=normalize(float3(-.42,.84,.36));
        float facing=saturate(dot(N,L));
        float soft=saturate(.5+.5*N.y);
        float3 dark=resolve(0x408u).rgb,mid=resolve(0x405u).rgb,high=resolve(0x401u).rgb;
        float3 albedo=lerp(mid,high,.70);
        float light=(.37+.54*facing+.32*soft)*i.a.z*i.a.w;
        float sheen=smoothstep(.25,.95,N.y)*saturate(N.z+.3)*i.a.z;
        float3 col=lerp(dark*.38,albedo,light)*(.98+.16*fine*thread);
        col+=high*sheen*.18;
        col*=float3(1.085,.97,.77);
        if(scene>0)col=lightSurface(col,N,2,i.eyeZ,0);
        return inAir(float4(saturate(col),1),i.pos,i.height,i.eyeZ,i.q.x);
    }
    if(i.n.w>31.5){
        // Premultiplied foreground, with a fine, tapering amber midrib.
        float vein=(1-smoothstep(.004,.017+fwidth(i.n.y)*.42,abs(i.n.y)))*(1-i.n.x);
        float3 col=i.a.rgb+float3(.17,.22,.042)*vein;
        return float4(col*i.a.w,i.a.w);
    }
    if(i.n.w>30.5)return float4(i.a.rgb,1);
    if(i.n.w>28.5){
        float3 color=i.a.rgb;
        float3 N=normalize(i.n.xyz);
        float lift=i.n.w>29.5?0:i.a.w;
        if(i.n.w>29.5 && i.a.w<1.01){
            float rib=1-smoothstep(.02,.065+fwidth(i.a.w)*.48,i.a.w);
            color+=rib*color*float3(.28,.16,.045);
            color*=1-.12*smoothstep(.76,.98,i.a.w);
        }
        if(scene>0)color=lightSurface(color,N,2,i.eyeZ,0);
        if(lamp.w>0){
            float incidence=dot(N,normalize(lamp.xyz));
            color*=lerp(clamp(.85+.28*incidence,.62,1.15),.98+.19*abs(incidence),lift);
            color=receive(color,i.pos.xy,i.height);
        }
        return inAir(float4(saturate(color),1),i.pos,i.height,i.eyeZ,0);
    }
    bool room=i.n.w>10.5;
    if(!room && i.n.w>6.5){
        bool maple=(i.q.x&65535u)==0x470u;
        float3 rgb;
        [branch] if((i.q.x&65535u)==0x47fu){
            float h=saturate(i.a.x);
            float3 blade=lerp(float3(.135,.247,.324),float3(.47,.665,.765),smoothstep(.0,.74,h));
            float3 rime=lerp(float3(.83,.937,1),float3(.99,.99,1),h);
            rgb=lerp(blade*i.a.y,rime*(.74+.26*i.a.y),smoothstep(.49,.98,h));
        }
        else if(maple && boardAxis.w==3)rgb=lerp(float3(.055,.14,.019),float3(.46,.65,.14),saturate(i.a.x))*i.a.y;
        else{
            float3 leaf=maple?resolve(0x474u).rgb:resolve(0x45bu).rgb*float3(1.,1.23,1.);
            float3 tip=maple?resolve(0x471u).rgb:resolve(0x45au).rgb*float3(1.36,1.67,1.7);
            rgb=lerp(leaf*.28,tip,saturate(i.a.x))*i.a.y;
        }
        if(scene>0)rgb=lightSurface(rgb,float3(0,.98,.19),2,rcp(max(i.pos.w,1e-6)),0);
        if(lamp.w>0)rgb=receive(rgb,i.pos.xy,i.height);
        return inAir(float4(saturate(rgb),1),i.pos,i.height,i.eyeZ,(i.q.y>>20)&3u);
    }
    if(!room && i.n.w>4.5)return inAir(courtyard(i),i.pos,i.height,i.eyeZ,(i.q.y>>20)&3u);
    if(!room && i.n.w>3.5)return inAir(planks(i),i.pos,i.height,i.eyeZ,(i.q.y>>20)&3u);
    if(!room && lamp.w>0 && i.n.w>2.5)discard;
    // Sample once for the live inlays and native cutouts, including the hatch.
    // The forest uses a continuous terrain chart. Old ROM cutouts are not in that coordinate system.
    if(i.n.w>27.5){
        float3 floorRGB=forestGround(i);
        if(scene>0)floorRGB=lightSurface(floorRGB,i.n.xyz,2,i.eyeZ,0);
        if(lamp.w>0)floorRGB=receive(floorRGB,i.pos.xy,i.height);
        return inAir(float4(saturate(floorRGB),1),i.pos,i.height,i.eyeZ,0);
    }
    float4 c = shade(i);
    if(i.n.w>26.5)c.rgb=innRoad(i,c.rgb);
    else if(room){
        c.rgb=roomSurface(i,c.rgb);
        i.n.w=2; // same lighting, contact shadow and fog path as ordinary scenery
    }
    if(scene>0 && i.n.w>0 && i.n.w<2.5 && c.a>.99)
        c.rgb=lightSurface(c.rgb,i.n.xyz,i.n.w,rcp(max(i.pos.w,1e-6)),i.a.z);
    if(lamp.w>0 && i.n.w>1.5 && c.a>.99)c.rgb=receive(c.rgb,i.pos.xy,i.height);
    if(i.n.w>1.5 && i.n.w<2.5 && i.a.w==0)c=inAir(c,i.pos,i.height,i.eyeZ,(i.q.y>>20)&3u);
    // Negative w is a textured effect, without the echo's blue tint.
    if (i.a.w < 0.0) return c * (-i.a.w);
    if (i.a.w > 0.0) {
        // One opacity per pose, independent of the weapon trail slider.
        c.rgb = lerp(c.rgb, float3(.32,.68,1.0)*c.a, .34);
        c *= i.a.w;
    }
    return c;
}
)";

const char* kShaderComp = R"(
Texture3D<float4> mistLUT : register(t6);
Texture2DMS<float,4> distanceMS : register(t7);
SamplerState fogClamp : register(s3);
cbuffer Bridge : register(b1) { float4 basis[5],depthFog,refEye,refLens,refUp; };
Texture2D<float4> below : register(t0);
Texture2D<float4> over : register(t1);
Texture2D<float4> hd : register(t2);
Texture2D<float4> below4 : register(t3);   // smoothed edges: the layers at 4 times the size (Scale2x twice)
Texture2D<float4> over4 : register(t4);
SamplerState sp : register(s0);
SamplerState sl : register(s1);
SamplerState slc : register(s2);
cbuffer C : register(b0) { float out_w, out_h, xscroll, enable3d; uint palbase, smooth_tex, smooth_2d; float wide; float lay_m, lay_w, mame_blend; uint mode2d; float trail_scale,scene,roundIndex,casting; float4 nativeSun,floorPlane,viewProj,lamp; float2 invTarget; float inkOn,inkPad; float4 boardAxis,haze,mistBand,glow,airDir,zone,inkGrid; };
)"
#include "air_shader.h"
#include "haoh_ink.h"
R"(
// The in-front layer over what's behind it: its alpha says how (1 opaque, 0.75 a 50% blend, 0.5 additive, 0 nothing).
float3 over_mix(float3 col, float4 o) {
    if (o.a > 0.875) return o.rgb;
    if (o.a > 0.625) return lerp(col, o.rgb, 0.5);
    if (o.a > 0.25) return saturate(col + o.rgb);
    return col;
}
// Modes 2-4: the four texels around the point, weighted; the front layer is mixed per texel, so a sprite's edge fades
// into what is behind it rather than into the colour of its see-through pixels. Smooth scaling sharpens the weights:
// each texel is a flat square, blended only across the last output pixel at its edge.
void taps(float2 uvc, float k, out int2 i0, out float2 f) {
    float2 p = uvc * float2(lay_w * k, 448.0 * k) - 0.5;
    float2 b = floor(p);
    f = p - b;
    i0 = int2(b);
    if (mode2d >= 3) {
        float s = out_h / (448.0 * k);          // output pixels per texel
        if (s > 1.0) f = saturate((f - 0.5) * s + 0.5);
    }
}
float4 tap(Texture2D<float4> t, int2 i, float k) {
    i = clamp(i, int2(0, 0), int2((int)(lay_w * k) - 1, (int)(448.0 * k) - 1));
    return t.Load(int3(i, 0));
}
struct VO { float4 pos : SV_Position; float2 uv : UV; };
VO vs(uint id : SV_VertexID) {
    VO o;
    float2 uv = float2((id << 1) & 2, id & 2);
    o.uv = uv;
    o.pos = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}
float4 ps(VO i) : SV_Target {
    // i.uv: 0..1 over the output. uv: 0..1 over the arcade's 512x448 picture, which is the middle
    // of the output in widescreen. The 2D layer textures hold lay_m extra columns on each side.
    float2 uv = float2((i.uv.x - 0.5) * wide + 0.5, i.uv.y);
    float2 uvc = float2((clamp(uv.x * 512.0, 0.5 - lay_m, 511.5 + lay_m) + lay_m) / lay_w, uv.y);
    const bool quad = mode2d >= 2;
    const float k = mode2d == 4 ? 4.0 : 1.0;
    int2 i0; float2 f;
    taps(uvc, k, i0, f);
    float w[4] = {(1 - f.x) * (1 - f.y), f.x * (1 - f.y), (1 - f.x) * f.y, f.x * f.y};
    float3 b;
    if (!quad) b = (mode2d == 0 && smooth_2d) ? below.Sample(sl, uvc).rgb : below.Sample(sp, uvc).rgb;
    else {
        b = 0;
        [unroll] for (int n = 0; n < 4; n++) b += w[n] * (mode2d == 4 ? tap(below4, i0 + int2(n & 1, n >> 1), k) : tap(below, i0 + int2(n & 1, n >> 1), k)).rgb;
    }
    if(scene>0){
        float3 sky=scene==10 ? float3(1.09,.96,.84) : scene==3 ? float3(.82,.88,1.09) :
                   scene==15 ? float3(.95,1.01,1.07) : float3(1.02,1.01,.98);
        if(roundIndex>=1 && scene==10)sky=float3(.91,1.01,.97);
        if(roundIndex>=1 && scene==3)sky=float3(.69,.76,.89);
        b=saturate(b*sky);
    }
    if(haze.w>0)b=distantAir(b,float2(2*uv.x-1,1-2*uv.y));
    float3 col = b;
    if (enable3d > 0.5) {
        // MAME: 3D buffer row = picture line * 512/448, column = x + xscroll (wrapping at 512)
        float4 c;
        if (wide > 1.001) c = hd.Sample(slc, float2(i.uv.x + xscroll / (512.0 * wide), i.uv.y));
        else c = hd.Sample(sl, float2(frac((uv.x * 512.0 + xscroll) / 512.0), uv.y));
        // Premultiplied (see premul): an anti-aliased edge pixel is the polygon's colour times its coverage. Mixing it
        // as straight alpha (lerp) scaled the colour by the coverage twice: a dark outline round every 3D shape
        // over a bright 2D picture (SS64's start-up logo, Warriors Rage's floor against the backdrop).
        col = col * (1.0 - c.a) + c.rgb;
        if(inkOn>0){
            float2 at=wide>1.001 ? float2(i.uv.x+xscroll/(512.0*wide),i.uv.y) : float2(frac(uv.x+xscroll/512.0),uv.y);
            col=inked(col,at);
        }
    }
    if(zone.w>0){
        // The same depth test as the real 3D target, including the HD body
        // replacement. Stop integration at the first surface, never at the HUD.
        float2 uv3=float2(i.uv.x+xscroll/(512*wide),i.uv.y);
        if(wide<=1.001)uv3.x=frac(uv3.x);
        int2 xy=int2(saturate(uv3)/invTarget);
        float d=distanceMS.Load(xy,0);
        float z=d>=.999999?depthFog.z:32768*depthFog.y/(2*d-1+depthFog.x);
        // Remap the hit distance, never the ambient pattern. At the deck
        // this cancels the camera dolly exactly. Closer fighters still
        // occlude fog behind them, using the actual depth test.
        float2 ndc=(i.uv-.5)*float2(2*wide,-2);
        float3 quiet=float3((ndc+refLens.zw)/refLens.xy,-1);
        float3 live=float3((ndc+float2(2*wide*refEye.w,0)+basis[4].zw)/basis[4].xy,-1);
        float ratio=clamp(basis[3].y*max(.02,-dot(quiet,refUp.xyz))/
           (refEye.y*max(.02,-dot(live,basis[1].xyz))),.32,3.6);
        float stopZ=d>=.999999?depthFog.z:z/ratio;
        float4 fog=mistLUT.SampleLevel(fogClamp,float3(i.uv,saturate(stopZ/depthFog.z)-.5*depthFog.w),0);
        col=col*fog.a+fog.rgb;
    }
    // In-front 2D layer: alpha encodes how it combines with what's behind:
    // 1 = opaque, 0.75 = 50% blend, 0.5 = additive, 0 = nothing.
    if (quad) {
        float3 r = 0;
        [unroll] for (int n = 0; n < 4; n++)
            r += w[n] * over_mix(col, mode2d == 4 ? tap(over4, i0 + int2(n & 1, n >> 1), k) : tap(over, i0 + int2(n & 1, n >> 1), k));
        return float4(r, 1);
    }
    float4 o = over.Sample(sp, uvc);
    float3 oc = (mode2d == 0 && smooth_2d) ? over.Sample(sl, uvc).rgb : o.rgb;
    return float4(over_mix(col, float4(oc, o.a)), 1);
}
)";

// Scale2x (EPX) of a whole texture into one twice its size: each texel becomes four, and a corner takes the colour of
// the two neighbours it touches when those match (and the other two don't): stair-steps become diagonals. Exact
// matches only (the arcade's palette colours), alpha included (the front layer's blend modes).
const char* kShaderScale2x = R"(
Texture2D<float4> src : register(t0);
float4 ps(float4 pos : SV_Position) : SV_Target {
    uint w, h;
    src.GetDimensions(w, h);
    int2 o = int2(pos.xy), s = o >> 1, q = o & 1;
    int2 mx = int2((int)w - 1, (int)h - 1);
    float4 P = src.Load(int3(s, 0));
    float4 A = src.Load(int3(clamp(s + int2(0, -1), 0, mx), 0));
    float4 B = src.Load(int3(clamp(s + int2(1, 0), 0, mx), 0));
    float4 C = src.Load(int3(clamp(s + int2(-1, 0), 0, mx), 0));
    float4 D = src.Load(int3(clamp(s + int2(0, 1), 0, mx), 0));
    bool ab = all(A == B), ac = all(A == C), bd = all(B == D), cd = all(C == D);
    if (q.x == 0 && q.y == 0) return (ac && !cd && !ab) ? A : P;
    if (q.x == 1 && q.y == 0) return (ab && !ac && !bd) ? B : P;
    if (q.x == 0 && q.y == 1) return (cd && !bd && !ac) ? C : P;
    return (bd && !ab && !cd) ? D : P;
}
)";

typedef HRESULT(WINAPI* D3DCompileFn)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*, ID3DInclude*, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);
D3DCompileFn g_compile = nullptr;

#if __has_include("actor_shaders.inc")
// Full source comparison also covers the common lighting and vertex code.
// Stale generated headers must never override edited shaders.
struct ActorShader {
    const char *entry, *profile, *source;
    const unsigned char* data;
    size_t size;
};
#include "actor_shaders.inc"
static ID3DBlob* embedded_actor(const char* src,const char* entry,const char* target){
    using CreateBlobFn=HRESULT(WINAPI*)(SIZE_T,ID3DBlob**);
    static const auto makeBlob=reinterpret_cast<CreateBlobFn>(
        GetProcAddress(GetModuleHandleA("d3dcompiler_47.dll"),"D3DCreateBlob"));
    if(!makeBlob)return nullptr;
    for(const auto& s:actorShaders){
        if(strcmp(entry,s.entry) || strcmp(target,s.profile) || strcmp(src,s.source))continue;
        ID3DBlob* blob=nullptr;
        if(FAILED(makeBlob(s.size,&blob)))return nullptr;
        memcpy(blob->GetBufferPointer(),s.data,s.size);
        return blob;
    }
    return nullptr;
}
#endif

ID3DBlob* compile(const char* src, const char* entry, const char* target) {
    if (!g_compile) {
        HMODULE m = LoadLibraryA("d3dcompiler_47.dll");
        if (m) g_compile = (D3DCompileFn)GetProcAddress(m, "D3DCompile");
        if (!g_compile) { fprintf(stderr, "[hd] d3dcompiler_47.dll not available\n"); return nullptr; }
    }
#if __has_include("actor_shaders.inc")
    if(auto* cached=embedded_actor(src,entry,target)){
        fe_shader_ready();
        if(std::getenv("SS64_D3_TIMINGS"))fprintf(stderr,"[hd] %s embedded\n",entry);
        return cached;
    }
#endif
    ID3DBlob *code = nullptr, *err = nullptr;
    const auto started=GetTickCount64();
    HRESULT hr = g_compile(src, strlen(src), "hd3d", nullptr, nullptr, entry, target, (!strcmp(entry,"hps") || !strcmp(entry,"cps"))?D3DCOMPILE_OPTIMIZATION_LEVEL1:D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &err);
    // Report real compilation progress even when several shaders initialize on one frame.
    fe_shader_ready();
    if(std::getenv("SS64_D3_TIMINGS")) fprintf(stderr,"[hd] %s %llu ms\n",entry,GetTickCount64()-started);
    if (FAILED(hr)) {
        fprintf(stderr, "[hd] shader %s failed: %s\n", entry, err ? (const char*)err->GetBufferPointer() : "?");
        release(err);
        return nullptr;
    }
    release(err);
    return code;
}

bool make_tex(int w, int h, DXGI_FORMAT fmt, bool dynamic, ID3D11Texture2D** tex, ID3D11ShaderResourceView** srv, const void* init = nullptr, int pitch = 0) {
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = w; d.Height = h; d.MipLevels = 1; d.ArraySize = 1; d.Format = fmt; d.SampleDesc.Count = 1;
    d.Usage = dynamic ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    d.CPUAccessFlags = dynamic ? D3D11_CPU_ACCESS_WRITE : 0;
    D3D11_SUBRESOURCE_DATA sd = {init, (UINT)pitch, 0};
    if (FAILED(g_dev->CreateTexture2D(&d, init ? &sd : nullptr, tex))) return false;
    return SUCCEEDED(g_dev->CreateShaderResourceView(*tex, nullptr, srv));
}

void upload(ID3D11Texture2D* tex, const void* data, int row_bytes, int rows) {
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(g_ctx->Map(tex, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    if (m.RowPitch == UINT(row_bytes)) memcpy(m.pData,data,size_t(rows)*row_bytes);
    else for (int y = 0; y < rows; y++) memcpy((uint8_t*)m.pData + y * m.RowPitch, (const uint8_t*)data + y * row_bytes, row_bytes);
    g_ctx->Unmap(tex, 0);
}

#include "gekko_d3d.h"
#include "haoh_draw.h"
#include "haoh_mask.h"
#include "cast_draw.h"
#include "plane_pass.h"
#include "deck_loader.h"
#include "air_profiles.h"

#include "dust_draw.h"
#include "leaf_gpu.h"
#include "maple_draw.h"
#include "snow_draw.h"
#include "snow_tracks.h"
#include "flurry.h"
#include "maple_garden.h"
#include "rope_draw.h"
#include "mist_gpu.h"
#include "maple_front.h"
// The full HD list retains a 4x-wide view. Cull grass only when all
// corners are beyond the actual target, with a guard for raster rounding.
// Its vertex shader uses (x/256-1)/wide and positive w, without animation.
struct GrassWindow {
    float left,right;
    explicit GrassWindow(float wide):left(255.f-256.f*wide),right(257.f+256.f*wide){}
    bool outside(const HdTri& t) const {
        const auto* v=t.v;
        return (v[0].x<left && v[1].x<left && v[2].x<left) ||
               (v[0].x>right && v[1].x>right && v[2].x>right);
    }
};

// The index stream starts lazily at the first intact five-vertex blade.
// Offsets remain in submitted triangle order, including mixed material runs.
// A failed allocation or map keeps the ordinary non-indexed path.
ID3D11Buffer* g_stageIB=nullptr;
UINT g_stageIBBytes=0;
struct StageIndices {
    UINT* data=nullptr;
    UINT count=0;
    bool tried=false;
    void begin(size_t ntri,UINT prefix) {
        if(tried)return;
        tried=true;
        if(ntri>0xffffffffu/(6*sizeof(UINT)))return;
        const UINT bytes=UINT(ntri*3*sizeof(UINT));
        if(bytes>g_stageIBBytes){
            release(g_stageIB);g_stageIBBytes=0;
            D3D11_BUFFER_DESC desc={bytes*2,D3D11_USAGE_DYNAMIC,D3D11_BIND_INDEX_BUFFER,D3D11_CPU_ACCESS_WRITE,0,0};
            if(FAILED(g_dev->CreateBuffer(&desc,nullptr,&g_stageIB)))return;
            g_stageIBBytes=desc.ByteWidth;
        }
        D3D11_MAPPED_SUBRESOURCE map{};
        if(FAILED(g_ctx->Map(g_stageIB,0,D3D11_MAP_WRITE_DISCARD,0,&map)))return;
        data=static_cast<UINT*>(map.pData);
        for(UINT k=0;k<prefix;++k)data[k]=k;
        count=prefix;
    }
    UINT offset(size_t vertices) const {return data?count:UINT(vertices);}
    void triangle(UINT a,UINT b,UINT c){
        data[count++]=a;data[count++]=b;data[count++]=c;
    }
    void plain(size_t start){
        if(data)triangle(UINT(start),UINT(start+1),UINT(start+2));
    }
    bool finish(){
        if(!data)return false;
        g_ctx->Unmap(g_stageIB,0);
        data=nullptr;
        return true;
    }
};

static bool intactBlade(const HdTri* t) {
    // Match sedge's 012, 213, 234 topology exactly. A clipped fan or
    // different palette keeps all of its own corners.
    return t[1].surface==7 && t[2].surface==7 &&
        t[0].palOffset==t[1].palOffset && t[0].palOffset==t[2].palOffset &&
        !memcmp(&t[0].v[2],&t[1].v[0],sizeof(HdVert)) &&
        !memcmp(&t[0].v[1],&t[1].v[1],sizeof(HdVert)) &&
        !memcmp(&t[0].v[2],&t[2].v[0],sizeof(HdVert)) &&
        !memcmp(&t[1].v[2],&t[2].v[1],sizeof(HdVert));
}

static void packGrass(std::vector<GpuVert>& verts,StageIndices& indices,
                      const HdTri* tris,size_t ntri,size_t& i,UINT* offsets,const GrassWindow& window){
    const HdTri& t=tris[i];
    if(window.outside(t))return;
    auto emit=[&](const HdVert& v){
        verts.push_back({v.x,v.y,v.z,v.w>1e-6f?v.w:1e-6f,v.s,v.t,v.light,0,
                         v.nx,v.ny,v.nz,7.f,t.palOffset,0,0,0});
    };
    const UINT base=UINT(verts.size());
    if(i+2<ntri && intactBlade(&t) && !window.outside(tris[i+1]) && !window.outside(tris[i+2])){
        indices.begin(ntri,base);
        if(indices.data){
            for(const auto& v:t.v)emit(v);
            emit(tris[i+1].v[2]);emit(tris[i+2].v[2]);
            indices.triangle(base,base+1,base+2);
            offsets[++i]=indices.count;
            indices.triangle(base+2,base+1,base+3);
            offsets[++i]=indices.count;
            indices.triangle(base+2,base+3,base+4);
            return;
        }
    }
    for(const auto& v:t.v)emit(v);
    indices.plain(base);
}

void release_all() {
    release(g_stageIB);g_stageIBBytes=0;
    valley::reset();
    railing::clear();
    garden::clear();
    flurry::destroy();
    snowtracks::clear();
    snowgrid::clear();
    fallen::clear();
    dust_pass::destroy();
    oak::reset();
    shadeplane::reset();
    cast::reset();
    haoh::reset();
    gekko_pass::clear();
    release(g_srv_rom); release(g_tex_rom); release(g_srv_pal); release(g_tex_pal);
    release(g_srv_below); release(g_tex_below); release(g_srv_over); release(g_tex_over);
    celmask::reset();
    release(g_rtv_ms); release(g_rt_ms); release(g_dsv_ms); release(g_ds_ms); release(g_srv_res); release(g_rt_res);
    g_rt_w = g_rt_h = g_rt_samples = 0;
    release(g_vs3d); release(g_ps3d); release(g_il3d); release(g_vsfs); release(g_pscomp); release(g_ps2x);
    for (auto& l : g_up_tex) for (auto& t : l) release(t);
    for (auto& l : g_up_rtv) for (auto& t : l) release(t);
    for (auto& l : g_up_srv) for (auto& t : l) release(t);
    release(g_vb); g_vb_cap = 0; release(g_cb); release(g_rs); release(g_dss_3d); release(g_dss_off); release(g_dss_3d_blend);
    release(g_echo_equal); release(g_depth_only);
    release(g_bs_off); release(g_bs_3dblend); release(g_samp_point); release(g_samp_linear); release(g_samp_linear_clamp);
    g_dev = nullptr; g_ctx = nullptr;
}

// The larger stage shader can take several seconds to compile on first use.
bool create_stage_ps(){
#if __has_include("stage_ps.inc")
#include "stage_ps.inc"
    if(!std::strcmp(stageSource,kShader3D) &&
       SUCCEEDED(g_dev->CreatePixelShader(stageCode,sizeof(stageCode),nullptr,&g_ps3d))){
        if(std::getenv("SS64_SUN_LOG"))fprintf(stderr,"[hd] embedded stage shader ready\n");
        return true;
    }
#endif
    ID3DBlob* b=compile(kShader3D,"ps","ps_5_0");
    if(!b)return false;
    const bool ok=SUCCEEDED(g_dev->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&g_ps3d));
    release(b);
    return ok;
}

bool init_once() {
    // The front end may restart Direct3D (device loss): rebuild on a new device.
    if (g_dev && g_dev != fe_d3d_device()) { release_all(); g_failed = false; }
    if (g_dev) return true;
    if (g_failed) return false;
    g_failed = true;   // until everything below succeeds
    g_dev = fe_d3d_device();
    g_ctx = fe_d3d_context();
    if (!g_dev || !g_ctx) return false;

    // Texture ROM: 16 pages of 1024x1024 bytes, as an R8_UINT array.
    size_t rom_size = 0;
    const uint8_t* rom = video3d_texture_rom(&rom_size);
    if (!rom || rom_size < 16u * 1024 * 1024) return false;
    {
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = 1024; d.Height = 1024; d.MipLevels = 1; d.ArraySize = 16; d.Format = DXGI_FORMAT_R8_UINT;
        d.SampleDesc.Count = 1; d.Usage = D3D11_USAGE_IMMUTABLE; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd[16];
        for (int i = 0; i < 16; i++) sd[i] = {rom + (size_t)i * 1024 * 1024, 1024, 0};
        if (FAILED(g_dev->CreateTexture2D(&d, sd, &g_tex_rom))) return false;
        if (FAILED(g_dev->CreateShaderResourceView(g_tex_rom, nullptr, &g_srv_rom))) return false;
    }
    if (!make_tex(256, 256, DXGI_FORMAT_B8G8R8A8_UNORM, true, &g_tex_pal, &g_srv_pal)) return false;
    if (!make_tex(HD_LAYER_MAX_W, 448, DXGI_FORMAT_B8G8R8A8_UNORM, true, &g_tex_below, &g_srv_below)) return false;
    if (!make_tex(HD_LAYER_MAX_W, 448, DXGI_FORMAT_B8G8R8A8_UNORM, true, &g_tex_over, &g_srv_over)) return false;

    ID3DBlob* b = compile(kShader3D, "vs", "vs_5_0");
    if (!b || FAILED(g_dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &g_vs3d))) return false;
    D3D11_INPUT_ELEMENT_DESC il[] = {
        {"POS", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"ATTR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"PARAMS", 0, DXGI_FORMAT_R32G32B32A32_UINT, 0, 48, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    if (FAILED(g_dev->CreateInputLayout(il, 4, b->GetBufferPointer(), b->GetBufferSize(), &g_il3d))) return false;
    release(b);
    if(!create_stage_ps())return false;
    b = compile(kShaderComp, "vs", "vs_5_0");
    if (!b || FAILED(g_dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &g_vsfs))) return false;
    release(b);
    b = compile(kShaderComp, "ps", "ps_5_0");
    if (!b || FAILED(g_dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &g_pscomp))) return false;
    release(b);
    b = compile(kShaderScale2x, "ps", "ps_5_0");
    if (!b || FAILED(g_dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &g_ps2x))) return false;
    release(b);

    D3D11_BUFFER_DESC cbd = {sizeof(Consts), D3D11_USAGE_DYNAMIC, D3D11_BIND_CONSTANT_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0};
    if (FAILED(g_dev->CreateBuffer(&cbd, nullptr, &g_cb))) return false;

    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
    rd.ScissorEnable = TRUE; rd.MultisampleEnable = TRUE;
    if (FAILED(g_dev->CreateRasterizerState(&rd, &g_rs))) return false;
    D3D11_DEPTH_STENCIL_DESC dd = {};
    dd.DepthEnable = TRUE; dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL; dd.DepthFunc = D3D11_COMPARISON_LESS;
    if (FAILED(g_dev->CreateDepthStencilState(&dd, &g_dss_3d))) return false;
    // As the software renderer: a 50%-blended pixel writes depth (WR's rounded floor edge, video3d.cpp), except
    // with the test switch SAMS_BLEND_NODEPTH (the rule before 2026-12-04)
    if (getenv("SAMS_BLEND_NODEPTH") && !getenv("BURIKI_MAME_BLEND_DEPTH")) dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    if (FAILED(g_dev->CreateDepthStencilState(&dd, &g_dss_3d_blend))) return false;
    dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dd.DepthFunc = D3D11_COMPARISON_EQUAL;
    dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    if (FAILED(g_dev->CreateDepthStencilState(&dd, &g_echo_equal))) return false;
    dd.DepthEnable = FALSE;
    if (FAILED(g_dev->CreateDepthStencilState(&dd, &g_dss_off))) return false;
    D3D11_BLEND_DESC bd = {};
    if (FAILED(g_dev->CreateBlendState(&bd, &g_depth_only))) return false;
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(g_dev->CreateBlendState(&bd, &g_bs_off))) return false;
    // The shader outputs half the colour, alpha 0.5 (premultiplied): "over", colour = src + dst * 0.5 and alpha =
    // 0.5 + dst.a * 0.5. Over 3D: half of each. Over an empty target: half the colour at alpha 0.5, which the
    // composite mixes with the 2D picture. A black pixel comes as 0, 0, 0, 0 and leaves the target as it was.
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE; bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE; bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    if (FAILED(g_dev->CreateBlendState(&bd, &g_bs_3dblend))) return false;
    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(g_dev->CreateSamplerState(&sd, &g_samp_point))) return false;
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = D3D11_TEXTURE_ADDRESS_BORDER; // widescreen: nothing beyond the 3D picture (border = 0,0,0,0)
    if (FAILED(g_dev->CreateSamplerState(&sd, &g_samp_linear_clamp))) return false;
    sd.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;   // 3D buffer wraps horizontally (xscroll)
    if (FAILED(g_dev->CreateSamplerState(&sd, &g_samp_linear))) return false;

    if((!std::getenv("SS64_ORIGINAL_GEKKO") || !std::getenv("SS64_ORIGINAL_WATER_WAVE")) && !gekko_pass::init()) {
        gekko_pass::clear();
        fprintf(stderr,"[hd] Gekko unavailable, keeping original water\n");
    }
    g_failed = false;
    fprintf(stderr, "[hd] high-resolution renderer ready\n");
    return true;
}

// Smoothed edges: the targets for both layers at 2x and 4x (false if the card can't provide them).
bool ensure_upscale() {
    if (g_up_srv[1][1]) return true;
    for (int l = 0; l < 2; l++)
        for (int s = 0; s < 2; s++) {
            const int k = s ? 4 : 2;
            D3D11_TEXTURE2D_DESC d = {};
            d.Width = HD_LAYER_MAX_W * k; d.Height = 448 * k; d.MipLevels = 1; d.ArraySize = 1;
            d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1; d.Usage = D3D11_USAGE_DEFAULT;
            d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            if (FAILED(g_dev->CreateTexture2D(&d, nullptr, &g_up_tex[l][s])) ||
                FAILED(g_dev->CreateRenderTargetView(g_up_tex[l][s], nullptr, &g_up_rtv[l][s])) ||
                FAILED(g_dev->CreateShaderResourceView(g_up_tex[l][s], nullptr, &g_up_srv[l][s]))) {
                for (auto& t : g_up_srv) for (auto& v : t) release(v);
                return false;
            }
        }
    return true;
}
// Scale2x twice for both layers: below / over -> [l][0] (2x) -> [l][1] (4x).
void upscale_layers() {
    g_ctx->IASetInputLayout(nullptr);
    g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    g_ctx->VSSetShader(g_vsfs, nullptr, 0);
    g_ctx->PSSetShader(g_ps2x, nullptr, 0);
    g_ctx->OMSetBlendState(g_bs_off, nullptr, 0xffffffff);
    g_ctx->OMSetDepthStencilState(g_dss_off, 0);
    g_ctx->RSSetState(g_rs);
    for (int l = 0; l < 2; l++)
        for (int s = 0; s < 2; s++) {
            const int k = s ? 4 : 2;
            ID3D11ShaderResourceView* src = s ? g_up_srv[l][0] : (l ? g_srv_over : g_srv_below);
            D3D11_VIEWPORT vp = {0, 0, (float)(HD_LAYER_MAX_W * k), (float)(448 * k), 0, 1};
            D3D11_RECT r = {0, 0, HD_LAYER_MAX_W * k, 448 * k};
            g_ctx->RSSetViewports(1, &vp);
            g_ctx->RSSetScissorRects(1, &r);
            ID3D11ShaderResourceView* none = nullptr;
            g_ctx->PSSetShaderResources(0, 1, &none);
            g_ctx->OMSetRenderTargets(1, &g_up_rtv[l][s], nullptr);
            g_ctx->PSSetShaderResources(0, 1, &src);
            g_ctx->Draw(3, 0);
        }
    ID3D11ShaderResourceView* none = nullptr;
    g_ctx->PSSetShaderResources(0, 1, &none);
    g_ctx->OMSetRenderTargets(0, nullptr, nullptr);
}

// Can this frame be shown wider than 4:3? Only the arena scenes (fights, style intros): a
// perspective floor is on screen and every 3D polygon uses the whole screen as its window. Menus,
// the title and the other flat screens were drawn for 4:3 and stay that shape.
// Env BURIKI_WIDE_ALWAYS=1 widens everything (diagnostics).
bool wide_scene(const HdLayers& L, const HdTri* tris, size_t ntri) {
    static const bool force = getenv("BURIKI_WIDE_ALWAYS") != nullptr;
    if (force) return true;
    // An arena scene stays wide for 30 frames after its last fully-wide frame: a few frames of polygons
    // with a smaller window (an effect) otherwise dropped the picture to 4:3 for a moment, with black bars
    // at the sides (user report, SS64). Flat screens never have the arena flag, so they still stay 4:3.
    static int hold = 0;
    static const bool log = getenv("SAMS_WIDE_LOG") != nullptr;   // diagnostics: why a frame stays 4:3
    if (L.wide2d) {                               // a listed flat screen: wide unless 3D draws in a smaller window
        bool small = false;
        for (size_t i = 0; i < ntri && !small; i++) small = tris[i].clip_l > 0 || tris[i].clip_r < 512;
        if (!small) return true;
        if (!L.arena) return false;               // (over a stage, e.g. SS64's Issen pictures: as any stage frame)
    }
    if (!L.arena) { if (log && hold) fprintf(stderr, "[wide] frame %u: no arena flag\n", hw_frame_number()); hold = 0; return false; }
    for (size_t i = 0; i < ntri; i++)
        if (tris[i].clip_l > 0 || tris[i].clip_r < 512) {
            if (log) {
                size_t n = 0;
                for (size_t j = 0; j < ntri; j++) n += tris[j].clip_l > 0 || tris[j].clip_r < 512;
                fprintf(stderr, "[wide] frame %u: %zu of %zu triangles in window x %d..%d y %d..%d (tex %X pal %03X), hold %d\n",
                        hw_frame_number(), n, ntri, tris[i].clip_l, tris[i].clip_r, tris[i].clip_t, tris[i].clip_b,
                        tris[i].texIndex, tris[i].palOffset & 0x7ff, hold);
            }
            if (hold > 0) { hold--; return true; }
            return false;
        }
    hold = 30;
    return true;
}

bool ensure_targets(int w, int h, int samples) {
    // A device falling back to 1x should reuse its targets on the next 4x request.
    if (w == g_rt_w && h == g_rt_h && samples == g_requested_samples && g_rtv_ms && g_dsv_ms && g_srv_res) return true;
    g_requested_samples=samples;
    cast::resize();
    celmask::reset();
    release(valley::depthView);
    release(g_rtv_ms); release(g_rt_ms); release(g_dsv_ms); release(g_ds_ms); release(g_srv_res); release(g_rt_res);
    g_rt_w = g_rt_h = g_rt_samples = 0;       // nothing usable until all three are made again
    UINT q = 0;
    if (samples > 1 && (FAILED(g_dev->CheckMultisampleQualityLevels(DXGI_FORMAT_B8G8R8A8_UNORM, samples, &q)) || q == 0)) samples = 1;
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = w; d.Height = h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = samples; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_RENDER_TARGET;
    if(samples==1)d.BindFlags|=D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(g_dev->CreateTexture2D(&d, nullptr, &g_rt_ms)) || FAILED(g_dev->CreateRenderTargetView(g_rt_ms, nullptr, &g_rtv_ms))) return false;
    // Keep the ordinary D32 path available on devices without an MSAA
    // shader-readable depth surface. The ink mask remains on t5.
    if(samples==4){
        d.Format=DXGI_FORMAT_R32_TYPELESS;
        d.BindFlags=D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE;
        D3D11_DEPTH_STENCIL_VIEW_DESC dv={};
        dv.Format=DXGI_FORMAT_D32_FLOAT;
        dv.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2DMS;
        if(SUCCEEDED(g_dev->CreateTexture2D(&d,nullptr,&g_ds_ms)) &&
           SUCCEEDED(g_dev->CreateDepthStencilView(g_ds_ms,&dv,&g_dsv_ms))){
            D3D11_SHADER_RESOURCE_VIEW_DESC sv={};
            sv.Format=DXGI_FORMAT_R32_FLOAT;sv.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2DMS;
            g_dev->CreateShaderResourceView(g_ds_ms,&sv,&valley::depthView);
        }
    }
    if(!g_dsv_ms){
        release(g_ds_ms);
        d.Format=DXGI_FORMAT_D32_FLOAT;d.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        if(FAILED(g_dev->CreateTexture2D(&d,nullptr,&g_ds_ms)) ||
           FAILED(g_dev->CreateDepthStencilView(g_ds_ms,nullptr,&g_dsv_ms)))return false;
    }
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if(samples==1){
        if(FAILED(g_dev->CreateShaderResourceView(g_rt_ms,nullptr,&g_srv_res)))return false;
    } else if (FAILED(g_dev->CreateTexture2D(&d, nullptr, &g_rt_res)) || FAILED(g_dev->CreateShaderResourceView(g_rt_res, nullptr, &g_srv_res))) return false;
    g_rt_w = w; g_rt_h = h; g_rt_samples = samples;
    return true;
}

// Only opaque, unwrapped 4bpp charts with no possible palette-zero
// overflow qualify. All other materials keep the full native color path.
static bool stageCoverage(const HdTri& t){
    if(t.flat || t.blend || !t.tex4bpp || t.texPageSmall!=0x4000 || t.texIndex>15)return false;
    const auto p=t.palOffset;
    if(!p || p>0x7f0)return false;
    switch(t.surface){
    case rooms::Inn: return p==0x470 || p==0x4b0 || p==0x460;
    case rooms::InnWall: return p==0x450 || p==0x4a0 || p==0x430 || p==0x4f0;
    case rooms::House:
    case rooms::Cellar:
    case rooms::Ship: return true;
    case rooms::HouseWall: return p==0x4d0 || p==0x4f0;
    case rooms::Clock: return p==0x450;
    case 27: return t.texIndex==8 && p==0x610;
    default: return false;
    }
}

bool hd_draw(ID3D11RenderTargetView* target, int vx, int vy, int vw, int vh) {
    if (!init_once()) return false;
    HdLayers L;
    if (!video_hd_layers(&L)) return false;   // e.g. screen disabled: use the normal picture

    size_t ntri = 0;
    const HdTri* tris = video3d_hd_tris(&ntri);

    // Widescreen (Picture shape): the front end hands over an area wider than 4:3. `wide` is how
    // many times wider than the arcade picture the 3D view becomes; the 2D layers stay in the
    // middle. Screens that aren't a full-screen 3D scene keep the arcade shape, centred.
    float wide = 1.0f;
    if (fe_setting_aspect() == 3 && vh > 0) {
        const float k = ((float)vw / (float)vh) / (4.0f / 3.0f);
        if (k > 1.001f && L.margin > 0 && wide_scene(L, tris, ntri)) wide = std::min(k, 1.0f + L.margin / 256.0f);
        // (while the pause menu is open this frame is drawn again and again: keep what it was made with)
        else {                                   // 4:3 in the middle of the wide area
            const int w43 = vh * 4 / 3;
            if (w43 < vw) { vx += (vw - w43) / 2; vw = w43; }
        }
    }

    // For the next frame the game draws: wide 2D layers when the picture shape is Widescreen, and,
    // with "HUD at the screen edges", how far out to draw the fight display's side parts: the
    // width of the extra picture on each side, in arcade pixels. Only when this frame went wide,
    // so the display isn't pushed out of a 4:3 picture.
    {
        const bool widescreen = fe_setting_aspect() == 3;
        g_hd_wide = wide;
        {   // diagnostics (SAMS_WIDE_LOG): each change of the picture's shape
            static const bool wlog = getenv("SAMS_WIDE_LOG") != nullptr;
            static float last = -1;
            if (wlog && wide != last) fprintf(stderr, "[wide] frame %u: wide %.3f arena %d ntri %zu\n", hw_frame_number(), wide, (int)L.arena, ntri);
            last = wide;
        }
        const int shift = (widescreen && wide > 1.001f && fe_setting_hud_edges()) ? (int)((wide - 1.0f) * 256.0f + 0.5f) : 0;
        video_set_wide_layers(widescreen, shift);
    }

    // 3D target: the 512x512 buffer covers the picture width and 512/448 of its height.
    // Quality Auto = the output resolution; presets = a fixed multiple of the arcade's 512 lines.
    // If the graphics card can't provide a target that big (Extreme in widescreen is over a gigabyte with
    // anti-aliasing), step down a preset at a time and remember the limit, instead of dropping to the
    // original picture or asking again every frame.
    static int scale_limit = 8;
    int q = fe_setting_quality_scale();
    if (q > scale_limit) q = scale_limit;
    int rw, rh;
    for (;;) {
        rw = q ? (int)(512 * q * wide + 0.5f) : vw;
        rh = q ? 512 * q : (int)(vh * 512.0f / 448.0f + 0.5f);
        if (rw < 64 || rh < 64) return false;
        if (ensure_targets(rw, rh, 4)) break;
        if (q <= 2) return false;             // Auto (the window's own size) or the smallest preset failed
        q = q > 4 ? q - 2 : q - 1;            // presets are 8, 6, 4, 3, 2
        scale_limit = q;
        fprintf(stderr, "[hd] not enough video memory for that quality; using %dx\n", q);
    }

    upload(g_tex_pal, L.pal_3d, 256 * 4, 256);
    upload(g_tex_below, L.below, L.width * 4, 448);
    upload(g_tex_over, L.over, L.width * 4, 448);

    // Enhanced mode smooths 3D textures; the 2D layers follow the screen filter (Smooth = bilinear).
    uint32_t mode2d = (uint32_t)fe_setting_layers2d();
    if (mode2d > 4) mode2d = 0;
    if (mode2d == 4 && !ensure_upscale()) mode2d = 3;   // (no memory for the 4x layers: smooth scaling without them)
    Consts c = {(float)vw, (float)vh, (float)L.xscroll, L.enable3d ? 1.0f : 0.0f, L.palbase, 1u, (uint32_t)(fe_setting_filter() == 1), wide,
                (float)L.margin, (float)HD_LAYER_MAX_W, mame_blend() ? 1.0f : 0.0f, mode2d, trail_opacity::factor(),0,0,0};

    const unsigned arenaID=sun::allowed()?hw_read8(0x8006a30du):0;
    // Day shrine and Firefly share both floor meshes. ID 0 also occurs
    // outside the shrine, so require a tagged mesh before loading a map.
    const bool shrine=(arenaID==0 || arenaID==3) && sun::allowed() && L.arena && L.enable3d && ntri;
    const bool torii=shrine && std::any_of(tris,tris+ntri,[](const HdTri& t){return t.surface==6;});
    const bool yard=shrine && !torii && sun::wood() &&
        std::any_of(tris,tris+ntri,[](const HdTri& t){return t.surface==5;});
    const bool woodBridge=arenaID==10 || arenaID==14;
    unsigned chart=0;
    if((rooms::floorFor(arenaID) || rooms::additional(arenaID)) && sun::wood() && L.arena && L.enable3d){
        for(size_t j=0;j<ntri;++j){
            unsigned id=tris[j].surface;
            if(!rooms::tagged(id))continue;
            if(rooms::wall(id))chart=rooms::floorFor(arenaID);
            else {chart=id==rooms::Rug ? rooms::Ship : id;break;}
        }
    }
    const bool road=arenaID==12 && ntri && std::any_of(tris,tris+ntri,[](const HdTri& t){return t.surface==27;});
    const bool forest=arenaID==2 && ntri && std::any_of(tris,tris+ntri,[](const HdTri& t){return t.surface==28;});
    const bool winter=(arenaID==15 || arenaID==2) && ntri &&
        std::any_of(tris,tris+ntri,[](const HdTri& t){return t.surface==35;});
    oak::Material* material=winter ? &oak::winter : forest ? &oak::maple : road ? &oak::road : chart ? (rooms::terrain(chart)?&oak::terrain:&oak::rooms) :
        woodBridge ? &oak::bridge : torii ? &oak::torii : yard ? &oak::yard : nullptr;
    unsigned surfaceID=0;
    if(material && sun::wood() && L.arena && L.enable3d && !netplay_active() && material->ensure())
        surfaceID=winter?35:forest?28:road?27:chart?chart:woodBridge?4:torii?6:5;
    if(surfaceID && plane::picture.axes){
        memcpy(c.boardAxis,plane::picture.right,3*sizeof(float)); c.boardAxis[3]=1;
    }
    const bool spring=grove::picture.depth[3]!=0;
    const bool leaves=surfaceID==28 && !spring && fallen::ready();
    if(leaves)c.boardAxis[3]=2;
    if(surfaceID==28 && spring)c.boardAxis[3]=3;
    const bool icyHedge=surfaceID==35;
    const bool shrubs=(leaves || (surfaceID==28 && spring) || icyHedge) &&
                      garden::ready(spring,icyHedge);
    if ((sun::enabled() || sun::airOn()) && L.arena && L.enable3d && !netplay_active()) {
        const unsigned frame=hw_frame_number();
        const int stage=hw_read8(0x8006a30du);
        c.scene=stage ? float(stage) : 32.0f;
        if(frame-sun::stamp<8) memcpy(c.nativeSun,sun::light,sizeof(c.nativeSun));
        shadeplane::prepare(c,rw,rh);
        if(sun::airOn())air::set(c,L,arenaID,torii);
        if(!sun::enabled())c.scene=0;
        static const bool log=std::getenv("SS64_SUN_LOG")!=nullptr;
        if(log)fprintf(stderr,"[air] %u stage=%d torii=%d extinction=%.1f low=%.1f dir=%.2f %.2f %.2f view=%.2f %.2f\n",frame,stage,int(torii),c.haze[3],c.mistBand[1],c.airDir[0],c.airDir[1],c.airDir[2],c.viewProj[0],c.viewProj[1]);
        if(log)fprintf(stderr,"[area] %u stage=%d ceiling=%d garden=%d casters=%zu backup=%zu\n",frame,stage,int(c.zone[0]),int(c.zone[1]),plane::picture.body.size(),plane::picture.backup.size());
        if(log)fprintf(stderr,"[plane] frame=%u round=%d native=%zu offset=%.5f lamp=%.2f %.2f %.2f alpha=%.2f\n",frame,int(c.roundIndex)+1,plane::picture.body.size(),c.floorPlane[3],c.lamp[0],c.lamp[1],c.lamp[2],c.lamp[3]);
        if(log)fprintf(stderr,"[sun] %u scene %d L %.3f %.3f %.3f power %.4f\n",frame,stage,c.nativeSun[0],c.nativeSun[1],c.nativeSun[2],c.nativeSun[3]);
    }
    const bool mistOn=arenaID==14 && sun::environment() && L.arena && L.enable3d && !netplay_active() &&
        mist::picture.valid && mist::mode() && hw_read8(0x8006a503u)==1;
    const bool wantCel=g_settings.haoh_d3 && g_settings.hd_characters && L.enable3d && ntri &&
        !netplay_active() && std::any_of(tris,tris+ntri,[](const HdTri& t){return t.texIndex==0xff;});
    haoh::beginFrame(wantCel);
    const bool castCel=cast::begin(wantCel,tris,ntri);
    const bool ink=(haoh::cel || castCel) && celmask::ensure();
    const bool inkGrid=ink && celmask::prepareGrid(c);
    c.invTarget[2]=ink?1.f:0.f;
    D3D11_MAPPED_SUBRESOURCE m;
    if (SUCCEEDED(g_ctx->Map(g_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { memcpy(m.pData, &c, sizeof(c)); g_ctx->Unmap(g_cb, 0); }

    // ---- 3D pass ----
    if(sogetsu_replacement_on())gekko_pass::warmup();
    const float clear0[4] = {0, 0, 0, 0};
    g_ctx->ClearRenderTargetView(g_rtv_ms, clear0);
    g_ctx->ClearDepthStencilView(g_dsv_ms, D3D11_CLEAR_DEPTH, 1.0f, 0);
    if (L.enable3d && ntri) {
        const bool planted=sun::wood() && L.arena && !netplay_active() && (arenaID==2 || arenaID==15 || surfaceID==5);
        unsigned deckTriangles=0, grassTriangles=0, wallTriangles=0,ropeMask=0,railFaces=0;
        const bool ropeOn=woodBridge && surfaceID==4 && !getenv("SS64_NATIVE_RAIL");
        // Pack only submitted vertices. Retain original triangle indices for
        // run boundaries, clip state, marker order and fallback decisions.
        static std::vector<GpuVert> verts;
        static std::vector<UINT> offsets;
        std::vector<const HdTri*> actors;
        verts.clear();offsets.resize(ntri+1);
        verts.reserve(ntri*3 + (c.lamp[3]>0 ? plane::picture.body.size() : 0));
        auto backup=[](const HdTri& t){return (t.texIndex&0x80) && !t.echo && t.texIndex!=0xff;};
        StageIndices indices;
        const GrassWindow grassWindow(wide);
        bool replaced=false;
        for (size_t i = 0; i < ntri; i++) {
            offsets[i]=indices.offset(verts.size());
            const HdTri& t = tris[i];
            if(t.texIndex==0xff){
                actors.push_back(&t);
                replaced=g_settings.hd_characters && cast::drawable(t);
                continue;
            }
            if(replaced && backup(t))continue;
            const bool rail=t.surface>=40 && t.surface<60;
            if(rail && ropeOn && !t.arc_phase && !t.echo && !t.effect_alpha &&
               hemp::picture.cell[t.surface-40].m[15]>.5f && railing::ready()){
                ropeMask|=1u<<(t.surface-40);++railFaces;
                continue;
            }
            // Projected shadows replace native blobs. The stage pixel shader
            // discards every surface-3 sample under this same lamp condition.
            if(t.surface==3 && c.lamp[3]>0)continue;
            if(t.surface==8 && planted)continue;
            if(t.surface==30 && shrubs)continue;
            if(t.surface==7){
                if(!planted)continue;
                const size_t first=i;
                packGrass(verts,indices,tris,ntri,i,offsets.data(),grassWindow);
                grassTriangles+=UINT(i-first+1);
                continue;
            }
            const uint32_t flags = (t.flat ? 1u : 0u) | (t.tex4bpp ? 2u : 0u) | (t.blend ? 4u : 0u)
                                   | (t.arc_phase ? 8u : 0u) | (arc_reversed(t.arc_phase) || koyoku::active(t.arc_phase) ? 16u : 0u)
                                   | (arc_end(t.arc_phase)>700.f || blade::active(t.arc_phase) ? 32u : 0u)
                                   | (arc_end(t.arc_phase)>735.f || blade::thin(t.arc_phase) ? 64u : 0u)
                                   | (custom_palette(t.arc_phase) ? 128u : 0u);
            const uint32_t p0 = (t.palOffset & 0xffff) | (custom_palette(t.arc_phase) ? (arc_color(t.arc_phase)<<24) : 0u) | ((t.arc_phase ? (uint32_t)(arc_opacity(t.arc_phase)*255.f+.5f) : (uint32_t)t.colorIndex) << 16);
            // Bits 20-21 are outside the page index and the blend flags.
            const unsigned part=woodBridge ? ((t.surface==10 || (rail && t.surface>=48))?2u:(t.surface==4 || t.surface==9 || rail)?1u:0u) : 0u;
            uint32_t p1 = t.texPageSmall | (part<<20) | ((uint32_t)(t.texIndex & 15) << 16) | (flags << 24);
            uint32_t p2 = t.texscrollx | ((uint32_t)t.texscrolly << 16);
            uint32_t p3 = t.tex_mask_x | ((uint32_t)t.tex_mask_y << 16);
            if(blade::active(t.arc_phase)){
                p2=blade::bright(t.arc_phase);
                p3=blade::dark(t.arc_phase);
            }else if(koyoku::active(t.arc_phase)){
                // No scroll or wrapping on the brush. Pass radius and half angle in 16.16.
                const auto& pose=koyoku::poses[t.arc_phase-koyoku::first_phase];
                p2=uint32_t(65536.f*pose.radius/pose.width);
                p3=uint32_t(32768.f*(pose.end-pose.start));
            }else if(custom_palette(t.arc_phase)){
                // Plain strips do not sample the texture, so q.z can carry
                // the finisher pose (1..7), zero for all other strips.
                p2=seiko::active(t.arc_phase) ? t.arc_phase-seiko::first+1 : 0;
            }
            const bool eligible=surfaceID && !t.echo && !t.effect_alpha && !t.arc_phase;
            const bool room=eligible && chart && rooms::tagged(t.surface) &&
                rooms::terrain(t.surface)==rooms::terrain(chart);
            const bool deck=eligible && !chart && t.surface==surfaceID;
            // Never mark a native fallback, echo or effect as a replacement.
            if((room || (deck && road)) && stageCoverage(t))p1|=1u<<22;
            if(room && rooms::wall(t.surface))++wallTriangles;
            if(deck || room)++deckTriangles;
            indices.plain(verts.size());
            const float surface=t.surface>=4?((deck || room)?float(t.surface):2.f):t.surface==3?3.f:(t.arc_phase || t.flat || t.blend || t.effect_alpha || t.echo || t.gekko_side) ? 0.f : float(t.surface);
            for (int k = 0; k < 3; k++) {
                const HdVert& v = t.v[k];
                // Flat polygons interpolate z linearly in screen space (MAME): use w = 1.
                const float w = t.flat ? 1.0f : (v.w > 1e-6f ? v.w : 1e-6f);
                verts.push_back({v.x, v.y, v.z, w, deck && !road?v.boardU:v.s, deck && !road?v.boardV:v.t, v.light, (t.effect_alpha ? -float(t.effect_alpha) : float(t.echo_alpha))/255.f, deck && road?v.boardU:v.nx,deck && road?v.boardV:v.ny,v.nz,surface, p0, p1, p2, p3});
            }
        }
        offsets[ntri]=indices.offset(verts.size());
        const bool indexed=indices.finish();
        const UINT shadowStart=UINT(verts.size());
        static const bool reportDeck=std::getenv("SS64_SUN_LOG")!=nullptr;
        if(reportDeck && chart)fprintf(stderr,"[rooms] frame %u stage %u floor %u wall %u\n",
            hw_frame_number(),arenaID,deckTriangles-wallTriangles,wallTriangles);
        if(reportDeck)fprintf(stderr,"[deck] frame %u active %d triangles %u surface %u grass %u\n",hw_frame_number(),int(surfaceID!=0),deckTriangles,surfaceID,grassTriangles);
        bool hdCaster=false;
        if(c.lamp[3]>0){
            auto& shot=plane::picture;
            hdCaster=!shot.backup.empty() && g_settings.hd_characters && haoh::ensure() &&
                std::all_of(actors.begin(),actors.end(),[](const HdTri* t){return cast::drawable(*t);});
            shadeplane::append(verts,shot.body);
            if(!hdCaster)shadeplane::append(verts,shot.backup);
        }
        const UINT sky=UINT(verts.size());
        if(breeze::count)garden::sky(verts,L.xscroll,wide);
        const UINT afterSky=UINT(verts.size());
        if(sun::environment() && !spring && (breeze::frontCount || (forest && breeze::ticks)))
            garden::foreground(verts,L.xscroll,wide);
        const UINT afterFront=UINT(verts.size());
        // Some frames contain only indexed character or stage meshes.
        if(verts.empty())verts.emplace_back();
        const size_t bytes = verts.size() * sizeof(GpuVert);
        if (bytes > g_vb_cap) {
            release(g_vb);
            g_vb_cap = bytes * 2;
            D3D11_BUFFER_DESC vbd = {(UINT)g_vb_cap, D3D11_USAGE_DYNAMIC, D3D11_BIND_VERTEX_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0};
            if (FAILED(g_dev->CreateBuffer(&vbd, nullptr, &g_vb))) { g_vb_cap = 0; return false; }
        }
        if (SUCCEEDED(g_ctx->Map(g_vb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { memcpy(m.pData, verts.data(), bytes); g_ctx->Unmap(g_vb, 0); }

        D3D11_VIEWPORT vp = {0, 0, (float)rw, (float)rh, 0, 1};
        g_ctx->RSSetViewports(1, &vp);
        g_ctx->RSSetState(g_rs);
        g_ctx->OMSetRenderTargets(1, &g_rtv_ms, g_dsv_ms);
        g_ctx->OMSetDepthStencilState(g_dss_3d, 0);
        g_ctx->OMSetBlendState(g_bs_off, nullptr, 0xffffffff);
        g_ctx->IASetInputLayout(g_il3d);
        g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        UINT stride = sizeof(GpuVert), off = 0;
        g_ctx->IASetVertexBuffers(0, 1, &g_vb, &stride, &off);
        g_ctx->VSSetShader(g_vs3d, nullptr, 0);
        g_ctx->PSSetShader(g_ps3d, nullptr, 0);
        ID3D11ShaderResourceView* srvs[2] = {g_srv_rom, g_srv_pal};
        g_ctx->PSSetShaderResources(0, 2, srvs);
        g_ctx->PSSetConstantBuffers(0, 1, &g_cb);
        g_ctx->VSSetConstantBuffers(0, 1, &g_cb);

        if(c.lamp[3]>0)shadeplane::render(actors,c,vp,shadowStart,sky-shadowStart,hdCaster);
        if(deckTriangles){g_ctx->PSSetShaderResources(4,1,&material->srv);g_ctx->PSSetSamplers(4,1,&material->sampler);}
        if(afterSky>sky){
            D3D11_RECT clip{0,0,rw,rh};
            g_ctx->RSSetScissorRects(1,&clip);
            g_ctx->OMSetDepthStencilState(g_dss_off,0);
            g_ctx->Draw(afterSky-sky,sky);
            g_ctx->OMSetDepthStencilState(g_dss_3d,0);
        }
        if(surfaceID==35 && deckTriangles)snowtracks::bind();
        if(surfaceID==35 && deckTriangles && snowbank::picture.depth[2])
            snowgrid::draw(stride,off,rw,rh);
        if(leaves && deckTriangles)fallen::draw(stride,off,rw,rh);
        if(shrubs && deckTriangles)garden::draw(stride,off,rw,rh);
        if(ropeMask)railing::draw(ropeMask,stride,off,rw,rh);
        if(woodBridge && reportDeck)fprintf(stderr,"[railing] %u stage %u mask %02x faces %u\n",hw_frame_number(),arenaID,ropeMask,railFaces);
        // Stage geometry before the first actor only writes zero to the mask.
        bool maskBound=false;
        // Draw in order, one call per run of triangles sharing a clip rectangle and blend mode.
        // buffer x 256 is the middle of the target; 512 buffer pixels span rw / wide
        const float sx = rw / (512.0f * wide), sy = rh / 512.0f, x0 = rw * 0.5f - 256.0f * sx;
        const unsigned jets=sogetsu_replacement_on()?gekko_pass::prepare(wide):0;
        haoh::Bindings bindings;
        const HdTri* upper=nullptr;
        bool stageBound=false;
        int blendState=-1;
        const HdTri* clipState=nullptr;
        size_t start = 0;
        while (start < ntri) {
            size_t end = start + 1;
            const HdTri& a = tris[start];
            // A pose marker draws an immutable indexed mesh. The tagged original
            // triangles remain available if this device cannot load the pass.
            if(a.gekko_side && (jets & a.gekko_side)){++start;continue;}
            while (a.texIndex!=0xff && end < ntri && tris[end].texIndex!=0xff &&
                   backup(a)==backup(tris[end]) && tris[end].clip_l == a.clip_l && tris[end].clip_r == a.clip_r &&
                   tris[end].clip_t == a.clip_t && tris[end].clip_b == a.clip_b && tris[end].blend == a.blend && tris[end].echo == a.echo &&
                   tris[end].effect_alpha == a.effect_alpha && tris[end].gekko_side==a.gekko_side) end++;
            const UINT first=offsets[start], count=offsets[end]-first;
            if(a.texIndex!=0xff && !count){start=end;continue;}
            // Mesh and face-mask bindings preserve these states across body parts.
            if(blendState!=a.blend){
                g_ctx->OMSetDepthStencilState(a.blend ? g_dss_3d_blend : g_dss_3d, 0);
                g_ctx->OMSetBlendState(a.blend && !mame_blend() ? g_bs_3dblend : g_bs_off, nullptr, 0xffffffff);
                blendState=a.blend;
            }
            if(!clipState || a.clip_l!=clipState->clip_l || a.clip_r!=clipState->clip_r ||
               a.clip_t!=clipState->clip_t || a.clip_b!=clipState->clip_b){
                D3D11_RECT r = {(LONG)(x0 + a.clip_l * sx), (LONG)(a.clip_t * sy), (LONG)(x0 + (a.clip_r + 1) * sx), (LONG)((a.clip_b + 1) * sy)};
                if (a.clip_l <= 0 && a.clip_r >= 512) { r.left = 0; r.right = rw; }
                g_ctx->RSSetScissorRects(1, &r);
                clipState=&a;
            }
            if(a.texIndex==0xff){
                if(ink && !maskBound){celmask::bind();maskBound=true;}
                if(g_settings.hd_characters && (cast::actor(a)||haoh::ensure()))cast::draw(a,upper,false,bindings);
                stageBound=false;
                upper=&a;
                start=end;continue;
            }
            if(backup(a) && g_settings.hd_characters && upper && cast::drawable(*upper)){start=end;continue;}
            bindings.restore();
            if(indexed && !stageBound){
                g_ctx->IASetIndexBuffer(g_stageIB,DXGI_FORMAT_R32_UINT,0);
                stageBound=true;
            }
            auto drawRun=[&](){
                if(indexed)g_ctx->DrawIndexed(count,first,0);
                else g_ctx->Draw(count,first);
            };
            if (a.echo || a.effect_alpha) {
                blendState=-1; // The depth-only and equal passes override both states.
                // Blend the nearest visible surface once, including multi-panel smoke.
                g_ctx->OMSetDepthStencilState(g_dss_3d, 0);
                g_ctx->OMSetBlendState(g_depth_only, nullptr, 0xffffffff);
                drawRun();
                g_ctx->OMSetDepthStencilState(g_echo_equal, 0);
                g_ctx->OMSetBlendState(g_bs_3dblend, nullptr, 0xffffffff);
            }
            drawRun();
            start = end;
        }
        bindings.restore();
        if(indexed)g_ctx->IASetIndexBuffer(nullptr,DXGI_FORMAT_R32_UINT,0);
        if(ink && !maskBound)celmask::bind();
        if(ink)g_ctx->OMSetRenderTargets(1,&g_rtv_ms,g_dsv_ms);
        if(afterFront>afterSky){
            D3D11_RECT clip{0,0,rw,rh};
            g_ctx->RSSetScissorRects(1,&clip);
            g_ctx->OMSetDepthStencilState(g_dss_off,0);
            g_ctx->OMSetBlendState(g_bs_3dblend,nullptr,0xffffffff);
            g_ctx->Draw(afterFront-afterSky,afterSky);
        }
        gekko_pass::draw(jets,x0,sx,sy,rw);
        if(surfaceID==35 && deckTriangles)snowtracks::unbind();
        if(dust_frame::n && (!dust_frame::list[0].tint[3] || surfaceID==35))dust_pass::draw(wide,rw,rh);
        if(snowbank::snowfall && winter && L.arena && snowbank::picture.depth[2])
            flurry::draw(wide,rw,rh,arenaID==2);
        ID3D11ShaderResourceView* none[3] = {};
        g_ctx->PSSetShaderResources(0, 3, none);
        if(deckTriangles)g_ctx->PSSetShaderResources(4,1,none);
        if(leaves){
            g_ctx->VSSetShaderResources(5,1,none);
            g_ctx->PSSetShaderResources(6,1,none);
        }
    }
    g_ctx->OMSetBlendState(g_bs_off, nullptr, 0xffffffff);
    if(ink)celmask::finish();
    if(inkGrid)celmask::markTiles();
    snowtracks::usage(arenaID);
    if (g_rt_samples > 1) g_ctx->ResolveSubresource(g_rt_res, 0, g_rt_ms, 0, DXGI_FORMAT_B8G8R8A8_UNORM);

    bool hasMist=mistOn && valley::update(c,hw_frame_number());
    if(hasMist && SUCCEEDED(g_ctx->Map(g_cb,0,D3D11_MAP_WRITE_DISCARD,0,&m))){
        memcpy(m.pData,&c,sizeof(c));g_ctx->Unmap(g_cb,0);
    }
    if (mode2d == 4) upscale_layers();

    // ---- composite into the picture area of the back buffer ----
    D3D11_VIEWPORT vp = {(float)vx, (float)vy, (float)vw, (float)vh, 0, 1};
    g_ctx->RSSetViewports(1, &vp);
    D3D11_RECT full = {vx, vy, vx + vw, vy + vh};
    g_ctx->RSSetScissorRects(1, &full);
    g_ctx->OMSetRenderTargets(1, &target, nullptr);
    g_ctx->OMSetDepthStencilState(g_dss_off, 0);
    g_ctx->IASetInputLayout(nullptr);
    g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    g_ctx->VSSetShader(g_vsfs, nullptr, 0);
    g_ctx->PSSetShader(g_pscomp, nullptr, 0);
    ID3D11ShaderResourceView* srvs[5] = {g_srv_below, g_srv_over, g_srv_res, g_up_srv[0][1], g_up_srv[1][1]};
    g_ctx->PSSetShaderResources(0, 5, srvs);
    if(ink)g_ctx->PSSetShaderResources(5,1,&celmask::srv);
    if(inkGrid)g_ctx->PSSetShaderResources(10,1,&celmask::coverage);
    if(hasMist)valley::bind();
    ID3D11SamplerState* samps[3] = {g_samp_point, g_samp_linear, g_samp_linear_clamp};
    g_ctx->PSSetSamplers(0, 3, samps);
    g_ctx->PSSetConstantBuffers(0, 1, &g_cb);
    g_ctx->Draw(3, 0);
    ID3D11ShaderResourceView* none[6] = {};
    g_ctx->PSSetShaderResources(0, 6, none);
    if(inkGrid)g_ctx->PSSetShaderResources(10,1,none);
    if(hasMist)valley::unbind();
    return true;
}

} // namespace

bool haoh_has_block(uint32_t id,unsigned fighter) {
    if(fighter){
        const int who=cast::actor(id,fighter);
        return who && g_settings.haoh_d3 && fighter==cast::fighterID(who) &&
               cast::bundle(who).find(id);
    }
    if(id==0x130bc3)return g_settings.haoh_d3 && haoh::library().loaded && haoh::celLibrary().find(id).n;
    return haoh::library().find(id).n!=0;
}
float hd3d_wide_factor(void) { return g_hd_wide; }

void hd3d_install(void) { fe_set_hd_draw(hd_draw); }
