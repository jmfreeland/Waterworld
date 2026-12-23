#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <d3d11.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <chrono>
#include <vector>
using Microsoft::WRL::ComPtr;
extern "C" __declspec(dllexport) DWORD NvOptimusEnablement=1;
void check(HRESULT h){if(FAILED(h))throw h;}
#include "flight.h"
#include "Adaptive.h"
#include "WavePanel.h"
#include "ocean.h"
struct Input{
    HWAVEIN device{};
    WAVEHDR buffers[12]{};
    short data[12][480]{};
    int next=0;
    float low=0,body=0,levels[3]{};
    void stop(){
        if(!device)return;
        waveInReset(device);
        for(auto& b:buffers)waveInUnprepareHeader(device,&b,sizeof b);
        waveInClose(device);
        device=nullptr;
    }
    ~Input(){stop();}
    bool start(){
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,48000,96000,2,16,0};
        if(waveInOpen(&device,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL))return false;
        next=0;
        for(int i=0;i<12;i++){
            auto& b=buffers[i];
            b={}; b.lpData=(char*)data[i]; b.dwBufferLength=sizeof data[i];
            if(waveInPrepareHeader(device,&b,sizeof b)||waveInAddBuffer(device,&b,sizeof b)){stop();return false;}
        }
        if(waveInStart(device)){stop();return false;}
        return true;
    }
    void poll(){
        for(int n=0;n<12;n++){
            auto& b=buffers[next];
            if(!(b.dwFlags&WHDR_DONE))break;
            float power[3]{};
            for(unsigned j=0;j<b.dwBytesRecorded/2;j++){
                float x=data[next][j]/32768.f;
                low+=.021f*(x-low);
                body+=.32f*(x-body);
                power[0]+=low*low;
                power[1]+=(body-low)*(body-low);
                power[2]+=(x-body)*(x-body);
            }
            for(int i=0;i<3;i++)levels[i]=sqrtf(power[i]/480);
            if(waveInAddBuffer(device,&b,sizeof b)){stop();break;}
            next=(next+1)%12;
        }
    }
} audio;
bool gale=false,demo=false,fullscreen=false,drag=false,vsync=true;
float gain=12,level=0;
int response=20;
POINT mouse;
RECT original;
const wchar_t* help=LR"(WASD   Fly horizontally      Q / E   Descend / ascend
Shift   Boost      Ctrl   Slow      C   Cruise      P   Cinematic flight
Drag   Look around      Wheel   Zoom      R   Reset camera
O   Follow school      Y   Orbit jellyfish      Home   Restore guided view
F5 / F6   Slower / faster camera (0.25x to 2x)
On P / O / Y   Q / E hold altitude, drag to pan, WASD takes over
Space   Send out a wave      H   Toggle bass rings
L   Pause / run sky clock      N   Skip 12 hours
J / K   Scrub back / ahead      - / +   Slower / faster day
G   Cloud speed      F   Sea mist      T   Storm
Page Up / Down   Sun or moon height      [ / ]   Cloud cover
Comma / period   Audio effect strength
M   Default recording input      B   Silent demo
Up / Down   Sensitivity      Left / Right   Wave height
5 / 6   Set size      7 / 8   Set frequency      9 / 0   Curl
Tab   Show / hide wave overlay      F2   Full / mini sliders
X   Send a set      Z   Reset waves
F3 / F4   Less / more wave variance      F2   Swell, chop and ripples
I   Marine life (Auto / Bright / Off)      U   Adaptive quality
1 / 2 / 3 / 4   Lock 1 / 2 / 4 / 8 shading samples
V   Vertical sync      F11   Full screen
Esc   Leave full screen or exit      F1   Controls)";
LRESULT CALLBACK windowProc(HWND w,UINT m,WPARAM key,LPARAM l){
    switch(m){
    case WM_DESTROY:PostQuitMessage(0);return 0;
    case WM_LBUTTONDOWN:
        if(wavePanel.click(GET_X_LPARAM(l),GET_Y_LPARAM(l))){
            if(wavePanel.dragging>=0)SetCapture(w);
            return 0;
        }
        drag=true;SetCapture(w);mouse={GET_X_LPARAM(l),GET_Y_LPARAM(l)};return 0;
    case WM_LBUTTONUP:wavePanel.dragging=-1;ReleaseCapture();drag=false;return 0;
    case WM_CAPTURECHANGED:wavePanel.dragging=-1;drag=false;return 0;
    case WM_MOUSEMOVE:
        if(wavePanel.dragging>=0&&wavePanel.scale()>0){
            wavePanel.slider(GET_X_LPARAM(l)/wavePanel.scale()-16);return 0;
        }
        if(drag){
            POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};
            flight.look((mouse.x-p.x)*.002f,(mouse.y-p.y)*.002f);
            mouse=p;
        }return 0;
    case WM_MOUSEWHEEL:
        scene.zoom=std::clamp(scene.zoom*powf(1.1f,GET_WHEEL_DELTA_WPARAM(key)/120.f),.56f,3.2f);return 0;
    case WM_KILLFOCUS:ZeroMemory(flight.keys,sizeof flight.keys);return 0;
    case WM_KEYUP:if(key<256)flight.keys[key]=false;return 0;
    case WM_KEYDOWN:
        if(key<256)flight.keys[key]=true;
        if((l&(1<<30))&&(key<VK_LEFT||key>VK_DOWN)&&key!=VK_OEM_COMMA&&key!=VK_OEM_PERIOD&&!(key>='5'&&key<='9')&&key!='0')return 0;
        switch(key){
        case 'M':
            demo=false;
            if(audio.device)audio.stop();
            else if(!audio.start())MessageBoxW(w,L"Check Windows recording permissions and the default input (48 kHz mono).",L"Input unavailable",MB_OK);
            break;
        case 'B':audio.stop();demo=!demo;break;
        case 'N':skyClock.hour=SkyClock::wrap(skyClock.hour+12);break;
        case 'L':skyClock.running=!skyClock.running;break;
        case 'G':skyClock.wind=(skyClock.wind+1)%4;break;
        case 'F':skyClock.mist=(skyClock.mist+1)%3;break;
        case VK_SUBTRACT:case VK_OEM_MINUS:skyClock.rate=std::min(6,skyClock.rate+1);break;
        case VK_ADD:case VK_OEM_PLUS:skyClock.rate=std::max(0,skyClock.rate-1);break;
        case 'U':detail.choose(detail.tier,true);break;
        case 'V':vsync=!vsync;break;
        case 'R':flight.reset();break;
        case 'T':gale=!gale;break;
        case 'I':flight.lifeMode=(flight.lifeMode+1)%3;break;
        case 'H':flight.automatic=!flight.automatic;break;
        case 'O':flight.trackSchool();break;
        case 'Y':flight.orbitJelly();break;
        case VK_HOME:if(flight.guided()){flight.clearView();scene.zoom=flight.orbit?1.12f:flight.tracking?.82f:1.08f;}break;
        case 'C':flight.toggleCruise();break;
        case 'P':flight.toggleTour();break;
        case VK_F5:flight.changeRate(-1);break;
        case VK_F6:flight.changeRate(1);break;
        case VK_SPACE:flight.pulse(1.45f);break;
        case VK_OEM_COMMA:response=std::max(0,response-5);break;
        case VK_OEM_PERIOD:response=std::min(100,response+5);break;
        case VK_UP:gain=std::min(256.f,gain*1.25f);break;
        case VK_DOWN:gain=std::max(.25f,gain*.8f);break;
        case VK_LEFT:flight.height=std::max(.1f,flight.height-.1f);break;
        case VK_RIGHT:flight.height=std::min(2.5f,flight.height+.1f);break;
        case '5':flight.variation=std::max(0.f,roundf(flight.variation*20-1)/20);break;
        case '6':flight.variation=std::min(1.f,flight.variation+.05f);break;
        case '7':flight.adjustFrequency(-1);break;
        case '8':flight.adjustFrequency(1);break;
        case '9':flight.breaking=std::max(0.f,roundf(flight.breaking*20-1)/20);break;
        case '0':flight.breaking=std::min(1.f,flight.breaking+.05f);break;
        case VK_F3:case VK_F4:
            flight.variance=.05f*std::clamp(int(roundf(flight.variance*20))+(key==VK_F3?-1:1),0,20);break;
        case 'X':flight.launch(true);break;
        case 'Z':flight.resetWaves();break;
        case VK_TAB:case VK_F2:
            if(wavePanel.dragging>=0)ReleaseCapture();
            if(key==VK_TAB)wavePanel.toggleCompact();else wavePanel.toggle();
            break;
        case VK_F1:ZeroMemory(flight.keys,sizeof flight.keys);MessageBoxW(w,help,L"Waterworld",MB_OK);break;
        case VK_ESCAPE:if(!fullscreen){DestroyWindow(w);return 0;}[[fallthrough]];
        case VK_F11:{
            if(!fullscreen)GetWindowRect(w,&original);
            fullscreen=!fullscreen;
            MONITORINFO info{sizeof info};
            GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&info);
            RECT r=fullscreen?info.rcMonitor:original;
            SetWindowLongPtrW(w,GWL_STYLE,WS_VISIBLE|(fullscreen?WS_POPUP:WS_OVERLAPPEDWINDOW));
            SetWindowPos(w,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
            break;}
        default:if(key>='1'&&key<='4'){constexpr int fixed[]={1,2,4,7};detail.choose(fixed[key-'1'],false);}
        }return 0;
    }
    return DefWindowProcW(w,m,key,l);
}
void update(float dt){
    scene.time+=dt;

    if(audio.device)audio.poll();
    // Meter and transient detection stay responsive even at low effect depth.
    static float meter[3]{};
    const float attack[]={.68f,.42f,.17f},release[]={1.8f,1.2f,.65f};
    float* bands[]={&scene.bass,&scene.mid,&scene.high};
    for(int i=0;i<3;i++){
        float x=audio.device?1-expf(-audio.levels[i]*gain*(1+i)):0;
        if(demo)x=expf(-fmodf(scene.time*(2+i)+i*.3f,1.f)*5);
        meter[i]+=(x-meter[i])*(1-expf(-dt*(x>meter[i]?16.f:3.f)));
        float& v=*bands[i];
        float target=meter[i]*response*.01f;
        v+=(target-v)*(1-expf(-dt/(target>v?attack[i]:release[i])));
    }
    scene.energy=(scene.bass+scene.mid+scene.high)/3;
    level=(meter[0]+meter[1]+meter[2])/3;
    flight.step(dt,gale,meter[0],response*.01f);
}
void capture(ID3D11Device* dev,ID3D11DeviceContext* ctx,ID3D11Texture2D* src){
    D3D11_TEXTURE2D_DESC d;src->GetDesc(&d);
    d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> copy;
    check(dev->CreateTexture2D(&d,nullptr,&copy));
    ctx->CopyResource(copy.Get(),src);
    D3D11_MAPPED_SUBRESOURCE map;
    check(ctx->Map(copy.Get(),0,D3D11_MAP_READ,0,&map));
    BITMAPFILEHEADER header{0x4d42,54+d.Width*d.Height*4,0,0,54};
    BITMAPINFOHEADER info{40,LONG(d.Width),-LONG(d.Height),1,32};
    FILE* file=nullptr;
    if(fopen_s(&file,"preview.bmp","wb"))throw E_FAIL;
    fwrite(&header,14,1,file);fwrite(&info,40,1,file);
    for(UINT y=0;y<d.Height;y++)fwrite((BYTE*)map.pData+y*map.RowPitch,4,d.Width,file);
    fclose(file);ctx->Unmap(copy.Get(),0);
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR args,int show)try{
    SetProcessDPIAware();
    bool test=strstr(args,"--test");
    bool bench=test&&strstr(args,"bench");
    WNDCLASSW wc{};
    wc.lpfnWndProc=windowProc;wc.hInstance=instance;wc.lpszClassName=L"Waterworld";
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    RegisterClassW(&wc);
    HWND w=CreateWindowW(wc.lpszClassName,L"Waterworld    F1 controls",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,1280,760,nullptr,nullptr,instance,nullptr);
    if(!w)throw E_FAIL;
    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferDesc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count=1;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount=2;desc.OutputWindow=w;desc.Windowed=true;desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGISwapChain> swap;
    D3D_FEATURE_LEVEL feature=D3D_FEATURE_LEVEL_11_0;
    ComPtr<IDXGIFactory6> factory;
    check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    ComPtr<IDXGIAdapter1> adapter;
    check(factory->EnumAdapterByGpuPreference(0,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,IID_PPV_ARGS(&adapter)));
    DXGI_ADAPTER_DESC1 gpu{};
    check(adapter->GetDesc1(&gpu));
    if(test){
        FILE* log=nullptr;
        if(!fopen_s(&log,"build/gpu.txt","w")){
            fwprintf(log,L"%ls",gpu.Description);
            fclose(log);
        }
        scene.samples=8;
    }
    check(D3D11CreateDeviceAndSwapChain(adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,0,&feature,1,
        D3D11_SDK_VERSION,&desc,&swap,&dev,nullptr,&ctx));
    Ocean ocean(dev.Get(),ctx.Get());
    ComPtr<ID3D11RenderTargetView> target;
    ComPtr<ID3D11Texture2D> frame;
    bool adaptive=!test||strstr(args,"adaptive");
    GpuMeter meter;
    detail.choose(4,adaptive);
    if(adaptive)meter.init(dev.Get());
    if(!test){wavePanel.set(WavePanel::Compact);ShowWindow(w,show);}
    else {
        demo=!strstr(args,"quiet");
        skyClock.running=strstr(args,"cycle")!=nullptr;
        if(skyClock.running)skyClock.rate=0;
        if(strstr(args,"night"))skyClock.hour=5.1;
        if(const char* h=strstr(args,"hour="))skyClock.hour=SkyClock::wrap(atof(h+5));
        if(const char* age=strstr(args,"age="))skyClock.atmosphere=atof(age+4);
        if(strstr(args,"fog")){skyClock.mist=2;skyClock.fog=1.5f;}
        if(strstr(args,"east"))scene.yaw=3.14159f;
        gale=strstr(args,"storm");scene.storm=float(gale);
        if(strstr(args,"noon"))skyClock.hour=12;
        if(strstr(args,"dusk"))skyClock.hour=18.35;
        if(strstr(args,"clear"))flight.cover=0;
        if(strstr(args,"overcast"))flight.cover=1;
        if(strstr(args,"sky"))scene.pitch=-.22f;
        if(strstr(args,"mute"))response=0;
        if(strstr(args,"strong"))response=100;
        if(strstr(args,"dive")){scene.pitch=.51f;scene.zoom=.84f;}
        if(strstr(args,"follow"))flight.trackSchool();
        if(strstr(args,"orbit"))flight.orbitJelly();
        if(const char* a=strstr(args,"alt=")){flight.altitude=float(atof(a+4));flight.holdHeight=true;}
        if(const char* a=strstr(args,"turn="))flight.orbitTime=float(atof(a+5));
        if(strstr(args,"life"))flight.lifeMode=2;
        if(strstr(args,"empty"))flight.lifeMode=0;
        if(strstr(args,"high")){flight.altitude=39;scene.pitch=.75f;}
        if(strstr(args,"aerial")){flight.altitude=240;scene.pitch=1.565f;scene.zoom=.56f;}
        if(strstr(args,"oblique")){flight.altitude=184;scene.pitch=.65f;scene.zoom=.81f;}
        if(strstr(args," low"))flight.altitude=.86f;
        if(strstr(args,"pulse")){flight.pulse(1.45f);scene.pulses[0].z=.9f;}
        if(const char* v=strstr(args,"curl="))scene.surf.x=flight.breaking=std::clamp(float(atof(v+5)),0.f,1.f);
        if(const char* v=strstr(args,"variance="))scene.waveMix.x=flight.variance=std::clamp(float(atof(v+9)),0.f,1.f);
        if(const char* v=strstr(args,"height="))scene.sea=flight.height=std::clamp(float(atof(v+7)),.1f,2.5f);
        if(const char* v=strstr(args,"set=")){
            flight.variation=1;flight.launch(true);
            scene.packet[0].x=std::clamp(float(atof(v+4)),0.f,18.f);
        }
        if(strstr(args,"panel"))wavePanel.set(WavePanel::Full);
        if(strstr(args,"mini"))wavePanel.set(WavePanel::Compact);
        if(strstr(args,"side")){scene.x=25;scene.yaw=-.85f;scene.pitch=.028f;}
        if(strstr(args,"fly")){flight.keys['W']=flight.keys['D']=flight.keys['E']=true;}
        if(strstr(args,"tour"))flight.toggleTour();
        if(const char* rate=strstr(args,"camera="))flight.cameraRate=std::clamp(int(roundf(float(atof(rate+7))*4))-1,0,7);
        if(!adaptive)detail.choose(bench&&!strstr(args,"ultra")?1:7,false);
        if(strstr(args,"stress")){flight.variation=1;flight.breaking=1;flight.launch(true);flight.frequency=4;}
    }
    using Clock=std::chrono::steady_clock;
    auto last=Clock::now(),begin=last;
    ComPtr<ID3D11Query> fence,frequency,startStamp,endStamp;
    const int warmup=adaptive?120:60,measured=adaptive?360:900;
    if(bench){
        D3D11_QUERY_DESC q{D3D11_QUERY_EVENT,0};
        check(dev->CreateQuery(&q,&fence));
        q.Query=D3D11_QUERY_TIMESTAMP_DISJOINT;
        check(dev->CreateQuery(&q,&frequency));
        q.Query=D3D11_QUERY_TIMESTAMP;
        check(dev->CreateQuery(&q,&startStamp));
        check(dev->CreateQuery(&q,&endStamp));
    }
    float elapsed=0;int frames=0;
    for(;;){
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT)return 0;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        RECT r;GetClientRect(w,&r);
        if(bench){r.right=adaptive?2560:1920;r.bottom=adaptive?1600:1080;}
        if(IsIconic(w)||!r.right||!r.bottom){WaitMessage();continue;}
        if(scene.width!=r.right||scene.height!=r.bottom){
            ctx->OMSetRenderTargets(0,nullptr,nullptr);target.Reset();frame.Reset();
            check(swap->ResizeBuffers(0,r.right,r.bottom,DXGI_FORMAT_UNKNOWN,0));
            check(swap->GetBuffer(0,IID_PPV_ARGS(&frame)));
            check(dev->CreateRenderTargetView(frame.Get(),nullptr,&target));
            scene.width=float(r.right);scene.height=float(r.bottom);
            ocean.resize(dev.Get(),r.right,r.bottom);
        }
        auto now=Clock::now();
        float dt=std::chrono::duration<float>(now-last).count();last=now;
        update(test?.033f:std::min(.1f,dt));
        // Fixed camera, identical animals, one long swell at a chosen height.
        // CheckImmersion compares these captures with and without marine life.
        if(test)if(const char* level=strstr(args,"swell=")){
            scene.y=4;scene.pitch=.95f;scene.yaw=-.64f;scene.zoom=1.05f;
            scene.x=scene.jellyPose[HOME_JELLY].x-3.1f*sinf(scene.yaw);
            scene.z=scene.jellyPose[HOME_JELLY].y-3.1f*cosf(scene.yaw);
            for(auto& w:scene.spectrum)w.w=0;
            scene.spectrum[0]={0,.065f,tau*.25f-.065f*scene.jellyPose[HOME_JELLY].y,float(atof(level+6))};
        }
        if(adaptive)meter.begin(ctx.Get());
        ocean.draw(target.Get());
        if(adaptive)meter.end(ctx.Get());
        if(test){
            ++frames;
            if(bench&&frames%(adaptive?6:60)==0){
                if(!adaptive&&frames==warmup+measured){
                    ctx->End(endStamp.Get());ctx->End(frequency.Get());
                }
                ctx->End(fence.Get());
                HRESULT hr;
                while((hr=ctx->GetData(fence.Get(),nullptr,0,0))==S_FALSE)Sleep(1);
                check(hr);
                if(adaptive)meter.poll(ctx.Get());
                if(frames==warmup){
                    begin=Clock::now();
                    if(!adaptive){ctx->Begin(frequency.Get());ctx->End(startStamp.Get());}
                    meter.total=meter.late=0;meter.sum=meter.worst=0;
                }else if(frames==warmup+measured){
                    double duration=std::chrono::duration<double>(Clock::now()-begin).count();
                    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT freq{};
                    UINT64 first=0,end=0;
                    if(!adaptive&&(ctx->GetData(frequency.Get(),&freq,sizeof freq,0)!=S_OK||
                       ctx->GetData(startStamp.Get(),&first,sizeof first,0)!=S_OK||
                       ctx->GetData(endStamp.Get(),&end,sizeof end,0)!=S_OK))return 3;
                    double gpuTime=adaptive?meter.sum*.001:freq.Disjoint?0:double(end-first)/freq.Frequency;
                    FILE* log=nullptr;
                    if(!fopen_s(&log,"build/bench.txt","w")){
                        fprintf(log,"%.0fx%.0f %.0f samples, %d frames, %.3fs, %.1f fps, GPU interval %.3fs",scene.width,scene.height,scene.samples,measured,duration,measured/duration,gpuTime);
                        if(adaptive)fprintf(log,", tier %d, %d of %d GPU frames over 16.67ms, max %.2fms",detail.tier,meter.late,meter.total,meter.worst);
                        fclose(log);
                    }
                }
            }
            if(frames==(bench?warmup+measured:strstr(args,"settle")?150:16)){
                capture(dev.Get(),ctx.Get(),frame.Get());
                if(strstr(args,"fly")&&!(scene.x>0&&scene.z>0&&scene.y>4))return 2;
                return 0;
            }
            continue;
        }
        check(swap->Present(vsync?1:0,0));
        elapsed+=dt;frames++;
        if(elapsed>.4f){
            wchar_t title[256];
            int minutes=int(skyClock.hour*60);
            swprintf_s(title,L"Waterworld   Tab overlay   F2 sea state   %02d:%02d   %s%d min/day   Clouds %.0fx %.0f%%   Mist %d   %s %.0f%%   Gain %.1f   Mix %d%%   %.1fm %s   %s %.0fx   %.0f FPS %s   F1 help",
                minutes/60,minutes%60,skyClock.running?L"":L"Paused ",skyClock.lengths[skyClock.rate],
                skyClock.winds[skyClock.wind],flight.cover*100,skyClock.mist,
                audio.device?L"MIC LIVE":demo?L"Demo":L"M for input",level*100,gain,response,flight.altitude,flight.orbit?L"Jelly":flight.tracking?L"Shoal":flight.tour?L"Tour":flight.cruise?L"Cruise":L"",detail.automatic?L"Auto":L"Fixed",scene.samples,frames/elapsed,vsync?L"VSync":L"");
            SetWindowTextW(w,title);elapsed=0;frames=0;
        }
    }
}catch(HRESULT h){
    char s[96];sprintf_s(s,"Direct3D or window error 0x%08X",unsigned(h));
    if(strstr(args,"--test"))return 1;
    MessageBoxA(nullptr,s,"Waterworld",MB_OK);return 1;
}
