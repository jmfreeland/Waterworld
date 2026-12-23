#include "WaterConfig.h"
cbuffer Scene {
    float2 size;
    float time, night;
    float bass, mid, hi, energy;
    float pitch, yaw, sea, samples;
    float3 eye;
    float dt;
    float storm, zoom, drift, flash;
    float3 sun;
    float cover;
    float4 solar;
    float cloudTime, mist, beamPower, afterglow;
    float4 origin[SET_SLOTS],packet[SET_SLOTS];
    float4 surf;
    float life, cloudSteps, fogSteps, shaftSteps;
    float4 pulses[8];
    float2 previousEye;
    float panelHeight, padding;
    float4 waveMix;
    float4 spectrum[LONG_COUNT+CHOP_COUNT+FINE_COUNT];
    float4 jellyPose[JELLY_COUNT],jellyAxis[JELLY_COUNT],jellyWake[JELLY_COUNT];
}
Texture2D<float4> swell:register(t0);
Texture2D<float4> ripples:register(t1);
Texture2D<float4> dome:register(t2);
Texture3D<float2> volume:register(t3);
SamplerState repeatSampler:register(s0);
SamplerState domeSampler:register(s1);
static const float pi=3.14159265;
static const float tau=6.28318531;
SamplerState edgeSampler:register(s2);
float4 vertex(uint id:SV_VertexID):SV_Position {
    return float4(id==2?3:-1,id==1?3:-1,0,1);
}
float hash(float2 p){
    float3 q=frac(p.xyx*.1031);
    q+=dot(q,q.yzx+33.33);
    return frac((q.x+q.y)*q.z);
}
float noise(float2 p){
    float2 i=floor(p),f=frac(p);
    f=f*f*(3-2*f);
    return lerp(lerp(hash(i),hash(i+float2(1,0)),f.x),
                lerp(hash(i+float2(0,1)),hash(i+1),f.x),f.y);
}
#include "WaveProfile.h"
#include "surface.hlsl"
#include "lighting.hlsl"
#include "Marine.hlsl"
float4 finish(float3 c,float2 pos){
    float2 q=(pos-size*.5)/size;
    c*=1-.69*dot(q,q);
    if(storm>.01){
        float2 uv=pos/size.y;
        float rain=0;
        [unroll]for(int k=0;k<3;k++){
            float2 p=float2(uv.x+uv.y*.24,uv.y)*float2(280,7)*(1+k*.41);
            p.y-=time*(13+4*k)*(1+.65*hash(floor(p.x)+3.14));
            p.y+=hash(floor(p.x))*7;
            rain+=smoothstep(.95,1,hash(floor(p)))*saturate(1-abs(frac(p.x)-.5)*4)*saturate(1-abs(frac(p.y)-.5)*3);
        }
        c+=rain*.062*storm*lerp(1,.34,night);
    }
    c=saturate((c*(2.51*c+.03))/(c*(2.43*c+.59)+.14));
    return float4(pow(c,1/2.2)+(hash(pos)-.5)/255,1);
}
float4 sky(float4 pos:SV_Position):SV_Target{
    float2 uv=(pos.xy-.5*size)*float2(1,-1)/size.y;
    float3 r=normalize(float3(uv,zoom));
    r.yz=float2(r.y*cos(pitch)-r.z*sin(pitch),r.z*cos(pitch)+r.y*sin(pitch));
    r.xz=float2(r.x*cos(yaw)+r.z*sin(yaw),r.z*cos(yaw)-r.x*sin(yaw));
    float3 c=environment(r,0);
    if(night>.01){
        // Equal-area hemisphere projection. Scale the point spread with the pixel footprint.
        float3 celestial=starDirection(r);
        float2 st=celestial.xz*375*rsqrt(1+abs(celestial.y));
        if(celestial.y<0)st+=1024;
        float2 tile=floor(st);
        float2 offset=.23+.54*float2(hash(tile+7),hash(tile+41));
        float2 delta=frac(st)-offset;
        float seed=hash(tile);
        float belt=exp(-abs(galacticLatitude(celestial))*12);
        float magnitude=smoothstep(.959-belt*.095,1,seed);
        float radius=clamp(142/(size.y*zoom),.055,.21);
        float stars=magnitude*magnitude*exp(-dot(delta,delta)/(radius*radius));
        float3 tint=lerp(float3(.64,.8,1),float3(1,.79,.6),hash(tile+24));
        float fade=smoothstep(.02,.25,r.y)*smoothstep(.02,.15,length(r+solar.xyz))*(1-storm);
        c+=stars*tint*night*fade*dome.SampleLevel(domeSampler,skyUv(r),0).a;
    }
    return float4(c,1);
}
struct Fragment{
    float4 pos:SV_Position;
    float3 relative:TEXCOORD0;
    float2 material:TEXCOORD1;
    float4 ring:TEXCOORD2;
    float2 breaker:TEXCOORD3;
};
float4 disturbance(float2 p){
    float4 effect=0;
    [loop]for(int j=0;j<8;j++){
        float4 pulse=pulses[j];
        if(pulse.w==0)continue;
        float2 offset=p-pulse.xy;
        float d=max(.001,length(offset));
        float a=d-5*pulse.z;
        float envelope=exp(-a*a*.51)*pulse.w*smoothstep(0,.25,pulse.z)*(1-smoothstep(.35,6,pulse.z));
        effect+=envelope*float4(.16*sin(3*a),.48*cos(3*a)*offset/d,.4+.6*cos(3*a));
    }
    return effect;
}
float4 project(float3 v){

    v.xz=float2(v.x*cos(yaw)-v.z*sin(yaw),v.z*cos(yaw)+v.x*sin(yaw));
    v.yz=float2(v.y*cos(pitch)+v.z*sin(pitch),v.z*cos(pitch)-v.y*sin(pitch));
    return float4(v.xy*float2(size.y/size.x,1)*2*zoom,v.z-.065,v.z);
}
Fragment grid(uint id:SV_VertexID){
    Fragment f;
    float theta=(id%1536)*(tau/1536);
    float radius=1.65*(exp((id/1536)*(8.6/416))-1);
    float2 xy=float2(sin(theta),cos(theta))*radius;
    float2 p=eye.xz+xy;
    float3 disp=sampleDisplacement(p,radius*.007).xyz;
    if(radius<56)disp.y+=influence(radius,FINE_STEP)*ripples.SampleLevel(edgeSampler,fieldUV(p,FINE_STEP),mip(radius*.009,FINE_STEP)).x;
    f.breaker=0;
    if(surf.z>0){
        [unroll]for(int j=0;j<SET_SLOTS;j++){
            if(packet[j].w<=0)continue;
            float2 delta=p-origin[j].xy,dir=origin[j].zw;
            float4 q=packetProfile(dot(delta,dir),dot(delta,float2(dir.y,-dir.x)),packet[j],surf.x);
            f.breaker=max(f.breaker,float2(q.z,q.y));
        }
    }
    f.ring=disturbance(p);
    disp.y+=f.ring.x;
    f.material=p;
    f.relative=float3(xy.x,-eye.y,xy.y)+disp;
    f.pos=project(f.relative);
    return f;
}
float3 shade(float2 p,float footprint,float3 r,float4 ring,float2 breaker,float3 relative){
    float distanceXZ=length(p-eye.xz);
    float lod=mip(footprint,CHOP_STEP);
    float4 field=sampleDisplacement(p,footprint);
    float3 up=float3(0,1,0);
    float3 n=lerp(up,waveNormal(p,footprint,LONG_STEP,deep),influence(distanceXZ,LONG_STEP));
    float blend=influence(distanceXZ,CHOP_STEP);
    if(blend>0)n+=blend*(waveNormal(p,footprint,CHOP_STEP,swell)-up);
    float gust=smoothstep(.14,.79,noise(p*.065+float2(.19,.36)*drift));
    float2 slope=0;
    if(distanceXZ<56)slope=influence(distanceXZ,FINE_STEP)*ripples.SampleLevel(edgeSampler,fieldUV(p,FINE_STEP),mip(footprint,FINE_STEP)).yz;
    n.xz-=slope*(.46+gust*(.72+.26*hi))+ring.yz;
    n=normalize(n);
    float3 ref=reflect(r,n);
    ref.y=abs(ref.y);
    float fres=.024+.976*pow(1-saturate(dot(n,-r)),5);
    float3 reflected=environment(ref,1.25+lod*.6);
    float glint=saturate(dot(ref,sun));
    float direct=beamPower*groundLight(p);
    reflected+=lightColor()*(pow(glint,390)*2.8+pow(glint,3900)*22)*(1+.72*hi)*lerp(1,.4,night)*direct*(1-storm);
    float grazing=1-saturate(-r.y);
    float scatter=saturate(.14+(.14+.21*grazing)*field.y+.47*beamPower*dot(n.xz,sun.xz)+.14*bass);
    float3 body=lerp(float3(.002,.023,.045),float3(.003,.29,.255),scatter);
    // Wide streaks of wind roughness, oriented along the prevailing waves.
    float2 windUV=float2(dot(p,float2(.93,-.37)),dot(p,float2(.37,.93)))*float2(.013,.005);
    float patchiness=noise(windUV+drift*float2(.003,.02))-.5;
    body*=1+patchiness*(1-grazing)*.52;
    float3 diffuse=dome.SampleLevel(domeSampler,skyUv(float3(n.x,.68,n.z)),6).rgb;
    float3 skyFill=lerp(float3(.05,.08,.13),diffuse,.62);
    body*=lerp(1,.16,night)*(1-.52*storm)*(.54+.46*direct);
    body+=skyFill*.036*(.65+.35*mid);
    float through=pow(saturate(dot(-r,sun)),6)*smoothstep(.02,1,field.y)*direct;
    body+=float3(.008,.17,.125)*through*(1+.45*bass)*lerp(1,.16,night);
    float occlusion=0;
    [unroll]for(int q=0;q<5;q++){
        float range=1.15*exp2(q);
        float obstacle=sampleDisplacement(p+sun.xz*range,max(footprint,range*.08)).y;
        occlusion=max(occlusion,saturate((obstacle-field.y-sun.y*range)*2.1));
    }
    occlusion*=beamPower;
    float3 c=lerp(body,reflected,fres)*(1-.38*occlusion);
    float turb=vn(float3(p*.92,time*.19))*.54+vn(float3(p*4,time*.31))*.3+vn(float3(p*17,time*.49))*.16;
    float foam=smoothstep(.21,.79,field.w*(turb*1.54+.09)+.17*abs(ring.w));
    foam*=.65+.35*smoothstep(.23,.53,turb);
    float face=smoothstep(.35,2.4,breaker.y);
    float froth=smoothstep(.42,.96,breaker.x+.56*(turb-.5));
    float lace=1;
    if(froth>.001){
        float3 coord=float3(p+field.xz*.38,time*.43);
        float bubbles=cell(coord*12.4)*.54+cell(coord*47.2)*.28+cell(coord*121)*.18;
        float patches=.69*turb+.31*bubbles;
        lace=smoothstep(.29,.61,patches);
        froth*=.13+.82*lace;
    }
    foam=lerp(foam,foam*(.12+.19*turb)+froth,face);
    foam=saturate(foam);
    float backlit=pow(saturate(dot(-r,sun)),3);
    c=lerp(c,c*.42+float3(.003,.123,.105)*(.82+.87*backlit)*lerp(1,.22,night),face*.70);
    c+=float3(.003,.15,.124)*breaker.x*(1-foam)*lerp(1,.28,night);
    float3 white=(1-.35*occlusion)*(.71+.29*n.y)*
        (skyFill*.54+lerp(float3(.31,.33,.38),float3(.014,.031,.055),night)+
         lightColor()*direct*(.38+.4*saturate(dot(n,sun)))*lerp(1,.19,night));
    white*=lerp(1,.57+.32*lace+.48*turb,froth);
    c+=subsurfaceLife(relative,r,n,footprint)*(1-fres)*(.66+.34*saturate(-r.y));
    c=lerp(c,white,foam);
    float glow=field.w*field.w*(.12+energy*.58)*turb+abs(ring.w)*(.02+2.1*pow(turb,3));
    c+=float3(.002,.76,1)*glow*(night+.028);
    c+=flash*float3(.08,.115,.17);
    return c;
}
float4 water(Fragment f):SV_Target{
    float2 dx=ddx(f.material),dy=ddy(f.material);
    float footprint=min(max(length(dx),length(dy)),length(f.relative)*3/(size.y*zoom));
    float3 r=normalize(f.relative),c=0;
    [loop]for(int i=0;i<(int)samples;i++){
        float2 jitter=samples==1?0:frac(float2(.754878,.56984)*(i+1))-.5;
        c+=shade(f.material+dx*jitter.x+dy*jitter.y,footprint,r,f.ring,f.breaker,f.relative);
    }
    float3 horizon=dome.SampleLevel(domeSampler,skyUv(float3(r.x,.005,r.z)),3).rgb;
    float distanceEye=length(f.relative);
    // A high, steep view crosses relatively little dense marine air.
    float elevation=saturate(-r.y);
    float nearHorizon=pow(1-elevation,2);
    float airPath=distanceEye*lerp(.062,1,nearHorizon);
    float haze=1-exp(-airPath*lerp(.0021,.005,storm));
    float3 nearWater=seaMist(c/samples,r,distanceEye,horizon);
    return float4(lerp(nearWater,horizon,haze),1);
}


