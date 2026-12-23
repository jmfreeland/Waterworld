#pragma once
#include <random>
#include <array>
#include "WaterConfig.h"
constexpr int modes=LONG_COUNT+CHOP_COUNT+FINE_COUNT, rings=416, sectors=1536;
constexpr float tau=6.28318530718f;
struct V4 {float x,y,z,w;};
struct Scene{
    float width,height,time,night,bass,mid,high,energy;
    float pitch=-.024f,yaw=0,sea=1,samples=4;
    float x=0,y=4,z=0,dt=0;
    float storm=0,zoom=1.08f,drift=0,flash=0;
    V4 light{},solar{},weather{};
    V4 pulses[8]{}; // World XZ, age, amplitude
    V4 previousEye{};
    V4 spectrum[modes]{};
} scene{};
static_assert(sizeof(Scene)%16==0);
struct Component{
    float kx,kz,phase,speed,amp;
};
// The solar clock can be scrubbed in either direction. Weather advances in
// continuous real seconds, independently of the celestial and water clocks.
struct SkyClock {
    static constexpr int lengths[]={1,3,6,12,30,60,1440};
    static constexpr float winds[]={0,1,3,8};
    int rate=3,wind=1;
    double hour=17.6,atmosphere=0;
    bool running=true;
    int mist=1;
    float fog=.48f;
    static double wrap(double h){ return h-24*floor(h/24); }
    static float smooth(float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
    void step(float dt,const bool* keys,float cover){
        int seek=keys['K']-keys['J'];
        int raise=keys[VK_PRIOR]-keys[VK_NEXT];
        if(seek||raise)running=false;
        if(seek)hour+=seek*dt*2;
        else if(raise){
            // Move towards the current half-day's highest point (noon or midnight).
            double peak=12*floor((hour+6)/12);
            double side=hour>=peak?1:-1;
            hour=peak+side*std::clamp(fabs(hour-peak)-raise*dt*.9,0.,5.999);
        }else if(running)hour+=dt*.4/lengths[rate];
        hour=wrap(hour);
        atmosphere+=dt*winds[wind]*(1+2*scene.storm);
        float target=mist==0?0:mist==1?.48f:1.5f;
        fog+=(target-fog)*(1-expf(-1.5f*dt));

        // Inclined orbit, facing west at sunset. The moon is opposite the sun.
        float a=float((hour-12)*tau/24);
        const float cs=cosf(.282f),sn=sinf(.282f);
        float west=sinf(a),south=cosf(a)*.6f;
        float x=sn*west+cs*south,z=cs*west-sn*south,y=.8f*cosf(a);
        float side=y>=0?1.f:-1.f;
        scene.solar={x,y,z,a};
        scene.light={x*side,fabsf(y),z*side,cover};
        scene.night=smooth((.012f-y)/.172f);
        scene.weather={float(atmosphere),fog,smooth(fabsf(y)/.052f),smooth(1-fabsf(y+.046f)/.155f)};
    }
} skyClock;
struct Flight {
    float altitude=4,vx=0,vy=0,vz=0,cooldown=0,baseline=0;
    bool cruise=false,tour=false,automatic=false;
    float tourTime=0,cover=.395f;
    int next=0;
    bool keys[256]{};
    Component waves[modes];
    Flight(){
        std::mt19937 rng(731);
        auto rand01=[&](){return (rng()>>8)*(1.f/16777216.f);};
        // Jitter logarithmic wavenumbers continuously. Long swells arrive from
        // a narrower arc than wind chop. No rounding to texture harmonics.
        auto band=[&](int first,int count,float longest,float shortest,float steepness){
            for(int i=0;i<count;i++){
                float u=(i+rand01())/count;
                float k=tau/longest*powf(longest/shortest,u);
                float spread=.27f+.60f*sqrtf(k/(k+1.1f));
                float angle=.37f+.16f*sinf(2.1f*logf(k))+
                    spread*sqrtf(-2*logf(1-rand01()))*cosf(tau*rand01());
                float strength=steepness*(.65f+.66f*rand01());
                if(first==0)strength*=.37f+.73f*SkyClock::smooth(u/.31f);
                waves[first+i]={sinf(angle)*k,cosf(angle)*k,tau*rand01(),sqrtf(9.81f*k),strength/k};
            }
        };
        band(0,LONG_COUNT,66,5.2f,.0195f);
        band(LONG_COUNT,CHOP_COUNT,5.2f,1.22f,.023f);
        band(LONG_COUNT+CHOP_COUNT,FINE_COUNT,1.22f,.265f,.027f);
    }
    void reset(){
        altitude=4;vx=vy=vz=0;cruise=tour=false;
        scene.pitch=-.024f;scene.yaw=scene.x=scene.z=0;scene.zoom=1.08f;
    }
    void pulse(float strength,float range=8,float offset=0){
        scene.pulses[next]={scene.x+range*sinf(scene.yaw+offset),scene.z+range*cosf(scene.yaw+offset),0,strength};
        next=(next+1)%8;
    }
    void step(float dt,bool gale,float beat,float mix){
        auto& s=scene;
        s.dt=dt;
        cover=std::clamp(cover+(keys[VK_OEM_6]-keys[VK_OEM_4])*dt*.3f,0.f,1.f);
        s.storm+=(float(gale)-s.storm)*(1-expf(-dt*.7f));
        s.drift+=dt*(1+2*s.storm);
        skyClock.step(dt,keys,cover);
        float t=fmodf(s.time,13.f);
        s.flash=s.storm*s.storm*(expf(-6*fabsf(t-4.f))+ .52f*expf(-7*fabsf(t-4.48f)));
        float forward=keys['W']-keys['S'], right=keys['D']-keys['A'];
        if(forward||right)cruise=false;
        if(forward||right||keys['E']||keys['Q'])tour=false;
        if(tour){
            // A long climbing turn, then skim the wave tops on the descent.
            tourTime+=dt;
            float rise=.5f-.5f*cosf(tourTime*.158f);
            float target=1.7f+43*rise*rise;
            altitude+=(target-altitude)*(1-expf(-dt*.88f));
            s.yaw+=dt*(.061f*sinf(tourTime*.27f)+.025f);
            float targetPitch=.018f+.46f*rise*rise+.045f*sinf(tourTime*.34f);
            s.pitch+=(targetPitch-s.pitch)*(1-expf(-dt*.9f));
            forward=.65f+.34f*rise;
        }
        if(cruise)forward=.74f;
        float speed=(keys[VK_SHIFT]?34.f:keys[VK_CONTROL]?1.6f:7.f);
        float k=speed/std::max(1.f,sqrtf(forward*forward+right*right));
        float sn=sinf(s.yaw),cs=cosf(s.yaw);
        float follow=1-expf(-dt*8);
        vx+=(k*(forward*sn+right*cs)-vx)*follow;
        vz+=(k*(forward*cs-right*sn)-vz)*follow;
        vy+=((keys['E']-keys['Q'])*speed*.72f-vy)*follow;
        s.x+=dt*vx;s.z+=dt*vz;
        altitude=std::clamp(altitude+dt*vy,.86f,240.f);
        for(auto& pulse:s.pulses){pulse.z+=dt;if(pulse.z>6)pulse.w=0;}
        cooldown-=dt;
        baseline+=(beat-baseline)*(1-expf(-dt*2.8f));
        if(automatic&&beat>baseline+.12f&&cooldown<=0){
            pulse(mix*(.27f+.53f*beat),18+6*sinf(s.time*1.87f),.48f*sinf(s.time*2.31f));
            cooldown=.72f;
        }
        // Estimate surface under the eye, accounting for horizontal displacement.
        float scale=s.sea*(1+.92f*s.storm);
        for(int i=0;i<modes;i++){
            auto& w=waves[i];
            // Keep large waves and camera motion independent of audio.
            s.spectrum[i]={w.kx,w.kz,fmodf(w.phase+s.time*w.speed,tau),w.amp*scale};
        }
        float px=s.x,pz=s.z,h=0;
        for(int pass=0;pass<3;pass++){
            float dx=0,dz=0;h=0;
            for(int i=0;i<LONG_COUNT+CHOP_COUNT;i++){
                auto w=s.spectrum[i];
                float a=px*w.x+pz*w.y+w.z;
                float b=w.w*cosf(a)*.94f/sqrtf(w.x*w.x+w.y*w.y);
                h+=w.w*sinf(a);dx+=b*w.x;dz+=b*w.y;
            }
            px=s.x-dx;pz=s.z-dz;
        }
        s.y=std::max(h+.72f,altitude+h*expf(-.36f*(altitude-.86f)))+.045f*sinf(s.time);
    }
} flight;
