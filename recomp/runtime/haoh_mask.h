// Secondary 3D target, only allocated on frames drawing the D3 model.
// Its coverage has passed the same depth, scissor and MSAA tests as the color.
namespace celmask {
ID3D11Texture2D *ms=nullptr,*resolved=nullptr;
ID3D11RenderTargetView* target=nullptr;
ID3D11ShaderResourceView* srv=nullptr;
bool attempted=false;
constexpr auto fmt=DXGI_FORMAT_R8G8B8A8_UNORM;
// Reduce each 8x8 region of the resolved mask to a coverage flag. Gather
// at the center of each 2x2 footprint, including partial tiles via clamp.
constexpr const char* coverageCS=R"MASK(
Texture2D<float4> src : register(t0);
SamplerState nearest : register(s0);
RWTexture2D<float> tiles : register(u0);
[numthreads(8,8,1)]
void cover(uint3 id:SV_DispatchThreadID){
    uint w,h;
    src.GetDimensions(w,h);
    uint2 origin=id.xy*8;
    if(origin.x>=w || origin.y>=h)return;
    float2 stepUV=1.0/float2(w,h);
    float4 a=0;
    [unroll] for(uint y=1;y<8;y+=2)
        [unroll] for(uint x=1;x<8;x+=2)
            a=max(a,src.GatherAlpha(nearest,(origin+uint2(x,y))*stepUV));
    tiles[id.xy]=any(a>0)?1.0:0.0;
}
)MASK";
ID3D11ComputeShader* reduce=nullptr;
ID3D11ShaderResourceView* coverage=nullptr;
ID3D11UnorderedAccessView* output=nullptr;
bool triedGrid=false;
void reset(){
    release(coverage);release(output);release(reduce);triedGrid=false;
    release(srv);release(resolved);release(target);release(ms);
    attempted=false;
}
bool ensure(){
    if(attempted)return srv!=nullptr;
    attempted=true;
    D3D11_TEXTURE2D_DESC d{};
    g_rt_ms->GetDesc(&d);d.Format=fmt;
    if(d.SampleDesc.Count==1)d.BindFlags|=D3D11_BIND_SHADER_RESOURCE;
    if(FAILED(g_dev->CreateTexture2D(&d,nullptr,&ms))||
       FAILED(g_dev->CreateRenderTargetView(ms,nullptr,&target)))return false;
    if(d.SampleDesc.Count==1)return SUCCEEDED(g_dev->CreateShaderResourceView(ms,nullptr,&srv));
    d.SampleDesc.Count=1;d.SampleDesc.Quality=0;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    return SUCCEEDED(g_dev->CreateTexture2D(&d,nullptr,&resolved)) &&
        SUCCEEDED(g_dev->CreateShaderResourceView(resolved,nullptr,&srv));
}
bool gridReady(){
    if(triedGrid)return coverage!=nullptr;
    triedGrid=true;
    auto code=compile(coverageCS,"cover","cs_5_0");
    if(!code)return false;
    HRESULT hr=g_dev->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&reduce);
    release(code);
    if(FAILED(hr))return false;
    D3D11_TEXTURE2D_DESC d{};
    d.Width=(g_rt_w+7)/8;d.Height=(g_rt_h+7)/8;
    d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
    d.Format=DXGI_FORMAT_R32_FLOAT;
    d.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
    ID3D11Texture2D* grid=nullptr;
    if(FAILED(g_dev->CreateTexture2D(&d,nullptr,&grid)))return false;
    const bool ok=SUCCEEDED(g_dev->CreateUnorderedAccessView(grid,nullptr,&output)) &&
                  SUCCEEDED(g_dev->CreateShaderResourceView(grid,nullptr,&coverage));
    release(grid);
    return ok;
}
bool prepareGrid(Consts& c){
    // A 2x2 gather covers at least four mask texels each way. Leave one
    // texel for rounding, and avoid scanning large supersampled targets.
    const float width=std::clamp(c.out_h/850.f,.84f,2.4f);
    if(width*g_rt_w>3*c.out_w || width*g_rt_h>3*c.out_h ||
       float(g_rt_w)*g_rt_h>2*c.out_w*c.out_h || !gridReady())return false;
    c.inkGrid[0]=float(g_rt_w)/((g_rt_w+7)/8*8);
    c.inkGrid[1]=float(g_rt_h)/((g_rt_h+7)/8*8);
    return true;
}
void markTiles(){
    g_ctx->CSSetShader(reduce,nullptr,0);
    g_ctx->CSSetShaderResources(0,1,&srv);
    g_ctx->CSSetSamplers(0,1,&g_samp_point);
    g_ctx->CSSetUnorderedAccessViews(0,1,&output,nullptr);
    g_ctx->Dispatch((g_rt_w+63)/64,(g_rt_h+63)/64,1);
    ID3D11UnorderedAccessView* noOutput=nullptr;
    ID3D11ShaderResourceView* noInput=nullptr;
    ID3D11SamplerState* noSampler=nullptr;
    g_ctx->CSSetUnorderedAccessViews(0,1,&noOutput,nullptr);
    g_ctx->CSSetShaderResources(0,1,&noInput);
    g_ctx->CSSetSamplers(0,1,&noSampler);
    g_ctx->CSSetShader(nullptr,nullptr,0);
}
void bind(){
    const float empty[4]={};
    g_ctx->ClearRenderTargetView(target,empty);
    ID3D11RenderTargetView* pair[]={g_rtv_ms,target};
    g_ctx->OMSetRenderTargets(2,pair,g_dsv_ms);
}
void finish(){
    g_ctx->OMSetRenderTargets(0,nullptr,nullptr);
    if(g_rt_samples>1)g_ctx->ResolveSubresource(resolved,0,ms,0,fmt);
}
}
