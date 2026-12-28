#pragma once
#include "i18n.h"
#include <windows.h>
#include <winternl.h>
#include <dxgi1_2.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cwctype>
#include <map>
#include <numeric>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace pulse {
using std::wstring;
using std::wstring_view;
using std::vector;
using u64 = unsigned long long;
using Clock = std::chrono::steady_clock;
constexpr double MiB = 1048576.0;
constexpr double GiB = 1024.0 * MiB;
constexpr double unknown = -1;
constexpr int maxCards = 2;

inline double percent(double v) { return std::clamp(v, 0., 100.); }
inline u64 number(FILETIME f) { return (u64(f.dwHighDateTime) << 32) | f.dwLowDateTime; }
inline u64 number(LUID f) { return (u64(DWORD(f.HighPart)) << 32) | f.LowPart; }
inline void eraseAll(wstring &s, wstring_view part) {
    for (size_t i; (i = s.find(part)) != wstring::npos;) s.erase(i,part.size());
}
inline wstring shortCpu() {
    wchar_t model[192]{};
    DWORD len = sizeof(model);
    RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
                 L"ProcessorNameString", RRF_RT_REG_SZ, nullptr, model, &len);
    wstring s(model);
    auto i = s.find(L"Core(TM) ");
    if (i != wstring::npos) s.erase(0, i+9);
    for (auto part : {L"AMD ", L"Intel(R) ", L" CPU", L"(TM)", L"(R)"}) eraseAll(s, part);
    for (auto term : {L" @",L" with ",L"  ",L" Processor"}) {
        i = s.find(term);
        if (i != wstring::npos && i > 0) s.resize(i);
    }
    return s;
}
struct Adapter {
    u64 id{};
    wstring name;
    double capacity{};
    bool dedicated{};
    UINT vendor{};
};

