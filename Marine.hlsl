// Two underwater layers in a world-aligned light field. Rasterize once per
// frame, then trace through the changing surface normal for each water sample.
Texture2D<float4> plankton:register(t9);
static const float shoalSpan=64;
float2 shoalOrigin(){return floor(eye.xz*24)/24;}
struct Swimmer{
    float4 pos:SV_Position;
    float2 p:TEXCOORD0;
    float2 data:TEXCOORD1; // tail phase, colour
    float brightness:TEXCOORD2;
};
float2 heading(float angle){return float2(cos(angle),sin(angle));}
float2 rightOf(float2 v){return float2(-v.y,v.x);}

Swimmer marine(uint id:SV_VertexID){
    Swimmer o;
    uint number=id/6;
    uint cellIndex=number/58;
    float2 cellID=float2(cellIndex%5,cellIndex/5)-2+floor(eye.xz/24+.5);
    float2 key=cellID+float2(1.27,3.81);
    float seed=hash(key);
    float index=number%58;
    float2 individual=key+float2(index*4.31,index*7.57);
    float a=hash(individual+9.2),b=hash(individual+4.1),c=hash(individual+21.3);
    float2 center=cellID*24;
    float2 position,dir;
    float phase,scale,light,deepLayer;
    {
        // Each member samples a different point along a shared curved path.
        // The head leads each turn and the tail of the school follows.
        float lane=(a-.5)*2;
        float lateral=(b+c-1)*2.6*sqrt(saturate(1-lane*lane));
        float turn=tau*seed+time*(.14+.052*seed)+lane*.79;
        if(all(cellID==0))turn=SCHOOL_ANGLE(time)+lane*.78;
        float2 axis=heading(turn);
        float2 tangent=rightOf(axis)*(all(cellID==0)?-1:1);
        float2 offset=(float2(hash(key+23),hash(key+31))-.5)*8;
        if(all(cellID==0))offset=float2(.5,.2);
        float radius=9+lateral+.42*sin(2*turn+seed*17)+.24*sin(time*1.7+a*33);
        position=center+offset+axis*radius+tangent*.26*sin(time*1.43+17*c);
        dir=normalize(tangent+axis*.21*sin(time*1.6+27*b));
        phase=time*(8+5*c)+b*25;
        scale=.36+.34*c;
        light=(.4+.56*b+.45*pow(.5+.5*cos(lane*5-time*2.4),3))*(1+.16*hi);
        deepLayer=c<.34?1:0;
    }
    // Six vertices make one local quad, with padding for the halo.
    float2 corners[6]={float2(-1,-1),float2(1,-1),float2(-1,1),
                       float2(-1,1),float2(1,-1),float2(1,1)};
    float2 p=corners[id%6]*float2(1.3,.83);
    float2 world=position+scale*(dir*p.x+rightOf(dir)*p.y);
    float2 uv=(world-shoalOrigin())/shoalSpan+.5;
    o.pos=float4(uv.x+deepLayer-1,1-2*uv.y,0,1);
    o.p=p;
    o.data=float2(phase,frac(seed+.19*c));
    o.brightness=light*(1-smoothstep(25,30,length(position-eye.xz)));
    if(o.brightness==0)o.pos=float4(0,0,-1,1);
    return o;
}
float3 lanternFish(float2 p,float phase,float tint){
    float tail=saturate(.36-p.x);
    p.y-=tail*tail*.19*sin(phase+5*p.x);
    float h=abs(p.y);
    float width=.087*sqrt(saturate(1-pow(abs((p.x-.065)*2.46),2)))*(.72+.48*p.x);
    float body=smoothstep(-.034,.021,width-h)*smoothstep(-.39,-.26,p.x)*(1-smoothstep(.44,.49,p.x));
    float fluke=smoothstep(-.025,.018,(-p.x-.28)*.53-h)*smoothstep(-.57,-.47,p.x-.58*h);
    float fin=saturate(1-11*abs(h-.105+abs(p.x-.04+.7*h)))*smoothstep(.045,.1,h)*(1-smoothstep(.08,.17,h));
    float stripe=exp(-510*p.y*p.y-8*p.x*p.x);
    float halo=exp(-4*p.x*p.x-19*p.y*p.y);
    float3 hue=lerp(float3(.006,.45,1),float3(.025,1,.68),tint);
    return hue*(body*.65+fluke*.42+halo*.14+fin*.26)+float3(.23,.96,1)*stripe*.93;
}
#include "Jelly.hlsl"
float4 radiance(Swimmer f):SV_Target{
    return float4(lanternFish(f.p,f.data.x,f.data.y)*f.brightness,0);
}
float3 subsurfaceLife(float2 p,float3 r,float3 n,float footprint){
    float2 here=p-shoalOrigin();
    if(life<=0||dot(here,here)>31*31)return 0;
    // Snell refraction, with capillary normals softened over the light path.
    float3 ray=refract(r,normalize(lerp(float3(0,1,0),n,.52)),.751);
    float2 slope=ray.xz/max(.48,-ray.y);
    float2 uv=here/shoalSpan+.5;
    float lod=log2(max(1,footprint*24));
    float2 nearUV=(uv+.46*slope/shoalSpan)*float2(.5,1);
    float2 farUV=(uv+1.32*slope/shoalSpan)*float2(.5,1)+float2(.5,0);
    float3 nearGlow=plankton.SampleLevel(edgeSampler,nearUV,lod).rgb;
    float3 farGlow=plankton.SampleLevel(edgeSampler,farUV,lod+.78).rgb;
    float3 scattered=plankton.SampleLevel(edgeSampler,nearUV,lod+3.9).rgb;
    // Bend the projected mesh by the local slope relative to flat water.
    float2 flatRay=.751*r.xz*rsqrt(max(.4,1-.751*.751*dot(r.xz,r.xz)));
    float2 offset=p-eye.xz+.29*(slope-flatRay);
    float2 jellyUV=.5+.5*jellyMap(offset);
    float lens=1024*.26*rsqrt(1.65*1.65+dot(offset,offset)*.5);
    float mipJelly=log2(max(1,footprint*lens));
    float3 glow=gelMap.SampleLevel(edgeSampler,jellyUV,mipJelly).rgb;
    glow+=.58*gelMap.SampleLevel(edgeSampler,jellyUV,max(mipJelly,log2(max(1,.30*lens)))).rgb;
    return life*(glow+nearGlow+farGlow*float3(.26,.54,.78)+scattered*.94)
        *(1-smoothstep(26,31,length(here)))*(1-.42*storm);
}
