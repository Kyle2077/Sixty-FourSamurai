#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <string>
#include <stdexcept>
#include <chrono>
#include "jet.h"
#include "material.h"
#include "backdrop.h"
using namespace std;
static void check(HRESULT r){
    if(FAILED(r)){char msg[128];snprintf(msg,sizeof msg,"Direct3D error %08lX",r); throw runtime_error(msg);}
}
template<class T>struct Obj{
    T* p=nullptr;
    ~Obj(){if(p)p->Release();}
    T* operator->(){return p;}
    void clear(){if(p)p->Release();p=nullptr;}
};
struct Renderer{
    int width=960,height=720;
    Obj<ID3D11Device> dev;
    Obj<ID3D11DeviceContext> ctx;
    Obj<IDXGISwapChain> swap;
    Obj<ID3D11Texture2D> target,staging,depth,color;
    Obj<ID3D11RenderTargetView> rtv;
    Obj<ID3D11DepthStencilView> dsv;
    Obj<ID3D11VertexShader> vs,bgvs;
    Obj<ID3D11PixelShader> ps,bgps;
    Obj<ID3D11Buffer> vertices,constants;
    Obj<ID3D11InputLayout> layout;
    Obj<ID3D11RasterizerState> rs;
    Obj<ID3D11BlendState> blend;
    jet::Mesh mesh;
    static constexpr size_t capacity=120000;
    UINT samples=1;
    bool fixedCamera=false;
    static constexpr DXGI_FORMAT fmt=DXGI_FORMAT_B8G8R8A8_UNORM;
    void shaders(bool stage){
        string code=jet::material;if(stage)code+=backdrop;
        for(int pixel=0;pixel<2;pixel++){
            Obj<ID3DBlob> blob,err;
            HRESULT hr=D3DCompile(code.data(),code.size(),nullptr,nullptr,nullptr,
              stage?(pixel?"stagePS":"stageVS"):(pixel?"waterPS":"waterVS"),
              pixel?"ps_5_0":"vs_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&blob.p,&err.p);
            if(FAILED(hr)&&err.p)throw runtime_error(static_cast<char*>(err->GetBufferPointer()));
            check(hr);
            auto ptr=blob->GetBufferPointer();auto size=blob->GetBufferSize();
            if(pixel)check(dev->CreatePixelShader(ptr,size,nullptr,stage?&bgps.p:&ps.p));
            else{
                check(dev->CreateVertexShader(ptr,size,nullptr,stage?&bgvs.p:&vs.p));
                if(!stage){
                    D3D11_INPUT_ELEMENT_DESC fields[]={
                        {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
                        {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
                        {"TEXCOORD",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0},
                        {"TEXCOORD",1,DXGI_FORMAT_R32_FLOAT,0,40,D3D11_INPUT_PER_VERTEX_DATA,0}};
                    check(dev->CreateInputLayout(fields,4,ptr,size,&layout.p));
                }
            }
        }
    }
    void resize(int w,int h){
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        rtv.clear();dsv.clear();depth.clear();color.clear();target.clear();staging.clear();
        width=w;height=h;
        D3D11_TEXTURE2D_DESC td={};td.Width=w;td.Height=h;td.MipLevels=td.ArraySize=td.SampleDesc.Count=1;
        td.Format=fmt;td.BindFlags=D3D11_BIND_RENDER_TARGET;
        if(swap.p){
            check(swap->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0));
            check(swap->GetBuffer(0,IID_ID3D11Texture2D,(void**)&target.p));
        }else{
            check(dev->CreateTexture2D(&td,nullptr,&target.p));
            auto rd=td;rd.BindFlags=0;rd.Usage=D3D11_USAGE_STAGING;rd.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
            check(dev->CreateTexture2D(&rd,nullptr,&staging.p));
        }
        td.SampleDesc.Count=samples;
        if(samples>1)check(dev->CreateTexture2D(&td,nullptr,&color.p));
        check(dev->CreateRenderTargetView(samples>1?color.p:target.p,nullptr,&rtv.p));
        td.Format=DXGI_FORMAT_D32_FLOAT;td.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        check(dev->CreateTexture2D(&td,nullptr,&depth.p));
        check(dev->CreateDepthStencilView(depth.p,nullptr,&dsv.p));
    }
    void init(HWND hwnd){
        DXGI_SWAP_CHAIN_DESC sd={};sd.BufferCount=2;sd.BufferDesc.Format=fmt;
        sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sd.OutputWindow=hwnd;sd.Windowed=TRUE;
        sd.SampleDesc.Count=1;sd.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
        D3D_FEATURE_LEVEL level=D3D_FEATURE_LEVEL_11_0;
        check(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,&level,1,D3D11_SDK_VERSION,
              hwnd?&sd:nullptr,hwnd?&swap.p:nullptr,&dev.p,nullptr,&ctx.p));
        UINT q=0,d=0;
        dev->CheckMultisampleQualityLevels(fmt,4,&q);dev->CheckMultisampleQualityLevels(DXGI_FORMAT_D32_FLOAT,4,&d);
        if(q&&d)samples=4;
        mesh.list.reserve(capacity);
        shaders(false);shaders(true);resize(width,height);
        D3D11_BUFFER_DESC buf={};buf.BindFlags=D3D11_BIND_VERTEX_BUFFER;
        buf.ByteWidth=sizeof(jet::Vertex)*capacity;buf.Usage=D3D11_USAGE_DYNAMIC;buf.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        check(dev->CreateBuffer(&buf,nullptr,&vertices.p));
        buf.ByteWidth=64;buf.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        check(dev->CreateBuffer(&buf,nullptr,&constants.p));
        D3D11_RASTERIZER_DESC rd={};rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;
        rd.DepthClipEnable=TRUE;rd.MultisampleEnable=samples>1;check(dev->CreateRasterizerState(&rd,&rs.p));
        D3D11_BLEND_DESC bd={};auto &b=bd.RenderTarget[0];b.BlendEnable=TRUE;b.RenderTargetWriteMask=15;
        b.SrcBlend=b.SrcBlendAlpha=D3D11_BLEND_ONE;b.DestBlend=b.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;
        b.BlendOp=b.BlendOpAlpha=D3D11_BLEND_OP_ADD;check(dev->CreateBlendState(&bd,&blend.p));
    }
    void write(ID3D11Buffer* buf,const void* p,size_t n){
        D3D11_MAPPED_SUBRESOURCE m;
        check(ctx->Map(buf,0,D3D11_MAP_WRITE_DISCARD,0,&m));memcpy(m.pData,p,n);ctx->Unmap(buf,0);
    }
    void render(float t,float angle,float heightScale){
        mesh.emit(t,heightScale,{sinf(angle),.24f,cosf(angle)});
        float aspect=float(width)/height,fit=min(1.f,aspect/.94f);
        float framing=fixedCamera?1.56f:max(1.f,heightScale);
        struct CB{jet::V r;float time;jet::V s;float aspect;jet::V eye;float scale;jet::V center;float h;};
        CB cb={mesh.right,t,mesh.sky,aspect,mesh.eye,1.45f*fit/framing,{0,.485f*framing,0},heightScale};
        write(constants.p,&cb,sizeof(cb));
        ctx->OMSetRenderTargets(1,&rtv.p,dsv.p);ctx->ClearDepthStencilView(dsv.p,D3D11_CLEAR_DEPTH,1,0);
        ctx->RSSetState(rs.p);D3D11_VIEWPORT vp{0,0,float(width),float(height),0,1};ctx->RSSetViewports(1,&vp);
        ctx->VSSetConstantBuffers(0,1,&constants.p);ctx->PSSetConstantBuffers(0,1,&constants.p);
        ctx->OMSetBlendState(blend.p,nullptr,~0u);ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->IASetInputLayout(nullptr);
        ctx->VSSetShader(bgvs.p,nullptr,0);ctx->PSSetShader(bgps.p,nullptr,0);ctx->Draw(3,0);
        if(!mesh.list.empty()){
            if(mesh.list.size()>capacity)throw runtime_error("Water mesh overflow");
            write(vertices.p,mesh.list.data(),sizeof(jet::Vertex)*mesh.list.size());
            UINT stride=sizeof(jet::Vertex),zero=0;
            ctx->IASetInputLayout(layout.p);ctx->IASetVertexBuffers(0,1,&vertices.p,&stride,&zero);
            ctx->VSSetShader(vs.p,nullptr,0);ctx->PSSetShader(ps.p,nullptr,0);
            ctx->Draw((UINT)mesh.list.size(),0);
        }
        if(samples>1)ctx->ResolveSubresource(target.p,0,color.p,0,fmt);
        if(swap.p)check(swap->Present(1,0));
    }
    void save(FILE* f){
        ctx->CopyResource(staging.p,target.p);
        D3D11_MAPPED_SUBRESOURCE m;
        check(ctx->Map(staging.p,0,D3D11_MAP_READ,0,&m));
        for(int i=0;i<height;i++)if(fwrite((char*)m.pData+i*m.RowPitch,4,width,f)!=(size_t)width)throw runtime_error("Write failed");
        ctx->Unmap(staging.p,0);
    }
};

float phase=0,angle=0,heightScale=1,rate=1;
bool paused=false,locked=false;
void title(HWND w){
    wchar_t text[256];
    swprintf(text,256,L"水柱  /  %ls  /  %.0f%%    空格 暂停   ← → 逐帧   ↑ ↓ 高度   S 慢放   A D 视角   F %ls   R 重播",paused?L"暂停":rate<1?L"慢放":L"常速",heightScale*100.f,locked?L"自动构图":L"固定镜头");
    SetWindowTextW(w,text);
}
LRESULT CALLBACK events(HWND w,UINT m,WPARAM k,LPARAM l){
    if(m==WM_DESTROY){PostQuitMessage(0);return 0;}
    if(m==WM_KEYDOWN){
        switch(k){
            case VK_ESCAPE:DestroyWindow(w);return 0;
            case VK_SPACE:if(!(l&(1<<30)))paused=!paused;break;
            case VK_RIGHT:case VK_LEFT:paused=true;phase=clamp(phase+(k==VK_RIGHT?1:-1)/60.f,0.f,1.24f);break;
            case VK_UP:case VK_DOWN:heightScale=clamp(heightScale+(k==VK_UP?.1f:-.1f),.5f,1.6f);break;
            case 'A':case 'D':angle+=(k=='A'?-.12f:.12f);break;
            case 'S':if(!(l&(1<<30)))rate=rate==1?.25f:1;break;
            case 'R':phase=0;paused=false;break;
            case 'F':if(!(l&(1<<30)))locked=!locked;break;
            case '0':angle=0;heightScale=1;locked=false;break;
        }
        title(w);return 0;
    }
    return DefWindowProcW(w,m,k,l);
}
int WINAPI WinMain(HINSTANCE h,HINSTANCE,LPSTR cmd,int){
    bool exportMode=strncmp(cmd,"--export",8)==0;
    bool smoke=strcmp(cmd,"--smoke")==0;
    try{
        Renderer r;
        if(exportMode){
            r.init(nullptr);r.fixedCamera=strstr(cmd,"--export-fixed")!=nullptr;
            FILE* f=fopen("jet.bgra","wb");if(!f)throw runtime_error("Cannot open jet.bgra");
            float t=0,yaw=0,scale=1;
            while(scanf("%f%f%f",&t,&yaw,&scale)==3){
                r.render(t,yaw,scale);r.save(f);
            }
            fclose(f);return 0;
        }
        SetProcessDPIAware();
        WNDCLASSW wc={};wc.lpfnWndProc=events;wc.hInstance=h;wc.lpszClassName=L"WaterJetDX11";
        wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);
        int size=min(780,int(GetSystemMetrics(SM_CYSCREEN)*.78f));
        RECT rect={0,0,size*4/3,size};AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,FALSE);
        HWND w=CreateWindowW(wc.lpszClassName,L"",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,
          rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,h,nullptr);
        if(!w)throw runtime_error("Window initialization failed");
        r.init(w);title(w);
        if(smoke){
            const int keys[]={VK_SPACE,VK_UP,'F','D',VK_RIGHT,'S'};
            for(int key:keys)SendMessageW(w,WM_KEYDOWN,key,0);
            if(!paused||!locked||angle==0||phase<=0||rate==1||heightScale<=1)return 2;
            r.resize(800,600);r.fixedCamera=locked;r.render(.31f,angle,heightScale);
            for(int i=0;i<76;i++){
                r.render(i/60.f,.06f*i,i%2?.5f:1.6f);
                for(auto const &v:r.mesh.list)
                    if(!isfinite(v.p.x+v.p.y+v.p.z+v.n.x+v.n.y+v.n.z+v.opacity+v.foam))return 4;
            }
            SendMessageW(w,WM_KEYDOWN,'0',0);SendMessageW(w,WM_KEYDOWN,'R',0);
            if(paused||locked||phase||angle||heightScale!=1)return 3;
            DestroyWindow(w);return 0;
        }
        ShowWindow(w,SW_SHOW);
        auto then=chrono::steady_clock::now();
        while(true){
            MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){if(m.message==WM_QUIT)return 0;TranslateMessage(&m);DispatchMessageW(&m);}
            auto now=chrono::steady_clock::now();
            float dt=chrono::duration<float>(now-then).count();then=now;
            GetClientRect(w,&rect);if(IsIconic(w)||!rect.right||!rect.bottom){Sleep(80);continue;}
            if(r.width!=rect.right||r.height!=rect.bottom)r.resize(rect.right,rect.bottom);
            if(!paused)phase=fmodf(phase+min(.05f,dt)*rate,1.25f);
            r.fixedCamera=locked;r.render(phase,angle,heightScale);
            if(paused)Sleep(18);
        }
    }catch(const exception& e){
        if(exportMode||smoke){FILE* f=fopen("water-error.txt","w");if(f){fputs(e.what(),f);fclose(f);}}
        else MessageBoxA(nullptr,e.what(),"Water Jet",MB_OK|MB_ICONERROR);
        return 1;
    }
}
