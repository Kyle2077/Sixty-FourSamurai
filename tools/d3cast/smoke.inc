int main(int argc,char** argv){
    assert(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&g_dev,nullptr,&g_ctx)));
    assert(haoh_has_block(0x130bc3,0));
    haoh::beginFrame(true);
    assert(haoh::cel);
    std::vector<unsigned char> pixels(16*1024*1024);
    auto rom=fopen(argv[1],"rb");assert(rom && fread(pixels.data(),1048576,4,rom)==4);fclose(rom);
    D3D11_TEXTURE2D_DESC d{};
    d.Width=d.Height=1024;d.ArraySize=16;d.MipLevels=1;d.SampleDesc.Count=1;
    d.Format=DXGI_FORMAT_R8_UINT;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    std::string dog(argv[1]);dog.resize(dog.size()-strlen("002-tx01a.13"));dog+="002-tx04a.16";
    rom=fopen(dog.c_str(),"rb");assert(rom && fread(pixels.data()+12*1048576,1048576,3,rom)==3);fclose(rom);
    D3D11_SUBRESOURCE_DATA init[16]{};
    for(int i=0;i<16;++i)init[i]={pixels.data()+1048576*i,1024,0};
    assert(SUCCEEDED(g_dev->CreateTexture2D(&d,init,&g_tex_rom)));
    assert(SUCCEEDED(g_dev->CreateShaderResourceView(g_tex_rom,nullptr,&g_srv_rom)));
    d.Width=d.Height=256;d.ArraySize=1;d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    assert(SUCCEEDED(g_dev->CreateTexture2D(&d,nullptr,&g_tex_pal)));
    assert(SUCCEEDED(g_dev->CreateShaderResourceView(g_tex_pal,nullptr,&g_srv_pal)));
    g_ctx->PSSetShaderResources(0,1,&g_srv_rom);g_ctx->PSSetShaderResources(1,1,&g_srv_pal);
    d.BindFlags=D3D11_BIND_RENDER_TARGET;g_rt_samples=1;
    assert(SUCCEEDED(g_dev->CreateTexture2D(&d,nullptr,&g_rt_ms)));
    assert(SUCCEEDED(g_dev->CreateRenderTargetView(g_rt_ms,nullptr,&g_rtv_ms)));
    d.BindFlags=D3D11_BIND_DEPTH_STENCIL;d.Format=DXGI_FORMAT_D32_FLOAT;
    assert(SUCCEEDED(g_dev->CreateTexture2D(&d,nullptr,&g_ds_ms)));
    assert(SUCCEEDED(g_dev->CreateDepthStencilView(g_ds_ms,nullptr,&g_dsv_ms)));
    D3D11_RASTERIZER_DESC rd{};rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;rd.DepthClipEnable=TRUE;
    assert(SUCCEEDED(g_dev->CreateRasterizerState(&rd,&g_rs)));g_ctx->RSSetState(g_rs);
    D3D11_SAMPLER_DESC sd{};sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;sd.MaxLOD=D3D11_FLOAT32_MAX;
    assert(SUCCEEDED(g_dev->CreateSamplerState(&sd,&g_samp_linear)));
    D3D11_VIEWPORT vp{0,0,256,256,0,1};g_ctx->RSSetViewports(1,&vp);
    g_ctx->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    Consts c{};c.wide=1;c.out_w=c.out_h=256;
    assert(haoh::makeBuffer(D3D11_BIND_CONSTANT_BUFFER,&c,sizeof c,&g_cb));
    g_ctx->VSSetConstantBuffers(0,1,&g_cb);g_ctx->PSSetConstantBuffers(0,1,&g_cb);
    assert(celmask::ensure());
    for(int who=1;who<=10;who++){
        const unsigned fighter=cast::fighterID(who);
        assert(fighter==std::vector<unsigned>({0,1,2,3,4,5,9,10,7,6,8})[who]);
        auto& lib=cast::bundle(who);assert(lib.loaded);
        if(who==6){
            for(unsigned id:{0x131a80u,0x131a87u,0x131a8eu,0x131a95u,0x131a9cu,0x131b05u})
                assert(haoh_has_block(id,9)&&lib.find(id)==lib.find(0x131a17));
            assert(!haoh_has_block(0x131a81,9));
        }
        if(who>=7){
            for(auto id:{0x131d12u,0x131d51u,0x131debu,0x131793u,0x13181fu,0x131857u,0x1315fdu,0x131689u})
                if(cast::actor(id,fighter)==who)assert(haoh_has_block(id,fighter));
            assert(haoh_has_block(0x1318dc,fighter)==(who==10));
        }
        if(who==10){
            for(unsigned id=0x1318dc;id<=0x1319c3;id+=7)
                assert(haoh_has_block(id,8)&&!haoh_has_block(id,9));
            assert(!haoh_has_block(0x13197e,8)&&!haoh_has_block(0x1319ca,8));
            for(auto id:{0x13197du,0x1319a7u,0x1319bcu,0x1319c3u})
                assert(lib.find(id)==lib.find(0x131922));
        }
        std::vector<HdTri> v;
        for(int side=0;side<2;side++)for(auto m:lib.meshes){
            assert(haoh_has_block(m.id,fighter)&&!haoh_has_block(m.id,who%5+1));
            if(who==6)assert(!haoh_has_block(m.id,6));
            HdTri t{};t.texIndex=255;t.texPageSmall=side|(fighter<<8);t.palOffset=m.id;
            float pose[21]={0,0,1,side?.002f:-.002f,0,1,0,-.0005f,1,0,0,-.03125f,7,7,0,0,-1,-.002f,0,0,float(side*512)};
            memcpy(t.v,pose,sizeof pose);v.push_back(t);
        }
        std::vector<unsigned char> colors(256*256*4);
        for(int side=0;side<2;side++)for(int i=0;i<256;i++)for(int j=0;j<4;j++)colors[side*2048+4*i+j]=(unsigned char)(lib.reference[i][j]*255+.5f);
        g_ctx->UpdateSubresource(g_tex_pal,0,nullptr,colors.data(),1024,0);
        assert(cast::begin(true,v.data(),v.size()));
        float zero[4]{};g_ctx->ClearRenderTargetView(g_rtv_ms,zero);g_ctx->ClearDepthStencilView(g_dsv_ms,D3D11_CLEAR_DEPTH,1,0);
        celmask::bind();
        for(auto& t:v){assert(cast::drawable(t));cast::draw(t,nullptr,false);}
        celmask::finish();
        if(who==3||who==8)assert(cast::faces[0].valid&&cast::faces[1].valid);
        ID3D11Texture2D *read=nullptr;
        g_rt_ms->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        assert(SUCCEEDED(g_dev->CreateTexture2D(&d,nullptr,&read)));g_ctx->CopyResource(read,g_rt_ms);
        D3D11_MAPPED_SUBRESOURCE res{};assert(SUCCEEDED(g_ctx->Map(read,0,D3D11_MAP_READ,0,&res)));
        int cover[2]={};for(int y=0;y<256;y++)for(int x=0;x<256;x++)if(((unsigned char*)res.pData)[y*res.RowPitch+x*4+3])cover[x>=128]++;
        g_ctx->Unmap(read,0);release(read);
        printf("actor %d coverage %d %d\n",who,cover[0],cover[1]);assert(cover[0]>100&&cover[1]>100);
        cast::begin(false,v.data(),v.size());g_settings.haoh_d3=false;
        for(auto& t:v)assert(!cast::drawable(t)&&!haoh_has_block(t.palOffset,fighter));
        g_settings.haoh_d3=true;
    }
    for(unsigned id:{0x1315beu,0x1315c5u}){
        assert(haoh_has_block(id,7)&&haoh_has_block(id,6)&&!haoh_has_block(id,10));
        assert(cast::actor(id,7)==8&&cast::actor(id,6)==9);
    }
    assert(SUCCEEDED(g_dev->GetDeviceRemovedReason()));
    cast::reset();haoh::reset();celmask::reset();puts("D3 device and toggle OK");
}
