 // Same view-dependent clearance as in the approved portrait and combat poses.
 if(block==0x74d && vert.p.w==2. && p.x>18.){
    float angle=degrees(atan2(-Zr.z,Zr.x));
    float3 t=(angle+float3(-87.,74.,25.))/float3(16.,20.,17.);
    eye+=rotateA(float3(smoothstep(0.,10.,39.-p.y)*dot(exp(-t*t),float3(5.6,13.1,-1.88)),0.,0.));
 }
 if(block==0x79a && Bank.y>0){
    float angle=degrees(atan2(-Zh.z,Zh.x));
    float3 t=(angle+float3(72.,91.,-90.))/float3(20.,13.,13.);
    float3 gains=exp(-t*t)*float3(17.,6.,6.);
    float y=dot(eye-B,float3(Xh.y,Yh.y,Zh.y));
    float push=(gains.x+gains.y)*(.87-.20*saturate(-p.y/76.))+gains.z;
    eye+=rotateB(float3(smoothstep(0.,20.,51.-y)*push,0.,0.));
 }
