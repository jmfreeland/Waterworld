// Project a submerged world-space mesh through a calm reference plane.
// The actual waves change the optical path and visibility, never the anchor.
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
    float depth:TEXCOORD3;
};
GelVertex jelly(uint id:SV_VertexID,uint instance:SV_InstanceID){
    GelVertex o=(GelVertex)0;
    o.pos=float4(0,0,-1,1);
    float4 pose=jellyPose[instance],facing=jellyAxis[instance],wake=jellyWake[instance];
    float2 dir=facing.xy,position=pose.xy;
    // Select the nearest copy of each persistent tracer. The seam stays
    // outside the 30 m optical range, even during fast flight.
    position+=120*round((eye.xz-position)/120);
    float phase=facing.z,tint=facing.w,scale=pose.w;
    float light=(.58+.21*sin(phase-.4)+.12*mid)*(.92+.32*scale);
    float dist=length(position-eye.xz);
    if(dist>=30)return o;
    // Use the same broad flow across the animal, including the horizontal part
    // of the orbital motion. The body moves less than the surface above it.
    float2 material=position;
    [unroll]for(int step=0;step<2;step++)
        material=position-sampleDisplacement(material,2.4).xz;
    float3 flow=sampleDisplacement(material,2.4).xyz;
    float depth=pose.z;
    depth-=.14*flow.y*rsqrt(1+flow.y*flow.y*.58);
    // Ease downward under deep troughs. Soft clearance avoids a visibility
    // threshold and preserves the complete bell and attached strands.
    float need=.85*scale-flow.y-depth;
    depth+=.5*(need+sqrt(need*need+.32));
    float tilt=1.19-.93*min(.82,length(wake.zw))+.18*sin(.41*time+tint*tau);
    float3 axis3=normalize(float3(dir.x,tilt,dir.y));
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
        // The tip follows older water velocity while the base follows the
        // bell. Bending reverses gradually when the current turns.
        float2 past=lerp(wake.zw,wake.xy,t);
        local.xz+=t*t*(.85*(past-wake.zw)-.64*past);
        // Frilled oral arms spiral inside the outer ring of fine filaments.
        float halfWidth=arm?.065+.023*sin(32*s+angle-phase):.016+.003*cos(angle*3);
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
    // A passing ripple focuses light on the near side of the bell.
    float3 incident=sampleDisplacement(eye.xz+delta+sun.xz*.52,.35).xyz;
    float shimmer=cos(11*incident.x+5*incident.z+.8*time);
    light*=1.24+.14*shimmer+.10*dot(o.N,normalize(float3(flow.x,.8,flow.z)));
    o.depth=z;
    float h=max(.65,eye.y);
    float d=max(.0001,length(delta));
    float x=d*h/(h+.751*z);
    [unroll]for(int j=0;j<3;j++){
        float inv=rsqrt(h*h+(1-.751*.751)*x*x);
        x-=(x+.751*z*x*inv-d)/(1+.751*z*h*h*inv*inv*inv);
    }
    float2 hit=delta*(x/d);
    o.V=normalize(float3(hit.x-delta.x,z,hit.y-delta.y));
    o.pos=float4(jellyMap(hit)*float2(1,-1),0,1);
    o.data=float4(uv,tint,light*(1-smoothstep(25,30,dist)));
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
    color*=f.data.w;
    // Accumulate the first depth moment in alpha. It survives additive
    // blending of translucent parts, multisampling and mip filtering.
    return float4(color,f.depth*dot(color,float3(.333333,.333333,.333333)));
}
