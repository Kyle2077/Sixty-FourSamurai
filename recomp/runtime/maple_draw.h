#pragma once
// Each leaf has a persistent identity, shared by native and intermediate views.
namespace fallen {
static ID3D11Buffer *vb=nullptr,*ib=nullptr,*cb=nullptr;
static bool tried=false;
static UINT count=0;
static void clear(){leaf_gpu::clear();release(vb);release(ib);release(cb);count=0;tried=false;}
static bool load(){
    wchar_t path[32768];
    DWORD len=GetModuleFileNameW(nullptr,path,32768);
    if(!len || len>=32768)return false;
    std::wstring name(path,len);
    name.resize(name.find_last_of(L"\\/")+1);name+=L"maple.leaves";
    FILE* fp=_wfopen(name.c_str(),L"rb");
    if(!fp)return false;
    struct Header{char tag[8];UINT nv,ni;} h{};
    if(!fread(&h,sizeof(h),1,fp)||memcmp(h.tag,"SS64LEF1",8)||!h.nv||h.nv>1000000||
       !h.ni||h.ni>3000000||h.ni%3){fclose(fp);return false;}
    std::vector<GpuVert> v(h.nv);
    std::vector<UINT> idx(h.ni);
    bool ok=fread(v.data(),sizeof(GpuVert),h.nv,fp)==h.nv &&
            fread(idx.data(),sizeof(UINT),h.ni,fp)==h.ni && fgetc(fp)==EOF;
    fclose(fp);
    if(!ok)return false;
    for(auto k:idx)if(k>=h.nv)return false;
    for(auto& t:v)if(!(t.w>=0 && t.w<36 && t.surface==29))return false;
    if(h.nv!=grove::size*48 || !leaf_gpu::create())return false;
    for(unsigned i=0;i<grove::size;++i){
        const auto root=v[i*48];
        if(std::abs(root.x+grove::cx(int(root.w))-grove::origin[i].x)>.05f ||
           std::abs(root.z+grove::cz(int(root.w))-grove::origin[i].z)>.05f)return false;
        for(unsigned j=0;j<48;++j){
            auto& t=v[i*48+j];
            t.x-=root.x;t.y-=root.y;t.z-=root.z;t.p0=i;t.p1=UINT(root.y*1000+.5f);
        }
    }
    auto create=[](ID3D11Buffer** out,UINT size,UINT usage,void* data){
        D3D11_BUFFER_DESC d={size,D3D11_USAGE_IMMUTABLE,usage,0,0,0};
        D3D11_SUBRESOURCE_DATA contents={data,0,0};
        return SUCCEEDED(g_dev->CreateBuffer(&d,&contents,out));
    };
    D3D11_BUFFER_DESC c={sizeof(grove::Frame),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER,0,0,0};
    if(!create(&vb,h.nv*sizeof(GpuVert),D3D11_BIND_VERTEX_BUFFER,v.data()) ||
       !create(&ib,h.ni*sizeof(UINT),D3D11_BIND_INDEX_BUFFER,idx.data()) ||
       FAILED(g_dev->CreateBuffer(&c,nullptr,&cb)))return false;
    count=h.ni;
    return true;
}
static bool ready(){
    static const bool bare=std::getenv("MAPLE_BARE")!=nullptr;
    if(bare)return false;
    if(!tried){tried=true;load();fprintf(stderr,"[maple] mesh %u triangles\n",count/3);}
    return count!=0;
}
static void draw(UINT stride,UINT off,int rw,int rh){
    leaf_gpu::update();
    g_ctx->VSSetShaderResources(5,1,&leaf_gpu::poseView);
    g_ctx->PSSetShaderResources(6,1,&leaf_gpu::shadowView);
    g_ctx->UpdateSubresource(cb,0,nullptr,&grove::picture,0,0);
    g_ctx->VSSetConstantBuffers(1,1,&cb);
    g_ctx->IASetVertexBuffers(0,1,&vb,&stride,&off);
    g_ctx->IASetIndexBuffer(ib,DXGI_FORMAT_R32_UINT,0);
    D3D11_RECT clip{0,0,rw,rh};
    g_ctx->RSSetScissorRects(1,&clip);
    g_ctx->OMSetDepthStencilState(g_dss_3d,0);
    g_ctx->OMSetBlendState(g_bs_off,nullptr,0xffffffff);
    g_ctx->DrawIndexed(count,0,0);
    g_ctx->IASetVertexBuffers(0,1,&g_vb,&stride,&off);
    g_ctx->IASetIndexBuffer(nullptr,DXGI_FORMAT_R32_UINT,0);
    ID3D11Buffer* empty=nullptr;
    g_ctx->VSSetConstantBuffers(1,1,&empty);
}
}
