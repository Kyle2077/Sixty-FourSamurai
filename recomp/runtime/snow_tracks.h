// The marks stay in stage coordinates across camera cuts. R is compression,
// G is displaced powder bordering the imprint. Upload only after contact.
namespace snowtracks {
static unsigned sent=~0u;
static ID3D11Texture2D* tex=nullptr;
static ID3D11ShaderResourceView* srv=nullptr;
static void clear(){release(srv);release(tex);sent=~0u;}
// Optional diagnostic. Check both stages immediately before and after the
// mesh pass without holding any references between frames.
static void audit(const char* pass){
    static const bool log=std::getenv("SS64_SNOW_LOG")!=nullptr;
    if(!log)return;
    ID3D11ShaderResourceView *v=nullptr,*p=nullptr,*terrain=nullptr;
    g_ctx->VSGetShaderResources(12,1,&v);g_ctx->PSGetShaderResources(12,1,&p);
    g_ctx->PSGetShaderResources(4,1,&terrain);
    fprintf(stderr,"[snow-slot] %u %s t12=%d/%d snow=%d/%d winter4=%d revision=%u/%u\n",
        hw_frame_number(),pass,int(v!=nullptr),int(p!=nullptr),int(v && v==srv),int(p && p==srv),
        int(terrain && terrain==oak::winter.srv),sent,snowbank::revision);
    release(v);release(p);release(terrain);
}
static void usage(unsigned arena){
    static const bool log=std::getenv("SS64_SNOW_LOG")!=nullptr;
    if(!log)return;
    IDXGIDevice* dx=nullptr;IDXGIAdapter* ad=nullptr;IDXGIAdapter3* a=nullptr;
    if(SUCCEEDED(g_dev->QueryInterface(__uuidof(IDXGIDevice),(void**)&dx)) &&
       SUCCEEDED(dx->GetAdapter(&ad)) && SUCCEEDED(ad->QueryInterface(__uuidof(IDXGIAdapter3),(void**)&a))){
        DXGI_QUERY_VIDEO_MEMORY_INFO info={};
        DXGI_ADAPTER_DESC d={};ad->GetDesc(&d);
        if(SUCCEEDED(a->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info)))
            fprintf(stderr,"[snow-memory] %u stage=%u vendor=%x device=%x used=%.1f budget=%.1f MiB\n",
                hw_frame_number(),arena,d.VendorId,d.DeviceId,info.CurrentUsage/1048576.,info.Budget/1048576.);
    }
    release(a);release(ad);release(dx);
}
static void bind(){
    audit("before");
    static const bool noTracks=std::getenv("SS64_SNOW_NO_TRACKS")!=nullptr;
    if(noTracks)return;
    if(!snowbank::revision)return;
    if(!tex){
        D3D11_TEXTURE2D_DESC d={};
        d.Width=d.Height=snowbank::side;d.ArraySize=d.MipLevels=1;
        d.Format=DXGI_FORMAT_R8G8_UNORM;d.SampleDesc.Count=1;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        if(FAILED(g_dev->CreateTexture2D(&d,nullptr,&tex)))return;
        if(FAILED(g_dev->CreateShaderResourceView(tex,nullptr,&srv))){clear();return;}
    }
    if(sent!=snowbank::revision){
        const auto r=snowbank::changes;
        constexpr UINT pitch=sizeof(snowbank::Track)*snowbank::side;
        if(sent==~0u || r.left>=r.right || r.top>=r.bottom){
            g_ctx->UpdateSubresource(tex,0,nullptr,snowbank::marks,pitch,0);
        }else{
            const D3D11_BOX box{UINT(r.left),UINT(r.top),0,UINT(r.right),UINT(r.bottom),1};
            g_ctx->UpdateSubresource(tex,0,&box,snowbank::marks+r.top*snowbank::side+r.left,pitch,0);
        }
        snowbank::changes={};
        sent=snowbank::revision;
    }
    g_ctx->VSSetShaderResources(12,1,&srv);
    g_ctx->PSSetShaderResources(12,1,&srv);
    audit("bound");
}
static void unbind(){
    audit("drawn");
    ID3D11ShaderResourceView* zero=nullptr;
    g_ctx->VSSetShaderResources(12,1,&zero);
    g_ctx->PSSetShaderResources(12,1,&zero);
    audit("after");
}
}
