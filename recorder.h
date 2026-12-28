#pragma once
#include "gaming.h"
#include "sampler.h"
#include <atomic>
#include <cstdio>
#include <memory>
#include <psapi.h>
#include <shlobj.h>

namespace pulse::diagnostics {
// Intentionally limited to numerical system counters. No process names,
// window titles, input, network addresses or device identifiers are stored.
enum class Mode {desktop=0,overlay=1,hidden=2,inactive=3,covered=4};
struct Display {
    Mode mode=Mode::desktop;
    bool sensors=false;
    u64 sampled=0,painted=0;
    double gpu=unknown,gpu2=unknown,vram=unknown;
    GameStats game;
};
struct Peak {
    double average=unknown,max=unknown;
    int core=-1;
    void add(PCWSTR name,double value){
        if(!name || !*name || !std::isfinite(value) || value<0)return;
        if(_wcsicmp(name,L"_Total")==0){average=percent(value);return;}
        wchar_t *end{};
        long index=wcstol(name,&end,10);
        if(*end || index<0 || index>65535 || value<=max)return;
        max=percent(value);core=int(index);
    }
};
struct Sample {
    u64 up{},dt{};
    double busy=unknown,irqRate=unknown,dpcRate=unknown,pageIns=unknown;
    double diskMs=unknown,diskQueue=unknown,ios=unknown;
    double freeMem=unknown,committed=unknown,limit=unknown,pool=unknown;
    double gpu=unknown,gpu2=unknown,vram=unknown,cpuC=unknown,gpuC=unknown,fps=unknown;
    int ac=-1,battery=-1,sensors=0;
    Mode mode{};
    Peak dpc,isr;
    void display(const Display &d){
        mode=d.mode;
        sensors=(mode==Mode::overlay && d.sensors)?1:0;
        if(sensors && d.painted && up>=d.painted && up-d.painted<=2800){
            cpuC=d.game.cpu;gpuC=d.game.gpu[0];fps=d.game.fps;
        }
    }
};
struct Counters {
    PDH_HQUERY query{};
    PDH_HCOUNTER dpc{},isr{},interrupts{},queued{},faults{},latency{},queue{},transfers{};
    vector<BYTE> buffer;
    ProcessSnapshot cpuOnly;
    u64 last{};
    Counters(){
        if(PdhOpenQueryW(nullptr,0,&query)!=ERROR_SUCCESS)return;
        auto add=[&](PCWSTR path,PDH_HCOUNTER *h){PdhAddEnglishCounterW(query,path,0,h);};
        add(L"\\Processor(*)\\% DPC Time",&dpc);
        add(L"\\Processor(*)\\% Interrupt Time",&isr);
        add(L"\\Processor(_Total)\\Interrupts/sec",&interrupts);
        add(L"\\Processor(_Total)\\DPCs Queued/sec",&queued);
        add(L"\\Memory\\Pages Input/sec",&faults);
        add(L"\\PhysicalDisk(_Total)\\Avg. Disk sec/Transfer",&latency);
        add(L"\\PhysicalDisk(_Total)\\Current Disk Queue Length",&queue);
        add(L"\\PhysicalDisk(_Total)\\Disk Transfers/sec",&transfers);
    }
    Counters(const Counters&)=delete;
    Counters &operator=(const Counters&)=delete;
    ~Counters(){if(query)PdhCloseQuery(query);}
    static double value(PDH_HCOUNTER c,double scale=1){
        PDH_FMT_COUNTERVALUE v{};
        if(!c || PdhGetFormattedCounterValue(c,PDH_FMT_DOUBLE|PDH_FMT_NOCAP100,nullptr,&v)!=ERROR_SUCCESS ||
           v.CStatus>PDH_CSTATUS_NEW_DATA || v.doubleValue<0 || !std::isfinite(v.doubleValue))return unknown;
        return v.doubleValue*scale;
    }
    Peak byCore(PDH_HCOUNTER c){
        Peak result;
        if(!c)return result;
        DWORD bytes=DWORD(buffer.size()),n{};
        auto p=reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buffer.data());
        if(!p || PdhGetFormattedCounterArrayW(c,PDH_FMT_DOUBLE,&bytes,&n,p)!=ERROR_SUCCESS){
            bytes=0;
            if(PdhGetFormattedCounterArrayW(c,PDH_FMT_DOUBLE,&bytes,&n,nullptr)!=PDH_MORE_DATA || bytes>1024*1024)return result;
            buffer.resize(bytes+2048);bytes=DWORD(buffer.size());
            p=reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buffer.data());
            if(PdhGetFormattedCounterArrayW(c,PDH_FMT_DOUBLE,&bytes,&n,p)!=ERROR_SUCCESS)return result;
        }
        for(DWORD j=0;j<n;++j)if(p[j].FmtValue.CStatus<=PDH_CSTATUS_NEW_DATA)
            result.add(p[j].szName,p[j].FmtValue.doubleValue);
        return result;
    }
    Sample read(){
        Sample s;
        s.up=GetTickCount64();s.dt=last?s.up-last:0;last=s.up;
        Frame f;cpuOnly.read(f,false);s.busy=f.cpu;
        PERFORMANCE_INFORMATION pi{};pi.cb=sizeof(pi);
        if(GetPerformanceInfo(&pi,sizeof(pi))){
            const auto unit=double(pi.PageSize)/MiB;
            s.freeMem=pi.PhysicalAvailable*unit;s.committed=pi.CommitTotal*unit;
            s.limit=pi.CommitLimit*unit;s.pool=pi.KernelNonpaged*unit;
        }
        SYSTEM_POWER_STATUS power{};
        if(GetSystemPowerStatus(&power)){
            if(power.ACLineStatus<=1)s.ac=power.ACLineStatus;
            if(power.BatteryLifePercent<=100)s.battery=power.BatteryLifePercent;
        }
        if(query && PdhCollectQueryData(query)==ERROR_SUCCESS){
            s.dpc=byCore(dpc);s.isr=byCore(isr);
            s.irqRate=value(interrupts);s.dpcRate=value(queued);
            s.pageIns=value(faults);s.diskMs=value(latency,1000);
            s.diskQueue=value(queue);s.ios=value(transfers);
        }
        return s;
    }
};

