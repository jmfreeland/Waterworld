// Optional developer utility. Uses the same renderer and simulation as the live app.
// Windows Media Foundation is only linked into this tool.
#include "main.cpp"
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#pragma comment(lib,"mfplat.lib")
#pragma comment(lib,"mfreadwrite.lib")
#pragma comment(lib,"mfuuid.lib")
constexpr UINT width=1280,height=720,fps=30;
constexpr float frameSeconds=1.f/fps;

void verifyClocks(){
    const Flight originalFlight=flight;
    const Scene initial=scene;
    const SkyClock initialClock=skyClock;
    SkyClock fast,paused;
    fast.rate=0;
    fast.wind=3;
    paused.running=false;
    paused.wind=0;
    Flight a=flight,b=flight;
    a.tour=b.tour=true;
    Scene x=scene,y=scene;
    for(int i=0;i<60*fps;i++){
        auto advance=[](SkyClock& clock,Flight& camera,Scene& s){
            skyClock=clock;scene=s;flight=camera;
            update(frameSeconds);
            clock=skyClock;s=scene;camera=flight;
        };
        advance(fast,a,x);
        advance(paused,b,y);
        if(memcmp(x.spectrum,y.spectrum,sizeof x.spectrum)||
           x.time!=y.time||x.drift!=y.drift||x.x!=y.x||x.y!=y.y||x.z!=y.z||
           x.yaw!=y.yaw||x.pitch!=y.pitch)throw E_FAIL;
        if(i==30*fps-1&&fabs(fast.hour-5.6)>.001)throw E_FAIL;
    }
    if(fabs(fast.hour-17.6)>.001||paused.hour!=17.6||
       paused.atmosphere!=0||fabs(fast.atmosphere-480)>.01)throw E_FAIL;
    scene=initial;flight=originalFlight;skyClock=initialClock;
    puts("1800 frames passed. Clock wrap, weather speeds, camera and wave spectrum verified.");
}
void verifyBreakers(){
    Flight original=flight;
    Scene initial=scene;
    SkyClock saved=skyClock;
    scene.width=1280;scene.height=720;
    wavePanel.toggle();
    auto drag=[&](int row,int x){
        if(!wavePanel.click(40+x,114+row*60)||wavePanel.dragging!=row)throw E_FAIL;
        wavePanel.dragging=-1;
    };
    drag(4,296);
    for(int i=0;i<3;i++){
        if(!wavePanel.click(40+104*i+88,418)||wavePanel.dragging!=5+i||flight.bandGain[i]!=2)throw E_FAIL;
        wavePanel.dragging=-1;
    }
    if(flight.variance!=1)throw E_FAIL;
    wavePanel.click(280,470);
    if(flight.variance!=.5f||flight.bandGain[0]!=1||flight.bandGain[1]!=1||flight.bandGain[2]!=1)throw E_FAIL;
    drag(0,296);drag(1,296);drag(2,0);drag(3,296);
    if(flight.height!=2.5f||flight.variation!=1||flight.frequency||flight.breaking!=1)throw E_FAIL;
    for(int i=0;i<450;i++)update(frameSeconds);
    if(scene.surf.z!=0)throw E_FAIL;
    wavePanel.click(120,470);
    if(scene.packet[0].w<=0)throw E_FAIL;
    float minStep=1,flatStep=1;
    auto wave=scene.packet[0];wave.x=4;
    for(int i=-60;i<60;i++){
        float u=wave.z*2+.1f*i;
        float folded=.1f+packetProfile(u+.1f,0,wave,1).x-packetProfile(u,0,wave,1).x;
        float rounded=.1f+packetProfile(u+.1f,0,wave,0).x-packetProfile(u,0,wave,0).x;
        minStep=std::min(minStep,folded);flatStep=std::min(flatStep,rounded);
    }
    if(minStep>=0||flatStep<=0)throw E_FAIL;
    wavePanel.click(280,470);
    wavePanel.click(81,522);wavePanel.click(250,522);
    if(flight.lifeMode!=2||detail.automatic)throw E_FAIL;
    wavePanel.click(81,522);wavePanel.click(250,522);
    if(flight.lifeMode!=0||!detail.automatic)throw E_FAIL;
    wavePanel.click(81,522);
    wavePanel.toggle();
    if(wavePanel.mode!=WavePanel::Compact)throw E_FAIL;
    if(wavePanel.click(120,291))throw E_FAIL;
    for(int j=0;j<4;j++){
        if(!wavePanel.click(16+18+80*j+64,108)||wavePanel.dragging!=j)throw E_FAIL;
        wavePanel.dragging=-1;
    }
    if(flight.height!=2.5f||flight.variation!=1||flight.frequency!=4||flight.breaking!=1)throw E_FAIL;
    wavePanel.click(305,35);
    if(wavePanel.mode!=WavePanel::Hidden||wavePanel.click(120,35))throw E_FAIL;
    wavePanel.toggleCompact();
    wavePanel.click(218,35);
    if(wavePanel.mode!=WavePanel::Full)throw E_FAIL;
    wavePanel.toggleCompact();
    if(wavePanel.mode!=WavePanel::Hidden)throw E_FAIL;
    flight.resetWaves();
    if(flight.height!=1||flight.frequency!=2||scene.packet[0].w!=0)throw E_FAIL;
    scene=initial;flight=original;skyClock=saved;
    flight.variation=flight.breaking=1;
    flight.altitude=.86f;
    flight.launch(true);
    float maxY=-100,maxStep=0;
    for(int i=0;i<600;i++){
        float before=scene.y;
        update(frameSeconds);
        if(!std::isfinite(scene.y))throw E_FAIL;
        if(i)maxStep=std::max(maxStep,fabsf(scene.y-before));
        maxY=std::max(maxY,scene.y);
    }
    printf("Peak eye height %.2fm, largest step %.2fm at 30 Hz\n",maxY,maxStep);
    if(maxY<4||scene.surf.z==0)throw E_FAIL;
    scene=initial;flight=original;skyClock=saved;
    flight.trackSchool();
    for(int i=0;i<180;i++)update(frameSeconds);
    if(!flight.tracking||scene.yaw<1||scene.pitch<.6f)throw E_FAIL;
    flight.keys['W']=true;
    update(frameSeconds);
    if(flight.tracking)throw E_FAIL;
    scene=initial;flight=original;skyClock=saved;
    puts("Panel, manual set, automatic set, and overhanging profile passed.");
}
void verifyGuidedCamera(){
    Flight saved=flight;
    Scene start=scene;
    SkyClock sky=skyClock;
    for(int mode=0;mode<3;mode++){
        if(mode==0)flight.toggleTour();
        if(mode==1)flight.trackSchool();
        if(mode==2)flight.orbitJelly();
        for(int i=0;i<10;i++)update(frameSeconds);
        float base=flight.altitude;
        flight.look(.51f,-.14f);
        flight.keys['E']=true;
        for(int i=0;i<28;i++)update(frameSeconds);
        flight.keys['E']=false;
        for(int i=0;i<45;i++)update(frameSeconds);
        float raised=flight.altitude;
        if(!flight.guided()||raised<base+3||fabsf(scene.yaw-flight.pathYaw-.51f)>.001f||
           fabsf(scene.pitch-flight.pathPitch+.14f)>.001f)throw E_FAIL;
        for(int i=0;i<60;i++)update(frameSeconds);
        if(fabsf(raised-flight.altitude)>.01f)throw E_FAIL;
        if(mode!=0&&fabsf(scene.y-raised)>.01f)throw E_FAIL;
        flight.keys['Q']=true;
        for(int i=0;i<18;i++)update(frameSeconds);
        if(!flight.guided()||flight.altitude>raised-1)throw E_FAIL;
        flight.keys['Q']=false;
        flight.clearView();
        update(frameSeconds);
        if(flight.holdHeight||scene.yaw!=flight.pathYaw||scene.pitch!=flight.pathPitch)throw E_FAIL;
        flight.keys['A']=true;
        update(frameSeconds);
        if(flight.guided())throw E_FAIL;
        flight=saved;scene=start;skyClock=sky;
    }
    puts("All three guided cameras passed pan, rise, hold, descent, recenter and takeover.");
}
void verifyCurrentAndControls(){
    const Flight saved=flight;
    const Scene start=scene;
    const SkyClock sky=skyClock;
    auto restore=[&](){scene=start;flight=saved;skyClock=sky;};
    scene.width=1280;scene.height=720;
    for(auto mode:{WavePanel::Compact,WavePanel::Full}){
        flight.reset();
        wavePanel.set(mode);
        int y=int(wavePanel.cameraTop())+16;
        auto choose=[&](int shot){
            if(!wavePanel.click(65+78*(shot-1),y+26)||flight.cameraMode()!=shot)throw E_FAIL;
        };
        choose(4);choose(1);choose(3);choose(2);choose(4);
        if(!wavePanel.click(140,y+65)||flight.rate()!=.25f)throw E_FAIL;
        wavePanel.slider(268);
        if(flight.rate()!=2)throw E_FAIL;
    }
    wavePanel.set(WavePanel::Hidden);
    auto advance=[&](int rate,float swell){
        restore();
        flight.toggleTour();
        flight.cameraRate=rate;
        flight.bandGain[0]=swell;
        for(int i=0;i<180;i++)update(frameSeconds);
        return scene;
    };
    Scene slow=advance(0,1),fast=advance(7,1),calm=advance(0,0);
    if(fabsf(fast.z)<2*fabsf(slow.z)||memcmp(slow.jellyPose,fast.jellyPose,sizeof slow.jellyPose)||
       memcmp(slow.spectrum,fast.spectrum,sizeof slow.spectrum))throw E_FAIL;
    auto lead=slow.jellyPose[HOME_JELLY],other=calm.jellyPose[HOME_JELLY];
    float shift=hypotf(lead.x-other.x,lead.y-other.y);
    if(!std::isfinite(shift)||shift<.02f||lead.w>.85f)throw E_FAIL;
    printf("Camera controls and speed isolation passed. Swell changed the jellyfish trajectory by %.2f m in six seconds.\n",shift);
    restore();
}
void verifyMix(){
    Scene start=scene;
    SkyClock savedSky=skyClock;
    Flight saved=flight;
    flight.frequency=0;
    update(frameSeconds);
    Scene baseline=scene;
    flight.variance=0;
    for(int j=0;j<240;j++)update(frameSeconds);
    float before=0,after=0;
    for(int i=0;i<LONG_COUNT;i++){
        before+=baseline.spectrum[i].w*baseline.spectrum[i].w;
        after+=scene.spectrum[i].w*scene.spectrum[i].w;
    }
    if(fabsf(before-after)>.001f||scene.spectrum[1].w>baseline.spectrum[1].w*.25f)throw E_FAIL;
    flight.variance=1;
    flight.bandGain[0]=0;flight.bandGain[1]=1.7f;flight.bandGain[2]=0;
    for(int j=0;j<240;j++)update(frameSeconds);
    for(int i=0;i<modes;i++){
        float gain=i>=LONG_COUNT&&i<LONG_COUNT+CHOP_COUNT?1.7f:0.f;
        if(fabsf(scene.spectrum[i].w-baseline.spectrum[i].w*gain)>.0001f)throw E_FAIL;
    }
    float lo=2,hi=0;
    for(int i=0;i<600;i++){
        float g=groupGain(5,0,i*.5f,1,0);
        lo=std::min(lo,g);hi=std::max(hi,g);
    }
    if(lo<0||hi-lo<1||groupGain(1,2,3,0,0)!=1)throw E_FAIL;
    scene=start;flight=saved;skyClock=savedSky;
    puts("Wave variance, band isolation and long-wave energy passed.");
}
void verifyDetail(){
    Scene initial=scene;
    DetailControl probe;
    probe.choose(4,true);
    for(int i=0;i<72;i++)probe.observe(8);
    if(probe.tier!=5)throw E_FAIL;
    for(int i=0;i<4;i++)probe.observe(17);
    if(probe.tier!=4)throw E_FAIL;
    for(int i=0;i<100;i++)probe.observe(13);
    if(probe.tier!=4)throw E_FAIL;
    probe.choose(7,false);
    for(int i=0;i<100;i++)probe.observe(30);
    if(scene.samples!=8||probe.tier!=7)throw E_FAIL;
    scene=initial;
    puts("Adaptive quality, hysteresis and manual lock passed.");
}
bool breakers=false,marinePreview=false;
const wchar_t* moviePath(){return marinePreview?L"MarineLife.mp4":breakers?L"Breakers.mp4":L"Evening.mp4";}
void format(IMFMediaType* type,GUID subtype){
    check(type->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));
    check(type->SetGUID(MF_MT_SUBTYPE,subtype));
    check(type->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive));
    check(MFSetAttributeSize(type,MF_MT_FRAME_SIZE,width,height));
    check(MFSetAttributeRatio(type,MF_MT_FRAME_RATE,fps,1));
    check(MFSetAttributeRatio(type,MF_MT_PIXEL_ASPECT_RATIO,1,1));
}
void film(){
    ComPtr<IMFSinkWriter> writer;
    check(MFCreateSinkWriterFromURL(moviePath(),nullptr,nullptr,&writer));
    ComPtr<IMFMediaType> input,output;
    check(MFCreateMediaType(&output));
    format(output.Get(),MFVideoFormat_H264);
    check(output->SetUINT32(MF_MT_AVG_BITRATE,8500000));
    DWORD stream;
    check(writer->AddStream(output.Get(),&stream));
    check(MFCreateMediaType(&input));
    format(input.Get(),MFVideoFormat_RGB32);
    check(writer->SetInputMediaType(stream,input.Get(),nullptr));
    check(writer->BeginWriting());
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,
        D3D11_SDK_VERSION,&dev,nullptr,&ctx));
    D3D11_TEXTURE2D_DESC d{width,height,1,1,DXGI_FORMAT_B8G8R8A8_UNORM,{1,0},
        D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET};
    ComPtr<ID3D11Texture2D> frame,copy;
    ComPtr<ID3D11RenderTargetView> target;
    check(dev->CreateTexture2D(&d,nullptr,&frame));
    check(dev->CreateRenderTargetView(frame.Get(),nullptr,&target));
    d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    check(dev->CreateTexture2D(&d,nullptr,&copy));
    Ocean ocean(dev.Get(),ctx.Get());
    ocean.resize(dev.Get(),width,height);
    scene.width=width;scene.height=height;scene.samples=8;
    skyClock.hour=16.75;skyClock.rate=0;skyClock.wind=2;
    if(breakers){
        skyClock.hour=16.85;skyClock.running=false;
        flight.breaking=scene.surf.x=1;
        flight.variation=1;flight.frequency=0;
        flight.launch(true);
        scene.x=24;scene.yaw=-1.02f;scene.pitch=.015f;scene.zoom=.94f;
    }
    if(marinePreview){
        skyClock.hour=5.1;skyClock.running=false;
        flight.height=scene.sea=.85f;flight.frequency=0;
        flight.orbitJelly();detail.choose(7,false);
        flight.variation=0;
        flight.launch(true);
    }
    for(int i=0;i<fps*15;i++){
        if(marinePreview&&i==fps*9)flight.trackSchool();
        update(frameSeconds);
        ocean.draw(target.Get());
        ctx->CopyResource(copy.Get(),frame.Get());
        D3D11_MAPPED_SUBRESOURCE map;
        check(ctx->Map(copy.Get(),0,D3D11_MAP_READ,0,&map));
        ComPtr<IMFMediaBuffer> buffer;
        check(MFCreateMemoryBuffer(width*height*4,&buffer));
        BYTE* bytes;
        check(buffer->Lock(&bytes,nullptr,nullptr));
        for(UINT y=0;y<height;y++)
            memcpy(bytes+4*width*(height-1-y),(BYTE*)map.pData+y*map.RowPitch,4*width);
        ctx->Unmap(copy.Get(),0);
        check(buffer->Unlock());check(buffer->SetCurrentLength(width*height*4));
        ComPtr<IMFSample> sample;
        check(MFCreateSample(&sample));
        check(sample->AddBuffer(buffer.Get()));
        LONGLONG t=i*10000000LL/fps;
        check(sample->SetSampleTime(t));
        check(sample->SetSampleDuration((i+1)*10000000LL/fps-t));
        check(writer->WriteSample(stream,sample.Get()));
    }
    check(writer->Finalize());
}
void verifyFilm(){
    ComPtr<IMFSourceReader> reader;
    check(MFCreateSourceReaderFromURL(moviePath(),nullptr,&reader));
    ComPtr<IMFMediaType> type;
    check(MFCreateMediaType(&type));
    check(type->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));
    check(type->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_NV12));
    check(reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM,nullptr,type.Get()));
    int frames=0;
    for(;;){
        DWORD flags=0;
        LONGLONG t=0;
        ComPtr<IMFSample> sample;
        check(reader->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM,0,nullptr,&flags,&t,&sample));
        if(flags&MF_SOURCE_READERF_ENDOFSTREAM)break;
        if(!sample)continue;
        if(frames%150==0 || frames==449 || ((breakers||marinePreview)&&frames%30==0)){
            ComPtr<IMFMediaBuffer> buffer;
            check(sample->ConvertToContiguousBuffer(&buffer));
            BYTE* data;
            DWORD len=0;
            check(buffer->Lock(&data,nullptr,&len));
            if(len<width*height)throw E_FAIL;
            printf("Frame %d at %.2fs\n",frames,t/1e7);
            char name[64];sprintf_s(name,"build/frame%d.bmp",frames);
            FILE* file=nullptr;
            if(fopen_s(&file,name,"wb"))throw E_FAIL;
            BITMAPFILEHEADER header{0x4d42,54+width*height*4,0,0,54};
            BITMAPINFOHEADER info{40,LONG(width),-LONG(height),1,32};
            fwrite(&header,14,1,file);fwrite(&info,40,1,file);
            std::vector<UINT> pixels(width*height);
            for(UINT i=0;i<width*height;i++)pixels[i]=data[i]*0x010101u;
            fwrite(pixels.data(),4,pixels.size(),file);
            fclose(file);
            check(buffer->Unlock());
        }
        frames++;
    }
    if(frames!=fps*15)throw E_FAIL;
    puts("Verified 450 decoded frames.");
}
int main(int argc,char** argv)try{
    verifyClocks();
    verifyBreakers();
    verifyDetail();
    verifyGuidedCamera();
    verifyMix();
    verifyCurrentAndControls();
    if(argc>1){
        check(CoInitializeEx(nullptr,COINIT_MULTITHREADED));check(MFStartup(MF_VERSION));
        breakers=strcmp(argv[1],"--breakers")==0;
        marinePreview=strcmp(argv[1],"--marine")==0;
        if(breakers||marinePreview||strcmp(argv[1],"--film")==0)film();
        verifyFilm();
        check(MFShutdown());CoUninitialize();
    }
    return 0;
}catch(HRESULT h){printf("Error %08X\n",unsigned(h));return 1;}