// Short-lived spray emitted by recent whitecaps in world-anchored cells.
struct Droplet{
    float4 pos:SV_Position;
    float2 coord:TEXCOORD0;
    float brightness:TEXCOORD1;
};
Droplet spray(uint id:SV_VertexID){
    Droplet o;
    uint cell=id/3;
    float2 key=floor(eye.xz*8)+float2(cell%384,cell/384)-192;
    float2 seed=float2(hash(key),hash(key+17.3));
    float2 p=(key+seed)*.125;
    float4 field=sampleDisplacement(p,0);
    float fade=1-smoothstep(15,23,length(p-eye.xz));
    float crest=smoothstep(1.6,4.8,field.y)*surf.x;
    float power=smoothstep(.42,.95,field.w)*smoothstep(.12,.92,field.y)*fade*(1-.78*crest);
    if(power<.004){
        o.pos=float4(0,0,-1,1);o.coord=0;o.brightness=0;
        return o;
    }
    float age=frac(time*1.53+seed.x);
    float t=age*.65;
    float3 v=float3(p.x-eye.x,-eye.y,p.y-eye.z)+field.xyz;
    v.y+=t*(1.3+seed.y*(2.8+crest*3)-4.905*t);
    if(crest>.02&&surf.z>0){
        [unroll]for(int j=0;j<SET_SLOTS;j++){
            if(packet[j].w>0){
                float2 dir=origin[j].zw;
                float2 delta=p-origin[j].xy;
                float4 q=packetProfile(dot(delta,dir),dot(delta,float2(dir.y,-dir.x)),packet[j],surf.x);
                v.xz-=t*dir*(q.z*6+q.w*2);
                power+=fade*smoothstep(.48,.93,q.z)*1.3;
            }
        }
    }
    v.xz+=t*(seed-.7-float2(.2,.8)*(1+storm));
    float4 clipPos=project(v);
    o.coord=float2(id%3==1?3:-1,id%3==2?3:-1);
    float radius=clamp(.011*zoom*size.y/max(.1,clipPos.w),.64,2.6);
    clipPos.xy+=o.coord*(2*radius/size)*clipPos.w;
    o.pos=clipPos;
    o.brightness=power*sin(pi*age)*(.31+.38*hi)*smoothstep(.7,3,clipPos.w);
    return o;
}
float4 sparkle(Droplet o):SV_Target{
    float3 tint=lerp(float3(.82,.67,.46),float3(.06,.59,1),night);
    return float4(tint*o.brightness*saturate(1-dot(o.coord,o.coord)),0);
}

