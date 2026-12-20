#pragma once
// A fixed world volume. The camera is used only for projection, soft
// focus and rejection. No integration or particle reset on camera turns.
namespace flurry {
static ID3D11VertexShader* vs=nullptr;
static ID3D11PixelShader* ps=nullptr;
static ID3D11Buffer* cb=nullptr;
static ID3D11DepthStencilState* depth=nullptr;
static bool tried=false;
static void destroy(){release(vs);release(ps);release(cb);release(depth);tried=false;}
struct Frame {
    float camera[16],center[4],lens[4],clip[4],weather[4];
};
static const char* source=R"ICE(
cbuffer C:register(b0){
    float4 ax,ay,az,origin,center,lens,clipZW,weather;
};
struct V {
    float4 pos:SV_POSITION;
    float2 uv:TEXCOORD0;
    nointerpolation float4 attr:TEXCOORD1;
};
uint mixbits(uint a){
    a^=a>>16;a*=0x7feb352du;a^=a>>15;a*=0x846ca68bu;return a^(a>>16);
}
float rnd(uint x){return (mixbits(x)&0xffffffu)/16777216.;}
float3 rotateStage(float3 p){return ax.xyz*p.x+ay.xyz*p.y+az.xyz*p.z;}
V vertex(uint corner:SV_VertexID,uint id:SV_InstanceID){
    V o=(V)0;
    o.pos=float4(0,0,-1,1);
    uint h=id*17u+11u;
    const float tau=6.2831853;
    float t=weather.x, gust=weather.z;
    float phase=tau*rnd(h+3),size=rnd(h+4);
    float speed=84+102*rnd(h+5)+29*size;
    float drift=.76+.46*rnd(h+6);
    float curl=phase+t*(.86+.86*rnd(h+7));
    float whirl=2.1*phase+t*(.54+.36*size);
    // The integral in weather.y gives all flakes a common gust with
    // continuous position and velocity. Local eddies differ by seed.
    float2 path=float2(19*t+.24*weather.y,53*t+weather.y)*drift;
    path+=float2(36*sin(whirl)+16*cos(curl),46*cos(whirl)+24*sin(curl));
    float2 xz=(frac(float2(rnd(h),rnd(h+1))+path/7400.)-.5)*7400.;
    float y=frac(rnd(h+2)-speed*t/2120.)*2120.;
    // A broad eddy travels through the air rather than following either rig.
    float wave=.0041*xz.y+.0026*xz.x-2.4*t;
    y+=smoothstep(0.,120.,y)*gust*(26*sin(wave)+10*sin(2*curl));
    float3 p=float3(xz.x,y,xz.y);
    float3 e=origin.xyz*32768.+rotateStage(p-center.xyz);
    float z=-e.z;
    if(z<92 || z>4100)return o;
    float2 proj=e.xy*lens.xy+e.z*lens.zw;
    if(abs(proj.x)>z*(clipZW.z+.15) || abs(proj.y)>z*1.16)return o;
    float focus=1-smoothstep(120.,710.,z);
    float farFog=1-smoothstep(1710.,4050.,z);
    float fade=smoothstep(92.,335.,z)*farFog*smoothstep(0.,43.,y);
    fade*=1-smoothstep(3200.,3690.,max(abs(xz.x),abs(xz.y)));
    fade*=1-smoothstep(1930.,2110.,y);
    float flutter=.7+.3*abs(sin(phase*3+t*(2.3+1.7*size)));
    float radius=(1.36+3.46*size*size)*flutter;
    radius=max(radius,.00086*z)*(1+.53*focus);
    radius=min(radius,.014*z);
    float alpha=(.71+.28*rnd(h+9))*(.83+.17*flutter)*fade;
    alpha*=1-.35*focus;
    // Directional exposure is driven by wind and gravity, not by
    // fighter or camera velocity. Small flakes remain mostly circular.
    float3 v=rotateStage(float3((19+weather.w*.24)*drift,-speed,(53+weather.w)*drift));
    float2 screenV=(v.xy+e.xy*v.z/z)*lens.xy;
    float2 along=normalize(screenV+float2(.001,0));
    float2 side=float2(-along.y,along.x);
    float stretch=min(2.48,1+length(screenV)*(.00064+.00163*gust)/radius);
    float2 q=float2((corner==1 || corner==4 || corner==5)?1:-1,(corner==2 || corner==3 || corner==5)?1:-1);
    float2 delta=(along*q.x*stretch+side*q.y)*radius*lens.xy;
    float w=z/32768.;
    float2 ndc=(proj+delta)/32768.;
    o.pos=float4(ndc.x/clipZW.z,ndc.y,(w*(1-clipZW.x)+clipZW.y)*.5,w);
    o.uv=q;
    o.attr=float4(alpha,focus,phase+t*(1+size),size);
    return o;
}
float4 pixel(V i):SV_Target{
    float2 q=i.uv;
    float r=length(q);
    if(r>=1)discard;
    float soft=i.attr.y;
    float a=atan2(q.y,q.x+.0001)+i.attr.z;
    float edge=r+(1-soft)*(.125*sin(6*a)+.075*sin(9*a))*r;
    float coverage=1-smoothstep(lerp(.54,.035,soft),1.,edge);
    float3 tint=lerp(float3(.72,.865,1),float3(1,1,1),saturate(1.16-r+.28*i.attr.w));
    float k=i.attr.x*coverage;
    return float4(tint*k,k);
}
)ICE";
static bool ready(){
    if(tried)return depth!=nullptr;
    tried=true;
    ID3DBlob* b=compile(source,"vertex","vs_5_0");if(!b)return false;
    HRESULT hr=g_dev->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&vs);
    release(b);if(FAILED(hr))return false;
    b=compile(source,"pixel","ps_5_0");if(!b)return false;
    hr=g_dev->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&ps);
    release(b);if(FAILED(hr))return false;
    D3D11_BUFFER_DESC desc={sizeof(Frame),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER,0,0,0};
    if(FAILED(g_dev->CreateBuffer(&desc,nullptr,&cb)))return false;
    D3D11_DEPTH_STENCIL_DESC d={};d.DepthEnable=TRUE;
    d.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;d.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;
    return SUCCEEDED(g_dev->CreateDepthStencilState(&d,&depth));
}
static void draw(float wide,int rw,int rh,bool village){
    if(!ready())return;
    const auto& f=snowbank::picture;
    Frame c{};
    memcpy(c.camera,f.cell[0].m,sizeof(c.camera));
    memcpy(c.center,f.center,sizeof(c.center));
    memcpy(c.lens,f.p,sizeof(c.lens));
    c.clip[0]=f.depth[0];c.clip[1]=f.depth[1];c.clip[2]=wide;
    // Smooth gusts, about two seconds each, separated by calm snowfall.
    float t=snowbank::weatherTicks/59.43f;
    constexpr float tau=6.2831853f,period=8.4f,duration=2.65f;
    float cycle=std::floor((t+.65f)/period);
    float u=std::min(1.f,(t+.65f-cycle*period)/duration);
    float strength=.5f-.5f*std::cos(tau*u);
    float peak=village?313.f:452.f;
    c.weather[0]=t;c.weather[1]=peak*duration*.5f*(cycle+u-std::sin(tau*u)/tau);
    c.weather[2]=strength;c.weather[3]=peak*strength;
    const UINT n=village?13300:21600;
    g_ctx->UpdateSubresource(cb,0,nullptr,&c,0,0);
    D3D11_RECT rect{0,0,rw,rh};g_ctx->RSSetScissorRects(1,&rect);
    g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    g_ctx->IASetInputLayout(nullptr);
    g_ctx->OMSetDepthStencilState(depth,0);
    g_ctx->OMSetBlendState(g_bs_3dblend,nullptr,0xffffffff);
    g_ctx->VSSetShader(vs,nullptr,0);g_ctx->PSSetShader(ps,nullptr,0);
    g_ctx->VSSetConstantBuffers(0,1,&cb);
    g_ctx->DrawInstanced(6,n,0,0);
    g_ctx->VSSetConstantBuffers(0,1,&g_cb);
    static const bool log=std::getenv("SS64_SUN_LOG")!=nullptr;
    if(log)fprintf(stderr,"[flurry] %u t=%.3f drift=%.3f gust=%.3f volume=%u\n",hw_frame_number(),t,c.weather[1],strength,n);
}
}