// One CSV per run. Its 450 fixed-width data slots rotate in place. A fresh
// launch uses CREATE_NEW so the last crash cannot be erased by the next boot.
class Journal {
    HANDLE handle=INVALID_HANDLE_VALUE;
    u64 seq=0;
public:
    static constexpr DWORD slots=450, rowSize=512, bodySize=rowSize-11;
    static constexpr char header[]=
        "seq,utc,up_ms,dt_ms,cpu_pct,dpc_pct,dpc_peak_pct,dpc_core,isr_pct,isr_peak_pct,isr_core,"
        "irq_s,dpc_s,free_mib,commit_mib,limit_mib,np_mib,pages_in_s,disk_ms,disk_q,io_s,"
        "gpu_pct,gpu2_pct,vram_mib,cpu_c,gpu_c,fps,mode,sensors,ac,battery_pct,adler32\r\n";
    static constexpr DWORD prefix=sizeof(header)-1;
    Journal()=default;
    Journal(const Journal&)=delete;
    Journal &operator=(const Journal&)=delete;
    ~Journal(){if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);}
    static DWORD checksum(const char *data){
        DWORD a=1,b=0;
        for(DWORD i=0;i<bodySize;++i){a=(a+BYTE(data[i]))%65521;b=(b+a)%65521;}
        return b<<16 | a;
    }
    static bool format(char (&recordBytes)[rowSize+1],u64 number,const SYSTEMTIME &utc,const Sample &s){
        int n=_snprintf_s(recordBytes,bodySize+1,_TRUNCATE,
            "%llu,%04u-%02u-%02uT%02u:%02u:%02u.%03uZ,%llu,%llu,%.2f,%.2f,%.2f,%d,%.2f,%.2f,%d,"
            "%.1f,%.1f,%.0f,%.0f,%.0f,%.0f,%.1f,%.3f,%.1f,%.1f,%.1f,%.1f,%.0f,%.1f,%.1f,%.1f,%d,%d,%d,%d",
            number,unsigned(utc.wYear),unsigned(utc.wMonth),unsigned(utc.wDay),unsigned(utc.wHour),
            unsigned(utc.wMinute),unsigned(utc.wSecond),unsigned(utc.wMilliseconds),s.up,s.dt,
            s.busy,s.dpc.average,s.dpc.max,s.dpc.core,s.isr.average,s.isr.max,s.isr.core,
            s.irqRate,s.dpcRate,s.freeMem,s.committed,s.limit,s.pool,s.pageIns,s.diskMs,s.diskQueue,s.ios,
            s.gpu,s.gpu2,s.vram,s.cpuC,s.gpuC,s.fps,int(s.mode),s.sensors,s.ac,s.battery);
        if(n<0 || unsigned(n)>bodySize)return false;
        memset(recordBytes+n,' ',bodySize-n);
        return sprintf_s(recordBytes+bodySize,12,",%08lX\r\n",checksum(recordBytes))==11;
    }
    bool open(const wstring &path){
        if(handle!=INVALID_HANDLE_VALUE)return false;
        handle=CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,
                           FILE_ATTRIBUTE_NOT_CONTENT_INDEXED|FILE_FLAG_WRITE_THROUGH,nullptr);
        if(handle==INVALID_HANDLE_VALUE)return false;
        DWORD written{};
        return WriteFile(handle,header,prefix,&written,nullptr) && written==prefix;
    }
    bool write(const Sample &s,const SYSTEMTIME &utc){
        char recordBytes[rowSize+1]{};
        if(!format(recordBytes,seq+1,utc,s))return false;
        LARGE_INTEGER pos{};pos.QuadPart=prefix+LONGLONG(seq%slots)*rowSize;
        DWORD written{};
        if(!SetFilePointerEx(handle,pos,nullptr,FILE_BEGIN) ||
           !WriteFile(handle,recordBytes,rowSize,&written,nullptr) || written!=rowSize)return false;
        ++seq;
        return true;
    }
};

