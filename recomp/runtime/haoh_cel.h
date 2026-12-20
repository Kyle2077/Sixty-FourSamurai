// D3 surface colors and brush strokes in the local coordinates of the HD rig.
R"D3(
float wave(float x){return abs(frac(x+.5)-.5)*2.;}
float3 celColor(HOut input,float3 c,float3 E,out float4 mask){
 int m=int(input.mat),k=int(bank.z);
 float3 local=input.local;
 float u=input.uv.x,t=input.uv.y,X=local.x,Y=local.y,Z=abs(local.z);
 float oblique=saturate((abs(rowX.x)-.32)/.48);
 bool tx=m==0||m==7||m==8;
 int id=tx?int(texel(0,false,int(u),int(t))):0;
 bool clothLight=(m==7||m==8)&&id>0&&id<32;
 bool moon=scene==3&&roundIndex>=1, green=scene==10&&roundIndex>=1;
 bool dusk=(scene==10&&!green)||(scene==3&&!moon),night=moon;
 float3 L=normalize(dusk?float3(.62,.74,.19):night?float3(-.82,.47,.37):float3(-.53,.76,.44));
 if(scene>0 && lamp.w>0)L=normalize(lamp.xyz+float3(0,0,.64)+nativeSun.xyz*.18);
 if(scene>0 && zone.x>0)L=normalize(lamp.w>0?floorPlane.xyz:float3(0,1,0));
 float3 bright=night?float3(.68,.78,.98):dusk?float3(1.125,.93,.74):float3(1.04,1.,.97);
 float3 dark=night?float3(.36,.45,.68):dusk?float3(.65,.49,.56):float3(.63,.62,.71);
 if(green){bright=float3(.93,1.,.82);dark=float3(.45,.69,.64);}
 if(scene==15){bright=float3(.97,1.,1.05);dark=float3(.57,.74,.98);}
 float z=dot(E,L);
 bool head=k==0xbc3,hair=m==21,hand=m==16||m==17||m==20;
 // The same texel can be a white, yellow, red or black gi. Classify the
 // palette slot before resolving the dye, so yellow never becomes skin.
 bool red=m==2||m==13||m==15||((m==0||k==0xc02||k==0xbed)&&id>=64&&id<96);
 bool skin=hand||m==9||((m==0||m==7)&&id>=176)||(head&&c.r>c.b*1.66&&c.r>.285&&c.g>c.r*.37);
 bool pants=m==10||m==11||m==22;
 bool white=clothLight || (!tx && c.g>.49&&c.r<c.b*1.46&&m!=18&&m!=19);
 bool steel=(k==0xbd8||k==0xc64)&&m==8;
 float3 D=c;
 float matGroup=0.;
 float3 lo=float3(.048,.032,.069),mid=float3(.105,.075,.12),hi=float3(.20,.15,.19);
 float h=.26,b=-.29;
 float accent=0.;
 if(hair||(head&&c.r<.14&&Y>22.)){
  matGroup=1.;
  lo=float3(.043,.026,.063);mid=float3(.092,.059,.108);hi=float3(.145,.094,.135);
  float gl=dot(E,normalize(float3(L.xy,.86)));
  float phase=length(float3(X+8.,(Y-112.)*.73,Z*.55));
  if(k==0xca3)phase=length(float2(X-16.,(Y-120.)*.56));
  float band=abs(phase-47.+3.*sin(Y*.23+X*.095)+1.85*sin(X*.64+Y*.38));
  if(head)band=abs(Y-37.-.21*X+1.1*sin(X*1.44+Z));
  h=.35;b=-.18;
  if((band<3.+5.*gl&&gl>.32)||(gl>.88&&E.y>.27)){
    hi=float3(.293,.22,.295);mid=float3(.224,.155,.225);
    if(band<2.4&&gl>.62)hi+=.095;
  }
 }else if(red){
  matGroup=2.;
  lo=float3(.27,.03,.095);mid=float3(.59,.045,.13);hi=float3(.775,.071,.142);
  if(m==0){z+=clamp((max(c.r,c.b)-.5)*1.8,-.45,.1);accent=1.-smoothstep(.24,.35,max(c.r,c.b));}
  if(z>.82&&E.y>.3)hi+=float3(.15,.116,.053);
 }else if(skin){
  matGroup=3.;
  lo=float3(.54,.222,.18);mid=float3(.804,.408,.262);hi=float3(1.,.759,.548);
  if(head){
    z=dot(normalize(lerp(E,float3(.19,.27,1.),.52)),L);
    z+=clamp((c.r-.79)*1.28,-.64,.18);
    h=.08;b=-.35;
    if(c.r<.59)accent=1.-smoothstep(.36,.6,c.r);
  }else{
    z+=clamp((c.r-.85)*1.25,-.58,.08);
    b=-.34;h=.18;
    if(hand){h=.09;z+=clamp((c.r-.83)*1.9,-.55,.22);}
    if(m==9&&z>.865&&E.y>.45)hi+=float3(.01,.10,.12);
  }
 }else if(steel){
  matGroup=4.;
  lo=float3(.21,.25,.34);mid=float3(.51,.62,.71);hi=float3(.91,.96,1.);
  z+=(c.g-.57)*1.7;
  if(c.g>.85)z=1.;
 }else if(white){
  matGroup=5.;
  lo=float3(.392,.322,.412);mid=float3(.704,.645,.695);hi=float3(1.,.969,.912);
  h=.305;b=-.31;z+=clamp((c.g-.86)*.9,-.29,.11);
 }else if(m==18||m==19||k==0xc10||k==0xc09){
  matGroup=6.;lo=c*.48;mid=c*.82;hi=c*1.24;
  if(m==19){hi=float3(1.,.81,.30);mid=float3(.82,.433,.09);}
 }else{
  matGroup=7.;hi=float3(.196,.155,.194);mid=float3(.104,.076,.121);
  if(head){hi=mid;mid=lo;}
 }
 D=z<h?(z<b?lo:mid):hi;
 D=lerp(D,float3(.13,.033,.046),accent*.83);
 if(head&&Y<32.&&c.r<.33)D=c*float3(.65,.54,.69);
 if(head&&Y<32.&&c.b>c.r*.84&&c.b>.32)D=lerp(c,float3(1,1,1),.38);
 // D3. Head-local pen strokes on the unmodified low-poly head.
 if(head && X>1. && Y>-10.5 && Y<42. && Z<13.){
  float u=local.z, a=abs(u),y=Y, sgn=sign(u);
  float dir=dusk?-1.:1., side=u*dir;
  bool locks=(y>34.8 && c.r<.32)||(a>10.52&&y>23.3&&c.r<.29);
  if(!locks && (X>9.2||a<10.87||y<22.+.47*(X-5.))){
   float3 ink=float3(.081,.038,.067), sepia=float3(.287,.093,.094), rust=float3(.571,.235,.158);
   float3 lit=float3(1.,.76,.542), pen=float3(.839,.484,.302), gleam=float3(1.,.908,.745);
   matGroup=3.;z=1.;h=.15;
   // Temples, cheek plane, jaw, under the fringe.
   float cheek=8.68-.32*max(0.,23.4-y)+.48*abs(y-23.4)+.32*max(0.,19.-y);
   bool shade=side>cheek || (side>7.5&&y>31.+.46*(10.-a)) || (a>10.98 && side>0.);
   D=shade?pen:lit;
   float edge=37.15+.26*a+2.2*abs(frac(.18*u+.26)-.5)-1.47*max(0.,a-7.5);
   if(y>edge)D=pen;
   if(y>edge+1.58)D=rust;
   if(y>24.0&&y<26.1&&side>4.67&&side<10.2&&y<25.75&&y>25.75-.47*(side-4.67))D=pen;
   float jaw=10.37+.77*max(a-2.35,0.)+.33*max(a-7.,0.);
   float border=jaw-max(0.,8.3-X)*.32;
   float depth=min(max(0.,(y-6.7)*.92),max(0.,(X-5.35)*.98));
   if(y<border)D=lit;
   if(y<border&&X>8.&&y<9.8-.61*(X-8.))D=pen;
   if(y<border&&y>border-depth)D=pen;
   if(y<border-.63&&y>border-depth*.8)D=rust;
   if(X<6.8&&y>jaw&&y<23.8-.65*(X-4.)&&side>0.&&y>16.5+.87*(X-4.))D=lit;

   if(X>7.8&&a>2.25&&a<10.6&&abs(y-jaw)<.15*sin(.378*(a-2.25)))D=sepia;

   // Keep the brow sharp above level lids.
   float f=(a-1.13)/9.85,F=clamp(f,0.,1.);
   float lift=.065*sgn;
   float stroke=28.98+4.13*F+.19*sin(3.14*F)+lift*F;
   float bw=2.1*pow(max(0.,sin(3.141593*pow(F,.83))),.62)+.16;
   if(a>.79&&a<10.46&&y<stroke+.52&&y>27.28+.12*a-.52*sin(.31*a))D=pen;
   if(a>1.31&&a<9.3&&y<stroke+.06&&y>28.25+.207*a)D=rust;
   if(f>0.&&f<1.&&y>stroke-.24&&y<stroke+bw)D=ink;
   if(a>6.3&&a<11.1&&abs(y-stroke-.91-.145*(a-6.3))<.81*(11.1-a)/4.8)D=ink;
   if(a>5.25&&a<10.3&&abs(y-stroke-1.32-.12*(a-5.25))<.61*(10.3-a)/5.05)D=ink;
   if(a>1.4&&a<4.5&&abs(y-stroke-.57*(4.5-a))<.25*sin((a-1.4)*1.013))D=ink;
   if(a>.76&&a<2.9&&abs(y-28.46-1.83*(a-.76))<.16*(2.9-a))D=sepia;
   if(a>1.98&&a<4.5&&abs(y-29.88-1.47*(a-1.98))<.086*(4.5-a))D=sepia;
   // Eyes are cut into the brow shadow. Keep the upper iris hidden.
   float t=(a-2.03)/7.69,T=clamp(t,0.,1.);
   float rise=.38+.025*sgn;
   float top=28.60+rise*T+.21*sin(3.141593*T)-.37*pow(1.-T,6.);
   // Three short edges per eye. The bottom plane drops toward the temple.
   float low=26.88-.43*T-.14*oblique;
   float bot=max(low,max(28.23-10.55*T,28.60+rise-11.58*(1.-T)));
   if(t>0.&&t<1.){
    if(y>bot&&y<top){
     D=y>top-.44?float3(.824,.726,.69):float3(1.,.982,.90);
     float2 pupil=float2(u-(5.24+.98*oblique)*sgn,y-27.96-.025*sgn-.05*oblique);
     float rr=length(pupil*float2(1.05,1.))/(1.+.127*oblique);
     if(rr<1.48)D=ink;
     if(rr<1.24&&pupil.y<.03)D=float3(.39,.173,.079);
     if(rr<1.03&&pupil.y<-.56)D=float3(.69,.35,.122);
     if(rr<.887)D=ink;
     if(length(pupil+float2(lerp(.57,.42*sgn,oblique),-.055))<.217+.085*oblique)D=float3(1,1,1);
    }
    if(y>top-.17&&y<top+.25+.19*T)D=ink;
    float thickness=lerp(.110,.211,smoothstep(0.,.22,bot-low));
    if(abs(y-bot)<thickness)D=lerp(ink,sepia,.32);
    if(T>.22&&T<.68&&abs(y-low+.54)<.074*sin(6.829*(T-.22)))D=sepia;
    if(t>.42&&t<.99&&abs(y-top-.95)<.113*sin((t-.42)*5.51))D=sepia;
   }
   if(a>9.12&&a<10.84&&abs(y-(28.67+rise+.10*(a-9.72)))<.31*(10.84-a))D=ink;

   // Broken bridge, tip and nostrils.
   if(y>18.0&&y<29.0){
    float ny=clamp((y-19.)/9.,0.,1.);
    float nx=.21+.88*ny;
    if(side>nx&&side<2.49-1.28*ny+max(0.,ny-.7)*3.06&&y>18.69+side*.28)D=pen;
    if(abs(side-nx)<.12*max(0.,1.-abs(y-26.2)*.338))D=rust;
    if(abs(side+.61)<.30*(1.-abs(y-22.94)/3.12))D=gleam;
    if(y>18.81+.26*side&&y<20.45-.26*side&&side>-.48&&side<1.99)D=rust;
    if(side>-.58&&side<1.83&&abs(y-19.18-.16*side)<.138*(1.-.19*side))D=sepia;
    if(side<-1.24&&side>-2.61&&abs(y-(19.61-.07*side))<.172*sin((-side-1.24)*2.29))D=sepia;
    if(side>1.72&&side<2.98&&abs(y-(19.69+.12*side))<.18*sin((side-1.72)*2.49))D=sepia;
   }
   // Closed lips. A level central stroke fades at the corners.
   if(y>12.&&y<18.&&a<6.45){
    float q=a/5.50;
    float lip=15.68-.065*sin(4.14*q)-.31*pow(q,4.3);
    float w=.059+.178*pow(max(0.,1.-q*q),.68);
    if(q<1.&&y<lip&&y>lip-.46*(1.-q*q))D=pen;
    if(q<1.&&abs(y-lip)<w)D=ink;
    if(a>4.5&&a<6.05&&abs(y-15.42+.26*(a-5.4))<.117*sin(2.026*(a-4.5)))D=sepia;
    if(a<2.94&&abs(y-14.07+.014*a*a)<.25*(1.-a/2.94))D=rust;
    if(a<1.76&&abs(y-14.55)<.109*(1.-a/1.76))D=gleam;
   }
  }
 }
 if(m==9&&local.z>4.&&X<4.){
  float t=(Y+31.)/16.;
  float crease=X+5.0-5.8*t*t-1.3*t;
  if(t>-.33&&t<.90&&abs(crease)<.51*(1.-abs(t)))D*=.51;
  if(t>-.32&&t<.71&&crease<-.2&&crease>-1.82+2.75*t*t)D*=float3(.9,.67,.55);
 }
 if(m==0&&red){
   float f=Y*.141+.017*X+.0022*Z*Z;
   if(wave(f)>.889)D*=float3(.7,.49,.54);
 }
 if(m==20&&local.z>-.5&&Y<-6.&&Y>-11.){
   if(wave((X-3.-.38*Y)/6.)>.905)D*=.8;
 }
 if(steel&&c.r>c.g*1.24)D=c*1.29;
 if(k==0xba0&&m==8&&c.g<c.r*.45)D=c*1.45;

 // Draw in the local coordinates of the head, above the lapels.
 if(head && Y<17. && Y>-6. && Z>3. && X>-6.){
  float t=clamp((16.7-Y)/15.9,0.,1.);
  float lift=max(0.,sin(3.14159*t));
  float path=X-(1.97-3.23*t-.27*lift);
  if(path<0.&&path>-1.04*lift&&Z>8.0)D*=float3(.91,.765,.674);
  if(abs(path)<.304*pow(lift,.76)&&Z>8.0)D=lerp(D,float3(.28,.094,.067),.86);
  float inner=clamp((10.2-Y)/13.6,0.,1.);
  float w=max(0.,sin(3.14159*inner));
  float edge=X-(7.92-1.34*inner-.37*w);
  if(edge>0.&&edge<.99*w)D*=float3(.93,.784,.703);
  if(abs(edge)<.184*w)D=lerp(D,float3(.29,.107,.088),.72);
 }
 if(k==0xba7 && skin && X>8. && Z<23. && Y>25. && Y<77.){
  float3 stroke=float3(.262,.084,.084);
  float3 shadow=float3(.90,.727,.643);
  // Clavicles open out from the notch below the neck.
  float a=clamp((Z-1.45)/18.,0.,1.);
  float rise=sin(3.14159*a);
  float h=Y-(60.3+4.41*a+1.49*rise+.19*max(0.,Z-15.));
  if(h>-.2&&h<1.12*rise&&a>0.&&a<1.)D*=shadow;
  if(abs(h)<.222*pow(max(0.,rise),.69))D=lerp(D,stroke,.77);
  if(Z<2.8 && abs(Y-56.7-.49*Z)<.30*(1.-Z/2.8))D=lerp(D,stroke,.76);
  // Sternal groove and lower pectoral sweep.
  float cy=clamp((Y-38.45)/18.0,0.,1.);
  float w=sin(3.14159*cy);
  float s=local.z+.1-.33*sin(4.1*cy);
  if(s>-.42*w&&s<1.1*w)D*=shadow;
  if(abs(s)<.325*w)D=lerp(D,stroke,.86);
  float f=clamp((Z-.16)/18.,0.,1.);
  float t=sin(3.14159*f);
  float fold=Y-(38.9-1.40*sin(3.14159*min(1.,f*1.04))+.68*f-1.52*min(1.,Z/4.6));
  if(fold<.06&&fold>-2.27*t)D*=shadow;
  if(abs(fold)<.34*pow(max(0.,t),.7))D=lerp(D,stroke,.94);
 }
 // Torso-local coordinates. Shape the shadow with the two ridges visible below the gi.
 if(k==0xba7 && skin && X>17. && Y<37. && Y>0. && Z<17.){
  float a=Z, side=sign(local.z);
  float dir=dusk?-side:side;
  float f=clamp((a-.16)/18.,0.,1.);
  float rim=38.9-1.40*sin(3.14159*min(1.,f*1.04))+.68*f-1.52*min(1.,a/4.6);
  float edge=rim-Y;
  if(edge>.52){
   float3 col=hi;
   float pec=33.6-4.8*smoothstep(-.26,10.9,a)+.25*side*smoothstep(0.,3.,a);
   if(Y>pec)col=mid;
   if(edge<2.48*max(0.,sin(3.14159*f)))col=lerp(mid,lo,.78);
   float flank=12.78-.155*(32.-Y)-dir*1.41+1.03*sin(.635*(Y-21.)+.46*dir);
   if(a>flank&&edge>3.)col=mid;
   float3 pen=float3(.388,.133,.083);
   for(int i=0;i<2;i++){
    float b=i==0?22.36:12.24;
    float span=(i==0?12.9:10.6)+side*.53;
    float x=a-.09*side;
    float u=clamp((x-.52)/span,0.,1.);
    float curve=b-4.88*(1.-pow(1.-u,2.94))+.83*u+side*(.20-.52*u);
    float d=Y-curve;
    float sweep=pow(max(0.,sin(u*3.141593)),.78);
    if(d<.03&&d>-(1.28+.41*dir)*sweep)col=mid;
    float l=clamp((u-.013)/(.82+.09*dir),0.,1.);
    if(abs(d)<(.18+.03*dir)*pow(max(0.,sin(3.14159*l)),.7))col=lerp(col,pen,.90);
    float j=clamp((Y-b+1.65)/6.33,0.,1.);
    float t=max(0.,sin(j*3.14159));
    float dx=x-(.47+.59*j*j+.35*(1.-j)*(1.-j));
    if(dx<0.&&dx>-(.44+.13*dir)*t)col=mid;
    if(abs(dx)<.189*t)col=lerp(col,pen,.92);
    if(x<.68&&Y<b+.14&&Y>b-1.16+1.51*x)col=lerp(col,mid,.77);
   }
   D=lerp(D,col,smoothstep(.55,1.0,edge));
   z=lerp(z,.48,smoothstep(.55,1.0,edge));
  }
 }
 // Deltoid insertion, evaluated per arm on the original local surface.
 if(m==9 && (k==0xbae||k==0xbca)){
  float lateral=(k==0xbae?local.z:-local.z);
  float t=clamp((lateral+6.2)/23.1,0.,1.);
  float groove=Y-(-8.1-8.56*t+1.8*sin(3.14159*t));
  float weight=smoothstep(1.5,8.,X)*max(0.,sin(3.14159*t));
  float height=weight*(1.54+3.35*t);
  if(groove<height*.31&&groove>-height){
   if(z>=h)D=lerp(D,mid,min(.78,1.03*weight));
   else D*=lerp(float3(1,1,1),float3(.784,.63,.57),weight*.91);
  }
  float flick=max(0.,sin(clamp((t-.165)/.58,0.,1.)*3.14159))*weight;
  if(abs(groove)<.266*flick)D=lerp(D,float3(.296,.116,.088),flick*.83);
 }
 // Preserve alternate costume dyes and the live palette during hit flashes.
 float3 dye=swatch(5),bandDye=swatch(67);
 if(matGroup==2. && (bandDye.g>bandDye.r*.42 || bandDye.b>bandDye.r*.42))
   D=bandDye*(z<h?(z<b?.47:.81):1.34);
 if((matGroup==5.||matGroup==7.) && !head && !hair){
   if(pants && min(dye.r,min(dye.g,dye.b))<.62){
     float3 trim=swatch(53);
     bool fabricSide=dot(c-dye,c-dye)<dot(c-trim,c-trim);
     D=(fabricSide?dye:trim)*(z<h?(z<b?.48:.74):1.12);
     matGroup=fabricSide?5.:7.;
   }else{
   bool paper=clothLight || matGroup==5.;
   float3 fabric=paper?dye:swatch(53);
   if((paper && (min(fabric.r,min(fabric.g,fabric.b))<.62)) ||
      (!paper && max(fabric.r,max(fabric.g,fabric.b))>.32))
     D=fabric*(z<h?(z<b?.46:.70):1.09);
   }
 }
 D*=lerp(lerp(float3(1,1,1),dark,.36),bright,step(h,z));
 if(night)D*=float3(.80,.865,.945);
 if((hair||red||skin||white)&&E.z<.18&&dot(E.xy,L.xy)>.51)D=lerp(D,bright,.30);
 float3 tone=swatch(176);
 if(tone.b>tone.r*1.12 || tone.g>tone.r*1.13 || min(tone.g,tone.b)>.89)
    D=lerp(D,c,.84);
 // Wrapped eye distance, material family and part id, premultiplied by MSAA coverage.
 mask=float4(frac(input.eyeDepth*64.),matGroup/10.,float(k&255)/255.,1.);
 return saturate(D);
}
)D3"
