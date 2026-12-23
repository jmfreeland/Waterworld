// Each level samples a moving window of one continuous world-space spectrum.
// Quantizing the origin keeps texels and the first four mip levels stationary.
Texture2D<float4> deep:register(t7);
float2 fieldOrigin(float2 center,float spacing){
    float jump=spacing*SNAP_CELLS;
    return floor(center/jump+.5)*jump;
}
float2 fieldUV(float2 p,float spacing){
    return .5+(p-fieldOrigin(eye.xz,spacing))/(FIELD_SIZE*spacing);
}
float2 fieldPoint(float2 pixelPos,float spacing){
    return fieldOrigin(eye.xz,spacing)+(pixelPos-FIELD_SIZE*.5)*spacing;
}
float influence(float distanceXZ,float spacing){
    float range=length(float2(distanceXZ,eye.y));
    return 1-smoothstep(spacing==LONG_STEP?.32:.18,.465,range/(FIELD_SIZE*spacing));
}
float mip(float footprint,float spacing){
    return log2(max(1,footprint/spacing));
}
// Fade the previous breaking history at newly exposed edges instead of
// wrapping old whitecaps onto the opposite side when the window moves.
float history(float2 p,float spacing){
    float2 uv=.5+(p+dt*float2(.16,.43)-fieldOrigin(previousEye,spacing))/(FIELD_SIZE*spacing);
    float2 border=abs(uv-.5);
    float valid=1-smoothstep(.479,.499,max(border.x,border.y));
    return swell.SampleLevel(edgeSampler,uv,0).w*valid*exp(-dt*.65);
}
float3 displacement(float2 p,int start,int count,out float3 jac){
    float3 disp=0;
    jac=float3(1,1,0);
    [loop]for(int j=start;j<start+count;j++){
        float4 w=spectrum[j];
        float s,c;
        sincos(dot(p,w.xy)+w.z,s,c);
        float2 d=normalize(w.xy);
        float a=surf.y*w.w;
        disp+=float3(d.x*c*a,s*w.w,d.y*c*a);
        jac-=s*a*d.xyx*w.xyy;
    }
    float gain=groupGain(p.x,p.y,time,saturate(2*waveMix.x-1),start==0?0:1);
    float dx=ddx(gain)/(start==0?LONG_STEP:CHOP_STEP);
    float dz=ddy(gain)/(start==0?LONG_STEP:CHOP_STEP);
    jac=lerp(float3(1,1,0),jac,gain)+float3(disp.x*dx,disp.z*dz,.5*(disp.x*dz+disp.z*dx));
    return disp*gain;
}
float4 longField(float4 pos:SV_Position):SV_Target{
    float2 p=fieldPoint(pos.xy,LONG_STEP);
    float3 jac;
    float3 disp=displacement(p,0,LONG_COUNT,jac);
    float3 extra=0;
    float lip=0;
    if(surf.z>0){
        [unroll]for(int j=0;j<SET_SLOTS;j++){
            if(packet[j].w<=0)continue;
            float2 delta=p-origin[j].xy;
            float2 dir=origin[j].zw;
            float along=dot(delta,dir),across=dot(delta,float2(dir.y,-dir.x));
            float4 crest=packetProfile(along,across,packet[j],surf.x);
            extra+=float3(crest.x*dir.x,crest.y,crest.x*dir.y);
            lip=max(lip,crest.z);
        }
    }
    disp+=extra;
    float2 tx=ddx(extra.xz)/LONG_STEP,tz=ddy(extra.xz)/LONG_STEP;
    jac+=float3(tx.x,tz.y,.5*(tx.y+tz.x));
    float det=jac.x*jac.y-jac.z*jac.z;
    float birth=max(smoothstep(.04,.56,lip),surf.x*(1-smoothstep(.37,.68,det)));
    return float4(disp,max(birth,history(p,LONG_STEP)));
}
float4 largeField(float4 pos:SV_Position):SV_Target{
    float2 p=fieldPoint(pos.xy,CHOP_STEP);
    float3 jac;
    float3 disp=displacement(p,LONG_COUNT,CHOP_COUNT,jac);
    // Include the compression from long waves when seeding near-field foam.
    float2 uv=fieldUV(p,LONG_STEP);
    float2 dx=float2(1./FIELD_SIZE,0),dz=dx.yx;
    float2 tx=deep.SampleLevel(edgeSampler,uv+dx,0).xz-deep.SampleLevel(edgeSampler,uv-dx,0).xz;
    float2 tz=deep.SampleLevel(edgeSampler,uv+dz,0).xz-deep.SampleLevel(edgeSampler,uv-dz,0).xz;
    jac+=float3(tx.x,tz.y,.5*(tx.y+tz.x))/(2*LONG_STEP);
    float det=jac.x*jac.y-jac.z*jac.z;
    float birth=saturate(1.54*surf.x)*(1-smoothstep(.30,.63,det));
    if(surf.z>0)birth=max(birth,deep.SampleLevel(edgeSampler,uv,0).w);
    return float4(disp,max(birth,history(p,CHOP_STEP)));
}
float4 fineField(float4 pos:SV_Position):SV_Target{
    float2 p=fieldPoint(pos.xy,FINE_STEP);
    float3 v=0;
    [loop]for(int j=LONG_COUNT+CHOP_COUNT;j<LONG_COUNT+CHOP_COUNT+FINE_COUNT;j++){
        float4 w=spectrum[j];
        float s,c;
        sincos(dot(p,w.xy)+w.z,s,c);
        v+=float3(s,c*w.xy)*w.w;
    }
    return float4(v*groupGain(p.x,p.y,time,saturate(2*waveMix.x-1),2),1);
}
float4 sampleDisplacement(float2 p,float footprint){
    float d=length(p-eye.xz);
    float4 longW=deep.SampleLevel(edgeSampler,fieldUV(p,LONG_STEP),mip(footprint,LONG_STEP))*influence(d,LONG_STEP);
    float blend=influence(d,CHOP_STEP);
    if(blend>0){
        float4 chop=swell.SampleLevel(edgeSampler,fieldUV(p,CHOP_STEP),mip(footprint,CHOP_STEP));
        longW.xyz+=blend*chop.xyz;
        longW.w=lerp(longW.w,chop.w,blend);
    }
    return longW;
}
float3 waveNormal(float2 p,float footprint,float spacing,Texture2D<float4> field){
    float2 uv=fieldUV(p,spacing);
    float lod=mip(footprint,spacing);
    float reach=.72*exp2(lod);
    float2 dx=float2(reach/FIELD_SIZE,0),dz=dx.yx;
    float3 tx=field.SampleLevel(edgeSampler,uv+dx,lod).xyz-field.SampleLevel(edgeSampler,uv-dx,lod).xyz;
    float3 tz=field.SampleLevel(edgeSampler,uv+dz,lod).xyz-field.SampleLevel(edgeSampler,uv-dz,lod).xyz;
    float stepWidth=2*spacing*reach;
    tx.x+=stepWidth;tz.z+=stepWidth;
    return cross(tz,tx)/(stepWidth*stepWidth);
}
