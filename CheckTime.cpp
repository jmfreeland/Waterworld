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
    check(MFCreateSinkWriterFromURL(L"Evening.mp4",nullptr,nullptr,&writer));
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
    for(int i=0;i<fps*15;i++){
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
    check(MFCreateSourceReaderFromURL(L"Evening.mp4",nullptr,&reader));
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
        if(frames%150==0 || frames==449){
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
    if(argc>1){
        check(CoInitializeEx(nullptr,COINIT_MULTITHREADED));check(MFStartup(MF_VERSION));
        if(strcmp(argv[1],"--film")==0)film();
        verifyFilm();
        check(MFShutdown());CoUninitialize();
    }
    return 0;
}catch(HRESULT h){printf("Error %08X\n",unsigned(h));return 1;}
