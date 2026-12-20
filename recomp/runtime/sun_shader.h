R"SUN(
float3 lightSurface(float3 albedo,float3 normal,float material,float z,float oldLight){
    bool snow=scene==15, dusk=scene==10, night=scene==3, autumn=scene==2 && boardAxis.w!=3;
    bool fighter=material<1.5;
    bool green=dusk && roundIndex>=1, moon=night && roundIndex>=1;
    float3 key=snow?float3(1.08,1.12,1.14): dusk?float3(1.37,1.01,.65): night?float3(1.21,.96,.72):autumn?float3(1.21,1.03,.80):float3(1.13,1.065,.98);
    float3 shadeTint=snow?float3(.57,.74,.98):dusk?float3(.62,.48,.56):night?float3(.47,.60,.84):float3(.67,.72,.83);
    float3 atmosphere=snow?float3(.70,.84,1):dusk?float3(.99,.52,.21):night?float3(.18,.29,.47):autumn?float3(.88,.56,.31):float3(.62,.69,.79);
    if(green){
        key=float3(1.07,1.095,.84); shadeTint=float3(.45,.69,.64);atmosphere=float3(.12,.38,.27);
    }
    if(moon){
        key=float3(.81,.92,1.12);shadeTint=float3(.34,.42,.64);atmosphere=float3(.11,.18,.32);
    }
    float3 fallback=normalize(dusk?float3(.62,.74,.19):night?float3(-.82,.47,.37):float3(-.53,.76,.44));
    float3 L=normalize(lerp(fallback,nativeSun.xyz,saturate(nativeSun.w*52)*.34));
    if(zone.x>0){
        L=lamp.w>0?normalize(floorPlane.xyz):float3(0,1,0);
    }else if(!snow && lamp.w>0){
        // Retain some frontal fill so a low backlit key does not flatten faces.
        L=normalize(lamp.xyz+float3(0,0,.64)+nativeSun.xyz*.18);
    }
    float len2=dot(normal,normal);
    float3 N=len2>.00001 ? normal*rsqrt(max(.00001,len2)) : float3(0,.86,.51);
    if(N.z<-.02 && fighter) N=-N;
    float light=dot(N,L);
    float lum=dot(albedo,float3(.2126,.7152,.0722));
    float visible=smoothstep(.001,.09,lum);
    float3 c=albedo;
    if(fighter){
        float direct=.45*saturate(.5+.5*light)+.55*smoothstep(-.17,.48,light);
        float3 fill=shadeTint*(.91+.1*N.y);
        float3 gain=lerp(fill,key,direct);
        float bounce=saturate(-N.y);
        float3 sky=snow?float3(.58,.78,1):night?float3(.32,.49,.82):dusk?float3(.83,.39,.2):float3(.48,.55,.69);
        if(green)sky=float3(.24,.58,.42);
        if(moon)sky=float3(.29,.43,.72);
        float rim=pow(1-saturate(abs(N.z)),3)*saturate(.35+.64*N.y+N.x*(dusk?.68:-.58));
        if(zone.x>0)rim=pow(1-saturate(abs(N.z)),2.65)*saturate(dot(N,L));
        else if(!snow && lamp.w>0)rim=pow(1-saturate(abs(N.z)),2.65)*saturate(.26+dot(N.xy,normalize(lamp.xy))*.92);
        float spec=pow(saturate(dot(N,normalize(L+float3(0,0,1)))),21);
        c=albedo*gain+visible*(sky*bounce*bounce*(snow?.17:.068)+
            key*(rim*(dusk?.65:.38)+spec*.077+.12*saturate(oldLight/255)));
        if(moon)c*=.85;
        if(green)c*=.95;
        c+=visible*sky*.060*saturate(.3+N.y)*saturate(1-light);
    } else {
        float far=smoothstep(.038,.125,z);
        float ground=1-smoothstep(.033,.07,z);
        float sunlit=.43+.18*ground+.12*saturate(light)+.14*smoothstep(.14,.76,lum);
        if(night) sunlit=.27+.34*smoothstep(.11,.65,lum)+.32*saturate(albedo.r-albedo.b);
        float3 gain=lerp(shadeTint,key,sunlit);
        if(night && !moon)gain=lerp(gain,float3(1.36,1.10,.88),.62*saturate((albedo.r-albedo.b)*2.8));
        if(green)gain=lerp(float3(.61,.85,.77),float3(1.,1.03,.82),sunlit);
        if(moon)gain=lerp(float3(.42,.52,.69),float3(.78,.85,.97),sunlit);
        c=albedo*gain;
        c+=float3(.017,.024,.036)*visible*(1-smoothstep(.18,.45,lum));
        if(haze.w<=0 && zone.x==0 && zone.z==0)c=lerp(c,atmosphere,far*(snow?.16:dusk?.24:night?.21:.19)*visible);
    }
    float y=dot(c,float3(.2126,.7152,.0722));
    c=lerp(y.xxx,c,fighter?1.065:.96);
    float3 high=max(c-.82,0);
    return saturate(min(c,.82)+high/(1+high*3.3));
}
)SUN"
