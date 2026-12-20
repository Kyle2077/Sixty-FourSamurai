#pragma once
// Only the renderer owns these meshes. Native objects keep their original timers,
// random stream, transforms and lifetimes, including the opening to the cliff.
namespace garden {
static const bool logGarden=std::getenv("GARDEN_LOG")!=nullptr;
struct P {
    float x,y,z;
    P operator+(P b)const{return {x+b.x,y+b.y,z+b.z};}
    P operator-(P b)const{return {x-b.x,y-b.y,z-b.z};}
    P operator*(float k)const{return {x*k,y*k,z*k};}
    P unit()const{return *this*(1.f/sqrtf(.0001f+x*x+y*y+z*z));}
};
static P mix(P a,P b,float t){return a+(b-a)*t;}
static float sat(float t){return std::clamp(t,0.f,1.f);}

// Eight native poses. Each blade is cut into seven unequal toothed lobes.
// The narrow poses roll across the midrib and expose a darker reverse.
static void sky(std::vector<GpuVert>& out,int scroll,float wide){
    unsigned visible=0,extra=0;
    for(unsigned k=0;k<breeze::count;++k){
        const auto& l=breeze::leaves[k];
        const float seed=(l.seed%13)*2.39996f;
        for(int j=2;j>=0;--j){
            const float phase=seed+2.67f*j;
            const float drift=phase+l.y*.015f;
            const float scale=j?(.68f+.13f*cosf(phase)):1.f;
            // The hardware wraps X at +512. Bring a trailing companion back
            // toward its parent near that seam instead of popping mid-screen.
            const float seam=sat((512-l.x)/132);
            const float size=l.size*scale;
            const float dx=j?(j==1?1:-1)*(88+39*sinf(phase)+23*cosf(drift))*(j==2?seam:1):0;
            const float dy=j?(39*sinf(phase)+17*sinf(drift)):0;
            const float x=l.x+.5f*l.size+dx,y=l.y+.5f*l.size+dy;
            if(x+size<256-256*wide || x-size>256+256*wide || y+size<0 || y-size>448)continue;
            if(j)++extra;else ++visible;
            unsigned pose=(l.pose+(j==1?3:j==2?6:0))&7;
            constexpr float fold[]={.85f,.13f,.69f,1,.84f,.15f,.66f,1};
            const float spin=phase*.78f+.785398f*pose+.22f*sinf(drift);
            const float c=cosf(spin),s=sinf(spin),f=fold[pose];
            const float proximity=sat((size-6)*.065f);
            const float gold=.5f+.5f*cosf(phase*3);
            P hue=mix({.94f,.135f,.028f},{1.f,.405f,.035f},gold);
            hue=mix({.72f,.255f,.093f},hue,.4f+.6f*proximity);
            if(pose>=4)hue=mix(hue,{.72f,.094f,.033f},.58f);
            auto vertex=[&](float u,float v,float light){
                float a=u*f+.08f*(1-f)*v;
                P col=hue*light+P{.04f,.22f,.05f}*std::max(0.f,light-1);
                out.push_back({x+scroll+size*(a*c-v*s),(y+size*(a*s+v*c))*512/448,.99999f,1,
                    col.x,col.y,col.z,0,0,0,1,31});
            };
            for(int n=-3;n<=3;++n){
                float theta=.638f*n+.027f*sinf(n*7.f+seed);
                float sn=sinf(theta),cs=cosf(theta);
                float len=.57f-.024f*n*n+.02f*sinf(seed+n);
                for(int side:{-1,1}){
                    float light=(side==1?.87f:1.12f)+.08f*cosf(theta+phase);
                    auto v=[&](float t,float w,float luma){
                        vertex(len*(sn*t+cs*w*side),.10f+len*(-cs*t+sn*w*side),luma);
                    };
                    constexpr float edge[][2]={{.21f,.1f},{.54f,.195f},{.48f,.123f},
                        {.74f,.133f},{.68f,.077f},{1,0}};
                    for(int m=0;m<5;++m){
                        v(0,0,1.32f);v(edge[m][0],edge[m][1],light);
                        v(edge[m+1][0],edge[m+1][1],light+.10f);
                    }
                    v(0,0,1.6f);v(.07f,.02f,1.47f);v(.82f,0,light);
                }
            }
            vertex(-.014f,.08f,1.26f);vertex(.018f,.08f,1.2f);vertex(.04f,.48f,.64f);
        }
    }
    if(logGarden)fprintf(stderr,"[breeze] %u queued=%u visible=%u extra=%u scroll=%d\n",
        hw_frame_number(),breeze::count,visible,extra,scroll);
}

struct Edge {float x,z,h;};
struct Row {float base; Edge left,mid,right;};
// Local space of the four boundary segments and four short stretches behind them.
constexpr Row rows[]={
    {-139,{-400,-60,137},{0,59,175},{405,-60,318}},
    {-139,{-405,-50,314},{0,-86,223},{405,41,213}},
    {-86,{-405,41,216},{0,-50,82},{405,-1,89}},
    {-50,{-405,-31,88},{0,79,112},{400,-80,55}},
    {-60,{-314,-51,65},{1,56,110},{310,3,70}},
    {-150,{-400,-89,72},{0,-43,139},{405,106,310}},
    {-150,{-405,-103,310},{0,100,235},{405,100,263}},
    {-139,{-367,-79,262},{53,47,206},{413,55,169}},
    // Inverse of the winter rotation, keeping the original ground line.
    {-80,{359,-220,160},{309,3,150},{259,226,140}},
    {-80,{146,450,160},{106,175,150},{66,-100,140}}
};
struct Nursery {
    std::vector<GpuVert> v;
    std::vector<UINT> indices;
    bool spring=false,frost=false;
    unsigned seed=0;
    float cell=0;
    float rand01(){seed=seed*1664525u+1013904223u;return (seed>>8)/16777216.f;}
    UINT point(P p,P color,P normal,float rib=2){
        if(frost){
            p={-p.x,p.y,-p.z};
            normal={-normal.x,normal.y,-normal.z};
        }else if(spring){
            p={-p.z,p.y,p.x};
            normal={-normal.z,normal.y,normal.x};
        }
        v.push_back({p.x,p.y,p.z,cell,color.x,color.y,color.z,rib,normal.x,normal.y,normal.z,30});
        return UINT(v.size()-1);
    }
    void tri(UINT a,UINT b,UINT c){indices.insert(indices.end(),{a,b,c});}
    void branch(P a,P b,float radius){
        P normal={0,1,0},brown={.21f,.122f,.042f};
        UINT base=UINT(v.size());
        for(int k=0;k<3;++k){
            P d={cosf(2.0944f*k)*radius,0,sinf(2.0944f*k)*radius};
            point(a+d,brown*.58f,normal);point(b+d*.32f,brown,normal);
        }
        for(int k=0;k<6;k+=2){
            UINT i=base+k,j=base+(k+2)%6;
            tri(i,j,i+1);tri(i+1,j,j+1);
        }
    }
    void blade(P a,float angle,float lift,float length,P hue){
        P dir={cosf(angle),0,sinf(angle)},up={0,1,0};
        float twist=1.05f*(rand01()-.5f);
        P side=P{-dir.z,twist,dir.x}*(length*(.16f+.086f*rand01()));
        P n=(up+dir*(.16f-lift*.35f)).unit();
        P mid=a+(dir*.48f+up*(lift*.55f+.144f))*length;
        P tip=a+(dir+up*(lift-.24f))*length+side*twist;
        P bend=up*(length*.057f);
        UINT root=point(a,hue*.53f,n,0);
        UINT vein=point(mid+bend,hue*1.08f,n,0);
        UINT end=point(tip,hue*1.18f,n,0);
        for(int k:{-1,1}){
            P w=side*float(k);
            P nn=(n+dir*.23f+w*(1.8f/length)).unit();
            float light=k<0?.76f:.98f;
            UINT lo=point(mix(a,mid,.53f)+w*.76f,hue*(light*.82f),nn,.86f);
            UINT sideV=point(mid+w,hue*light,nn,1);
            UINT hi=point(mix(mid,tip,.45f)+w*.68f+up*(length*.037f),hue*(light*1.06f),nn,.75f);
            tri(root,lo,vein);tri(lo,sideV,vein);tri(vein,sideV,hi);tri(vein,hi,end);
        }
    }
    // Five gently cupped petals around a warm disk, facing out from the bush.
    void bloom(P bud,float angle,float radius){
        P out={cosf(angle),0,sinf(angle)},side={-out.z,0,out.x};
        float tilt=.35f+.66f*rand01();
        P n=out*cosf(tilt)+P{0,sinf(tilt),0};
        P up=P{0,cosf(tilt),0}-out*sinf(tilt);
        P center=bud+n*26.f;
        branch(bud,center,1.35f);
        P gold={1.f,.51f,.024f};
        P cream=mix({1.f,.77f,.055f},{1.f,.99f,.55f},rand01());
        UINT base=point(center,gold,n);
        float phase=rand01()*6.283f;
        for(int i=0;i<5;++i){
            float a=phase+1.256637f*i;
            P r=(side*cosf(a)+up*sinf(a))*radius;
            P w=(up*cosf(a)-side*sinf(a))*(radius*.37f);
            P rim=center+r*.68f+n*(radius*.15f);
            UINT l=point(rim-w,cream*.93f,n);
            UINT t=point(center+r+n*(radius*.23f),cream,n);
            UINT h=point(rim+w,cream,n);
            tri(base,l,t);tri(base,t,h);
        }
    }
    void grow(int section){
        cell=float(grove::hedgeCell(section));seed=217931u+section*71539u;
        Row row=rows[section];
        if(spring){
            if(section==2)row={-86,{-405,41,315},{0,-50,164},{405,0,316}};
            if(section==3)row={-50,{-405,-31,316},{0,79,194},{399,-79,114}};
            if(section==5)row={-150,{-400,-89,72},{0,-43,88},{405,106,250}};
            if(section==6)row={-150,{-405,-103,250},{0,100,175},{405,100,203}};
            if(section==7)row={-139,{-367,-79,202},{93,47,136},{413,55,119}};
        }
        float width=row.right.x-row.left.x;
        if(section>=8)width=hypotf(width,row.right.z-row.left.z);
        int count=int(width/49+.5f);
        for(int i=0;i<count;++i){
            float t=2*(i+.31f+.38f*rand01())/count;
            Edge a=t<1?row.left:row.mid,b=t<1?row.mid:row.right;
            t=t<1?t:t-1;
            float h=(a.h+(b.h-a.h)*t)*(.80f+.17f*rand01());
            P root={a.x+(b.x-a.x)*t,row.base-4,a.z+(b.z-a.z)*t+13*(rand01()-.5f)+(section<4?49.f:0.f)};
            P top=root+P{21*(rand01()-.5f),h*.82f,21*(rand01()-.5f)};
            branch(root,top,6);
            float crown=rand01();
            int sprays=int(8+h*.119f);
            for(int j=0;j<sprays;++j){
                float level=(j+rand01())/sprays,angle=j*2.39996f+5*crown;
                float radius=(.57f+.44f*rand01())*(30+.078f*h)*(1-.65f*level*level);
                P stem=mix(root,top,level*.89f);
                P bud=root+P{radius*cosf(angle),h*(.085f+.84f*level),radius*sinf(angle)};
                branch(stem,bud,2.2f);
                float gold=sat((.37f*crown+.53f*rand01()+.24f*level-.595f)*3.5f);
                P hue=mix({.225f,.36f,.088f},{.75f,.52f,.085f},gold);
                if(spring)hue=mix({.157f,.39f,.064f},{.46f,.68f,.115f},gold);
                if(frost){
                    // Shaded needles below, snow on exposed sprays near the crown.
                    float cover=sat((level+.28f*gold+.12f*crown-.57f)*2.9f);
                    hue=mix({.105f,.24f,.31f},{.86f,.96f,1.f},cover);
                }
                hue=hue*((.41f+.66f*level)*(.78f+.4f*rand01()));
                for(int k=0;k<9;++k){
                    P start=mix(stem,bud,.58f+.42f*k/8);
                    float len=(.66f+.52f*rand01())*std::min(32.f,15.f+h*.12f);
                    blade(start,angle+2.4f*k,-.44f+.92f*k/8+.49f*rand01(),len,hue*(.75f+.47f*rand01()));
                }
                if(spring && level>.18f && rand01()<.66f)
                    bloom(bud,angle,11.f+9.f*rand01());
            }
        }
    }
};
static ID3D11Buffer *vb=nullptr,*ib=nullptr,*springView=nullptr;
static UINT offsets[11]={},sections=0;
static bool tried=false,flowering=false,frozen=false;
static void clear(){release(vb);release(ib);release(springView);tried=false;}
static bool ready(bool spring,bool frost){
    if(tried && (flowering!=spring || frozen!=frost))clear();
    if(tried)return vb && ib;
    tried=true;flowering=spring;frozen=frost;
    if(spring || frost){
        D3D11_BUFFER_DESC desc={sizeof(grove::Frame),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER,0,0,0};
        if(FAILED(g_dev->CreateBuffer(&desc,nullptr,&springView)))return false;
    }
    Nursery mesh;
    mesh.spring=spring;mesh.frost=frost;
    sections=frost?10:8;
    for(UINT i=0;i<sections;++i){
        mesh.grow(i);
        offsets[i+1]=UINT(mesh.indices.size());
    }
    auto create=[](ID3D11Buffer** dst,UINT size,UINT bind,const void* data){
        D3D11_BUFFER_DESC desc={size,D3D11_USAGE_IMMUTABLE,bind,0,0,0};
        D3D11_SUBRESOURCE_DATA src={data,0,0};
        return SUCCEEDED(g_dev->CreateBuffer(&desc,&src,dst));
    };
    if(!create(&vb,UINT(mesh.v.size()*sizeof(GpuVert)),D3D11_BIND_VERTEX_BUFFER,mesh.v.data()) ||
       !create(&ib,UINT(mesh.indices.size()*sizeof(UINT)),D3D11_BIND_INDEX_BUFFER,mesh.indices.data()))return false;
    fprintf(stderr,"[garden] %u hedge meshes, %u triangles\n",sections,offsets[sections]/3);
    return true;
}
static void draw(UINT stride,UINT off,int rw,int rh){
    if(springView){
        g_ctx->UpdateSubresource(springView,0,nullptr,&grove::picture,0,0);
        D3D11_RECT clip{0,0,rw,rh};
        g_ctx->RSSetScissorRects(1,&clip);
    }
    g_ctx->VSSetConstantBuffers(1,1,springView?&springView:&fallen::cb);
    g_ctx->IASetVertexBuffers(0,1,&vb,&stride,&off);
    g_ctx->IASetIndexBuffer(ib,DXGI_FORMAT_R32_UINT,0);
    unsigned mask=0;
    // Adjacent visible sections share the index buffer and all render state.
    for(UINT i=0;i<sections;){
        UINT first=i;
        while(i<sections && grove::picture.cell[grove::hedgeCell(i)].m[15]>.5f){
            mask|=1u<<i;
            ++i;
        }
        if(first<i)g_ctx->DrawIndexed(offsets[i]-offsets[first],offsets[first],0);
        else ++i;
    }
    if(mask && logGarden)fprintf(stderr,"[hedge] %u mask=%02x\n",hw_frame_number(),mask);
    g_ctx->IASetVertexBuffers(0,1,&g_vb,&stride,&off);
    g_ctx->IASetIndexBuffer(nullptr,DXGI_FORMAT_R32_UINT,0);
    ID3D11Buffer* empty=nullptr;
    g_ctx->VSSetConstantBuffers(1,1,&empty);
}
}
