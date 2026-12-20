#include "haoh_shader.h"
namespace haoh {
struct Mesh { unsigned start=0,n=0; };
struct Vertex { float v[12]; };
struct Library {
    Mesh blocks[40]{};
    std::vector<Vertex> verts;
    std::vector<unsigned> inds;
    bool loaded=false;
    explicit Library(bool d3=false){
        if(std::getenv("SS64_HAOH_OFF")) return;
        wchar_t path[32768];
        const auto n=GetModuleFileNameW(nullptr,path,32768);
        if(!n || n>=32768)return;
        std::wstring file(path,n);
        file.resize(file.find_last_of(L"\\/")+1); file+=(d3?L"haoh.d3m":L"haoh.hdm");
        FILE* f=_wfopen(file.c_str(),L"rb");
        if(!f){fprintf(stderr,"[haoh] No model, using original.\n");return;}
        loaded=read(f,d3);
        fclose(f);
        fprintf(stderr,"[haoh] model %s (%zu vertices, %zu indices)\n",loaded?"ready":"rejected",verts.size(),inds.size());
    }
    bool read(FILE* f,bool d3){
        char magic[8];unsigned count;
        if(fread(magic,1,8,f)!=8 || memcmp(magic,d3?"SS64D301":"SS64HD01",8) ||
           fread(&count,4,1,f)!=1 || count!=(d3?21u:20u))return false;
        for(unsigned i=0;i<count;++i){
            unsigned h[3];
            if(fread(h,4,3,f)!=3 || h[0]<0x130ba0 || h[0]>0x130cb1 ||
              (h[0]-0x130ba0)%7 || !h[1] || h[1]>12000 || !h[2] || h[2]>60000 || h[2]%3)return false;
            auto& block=blocks[(h[0]-0x130ba0)/7];
            if(block.n)return false;
            unsigned base=unsigned(verts.size());
            block={unsigned(inds.size()),h[2]};
            verts.resize(base+h[1]);inds.resize(block.start+h[2]);
            if(fread(verts.data()+base,sizeof(Vertex),h[1],f)!=h[1] ||
               fread(inds.data()+block.start,4,h[2],f)!=h[2])return false;
            for(unsigned j=base;j<verts.size();++j)for(float v:verts[j].v)
                if(!(v>=-4096.f && v<=4096.f))return false;
            for(unsigned j=block.start;j<inds.size();++j){
                if(inds[j]>=h[1])return false;
                inds[j]+=base;
            }
        }
        return (!d3 || blocks[(0x130bc3-0x130ba0)/7].n) && fgetc(f)==EOF;
    }
    Mesh find(unsigned id) const {
        if(!loaded || id<0x130ba0 || id>0x130cb1 || (id-0x130ba0)%7)return {};
        return blocks[(id-0x130ba0)/7];
    }
};
const Library& library(){static Library lib;return lib;}
const Library& celLibrary(){static Library lib(true);return lib;}
ID3D11Buffer *celVB=nullptr,*celIB=nullptr;
bool attempted=false, cel=false;
ID3D11VertexShader* vs=nullptr;
ID3D11PixelShader* ps=nullptr;
ID3D11InputLayout* layout=nullptr;
ID3D11Buffer *vb=nullptr,*ib=nullptr,*cb=nullptr;
bool tried=false,ready=false;
void reset(){
    release(celVB);release(celIB);attempted=cel=false;
    release(vs);release(ps);release(layout);
    release(vb);release(ib);release(cb);
    tried=ready=false;
}
bool makeBuffer(unsigned type,const void* ptr,UINT size,ID3D11Buffer** buf){
    D3D11_BUFFER_DESC d{};d.ByteWidth=size;d.Usage=ptr?D3D11_USAGE_IMMUTABLE:D3D11_USAGE_DEFAULT;
    d.BindFlags=type;D3D11_SUBRESOURCE_DATA sd{};sd.pSysMem=ptr;
    return SUCCEEDED(g_dev->CreateBuffer(&d,ptr?&sd:nullptr,buf));
}
bool create(){
    const auto& lib=library();if(!lib.loaded)return false;
    std::string shader(kShader3D);shader.resize(shader.find("float4 shade("));shader+=kHaohShader;
    auto b=compile(shader.c_str(),"hvs","vs_5_0");if(!b)return false;
    const D3D11_INPUT_ELEMENT_DESC il[]={
        {"POS",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"ATTR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,16,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"AUX",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,32,D3D11_INPUT_PER_VERTEX_DATA,0}};
    bool ok=SUCCEEDED(g_dev->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&vs)) &&
        SUCCEEDED(g_dev->CreateInputLayout(il,3,b->GetBufferPointer(),b->GetBufferSize(),&layout));
    release(b);if(!ok)return false;
    b=compile(shader.c_str(),"hps","ps_5_0");if(!b)return false;
    ok=SUCCEEDED(g_dev->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&ps));
    release(b);
    return ok && makeBuffer(D3D11_BIND_VERTEX_BUFFER,lib.verts.data(),UINT(lib.verts.size()*sizeof(Vertex)),&vb)
              && makeBuffer(D3D11_BIND_INDEX_BUFFER,lib.inds.data(),UINT(lib.inds.size()*4),&ib)
              && makeBuffer(D3D11_BIND_CONSTANT_BUFFER,nullptr,144,&cb);
}
bool ensure(){
    if(!tried){tried=true;ready=create();fprintf(stderr,"[haoh] HD draw %s\n",ready?"ready":"failed, using original");}
    return ready;
}
void beginFrame(bool requested){
    cel=false;
    if(!requested || !ensure())return;
    if(!attempted){
        attempted=true;
        const auto& model=celLibrary();
        if(model.loaded && makeBuffer(D3D11_BIND_VERTEX_BUFFER,model.verts.data(),UINT(model.verts.size()*sizeof(Vertex)),&celVB))
            makeBuffer(D3D11_BIND_INDEX_BUFFER,model.inds.data(),UINT(model.inds.size()*4),&celIB);
        fprintf(stderr,"[haoh] D3 %s\n",celVB && celIB?"ready":"unavailable, keeping HD");
    }
    cel=celVB && celIB;
}
const Library& active(){return cel?celLibrary():library();}
// Local to one main or shadow pass. Consecutive pieces of the same actor
// only need new pose constants and index ranges, even in a mirror match.
struct Bindings {
    int actor=-1;
    void restore(){
        if(actor<0)return;
        ID3D11ShaderResourceView* none[2]={};
        g_ctx->PSSetShaderResources(8,2,none);
        g_ctx->IASetIndexBuffer(nullptr,DXGI_FORMAT_R32_UINT,0);
        UINT stride=sizeof(GpuVert),off=0;
        g_ctx->IASetInputLayout(g_il3d);
        g_ctx->IASetVertexBuffers(0,1,&g_vb,&stride,&off);
        g_ctx->VSSetShader(g_vs3d,nullptr,0);g_ctx->PSSetShader(g_ps3d,nullptr,0);
        actor=-1;
    }
};
void draw(const HdTri& t,const HdTri* upper,Bindings& bindings){
    const Mesh mesh=active().find(t.palOffset);if(!mesh.n)return;
    float pose[36]{};memcpy(pose,t.v,21*sizeof(float));
    pose[22]=float(t.palOffset&4095u);pose[23]=cel?1.f:0.f;
    if(upper && (t.palOffset==0x130bfb||t.palOffset==0x130be6) &&
       upper->palOffset+7==t.palOffset && upper->colorIndex==t.colorIndex){
        memcpy(pose+24,upper->v,12*sizeof(float));pose[21]=1;
    }
    g_ctx->UpdateSubresource(cb,0,nullptr,pose,0,0);
    if(bindings.actor!=0){
        bindings.actor=0;
        g_ctx->VSSetConstantBuffers(3,1,&cb);g_ctx->PSSetConstantBuffers(3,1,&cb);
        g_ctx->IASetInputLayout(layout);
        UINT stride=sizeof(Vertex),off=0;
        auto* vertex=cel?celVB:vb;
        g_ctx->IASetVertexBuffers(0,1,&vertex,&stride,&off);
        g_ctx->IASetIndexBuffer(cel?celIB:ib,DXGI_FORMAT_R32_UINT,0);
        g_ctx->VSSetShader(vs,nullptr,0);g_ctx->PSSetShader(ps,nullptr,0);
    }
    g_ctx->DrawIndexed(mesh.n,mesh.start,0);
}
} // namespace haoh
