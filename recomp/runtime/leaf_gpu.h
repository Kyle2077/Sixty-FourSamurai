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
struct Bounds {
    int left=side,top=side,right=0,bottom=0;
    bool empty() const {return left>=right || top>=bottom;}
    void include(const Bounds& b){
        if(b.empty())return;
        left=std::min(left,b.left);top=std::min(top,b.top);
        right=std::max(right,b.right);bottom=std::max(bottom,b.bottom);
    }
};
struct Shadow {
    float u,v,amp,su,sv;
    Bounds bounds;
};
static Shadow project(const grove::Pose& p,const grove::Origin& a){
    const float h=std::max(0.f,p.y-a.y);
    if(h>78)return {};
    const float x=p.x+grove::cx(int(p.cell)),z=p.z+grove::cz(int(p.cell));
    const float u=(z+1620+2+.38f*h)*(side/4260.f)-.5f;
    const float v=(x+1620+1+.17f*h)*(side/3240.f)-.5f;
    const float r=.86f*a.r+.215f*h,ru=r*(side/4260.f),rv=r*(side/3240.f);
    return {u,v,200.f*(1-h/78.f)/(1+h*.068f),1/(ru*ru),1/(rv*rv),
            {std::max(0,int(u-ru)),std::max(0,int(v-rv)),
             std::min(side,int(u+ru)+1),std::min(side,int(v+rv)+1)}};
}
static void update(){
    if(uploaded==grove::revision)return;
    g_ctx->UpdateSubresource(transforms,0,nullptr,grove::poses,0,0);
    // Compare to the last upload, including across skipped presentations.
    // A moving leaf invalidates both its old and its new contact shadow.
    static Shadow shadows[grove::size]{};
    static grove::Pose previous[grove::size]{};
    static unsigned char data[side][side];
    const bool reset=uploaded==~0u;
    Bounds dirty;
    if(reset)dirty={0,0,side,side};
    for(unsigned i=0;i<grove::size;++i){
        const auto& p=grove::poses[i];
        auto& old=previous[i];
        if(!reset && old.x==p.x && old.y==p.y && old.z==p.z && old.cell==p.cell)continue;
        dirty.include(shadows[i].bounds);
        shadows[i]=project(p,grove::origin[i]);
        dirty.include(shadows[i].bounds);
        old=p;
    }
    if(!dirty.empty()){
        for(int y=dirty.top;y<dirty.bottom;++y)
            memset(data[y]+dirty.left,0,dirty.right-dirty.left);
        // Rebuild overlaps in the original order so per-leaf rounding is identical.
        for(const auto& s:shadows){
            const int l=std::max(dirty.left,s.bounds.left),r=std::min(dirty.right,s.bounds.right);
            if(l>=r)continue;
            const int bottom=std::min(dirty.bottom,s.bounds.bottom);
            for(int y=std::max(dirty.top,s.bounds.top);y<bottom;++y){
                const float row=1-(s.v-y)*(s.v-y)*s.sv;
                for(int j=l;j<r;++j){
                    const float k=row-(s.u-j)*(s.u-j)*s.su;
                    if(k>0)data[y][j]=static_cast<unsigned char>(std::min(201.f,data[y][j]+s.amp*k*k));
                }
            }
        }
        const D3D11_BOX box{UINT(dirty.left),UINT(dirty.top),0,UINT(dirty.right),UINT(dirty.bottom),1};
        g_ctx->UpdateSubresource(mask,0,&box,&data[dirty.top][dirty.left],side,0);
    }
    uploaded=grove::revision;
}
}
