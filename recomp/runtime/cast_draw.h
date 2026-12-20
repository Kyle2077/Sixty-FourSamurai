// Local SS64 D3 cast. Model coordinates and palette references are immutable.
// Pose pointers are scoped to one HD frame, not shared across frames or players.
namespace cast {
const char* const programs[] = {nullptr,
#include "cast_n.h"
,
#include "cast_g.h"
,
#include "cast_u.h"
,
#include "cast_a.h"
,
#include "cast_h.h"
,
#include "cast_s.h"
,
#include "cast_r.h"
,
#include "cast_o.h"
,
#include "cast_k.h"
,
#include "cast_y.h"
};
constexpr unsigned fighterID(int who){
    constexpr unsigned ids[]={0,1,2,3,4,5,9,10,7,6,8};
    static_assert(sizeof(ids)/sizeof(ids[0])==sizeof(programs)/sizeof(programs[0]));
    return ids[who];
}
constexpr bool doubleGuide(int who){return who==4 || (who>=6 && who<=9);}
constexpr int actor(unsigned id,unsigned fighter) {
    if(fighter==7 && (id==0x1315be || id==0x1315c5))return 8;
    return id>=0x130cfe && id<=0x130e39 ? 1 :
           id>=0x130f0b && id<=0x131038 ? 2 :
           id>=0x13103f && id<=0x131196 ? 3 :
           (id>=0x13119d && id<=0x13138d) || (id>=0x25f9fd && id<=0x25fb31) ? 4 :
           id>=0x13138e && id<=0x13154d ? 5 :
           id>=0x1319ca && (id<=0x131ad4 || id==0x131b05) ? 6 :
           id>=0x131c7f && id<=0x131deb ? 7 :
           id>=0x131715 && id<=0x1318d5 ? 8 :
           id>=0x13154e && id<=0x13170e ? 9 :
           id>=0x1318dc && id<=0x1319c3 && (id-0x1318dc)%7==0 ? 10 : 0;
}
inline int actor(const HdTri& t){return actor(t.palOffset,t.texPageSmall>>8);}
constexpr unsigned canonical(unsigned id){
    if(id==0x131b05 || (id>=0x131a80 && id<=0x131a9c && (id-0x131a80)%7==0))return 0x131a17;
    if(id>=0x131c7f && (id-0x131c7f)%7==0 && (id==0x131d12 ||
       (id>=0x131d51 && id<=0x131d6d) || (id>=0x131db3 && id<=0x131deb)))return 0x131ca2;
    if(id>=0x131715 && (id-0x131715)%7==0 && (id==0x131793 || id==0x13181f ||
       (id>=0x1317e0 && id<=0x1317fc) || (id>=0x13183b && id<=0x131857)))return 0x13174d;
    if(id>=0x13154e && (id-0x13154e)%7==0 &&
       ((id>=0x1315fd && id<=0x131619) || (id>=0x131658 && id<=0x131689)))return 0x131571;
    if((id>=0x13197d && id<=0x1319a7 && (id-0x13197d)%7==0) ||
       id==0x1319bc || id==0x1319c3)return 0x131922;
    return id;
}
struct Vertex {float v[20];};
struct Mesh {unsigned id,start,n; std::vector<unsigned> collar;};
struct Bundle {
    std::vector<Vertex> verts;
    std::vector<unsigned> indices;
    std::vector<Mesh> meshes;
    std::vector<unsigned char> guide;
    float reference[256][4]{};
    bool loaded=false;
    explicit Bundle(int which){
        wchar_t path[32768];
        auto n=GetModuleFileNameW(nullptr,path,32768);
        if(!n||n>=32768||std::getenv("SS64_HAOH_OFF"))return;
        std::wstring file(path,n);
        file.resize(file.find_last_of(L"\\/")+1);
        static constexpr const wchar_t* names[]={nullptr,L"nako.d3m",L"genjuro.d3m",L"ukyo.d3m",L"galford.d3m",L"hanzo.d3m",L"shiki.d3m",L"rimururu.d3m",L"sogetsu.d3m",L"kazuki.d3m",L"hanma.d3m"};
        file+=names[which];
        FILE *f=_wfopen(file.c_str(),L"rb");
        if(f){loaded=read(f,which);fclose(f);}
        fprintf(stderr,"[D3] actor %d %s, %zu packets, %zu triangles\n",which,loaded?"loaded":"missing or rejected",meshes.size(),indices.size()/3);
    }
    bool read(FILE *f,int which){
        char magic[8];unsigned h[3];
        static constexpr unsigned counts[]={0,26,23,26,54,29,34,38,43,45,25};
        if(fread(magic,1,8,f)!=8 || memcmp(magic,"SS64CEL2",8) ||
           fread(h,4,2,f)!=2 || h[0]!=unsigned(which) || h[1]!=counts[which])return false;
        const unsigned count=h[1];
        guide.resize(1024*1024*4*(doubleGuide(which) ? 2:1));
        if(fread(guide.data(),1,guide.size(),f)!=guide.size() ||
           fread(reference,1,sizeof reference,f)!=sizeof reference)return false;
        for(auto& color:reference)for(float v:color)if(!(v>=0&&v<=1))return false;
        for(unsigned j=0;j<count;++j){
            if(fread(h,4,3,f)!=3||actor(h[0],fighterID(which))!=which || h[1]>20000 || h[2]>(h[0]==0x1311ff||h[0]==0x131ca2?90000u:80000u) || h[2]%3 ||
               verts.size()+h[1]>60000 || indices.size()+h[2]>200000)return false;
            for(const auto& m:meshes)if(m.id==h[0])return false;
            const bool driver=h[0]==0x130e2b||h[0]==0x130e39;
            if((h[1]==0)!=driver || (h[2]==0)!=driver)return false;
            unsigned base=unsigned(verts.size()),start=unsigned(indices.size());
            meshes.push_back({h[0],start,h[2]});
            if(driver)continue;
            verts.resize(base+h[1]);indices.resize(start+h[2]);
            if(fread(verts.data()+base,sizeof(Vertex),h[1],f)!=h[1]||
               fread(indices.data()+start,4,h[2],f)!=h[2])return false;
            for(size_t i=base;i<verts.size();i++)for(float v:verts[i].v)
                if(!(v>=-4096 && v<=4096))return false;
            for(size_t i=start;i<indices.size();i++){
                if(indices[i]>=h[1])return false;
                indices[i]+=base;
            }
            // The collar clearance is a maximum over vertex positions.
            // Keep each referenced high vertex once, in first-use order.
            if(which==8 && (h[0]==0x131746 || h[0]==0x13177e)){
                std::vector<bool> used(h[1]);
                for(size_t i=start;i<indices.size();++i){
                    unsigned k=indices[i];
                    if(!used[k-base] && verts[k].v[1]>=35.f)meshes.back().collar.push_back(k);
                    used[k-base]=true;
                }
            }
        }
        return fgetc(f)==EOF;
    }
    const Mesh* find(unsigned id) const{
        id=canonical(id);
        if(loaded)for(auto& m:meshes)if(m.id==id)return &m;
        return nullptr;
    }
};
const Bundle& bundle(int which){
    if(which==1){static Bundle n(1);return n;}
    if(which==2){static Bundle g(2);return g;}
    if(which==3){static Bundle u(3);return u;}
    if(which==4){static Bundle a(4);return a;}
    if(which==5){static Bundle h(5);return h;}
    if(which==6){static Bundle s(6);return s;}
    if(which==7){static Bundle r(7);return r;}
    if(which==8){static Bundle o(8);return o;}
    if(which==9){static Bundle k(9);return k;}
    static Bundle y(10);return y;
}
struct GPU {
    ID3D11Buffer *vb=nullptr,*ib=nullptr,*palette=nullptr;
    ID3D11ShaderResourceView* guide=nullptr;
    ID3D11VertexShader* customVS=nullptr;
    ID3D11PixelShader* ps=nullptr;
    bool attempted=false,ready=false;
    void clear(){release(vb);release(ib);release(palette);release(guide);release(ps);release(customVS);attempted=ready=false;}
};
GPU gpu[sizeof programs/sizeof programs[0]];
ID3D11Buffer* cb=nullptr;
ID3D11VertexShader* vs=nullptr;
ID3D11InputLayout* layout=nullptr;
struct Face {
    ID3D11Texture2D *raw=nullptr,*single=nullptr;
    ID3D11RenderTargetView* target=nullptr;
    ID3D11ShaderResourceView* srv=nullptr;
    bool valid=false;
    void clear(){
        release(srv);release(target);release(raw);release(single);valid=false;
    }
    bool create(){
        if(srv)return true;
        clear();
        D3D11_TEXTURE2D_DESC d{};g_rt_ms->GetDesc(&d);
        d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
        if(d.SampleDesc.Count==1)d.BindFlags|=D3D11_BIND_SHADER_RESOURCE;
        if(FAILED(g_dev->CreateTexture2D(&d,nullptr,&raw)) ||
           FAILED(g_dev->CreateRenderTargetView(raw,nullptr,&target)))return false;
        if(d.SampleDesc.Count==1)return SUCCEEDED(g_dev->CreateShaderResourceView(raw,nullptr,&srv));
        d.SampleDesc.Count=1;d.SampleDesc.Quality=0;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        return SUCCEEDED(g_dev->CreateTexture2D(&d,nullptr,&single)) &&
               SUCCEEDED(g_dev->CreateShaderResourceView(single,nullptr,&srv));
    }
} faces[2];
void resize(){for(auto& f:faces)f.clear();}
void reset(){
    resize();for(auto& g:gpu)g.clear();
    release(cb);release(layout);release(vs);
}
bool create(int who){
    auto& g=gpu[who];auto& data=bundle(who);
    if(!data.loaded)return false;
    std::string shader(kShader3D);shader.resize(shader.find("float4 shade("));shader+=programs[who];
    if(!layout){
        release(vs);release(cb);
        auto b=compile(shader.c_str(),"cvs","vs_5_0");if(!b)return false;
        const D3D11_INPUT_ELEMENT_DESC il[]={
            {"POS",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"ATTR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,16,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"AUX",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,32,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"SMOOTHN",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,48,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"JOINT",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,64,D3D11_INPUT_PER_VERTEX_DATA,0}};
        bool ok=haoh::makeBuffer(D3D11_BIND_CONSTANT_BUFFER,nullptr,144,&cb) &&
          SUCCEEDED(g_dev->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&vs)) &&
          SUCCEEDED(g_dev->CreateInputLayout(il,5,b->GetBufferPointer(),b->GetBufferSize(),&layout));
        release(b);if(!ok)return false;
    }
    if(who==8){
        auto v=compile(shader.c_str(),"cvs","vs_5_0");if(!v)return false;
        bool made=SUCCEEDED(g_dev->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&g.customVS));
        release(v);if(!made)return false;
    }
    auto b=compile(shader.c_str(),"cps","ps_5_0");if(!b)return false;
    bool ok=SUCCEEDED(g_dev->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&g.ps));
    release(b);if(!ok)return false;
    D3D11_TEXTURE2D_DESC d{};
    d.Width=1024;d.Height=(doubleGuide(who))?2048:1024;d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
    d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.Usage=D3D11_USAGE_IMMUTABLE;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init{data.guide.data(),4096,0};
    ID3D11Texture2D* tex=nullptr;
    if(FAILED(g_dev->CreateTexture2D(&d,&init,&tex)))return false;
    ok=SUCCEEDED(g_dev->CreateShaderResourceView(tex,nullptr,&g.guide));release(tex);
    return ok && haoh::makeBuffer(D3D11_BIND_VERTEX_BUFFER,data.verts.data(),UINT(data.verts.size()*sizeof(Vertex)),&g.vb)
              && haoh::makeBuffer(D3D11_BIND_INDEX_BUFFER,data.indices.data(),UINT(data.indices.size()*4),&g.ib)
              && haoh::makeBuffer(D3D11_BIND_CONSTANT_BUFFER,data.reference,sizeof data.reference,&g.palette);
}
bool active=false;
const HdTri *links[2][7]{};
int slot(unsigned id){return id==0x13108c?0:id==0x130e2b?1:id==0x130e39?2:id==0x131413?3:id==0x13141a?4:id==0x13174d?5:(id==0x131746||id==0x13177e)?6:-1;}
float lift[2][3]{};
void clearCollar(int side){
    auto h=links[side][5], t=links[side][6];
    if(!h || !t || !gpu[8].ready)return;
    const auto& lib=bundle(8);
    auto chest=lib.find(t->palOffset);if(!chest)return;
    float head[12],body[12];memcpy(head,h->v,sizeof head);memcpy(body,t->v,sizeof body);
    auto smooth=[](float a){a=std::clamp(a,0.f,1.f);return a*a*(3.f-2.f*a);};
    float high=0;
    for(unsigned k:chest->collar){
        const auto* v=lib.verts[k].v;
        float local[3]={};
        for(int r=0;r<12;r+=4){
            float d=(body[r+3]-head[r+3])*32768.f;
            for(int c=0;c<3;++c)d+=body[r+c]*v[c];
            for(int c=0;c<3;++c)local[c]+=head[r+c]*d;
        }
        const float x=local[0],y=local[1],z=local[2];
        float w=smooth((x-4)/8)*smooth((28-x)/8)*smooth((12-(z<0?-z:z))/7)*smooth((y-3)/5);
        high=std::max(high,w*std::clamp(y-7.28f,0.f,3.f));
    }
    for(int j=0;j<3;++j)lift[side][j]=high*head[4*j+1]/32768.f;
}
bool begin(bool want,const HdTri* list,size_t count){
    memset(links,0,sizeof links);memset(lift,0,sizeof lift);
    for(auto& f:faces)f.valid=false;
    active=want;bool any=false;
    if(want)for(size_t i=0;i<count;i++){
        auto& t=list[i];if(t.texIndex!=0xff)continue;
        int who=actor(t);if(!who)continue;
        auto& g=gpu[who];
        if(!g.attempted){
            g.attempted=true;g.ready=create(who);
            fprintf(stderr,"[D3] actor %d GPU %s\n",who,g.ready?"ready":"failed, using original");
        }
        any|=g.ready;
        int j=slot(canonical(t.palOffset));if(j>=0)links[t.texPageSmall&1][j]=&t;
    }
    clearCollar(0);clearCollar(1);
    return any;
}
bool drawable(const HdTri& t){
    int who=actor(t);
    if(!who)return haoh::ready && haoh::active().find(t.palOffset).n;
    return active && gpu[who].ready && bundle(who).find(t.palOffset);
}
void draw(const HdTri& t,const HdTri* prev,bool shadow,haoh::Bindings& bindings){
    unsigned id=t.palOffset;
    int who=actor(t);
    if(!who){haoh::draw(t,prev,bindings);return;}
    auto& g=gpu[who];
    if(!active || !g.ready)return;
    auto mesh=bundle(who).find(id);
    if(!mesh || !mesh->n)return;
    int side=t.texPageSmall&1;
    float pose[36]{};memcpy(pose,t.v,21*sizeof(float));
    pose[22]=float(id&(id>=0x250000?65535u:4095u));
    if(who>=7)pose[22]=float(mesh->id&4095u);
    int link=id==0x131142?0:id==0x130e24?1:id==0x130e32?2:id==0x13141a?3:id==0x131421?4:id==0x13179a?5:-1;
    if(link>=0 && links[side][link]){
        memcpy(pose+24,links[side][link]->v,12*sizeof(float));pose[21]=1;
    }else if(id==0x130e24 || id==0x130e32)return;
    auto& f=faces[side];
    bool sogHead=mesh->id==0x13174d;
    if(who==8 && (sogHead || (id>=0x13179a && id<=0x1317af)) && links[side][5]){
        for(int j=0;j<3;++j){
            pose[4*j+3]+=lift[side][j];
            if(link==5)pose[27+4*j]+=lift[side][j];
        }
    }
    const bool capture=!shadow && (id==0x13108c || sogHead) && f.create();
    if(sogHead && capture)pose[23]=1.f;
    if(!shadow && id==0x13179a && f.valid)pose[23]=2.f;
    if(capture){
        const float zero[4]={};
        g_ctx->ClearRenderTargetView(f.target,zero);
        ID3D11RenderTargetView* targets[]={g_rtv_ms,celmask::srv?celmask::target:nullptr,f.target};
        g_ctx->OMSetRenderTargets(3,targets,g_dsv_ms);
    }
    g_ctx->UpdateSubresource(cb,0,nullptr,pose,0,0);
    if(bindings.actor!=who){
        bindings.actor=who;
        g_ctx->VSSetConstantBuffers(3,1,&cb);
        ID3D11Buffer* bufs[]={cb,g.palette};g_ctx->PSSetConstantBuffers(3,2,bufs);
        g_ctx->PSSetShaderResources(8,1,&g.guide);
        g_ctx->PSSetSamplers(6,1,&g_samp_linear);
        UINT stride=sizeof(Vertex),off=0;
        g_ctx->IASetInputLayout(layout);
        g_ctx->IASetVertexBuffers(0,1,&g.vb,&stride,&off);
        g_ctx->IASetIndexBuffer(g.ib,DXGI_FORMAT_R32_UINT,0);
        g_ctx->VSSetShader(g.customVS?g.customVS:vs,nullptr,0);g_ctx->PSSetShader(g.ps,nullptr,0);
    }
    const bool under=!shadow && (id==0x131142 || id==0x13179a) && f.valid;
    if(under)g_ctx->PSSetShaderResources(9,1,&f.srv);
    g_ctx->DrawIndexed(mesh->n,mesh->start,0);
    if(under){
        ID3D11ShaderResourceView* none=nullptr;
        g_ctx->PSSetShaderResources(9,1,&none);
    }
    if(capture){
        ID3D11RenderTargetView* pair[]={g_rtv_ms,celmask::target};
        g_ctx->OMSetRenderTargets(celmask::srv?2:1,pair,g_dsv_ms);
        if(g_rt_samples>1)g_ctx->ResolveSubresource(f.single,0,f.raw,0,DXGI_FORMAT_R8G8B8A8_UNORM);
        f.valid=true;
        // The depth test keeps the first pass and fills only the deferred forelock.
        if(sogHead){
            pose[23]=2.f;
            g_ctx->UpdateSubresource(cb,0,nullptr,pose,0,0);
            // Sogetsu's deferred forelock originally samples only the face
            // capture. Restore the guide for the next regular mesh.
            ID3D11ShaderResourceView* forelock[]={nullptr,f.srv};
            g_ctx->PSSetShaderResources(8,2,forelock);
            g_ctx->DrawIndexed(mesh->n,mesh->start,0);
            ID3D11ShaderResourceView* regular[]={g.guide,nullptr};
            g_ctx->PSSetShaderResources(8,2,regular);
        }
    }
}
void draw(const HdTri& t,const HdTri* prev,bool shadow){
    haoh::Bindings bindings;
    draw(t,prev,shadow,bindings);
    bindings.restore();
}
} // namespace cast