inline wstring folder(){
    PWSTR local{};
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,KF_FLAG_DEFAULT,nullptr,&local)))return {};
    wstring dir(local);CoTaskMemFree(local);
    if(dir.size()<3 || dir[1]!=L':' || GetDriveTypeW(dir.substr(0,3).c_str())!=DRIVE_FIXED)return {};
    for(auto leaf:{L"\\DeskPulse",L"\\Diagnostics"}){
        dir+=leaf;
        if(!CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS)return {};
        auto flags=GetFileAttributesW(dir.c_str());
        if(flags==INVALID_FILE_ATTRIBUTES || !(flags&FILE_ATTRIBUTE_DIRECTORY) || (flags&FILE_ATTRIBUTE_REPARSE_POINT))return {};
    }
    return dir;
}
inline wstring sessionName(const wstring &dir){
    SYSTEMTIME t{};GetSystemTime(&t);
    wchar_t file[100]{};
    swprintf_s(file,L"\\session-%04u%02u%02u-%02u%02u%02u-%03uZ-%lu.csv",
        unsigned(t.wYear),unsigned(t.wMonth),unsigned(t.wDay),unsigned(t.wHour),
        unsigned(t.wMinute),unsigned(t.wSecond),unsigned(t.wMilliseconds),GetCurrentProcessId());
    return dir+file;
}

class Recorder {
    std::mutex guard;
    std::condition_variable changed;
    std::thread worker;
    bool stopping=false;
    Display view{};
    std::atomic<bool> failed{false};
    bool record(const Hardware &hardware,const wstring &path){
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
        Journal log;
        if(!log.open(path))return false;
        Counters counters;
        std::unique_ptr<GpuQuery> fallback;
        for(;;){
            const auto deadline=Clock::now()+std::chrono::seconds(2);
            SYSTEMTIME utc{};GetSystemTime(&utc);
            Display d;
            {
                std::lock_guard lock(guard);
                if(stopping)return true;
                d=view;
            }
            Sample s=counters.read();
            s.display(d);
            // Reuse recent widget values. When hidden or covered, ask WDDM
            // only for total adapter memory and engine time. No FrameView,
            // process snapshots, GPU user-mode driver calls or overlay wakeup.
            if(d.mode==Mode::inactive){
                fallback.reset();
            }else if(d.sampled && s.up>=d.sampled && s.up-d.sampled<=3000){
                s.gpu=d.gpu;s.gpu2=d.gpu2;s.vram=d.vram;
                if(fallback)fallback->reset();
            }else if(!hardware.cards.empty()){
                if(!fallback)fallback=std::make_unique<GpuQuery>(false);
                Frame f;fallback->read(hardware,counters.cpuOnly,f);
                s.gpu=f.gpu[0];s.gpu2=f.gpu[1];s.vram=f.vram<0?unknown:f.vram/MiB;
            }
            if(!log.write(s,utc))return false;
            std::unique_lock lock(guard);
            if(changed.wait_until(lock,deadline,[&]{return stopping;}))return true;
        }
    }
public:
    bool enabled()const{return worker.joinable();}
    bool error()const{return failed.load();}
    void start(const Hardware &hardware,const wstring &dir){
        if(enabled())return;
        stopping=false;failed=false;
        try {
            worker=std::thread([this,hardware,dir]{
                try {if(dir.empty() || !record(hardware,sessionName(dir)))failed=true;}
                catch(...){failed=true;}
            });
        } catch(...){failed=true;}
    }
    void publish(Mode mode,bool sensors,const Frame &frame,u64 sampled,const GameStats &stats={}){
        if(!enabled())return;
        Display d;
        d.mode=mode;d.sensors=sensors;d.game=stats;
        d.painted=GetTickCount64();
        if(mode==Mode::desktop || mode==Mode::overlay){
            d.sampled=sampled;d.gpu=frame.gpu[0];d.gpu2=frame.gpu[1];d.vram=frame.vram<0?unknown:frame.vram/MiB;
        }
        std::lock_guard lock(guard);view=d;
    }
    void stop(){
        if(enabled()){
            {std::lock_guard lock(guard);stopping=true;}
            changed.notify_one();worker.join();
        }
        view={};failed=false;
    }
    ~Recorder(){stop();}
};
}
