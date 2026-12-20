#pragma once
namespace snowgrid {
static ID3D11Buffer *vb=nullptr,*ib=nullptr,*cb=nullptr;
static bool tried=false;
static constexpr UINT N=512;
static void clear(){release(vb);release(ib);release(cb);tried=false;}
static bool ready(){
    if(tried)return cb!=nullptr;
    tried=true;
    std::vector<GpuVert> v((N+1)*(N+1));
    std::vector<UINT> idx;
    idx.reserve(N*N*6);
    for(UINT j=0;j<=N;j++)for(UINT k=0;k<=N;k++){
        float x=3200.f*j/N-1600.f,z=3200.f*k/N-1600.f;
        UINT a=j*(N+1)+k,b=a+N+1;
        v[a]={x,0,z,1,(1620+z)/3240,(1620+x)/3240,0,0,0,0,0,36,0,0,0,0};
        if(j<N && k<N)idx.insert(idx.end(),{a,b,a+1,a+1,b,b+1});
    }
    auto create=[](ID3D11Buffer** out,UINT size,UINT usage,void* data){
        D3D11_BUFFER_DESC d={size,D3D11_USAGE_IMMUTABLE,usage,0,0,0};
        D3D11_SUBRESOURCE_DATA contents={data,0,0};
        return SUCCEEDED(g_dev->CreateBuffer(&d,&contents,out));
    };
    D3D11_BUFFER_DESC c={sizeof(grove::Frame),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER,0,0,0};
    return create(&vb,UINT(v.size()*sizeof(GpuVert)),D3D11_BIND_VERTEX_BUFFER,v.data()) &&
        create(&ib,UINT(idx.size()*sizeof(UINT)),D3D11_BIND_INDEX_BUFFER,idx.data()) &&
        SUCCEEDED(g_dev->CreateBuffer(&c,nullptr,&cb));
}
static void draw(UINT stride,UINT off,int rw,int rh){
    if(!ready())return;
    g_ctx->VSSetShaderResources(4,1,&oak::winter.srv);
    g_ctx->VSSetSamplers(4,1,&oak::winter.sampler);
    g_ctx->UpdateSubresource(cb,0,nullptr,&snowbank::picture,0,0);
    g_ctx->VSSetConstantBuffers(1,1,&cb);
    g_ctx->IASetVertexBuffers(0,1,&vb,&stride,&off);
    g_ctx->IASetIndexBuffer(ib,DXGI_FORMAT_R32_UINT,0);
    D3D11_RECT clip{0,0,rw,rh};
    g_ctx->RSSetScissorRects(1,&clip);
    g_ctx->OMSetDepthStencilState(g_dss_3d,0);
    g_ctx->OMSetBlendState(g_bs_off,nullptr,0xffffffff);
    g_ctx->DrawIndexed(N*N*6,0,0);
    g_ctx->IASetVertexBuffers(0,1,&g_vb,&stride,&off);
    g_ctx->IASetIndexBuffer(nullptr,DXGI_FORMAT_R32_UINT,0);
    ID3D11Buffer* empty=nullptr;
    ID3D11ShaderResourceView* none=nullptr;
    ID3D11SamplerState* samp=nullptr;
    g_ctx->VSSetConstantBuffers(1,1,&empty);
    g_ctx->VSSetShaderResources(4,1,&none);
    g_ctx->VSSetSamplers(4,1,&samp);
}
}
