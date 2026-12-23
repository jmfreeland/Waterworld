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
Drag   Look around      Wheel   Zoom      R   Home
Space   Send out a wave      H   Toggle bass rings
L   Pause / run sky clock      N   Skip 12 hours
J / K   Scrub back / ahead      - / +   Slower / faster day
G   Cloud speed      F   Sea mist      T   Storm
Page Up / Down   Sun or moon height      [ / ]   Cloud cover
Comma / period   Audio effect strength
M   Default recording input      B   Silent demo
Up / Down   Sensitivity      Left / Right   Wave strength
1 / 2 / 3 / 4   1 / 2 / 4 / 8 shading samples
V   Vertical sync      F11   Full screen
Esc   Leave full screen or exit      F1   Controls)";
LRESULT CALLBACK windowProc(HWND w,UINT m,WPARAM key,LPARAM l){
    switch(m){
    case WM_DESTROY:PostQuitMessage(0);return 0;
    case WM_LBUTTONDOWN:flight.tour=false;drag=true;SetCapture(w);mouse={GET_X_LPARAM(l),GET_Y_LPARAM(l)};return 0;
    case WM_LBUTTONUP:ReleaseCapture();drag=false;return 0;
    case WM_CAPTURECHANGED:drag=false;return 0;
    case WM_MOUSEMOVE:
        if(drag){
            POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};
            scene.yaw-=(p.x-mouse.x)*.002f;
            scene.pitch=std::clamp(scene.pitch-(p.y-mouse.y)*.002f,-1.54f,1.565f);
            mouse=p;
        }return 0;
    case WM_MOUSEWHEEL:
        scene.zoom=std::clamp(scene.zoom*powf(1.1f,GET_WHEEL_DELTA_WPARAM(key)/120.f),.56f,3.2f);return 0;
    case WM_KILLFOCUS:ZeroMemory(flight.keys,sizeof flight.keys);return 0;
    case WM_KEYUP:if(key<256)flight.keys[key]=false;return 0;
    case WM_KEYDOWN:
        if(key<256)flight.keys[key]=true;
        if((l&(1<<30))&&(key<VK_LEFT||key>VK_DOWN)&&key!=VK_OEM_COMMA&&key!=VK_OEM_PERIOD)return 0;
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
        case 'V':vsync=!vsync;break;
        case 'R':flight.reset();break;
        case 'T':gale=!gale;break;
        case 'H':flight.automatic=!flight.automatic;break;
        case 'C':flight.tour=false;flight.cruise=!flight.cruise;break;
        case 'P':flight.cruise=false;flight.tourTime=0;flight.tour=!flight.tour;break;
        case VK_SPACE:flight.pulse(1.45f);break;
        case VK_OEM_COMMA:response=std::max(0,response-5);break;
        case VK_OEM_PERIOD:response=std::min(100,response+5);break;
        case VK_UP:gain=std::min(256.f,gain*1.25f);break;
        case VK_DOWN:gain=std::max(.25f,gain*.8f);break;
        case VK_LEFT:scene.sea=std::max(.2f,scene.sea-.1f);break;
        case VK_RIGHT:scene.sea=std::min(1.6f,scene.sea+.1f);break;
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
        default:if(key>='1'&&key<='4')scene.samples=float(1<<(key-'1'));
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
    if(!test)ShowWindow(w,show);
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
        if(strstr(args,"high")){flight.altitude=39;scene.pitch=.75f;}
        if(strstr(args,"aerial")){flight.altitude=240;scene.pitch=1.565f;scene.zoom=.56f;}
        if(strstr(args,"oblique")){flight.altitude=184;scene.pitch=.65f;scene.zoom=.81f;}
        if(strstr(args,"low"))flight.altitude=.86f;
        if(strstr(args,"pulse")){flight.pulse(1.45f);scene.pulses[0].z=.9f;}
        if(strstr(args,"fly")){flight.keys['W']=flight.keys['D']=flight.keys['E']=true;}
        if(strstr(args,"tour"))flight.tour=true;
        if(bench&&!strstr(args,"ultra"))scene.samples=1;
    }
    using Clock=std::chrono::steady_clock;
    auto last=Clock::now(),begin=last;
    ComPtr<ID3D11Query> fence,frequency,startStamp,endStamp;
    constexpr int warmup=60,measured=900;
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
        if(bench){r.right=1920;r.bottom=1080;}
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
        ocean.draw(target.Get());
        if(test){
            ++frames;
            if(bench&&frames%60==0){
                if(frames==warmup+measured){
                    ctx->End(endStamp.Get());ctx->End(frequency.Get());
                }
                ctx->End(fence.Get());
                HRESULT hr;
                while((hr=ctx->GetData(fence.Get(),nullptr,0,0))==S_FALSE)Sleep(1);
                check(hr);
                if(frames==warmup){
                    begin=Clock::now();
                    ctx->Begin(frequency.Get());ctx->End(startStamp.Get());
                }else if(frames==warmup+measured){
                    double duration=std::chrono::duration<double>(Clock::now()-begin).count();
                    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT freq{};
                    UINT64 first=0,end=0;
                    if(ctx->GetData(frequency.Get(),&freq,sizeof freq,0)!=S_OK||
                       ctx->GetData(startStamp.Get(),&first,sizeof first,0)!=S_OK||
                       ctx->GetData(endStamp.Get(),&end,sizeof end,0)!=S_OK)return 3;
                    double gpuTime=freq.Disjoint?0:double(end-first)/freq.Frequency;
                    FILE* log=nullptr;
                    if(!fopen_s(&log,"build/bench.txt","w")){
                        fprintf(log,"%.0fx%.0f %.0f samples, %d frames, %.3fs, %.1f fps, GPU interval %.3fs",scene.width,scene.height,scene.samples,measured,duration,measured/duration,gpuTime);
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
            swprintf_s(title,L"Waterworld   %02d:%02d   %s%d min/day   Clouds %.0fx %.0f%%   Mist %d   %s %.0f%%   Gain %.1f   Mix %d%%   Waves %.1f   %.1fm %s   %.0fx   %.0f FPS %s   F1 help",
                minutes/60,minutes%60,skyClock.running?L"":L"Paused ",skyClock.lengths[skyClock.rate],
                skyClock.winds[skyClock.wind],flight.cover*100,skyClock.mist,
                audio.device?L"MIC LIVE":demo?L"Demo":L"M for input",level*100,gain,response,scene.sea,flight.altitude,flight.tour?L"Tour":flight.cruise?L"Cruise":L"",scene.samples,frames/elapsed,vsync?L"VSync":L"");
            SetWindowTextW(w,title);elapsed=0;frames=0;
        }
    }
}catch(HRESULT h){
    char s[96];sprintf_s(s,"Direct3D or window error 0x%08X",unsigned(h));
    if(strstr(args,"--test"))return 1;
    MessageBoxA(nullptr,s,"Waterworld",MB_OK);return 1;
}
