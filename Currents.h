#pragma once
// Persistent tracers in a moving current. The longer waves supply horizontal
// orbital velocity at depth. Two broad eddies and wind drift carry whole groups.
struct JellyCurrent {
    struct Tracer {
        float x,z,size,depth,tint,phase,pulseRate;
        float vx=0,vz=0,heading=0,lagX=0,lagZ=0;
    };
    Tracer bodies[JELLY_COUNT]{};
    float centerX=0,centerZ=0;
    JellyCurrent(){
        std::mt19937 rng(853);
        auto random=[&](){return (rng()>>8)/16777216.f;};
        for(int i=0;i<JELLY_COUNT;i++){
            int group=i/3,member=i%3;
            auto& j=bodies[i];
            if(!member){
                j.x=(group%5-2)*24.f+12*(random()-.5f);
                j.z=(group/5-2)*24.f+12*(random()-.5f);
            }else{
                float angle=random()*tau;
                j.x=bodies[i-member].x+4*cosf(angle);
                j.z=bodies[i-member].z+4*sinf(angle);
            }
            j.size=(.58f+.32f*random())*(member==0?1.f:member==1?.67f:.82f);
            j.depth=1.45f+.65f*j.size+.59f*random();
            j.tint=random();j.phase=tau*random();j.pulseRate=1.66f+.66f*random();
            j.heading=.8f+random()-.5f;
        }
        auto& leader=bodies[HOME_JELLY];
        centerX=leader.x=-2.6f;centerZ=leader.z=6.6f;
        leader.size=.76f;leader.tint=.18f;leader.depth=2.03f;
        auto& companion=bodies[HOME_JELLY+1];companion.x=1.3f;companion.z=4.45f;companion.tint=.92f;
        auto& deep=bodies[HOME_JELLY+2];deep.x=-6.4f;deep.z=9;deep.depth=2.94f;
    }
    void step(Scene& s,float dt){
        // Wavenumbers and angular speeds are shared by all tracers.
        constexpr int count=80;
        float k[count],speed[count];
        for(int i=0;i<count;i++){
            auto w=s.spectrum[i];
            k[i]=sqrtf(w.x*w.x+w.y*w.y);
            speed[i]=sqrtf(9.81f/std::max(k[i],.001f))*w.w;
        }
        for(int i=0;i<JELLY_COUNT;i++){
            auto& j=bodies[i];
            float t=s.time;
            j.phase=fmodf(j.phase+dt*j.pulseRate,tau);
            float depth=j.depth+.14f*sinf(.27f*t+j.tint*tau)+.04f*sinf(j.phase-.9f);
            // Shear varies with depth, so neighbouring animals drift together
            // but separate gradually. Wind and the sea state feed the motion.
            float wind=(1+.55f*s.storm)*(.77f+.23f*s.waveMix.y);
            float u=(.18f+.23f*cosf(.16f*j.z-.12f*t)+.13f*sinf(.064f*j.z+.23f*t))*wind;
            float v=(.21f-.18f*sinf(.16f*j.x+.10f*t)+.16f*cosf(.11f*j.x-.19f*t))*wind;
            float wx=0,wz=0;
            for(int m=0;m<count;m++){
                auto w=s.spectrum[m];
                float a=speed[m]*expf(-k[m]*depth)*sinf(w.x*j.x+w.y*j.z+w.z);
                wx+=a*w.x;wz+=a*w.y;
            }
            float gain=groupGain(j.x,j.z,t,std::max(0.f,2*s.waveMix.x-1),0);
            for(int m=0;m<SET_SLOTS;m++){
                auto w=s.packet[m],o=s.origin[m];
                if(w.w<=0)continue;
                float x=j.x-o.x,z=j.z-o.y;
                float along=x*o.z+z*o.w,across=x*o.w-z*o.z;
                float q=packetProfile(along,across,w,s.surf.x).y;
                float push=std::tanh(q*.48f)*expf(-w.y*depth);
                wx-=o.z*push;wz-=o.w*push;
            }
            float orbital=.57f*gain/sqrtf(1+.42f*(wx*wx+wz*wz));
            float shear=1.22f-.12f*depth;
            u=u*shear+orbital*wx;v=v*shear+orbital*wz;
            float impulse=.085f*std::max(0.f,cosf(j.phase));
            float response=1-expf(-dt*(2.15f-.6f*j.size));
            j.vx+=(u+impulse*sinf(j.heading)-j.vx)*response;
            j.vz+=(v+impulse*cosf(j.heading)-j.vz)*response;
            j.x+=dt*j.vx;j.z+=dt*j.vz;
            float turn=remainderf(atan2f(j.vx,j.vz)-j.heading,tau);
            float speedXZ=sqrtf(j.vx*j.vx+j.vz*j.vz);
            j.heading+=dt*std::clamp(2.6f*speedXZ*turn,-.85f,.85f);
            float trail=1-expf(-dt*1.18f);
            j.lagX+=(j.vx-j.lagX)*trail;j.lagZ+=(j.vz-j.lagZ)*trail;
            s.jellyPose[i]={j.x,j.z,depth,j.size};
            s.jellyAxis[i]={sinf(j.heading),cosf(j.heading),j.phase,j.tint};
            s.jellyWake[i]={j.lagX,j.lagZ,j.vx,j.vz};
        }
        // Frame the drifting group with a slight delay so the viewer sees
        // the current move the animal even during an orbit.
        auto& lead=bodies[HOME_JELLY];
        centerX+=(lead.x-centerX)*(1-expf(-dt*1.2f));
        centerZ+=(lead.z-centerZ)*(1-expf(-dt*1.2f));
    }
};
