// Shared parametric wave profile for camera clearance and GPU displacement.
// u increases away from the approaching front, v runs along its crest.
#ifdef __cplusplus
#define RESULT V4
#define MAKE_PROFILE(a,b,c,d) V4{a,b,c,d}
#define PACK V4

#else
#define RESULT float4
#define MAKE_PROFILE(a,b,c,d) float4(a,b,c,d)
#define PACK float4

#endif

float ramp01(float x){
#ifdef __cplusplus
    x=std::clamp(x,0.f,1.f);
#else
    x=saturate(x);
#endif
    return x*x*(3.f-2.f*x);
}
RESULT packetProfile(float u,float v,PACK shape,float curl){
    float age=shape.x, k=shape.y, speed=shape.z, height=shape.w;
    float travel=speed*(age-6.f);
    float carrier=u+travel;
    float group=u+.5f*travel;
    float width=v/78.f;
    float range=group*k*.17f;
    float envelope=exp(-range*range-width*width)*(.93f+.07f*cos(v*.123f+.46f*age));
    float amplitude=height*envelope*ramp01(age*.55f)*ramp01((18.f-age)*.3f);
    // The main peak steepens in patches, starting at one end of the crest.
    float bend=.19f*sin(v*.087f)+.08f*sin(v*.213f-.35f*age);
    float theta=k*carrier+bend;
    float c=cos(theta), s=sin(theta);
    float steep=amplitude*k;
    float localAge=age-v*.044f+.35f*sin(.18f*v);
    float plunge=curl*ramp01((steep-.22f)*3.3f)*ramp01((localAge-1.45f)*.72f)*
        (1.f-ramp01((localAge-5.35f)*.44f));
    float rim=exp(6.4f*(c-1.f)-1.18f*s-.11f);
    float overturn=plunge*rim;
    float horizontal=-amplitude*((.37f+.40f*curl)*s+1.10f*overturn);
    float vertical=amplitude*(c+.14f*(2.f*c*c-1.f)+overturn*(.11f+.72f*s));
    return MAKE_PROFILE(horizontal,vertical,overturn,steep);
}
#undef MAKE_PROFILE
#undef RESULT
#undef PACK

// Moving envelopes modulate each size band independently. The two longer
// bands are evaluated here on both CPU (eye clearance) and GPU (surface).
float groupGain(float x,float z,float t,float intensity,int band){
    if(intensity<=0.f)return 1.f;
    float scale=band==0?1.f:(band==1?2.7f:5.1f);
    float phase=2.31f*band;
    float travel=t*sqrt(scale);
    float groups=.46f*sin((.031f*x+.057f*z)*scale-.22f*travel+phase)
                +.33f*sin((-.069f*x+.035f*z)*scale-.263f*travel+1.7f+phase)
                +.21f*cos((.083f*x+.019f*z)*scale-.196f*travel-phase);
    float spread=intensity*(band==0?.94f:.76f);
    return (1.f+spread*groups)/sqrt(1.f+.183f*spread*spread);
}
