#pragma once
#include "base.h"
#include "close.h"

namespace pulse {
struct ProcessTime { u64 born{}, ticks{}; };
inline wstring prettyName(wstring_view name) {
    if(name.size()>4 && _wcsnicmp(name.data()+name.size()-4,L".exe",4)==0) name.remove_suffix(4);
    const std::pair<wstring_view, wstring_view> aliases[]{
        {L"dwm",i18n::get(i18n::Key::windowManager)}, {L"explorer",i18n::get(i18n::Key::explorer)}, {L"msedge",L"Edge"},
        {L"chrome",L"Chrome"}, {L"firefox",L"Firefox"}, {L"svchost",i18n::get(i18n::Key::services)},
        {L"msedgewebview2",L"WebView2"}, {L"MsMpEng",i18n::get(i18n::Key::defender)},
        {L"SearchHost",i18n::get(i18n::Key::search)}, {L"UnrealEditor",L"Unreal Editor"},
        {L"Taskmgr",i18n::get(i18n::Key::tasks)}, {L"steamwebhelper",L"Steam WebHelper"},
        {L"Memory Compression",i18n::get(i18n::Key::compression)}, {L"parsecd",L"Parsec"},
        {L"codex",L"Codex CLI"}, {L"claude",L"Claude"}, {L"notepad",i18n::get(i18n::Key::notepad)},
        {L"pwsh",L"PowerShell"}, {L"blender",L"Blender"}
    };
    for(auto &alias : aliases) if(name==alias.first) return wstring(alias.second);
    return wstring(name);
}

struct ProcessSnapshot {
    // x64 SYSTEM_PROCESS_INFORMATION, Windows 10/11. Only the fixed prefix is used.
    struct Head {
        ULONG next, threadCount;
        int64_t privateWorkingSet;
        ULONG hardFaults, threadHighWater;
        u64 cycles, created, user, kernel;
        UNICODE_STRING image;
        LONG priority;
        HANDLE pid;
    };
    static_assert(sizeof(void*)==8 && offsetof(Head,pid)==offsetof(SYSTEM_PROCESS_INFORMATION,UniqueProcessId));
    using Query = NTSTATUS (NTAPI*)(SYSTEM_INFORMATION_CLASS,void*,ULONG,ULONG*);
    Query query = []{
        auto p=GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"NtQuerySystemInformation");
        Query q{}; memcpy(&q,&p,sizeof(q)); return q;
    }();
    vector<BYTE> bytes;
    std::unordered_map<DWORD,ProcessTime> prev;
    std::unordered_map<DWORD,bool> packaged;
    std::unordered_map<DWORD,size_t> indices;
    u64 total=0,idle=0;
    void read(Frame &f,bool withApps) {
        indices.clear();
        FILETIME i{}, k{}, u{};
        u64 delta=0;
        if(GetSystemTimes(&i,&k,&u)) {
            u64 now=number(k)+number(u);
            if(total && now>total && number(i)>=idle){
                delta=now-total;
                f.cpu=percent(100.-100.*(number(i)-idle)/delta);
            }
            total=now; idle=number(i);
        } else total=idle=0;
        if(!withApps || !query) { prev.clear(); return; }
        ULONG needed{};
        NTSTATUS status{};
        for(int n=0;n<5;++n) {
            status=query(SystemProcessInformation,bytes.data(),ULONG(bytes.size()),&needed);
            if(status!=NTSTATUS(0xC0000004)) break;
            if(needed>64*1024*1024) break;
            bytes.resize(std::max(size_t(needed)+128*1024, bytes.size()+65536));
        }
        if(status!=0 || needed>bytes.size()) { prev.clear(); return; }
        std::unordered_map<DWORD,ProcessTime> next;
        std::unordered_map<DWORD,bool> currentPackages;
        std::map<wstring,size_t> groups;
        f.cpuAppsOk = delta && !prev.empty();
        f.apps.reserve(192);
        for(size_t offset=0;offset+sizeof(Head)<=needed;) {
            Head data{}; memcpy(&data,bytes.data()+offset,sizeof(data));
            DWORD pid=DWORD(ULONG_PTR(data.pid));
            auto namePtr=reinterpret_cast<ULONG_PTR>(data.image.Buffer);
            auto first=reinterpret_cast<ULONG_PTR>(bytes.data());
            if(pid && data.image.Length && data.image.Length<=needed && namePtr>=first && namePtr-first<=needed-data.image.Length) {
                wstring label(data.image.Buffer,data.image.Length/sizeof(wchar_t));
                wstring key=label;
                CharLowerBuffW(key.data(),DWORD(key.size()));
                bool codex=false;
                if(key==L"chatgpt.exe") {
                    auto old=prev.find(pid);
                    auto cached=packaged.find(pid);
                    codex=(cached!=packaged.end() && old!=prev.end() && old->second.born==data.created)
                           ?cached->second:codexPackage(pid);
                    currentPackages.emplace(pid,codex);
                }
                auto [it,inserted]=groups.try_emplace(codex?L"@codex:chatgpt.exe":key,f.apps.size());
                if(inserted) {
                    App a;
                    a.name=codex?L"Codex":prettyName(label); a.exe=key;
                    f.apps.push_back(std::move(a));
                }
                size_t index=it->second;
                indices[pid]=index;
                auto &a=f.apps[index];
                if(candidate(key)) a.owners.push_back({pid,data.created});
                a.ram+=double(std::max<int64_t>(0,data.privateWorkingSet));
                ProcessTime t{data.created,data.user+data.kernel};
                next.emplace(pid,t);
                auto old=prev.find(pid);
                if(delta && old!=prev.end() && old->second.born==t.born && old->second.ticks<=t.ticks)
                    a.cpu=percent(a.cpu+100.*(t.ticks-old->second.ticks)/delta);
            }
            if(data.next<sizeof(Head) || data.next>needed-offset) break;
            offset+=data.next;
        }
        prev.swap(next);
        packaged.swap(currentPackages);
        f.appsOk=!f.apps.empty();
    }
};

