#include "gaming.h"
#ifdef DESKPULSE_FRAMEVIEW
#include <FvSDK.h>
#include <winsvc.h>
#endif

namespace pulse {
DWORD foregroundPid(){
    HWND h=GetForegroundWindow();
    if(!h || h==GetShellWindow())return 0;
    wchar_t cls[64]{};
    GetClassNameW(h,cls,64);
    if(!wcscmp(cls,L"WorkerW") || !wcscmp(cls,L"Progman") || !wcscmp(cls,L"Shell_TrayWnd"))return 0;
    DWORD pid{};
    GetWindowThreadProcessId(h,&pid);
    return pid==GetCurrentProcessId()?0:pid;
}
bool GameMonitor::available(){
#ifdef DESKPULSE_FRAMEVIEW
    wchar_t path[MAX_PATH]{};
    UINT n=GetSystemDirectoryW(path,MAX_PATH);
    if(!n || n>=MAX_PATH-20)return false;
    wcscat_s(path,L"\\FvSDK_x64.dll");
    return GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES;
#else
    return false;
#endif
}

#ifdef DESKPULSE_FRAMEVIEW
namespace {
// Query only. Starting/stopping FrameView belongs to the SDK. In particular,
// opening a new session while the old service is STOP_PENDING can stall both.
bool serviceSettled(){
    SC_HANDLE scm=OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT);
    if(!scm)return false;
    SC_HANDLE service=OpenServiceW(scm,L"FvSvc",SERVICE_QUERY_STATUS);
    CloseServiceHandle(scm);
    if(!service)return false;
    SERVICE_STATUS state{};
    bool ok=QueryServiceStatus(service,&state)!=FALSE;
    CloseServiceHandle(service);
    return ok && (state.dwCurrentState==SERVICE_STOPPED || state.dwCurrentState==SERVICE_RUNNING);
}
struct Session {
    bool initialized=false,started=false;
    FvSession session{};
    HANDLE pipe{}; // borrowed from the session, closed by FvSDK_StopSession
    bool begin(){
        if(!SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32) || !GameMonitor::available())return false;
        initialized=FvSDK_Initialize()==FV_SUCCESS;
        if(!initialized || FvSDK_CreateSession(&session)!=FV_SUCCESS || !session)return false;
        FvMetricType metrics[]{eFrame,eCPUPkgTemp,eGPUTemp};
        started=FvSDK_EnableMetrics(session,metrics,3)==FV_SUCCESS;
        if(started && FvSDK_GetPerFrameDataPipe(session,&pipe)!=FV_SUCCESS)pipe=nullptr;
        return started;
    }
    bool drain(PresentStream &stream){
        if(!pipe)return true;
        // Bound each pass even if the producer is faster than the reader.
        char buf[16384];
        for(int batch=0;batch<32;++batch){
            DWORD avail{},n{};
            if(!PeekNamedPipe(pipe,nullptr,0,nullptr,&avail,nullptr))return false;
            if(!avail)break;
            if(!ReadFile(pipe,buf,std::min<DWORD>(sizeof(buf),avail),&n,nullptr) && GetLastError()!=ERROR_MORE_DATA)return false;
            if(!n)break;
            stream.feed({buf,n});
        }
        return true;
    }
    bool temperatures(GameData &data,u64 now){
        auto status=FvSDK_SampleData(session,FVSDK_SAMPLEDATA_DONOTWAIT);
        if(status==FV_NO_DATA)return true;
        if(status!=FV_SUCCESS)return false;
        CPUPkgTemp cpu[16];
        GPUTemp gpu[128];
        Samples rows[2];
        rows[0].type=eCPUPkgTemp;rows[0].mData=cpu;rows[0].mNumSamples=std::size(cpu);
        rows[1].type=eGPUTemp;rows[1].mData=gpu;rows[1].mNumSamples=std::size(gpu);
        status=FvSDK_ReadData(session,rows,2);
        if(status==FV_NO_DATA)return true;
        if(status!=FV_SUCCESS || rows[0].mNumSamples>std::size(cpu) || rows[1].mNumSamples>std::size(gpu))return false;
        for(size_t i=0;i<rows[0].mNumSamples;++i)data.cpu.accept(cpu[i].mCPUPkgTemp,now);
        for(size_t i=0;i<rows[1].mNumSamples;++i){
            auto &g=gpu[i];
            if(g.mGPUIndex>=data.gpu.size() || !g.mVendorId)continue;
            auto &card=data.gpu[g.mGPUIndex];
            if(card.vendor!=g.mVendorId)card={g.mVendorId,{}};
            card.temp.accept(g.mGPUTemp,now);
        }
        return true;
    }
    ~Session(){
        if(started)FvSDK_StopSession(session);
        if(session)FvSDK_DestroySession(session);
        if(initialized)FvSDK_Shutdown();
    }
};
}
#endif

