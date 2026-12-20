// Secondary 3D target, only allocated on frames drawing the D3 model.
// Its coverage has passed the same depth, scissor and MSAA tests as the color.
namespace celmask {
ID3D11Texture2D *ms=nullptr,*resolved=nullptr;
ID3D11RenderTargetView* target=nullptr;
ID3D11ShaderResourceView* srv=nullptr;
bool attempted=false;
constexpr auto fmt=DXGI_FORMAT_R8G8B8A8_UNORM;
void reset(){
    release(srv);release(resolved);release(target);release(ms);
    attempted=false;
}
bool ensure(){
    if(attempted)return srv!=nullptr;
    attempted=true;
    D3D11_TEXTURE2D_DESC d{};
    g_rt_ms->GetDesc(&d);d.Format=fmt;
    if(FAILED(g_dev->CreateTexture2D(&d,nullptr,&ms))||
       FAILED(g_dev->CreateRenderTargetView(ms,nullptr,&target)))return false;
    d.SampleDesc.Count=1;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    return SUCCEEDED(g_dev->CreateTexture2D(&d,nullptr,&resolved)) &&
        SUCCEEDED(g_dev->CreateShaderResourceView(resolved,nullptr,&srv));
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
    else g_ctx->CopyResource(resolved,ms);
}
}
