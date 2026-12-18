// Load only the active stage material. Alpha and RGB encoding are stage-specific.
namespace oak {
struct Material {
const wchar_t* filename;
const char* magicTag;
UINT height;
ID3D11ShaderResourceView* srv=nullptr;
ID3D11SamplerState* sampler=nullptr;
bool tried=false;
void reset(){release(srv);release(sampler);tried=false;}
bool load(){
    const UINT w=4096,h=height;
    wchar_t path[32768];
    DWORD n=GetModuleFileNameW(nullptr,path,32768);
    if(!n || n>=32768)return false;
    std::wstring file(path,n);
    file.resize(file.find_last_of(L"\\/")+1);file+=filename;
    FILE* f=_wfopen(file.c_str(),L"rb");if(!f)return false;
    char magic[8];
    std::vector<unsigned char> rgba(w*h*4);
    bool valid=fread(magic,1,8,f)==8 && !memcmp(magic,magicTag,8) &&
        fread(rgba.data(),1,rgba.size(),f)==rgba.size() && fgetc(f)==EOF;
    fclose(f); if(!valid)return false;
    D3D11_TEXTURE2D_DESC d={};d.Width=w;d.Height=h;d.ArraySize=1;d.SampleDesc.Count=1;
    d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    d.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET;
    d.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
    ID3D11Texture2D* t=nullptr;
    if(FAILED(g_dev->CreateTexture2D(&d,nullptr,&t)))return false;
    g_ctx->UpdateSubresource(t,0,nullptr,rgba.data(),w*4,0);
    bool ok=SUCCEEDED(g_dev->CreateShaderResourceView(t,nullptr,&srv));
    release(t);if(!ok)return false;
    g_ctx->GenerateMips(srv);
    D3D11_SAMPLER_DESC s={};
    s.Filter=D3D11_FILTER_ANISOTROPIC;s.MaxAnisotropy=8;
    s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
    s.ComparisonFunc=D3D11_COMPARISON_NEVER;s.MaxLOD=D3D11_FLOAT32_MAX;
    if(FAILED(g_dev->CreateSamplerState(&s,&sampler))){release(srv);return false;}
    return true;
}
bool ensure(){
    if(!tried){tried=true;bool ok=load();
        fprintf(stderr,"[deck] %s\n",ok?(height==2048?"HD wood ready":magicTag[4]=='T'?"HD torii ready":"HD courtyard ready"):"material unavailable, native floor");}
    return srv && sampler;
}
};
Material bridge{L"bridge.wood","SS64OAK1",2048};
Material yard{L"firefly.ground","SS64YRD1",4096};
Material torii{L"torii.ground","SS64TOR1",4096};
void reset(){bridge.reset();yard.reset();torii.reset();}
}
