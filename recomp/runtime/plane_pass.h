// Screen-aligned union of planar silhouettes. Sample only on nearby floor
// fragments. A single-channel MAX target avoids darkening overlapping limbs.
namespace shadeplane {
ID3D11Texture2D* tex=nullptr;
ID3D11RenderTargetView* target=nullptr;
ID3D11ShaderResourceView* srv=nullptr;
ID3D11BlendState* maximum=nullptr;
ID3D11Buffer* passCB=nullptr;
bool tried=false,ready=false;
constexpr int W=1024,H=768;
void reset(){
    release(target);release(srv);release(tex);release(maximum);release(passCB);tried=ready=false;
}
bool ensure(){
    if(tried)return ready;
    tried=true;
    D3D11_TEXTURE2D_DESC d={};d.Width=W;d.Height=H;d.ArraySize=d.MipLevels=1;
    d.Format=DXGI_FORMAT_R8_UNORM;d.SampleDesc.Count=1;
    d.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
    D3D11_BLEND_DESC bd={};
    auto& t=bd.RenderTarget[0];t.BlendEnable=TRUE;
    t.SrcBlend=t.DestBlend=t.SrcBlendAlpha=t.DestBlendAlpha=D3D11_BLEND_ONE;
    t.BlendOp=t.BlendOpAlpha=D3D11_BLEND_OP_MAX;t.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_RED;
    D3D11_BUFFER_DESC cb={};cb.ByteWidth=sizeof(Consts);cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    ready=SUCCEEDED(g_dev->CreateTexture2D(&d,nullptr,&tex)) &&
        SUCCEEDED(g_dev->CreateRenderTargetView(tex,nullptr,&target)) &&
        SUCCEEDED(g_dev->CreateShaderResourceView(tex,nullptr,&srv)) &&
        SUCCEEDED(g_dev->CreateBlendState(&bd,&maximum)) &&
        SUCCEEDED(g_dev->CreateBuffer(&cb,nullptr,&passCB));
    if(!ready)fprintf(stderr,"[plane] no target, keeping native shadow\n");
    return ready;
}
void prepare(Consts& c,int rw,int rh) {
    auto& s=plane::picture;
    // Camera and floor data are also needed when only atmospheric scattering is on.
    const unsigned round=hw_read32(0x8006a4a8u);
    c.roundIndex=float(round<10?round:0);
    c.invTarget[0]=1.f/rw;c.invTarget[1]=1.f/rh;
    // Battle Clock keeps the same stage number on the roof. Hanzo's
    // house instead changes stage when the trapdoor opens.
    c.zone[0]=(c.scene==16 && round==0) || c.scene==28 || c.scene==13 || c.scene==11;
    c.zone[1]=c.scene==28; // bamboo is in the background behind the room
    c.zone[2]=c.scene==14 || c.scene==10;
    if(!s.valid)return;
    bool bridge=c.scene==10,night=c.scene==3,snow=c.scene==15,late=c.roundIndex>=1;
    // Direction toward source in stage space per one unit of vertical height.
    float x=bridge?(late?.69f:.96f):night?(late?-.62f:-.83f):snow?-.29f:-.52f;
    float z=bridge?(late?-.54f:-.65f):night?(late?-.51f:-.32f):snow?.24f:-.34f;
    if(c.zone[0])x=z=0; // orthogonal to the floor, even with camera pitch
    float* u=s.up;
    float right[3]={1,0,0};
    if(s.axes)memcpy(right,s.right,sizeof(right));
    for(int k=0;k<3;k++){
        int i=(k+1)%3,j=(k+2)%3;
        float toward=right[i]*u[j]-right[j]*u[i];
        c.lamp[k]=u[k]+right[k]*x+toward*z;
        c.floorPlane[k]=u[k];
        c.viewProj[k]=s.projection[k];
    }
    c.viewProj[3]=s.projection[3];
    c.floorPlane[3]=s.offset;
    if(!sun::enabled() || (s.body.empty() && s.backup.empty()) || !ensure())return;
    c.lamp[3]=c.zone[0]?.51f:snow?.32f:night?(late?.39f:.42f):bridge?(late?.43f:.54f):.44f;
}
void append(std::vector<GpuVert>& v,const std::vector<plane::Vertex>& src){
    for(auto& a:src) v.push_back({a.x,a.y,a.z,1,a.u,a.v,0,0,0,0,0,0,0,a.tex,0,0});
}
void render(const std::vector<const HdTri*>& actors,const Consts& params,const D3D11_VIEWPORT& vp,
            UINT first,UINT count,bool hd){
    Consts c=params;c.casting=1;
    g_ctx->UpdateSubresource(passCB,0,nullptr,&c,0,0);
    g_ctx->VSSetConstantBuffers(0,1,&passCB);g_ctx->PSSetConstantBuffers(0,1,&passCB);
    const float clear[4]={};
    g_ctx->ClearRenderTargetView(target,clear);
    g_ctx->OMSetRenderTargets(1,&target,nullptr);
    g_ctx->OMSetDepthStencilState(g_dss_off,0);
    g_ctx->OMSetBlendState(maximum,nullptr,0xffffffff);
    D3D11_VIEWPORT v={0,0,float(W),float(H),0,1};
    D3D11_RECT clip={0,0,W,H};
    g_ctx->RSSetViewports(1,&v);g_ctx->RSSetScissorRects(1,&clip);
    if(count)g_ctx->Draw(count,first);
    if(hd){
        haoh::Bindings bindings;
        const HdTri* prev=nullptr;
        for(const auto* t:actors){
            cast::draw(*t,prev,true,bindings);prev=t;
        }
        bindings.restore();
    }
    g_ctx->OMSetRenderTargets(1,&g_rtv_ms,g_dsv_ms);
    g_ctx->RSSetViewports(1,&vp);
    g_ctx->VSSetConstantBuffers(0,1,&g_cb);g_ctx->PSSetConstantBuffers(0,1,&g_cb);
    g_ctx->PSSetShaderResources(2,1,&srv);g_ctx->PSSetSamplers(3,1,&g_samp_linear_clamp);
    g_ctx->OMSetBlendState(g_bs_off,nullptr,0xffffffff);
    g_ctx->OMSetDepthStencilState(g_dss_3d,0);
}
}
