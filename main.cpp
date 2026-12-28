#include "sampler.h"
#include "view.h"
#include "overlay.h"
#include "recorder.h"
#include <windowsx.h>
#include <shellapi.h>
#include <wtsapi32.h>

namespace pulse {
constexpr auto className=L"DeskPulse.Widget.1";
constexpr auto prefKey=L"Software\\DeskPulse";
constexpr auto runKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr UINT onTray=WM_APP+10, showWidget=WM_APP+11;
constexpr int keyVisibility=32;
enum Choice : UINT { toggleWidget=1,compact,automatic,resetPosition,taskManager,quit,memoryInfo,toggleOverlay,shortcut,
                     quick=10,normal,slow,automaticSort=20,byCpu,byGpu,byRam,byCard0,byCard1,byVram,
                     chartMode=30,lineMode,cornerTL,cornerTR,cornerBL,cornerBR,opacity75,opacity90,opacity100,
                     moveOverlay,gameSensors,visibilityShortcut,autoDisplay=50,firstDisplay,
                     toggleDiagnostics=500,openDiagnostics,firstLanguage=600 };

DWORD readSetting(PCWSTR name,DWORD fallback){
    DWORD n{},size=sizeof(n);
    return RegGetValueW(HKEY_CURRENT_USER,prefKey,name,RRF_RT_REG_DWORD,nullptr,&n,&size)==ERROR_SUCCESS?n:fallback;
}
void saveSetting(PCWSTR name,DWORD n) {
    RegSetKeyValueW(HKEY_CURRENT_USER,prefKey,name,REG_DWORD,&n,sizeof(n));
}
void saveOverlayPosition(const OverlayOptions &o){
    saveSetting(L"OverlayX",DWORD(o.relative.x));
    saveSetting(L"OverlayY",DWORD(o.relative.y));
    saveSetting(L"OverlayCorner",DWORD(o.corner));
    RegSetKeyValueW(HKEY_CURRENT_USER,prefKey,L"OverlayDisplay",REG_SZ,o.device.c_str(),
                    DWORD((o.device.size()+1)*sizeof(wchar_t)));
}
bool startup() {
    DWORD bytes{};
    return RegGetValueW(HKEY_CURRENT_USER,runKey,L"DeskPulse",RRF_RT_REG_SZ,nullptr,nullptr,&bytes)==ERROR_SUCCESS;
}
// Only called from the user's explicit "Run at sign-in" menu command.
bool toggleStartup() {
    if(startup()) return RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,L"DeskPulse")==ERROR_SUCCESS;
    wchar_t file[MAX_PATH]{};
    DWORD n=GetModuleFileNameW(nullptr,file,MAX_PATH);
    if(!n || n>=MAX_PATH) return false;
    wstring value=wstring(L"\"")+file+L"\"";
    if(value.size()>259) return false;
    return RegSetKeyValueW(HKEY_CURRENT_USER,runKey,L"DeskPulse",REG_SZ,value.c_str(),
                           DWORD((value.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}
MONITORINFO info(HMONITOR display) {
    MONITORINFO mi{};
    mi.cbSize=sizeof(mi);
    GetMonitorInfoW(display,&mi);
    return mi;
}
RECT workArea(POINT p) { return info(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST)).rcWork; }
POINT clampTo(POINT p,RECT work,int w,int h) {
    p.x=std::clamp(p.x,work.left,std::max(work.left,work.right-w));
    p.y=std::clamp(p.y,work.top,std::max(work.top,work.bottom-h));
    return p;
}
struct Widget {
    HINSTANCE instance;
    HWND win{};
    HICON icon{};
    UINT taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    HPOWERNOTIFY powerRegistration{};
    bool locked=false,screenOff=false,covered=false,menuOpen=false,drag=false,tracking=false,needsScan=false;
    bool hidden=false;
    Overlay overlay;
    void (*persistOverlay)(const OverlayOptions &)=saveOverlayPosition;
    bool gamingAvailable=GameMonitor::available();
    bool resumeHidden=false,resumeMemory=false,overlaySuspended=false;
    bool hotkeyRegistered=false,visibilityRegistered=false;
    vector<Monitor> menuDisplays;
    HWND menuOwner{};
    int seconds=int(readSetting(L"Seconds",2));
    Order order=Order(readSetting(L"Order",0));
    Sampler data;
    diagnostics::Recorder recorder;
    Frame frame;
    Panel panel;
    CloseTarget pending;
    ULONGLONG armedAt=0;
    std::unique_ptr<MemoryQuery> memoryQuery;
    Layout layout{int(data.hardware.cards.size()),data.hardware.hasVram(),readSetting(L"Compact",0)!=0};
    History history;
    std::unique_ptr<Canvas> surface;
    int dpi=96;
    Hit hot=Hit::none,pressed=Hit::none;
    size_t page=0, pageCount=1;
    int wheel=0;
    POINT grab{}, start{};
    ULONGLONG next=0,prevSample=0;
    explicit Widget(HINSTANCE module):instance(module){
        if(seconds!=1 && seconds!=2 && seconds!=5) seconds=2;
        auto &o=overlay.options;
        o.strip=readSetting(L"OverlayLine",0)!=0;
        o.gaming=gamingAvailable && readSetting(L"OverlayGaming",1)!=0;
        o.relative={LONG(readSetting(L"OverlayX",DWORD(-1))),LONG(readSetting(L"OverlayY",DWORD(-1)))};
        o.corner=Corner(readSetting(L"OverlayCorner",DWORD(Corner::topRight)));
        o.opacity=int(readSetting(L"OverlayOpacity",90));
        o.sanitize();
        wchar_t device[CCHDEVICENAME]{};
        DWORD n=sizeof(device);
        if(RegGetValueW(HKEY_CURRENT_USER,prefKey,L"OverlayDisplay",RRF_RT_REG_SZ,nullptr,device,&n)==ERROR_SUCCESS)
            o.device=device;
        checkOrder();
    }
    void checkOrder(){
        if(int(order)<0 || order>Order::vram || (order==Order::vram && !layout.showVram)
           || (order==Order::card1 && layout.devices<2) || (order==Order::card0 && !layout.devices)) order=Order::balance;
    }
    POINT location()const{
        RECT r{};
        GetWindowRect(win,&r); return {r.left,r.top};
    }
    int w() const{return px(width,dpi);}
    int h() const{return px(layout.height(),dpi);}
    POINT home()const{
        RECT area=workArea({0,0});
        return {area.right-w()-px(22,dpi),area.top+px(22,dpi)};
    }
    void savePosition(){
        POINT p=location();
        saveSetting(L"X",DWORD(p.x)); saveSetting(L"Y",DWORD(p.y));
    }
    void relocate(POINT p){
        RECT work=workArea({p.x+w()/2,p.y+h()/2});
        p=clampTo(p,work,w(),h());
        SetWindowPos(win,nullptr,p.x,p.y,w(),h(),SWP_NOZORDER|SWP_NOACTIVATE);
    }
    void draw(){
        if(overlay.active() || hidden) return;
        if(!surface || surface->w!=w() || surface->h!=h()) surface=std::make_unique<Canvas>(layout.height(),dpi);
        if(!surface->bits) return;
        surface->paint(layout,data.hardware,frame,history,order,hot,page,&pageCount,panel);
        page=std::min(page,pageCount-1);
        POINT pos=location(), src{};
        SIZE size{w(),h()};
        BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        UpdateLayeredWindow(win,nullptr,&pos,&size,surface->dc,&src,0,&blend,ULW_ALPHA);
    }
    // Keep an ordinary, non-activating window at the bottom of the Z order.
    // The shell and all other processes' windows stay untouched.
    void anchor(bool makeVisible=false) {
        if(hidden || overlay.active() || drag || menuOpen) return;
        SetWindowPos(win,HWND_BOTTOM,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER
                   |(makeVisible?SWP_SHOWWINDOW:0));
    }
    bool visible()const{
        if(!IsWindowVisible(win) || IsIconic(win)) return false;
        POINT p=location();
        int a=px(14,dpi),b=w()-a,c=h()-a;
        for(auto pt:{POINT{w()/2,h()/2},POINT{a,a},POINT{b,a},POINT{a,c},POINT{b,c},
                     POINT{w()/2,a},POINT{w()/2,c},POINT{a,h()/2},POINT{b,h()/2}}){
            if(WindowFromPoint({p.x+pt.x,p.y+pt.y})==win) return true;
        }
        return false;
    }
    void publish(const GameStats &stats={}){
        using diagnostics::Mode;
        if(!recorder.enabled())return;
        Mode mode=locked || screenOff?Mode::inactive:hidden?Mode::hidden:
                  overlay.active()?Mode::overlay:covered?Mode::covered:Mode::desktop;
        recorder.publish(mode,mode==Mode::overlay && overlay.options.gaming,frame,prevSample,stats);
    }
    void tick(){
        if(hidden || locked || screenOff || drag || menuOpen || pressed!=Hit::none) return;
        ULONGLONG now=GetTickCount64();
        if(!overlay.active()){
            if(!IsWindowVisible(win)) anchor(true);
            else if(GetWindow(win,GW_HWNDNEXT)!=GetShellWindow()) anchor();
            if(!visible()){
                if(panel.kind==Detail::confirm) resetPanel();
                if(!covered){covered=true;publish();}
                return;
            }
        }
        if((panel.kind==Detail::confirm && now-armedAt>20000) ||
           ((panel.kind==Detail::sent || panel.kind==Detail::cancelled) && now-armedAt>4000)){
            resetPanel();draw();
        }
        if(!covered && !needsScan && now+60<next){
            if(overlay.active() && overlay.options.gaming)paintOverlay();
            return;
        }
        bool warmup=false;
        if(needsScan){
            data.rescan(); history.clear();
            layout.devices=int(data.hardware.cards.size()); layout.showVram=data.hardware.hasVram();
            checkOrder(); relocate(location());
            if(overlay.active()) overlay.reflow();
            needsScan=false; warmup=true;
        }
        if(covered && now-prevSample>ULONGLONG(seconds+1)*1000){
            data.restart(); history.clear(); warmup=true;
        }
        covered=false;
        frame=data.sample(!layout.mini && !overlay.active());
        if(memoryQuery) memoryQuery->read(panel,data.hardware,data.gpu);
        history.append(frame);
        prevSample=now;
        next=now+1000*(warmup?1:seconds);
        if(overlay.active()) paintOverlay(); else {publish();draw();}
    }
    void setHotkey(bool enable,UINT key='O'){
        if(hotkeyRegistered) UnregisterHotKey(win,keyOverlay);
        hotkeyRegistered=enable && RegisterHotKey(win,keyOverlay,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,key);
    }
    void setVisibilityHotkey(bool enable,UINT key='H'){
        if(visibilityRegistered)UnregisterHotKey(win,keyVisibility);
        visibilityRegistered=enable && RegisterHotKey(win,keyVisibility,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,key);
    }
    void paintOverlay(){
        if(overlay.active() && !screenOff && !locked){
            GameStats observed;
            if(!overlay.paint(data.hardware,frame,history,&observed)) leaveOverlay();
            else publish(observed);
        }
    }
    void enterOverlay(HMONITOR initialScreen=nullptr){
        if(locked || screenOff || drag || menuOpen || pressed!=Hit::none || overlay.active()) return;
        if(!initialScreen && overlaySuspended)initialScreen=overlay.display.handle;
        if(!overlay.start(instance,win,initialScreen)) return;
        if(!overlaySuspended){
            resumeMemory=panel.kind==Detail::memory;
            resumeHidden=hidden;
        }
        overlaySuspended=false;
        resetPanel();
        hidden=false;
        ShowWindow(win,SW_HIDE);
        surface.reset();
        if(data.ps.total==0 || frame.cpu<0 || GetTickCount64()-prevSample>ULONGLONG(seconds+1)*1000){
            covered=true; next=0; tick();
        }else{
            covered=false;
            paintOverlay();
        }
        if(!overlay.active())return;
        SetTimer(win,1,1000,nullptr); tray(true,true);
    }
    void leaveOverlay(){
        if(!overlay.active()) return;
        overlay.stop();
        if(resumeHidden) hide();
        else {
            if(resumeMemory) {
                memoryQuery=std::make_unique<MemoryQuery>();
                memoryQuery->read(panel,data.hardware,data.gpu);
            }
            show();
        }
    }
    void toggleMode(){
        if(overlay.active()) leaveOverlay();
        else enterOverlay();
    }
    void toggleVisibility(){
        // Preserve the desktop return state, but release all overlay resources.
        if(overlay.active())hide();
        else enterOverlay();
    }
    void show(){
        if(overlay.active()) overlay.stop();
        overlaySuspended=false;
        hidden=false;
        const bool rebuilding=!surface;
        if(rebuilding){
            if(!layout.mini && !locked && !screenOff && frame.apps.empty()) {
                frame=data.sample(true);
                prevSample=GetTickCount64();
            }
            draw();
        }
        anchor(true);
        if(!locked && !screenOff) {
            SetTimer(win,1,1000,nullptr);
            if(rebuilding && !covered) next=GetTickCount64()+1000;
            else if(covered) { next=0; tick(); }
        }
        publish();tray(true,true);
    }
    void hide(){
        if(overlay.active()){
            overlaySuspended=true;
            overlay.stop();
        }
        resetPanel();
        hidden=true; covered=true; hot=Hit::none;
        publish();
        KillTimer(win,1);
        ShowWindow(win,SW_HIDE);
        tray(true,true);
    }
    void tray(bool add,bool update=false) {
        NOTIFYICONDATAW ni{};
        ni.cbSize=sizeof(ni); ni.hWnd=win; ni.uID=1;
        ni.uFlags=NIF_TIP|NIF_MESSAGE|NIF_ICON;
        ni.hIcon=icon;
        ni.uCallbackMessage=onTray;
        wcscpy_s(ni.szTip,overlay.active()?i18n::get(i18n::Key::tipOverlay):
                 hidden?i18n::get(i18n::Key::tipHidden):i18n::get(i18n::Key::tipUsage));
        if(visibilityRegistered)wcscat_s(ni.szTip,overlay.active()?i18n::get(i18n::Key::tipHide):i18n::get(i18n::Key::tipShow));
        if(hotkeyRegistered)wcscat_s(ni.szTip,i18n::get(i18n::Key::tipSwitch));
        Shell_NotifyIconW(update?NIM_MODIFY:add?NIM_ADD:NIM_DELETE,&ni);
    }
    void resetPanel() {
        memoryQuery.reset(); panel={}; pending={}; armedAt=0; hot=Hit::none;
    }
    void openMemory() {
        resetPanel();
        if(layout.mini) command(compact);
        memoryQuery=std::make_unique<MemoryQuery>();
        memoryQuery->read(panel,data.hardware,data.gpu); draw();
    }
    void inspect(size_t index){
        if(panel.kind!=Detail::list || layout.mini || hidden) return;
        auto shown=ranked(frame,order,numApps,page*numApps);
        if(index>=shown.size()) return;
        auto &app=*shown[index];
        resetPanel();
        panel.name=app.name;
        panel.hint=findTarget(app,pending);
        if(panel.hint.empty()){
            panel.kind=Detail::confirm;
            armedAt=GetTickCount64();
            if(app.name==L"Codex")
                panel.hint=i18n::get(i18n::Key::chat);
            else if(app.exe==L"chrome.exe" || app.exe==L"msedge.exe" || app.exe==L"firefox.exe" ||
                    app.exe==L"brave.exe" || app.exe==L"opera.exe" || app.exe==L"vivaldi.exe")
                panel.hint=i18n::get(i18n::Key::tabs);
            else panel.hint=i18n::get(i18n::Key::save);
        }else panel.kind=Detail::blocked;
        draw();
    }
    void confirmClose() {
        if(panel.kind!=Detail::confirm || hidden || screenOff || locked || !visible())return;
        ULONGLONG elapsed=GetTickCount64()-armedAt;
        if(elapsed<500) return;
        bool sent=false;
        if(elapsed<=20000){
            for(const auto &app:frame.apps) if(app.exe==pending.exe && app.name==pending.name){
                sent=requestClose(pending,app);break;
            }
        }
        pending={}; armedAt=GetTickCount64();
        panel.kind=sent?Detail::sent:Detail::cancelled;
        panel.hint=sent?i18n::get(i18n::Key::saved):i18n::get(i18n::Key::changed);
        draw();
    }
    void flip(bool forward){
        if(layout.mini || panel.kind!=Detail::list) return;
        if(forward && page+1<pageCount) ++page;
        else if(!forward && page) --page;
        else return;
        draw();
    }
    void select(Order sort,bool toggle=false) {
        if(panel.kind!=Detail::list) toggle=false;
        resetPanel();
        page=0; wheel=0;
        order=toggle && order==sort && !layout.mini ? Order::balance : sort;
        checkOrder(); saveSetting(L"Order",DWORD(order));
        if(layout.mini) command(compact); else draw();
    }
    void command(UINT id) {
        if(id>=firstLanguage && id<firstLanguage+ARRAYSIZE(i18n::names)){
            i18n::language=id-firstLanguage;
            saveSetting(L"Language",i18n::language);
            resetPanel();
            SetWindowTextW(win,i18n::get(i18n::Key::title));
            tray(true,true);
            if(overlay.active())paintOverlay(); else if(!hidden)draw();
            return;
        }
        if(id==toggleDiagnostics){
            if(recorder.enabled())recorder.stop();
            else {recorder.start(data.hardware,diagnostics::folder());publish();}
            saveSetting(L"FreezeDiagnostics",recorder.enabled()?1:0);
            return;
        }
        if(id==openDiagnostics){
            auto path=diagnostics::folder();
            if(path.empty() || INT_PTR(ShellExecuteW(win,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
                MessageBoxW(menuOwner,i18n::get(i18n::Key::folderError),L"DeskPulse",MB_OK|MB_ICONWARNING);
            return;
        }
        if(id==toggleOverlay){toggleMode();return;}
        if(id==moveOverlay){
            if(!overlay.active())enterOverlay();
            if(!screenOff && !locked)overlay.requestMove();
            return;
        }
        if(id==gameSensors){
            if(gamingAvailable){
                auto &o=overlay.options;
                o.gaming=!o.gaming;
                saveSetting(L"OverlayGaming",o.gaming);
                if(overlay.active()){overlay.running(!locked && !screenOff);paintOverlay();}
            }
            return;
        }
        if(id==shortcut || id==visibilityShortcut){
            bool visibility=id==visibilityShortcut;
            bool enable=!(visibility?visibilityRegistered:hotkeyRegistered);
            if(visibility)setVisibilityHotkey(enable);
            else setHotkey(enable);
            bool registered=visibility?visibilityRegistered:hotkeyRegistered;
            saveSetting(visibility?L"OverlayVisibilityShortcut":L"OverlayShortcut",registered);
            tray(true,true);
            if(enable && !registered)MessageBoxW(menuOwner,
                visibility?i18n::get(i18n::Key::busyH):i18n::get(i18n::Key::busyO),
                L"DeskPulse",MB_OK|MB_ICONINFORMATION);
            return;
        }
        if(id>=chartMode && id<firstDisplay+menuDisplays.size()){
            auto &o=overlay.options;
            if(id==chartMode || id==lineMode) {
                o.strip=id==lineMode; saveSetting(L"OverlayLine",o.strip);
            }else if(id>=cornerTL && id<=cornerBR){
                o.corner=Corner(id-cornerTL);o.relative={-1,-1};persistOverlay(o);
            }else if(id>=opacity75 && id<=opacity100){
                o.opacity=id==opacity75?75:id==opacity90?90:100;
                saveSetting(L"OverlayOpacity",o.opacity);
            }else if(id>=autoDisplay){
                o.device=id==autoDisplay?wstring{}:wstring(menuDisplays[id-firstDisplay].info.szDevice);
                persistOverlay(o);
                if(overlay.active()) overlay.reflow(true);
            }
            if(overlay.active())paintOverlay();
            return;
        }
        if(overlay.active() && (id==compact || id==memoryInfo || id==resetPosition || (id>=automaticSort && id<=byVram))) show();
        if(id>=automaticSort && id<=byVram){select(Order(id-automaticSort)); return;}
        switch(id) {
        case toggleWidget: if(hidden) show();else hide(); break;
        case memoryInfo: if(hidden) show(); openMemory(); break;
        case compact:
            resetPanel();
            layout.mini=!layout.mini;
            saveSetting(L"Compact",layout.mini);
            relocate(location());
            if(!layout.mini) {frame=data.sample(); next=GetTickCount64()+1000;}
            draw();
            break;
        case automatic:
            if(!toggleStartup()) MessageBoxW(win,i18n::get(i18n::Key::startupError),L"DeskPulse",MB_OK|MB_ICONWARNING);
            break;
        case quick: case normal: case slow:
            seconds=id==quick?1:id==normal?2:5;
            saveSetting(L"Seconds",seconds);
            history.clear(); next=0; tick(); break;
        case resetPosition:
            dpi=int(GetDpiForSystem());
            relocate(home()); savePosition(); draw(); show(); break;
        case taskManager: {
            wchar_t path[MAX_PATH]{};
            if(GetSystemDirectoryW(path,MAX_PATH-14)) {
                wcscat_s(path,L"\\Taskmgr.exe");
                ShellExecuteW(win,L"open",path,nullptr,nullptr,SW_SHOWNORMAL);
            }
            break;
        }
        case quit: DestroyWindow(win); break;
        }
    }
    void menu(POINT p) {
        if(menuOpen || drag) return;
        menuOpen=true;
        HMENU m=CreatePopupMenu(), freq=CreatePopupMenu(), sort=CreatePopupMenu();
        auto add=[](HMENU where,UINT id,PCWSTR name,bool check=false){
            AppendMenuW(where,MF_STRING|(check?MF_CHECKED:0),id,name);
        };
        if(overlaySuspended)add(m,toggleOverlay,visibilityRegistered?i18n::get(i18n::Key::restoreKey):i18n::get(i18n::Key::restore));
        else add(m,toggleOverlay,hotkeyRegistered?i18n::get(i18n::Key::overlayKey):i18n::get(i18n::Key::overlay),overlay.active());
        if(overlay.active())add(m,moveOverlay,i18n::get(i18n::Key::move));
        HMENU options=CreatePopupMenu(), screens=CreatePopupMenu(), corners=CreatePopupMenu(), alpha=CreatePopupMenu();
        auto &o=overlay.options;
        add(options,chartMode,i18n::get(i18n::Key::graphs),!o.strip);
        add(options,lineMode,i18n::get(i18n::Key::strip),o.strip);
        if(gamingAvailable)add(options,gameSensors,i18n::get(i18n::Key::sensors),o.gaming);
        else AppendMenuW(options,MF_STRING|MF_GRAYED,gameSensors,i18n::get(i18n::Key::missing));
        AppendMenuW(options,MF_SEPARATOR,0,nullptr);
        add(corners,moveOverlay,i18n::get(i18n::Key::mouse),o.custom());
        AppendMenuW(corners,MF_SEPARATOR,0,nullptr);
        add(corners,cornerTL,i18n::get(i18n::Key::tl),!o.custom() && o.corner==Corner::topLeft);
        add(corners,cornerTR,i18n::get(i18n::Key::tr),!o.custom() && o.corner==Corner::topRight);
        add(corners,cornerBL,i18n::get(i18n::Key::bl),!o.custom() && o.corner==Corner::bottomLeft);
        add(corners,cornerBR,i18n::get(i18n::Key::br),!o.custom() && o.corner==Corner::bottomRight);
        AppendMenuW(options,MF_POPUP,UINT_PTR(corners),i18n::get(i18n::Key::position));
        menuDisplays=monitors();
        add(screens,autoDisplay,i18n::get(i18n::Key::pointer),o.device.empty());
        for(size_t i=0;i<menuDisplays.size();++i)
            add(screens,firstDisplay+UINT(i),menuDisplays[i].label(int(i)).c_str(),o.device==menuDisplays[i].info.szDevice);
        AppendMenuW(options,MF_POPUP,UINT_PTR(screens),i18n::get(i18n::Key::monitor));
        add(alpha,opacity75,L"75%",o.opacity==75);
        add(alpha,opacity90,L"90%",o.opacity==90);
        add(alpha,opacity100,L"100%",o.opacity==100);
        AppendMenuW(options,MF_POPUP,UINT_PTR(alpha),i18n::get(i18n::Key::opacity));
        AppendMenuW(options,MF_SEPARATOR,0,nullptr);
        add(options,shortcut,i18n::get(i18n::Key::switchMode),hotkeyRegistered);
        add(options,visibilityShortcut,i18n::get(i18n::Key::visibility),visibilityRegistered);
        AppendMenuW(m,MF_POPUP,UINT_PTR(options),i18n::get(i18n::Key::settings));
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        add(m,toggleWidget,hidden?i18n::get(i18n::Key::show):overlay.active()?
            (visibilityRegistered?i18n::get(i18n::Key::hideKey):i18n::get(i18n::Key::hide)):i18n::get(i18n::Key::hideDesktop));
        add(m,compact,i18n::get(i18n::Key::compact),layout.mini);
        add(m,memoryInfo,i18n::get(i18n::Key::details));
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        add(sort,automaticSort,i18n::get(i18n::Key::overview),order==Order::balance);
        add(sort,byCpu,L"CPU",order==Order::cpu);
        add(sort,byGpu,layout.devices>1?i18n::get(i18n::Key::both):L"GPU",order==Order::gpu);
        for(int i=0;i<layout.devices;++i) add(sort,byCard0+i,data.hardware.cards[i].name.c_str(),int(order)==int(Order::card0)+i);
        add(sort,byRam,i18n::get(i18n::Key::systemRam),order==Order::ram);
        if(layout.showVram) add(sort,byVram,i18n::get(i18n::Key::videoRam),order==Order::vram);
        AppendMenuW(m,MF_POPUP,UINT_PTR(sort),i18n::get(i18n::Key::apps));
        add(freq,quick,i18n::get(i18n::Key::one),seconds==1);
        add(freq,normal,i18n::get(i18n::Key::two),seconds==2);
        add(freq,slow,i18n::get(i18n::Key::five),seconds==5);
        AppendMenuW(m,MF_POPUP,UINT_PTR(freq),i18n::get(i18n::Key::interval));
        add(m,resetPosition,i18n::get(i18n::Key::reset));
        add(m,automatic,i18n::get(i18n::Key::startup),startup());
        HMENU logs=CreatePopupMenu();
        add(logs,toggleDiagnostics,i18n::get(i18n::Key::record),recorder.enabled());
        add(logs,openDiagnostics,i18n::get(i18n::Key::folder));
        AppendMenuW(m,MF_POPUP,UINT_PTR(logs),recorder.error()?i18n::get(i18n::Key::writeError):i18n::get(i18n::Key::diagnostics));
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        HMENU languages=CreatePopupMenu();
        for(UINT i=0;i<ARRAYSIZE(i18n::names);++i)
            add(languages,firstLanguage+i,i18n::names[i],i18n::language==i);
        AppendMenuW(m,MF_POPUP,UINT_PTR(languages),L"Language / Язык / Idioma / 语言");
        add(m,taskManager,i18n::get(i18n::Key::tasks));
        add(m,quit,i18n::get(i18n::Key::exit));
        SetForegroundWindow(menuOwner);
        UINT choice=TrackPopupMenuEx(m,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,p.x,p.y,menuOwner,nullptr);
        DestroyMenu(m); menuOpen=false;
        PostMessageW(menuOwner,WM_NULL,0,0);
        hot=Hit::none;
        if(choice) command(choice);
        if(IsWindow(win) && !hidden) {anchor();draw();}
    }
    Hit hit(LPARAM l)const{
        return layout.hit(MulDiv(GET_X_LPARAM(l),96,dpi),MulDiv(GET_Y_LPARAM(l),96,dpi),panel.kind);
    }
    void sleep(bool off,bool session){
        if(session) locked=off; else screenOff=off;
        if(overlay.active()){
            overlay.running(!locked && !screenOff);
            if(locked || screenOff)ShowWindow(overlay.hwnd,SW_HIDE);
        }
        if(hidden || locked || screenOff) { KillTimer(win,1); covered=true;resetPanel();}
        else {SetTimer(win,1,1000,nullptr);next=0;tick();}
        if(hidden || locked || screenOff)publish();
    }
    LRESULT message(UINT msg,WPARAM wp,LPARAM lp) {
        if(taskbarCreated && msg==taskbarCreated){tray(true);anchor();return 0;}
        switch(msg){
        case overlayChanged:
            if(overlay.active()){
                paintOverlay();
                if(wp && overlay.active())persistOverlay(overlay.options);
            }
            return 0;
        case WM_HOTKEY:
            if(menuOpen || drag || overlay.dragging || pressed!=Hit::none || locked || screenOff)return 0;
            if(wp==keyOverlay && hotkeyRegistered)toggleMode();
            else if(wp==keyVisibility && visibilityRegistered)toggleVisibility();
            return 0;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_WINDOWPOSCHANGING: {
            auto *pos=reinterpret_cast<WINDOWPOS*>(lp);
            if(!(pos->flags&SWP_NOZORDER)) pos->hwndInsertAfter=HWND_BOTTOM;
            pos->flags|=SWP_NOACTIVATE;
            return 0;
        }
        case WM_ERASEBKGND:return 1;
        case WM_PAINT: {PAINTSTRUCT ps{}; BeginPaint(win,&ps);EndPaint(win,&ps);return 0;}
        case WM_PRINTCLIENT:
            if(surface) BitBlt(HDC(wp),0,0,w(),h(),surface->dc,0,0,SRCCOPY);
            return 0;
        case WM_SYSCOMMAND: if((wp&0xfff0)==SC_MINIMIZE) return 0; break;
        case WM_TIMER: if(wp==1) tick(); return 0;
        case WM_WTSSESSION_CHANGE:
            if(wp==WTS_SESSION_LOCK || wp==WTS_SESSION_UNLOCK) sleep(wp==WTS_SESSION_LOCK,true);
            return 0;
        case WM_POWERBROADCAST:
            if(wp==PBT_POWERSETTINGCHANGE && lp){
                auto *power=reinterpret_cast<POWERBROADCAST_SETTING*>(lp);
                if(power->PowerSetting==GUID_CONSOLE_DISPLAY_STATE && power->DataLength>=sizeof(DWORD)) sleep(power->Data[0]==0,false);
            }
            if(wp==PBT_APMRESUMEAUTOMATIC){needsScan=true;sleep(false,false);}
            return TRUE;
        case WM_DISPLAYCHANGE: needsScan=true; relocate(location()); return 0;
        case WM_SETTINGCHANGE:
            if(wp==SPI_SETWORKAREA) {
                relocate(location());
                if(overlay.active()){overlay.reflow();paintOverlay();}
            }
            return 0;
        case WM_DPICHANGED: {
            dpi=HIWORD(wp);
            auto *r=reinterpret_cast<RECT*>(lp);
            relocate({r->left,r->top});
            draw(); return 0;
        }
        case WM_LBUTTONDOWN:
            pressed=hit(lp);
            GetCursorPos(&grab); start=location();
            SetCapture(win); return 0;
        case WM_MOUSEMOVE: {
            if(pressed!=Hit::none && GetCapture()==win){
                POINT p{}; GetCursorPos(&p);
                LONG dx=p.x-grab.x,dy=p.y-grab.y;
                if((pressed==Hit::drag || pressed>=Hit::row0) && (drag || abs(dx)>4 || abs(dy)>4)){
                    drag=true;
                    SetWindowPos(win,nullptr,start.x+dx,start.y+dy,0,0,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOSIZE);
                }
                return 0;
            }
            if(!tracking){TRACKMOUSEEVENT m{sizeof(m),TME_LEAVE,win,0}; tracking=TrackMouseEvent(&m)!=FALSE;}
            Hit hitNow=hit(lp);
            if(hot!=hitNow){hot=hitNow; draw();}
            return 0;
        }
        case WM_SETCURSOR:
            if(LOWORD(lp)==HTCLIENT){
                POINT p{}; GetCursorPos(&p); ScreenToClient(win,&p);
                Hit at=hit(MAKELPARAM(p.x,p.y));
                SetCursor(LoadCursorW(nullptr,drag || at==Hit::drag?IDC_SIZEALL:at==Hit::apps?IDC_ARROW:IDC_HAND));return TRUE;
            }
            break;
        case WM_MOUSELEAVE:
            tracking=false;
            if(hot!=Hit::none){hot=Hit::none; draw();}
            return 0;
        case WM_MOUSEWHEEL:
            if(!layout.mini){
                wheel+=GET_WHEEL_DELTA_WPARAM(wp);
                while(abs(wheel)>=WHEEL_DELTA){
                    flip(wheel<0);
                    wheel+=wheel<0?WHEEL_DELTA:-WHEEL_DELTA;
                }
            }
            return 0;
        case WM_LBUTTONUP:{
            Hit old=pressed; bool moved=drag;
            if(GetCapture()==win) ReleaseCapture();
            if(moved){relocate(location()); savePosition(); return 0;}
            if(old!=hit(lp)) return 0;
            if(old==Hit::menu){POINT p{};GetCursorPos(&p);menu(p);}
            else if(old==Hit::overlay) toggleMode();
            else if(old==Hit::hide) hide();
            else if(old==Hit::fold) command(compact);
            else if(old==Hit::prev || old==Hit::next) flip(old==Hit::next);
            else if(old==Hit::memory) openMemory();
            else if(old==Hit::back) { resetPanel(); draw(); }
            else if(old==Hit::closeWindow) confirmClose();
            else if(old>=Hit::row0 && old<=Hit::row4) inspect(size_t(int(old)-int(Hit::row0)));
            else if(old>=Hit::cpu && old<=Hit::ramCol) select(orderOf(old),true);
            return 0;
        }
        case WM_CAPTURECHANGED: pressed=Hit::none;drag=false;return 0;
        case WM_RBUTTONUP:{POINT p{};GetCursorPos(&p);menu(p); return 0;}
        case onTray:
            if(lp==WM_LBUTTONUP || lp==NIN_SELECT || lp==NIN_KEYSELECT) command(toggleWidget);
            else if(lp==WM_RBUTTONUP || lp==WM_CONTEXTMENU){POINT p{}; GetCursorPos(&p); menu(p);}
            return 0;
        case showWidget:show();return 0;
        case WM_DESTROY:
            setHotkey(false);
            setVisibilityHotkey(false);
            overlay.stop();
            KillTimer(win,1);
            if(powerRegistration) UnregisterPowerSettingNotification(powerRegistration);
            WTSUnRegisterSessionNotification(win);
            tray(false);
            if(menuOwner) DestroyWindow(menuOwner);
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(win,msg,wp,lp);
    }
    static LRESULT CALLBACK handle(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
        Widget *self=reinterpret_cast<Widget*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            self=static_cast<Widget*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            self->win=hwnd;
            SetWindowLongPtrW(hwnd,GWLP_USERDATA,LONG_PTR(self));
        }
        return self?self->message(msg,wp,lp):DefWindowProcW(hwnd,msg,wp,lp);
    }
    int run(HMONITOR initialScreen=nullptr){
        icon=LoadIconW(instance,MAKEINTRESOURCEW(1));
        WNDCLASSEXW wc{};
        wc.cbSize=sizeof(wc); wc.lpfnWndProc=handle; wc.hInstance=instance;
        wc.hIcon=icon;wc.lpszClassName=className;
        if(!RegisterClassExW(&wc)) return 2;
        dpi=int(GetDpiForSystem());
        POINT initial=home();
        initial.x=LONG(readSetting(L"X",initial.x)); initial.y=LONG(readSetting(L"Y",initial.y));
        initial=clampTo(initial,workArea(initial),w(),h());
        if(!CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,className,i18n::get(i18n::Key::title),WS_POPUP,
                             initial.x,initial.y,w(),h(),nullptr,nullptr,instance,this)) return 3;
        dpi=int(GetDpiForWindow(win));
        relocate(initial);
        frame=data.sample(!layout.mini);
        prevSample=GetTickCount64(); next=prevSample+950;
        draw();
        menuOwner=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",L"",WS_POPUP,0,0,0,0,nullptr,nullptr,instance,nullptr);
        setHotkey(readSetting(L"OverlayShortcut",1)!=0);
        setVisibilityHotkey(readSetting(L"OverlayVisibilityShortcut",1)!=0);
        anchor(true);
        tray(true);
        SetTimer(win,1,1000,nullptr);
        WTSRegisterSessionNotification(win,NOTIFY_FOR_THIS_SESSION);
        powerRegistration=RegisterPowerSettingNotification(win,&GUID_CONSOLE_DISPLAY_STATE,DEVICE_NOTIFY_WINDOW_HANDLE);
        if(readSetting(L"FreezeDiagnostics",0)==1){recorder.start(data.hardware,diagnostics::folder());publish();}
        if(initialScreen)enterOverlay(initialScreen);
        MSG msg{};
        while(GetMessageW(&msg,nullptr,0,0)>0) {TranslateMessage(&msg);DispatchMessageW(&msg);}
        return 0;
    }
};
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int){
    using namespace pulse;
    HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\DeskPulse.1");
    if(!mutex) return 1;
    if(GetLastError()==ERROR_ALREADY_EXISTS){
        if(HWND existing=FindWindowW(className,nullptr)) PostMessageW(existing,showWidget,0,0);
        CloseHandle(mutex);return 0;
    }
    ULONG_PTR token{};
    Gdiplus::GdiplusStartupInput input;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok){CloseHandle(mutex);return 1;}
    // A manual update can reopen an already visible overlay on its previous
    // display without replacing the user's "follow pointer" preference.
    int x{},y{};
    HMONITOR initialScreen=nullptr;
    if(args && swscanf_s(args,L"--overlay-at %d %d",&x,&y)==2)
        initialScreen=MonitorFromPoint({x,y},MONITOR_DEFAULTTONEAREST);
    DWORD lang=readSetting(L"Language",i18n::systemLanguage());
    i18n::language=lang<ARRAYSIZE(i18n::names)?lang:0;
    int result=Widget(instance).run(initialScreen);
    Gdiplus::GdiplusShutdown(token);
    CloseHandle(mutex);
    return result;
}