struct GpuKey {
    DWORD pid{}, engine{};
    u64 id{};
};
// GPU counters use locale-independent identifiers even on localized Windows.
inline bool parseKey(wstring_view s, GpuKey &key, bool process, bool engine) {
    auto literal=[&](wstring_view p) {
        if(s.substr(0,p.size())!=p) return false;
        s.remove_prefix(p.size()); return true;
    };
    auto digits=[&](DWORD &dest, int base=10) {
        u64 num=0;
        size_t n=0;
        while(!s.empty()){
            wchar_t c=s.front();
            int d=(c>=L'0' && c<=L'9') ? c-L'0' :
                  (c>=L'a' && c<=L'f') ? c-L'a'+10 :
                  (c>=L'A' && c<=L'F') ? c-L'A'+10 : 16;
            if(d>=base) break;
            num=num*base+d;
            if(num>MAXDWORD) return false;
            s.remove_prefix(1); ++n;
        }
        dest=DWORD(num);
        return n>0;
    };
    DWORD high{},low{},physical{};
    if(process && !(literal(L"pid_") && digits(key.pid) && literal(L"_"))) return false;
    if(!(literal(L"luid_0x") && digits(high,16) && literal(L"_0x") && digits(low,16) &&
         literal(L"_phys_") && digits(physical))) return false;
    key.id=(u64(high)<<32)|low;
    if(engine && !(literal(L"_eng_") && digits(key.engine) && key.engine<65536)) return false;
    key.engine|=physical<<16;
    return true;
}

