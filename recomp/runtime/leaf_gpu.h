#pragma once
// Small set of dynamic GPU transforms. The original indexed mesh never changes.
namespace leaf_gpu {
static ID3D11Buffer* transforms=nullptr;
static ID3D11Texture2D* mask=nullptr;
static ID3D11ShaderResourceView *poseView=nullptr,*shadowView=nullptr;
static unsigned uploaded=~0u;
constexpr int side=1024;
static void clear(){
    release(poseView); release(shadowView); release(transforms); release(mask);
    uploaded=~0u;
}
static bool create(){
    D3D11_BUFFER_DESC d={sizeof(grove::poses),D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE,0,0,0};
    if(FAILED(g_dev->CreateBuffer(&d,nullptr,&transforms)))return false;
    D3D11_SHADER_RESOURCE_VIEW_DESC s={};
    s.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;s.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;
    s.Buffer.NumElements=2*grove::size;
    if(FAILED(g_dev->CreateShaderResourceView(transforms,&s,&poseView)))return false;
    D3D11_TEXTURE2D_DESC t={};t.Width=t.Height=side;t.MipLevels=t.ArraySize=t.SampleDesc.Count=1;
    t.Format=DXGI_FORMAT_R8_UNORM;t.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    if(FAILED(g_dev->CreateTexture2D(&t,nullptr,&mask)))return false;
    return SUCCEEDED(g_dev->CreateShaderResourceView(mask,nullptr,&shadowView));
}
static void update(){
    if(uploaded==grove::revision)return;
    g_ctx->UpdateSubresource(transforms,0,nullptr,grove::poses,0,0);
    // Re-project contact shadows into ground coordinates. A leaf losing
    // contact softens and fades its shadow. There is no baked duplicate.
    static unsigned char data[side][side];
    memset(data,0,sizeof(data));
    for(unsigned i=0;i<grove::size;i++){
        auto& p=grove::poses[i];
        const auto& a=grove::origin[i];
        const float h=std::max(0.f,p.y-a.y);
        if(h>78)continue;
        const float x=p.x+grove::cx(int(p.cell)),z=p.z+grove::cz(int(p.cell));
        float u=(z+1620+2+.38f*h)*(side/4260.f)-.5f;
        float v=(x+1620+1+.17f*h)*(side/3240.f)-.5f;
        float r=.86f*a.r+.215f*h,ru=r*(side/4260.f),rv=r*(side/3240.f);
        float amp=200.f*(1-h/78.f)/(1+h*.068f);
        float su=1/(ru*ru),sv=1/(rv*rv);
        const int right=std::min(side-1,int(u+ru)),bottom=std::min(side-1,int(v+rv));
        for(int y=std::max(0,int(v-rv));y<=bottom;++y){
            const float row=1-(v-y)*(v-y)*sv;
            for(int j=std::max(0,int(u-ru));j<=right;++j){
                float k=row-(u-j)*(u-j)*su;
                if(k>0)data[y][j]=static_cast<unsigned char>(std::min(201.f,data[y][j]+amp*k*k));
            }
        }
    }
    g_ctx->UpdateSubresource(mask,0,nullptr,data,side,0);
    uploaded=grove::revision;
}
}
