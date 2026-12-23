#pragma once
// GPU timestamps bracket drawing only. Poll older query sets without blocking
// or charging VSync waits to the rendering budget.
struct DetailControl {
    bool automatic=true;
    int tier=4;
    int count=0,cheap=0,slow=0;
    double filtered=0;
    static constexpr int water[]={1,1,2,3,4,5,6,8,10,12};
    static constexpr int clouds[]={24,36,42,48,52,60,68,76,84,96};
    void apply(){
        scene.samples=float(water[tier]);
        scene.quality.y=float(clouds[tier]);
        scene.quality.z=6+scene.quality.y*.125f;
        scene.quality.w=8+scene.quality.y*.125f;
    }
    void choose(int next,bool adaptive){
        tier=std::clamp(next,0,9);automatic=adaptive;
        cheap=slow=0;filtered=0;
        apply();
    }
    void observe(double ms){
        ++count;
        if(!automatic||ms<=0)return;
        filtered=filtered==0?ms:.85*filtered+.15*ms;
        slow=filtered>14.8?slow+1:0;
        cheap=filtered<11.9?cheap+1:0;
        if(tier>0&&slow>=4)choose(tier-(filtered>22?2:1),true);
        else if(tier<9&&cheap>=72)choose(tier+1,true);
    }
} detail;
class GpuMeter {
    struct Timing {
        ComPtr<ID3D11Query> frequency,start,stop;
        int tier=-1;
    };
    Timing ring[12];
    int write=0,read=0;
    bool sampling=false;
public:
    void init(ID3D11Device* dev){
        for(auto& t:ring){
            D3D11_QUERY_DESC q{D3D11_QUERY_TIMESTAMP_DISJOINT,0};
            check(dev->CreateQuery(&q,&t.frequency));
            q.Query=D3D11_QUERY_TIMESTAMP;
            check(dev->CreateQuery(&q,&t.start));
            check(dev->CreateQuery(&q,&t.stop));
        }
    }
    double sum=0,worst=0;
    int total=0,late=0;
    void poll(ID3D11DeviceContext* ctx){
        constexpr UINT flags=D3D11_ASYNC_GETDATA_DONOTFLUSH;
        while(read!=write){
            auto& t=ring[read];
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT f{};
            UINT64 a=0,b=0;
            if(ctx->GetData(t.frequency.Get(),&f,sizeof f,flags)!=S_OK||
               ctx->GetData(t.start.Get(),&a,sizeof a,flags)!=S_OK||
               ctx->GetData(t.stop.Get(),&b,sizeof b,flags)!=S_OK)break;
            if(!f.Disjoint&&f.Frequency&&b>=a){
                double ms=1000.*(b-a)/f.Frequency;
                if(t.tier==detail.tier)detail.observe(ms);
                sum+=ms;worst=std::max(worst,ms);total++;
                if(ms>1000./60)late++;
            }
            read=(read+1)%12;
        }
    }
    void begin(ID3D11DeviceContext* ctx){
        poll(ctx);
        sampling=detail.automatic&&(write+1)%12!=read;
        if(sampling){
            auto& t=ring[write];t.tier=detail.tier;
            ctx->Begin(t.frequency.Get());ctx->End(t.start.Get());
        }
    }
    void end(ID3D11DeviceContext* ctx){
        if(!sampling)return;
        auto& t=ring[write];
        ctx->End(t.stop.Get());ctx->End(t.frequency.Get());
        write=(write+1)%12;
    }
};
