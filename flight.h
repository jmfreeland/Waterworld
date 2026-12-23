#pragma once
#include <random>
#include <array>
#include "WaterConfig.h"
constexpr int modes=LONG_COUNT+CHOP_COUNT+FINE_COUNT, rings=416, sectors=1536;
constexpr float tau=6.28318530718f;
struct V4 {float x,y,z,w;};
#include "WaveProfile.h"
struct Scene{
    float width,height,time,night,bass,mid,high,energy;
    float pitch=-.024f,yaw=0,sea=1,samples=4;
    float x=0,y=4,z=0,dt=0;
    float storm=0,zoom=1.08f,drift=0,flash=0;
    V4 light{},solar{},weather{};
    V4 origin[SET_SLOTS]{},packet[SET_SLOTS]{};
    V4 surf{.65f,1,0,0}; // curl, horizontal steepness, active sets
    V4 quality{0,48,12,14};
    V4 pulses[8]{}; // World XZ, age, amplitude

    V4 previousEye{};
    V4 waveMix{.5f,1,1,1}; // variance, swell, chop, ripples
    V4 spectrum[modes]{};
    V4 jellyPose[JELLY_COUNT]{},jellyAxis[JELLY_COUNT]{},jellyWake[JELLY_COUNT]{};
} scene{};
static_assert(sizeof(Scene)%16==0);
struct Component{
    float kx,kz,phase,speed,amp,narrow;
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
#include "Currents.h"
struct Flight {
    JellyCurrent currents;
    int cameraRate=3;
    float guidedTime=0;
    float rate()const{return .25f*(cameraRate+1);}
    void changeRate(int delta){cameraRate=std::clamp(cameraRate+delta,0,7);}
    int cameraMode()const{return tour?1:cruise?2:tracking?3:orbit?4:0;}
    void toggleCruise(){orbit=tracking=tour=false;cruise=!cruise;}
    float altitude=4,vx=0,vy=0,vz=0,cooldown=0,baseline=0;
    bool cruise=false,tour=false,tracking=false,automatic=false;
    bool orbit=false,holdHeight=false;
    float pan=0,tilt=0,pathYaw=0,pathPitch=0,orbitTime=0;
    bool guided()const{return tour||tracking||orbit;}
    void clearView(){
        pan=tilt=vy=0;holdHeight=false;
    }
    void look(float dx,float dy){
        float pitch=std::clamp(scene.pitch+dy,-1.54f,1.565f);
        if(guided()){
            pan+=dx;
            tilt+=pitch-scene.pitch;
        }
        scene.yaw+=dx;scene.pitch=pitch;
    }
    void toggleTour(){
        bool start=!tour;
        clearView();
        cruise=tracking=orbit=false;tour=start;tourTime=0;
        pathYaw=scene.yaw;pathPitch=scene.pitch;
    }
    void orbitJelly(){
        if(orbit){orbit=false;return;}
        reset();orbit=true;orbitTime=0;
        altitude=2.25f;scene.zoom=1.12f;
    }
    float tourTime=0,cover=.395f;
    int next=0;
    bool following=false;
    float rideOffset=0;
    bool keys[256]{};
    Component waves[modes];
    float height=1,variation=.55f,breaking=.65f;
    int frequency=2,lifeMode=1;
    float variance=.5f,bandGain[3]={1,1,1};
    static constexpr int intervals[]={0,70,40,24,14};
    float countdown=9,lockout=0;
    unsigned sequence=121;
    float randomSet(){
        sequence=1664525u*sequence+1013904223u;
        return float(sequence>>8)/16777216.f;
    }
    void launch(bool manual){
        if(lockout>0)return;
        auto& s=scene;
        float heading=manual?s.yaw:.36f+(randomSet()-.5f)*.8f;
        float wavelength=manual?48.f:39.f+randomSet()*22.f;
        float k=tau/wavelength;
        float strength=manual?1.f:.68f+.32f*randomSet();
        // Manual sets can still be called with automatic variation turned off.
        float size=manual?.36f+.64f*variation:variation;
        float amplitude=std::min(.94f/k,6.65f*strength*size*sqrtf(s.sea));
        if(amplitude<.01f)return;
        for(int j=0;j<SET_SLOTS;j++)if(s.packet[j].w==0){
            s.origin[j]={s.x,s.z,sinf(heading),cosf(heading)};
            s.packet[j]={0,k,sqrtf(9.81f/k),amplitude};
            lockout=6;
            if(manual)countdown=std::max(countdown,12.f);
            return;
        }
    }
    void resetWaves(){
        variance=.5f;
        for(auto& gain:bandGain)gain=1;
        height=1;variation=.55f;breaking=.65f;frequency=2;
        countdown=9;lockout=0;
        for(auto& packet:scene.packet)packet={};
    }
    void adjustFrequency(int delta){
        int previous=frequency;
        frequency=std::clamp(frequency+delta,0,4);
        if(previous==frequency)return;
        if(!previous)countdown=9;
        countdown=std::min(countdown,.55f*intervals[frequency]);
    }
    void stepSets(float dt){
        auto& s=scene;
        lockout-=dt;
        for(auto& packet:s.packet)if(packet.w>0){
            packet.x+=dt;
            if(packet.x>=18)packet={};
        }
        if(frequency&&variation>.001f){
            countdown-=dt;
            if(countdown<=0&&lockout<=0){
                launch(false);
                countdown=intervals[frequency]*(.78f+.44f*randomSet());
            }
        }
        float response=1-expf(-dt*2.5f);
        float fade=1-expf(-dt*1.8f);
        s.waveMix.x+=(variance-s.waveMix.x)*fade;
        s.waveMix.y+=(bandGain[0]-s.waveMix.y)*fade;
        s.waveMix.z+=(bandGain[1]-s.waveMix.z)*fade;
        s.waveMix.w+=(bandGain[2]-s.waveMix.w)*fade;
        s.sea+=(height-s.sea)*response;
        s.surf.x+=(breaking-s.surf.x)*response;
        s.surf.y=(.39f+.85f*s.surf.x)/sqrtf(std::max(1.f,s.sea*(1+.92f*s.storm)));
        s.surf.z=0;
        for(auto& packet:s.packet)if(packet.w>0)s.surf.z++;
    }
    float setHeight(float px,float pz)const{
        float sum=0;
        for(int j=0;j<SET_SLOTS;j++){
            auto a=scene.packet[j],o=scene.origin[j];
            if(a.w<=0)continue;
            float u=(px-o.x)*o.z+(pz-o.y)*o.w;
            float v=(px-o.x)*o.w-(pz-o.y)*o.z;
            // Take the upper surface where the lip doubles back. A sloped
            // clearance margin makes the camera start rising before contact.
            float top=-100;
            for(int m=-32;m<=32;m++){
                float q=.43f*m;
                V4 shape=packetProfile(u+q,v,a,scene.surf.x);
                top=std::max(top,shape.y-.44f*fabsf(q+shape.x));
            }
            sum+=top;
        }
        return sum;
    }
    Flight(){
        std::mt19937 rng(731);
        auto rand01=[&](){return (rng()>>8)*(1.f/16777216.f);};
        // Jitter logarithmic wavenumbers continuously. Long swells arrive from
        // a narrower arc than wind chop. No rounding to texture harmonics.
        auto band=[&](int first,int count,float longest,float shortest,float steepness){
            float power=0,narrowPower=0;
            for(int i=0;i<count;i++){
                float u=(i+rand01())/count;
                float k=tau/longest*powf(longest/shortest,u);
                float spread=.27f+.60f*sqrtf(k/(k+1.1f));
                float angle=.37f+.16f*sinf(2.1f*logf(k))+
                    spread*sqrtf(-2*logf(1-rand01()))*cosf(tau*rand01());
                float strength=steepness*(.65f+.66f*rand01());
                if(first==0)strength*=.37f+.73f*SkyClock::smooth(u/.31f);
                float q=(u-.38f)/.135f;
                auto& wave=waves[first+i];
                wave={sinf(angle)*k,cosf(angle)*k,tau*rand01(),sqrtf(9.81f*k),strength/k,.06f+.94f*expf(-.5f*q*q)};
                power+=wave.amp*wave.amp;
                narrowPower+=wave.amp*wave.amp*wave.narrow*wave.narrow;
            }
            float norm=sqrtf(power/narrowPower);
            for(int i=0;i<count;i++)waves[first+i].narrow*=norm;
        };
        band(0,LONG_COUNT,66,5.2f,.0195f);
        band(LONG_COUNT,CHOP_COUNT,5.2f,1.22f,.023f);
        band(LONG_COUNT+CHOP_COUNT,FINE_COUNT,1.22f,.265f,.027f);
    }
    void reset(){
        altitude=4;vx=vy=vz=rideOffset=0;cruise=tour=tracking=orbit=following=false;
        clearView();
        scene.pitch=-.024f;scene.yaw=scene.x=scene.z=0;scene.zoom=1.08f;
    }
    void trackSchool(){
        if(tracking){tracking=false;return;}
        reset();
        tracking=true;guidedTime=0;
        scene.zoom=.82f;
        scene.yaw=tau*.25f-SCHOOL_ANGLE(scene.time)-.19f;
        scene.pitch=.54f;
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
        s.quality.x=lifeMode==0?0:lifeMode==2?1.35f:.12f+1.1f*s.night;
        stepSets(dt);
        float scale=s.sea*(1+.92f*s.storm);
        float narrow=std::max(0.f,1-2*s.waveMix.x);
        float groups=std::max(0.f,2*s.waveMix.x-1);
        float gains[]={s.waveMix.y*scale,s.waveMix.z*sqrtf(scale)*(1-.65f*narrow),
                       s.waveMix.w*sqrtf(scale)*(1-.82f*narrow)};
        for(int i=0;i<modes;i++){
            auto& w=waves[i];
            int band=i<LONG_COUNT?0:i<LONG_COUNT+CHOP_COUNT?1:2;
            float amp=w.amp*gains[band]*sqrtf(1+narrow*(w.narrow*w.narrow-1));
            // Keep large waves and camera motion independent of audio.
            s.spectrum[i]={w.kx,w.kz,fmodf(w.phase+s.time*w.speed,tau),amp};
        }
        currents.step(s,dt);
        float shotDt=dt*rate();
        guidedTime+=shotDt;
        float t=fmodf(s.time,13.f);
        s.flash=s.storm*s.storm*(expf(-6*fabsf(t-4.f))+ .52f*expf(-7*fabsf(t-4.48f)));
        float forward=keys['W']-keys['S'], right=keys['D']-keys['A'];
        if(forward||right)cruise=tour=tracking=orbit=false;
        if(guided()&&(keys['E']||keys['Q']))holdHeight=true;
        float pathHeight=altitude;
        if(tracking){
            float rise=.5f-.5f*cosf(guidedTime*.29f);
            pathHeight=4+4.6f*rise;
            pathYaw=tau*.25f-SCHOOL_ANGLE(s.time)-.19f+.11f*sinf(guidedTime*.26f);
        }
        if(orbit){
            orbitTime+=shotDt;
            pathYaw=-.64f+.24f*orbitTime;
            pathHeight=2.25f+1.5f*(1-cosf(.38f*orbitTime));
            s.x=currents.centerX-3.1f*sinf(pathYaw);
            s.z=currents.centerZ-3.1f*cosf(pathYaw);
        }
        if(tour){
            tourTime+=shotDt;
            float rise=.5f-.5f*cosf(tourTime*.158f);
            pathHeight=1.7f+43*rise*rise;
            pathYaw+=shotDt*(.061f*sinf(tourTime*.27f)+.025f);
            float targetPitch=.018f+.46f*rise*rise+.045f*sinf(tourTime*.34f);
            pathPitch+=(targetPitch-pathPitch)*(1-expf(-shotDt*.9f));
            forward=.65f+.34f*rise;
        }
        if(guided()&&!holdHeight)altitude+=(pathHeight-altitude)*(1-expf(-shotDt*.88f));
        if(cruise)forward=.74f;
        float speed=(keys[VK_SHIFT]?34.f:keys[VK_CONTROL]?1.6f:7.f);
        float k=speed/std::max(1.f,sqrtf(forward*forward+right*right));
        // Panning during a tour does not steer the flight path.
        float course=tour?pathYaw:s.yaw;
        if(tour||cruise)k*=rate();
        float sn=sinf(course),cs=cosf(course);
        float follow=1-expf(-dt*8);
        vx+=(k*(forward*sn+right*cs)-vx)*follow;
        vz+=(k*(forward*cs-right*sn)-vz)*follow;
        vy+=((keys['E']-keys['Q'])*speed*.72f-vy)*follow;
        s.x+=dt*vx;s.z+=dt*vz;
        altitude=std::clamp(altitude+dt*vy,.86f,240.f);
        if(guided())s.yaw=pathYaw+pan;
        for(auto& pulse:s.pulses){pulse.z+=dt;if(pulse.z>6)pulse.w=0;}
        cooldown-=dt;
        baseline+=(beat-baseline)*(1-expf(-dt*2.8f));
        if(automatic&&beat>baseline+.12f&&cooldown<=0){
            pulse(mix*(.27f+.53f*beat),18+6*sinf(s.time*1.87f),.48f*sinf(s.time*2.31f));
            cooldown=.72f;
        }
        // Estimate the displaced surface under the eye for camera clearance.
        float px=s.x,pz=s.z,h=0;
        for(int pass=0;pass<3;pass++){
            float dx=0,dz=0;h=0;
            float swellGain=groupGain(px,pz,s.time,groups,0);
            float chopGain=groupGain(px,pz,s.time,groups,1);
            for(int i=0;i<LONG_COUNT+CHOP_COUNT;i++){
                auto w=s.spectrum[i];
                w.w*=i<LONG_COUNT?swellGain:chopGain;
                float a=px*w.x+pz*w.y+w.z;
                float b=w.w*cosf(a)*s.surf.y/sqrtf(w.x*w.x+w.y*w.y);
                h+=w.w*sinf(a);dx+=b*w.x;dz+=b*w.y;
            }
            px=s.x-dx;pz=s.z-dz;
        }
        float set=setHeight(px,pz);
        float lift=std::max(0.f,set);
        float ride=h*expf(-.36f*(altitude-.86f))+set*expf(-.19f*(altitude-.86f));
        // Marine cameras stay level above mean sea level. Only climb when
        // required for clearance, then ease back to the requested altitude.
        bool marine=orbit||tracking;
        float target=std::max(h+set+.78f+.17f*lift,marine?altitude:altitude+ride);
        if(!marine)target+=.045f*sinf(s.time);
        if(following&&(marine||s.surf.z>0||fabsf(rideOffset)>.002f)){
            // Smooth the ride down the back, but never ease through the lip.
            float filtered=s.y+(target-s.y)*(1-expf(-dt*(target>s.y?10.f:4.f)));
            float fade=marine||s.surf.z>0?1-SkyClock::smooth((altitude-7)/9):0;
            float diff=std::max(h+set+.64f,filtered)-target;
            rideOffset=fade*diff+(1-fade)*rideOffset*expf(-dt*8);
            target+=rideOffset;
        }
        s.y=target;
        if(guided()){
            if(marine)pathPitch=orbit?atan2f(s.y+1.57f,3.1f):atan2f(s.y+.8f,8.f);
            s.pitch=std::clamp(pathPitch+tilt,-1.54f,1.565f);
            tilt=s.pitch-pathPitch;
        }
        following=true;
    }
} flight;