void GameMonitor::enable(bool on){
    std::lock_guard lock(guard);
    if(wanted==on)return;
    if(on && !worker.joinable()){
        if(!available())return;
        try {worker=std::thread(&GameMonitor::run,this);}
        catch(const std::system_error &){return;}
    }
    wanted=on;++generation;latest={};
    changed.notify_one();
}
GameMonitor::~GameMonitor(){
    {
        std::lock_guard lock(guard);
        quitting=true;changed.notify_one();
    }
    if(worker.joinable())worker.join();
}
void GameMonitor::run(){
#ifdef DESKPULSE_FRAMEVIEW
    using namespace std::chrono_literals;
    LARGE_INTEGER hz{};
    QueryPerformanceFrequency(&hz);
    std::unique_lock lock(guard);
    while(!quitting){
        changed.wait(lock,[&]{return wanted || quitting;});
        if(quitting)break;
        const u64 requested=generation;
        auto cancelled=[&]{return quitting || generation!=requested;};
        if(changed.wait_for(lock,800ms,cancelled))continue;
        lock.unlock();
        bool ready=serviceSettled();
        lock.lock();
        if(!ready || cancelled())continue;
        lock.unlock();
        bool failed=false;
        {
            Session session;
            PresentStream stream{u64(hz.QuadPart)};
            GameData current{};
            u64 nextSensor=0,closeAt=0;
            failed=!session.begin();
            // Rapid hide/show should keep a single session. A close while the
            // service is still warming up can also leave its worker spinning.
            const u64 stableAt=GetTickCount64()+2000;
            while(!failed){
                lock.lock();
                const bool exiting=quitting;
                const bool active=wanted && !exiting;
                const u64 id=generation;
                lock.unlock();
                const u64 now=GetTickCount64();
                if(active)closeAt=0;
                else {
                    if(!closeAt)closeAt=now+2000;
                    if(now>=stableAt && (exiting || now>=closeAt))break;
                }
                // Discard pipe data during the brief grace period. No hidden
                // foreground process is selected and no sensor is queried.
                current.pid=active?target():0;
                stream.select(current.pid);
                if(!session.drain(stream)){failed=true;break;}
                if(active && now>=nextSensor){
                    if(!session.temperatures(current,now)){failed=true;break;}
                    nextSensor=now+950;
                }
                LARGE_INTEGER qpc{};QueryPerformanceCounter(&qpc);
                current.fps=stream.rate(u64(qpc.QuadPart));
                current.updated=now;
                lock.lock();
                if(active && generation==id && !quitting)latest=current;
                changed.wait_for(lock,250ms,[&]{return quitting!=exiting || generation!=id;});
                lock.unlock();
            }
        }
        lock.lock();
        if(!quitting){
            latest={};
            // The Windows service may still be shutting down after Shutdown.
            // Never interrupt the quiet interval with a new start request.
            changed.wait_for(lock,failed?20s:1s,[&]{return quitting;});
        }
    }
#endif
}
}