struct GpuQuery {
    PDH_HQUERY query{};
    PDH_HCOUNTER engine{},vram{},procVram{};
    vector<BYTE> buffer;
    using Totals = std::unordered_map<u64,u64>;
    std::array<Totals,maxCards> prev;
    Clock::time_point last{};
    unsigned failures{};
    bool withProcessMemory;
    explicit GpuQuery(bool withProcesses=true):withProcessMemory(withProcesses) { open(); }
    GpuQuery(const GpuQuery&)=delete;
    GpuQuery &operator=(const GpuQuery&)=delete;
    ~GpuQuery(){ if(query) PdhCloseQuery(query); }
    void reset(){ for(auto &p:prev) p.clear(); last={}; }
    void open() {
        reset();
        if(query) PdhCloseQuery(query);
        query=engine=vram=procVram=nullptr;
        if(PdhOpenQueryW(nullptr,0,&query)!=ERROR_SUCCESS) return;
        PdhAddEnglishCounterW(query,L"\\GPU Engine(*)\\Running Time",0,&engine);
        PdhAddEnglishCounterW(query,L"\\GPU Adapter Memory(*)\\Dedicated Usage",0,&vram);
        if(withProcessMemory) PdhAddEnglishCounterW(query,L"\\GPU Process Memory(*)\\Dedicated Usage",0,&procVram);
    }
    template<typename Action> bool items(PDH_HCOUNTER counter,Action action){
        if(!counter) return false;
        DWORD size=DWORD(buffer.size()), n{};
        auto p=reinterpret_cast<PDH_RAW_COUNTER_ITEM_W*>(buffer.data());
        if(!p || PdhGetRawCounterArrayW(counter,&size,&n,p)!=ERROR_SUCCESS){
            size=0;
            if(PdhGetRawCounterArrayW(counter,&size,&n,nullptr)!=PDH_MORE_DATA || size>16*1024*1024) return false;
            buffer.resize(size+8192);
            size=DWORD(buffer.size());
            p=reinterpret_cast<PDH_RAW_COUNTER_ITEM_W*>(buffer.data());
            if(PdhGetRawCounterArrayW(counter,&size,&n,p)!=ERROR_SUCCESS) return false;
        }
        for(DWORD j=0;j<n;++j) {
            auto &c=p[j].RawValue;
            if(p[j].szName && c.FirstValue>=0 && (c.CStatus==PDH_CSTATUS_VALID_DATA || c.CStatus==PDH_CSTATUS_NEW_DATA))
                action(p[j].szName,u64(c.FirstValue));
        }
        return true;
    }
    void read(const Hardware &h, const ProcessSnapshot &ps, Frame &f) {
        if(failures>=3) { open(); failures=0; }
        if(!query || PdhCollectQueryData(query)!=ERROR_SUCCESS) { ++failures; reset(); return; }
        const auto now=Clock::now();
        double ticks=last==Clock::time_point{} ? 0 : std::chrono::duration<double>(now-last).count()*1e7;
        last=now;
        std::array<bool,maxCards> valid{};
        bool memoryOK=items(vram,[&](wstring_view name,u64 bytes) {
            GpuKey k;
            if(!parseKey(name,k,false,false)) return;
            int id=h.gpuIndex(k.id);
            if(id<0) return;
            valid[id]=true;
            if(id==0 && h.hasVram()) f.vram=std::max(f.vram,double(bytes));
        });
        if(f.appsOk && h.hasVram()) {
            f.vramAppsOk=items(procVram,[&](wstring_view name,u64 bytes){
                GpuKey k;
                if(!bytes || !parseKey(name,k,true,false) || k.id!=h.cards[0].id) return;
                auto app=ps.indices.find(k.pid);
                if(app!=ps.indices.end()) f.apps[app->second].vram+=double(bytes);
            });
        }
        std::array<Totals,maxCards> next;
        std::array<Totals,maxCards> global,perGroup;
        bool engineOK=items(engine,[&](wstring_view name,u64 time) {
            GpuKey k;
            if(!parseKey(name,k,true,true)) return;
            int id=h.gpuIndex(k.id);
            if(id<0) return;
            valid[id]=true;
            u64 key=(u64(k.pid)<<32) | k.engine;
            next[id][key]=time;
            auto p=prev[id].find(key);
            if(p==prev[id].end() || p->second>=time) return;
            u64 elapsed=time-p->second;
            global[id][k.engine]+=elapsed;
            auto app=ps.indices.find(k.pid);
            if(app!=ps.indices.end()) perGroup[id][(u64(app->second)<<32)|k.engine]+=elapsed;
        });
        if(engineOK && ticks>0) {
            for(int id=0;id<int(h.cards.size());++id) {
                if(!valid[id]) continue;
                // WDDM time is in 100 ns units. Sum users of each engine, then take
                // the busiest engine. Independent engines can execute concurrently.
                double busy=0;
                for(auto &it:global[id]) busy=std::max(busy,double(it.second));
                f.gpu[id]=percent(100.*busy/ticks);
                for(auto &it:perGroup[id]){
                    auto &v=f.apps[it.first>>32].gpu[id];
                    v=std::max(v,percent(100.*it.second/ticks));
                }
            }
        }
        prev.swap(next);
        if(!engineOK || !memoryOK) ++failures;
        else failures=0;
    }
};
// A separate query is alive only while the user is looking at the RAM details.
struct MemoryQuery {
    PDH_HQUERY query{};
    PDH_HCOUNTER nonpaged{}, paged{}, cache{}, core{}, normal{}, reserve{}, shared{};
    MemoryQuery() {
        if(PdhOpenQueryW(nullptr,0,&query)!=ERROR_SUCCESS) return;
        auto add=[&](PCWSTR path,PDH_HCOUNTER *out){ PdhAddEnglishCounterW(query,path,0,out); };
        add(L"\\Memory\\Pool Nonpaged Bytes",&nonpaged);
        add(L"\\Memory\\Pool Paged Resident Bytes",&paged);
        add(L"\\Memory\\System Cache Resident Bytes",&cache);
        add(L"\\Memory\\Standby Cache Core Bytes",&core);
        add(L"\\Memory\\Standby Cache Normal Priority Bytes",&normal);
        add(L"\\Memory\\Standby Cache Reserve Bytes",&reserve);
        add(L"\\GPU Adapter Memory(*)\\Shared Usage",&shared);
    }
    MemoryQuery(const MemoryQuery&)=delete;
    MemoryQuery &operator=(const MemoryQuery&)=delete;
    ~MemoryQuery(){if(query) PdhCloseQuery(query);}
    static double sum(std::initializer_list<PDH_HCOUNTER> counters){
        double result=0;
        for(auto c:counters){
            PDH_RAW_COUNTER r{};
            if(!c || PdhGetRawCounterValue(c,nullptr,&r)!=ERROR_SUCCESS ||
                r.CStatus>PDH_CSTATUS_NEW_DATA || r.FirstValue<0) return unknown;
            result+=double(r.FirstValue);
        }
        return result;
    }
    void read(Panel &panel,const Hardware &hardware,GpuQuery &reader){
        panel={}; panel.kind=Detail::memory;
        if(!query || PdhCollectQueryData(query)!=ERROR_SUCCESS) return;
        panel.pools=sum({nonpaged,paged});
        panel.cache=sum({cache});
        panel.standby=sum({core,normal,reserve});
        reader.items(shared,[&](wstring_view name,u64 bytes){
            GpuKey k;
            if(!parseKey(name,k,false,false)) return;
            int id=hardware.gpuIndex(k.id);
            if(id>=0) panel.shared[id]=double(bytes);
        });
    }
};
struct Sampler {
    Hardware hardware;
    ProcessSnapshot ps;
    GpuQuery gpu;
    void restart() {
        ps.prev.clear(); ps.total=0; gpu.reset();
    }
    void rescan(){
        hardware=Hardware{};
        restart(); gpu.open();
    }
    Frame sample(bool withApps=true) {
        Frame f;
        MEMORYSTATUSEX m{}; m.dwLength=sizeof(m);
        if(GlobalMemoryStatusEx(&m)) {
            f.ram=double(m.ullTotalPhys-m.ullAvailPhys);
            f.capacity=double(m.ullTotalPhys);
        }
        ps.read(f,withApps);
        gpu.read(hardware,ps,f);
        return f;
    }
};
}
