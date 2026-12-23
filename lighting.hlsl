// Distances in the clear atmosphere are kilometres. Cloud and ocean positions are metres.
Texture2D<float4> airTable:register(t5);
Texture2D<float4> cloudShade:register(t6);
static const float3 betaR=float3(.0058,.01355,.0331);
static const float betaM=.0046;
static const float3 ozone=float3(.00065,.00188,.000085);
float phaseHG(float mu,float g){
    float m=max(.0001,1+g*g-2*g*mu);
    return (1-g*g)/ (4*pi*m*sqrt(m));
}
float3 attenuation(float height,float mu){
    float2 path=float2(8,1.2)*exp(-height/float2(8,1.2))/sqrt(mu*mu+float2(.00155,.00025));
    float oxygen=14*saturate((32-height)/17)/sqrt(mu*mu+.006);
    return exp(-betaR*path.x-betaM*path.y-ozone*oxygen);
}
float3 lightColor(){
    float3 color=attenuation(.56,max(.019,sun.y));
    return solar.y>=0?color/max(.16,color.r):float3(.44,.67,1);
}
// Clear sky lookup parameterized by view elevation and angular distance to the light.
float4 air(float4 pos:SV_Position):SV_Target{
    float elevation=max(.019,solar.y);
    float mu=cos(pi*pos.x/256);
    float h=pow(pos.y/128,2);
    float radius=6371+eye.y*.001;
    float limit=sqrt(radius*radius*h*h+(6451-radius)*(6451+radius))-radius*h;
    float3 opt=0,molecules=0,aerosol=0;
    float start=0;
    [loop]for(int j=0;j<28;j++){
        float t=(j+1)/28.;
        float stop=limit*t*t,ds=stop-start;
        float d=.5*(start+stop);
        float z=eye.y*.001+d*h+d*d*(1-h*h)/(2*radius);
        float solarCos=saturate((radius*elevation+d*mu)/(6371+z));
        float2 rho=exp(-z/float2(8,1.2));
        float3 depth=(betaR*rho.x+betaM*rho.y+ozone*saturate(1-abs(z-23)/14))*ds;
        float3 flux=exp(-opt-.5*depth)*attenuation(z,solarCos)*ds;
        molecules+=flux*rho.x;
        aerosol+=flux*rho.y;
        opt+=depth;
        start=stop;
    }
    float rayleigh=3*(1+mu*mu)/(16*pi);
    float3 single=molecules*betaR*rayleigh+aerosol*betaM*.86*phaseHG(mu,.79);
    float3 multiple=(1-exp(-opt))*float3(.042,.064,.105)*(.52+.48*elevation);
    return float4((single*lerp(12,7,sqrt(elevation))+multiple)*lerp(float3(1,.65,.83),float3(.79,.92,1),smoothstep(.04,.28,elevation)),1);
}
float vn(float3 p){return volume.SampleLevel(repeatSampler,p/64,0).x;}
float cell(float3 p){return volume.SampleLevel(repeatSampler,p/64,0).y;}
float3 aurora(float3 r){
    float3 color=0;
    [loop]for(int i=0;i<26;i++){
        float h=1+i*.022;
        float2 p=r.xz*h/(r.y+.16)+eye.xz*.0002;
        float ribbon=p.y+.63*sin(p.x*1.8+time*.12)+.45*noise(p*.92+time*.032);
        float curtain=pow(saturate(1-abs(frac(ribbon*.43+.14)-.5)*5),2);
        float striation=noise(float2(p.x*54+ribbon,time*.24));
        float weight=curtain*(.13+striation)*exp(-.115*i)*smoothstep(0,3,i+1);
        color+=lerp(float3(.016,.69,.44),float3(.46,.078,1),i/22.)*weight;
    }
    return color*(.093+.052*mid+.036*hi)*smoothstep(.045,.23,r.y)*(1-storm);
}
static const float bottom=620,thickness=640;
float3 advect(float3 world){
    return world+float3(2.6,0,5.4)*cloudTime;
}
// A broad weather field organizes denser cells. The base is flatter than the tops.
float cloudShape(float3 p,float y){
    float coverage=lerp(cover,.715,storm);
    // Advect the broad front, convective updrafts and eroding edges at different rates.
    float weather=vn(float3(p.x*.00066,1.7+cloudTime*.009,p.z*.00066));
    float3 q=p*.0021+float3(.27,0,.36)*y*y;
    float lift=vn(q*.57+float3(2,-cloudTime*.014,1))-.5;
    q.y+=.46*lift;
    q.xz+=y*y*float2(.34*sin(cloudTime*.031),.23*sin(cloudTime*.024));
    float base=.46*vn(q)+.34*cell(q*6.6+float3(.013,-.054,.019)*cloudTime)
               +.2*vn(q*2.48-float3(.003,.024,.01)*cloudTime);
    float fill=base+.46*(weather-.5)+.17*lift+.67*(coverage-.5)-.24*(1-smoothstep(.0,.22,coverage));
    float profile=.35*(1-smoothstep(0,.13,y))+.31*y*y;
    return (fill-.408-profile)*6.2;
}
float cloudDensity(float3 p,float y){
    float b=cloudShape(p,y);
    if(b<-.12)return 0;
    float3 u=p*.061+float3(0,-.18,.05)*cloudTime;
    float rough=.54*cell(u)+.29*cell(u*2.71)+.17*vn(u*1.19);
    return saturate(b+(rough-.53)*1.52);
}
// Cache the incident beam at sea level, shared by the ocean and scattering below clouds.
float4 shadowMap(float4 pos:SV_Position):SV_Target{
    float2 p=(pos.xy/512-.5)*12288+eye.xz;
    float depth=0;
    [loop]for(int i=0;i<24;i++){
        float y=(i+.5)/24;
        float3 samplePos=float3(p.x,0,p.y)+sun*((bottom+thickness*y)/max(.052,sun.y));
        depth+=saturate(cloudShape(advect(samplePos),y)-.06);
    }
    return exp(-depth*.24/max(.052,sun.y));
}
float groundLight(float2 p){
    return cloudShade.SampleLevel(edgeSampler,(p-eye.xz)/12288+.5,1).x;
}
float shafts(float3 r,float jitter){
    float path=min(4900,(bottom-eye.y)/max(.01,r.y));
    float total=0;
    [loop]for(int j=0;j<(int)shaftSteps;j++){
        float3 p=eye+r*path*((j+jitter)/shaftSteps);
        float2 projected=p.xz-sun.xz*(p.y/max(.052,sun.y));
        total+=groundLight(projected);
    }
    return total*(1-exp(-path*.00054))/shaftSteps;
}
float lightingDepth(float3 p,float y){
    float tauL=0;
    float stride=43,travel=0;
    [unroll]for(int j=0;j<5;j++){
        float d=travel+.5*stride;
        float height=y+d*sun.y/thickness;
        if(height<1)tauL+=saturate(cloudShape(p+sun*d,height)-.045)*stride;
        travel+=stride;
        stride*=1.86;
    }
    return tauL*.009;
}
float cirrus(float3 r){
    float2 uv=(eye.xz+float2(11,3)*cloudTime)*.00034+r.xz*(2.6/(r.y+.044));
    uv=float2(uv.x-.55*uv.y,uv.y*2.3);
    uv.y+=1.45*noise(uv*.46+cloudTime*.008);
    float f=.51*noise(uv)+.26*noise(uv*2.7)+.15*noise(uv*6.1)+.08*noise(uv*16);
    return smoothstep(.46,.82,f)*smoothstep(.035,.19,r.y)*(.11+.56*cover)*(1-storm);
}
// A faint band of stellar dust behind the aurora. Use directions to avoid a polar seam.
float galacticLatitude(float3 r){
    return dot(r,normalize(float3(.78,-.6,.4)));
}
float3 starDirection(float3 r){
    float3 axis=normalize(float3(.96,-.75,-.28));
    float a=solar.w+1.82;
    return r*cos(a)+cross(axis,r)*sin(a)+axis*dot(axis,r)*(1-cos(a));
}
float3 stellarDust(float3 r){
    r=starDirection(r);
    float lat=galacticLatitude(r);
    float wisps=.43*vn(r*9)+.31*vn(r*25)+.18*vn(r*58)+.08*vn(r*135);
    float belt=exp(-abs(lat)*8);
    float dust=1-.85*exp(-abs(lat+(wisps-.5)*.47)*48);
    float3 tint=lerp(float3(.053,.067,.137),float3(.16,.081,.068),wisps);
    return tint*belt*pow(wisps,2)*dust*smoothstep(.025,.27,r.y);
}
// Wind-driven banks confined to the first few metres above the waves.
// Scatter the local sky and a narrow forward lobe into the viewing ray.
float3 seaMist(float3 background,float3 r,float range,float3 ambient){
    if(mist<.001)return background;
    float reach=min(950,range);
    if(r.y>0)reach=min(reach,max(0,32-eye.y)/max(.001,r.y));
    if(reach<2 || (eye.y+r.y*reach>32 && r.y<=0))return background;
    float start=r.y<0?max(0,(eye.y-32)/max(.001,-r.y)):0;
    float stride=(reach-start)/fogSteps;
    float optical=0;
    [loop]for(int i=0;i<(int)fogSteps;i++){
        float3 pos=eye+r*(start+(i+.5)*stride);
        float3 q=float3((pos.xz+cloudTime*float2(.62,1.26))*.008,max(0,pos.y)*.062);
        float bank=.68*vn(q)+.32*vn(q*2.8+cloudTime*.009);
        float density=smoothstep(.34,.76,bank)*exp(-max(0,pos.y)*.145);
        optical+=density;
    }
    float opacity=1-exp(-optical*stride*mist*(.0029+.004*afterglow+.002*storm));
    float highlight=pow(saturate(dot(r,sun)),16);
    float3 silver=lightColor()*highlight*beamPower*(1-storm)*lerp(.48,.065,night);
    float3 scattered=ambient*.71+silver+lerp(float3(.12,.125,.15),float3(.006,.014,.033),night);
    return lerp(background,scattered,opacity);
}
float4 atmosphere(float4 pos:SV_Position):SV_Target{
    float2 a=(pos.xy/float2(2048,512)-float2(.5,0))*float2(tau,pi*.5);
    float3 r=float3(sin(a.x)*cos(a.y),sin(a.y),cos(a.x)*cos(a.y));
    float mu=clamp(dot(r,sun),-1,1),h=r.y,d=length(r+solar.xyz);
    float3 beam=lightColor();
    float3 daylight=airTable.SampleLevel(edgeSampler,float2(acos(clamp(dot(r,solar.xyz),-1,1))/pi,sqrt(h)),0).rgb;
    float3 moonSky=lerp(float3(.036,.066,.138),float3(.001,.003,.014),1-exp(-8*h));
    moonSky+=float3(.44,.67,1)*(.19*exp(-d*6)+.78*exp(-d*27));
    if(night>.001)moonSky+=aurora(r)+stellarDust(r);
    // Horizon afterglow remains on the solar side after the moon has risen.
    float west=saturate(.5+.5*dot(r,solar.xyz));
    float band=exp(-h*6)*pow(west,5);
    float3 twilight=lerp(float3(.016,.026,.087),float3(.22,.081,.126),exp(-h*5));
    twilight+=float3(.89,.176,.044)*band;
    float dusk=1-smoothstep(-.092,.032,solar.y);
    float starsOut=1-smoothstep(-.19,-.051,solar.y);
    float3 base=lerp(lerp(daylight,twilight,dusk),moonSky,starsOut);
    float3 overcast=float3(.115,.152,.201)*lerp(1,.19,night)+flash*.48;
    base=lerp(base,overcast,.975*storm);
    float wisps=cirrus(r);
    base=lerp(base,base*.72+lerp(float3(.88,.36,.22),beam,beamPower)*(.62+exp(-length(r-sun)*4)*beamPower)*lerp(1,.065,night),wisps);
    float jitter=hash(pos.xy);
    float3 origin=advect(eye);
    float invH=1/max(.035,h);
    float3 start=origin+r*((bottom-eye.y)*invH);
    float3 delta=r*(thickness*invH);
    float3 C=0;
    float trans=1;
    float forward=.49+phaseHG(mu,.71)*1.28+phaseHG(mu,.92)*.14;
    float3 ambLow=lerp(float3(.078,.056,.097),float3(.091,.119,.184),smoothstep(.03,.46,sun.y));
    float3 ambHigh=lerp(float3(.58,.41,.39),float3(.46,.58,.78),smoothstep(.02,.39,sun.y));
    float3 ambientMoon=float3(.015,.028,.064);
    float3 incident=beam*(solar.y>=0?.92:.115)*beamPower*(1-.88*storm);
    [loop]for(int i=0;i<(int)cloudSteps;i++){
        float y=(i+jitter)/cloudSteps;
        float3 p=start+delta*y;
        float density=cloudDensity(p,y);
        if(density>.001){
            float optical=lightingDepth(p,y);
            float shadow=exp(-optical);
            float multi=.38*exp(-.29*optical)+.13*exp(-.085*optical);
            float3 fill=lerp(ambLow,ambHigh,smoothstep(.04,.94,y));
            fill=lerp(fill,ambientMoon*(.41+y*2.3),night);
            fill+=float3(.31,.057,.028)*afterglow*west*west*(.24+1.7*y);
            float3 lit=fill*(1-.53*storm)*(.82+beamPower*(.32*shadow-.14))+incident*(shadow*forward+multi)*(.6+.4*density);
            lit*=1-.38*storm*vn(p*.003);
            lit+=flash*float3(.46,.61,1)*(.12+2*vn(p*.004));
            float opacity=1-exp(-density*(5.8/cloudSteps)*invH);
            C+=lit*opacity*trans;
            trans*=1-opacity;
            if(trans<.008)break;
        }
    }
    float visible=smoothstep(.026,.116,h)*exp(-.026*invH);
    float stormHaze=.35+.65*vn(origin*.002+r*13);
    C*=1-storm*.37*stormHaze;
    float clear=lerp(1,trans,visible);
    float3 skyColor=C*visible+base*clear;
    float rays=shafts(r,jitter);
    float halo=phaseHG(mu,.72)*smoothstep(.007,.068,h);
    skyColor*=1-.25*beamPower*saturate(halo)*(1-rays)*(1-storm);
    skyColor+=incident*rays*(.024+.24*halo);
    skyColor=seaMist(skyColor,r,950,base);
    return float4(skyColor,(1-wisps)*lerp(1,trans,smoothstep(.02,.087,h)));
}
float2 skyUv(float3 r){
    return float2(.5+atan2(r.x,r.z)/tau,asin(saturate(r.y))*(2/pi));
}
float3 environment(float3 r,float lod){
    float4 skyLight=dome.SampleLevel(domeSampler,skyUv(r),lod);
    float d=length(r-sun);
    float disk=1-smoothstep(.013,.015,d);
    float3 glow=lightColor()*(disk*13+exp(-d*59)*1.25)*(solar.y>=0?1:.09);
    if(solar.y<0&&d<.016){
        float3 q=(r-sun)/.014;
        float detail=.49*vn(q*2.7)+.31*vn(q*6.7)+.20*vn(q*18);
        float limb=sqrt(saturate(1-dot(q,q)));
        float3 moon=float3(.95,1,1.08)*(.32+1.54*detail)*(.48+.69*limb);
        glow+=disk*(moon-1.17*lightColor());
    }
    float discPower=smoothstep(0,.016,sun.y)*(solar.y>=0?1:night);
    return skyLight.rgb+glow*skyLight.w*(1-storm)*discPower;
}
