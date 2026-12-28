#include "main.cpp"
#include <cstdio>

using namespace pulse;
static int checks=0;
static OverlayOptions stored;
static int saves=0;
#define TEST(e) do { ++checks; if(!(e)){printf("FAIL line %d %s (OS %lu)\n",__LINE__,#e,GetLastError());return false;} } while(false)

static bool verify(bool benchmark) {
    auto inst=GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.lpfnWndProc=Widget::handle;wc.hInstance=inst;wc.lpszClassName=L"DeskPulse.TestOnPrivateDesktop";
    TEST(RegisterClassExW(&wc));
    Widget w(inst);
    w.persistOverlay=[](const OverlayOptions &o){stored=o;++saves;};
    w.dpi=int(GetDpiForSystem());
    w.layout.mini=false;w.seconds=2;
    auto pos=w.home();
    TEST(CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,L"DeskPulse QA",WS_POPUP,pos.x,pos.y,w.w(),w.h(),nullptr,nullptr,inst,&w));
    w.frame=w.data.sample();
    w.draw(); w.anchor(true);
    // Keep the installed widget's Ctrl+Alt+O registration intact.
    w.setHotkey(true,VK_F24);TEST(w.hotkeyRegistered);
    w.setVisibilityHotkey(true,VK_F23);TEST(w.visibilityRegistered);
    auto devices=monitors();
    printf("Isolated desktop: %zu displays, shortcut registered\n",devices.size());
    TEST(!devices.empty());
    w.overlay.options={};
    POINT saved=w.location();
    HWND under=CreateWindowExW(0,L"STATIC",L"Input target",WS_POPUP|SS_NOTIFY,0,0,400,300,nullptr,nullptr,inst,nullptr);
    TEST(under!=nullptr);
    ShowWindow(under,SW_SHOW);
    SetActiveWindow(under);
    HWND focus=GetActiveWindow();
    TEST(focus==under);
    auto startCount=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    auto press=[&](){SendMessageW(w.win,WM_HOTKEY,keyOverlay,MAKELPARAM(MOD_CONTROL|MOD_ALT,VK_F24));};
    auto visibility=[&](){SendMessageW(w.win,WM_HOTKEY,keyVisibility,MAKELPARAM(MOD_CONTROL|MOD_ALT,VK_F23));};
    w.openMemory();
    TEST(w.panel.kind==Detail::memory);
    press();
    TEST(w.overlay.active() && !IsWindowVisible(w.win) && IsWindowVisible(w.overlay.hwnd));
    TEST(w.panel.kind==Detail::list && !w.memoryQuery);
    TEST(GetActiveWindow()==focus);
    visibility();
    TEST(w.hidden && w.overlaySuspended && !w.overlay.active() && !IsWindowVisible(w.win));
    TEST(!w.overlay.surface && !w.memoryQuery && w.resumeMemory);
    w.sleep(true,true);visibility();TEST(w.hidden && !w.overlay.active());
    w.sleep(false,true);TEST(w.hidden && !w.overlay.active());
    visibility();
    TEST(!w.hidden && !w.overlaySuspended && w.overlay.active() && !IsWindowVisible(w.win));
    TEST(w.resumeMemory && !w.resumeHidden && GetActiveWindow()==focus);
    press();
    TEST(!w.overlay.active() && IsWindowVisible(w.win) && w.panel.kind==Detail::memory);
    TEST(w.location().x==saved.x && w.location().y==saved.y);
    TEST(!(GetWindowLongPtrW(w.win,GWL_EXSTYLE)&WS_EX_TOPMOST));
    w.resetPanel();
    w.hide();press();TEST(w.overlay.active());press();TEST(w.hidden && !w.overlay.active() && !IsWindowVisible(w.win));
    visibility();TEST(w.overlay.active() && w.resumeHidden);
    visibility();TEST(!w.overlay.active() && w.hidden && w.overlaySuspended);
    visibility();TEST(w.overlay.active() && w.resumeHidden);
    press();TEST(!w.overlay.active() && w.hidden && !w.overlaySuspended);
    w.show();
    w.setVisibilityHotkey(false);
    visibility();TEST(!w.overlay.active() && w.hotkeyRegistered && !w.visibilityRegistered);
    w.setVisibilityHotkey(true,VK_F23);TEST(w.visibilityRegistered);
    w.setHotkey(false);
    visibility();TEST(w.overlay.active() && !w.hotkeyRegistered);
    visibility();TEST(w.hidden && w.overlaySuspended);
    w.command(toggleWidget);TEST(!w.overlaySuspended && !w.hidden && IsWindowVisible(w.win));
    w.setHotkey(true,VK_F24);TEST(w.hotkeyRegistered);
    LPARAM icon=MAKELPARAM(px(197,w.dpi),px(25,w.dpi));
    SendMessageW(w.win,WM_LBUTTONDOWN,MK_LBUTTON,icon);
    SendMessageW(w.win,WM_LBUTTONUP,0,icon);
    TEST(w.overlay.active() && IsWindowVisible(w.overlay.hwnd));
    for(auto &d:devices){
        printf("Work area %ld,%ld..%ld,%ld at %d dpi\n",d.info.rcWork.left,d.info.rcWork.top,d.info.rcWork.right,d.info.rcWork.bottom,d.dpi);
        w.overlay.options.device.clear();
        w.overlay.display=d;
        w.paintOverlay();
        RECT before{},after{};TEST(GetWindowRect(w.overlay.hwnd,&before));
        visibility();TEST(w.hidden && w.overlaySuspended && !IsWindowVisible(w.win));
        visibility();TEST(w.overlay.active() && w.overlay.display.handle==d.handle && w.overlay.options.device.empty());
        TEST(GetWindowRect(w.overlay.hwnd,&after) && EqualRect(&before,&after));
        TEST(GetActiveWindow()==focus);
        auto a=d.info.rcWork;
        SetWindowPos(under,HWND_TOP,a.left,a.top,a.right-a.left,a.bottom-a.top,SWP_SHOWWINDOW|SWP_NOACTIVATE);
        w.overlay.options.device=d.info.szDevice;
        w.overlay.reflow();
        for(int i=0;i<4;i++) for(bool strip:{false,true}){
            w.overlay.options.corner=Corner(i);w.overlay.options.strip=strip;
            w.paintOverlay();
            HWND h=w.overlay.hwnd;
            TEST(h && IsWindowVisible(h));
            auto style=GetWindowLongPtrW(h,GWL_EXSTYLE);
            auto wanted=WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT;
            TEST((style&wanted)==wanted);
            TEST(SendMessageW(h,WM_NCHITTEST,0,0)==HTTRANSPARENT);
            TEST(SendMessageW(h,WM_MOUSEACTIVATE,0,0)==MA_NOACTIVATE);
            TEST(GetActiveWindow()==focus);
            RECT r{};TEST(GetWindowRect(h,&r));
            TEST(r.left>=a.left && r.right<=a.right && r.top>=a.top && r.bottom<=a.bottom);
            TEST((i%2?a.right-r.right:r.left-a.left)<=px(14,d.dpi)+1);
            TEST((i<2?r.top-a.top:a.bottom-r.bottom)<=px(14,d.dpi)+1);
            POINT probe{(r.left+r.right)/2,(r.top+r.bottom)/2};
            HWND receiver=WindowFromPoint(probe);
            if(receiver!=under){
              printf("Probe %ld,%ld gives %p for underlying %p vs overlay %p, hit %lld\n",probe.x,probe.y,(void*)receiver,(void*)under,(void*)h,
                      (long long)SendMessageW(under,WM_NCHITTEST,0,MAKELPARAM(probe.x,probe.y)));
            }
            TEST(receiver==under);
        }
    }
    for(bool game:{false,true})for(bool line:{false,true}){
        w.overlay.options.gaming=game;
        w.overlay.options.strip=line;
        w.paintOverlay();
        for(auto &d:devices){
            HWND h=w.overlay.hwnd;
            auto a=d.info.rcWork;
            SetWindowPos(under,HWND_TOP,a.left,a.top,a.right-a.left,a.bottom-a.top,SWP_SHOWWINDOW|SWP_NOACTIVATE);
            w.command(moveOverlay);
            TEST(w.overlay.armed && !w.overlay.dragging);
            TEST(!(GetWindowLongPtrW(h,GWL_EXSTYLE)&WS_EX_TRANSPARENT));
            TEST(SendMessageW(h,WM_NCHITTEST,0,0)==HTCLIENT && SendMessageW(h,WM_MOUSEACTIVATE,0,0)==MA_NOACTIVATE);
            RECT r{};TEST(GetWindowRect(h,&r));
            TEST(WindowFromPoint({r.left+16,r.top+16})==h);
            SendMessageW(h,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(16,16));
            TEST(w.overlay.dragging);
            visibility();TEST(w.overlay.dragging && w.overlay.active() && !w.hidden);
            POINT aim{a.left+210,a.top+236};
            SendMessageW(h,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(aim.x-r.left,aim.y-r.top));
            TEST(GetWindowRect(h,&r) && r.left==aim.x-16 && r.top==aim.y-16);
            w.paintOverlay();
            TEST(GetWindowRect(h,&r) && r.left==aim.x-16 && r.top==aim.y-16);
            int before=saves;
            SendMessageW(h,WM_LBUTTONUP,0,MAKELPARAM(16,16));
            TEST(!w.overlay.armed && !w.overlay.dragging && GetCapture()!=h);
            TEST(saves==before+1 && stored.custom() && stored.device==d.info.szDevice);
            TEST(w.overlay.display.handle==d.handle && w.overlay.surface->dpi==d.dpi);
            TEST(GetWindowRect(h,&r) && r.left>=a.left && r.top>=a.top && r.right<=a.right && r.bottom<=a.bottom);
            TEST(abs(r.left-aim.x+16)<12 && abs(r.top-aim.y+16)<12);
            TEST(GetWindowLongPtrW(h,GWL_EXSTYLE)&WS_EX_TRANSPARENT);
            TEST(SendMessageW(h,WM_NCHITTEST,0,0)==HTTRANSPARENT);
            TEST(WindowFromPoint(aim)==under && GetActiveWindow()==focus);
            RECT same{};w.paintOverlay();TEST(GetWindowRect(h,&same) && EqualRect(&same,&r));
            w.overlay.arm(true);
            SendMessageW(h,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(16,16));
            SendMessageW(h,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(116,116));
            SendMessageW(h,WM_CANCELMODE,0,0);
            TEST(!w.overlay.armed && GetWindowRect(h,&same) && EqualRect(&same,&r) && saves==before+1);
            w.overlay.requestMove();w.overlay.moveUntil=1;w.overlay.poll();
            TEST(!w.overlay.armed && WindowFromPoint(aim)==under);
        }
    }
    w.overlay.options.gaming=false;
    w.overlay.options.strip=false;
    w.paintOverlay();
    RECT a1{},a2{};TEST(GetWindowRect(w.overlay.hwnd,&a1));
    visibility();TEST(!w.overlay.active() && w.overlaySuspended && w.hidden);
    visibility();TEST(GetWindowRect(w.overlay.hwnd,&a2) && EqualRect(&a1,&a2));
    press();TEST(!w.overlay.active() && w.location().x==saved.x && w.location().y==saved.y);
    press();TEST(GetWindowRect(w.overlay.hwnd,&a2) && EqualRect(&a1,&a2));
    w.command(cornerTL);TEST(!w.overlay.options.custom() && !stored.custom());
    w.overlay.options.gaming=benchmark;w.overlay.running(true);
    w.sleep(true,true);TEST(!IsWindowVisible(w.overlay.hwnd));
    w.sleep(false,true);TEST(IsWindowVisible(w.overlay.hwnd));
    w.next=0; w.tick();TEST(!w.frame.appsOk && w.frame.apps.empty());
    if(benchmark){
        FILETIME created{},end{},startK{},startU{},lastK{},lastU{};
        GetProcessTimes(GetCurrentProcess(),&created,&end,&startK,&startU);
        auto t=Clock::now();
        auto first=w.history.samples.size();
        for(int i=0;i<60;++i){
            for(int j=0;j<16;++j){Sleep(62);w.overlay.poll();}
            w.tick();
        }
        auto stats=w.overlay.game.read(w.data.hardware);
        printf("CPU %.1f C, GPU %.1f C\n",stats.cpu,stats.gpu[0]);
        double elapsed=std::chrono::duration<double>(Clock::now()-t).count();
        GetProcessTimes(GetCurrentProcess(),&created,&end,&lastK,&lastU);
        double cpu=(number(lastK)+number(lastU)-number(startK)-number(startU))/1e7;
        printf("Overlay %.3f seconds, CPU %.5f seconds, %.4f%% total load. GPU history %zu -> %zu samples.\n",
            elapsed,cpu,100*cpu/elapsed/GetActiveProcessorCount(ALL_PROCESSOR_GROUPS),first,w.history.samples.size());
        TEST(w.history.samples.size()>=30 && w.frame.apps.empty());
    }
    w.command(toggleWidget); TEST(!w.overlay.active() && w.hidden && !IsWindowVisible(w.win));
    w.overlay.options.gaming=false;
    w.show(); w.command(toggleOverlay); TEST(w.overlay.active()); w.command(toggleOverlay);
    TEST(!w.overlay.active() && !w.hidden && IsWindowVisible(w.win));
    // Let delayed Windows UI initialization finish before measuring steady-state
    // handles. The isolated desktop can create input-method resources on startup.
    Sleep(1100);
    auto warm=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    auto users=GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS);
    printf("Resources initial %lu, warm %lu, USER %lu\n",startCount,warm,users);
    for(int i=0;i<100;++i){
        i18n::language=DWORD(i)%4;
        if(i%2==0){
            press();TEST(w.overlay.active());press();TEST(!w.overlay.active());
        }else{
            visibility();TEST(w.overlay.active());visibility();TEST(!w.overlay.active() && w.hidden && w.overlaySuspended);
            w.show();
        }
        TEST(FindWindowW(overlayClass,nullptr)==nullptr);
        if(i==0 || i%25==24)printf("toggle %d GDI %lu USER %lu\n",i+1,GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS),GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS));
    }
    TEST(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<=warm+2);
    TEST(GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS)<=users+2);
    TEST(GetActiveWindow()==focus);
    DestroyWindow(under);DestroyWindow(w.win);
    return true;
}
// Opt in on a machine with FrameView and a CPU package sensor. This deliberately
// toggles while initialization is in progress, then tests a fresh session.
static bool verifySensors(){
    TEST(GameMonitor::available());
    Hardware hardware;
    GameMonitor monitor([]()->DWORD{return 0;});
    auto active=[&](){
        auto stats=monitor.read(hardware);
        printf("CPU %.1f C, GPU %.1f C\n",stats.cpu,stats.gpu[0]);
        return stats.cpu>0;
    };
    for(int round=0;round<2;++round){
        monitor.enable(true);Sleep(1250);
        monitor.enable(false);TEST(!active());
        monitor.enable(true);Sleep(5400);
        TEST(active());
        for(int i=0;i<8;++i){
            monitor.enable(false);Sleep(95);
            monitor.enable(true);Sleep(60);
        }
        Sleep(1300);
        TEST(active());
        monitor.enable(false);Sleep(4800);
        TEST(!active());
    }
    return true;
}
int main(int argc,char **argv){
    if(argc==2 && !strcmp(argv[1],"sensors"))return verifySensors()?0:1;
    wchar_t name[100];swprintf_s(name,L"DeskPulse_%lu",GetCurrentProcessId());
    HDESK prev=GetThreadDesktop(GetCurrentThreadId());
    HDESK desk=CreateDesktopW(name,nullptr,nullptr,0,DESKTOP_READOBJECTS|DESKTOP_CREATEWINDOW|DESKTOP_WRITEOBJECTS|DESKTOP_ENUMERATE,nullptr);
    if(!desk || !SetThreadDesktop(desk)){printf("Desktop unavailable %lu\n",GetLastError());return 2;}
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    ULONG_PTR token{};
    Gdiplus::GdiplusStartupInput input;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok) return 1;
    bool ok=verify(argc>1);
    Gdiplus::GdiplusShutdown(token);
    SetThreadDesktop(prev);CloseDesktop(desk);
    printf("%d UI assertions %s\n",checks,ok?"PASS":"FAIL");
    return ok?0:1;
}
