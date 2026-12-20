#pragma once
namespace dust_pass {
static ID3D11VertexShader* vs=nullptr;
static ID3D11PixelShader* ps=nullptr;
static ID3D11Buffer* cb=nullptr;
static ID3D11DepthStencilState* depth=nullptr;
static bool failed=false;
static void destroy(){release(vs);release(ps);release(cb);release(depth);failed=false;}
static const char* source=R"(
struct Puff {float4 pos,shape,params,tint;};
cbuffer C:register(b0){float4 view; Puff batch[576];};
struct V {
    float4 pos:SV_POSITION;
    float3 uv:TEXCOORD0;
    nointerpolation float4 params:TEXCOORD1;
    nointerpolation float4 tint:TEXCOORD2;
};
V vertex(uint index:SV_VertexID,uint id:SV_InstanceID){
    V o;Puff b=batch[id];
    float2 q=float2((index==1||index==4||index==5)?1:-1,(index==2||index==3||index==5)?1:-1);
    float2 t=q*float2(1,b.shape.z);
    float s,c;sincos(b.shape.w,s,c);
    t=float2(c*t.x-s*t.y,s*t.x+c*t.y);
    o.pos=float4((b.pos.xy+t*b.shape.xy)*float2(view.x,1),b.pos.z,1);
    o.uv=float3(q,t.y);o.params=b.params;o.tint=b.tint;
    return o;
}
float rnd(float2 p){
    float3 p3=frac(float3(p.xyx)*float3(.1031,.1030,.0973));
    p3+=dot(p3,p3.yzx+33.33);return frac((p3.x+p3.y)*p3.z);
}
float noise2(float2 p){
    float2 j=floor(p),f=frac(p);f=f*f*(3-2*f);
    return lerp(lerp(rnd(j),rnd(j+float2(1,0)),f.x),lerp(rnd(j+float2(0,1)),rnd(j+1),f.x),f.y);
}
float4 pixel(V o):SV_Target{
    float2 q=o.uv.xy;
    float r2=dot(q,q);
    if(r2>=1)discard;
    float4 d=o.params;
    float a=d.z;
    float3 color;
    if(o.tint.y>.5){
        color=lerp(float3(.235,.126,.045),float3(.965,.756,.424),o.tint.x*o.tint.x);
        if(o.tint.w>.5){
            float edge=max(abs(q.x)*.84+abs(q.y)*.42,abs(q.y)*.94+abs(q.x)*.18);
            float flake=noise2(q*3.1+d.y); color=lerp(float3(.31,.55,.83),float3(1,1,1),saturate(.75+q.y*.63+q.x*.22+.65*(flake-.5)));
            a*=1-smoothstep(.63,.95,edge+.42*(flake-.5));
        }else a*=1-smoothstep(.37,1,r2);
    }else{
        float2 p=2.45*q+float2(d.y,d.y*.47-d.x*.65);
        float n=noise2(p)*.51;
        p=mul(float2x2(1.64,-1.27,1.27,1.64),p)+d.x*.42;
        n+=noise2(p)*.28;
        p=mul(float2x2(1.64,-1.27,1.27,1.64),p);
        n+=noise2(p)*.145+noise2(p*2.3)*.065;
        float shape=1-smoothstep(.1,.95,sqrt(r2)+(.5-n)*.84);
        float ground=smoothstep(-.05,.18,d.w+o.uv.z);
        a*=shape*(1-smoothstep(.70,1,r2))*ground*saturate(1.6*n+.15);
        float light=saturate(.25+o.tint.x*.33+o.uv.z*.33+(n-.5)*.78);
        color=lerp(float3(.47,.286,.115),float3(1,.875,.602),light);
        color+=float3(.033,.029,.023)*o.tint.z;
        if(o.tint.w>.5){
            float crystals=noise2(q*27+d.y);
            float snowLight=saturate(-.37+light*1.51+.40*crystals+.22*o.uv.z);
            color=lerp(float3(.285,.525,.82),float3(1,1,1),snowLight);
            a*=saturate(.57+.84*crystals);
        }
    }
    return float4(color*a,a);
}
)";
static bool ensure(){
    if(failed)return false;
    if(depth)return true;
    failed=true;
    ID3DBlob* b=compile(source,"vertex","vs_5_0");if(!b)return false;
    HRESULT hr=g_dev->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&vs);release(b);if(FAILED(hr))return false;
    b=compile(source,"pixel","ps_5_0");if(!b)return false;
    hr=g_dev->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&ps);release(b);if(FAILED(hr))return false;
    static_assert(dust_frame::maxDots==576 && sizeof(dust_frame::Particle)==64);
    D3D11_BUFFER_DESC info={UINT(16+sizeof(dust_frame::list)),D3D11_USAGE_DYNAMIC,D3D11_BIND_CONSTANT_BUFFER,D3D11_CPU_ACCESS_WRITE,0,0};
    if(FAILED(g_dev->CreateBuffer(&info,nullptr,&cb)))return false;
    D3D11_DEPTH_STENCIL_DESC desc={};desc.DepthEnable=TRUE;
    desc.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;desc.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;
    if(FAILED(g_dev->CreateDepthStencilState(&desc,&depth)))return false;
    failed=false;return true;
}
static void draw(float wide,int rw,int rh){
    if(!ensure())return;
    D3D11_MAPPED_SUBRESOURCE m{};
    if(FAILED(g_ctx->Map(cb,0,D3D11_MAP_WRITE_DISCARD,0,&m)))return;
    float* v=(float*)m.pData;
    v[0]=1/wide;v[1]=v[2]=v[3]=0;
    memcpy(v+4,dust_frame::list,dust_frame::n*sizeof(dust_frame::Particle));g_ctx->Unmap(cb,0);
    D3D11_RECT rect{0,0,rw,rh};g_ctx->RSSetScissorRects(1,&rect);
    g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    g_ctx->IASetInputLayout(nullptr);
    g_ctx->OMSetDepthStencilState(depth,0);
    g_ctx->OMSetBlendState(g_bs_3dblend,nullptr,0xffffffff);
    g_ctx->VSSetShader(vs,nullptr,0);g_ctx->PSSetShader(ps,nullptr,0);
    g_ctx->VSSetConstantBuffers(0,1,&cb);
    g_ctx->DrawInstanced(6,dust_frame::n,0,0);
    g_ctx->VSSetConstantBuffers(0,1,&g_cb);
}
}
