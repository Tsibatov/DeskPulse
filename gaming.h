#pragma once
#include "base.h"
#include <charconv>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace pulse {
// The FrameView stream is delivered in bursts. Count time *between* presents
// using their QPC timestamps, never the number of records in a pipe read.
struct PresentStream {
    struct Chain {
        u64 key{};
        std::deque<u64> ticks;
    };
    DWORD pid{};
    std::string partial;
    vector<Chain> chains;
    u64 frequency;
    explicit PresentStream(u64 hz):frequency(hz){}
    void select(DWORD foreground){
        if(pid!=foreground){chains.clear();pid=foreground;}
    }
    void present(u64 chain,u64 qpc){
        if(!pid || !qpc || !frequency)return;
        auto it=std::find_if(chains.begin(),chains.end(),[&](const Chain &c){return c.key==chain;});
        if(it==chains.end()){
            if(chains.size()==16){
                it=std::min_element(chains.begin(),chains.end(),[](auto &a,auto &b){return a.ticks.back()<b.ticks.back();});
                *it={chain,{}};
            }else{
                chains.push_back({chain,{}});
                it=chains.end()-1;
            }
        }
        auto &q=it->ticks;
        if(!q.empty() && qpc<=q.back())return;
        q.push_back(qpc);
        while(q.size()>4096 || (q.size()>2 && qpc-q[1]>=frequency))q.pop_front();
    }
    void parse(std::string_view record){
        if(!pid || record.empty())return;
        const char *p=record.data(),*end=p+record.size();
        auto field=[&](u64 &value,int base){
            auto r=std::from_chars(p,end,value,base);
            if(r.ec!=std::errc{} || r.ptr==end || *r.ptr!=',')return false;
            p=r.ptr+1;
            return true;
        };
        u64 process{},chain{},qpc{};
        if(!field(process,10) || process!=pid)return;
        bool hex=end-p>=2 && p[0]=='0' && (p[1]=='x'||p[1]=='X');
        if(hex)p+=2;
        if(field(chain,hex?16:10) && field(qpc,10))present(chain,qpc);
    }
    void feed(std::string_view bytes){
        for(;;){
            size_t i=bytes.find('\n');
            if(i==std::string_view::npos){
                if(partial.size()+bytes.size()<=512)partial.append(bytes);
                else partial="!"; // ignore the rest of a malformed record
                return;
            }
            if(partial.empty())parse(bytes.substr(0,i));
            else{
                if(partial.size()+i<=512){partial.append(bytes.substr(0,i));parse(partial);}
                partial.clear();
            }
            bytes.remove_prefix(i+1);
        }
    }
    double rate(u64 now)const{
        size_t best=0;
        double value=unknown;
        for(auto &c:chains){
            const auto &q=c.ticks;
            if(q.size()<3 || q.size()<=best || now<q.back() || now-q.back()>3*frequency)continue;
            u64 elapsed=q.back()-q.front();
            if(elapsed<frequency/5)continue;
            double fps=double(q.size()-1)*double(frequency)/double(elapsed);
            if(fps>0 && fps<3000){best=q.size();value=fps;}
        }
        return value;
    }
};

inline bool temperatureValid(double v){return v>0 && v<=130;}
struct Sensor {
    double value=unknown;
    u64 updated{};
    void accept(double v,u64 now){if(temperatureValid(v)){value=v;updated=now;}}
    double get(u64 now)const{return now-updated<=4000?value:unknown;}
};
struct GameStats {
    double fps=unknown,cpu=unknown;
    std::array<double,maxCards> gpu{unknown,unknown};
};
struct GameData {
    struct SensorCard {UINT vendor{}; Sensor temp;};
    std::array<SensorCard,8> gpu;
    Sensor cpu;
    DWORD pid{};
    double fps=unknown;
    u64 updated{};
    GameStats read(const Hardware &hw,DWORD foreground,u64 now)const{
        GameStats s;
        s.cpu=cpu.get(now);
        if(foreground && foreground==pid && now-updated<=1200)s.fps=fps;
        for(size_t i=0;i<hw.cards.size() && i<s.gpu.size();++i){
            auto vendor=hw.cards[i].vendor;
            // SDK indices and the DXGI list can have different orderings.
            // Avoid attributing a sensor when two boards share the same vendor.
            if(!vendor || std::count_if(hw.cards.begin(),hw.cards.end(),[=](auto &a){return a.vendor==vendor;})!=1)continue;
            const Sensor *match{};
            for(auto &g:gpu)if(g.vendor==vendor){
                if(match){match=nullptr;break;}
                match=&g.temp;
            }
            if(match)s.gpu[i]=match->get(now);
        }
        return s;
    }
};

DWORD foregroundPid();
class GameMonitor {
    mutable std::mutex guard;
    std::condition_variable changed;
    std::thread worker;
    bool wanted=false,quitting=false;
    u64 generation=0;
    GameData latest{};
    DWORD (*target)();
    void run();
public:
    explicit GameMonitor(DWORD (*foreground)()=foregroundPid):target(foreground){}
    static bool available();
    void enable(bool on);
    GameStats read(const Hardware &hw)const{
        DWORD pid=target();
        std::lock_guard lock(guard);
        return latest.read(hw,pid,GetTickCount64());
    }
    ~GameMonitor();
};
}