// DXGI can report a smaller allocation after firmware/driver reservations.
// Prefer the matching display driver's installed size when it exposes one.
inline double installedVram(const DXGI_ADAPTER_DESC1 &d) {
    const double visible=double(d.DedicatedVideoMemory);
    if(visible<512*MiB) return visible;
    for(unsigned i=0;i<16;++i){
        wchar_t key[128]{}, name[160]{};
        swprintf_s(key,L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\%04u",i);
        DWORD sz=sizeof(name);
        if(RegGetValueW(HKEY_LOCAL_MACHINE,key,L"DriverDesc",RRF_RT_REG_SZ,nullptr,name,&sz)!=ERROR_SUCCESS
           || _wcsicmp(name,d.Description)!=0) continue;
        u64 bytes{};
        sz=sizeof(bytes);
        if(RegGetValueW(HKEY_LOCAL_MACHINE,key,L"HardwareInformation.qwMemorySize",RRF_RT_QWORD,nullptr,&bytes,&sz)==ERROR_SUCCESS
           && double(bytes)>=visible && double(bytes)-visible<512*MiB) return double(bytes);
    }
    return visible;
}
inline vector<Adapter> adapters() {
    vector<Adapter> result;
    IDXGIFactory1* factory{};
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return result;
    for (UINT n=0;; ++n) {
        IDXGIAdapter1 *a{};
        if (factory->EnumAdapters1(n,&a) != S_OK) break;
        DXGI_ADAPTER_DESC1 d{};
        HRESULT status = a->GetDesc1(&d);
        a->Release();
        if (FAILED(status) || (d.Flags & (DXGI_ADAPTER_FLAG_SOFTWARE | DXGI_ADAPTER_FLAG_REMOTE))) continue;
        wstring s(d.Description);
        for (auto part : {L"(R)", L"(TM)", L"NVIDIA ", L"GeForce ", L" Laptop GPU",
                          L"AMD ", L" Graphics"}) eraseAll(s, part);
        result.push_back({number(d.AdapterLuid),s,installedVram(d),d.DedicatedVideoMemory>=512*MiB,d.VendorId});
    }
    factory->Release();
    std::sort(result.begin(),result.end(),[](const auto& a, const auto& b){return a.capacity>b.capacity;});
    if (result.size()>maxCards) result.resize(maxCards);
    return result;
}
struct Hardware {
    wstring cpu = shortCpu();
    vector<Adapter> cards = adapters();
    bool hasVram() const { return !cards.empty() && cards[0].dedicated; }
    int gpuIndex(u64 id) const {
        for(int i=0;i<int(cards.size());++i) if(cards[i].id==id) return i;
        return -1;
    }
};
struct Owner {
    DWORD pid;
    u64 born;
};
struct App {
    wstring name;
    double cpu{}, ram{}, vram{};
    std::array<double,maxCards> gpu{};
    wstring exe;
    vector<Owner> owners;
    double peak() const { return std::max(gpu[0],gpu[1]); }
};
enum class Detail { list, memory, blocked, confirm, sent, cancelled };
struct Panel {
    Detail kind=Detail::list;
    wstring name, hint;
    std::array<double,maxCards> shared{unknown,unknown};
    double pools=unknown, standby=unknown, cache=unknown;
};
struct Frame {
    double cpu = unknown, ram = unknown, capacity = 0, vram = unknown;
    std::array<double,maxCards> gpu{unknown,unknown};
    bool appsOk = false, cpuAppsOk = false, vramAppsOk = false;
    vector<App> apps;
};

enum class Order : int { balance, cpu, gpu, ram, card0, card1, vram };
inline double value(const App &a, Order order) {
    switch (order) {
    case Order::cpu: return a.cpu;
    case Order::ram: return a.ram;
    case Order::card0: return a.gpu[0];
    case Order::card1: return a.gpu[1];
    case Order::gpu: return a.peak();
    case Order::vram: return a.vram;
    default: return 0;
    }
}
// In overview always keep the biggest CPU, GPU and resident RAM users in view.
inline vector<const App*> ranked(const Frame &f, Order order, size_t count, size_t start=0, size_t *available=nullptr) {
    vector<const App*> list;
    std::array<double,3> peaks{};
    std::array<const App*,3> leaders{};
    const std::array<Order,3> keys{Order::cpu,Order::gpu,Order::ram};
    for (auto &a : f.apps) {
        if(order!=Order::balance && value(a,order)<=0) continue;
        list.push_back(&a);
        if(order==Order::balance) for(int i=0;i<3;++i) {
            double v=value(a,keys[i]);
            if(v>peaks[i]) {peaks[i]=v;leaders[i]=&a;}
        }
    }
    auto score = [&](const App *a) {
        if(order!=Order::balance) return value(*a,order);
        double best=0;
        for(int i=0;i<3;++i) {
            double v=value(*a,keys[i]);
            double base=(i==2?MiB:0.1);
            if(v>=base) best=std::max(best,a==leaders[i]?2.:v/peaks[i]);
        }
        return best;
    };
    auto cmp = [&](const App *a,const App *b){
        double sa=score(a), sb=score(b);
        if(sa!=sb) return sa>sb;
        if(a->ram!=b->ram) return a->ram>b->ram;
        return a->name<b->name;
    };
    if(available) *available=list.size();
    start=std::min(start,list.size());
    size_t n = start+std::min(count,list.size()-start);
    std::partial_sort(list.begin(),list.begin()+n,list.end(),cmp);
    list.resize(n);
    list.erase(list.begin(),list.begin()+start);
    return list;
}

// Sum private resident pages only. System-wide memory includes pages which
// cannot be attributed to a single process. Split by rounded boundaries so the
// three displayed parts always add up to the displayed total (hundredths of GiB).
struct Breakdown {
    bool valid{};
    int displayed{},others{},system{};
};
inline Breakdown breakdown(const Frame &f,const vector<const App*> &shown) {
    if(f.ram<0 || !f.appsOk) return {};
    double all=0, visible=0;
    for(auto &a:f.apps) all+=a.ram;
    for(auto *a:shown) visible+=a->ram;
    if(all>f.ram || all<=0 || visible>all) return {};
    auto hundredths=[](double bytes){return int(std::round(100.*bytes/GiB));};
    int part=hundredths(visible);
    int attributed=hundredths(all);
    return {true,part,attributed-part,hundredths(f.ram)-attributed};
}
}
