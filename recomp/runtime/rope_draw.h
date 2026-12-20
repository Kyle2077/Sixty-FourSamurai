#pragma once
// Indexed, static hemp laid along the original moving guardrail panels.
// Local coordinates use the plank scale. Centre and outer panels share the
// cable phase at the join. The two sides of the bridge mirror the lean.
namespace railing {
struct V {
    float x,y,z;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(float k)const{return {x*k,y*k,z*k};}
    float dot(V b)const{return x*b.x+y*b.y+z*b.z;}
    V cross(V b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    V unit()const{return (*this)*(1.f/sqrtf(.000001f+dot(*this)));}
};
constexpr float tau=6.2831853f;
static ID3D11Buffer *vb=nullptr,*ib=nullptr,*cb=nullptr;
static UINT offsets[21]{};
static bool tried=false;
static void clear(){release(vb);release(ib);release(cb);tried=false;}
struct Loom {
    std::vector<GpuVert> vertices;
    std::vector<UINT> indices;
    int slot;
    float signX,signZ,mid;
    V axis(V p)const{return {(p.z+.087f*p.y)*signX,p.y,p.x*signZ};}
    // Each strand follows a helix with a round section. Bent normals,
    // occlusion at the lay and yarn coordinates follow the same section.
    template<class Curve> void cable(Curve center,float length,float radius,float phase,float color,bool cord=false){
        int n=cord?1:3, sides=cord?5:6;
        float pitch=radius*6.6f;
        int count=std::max(5,int(ceilf(length/(cord?7.f:pitch/(slot>=8?8.f:radius>9?12.f:10.f)))));
        for(int k=0;k<n;k++){
            const UINT start=UINT(vertices.size());
            for(int j=0;j<=count;j++){
                float t=float(j)/count;
                V p=center(t);
                V tangent=(center(t+.0008f)-center(t-.0008f)).unit();
                V front={0,0,1};
                V u=tangent.cross(front).unit();
                V v=u.cross(tangent);
                float ang=cord?0:phase+tau*(t*length/pitch+k/3.f);
                V normal=u*cosf(ang)+v*sinf(ang);
                V turn=v*cosf(ang)-u*sinf(ang);
                V binormal=cord?turn:(turn-tangent*.46f).unit();
                float bulge=1.f+.024f*sinf(3.3f*ang+slot+1.6f*t);
                float r=radius*(cord?1.f:.558f)*bulge;
                V strand=cord?p:p+normal*(radius*.515f);
                for(int a=0;a<=sides;a++){
                    float arc=float(a)/sides;
                    V N=normal*cosf(tau*arc)+binormal*sinf(tau*arc);
                    V xyz=axis(strand+N*r-V{mid,0,0});
                    V norm=axis(N).unit();
                    float ao=cord?.96f:.39f+.61f*sqrtf(std::max(0.f,.32f+.68f*cosf(tau*arc)));
                    float hue=color*(1.f-.047f*k)*(.96f+.06f*sinf(phase*2+t*length*.035f+k));
                    vertices.push_back({xyz.x,xyz.y,xyz.z,float(slot),arc,t*length/radius,ao,hue,
                                        norm.x,norm.y,norm.z,33.f,slot>=8?2u:1u,0,0,0});
                    if(j && a){
                        UINT b=start+(j-1)*(sides+1)+a-1, c=b+sides+1;
                        indices.insert(indices.end(),{b,b+1,c,c,b+1,c+1});
                    }
                }
            }
        }
    }
    static float top(float x){return 114.f+.000003f*x*x-2.f*sinf(.019635f*x)*sinf(.019635f*x);}
    static float lift(float x){float t=std::max(0.f,(x-615)/985);return 10.f+63.f*t*t;}
    void lash(float x,float y,float radius,float width,int turns,float tilt,float dye){
        // Closed turns with a slight crossing bias and a tucked return end.
        auto wrap=[=](float t)->V{
            float a=t*tau*turns;
            float b=radius+.65f*sinf(3*a);
            return {x+width*(t-.5f)+tilt*cosf(a),y+b*cosf(a),b*sinf(a)};
        };
        cable(wrap,radius*tau*turns,width/(2.f*turns)*1.08f,1,dye,true);
    }
    void extension(int panel){
        // Beyond the level fighting deck the side profiles change three
        // times. Work in each native cell's tilted coordinate system.
        int s=panel/4-2;
        signZ=panel&1?-1.f:1.f;
        mid=0;
        const float endS[]={-350,-300,-350},endT[]={350,300,300};
        const float railS[]={-47,-58,-138},railT[]={-7,14,-6};
        const float highS[]={27,93,91},highT[]={144,242,334};
        float start=endS[s],finish=endT[s],len=finish-start;
        float lowA=railS[s],lowB=railT[s];
        float highA=highS[s],highB=highT[s];
        auto y=[=](float x){return lowA+(lowB-lowA)*(x-start)/len;};
        cable([=](float t){float x=start-6+(len+12)*t;return V{x,y(x),2.f};},len+12,11.4f,.4f,1.f);
        cable([=](float t){float x=start-6+(len+12)*t;
             return V{x,highA+(highB-highA)*(x-start)/len-11*t*(1-t),-9};},
             len+12,11.1f,.7f,1.06f);
        for(int j=0;j<2;j++){
            float x=start+(j+.19f)*len*.5f,h=y(x);
            cable([=](float t){return V{x,h-260*t,0};},260,7.8f,.72f,.92f);
            for(int d:{-1,1}){
                float w=219.f;
                cable([=](float t){return V{x+d*(6+w*t),h-6-1.11f*w*t,8.f*d};},w*1.494f,7.1f,.4f,.93f);
            }
            lash(x,h,14.5f,32.f,4,5,1.04f);
            lash(x+3,h,17.f,7,1,-11,.86f);
        }
    }
    void section(int panel){
        slot=panel;
        signX=(panel&2)?-1.f:1.f;
        if(panel>=8){extension(panel);return;}
        signZ=(((panel&1)!=0)^((panel&6)==4))?-1.f:1.f;
        mid=panel>=4?1200:400;
        float lo=mid-404,hi=mid+404;
        cable([=](float t){float x=lo+(hi-lo)*t;return V{x,top(x),2.f};},
              hi-lo,11.4f,tau*lo/(11.4f*6.6f),1.f);
        // Rising suspension cable emerges from the handrail at a seized eye.
        if(panel>=4){
            const float splice=856.f;
            cable([=](float t){float x=splice+(hi-splice)*t;return V{x,top(x)+lift(x),-9.f};},
                  hi-splice,11.1f,.67f,1.06f);
            lash(859,top(859)+5,20,41,5,8,.76f);
            lash(871,top(871)+6,22.3f,11,1,-10,.98f);
            lash(1590,top(1590)+lift(1590),15.f,33,4,4,.92f);
        }
        for(int j=0;j<6;j++){
            float x=j==0?17.f:j==5?1587.f:j*320.f;
            float y=top(x);
            if(x<lo || x>hi)continue;
            float dz=3.4f*sinf(j*5.1f);
            cable([=](float t){return V{x+1.8f*sinf(t*3.14159f),y-237.f*t,dz};},
                 237,7.8f,.96f*j,.92f);
            for(int d:{-1,1}){
                if((j==0 && d==-1)||(j==5 && d==1))continue;
                float run=(j==0||j==5)?204.f:219.f;
                cable([=](float t){return V{x+float(d)*(7+run*t),y-4-226*t-3.f*sinf(3.14159f*t),d*8.f};},
                      sqrtf(run*run+226*226),7.1f,.5f*j+d*.23f,.93f);
            }
            // A small shoulder knot plus a short multi-turn jute binding.
            lash(x,y,14.2f,j==0?23.f:33.f,j==0?3:4,4.f,1.06f);
            lash(x+2,y,17.f,7.f,1,-11.f,.83f);
            auto bind=[=](float t){float a=t*tau*3;return V{x+11*cosf(a),y-14-16*t,11*sinf(a)};};
            cable(bind,208,2.9f,1,.88f,true);
        }
    }
};
static bool ready(){
    if(tried)return vb && ib && cb;
    tried=true;
    Loom mesh;
    for(int i=0;i<20;++i){
        mesh.section(i);
        offsets[i+1]=UINT(mesh.indices.size());
    }
    auto make=[](ID3D11Buffer** dst,UINT bytes,UINT type,const void* src){
        D3D11_BUFFER_DESC d={};d.BindFlags=type;d.ByteWidth=bytes;
        d.Usage=src?D3D11_USAGE_IMMUTABLE:D3D11_USAGE_DEFAULT;
        D3D11_SUBRESOURCE_DATA data={src,0,0};
        return SUCCEEDED(g_dev->CreateBuffer(&d,src?&data:nullptr,dst));
    };
    if(!make(&cb,sizeof(grove::Frame),D3D11_BIND_CONSTANT_BUFFER,nullptr) ||
       !make(&vb,UINT(mesh.vertices.size()*sizeof(GpuVert)),D3D11_BIND_VERTEX_BUFFER,mesh.vertices.data()) ||
       !make(&ib,UINT(mesh.indices.size()*sizeof(UINT)),D3D11_BIND_INDEX_BUFFER,mesh.indices.data()))return false;
    fprintf(stderr,"[rope] %u vertices %u faces\n",UINT(mesh.vertices.size()),offsets[20]/3);
    return true;
}
static void draw(unsigned mask,UINT stride,UINT off,int rw,int rh){
    D3D11_RECT clip{0,0,rw,rh};
    g_ctx->RSSetScissorRects(1,&clip);
    g_ctx->UpdateSubresource(cb,0,nullptr,&hemp::picture,0,0);
    g_ctx->VSSetConstantBuffers(1,1,&cb);
    g_ctx->IASetVertexBuffers(0,1,&vb,&stride,&off);
    g_ctx->IASetIndexBuffer(ib,DXGI_FORMAT_R32_UINT,0);
    for(int i=0;i<20;i++)if(mask&(1u<<i))
        g_ctx->DrawIndexed(offsets[i+1]-offsets[i],offsets[i],0);
    g_ctx->IASetVertexBuffers(0,1,&g_vb,&stride,&off);
    g_ctx->IASetIndexBuffer(nullptr,DXGI_FORMAT_R32_UINT,0);
    ID3D11Buffer* empty=nullptr;g_ctx->VSSetConstantBuffers(1,1,&empty);
}
}
