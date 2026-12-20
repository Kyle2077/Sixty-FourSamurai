#pragma once
namespace valley {
using mist::V;
const char* shader=
#include "mist_compute.h"
;
struct Texture {
    ID3D11Texture3D* tex=nullptr;
    ID3D11ShaderResourceView* srv=nullptr;
    ID3D11UnorderedAccessView* uav=nullptr;
    void clear(){release(uav);release(srv);release(tex);}
    bool create(UINT x,UINT y,UINT z,const UINT* bytes=nullptr,bool scalar=false){
        D3D11_TEXTURE3D_DESC d={};
        d.Width=x;d.Height=y;d.Depth=z;d.MipLevels=1;
        d.Format=bytes?DXGI_FORMAT_R8G8B8A8_UNORM:(scalar?DXGI_FORMAT_R16_FLOAT:DXGI_FORMAT_R16G16B16A16_FLOAT);
        d.BindFlags=D3D11_BIND_SHADER_RESOURCE|(bytes?0:D3D11_BIND_UNORDERED_ACCESS);
        D3D11_SUBRESOURCE_DATA data={bytes,4*x,4*x*y};
        return SUCCEEDED(g_dev->CreateTexture3D(&d,bytes?&data:nullptr,&tex)) &&
            SUCCEEDED(g_dev->CreateShaderResourceView(tex,nullptr,&srv)) &&
            (bytes || SUCCEEDED(g_dev->CreateUnorderedAccessView(tex,nullptr,&uav)));
    }
};
struct Params {V axes[6],refEye,refLens,refUp,clock,hit[2],contact[2];};
static Texture field[2],ambient[2],noise,fog;
static ID3D11Buffer* cb=nullptr;
static ID3D11ComputeShader *moveCS=nullptr,*rayCS=nullptr;
static ID3D11SamplerState *clampS=nullptr,*noiseS=nullptr;
static ID3D11ShaderResourceView* depthView=nullptr;
static bool tried=false,ready=false;
static unsigned last=~0u,lastStep=~0u,lastPose=~0u,roundID=~0u,slot=0;
static int w=192,h=128,z=56,nx=128,ny=32,nz=80;

static void reset(){
    field[0].clear();field[1].clear();ambient[0].clear();ambient[1].clear();noise.clear();fog.clear();
    release(cb);release(clampS);release(noiseS);release(rayCS);release(moveCS);release(depthView);
    last=lastStep=lastPose=roundID=~0u;slot=0;tried=ready=false;
}
static bool build(){
    static const bool small=getenv("MIST_LOW")!=nullptr;
    if(small){w=128;h=88;z=40;nx=96;ny=24;nz=64;}
    auto make=[](const char* name,ID3D11ComputeShader** dest){
        ID3DBlob* b=compile(shader,name,"cs_5_0");
        if(!b)return false;
        bool ok=SUCCEEDED(g_dev->CreateComputeShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,dest));
        b->Release();return ok;
    };
    D3D11_SAMPLER_DESC sd={};sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD=D3D11_FLOAT32_MAX;
    D3D11_SAMPLER_DESC ns=sd;
    ns.AddressU=ns.AddressV=ns.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;
    if(FAILED(g_dev->CreateSamplerState(&ns,&noiseS)))return false;
    D3D11_BUFFER_DESC cd={sizeof(Params),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER,0,0,0};
    std::vector<UINT> random(48*48*48);
    UINT seed=2391824;
    for(UINT& v:random){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;v=seed;}
    if(!make("evolve",&moveCS) || !make("march",&rayCS) ||
       !field[0].create(nx,ny,nz) || !field[1].create(nx,ny,nz) || !fog.create(w,h,z) ||
       !ambient[0].create(nx,ny,nz,nullptr,true) || !ambient[1].create(nx,ny,nz,nullptr,true) ||
       !noise.create(48,48,48,random.data()) ||
       FAILED(g_dev->CreateSamplerState(&sd,&clampS)) || FAILED(g_dev->CreateBuffer(&cd,nullptr,&cb)))return false;
    fprintf(stderr,"[mist] density %dx%dx%d integrated %dx%dx%d mode %d\n",nx,ny,nz,w,h,z,mist::mode());
    return true;
}
static void pass(ID3D11ComputeShader* cs,Texture& input,Texture& output,int x,int y,int layers){
    const bool sim=cs==moveCS;
    ID3D11ShaderResourceView* views[]={input.srv,noise.srv,ambient[slot].srv};
    ID3D11UnorderedAccessView* out[]={output.uav,sim?ambient[1-slot].uav:nullptr};
    g_ctx->CSSetShaderResources(0,3,views);
    g_ctx->CSSetUnorderedAccessViews(0,2,out,nullptr);
    g_ctx->CSSetShader(cs,nullptr,0);
    g_ctx->Dispatch(x,y,layers);
    out[0]=out[1]=nullptr;
    g_ctx->CSSetUnorderedAccessViews(0,2,out,nullptr);
    views[0]=views[1]=views[2]=nullptr;
    g_ctx->CSSetShaderResources(0,3,views);
}
static bool update(Consts& c,unsigned frame){
    const auto& v=mist::picture;
    if(!v.valid || !depthView || !mist::mode() || hw_read8(0x8006a503u)!=1)return false;
    if(!tried){tried=true;ready=build();if(!ready)fprintf(stderr,"[mist] could not allocate fog pass\n");}
    if(!ready)return false;
    const unsigned round=unsigned(c.roundIndex);
    bool resetField=frame<last || frame-last>8 || round!=roundID;
    c.zone[3]=1;
    if(!resetField && last==frame)return true;
    static V landing[2]{};
    if(resetField){
        landing[0]=landing[1]={};
        const float zero[4]={};
        g_ctx->ClearUnorderedAccessViewFloat(field[slot].uav,zero);
        g_ctx->ClearUnorderedAccessViewFloat(ambient[slot].uav,zero);
        lastPose=lastStep=~0u;
    }
    Params p={{v.along,v.up,v.across,v.eye,v.lens,v.depth}};
    p.axes[3].w=c.wide;
    p.axes[5].z=3584;p.axes[5].w=1.f/z;
    // Neutral bridge camera, measured from the opening pose. No fighter
    // position, movement speed, or inter-player distance enters this view.
    p.refEye={.0183f,378.0719f,1028.5974f,c.xscroll/(512*c.wide)};
    p.refLens={2.144531f,2.450893f,0,.142857f};
    p.refUp={0,.985260f,.171021f,0};
    // A vertical crane shot can put the deck below the screen. Keep the
    // atmosphere low in that case; normal dolly and yaw have no effect.
    p.refLens.w+=std::clamp((v.eye.y-465.f)/1100.f,0.f,.58f);
    const bool step=resetField || frame-lastStep>=2;
    float dt=resetField?0.f:(frame-lastStep)/59.43f;
    const bool active=!resetField && mist::mode()==2 && mist::stamp!=lastPose && mist::stamp!=~0u;
    p.clock={frame/59.43f,dt,resetField?1.f:1-std::exp(-dt*1.35f),float(active)};
    if(step && mist::mode()==2){
        if(active)std::copy_n(mist::hit,2,p.hit);
        lastPose=mist::stamp;
    }
    for(int i=0;i<2;i++){
        if(p.hit[i].w>0){
            landing[i]=p.hit[i];
            landing[i].w=p.clock.x;
        }
        float age=p.clock.x-landing[i].w;
        if(landing[i].w>0 && age<1.55f){
            p.contact[i]=landing[i];
            p.contact[i].w=std::clamp((1.55f-age)/1.05f,0.f,1.f);
        }
    }
    g_ctx->UpdateSubresource(cb,0,nullptr,&p,0,0);
    g_ctx->CSSetConstantBuffers(0,1,&cb);
    ID3D11SamplerState* samplers[]={clampS,noiseS};
    g_ctx->CSSetSamplers(0,2,samplers);
    if(step){
        pass(moveCS,field[slot],field[1-slot],nx/8,ny/4,nz/4);
        slot=1-slot;lastStep=frame;
    }
    pass(rayCS,field[slot],fog,w/8,h/8,1);
    g_ctx->CSSetShader(nullptr,nullptr,0);
    if(getenv("MIST_POSE") && step)
        fprintf(stderr,"[bridge] %u %.4f %.4f %.4f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f\n",
          frame,v.eye.x,v.eye.y,v.eye.z,v.along.x,v.along.y,v.along.z,v.up.x,v.up.y,v.up.z,v.across.x,v.across.y,v.across.z,
          v.lens.x,v.lens.y,v.lens.z,v.lens.w,c.wide);
    if(getenv("MIST_LOG") && (frame%30==0 || resetField || p.hit[0].w || p.hit[1].w))
        fprintf(stderr,"[volume] %u round %u camera %.1f %.1f %.1f clip %.6f %.6f pose %u reset %d hit %.2f %.2f\n",
            frame,round,v.eye.x,v.eye.y,v.eye.z,v.depth.x,v.depth.y,mist::stamp,int(resetField),p.hit[0].w,p.hit[1].w);
    last=frame;roundID=round;
    return true;
}
static void bind(){
    ID3D11ShaderResourceView* views[]={fog.srv,depthView};
    g_ctx->PSSetShaderResources(6,2,views);
    g_ctx->PSSetSamplers(3,1,&clampS);
    g_ctx->PSSetConstantBuffers(1,1,&cb);
}
static void unbind(){
    ID3D11ShaderResourceView* views[2]={};
    g_ctx->PSSetShaderResources(6,2,views);
    ID3D11Buffer* empty=nullptr;g_ctx->PSSetConstantBuffers(1,1,&empty);
}
}
