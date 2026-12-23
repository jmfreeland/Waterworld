// The mesh is projected onto the interface with air, using its own depth at
// each vertex. A compressed map gives most texels to the nearest few metres.
Texture2D<float4> gelMap:register(t10);
float2 jellyMap(float2 q){
    float2 u=abs(q)/1.65;
    return .26*sign(q)*log(u+sqrt(1+u*u));
}
struct GelVertex {
    float4 pos:SV_Position;
    centroid float3 N:NORMAL;
    float3 V:TEXCOORD0;
    centroid float4 data:TEXCOORD1; // angular or transverse coordinate, length, tint, light
    nointerpolation float part:TEXCOORD2;
};
GelVertex jelly(uint id:SV_VertexID,uint instance:SV_InstanceID){
    GelVertex o=(GelVertex)0;
    o.pos=float4(0,0,-1,1);
    uint member=instance/25,cellIndex=instance%25;
    float2 cellID=float2(cellIndex%5,cellIndex/5)-2+floor(eye.xz/24+.5);
    float2 key=cellID+float2(1.27,3.81);
    float seed=hash(key),a=hash(key+9.2),b=hash(key+4.1),c=hash(key+21.3);
    float2 center=cellID*24,position,dir;
    float phase,scale,light,deepLayer;
    float turn=seed*tau+time*(.026+.012*b);
    float2 axis=heading(turn);
    phase=time*(1.76+a*.58)+tau*c;
    position=center+float2(6,-2)+9*axis+float2(sin(.12*time+b*17),cos(.14*time+a*9))*.92;
    // One resident jelly drifts across the first low pass.
    if(all(cellID==0))position=float2(JELLY_X(time),JELLY_Z(time));
    dir=normalize(rightOf(axis)+heading(.16*time+c)*.35);
    if(all(cellID==0))dir=normalize(float2(.7*cos(time*.115),.5*cos(time*.084))+.08);
    scale=.90+.56*b;
    light=.63+.27*sin(phase-.4)+.15*mid;
    deepLayer=seed>.70&&any(cellID!=0)?1:0;
    // Smaller medusae ride the same current at different depths.
    if(member!=0){
        float drift=time*.097+tau*seed;
        float side=member==1?1:-1;
        position+=float2(side*(3.8+.9*cos(drift)),side*(-2.5+.83*sin(drift)));
        dir=normalize(dir+side*.66*heading(drift));
        phase+=member*2.23+sin(drift);
        light=(.48+.22*sin(phase-.4)+.10*mid);
        scale*=member==1?.63:.81;
        deepLayer=member==1?0:1;
        seed=frac(seed+.38*member);
    }

    float dist=length(position-eye.xz);
    if(dist>=30)return o;
    float depth=scale*.76+.14+.74*deepLayer+.085*sin(phase*.56);
    float3 axis3=normalize(float3(dir.x,.59+.30*sin(.41*time+seed*tau),dir.y));
    float3 lateral=float3(-dir.y,0,dir.x);
    float3 vertical=cross(lateral,axis3);
    float pulse=sin(phase);
    float width=.465-.064*pulse;
    float height=.41+.081*pulse;
    uint quad=id/6;
    uint corner=id%6;
    float u=(corner==1||corner>=4)?1:0;
    float v=(corner==2||corner==3||corner==5)?1:0;
    float3 local;
    float2 uv;
    if(quad<BELL_ROWS*BELL_COLS){
        // A pulsating, scalloped cap with a slightly inturned skirt.
        float angle=tau*(quad%BELL_COLS+u)/BELL_COLS;
        float t=(quad/BELL_COLS+v)/BELL_ROWS;
        float theta=t*(1.83+.14*pulse);
        float3 radial=lateral*cos(angle)+vertical*sin(angle);
        float ripple=cos(12*angle+.27*sin(phase));
        float radius=width*sin(theta)*(1+.028*ripple*t);
        float axial=height*cos(theta)+.032*ripple*t*t*t+.018*sin(4*angle+phase)*t;
        local=radial*radius+axis3*axial;
        o.N=normalize(axis3*width*cos(theta)+radial*height*sin(theta));
        uv=float2(angle,t);
    }else{
        uint k=quad-BELL_ROWS*BELL_COLS;
        uint strand=k/ARM_STEPS;
        float t=(k%ARM_STEPS+v)/ARM_STEPS;
        bool arm=strand<4;
        float angle=arm?strand*pi*.5:(strand-4)*tau/(ARM_COUNT-4);
        float len=arm?1.16:1.28+.95*frac(strand*.618+.37);
        float s=t*len;
        float sway=3.9*s-phase+angle;
        angle+=arm?1.9*s+.36*sin(sway):.19*sin(sway);
        float3 radial=lateral*cos(angle)+vertical*sin(angle);
        float reach=arm?.12+.068*sin(6*s-phase):width*(.88-.53*t);
        float shift=arm?.07:-.12;
        local=axis3*(shift-s*(.87+.09*sin(phase-s)))+radial*reach;
        local+=lateral*t*(.23*sin(4*s-phase)+.12*sin(7*s-.71*phase+angle));
        local+=vertical*t*(.15*cos(sway)-.35*s);
        // Frilled oral arms spiral inside the outer ring of fine filaments.
        float halfWidth=arm?.065+.023*sin(32*s+angle-phase):.013+.003*cos(angle*3);
        float3 across=arm?normalize(radial+.53*sin(24*s-phase)*cross(axis3,radial)):radial;
        if(!arm){
            float3 view=normalize(float3(eye.x-position.x,max(.85,eye.y)+depth,eye.z-position.y));
            across=normalize(cross(axis3,view)+.002*lateral);
        }
        local+=across*(2*u-1)*halfWidth*(1-.49*t*t);
        o.N=radial;
        uv=float2(2*u-1,t);
        o.part=arm?1:2;
    }
    // Solve Snell's law for the horizontal distance to the surface hit.
    float2 delta=position-eye.xz+local.xz*scale;
    float z=max(.08,depth-scale*local.y);
    float h=max(.75,eye.y);
    float d=max(.0001,length(delta));
    float x=d*h/(h+.751*z);
    [unroll]for(int j=0;j<3;j++){
        float inv=rsqrt(h*h+(1-.751*.751)*x*x);
        x-=(x+.751*z*x*inv-d)/(1+.751*z*h*h*inv*inv*inv);
    }
    float2 hit=delta*(x/d);
    o.V=normalize(float3(hit.x-delta.x,z,hit.y-delta.y));
    o.pos=float4(jellyMap(hit)*float2(1,-1),0,1);
    o.data=float4(uv,frac(seed+.19*c),light*exp(-.43*z)*(1-smoothstep(25,30,dist)));
    return o;
}
float4 gel(GelVertex f):SV_Target{
    float2 uv=f.data.xy;
    float3 pigment=lerp(float3(.26,.12,1),float3(1,.11,.56),f.data.z);
    float3 edge=lerp(float3(.26,.95,1),float3(1,.69,.86),f.data.z);
    float3 color;
    if(f.part==0){
        float3 n=normalize(f.N),view=normalize(f.V);
        float facing=dot(n,view);
        float rim=pow(saturate(1-abs(facing)),3);
        float highlight=pow(saturate(dot(n,normalize(view+float3(-.4,.86,.21)))),24);
        float edgeBand=exp(-abs(uv.y-.959)*75);
        float canals=pow(.5+.5*cos(12*uv.x+.16*sin(6*uv.y)),18)*smoothstep(.11,.53,uv.y);
        float lobes=exp(-55*abs(uv.y-.32-.105*cos(4*uv.x)));
        color=pigment*(.14+.31*rim+.16*canals+.22*saturate(n.y));
        color+=edge*(.42*rim+.55*highlight+.52*edgeBand+.40*lobes+.11*canals);
        color*=lerp(.39,1,smoothstep(-.28,.2,facing));
    }else{
        float core=1-abs(uv.x);
        float strand=1-smoothstep(.50,1,uv.y);
        color=f.part==1?pigment*(.18+.17*core)+edge*(.19*pow(abs(uv.x),5)):
            lerp(pigment,edge,.36)*(.10+.59*core);
        color*=strand;
    }
    return float4(color*f.data.w,0);
}
