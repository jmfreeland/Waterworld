#pragma once
// The overlay is drawn only when its displayed values change. The composite
// pass places it after tone mapping so its contrast stays stable at night.
struct WavePanel {
    static constexpr int width=344,height=PANEL_HEIGHT;
    static constexpr int compactHeight=244;
    enum Mode {Hidden,Compact,Full};
    Mode mode=Hidden;
    int extent()const{return mode==Compact?compactHeight:height;}
    void set(Mode next){mode=next;dragging=-1;}
    void toggleCompact(){set(mode==Hidden?Compact:Hidden);}
    int dragging=-1;
    float scale()const{
        return std::min({1.35f,std::max(1.f,scene.height/910),scene.width/(width+32),scene.height/(extent()+32)});
    }
    void toggle(){set(mode==Full?Compact:Full);}
    float cameraTop()const{return mode==Compact?118.f:531.f;}
    void slider(float x){
        if(dragging==8){
            flight.cameraRate=int(roundf(7*std::clamp((x-124)/144.f,0.f,1.f)));
            return;
        }
        float start=mode==Compact?18.f+80*dragging:24.f;
        float t=std::clamp((x-start)/(mode==Compact?64.f:296.f),0.f,1.f);
        if(dragging>=5){
            float bandX=24.f+104*(dragging-5);
            flight.bandGain[dragging-5]=.05f*roundf(40*std::clamp((x-bandX)/88.f,0.f,1.f));
            return;
        }
        switch(dragging){
        case 0:flight.height=.1f*roundf(1+24*t);break;
        case 1:flight.variation=.05f*roundf(20*t);break;
        case 2:flight.adjustFrequency(int(roundf(4*t))-flight.frequency);break;
        case 3:flight.breaking=.05f*roundf(20*t);break;
        case 4:flight.variance=.05f*roundf(20*t);break;
        }
    }
    bool click(int px,int py){
        if(mode==Hidden||scale()<=0)return false;
        float x=px/scale()-16,y=py/scale()-16;
        if(x<0||y<0||x>=width||y>=extent())return false;
        float cy=y-cameraTop();
        if(cy>=0){
            if(cy>=9&&cy<47&&x>=18&&x<326){
                switch(int((x-18)/78)){
                case 0:flight.toggleTour();break;
                case 1:flight.toggleCruise();break;
                case 2:flight.trackSchool();break;
                case 3:flight.orbitJelly();break;
                }
            }else if(cy>=47&&cy<83&&x>=115&&x<=277){
                dragging=8;slider(x);
            }
            return true;
        }
        if(mode==Compact){
            if(y<44){
                if(x>=255)set(Hidden);
                else if(x>=146)toggle();
                else flight.launch(true);
            }else if(y>=80&&x>=10&&x<330){
                dragging=int((x-10)/80);
                slider(x);
            }
            return true;
        }
        if(x>255&&y<55){set(Hidden);return true;}
        if(x>166&&y<55){toggle();return true;}
        if(y>=60&&y<360){
            dragging=int((y-60)/60);
            slider(x);
        }else if(y>=360&&y<424&&x>=16&&x<328){
            dragging=5+int((x-16)/104);
            slider(x);
        }else if(y>=434&&y<480){
            if(x>=24&&x<212)flight.launch(true);
            if(x>=222&&x<320)flight.resetWaves();
        }else if(y>=486&&y<539){
            if(x<175)flight.lifeMode=(flight.lifeMode+1)%3;
            else detail.choose(detail.tier,!detail.automatic);
        }
        return true;
    }
    void paint(HDC dc){
        SetMapMode(dc,MM_ANISOTROPIC);
        SetWindowExtEx(dc,1,1,nullptr);SetViewportExtEx(dc,2,2,nullptr);
        SelectObject(dc,GetStockObject(NULL_PEN));
        SelectObject(dc,GetStockObject(DC_BRUSH));
        auto rect=[&](int x,int y,int w,int h,COLORREF color){
            RECT area{x,y,x+w,y+h};
            SetDCBrushColor(dc,color);
            FillRect(dc,&area,(HBRUSH)GetStockObject(DC_BRUSH));
        };
        auto rounded=[&](int x,int y,int w,int h,int r,COLORREF color){
            SetDCBrushColor(dc,color);
            RoundRect(dc,x,y,x+w,y+h,2*r,2*r);
        };
        constexpr COLORREF fg=RGB(242,249,251),muted=RGB(187,208,217),accent=RGB(124,237,214),
            rail=RGB(67,94,107),bg=RGB(9,25,37);
        rect(0,0,width,height,bg);

        SetBkMode(dc,TRANSPARENT);
        auto label=[&](int x,int y,const wchar_t* str,int size,COLORREF color,bool right=false){
            HFONT font=CreateFontW(-size,0,0,0,size>=18?600:500,0,0,0,DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
            HGDIOBJ old=SelectObject(dc,font);
            SetTextAlign(dc,right?TA_RIGHT:TA_LEFT);
            SetTextColor(dc,color);TextOutW(dc,x,y,str,int(wcslen(str)));
            SelectObject(dc,old);DeleteObject(font);
        };
        auto keycap=[&](int x,int y,int w,const wchar_t* key){
            rounded(x,y,w,19,5,RGB(49,72,84));
            label(x+(w==21?7:5),y+1,key,12,fg);
        };
        auto wave=[&](int x,int y){
            for(int j=0;j<3;j++){
                for(int i=0;i<22;i++){
                    int off=int(roundf(sinf(i*.30f+j*.35f)*1.9f));
                    rect(x+i,y+off+j*5,1,2,accent);
                }
            }
        };
        auto track=[&](int x,int y,int w,float t,int radius){
            int n=std::clamp(int(w*t+.5f),0,w);
            rounded(x,y-1,w,3,1,rail);
            if(n)rounded(x,y-1,n,3,1,accent);
            rounded(x+n-radius,y-radius,2*radius+1,2*radius+1,radius,accent);
        };
        // The camera strip stays visible in both sizes.
        int top=int(cameraTop());
        rect(18,top,308,1,rail);
        const wchar_t* shots[]={L"Tour",L"Cruise",L"Fish",L"Jelly"};
        const wchar_t* keys[]={L"P",L"C",L"O",L"Y"};
        for(int i=0;i<4;i++){
            bool active=flight.cameraMode()==i+1;
            int x=18+i*78;
            rounded(x,top+12,73,33,7,active?accent:RGB(30,54,65));
            rounded(x+6,top+18,20,21,4,active?bg:rail);
            label(x+12,top+19,keys[i],14,active?accent:fg);
            label(x+29,top+18,shots[i],14,active?bg:fg);
        }
        wchar_t rate[16];
        swprintf_s(rate,L"%.2fx",flight.rate());
        label(18,top+54,L"Camera speed",15,fg);
        for(int j=0;j<8;j++)rect(124+int(roundf(j*144.f/7)),top+62,1,7,j==3?fg:rail);
        track(124,top+65,144,flight.cameraRate/7.f,5);
        label(325,top+54,rate,15,accent,true);
        label(18,top+88,L"Q\u2193 E\u2191",14,accent);
        label(64,top+88,L"Height",14,muted);
        label(120,top+88,L"Drag",14,accent);
        label(157,top+88,flight.cruise?L"Steer":L"Look",14,muted);
        label(218,top+88,L"Wheel",14,accent);
        label(266,top+88,L"Zoom",14,muted);
        if(mode==Compact){
            // All four tracks remain draggable in the small view.
            bool ready=flight.lockout<=0;
            wchar_t text[32];
            swprintf_s(text,L"Ready in %ds",int(ceilf(flight.lockout)));
            wave(18,16);
            label(49,12,ready?L"Send set":text,15,ready?accent:muted);
            if(ready)keycap(115,12,21,L"X");
            label(157,13,L"Expand",14,fg);keycap(211,12,24,L"F2");
            label(259,13,L"Hide",14,fg);keycap(296,12,30,L"Tab");
            rect(18,42,306,1,RGB(53,77,88));
            auto smallTrack=[&](int column,const wchar_t* name,float fraction){
                int x=18+80*column;
                label(x,50,name,14,muted);
                label(x,67,text,19,fg);
                track(x,101,64,fraction,4);
            };
            swprintf_s(text,L"%.1fx",flight.height);
            smallTrack(0,L"Height",(flight.height-.1f)/2.4f);
            swprintf_s(text,L"%.0f%%",100*flight.variation);
            smallTrack(1,L"Set size",flight.variation);
            if(flight.frequency&&flight.variation>.001f)
                swprintf_s(text,L"~%ds",flight.intervals[flight.frequency]);
            else swprintf_s(text,L"Off");
            smallTrack(2,L"Interval",flight.frequency*.25f);
            swprintf_s(text,L"%.0f%%",100*flight.breaking);
            smallTrack(3,L"Curl",flight.breaking);
            return;
        }
        wave(24,22);label(56,14,L"Sea state",21,fg);
        label(180,18,L"Mini",14,muted);keycap(215,18,24,L"F2");
        label(254,18,L"Hide",14,muted);keycap(291,18,30,L"Tab");
        rect(24,53,296,1,rail);
        auto control=[&](int row,const wchar_t* name,const wchar_t* value,float t){
            int y=65+60*row;
            label(24,y,name,16,fg);label(320,y,value,16,accent,true);
            track(24,y+35,296,t,6);
        };
        wchar_t value[48];
        swprintf_s(value,L"%.1fx",flight.height);
        control(0,L"Wave height",value,(flight.height-.1f)/2.4f);
        swprintf_s(value,L"%.0f%%",100*flight.variation);
        control(1,L"Set size",value,flight.variation);
        swprintf_s(value,L"~%d seconds",flight.intervals[flight.frequency]);
        control(2,L"Automatic sets",flight.frequency&&flight.variation>.001f?value:L"Off",flight.frequency*.25f);
        swprintf_s(value,L"%.0f%%",100*flight.breaking);
        control(3,L"Curl and breaking",value,flight.breaking);
        swprintf_s(value,L"%.0f%%",100*flight.variance);
        control(4,L"Wave variance",value,flight.variance);
        const wchar_t* bands[]={L"Swell",L"Chop",L"Ripples"};
        for(int i=0;i<3;i++){
            int x=24+i*104;
            label(x,370,bands[i],14,muted);
            swprintf_s(value,L"%.0f%%",100*flight.bandGain[i]);
            label(x+88,370,value,14,accent,true);
            track(x,402,88,flight.bandGain[i]*.5f,5);
        }
        bool ready=flight.lockout<=0;
        rounded(24,434,188,46,10,ready?accent:rail);
        rounded(222,434,98,46,10,rail);
        swprintf_s(value,L"Next in %d s",int(ceilf(flight.lockout)));
        label(69,446,ready?L"Send set    X":value,17,ready?bg:fg);
        label(248,446,L"Reset",17,fg);
        label(24,499,L"Marine life",14,muted);
        label(100,499,flight.lifeMode==1?L"Auto":flight.lifeMode==2?L"Bright":L"Off",14,accent);
        rect(166,499,1,20,rail);
        swprintf_s(value,L"%s  %.0fx",detail.automatic?L"Auto":L"Fixed",scene.samples);
        label(185,499,L"Quality",14,muted);
        label(320,499,value,14,accent,true);
    }
} wavePanel;

class PanelTexture {
    ComPtr<ID3D11ShaderResourceView> view;
    ComPtr<ID3D11Texture2D> texture;
    std::array<int,15> last{};
public:
    void update(ID3D11DeviceContext* ctx){
        scene.surf.w=wavePanel.mode==WavePanel::Hidden?0:wavePanel.scale();
        if(!scene.surf.w)return;
        scene.previousEye.z=float(wavePanel.extent());
        constexpr int w=2*WavePanel::width,h=2*WavePanel::height;
        if(!texture){
            ComPtr<ID3D11Device> dev;
            ctx->GetDevice(&dev);
            D3D11_TEXTURE2D_DESC d{w,h,1,1,DXGI_FORMAT_B8G8R8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};
            check(dev->CreateTexture2D(&d,nullptr,&texture));
            check(dev->CreateShaderResourceView(texture.Get(),nullptr,&view));
        }
        std::array<int,15> state{wavePanel.extent(),flight.cameraMode(),flight.cameraRate,flight.lifeMode,int(scene.samples),int(detail.automatic),int(roundf(flight.height*10)),int(roundf(flight.variation*100)),
            int(roundf(flight.variance*100)),int(roundf(flight.bandGain[0]*100)),
            int(roundf(flight.bandGain[1]*100)),int(roundf(flight.bandGain[2]*100)),
            flight.frequency,int(roundf(flight.breaking*100)),int(ceilf(std::max(0.f,flight.lockout)))};
        if(state!=last){
            HDC dc=CreateCompatibleDC(nullptr);
            BITMAPINFO info{};
            info.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
            void* bytes=nullptr;
            HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bytes,nullptr,0);
            if(!bitmap||!dc){DeleteDC(dc);DeleteObject(bitmap);throw E_FAIL;}
            auto old=SelectObject(dc,bitmap);
            wavePanel.paint(dc);GdiFlush();
            ctx->UpdateSubresource(texture.Get(),0,nullptr,bytes,w*4,0);
            SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
            last=state;
        }
        ctx->PSSetShaderResources(8,1,view.GetAddressOf());
    }
};
