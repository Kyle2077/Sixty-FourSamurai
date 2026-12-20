// Read the same G and A channels as the winter mesh once. Downsample by
// footprint area so that tiny gaps in frost cannot trigger a full plume.
bool snowbank::loadSamples(){
    static bool tried=false,ok=false;
    if(tried)return ok;
    tried=true;
    wchar_t path[32768];
    DWORD n=GetModuleFileNameW(nullptr,path,32768);
    if(!n || n>=32768)return false;
    std::wstring name(path,n);
    name.resize(name.find_last_of(L"\\/")+1);
    FILE* fp=_wfopen((name+L"snow.ground").c_str(),L"rb");
    if(!fp)return false;
    char tag[8];unsigned char rows[4][4096][4];
    ok=fread(tag,1,8,fp)==8 && !memcmp(tag,"SS64ICE1",8);
    for(int j=0;j<side && ok;++j){
        if(fread(rows,1,sizeof(rows),fp)!=sizeof(rows)){ok=false;break;}
        for(int i=0;i<side;++i){
            int cov=0,h=0;
            for(auto& row:rows)for(int k=4*i;k<4*i+4;++k){cov+=row[k][1];h+=row[k][3];}
            source[j*side+i]={(unsigned char)((cov+8)/16),(unsigned char)((h+8)/16)};
        }
    }
    ok=ok && fgetc(fp)==EOF;fclose(fp);return ok;
}