Texture2D<float4> hdr:register(t4);
Texture2D<float4> panel:register(t8);
float4 composite(float4 pos:SV_Position):SV_Target{
    float2 uv=pos.xy/size;
    float3 c=hdr.Load(int3(pos.xy,0)).rgb;
    float3 bloom=0;
    [unroll]for(int j=2;j<=6;j++){
        float3 layer=hdr.SampleLevel(edgeSampler,uv,j).rgb;
        bloom+=max(0,layer-.16);
    }
    float4 color=finish(c+.027*bloom,pos.xy);
    if(surf.w>0){
        float2 p=pos.xy/surf.w-16;
        float2 halfSize=float2(172,panelHeight*.5);
        float2 delta=abs(p-halfSize)-halfSize+15;
        float edge=length(max(delta,0))+min(max(delta.x,delta.y),0)-15;
        if(edge<15){
            color.rgb*=1-.24*exp(-max(edge,0)*.24)*saturate((15-edge)*.25);
            if(edge<1){
                float3 ink=panel.SampleLevel(edgeSampler,p/float2(344,PANEL_HEIGHT),0).rgb;
                float3 blur=hdr.SampleLevel(edgeSampler,uv,4).rgb;
                float3 glass=float3(.019,.048,.079)+.155*sqrt(saturate(blur));
                glass+=float3(.027,.054,.06)*(1-saturate(p.y/panelHeight));
                float3 base=float3(9,25,37)/255;
                float3 ui=ink+(glass-base)*(1-smoothstep(.09,.28,ink.g));
                ui=lerp(ui,float3(.66,.83,.88),.32*smoothstep(-1.45,-.45,edge));
                color.rgb=lerp(color.rgb,ui,1-smoothstep(-.65,.5,edge));
            }
        }
    }
    return color;
}
