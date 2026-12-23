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
// Sample by the viewing ray through mean sea level. Sampling at the position
// of the moving triangle instead would attach the animal to each passing crest.
float3 subsurfaceLife(float3 relative,float3 r,float3 n,float footprint){
    if(life<=0||r.y>=0)return 0;
    float surfaceY=relative.y+eye.y;
    float2 anchor=max(.65,eye.y)*r.xz/max(.001,-r.y);
    if(dot(anchor,anchor)>31*31)return 0;
    float2 flatRay=.751*r.xz*rsqrt(max(.4,1-.751*.751*dot(r.xz,r.xz)));
    float3 ray=refract(r,normalize(lerp(float3(0,1,0),n,.48)),.751);
    float2 bend=ray.xz/max(.48,-ray.y)-flatRay;
    // Keep some lensing from short ripples, with a finite displacement
    // even at the lip of a breaker. Longer paths scatter the fine detail.
    bend*=.87*rsqrt(1+14*dot(bend,bend));
    float travel=1/max(.48,-ray.y);
    float extra=max(0,surfaceY)*travel;
    // Refract toward the actual interface, allowing only part of its
    // displacement to reach the image. Steep faces scatter the rest.
    float2 parallax=surfaceY*(flatRay-r.xz/max(.35,-r.y));
    float2 offset=anchor+bend+.08*parallax*rsqrt(1+dot(parallax,parallax));
    float2 jellyUV=.5+.5*jellyMap(offset);
    float lens=1024*.26*rsqrt(1.65*1.65+dot(offset,offset)*.5);
    float blur=max(footprint,.006+.015*length(n.xz)+.008*extra*extra);
    float lodJ=log2(max(1,blur*lens));
    float4 animal=gelMap.SampleLevel(edgeSampler,jellyUV,lodJ);
    float4 halo=gelMap.SampleLevel(edgeSampler,jellyUV,max(lodJ,log2(max(1,.29*lens))));
    animal+=.50*halo;
    float depth=animal.a/max(.00001,dot(animal.rgb,float3(.333333,.333333,.333333)));
    float waterColumn=depth+surfaceY;
    float path=(.24+.5*(waterColumn+sqrt(.14+waterColumn*waterColumn)))*travel;
    float3 transmission=exp(-float3(.43,.295,.31)*path-.035*extra*extra);
    float3 glow=animal.rgb*transmission;
    // A small volume of scattered light survives even as the cap blurs.
    glow+=halo.rgb*float3(.035,.11,.14)*exp(-.21*path);

    // Diffuse light reaches a larger moving patch of the interface. Its
    // highlights belong to the waves, separate from the submerged mesh.
    float3 pool=gelMap.SampleLevel(edgeSampler,jellyUV,log2(max(2,.74*lens))).rgb;
    float slopeLight=saturate(.55+.38*dot(n.xz,float2(1.3,-2.5)));
    float sparkle=pow(saturate(dot(n,normalize(float3(.17,1,-.24)))),54);
    glow+=pool*float3(.22,.54,.59)*(.12+.58*slopeLight+.96*sparkle)*exp(-.46*extra);

    // The two schools also occupy fixed depths. Reduce their visibility
    // when the moving waterline crosses a layer or a crest passes in front.
    float2 uv=(eye.xz-shoalOrigin()+anchor)/shoalSpan+.5;
    float lod=log2(max(1,blur*24));
    float2 nearUV=(uv+(.91*flatRay+bend*.58)/shoalSpan)*float2(.5,1);
    float2 farUV=(uv+(1.92*flatRay+bend*.95)/shoalSpan)*float2(.5,1)+float2(.5,0);
    float3 nearGlow=plankton.SampleLevel(edgeSampler,nearUV,lod).rgb;
    float3 farGlow=plankton.SampleLevel(edgeSampler,farUV,lod+.78).rgb;
    float3 scattered=plankton.SampleLevel(edgeSampler,nearUV,lod+3.9).rgb;
    float3 fish=(nearGlow+scattered*.94)*smoothstep(0,.45,.91+surfaceY);
    fish+=farGlow*float3(.26,.54,.78)*smoothstep(0,.45,1.92+surfaceY);
    fish*=exp(-.52*extra-.08*extra*extra);
    return life*(glow+fish)*(1-smoothstep(26,31,length(anchor)))*(1-.42*storm);
}
