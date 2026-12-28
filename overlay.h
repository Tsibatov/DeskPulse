#pragma once
#include "view.h"
#include "gaming.h"
#include <shellscalingapi.h>
#include <windowsx.h>

namespace pulse {
constexpr auto overlayClass=L"DeskPulse.Overlay.1";
constexpr int keyOverlay=31;
constexpr UINT overlayChanged=WM_APP+12;
enum class Corner { topLeft, topRight, bottomLeft, bottomRight };
struct OverlayOptions {
    bool strip=false,gaming=false;
    Corner corner=Corner::topRight;
    int opacity=90;
    wstring device;
    // Fractions of the available travel, independent of resolution and HUD size.
    static constexpr int scale=100000;
    POINT relative{-1,-1};
    bool custom()const{
        return relative.x>=0 && relative.x<=scale && relative.y>=0 && relative.y<=scale;
    }
    void remember(RECT area,POINT pos,SIZE size){
        auto fraction=[](LONG offset,LONG space){
            return space>0?MulDiv(std::clamp(offset,0L,space),scale,space):0;
        };
        relative={fraction(pos.x-area.left,area.right-area.left-size.cx),
                  fraction(pos.y-area.top,area.bottom-area.top-size.cy)};
    }
    void sanitize(){
        if(int(corner)<0 || corner>Corner::bottomRight) corner=Corner::topRight;
        if(opacity!=75 && opacity!=90 && opacity!=100) opacity=90;
        if(!custom())relative={-1,-1};
    }
};
struct Monitor {
    HMONITOR handle{};
    MONITORINFOEXW info{};
    int dpi=96;
    wstring label(int i)const{
        auto &r=info.rcMonitor;
        return i18n::get(i18n::Key::screen)+std::to_wstring(i+1)+L" · "+std::to_wstring(r.right-r.left)+L" × "+
               std::to_wstring(r.bottom-r.top)+(info.dwFlags&MONITORINFOF_PRIMARY?i18n::get(i18n::Key::primary):L"");
    }
};
inline BOOL CALLBACK addMonitor(HMONITOR handle,HDC,LPRECT,LPARAM ctx){
    Monitor found{};
    found.handle=handle;
    found.info.cbSize=sizeof(found.info);
    if(!GetMonitorInfoW(handle,&found.info)) return TRUE;
    UINT x{},y{};
    if(SUCCEEDED(GetDpiForMonitor(handle,MDT_EFFECTIVE_DPI,&x,&y)) && x>0) found.dpi=int(x);
    reinterpret_cast<vector<Monitor>*>(ctx)->push_back(found);
    return TRUE;
}
inline vector<Monitor> monitors(){
    vector<Monitor> list;
    EnumDisplayMonitors(nullptr,nullptr,addMonitor,LPARAM(&list));
    std::sort(list.begin(),list.end(),[](const auto &a,const auto &b){
        auto ar=a.info.rcMonitor, br=b.info.rcMonitor;
        if(ar.left!=br.left)return ar.left<br.left;
        return ar.top<br.top;
    });
    return list;
}
inline Monitor pickMonitor(const vector<Monitor> &list,const wstring &device,HMONITOR fallback){
    for(auto &m:list) if(!device.empty() && device==m.info.szDevice) return m;
    for(auto &m:list) if(fallback==m.handle) return m;
    for(auto &m:list) if(m.info.dwFlags&MONITORINFOF_PRIMARY) return m;
    return list.empty()?Monitor{}:list.front();
}
inline POINT overlayPosition(RECT area,Corner corner,int w,int h,int margin){
    LONG left=std::min(area.left+margin,std::max(area.left,area.right-w));
    LONG right=std::max(area.left,area.right-margin-w);
    LONG top=std::min(area.top+margin,std::max(area.top,area.bottom-h));
    LONG bottom=std::max(area.top,area.bottom-margin-h);
    bool rtl=corner==Corner::topRight || corner==Corner::bottomRight;
    bool low=corner==Corner::bottomLeft || corner==Corner::bottomRight;
    return {rtl?right:left,low?bottom:top};
}
inline wstring shortAdapter(const wstring &s){
    for(auto label:{L"RTX",L"GTX",L"Iris",L"Arc",L"Radeon",L"Vega",L"Intel"})
        if(s.find(label)!=wstring::npos) return label;
    return s.substr(0,s.find(L' '));
}
inline POINT overlayOrigin(const OverlayOptions &o,RECT area,SIZE size,int margin){
    if(!o.custom())return overlayPosition(area,o.corner,size.cx,size.cy,margin);
    return {area.left+MulDiv(o.relative.x,std::max(0L,area.right-area.left-size.cx),o.scale),
            area.top+MulDiv(o.relative.y,std::max(0L,area.bottom-area.top-size.cy),o.scale)};
}
inline wstring degrees(double v){
    return temperatureValid(v)?decimal(v,0)+L"°C":L"—";
}
inline wstring fpsText(double v){
    return v>0 && v<3000?decimal(v,v<1?1:0):L"—";
}
inline wstring overlayBytes(double v){
    if(v<0) return L"—";
    if(v>0 && v<.1*GiB) return units(v);
    return decimal(v/GiB)+i18n::get(i18n::Key::gb);
}
struct OverlayLayout {
    static constexpr int line=23,fpsWidth=87,tempWidth=51;
    int meters, memoryRows;
    bool strip,gaming;
    std::array<bool,1+maxCards> showTemp{};
    bool temp(int i)const{return gaming && i<meters && showTemp[i];}
    int span(int i)const{ return (i==0?94:i<meters?109:125)+(temp(i)?tempWidth:0); }
    int dx()const{
        if(!strip) return gaming?284:232;
        int n=4+(gaming?fpsWidth:0);
        for(int i=0;i<meters+memoryRows;++i) n+=span(i);
        return n;
    }
    int dy()const{return strip?36:20+line*(meters+memoryRows)+9+(gaming?34:0);}
    static OverlayLayout make(const Hardware &hw,bool horizontal,bool game=false) {
        OverlayLayout l{int(hw.cards.size())+1,hw.hasVram()?2:1,horizontal,game};
        l.showTemp[0]=true;
        for(size_t i=0;i<hw.cards.size();++i)l.showTemp[i+1]=hw.cards[i].dedicated || hw.cards.size()==1;
        return l;
    }
    void paint(Canvas &c,const Hardware &hw,const Frame &frame,const History &graph,
               const GameStats &stats={},const History *fpsHistory=nullptr,bool moving=false)const{
        const int right=dx(), bottom=dy();
        c.rect(0,0,right,bottom,bg);
        Ink edge=moving?mint:border;
        int t=moving?2:1;
        c.rect(0,0,right,t,edge);c.rect(0,bottom-t,right,t,edge);
        c.rect(0,0,t,bottom,edge);c.rect(right-t,0,t,bottom,edge);
        int start=2;
        if(gaming){
            if(strip){
                start+=fpsWidth;
                c.text(L"FPS",12,0,39,bottom,12,mint,true);
                c.text(fpsText(stats.fps),39,0,start-10,bottom,16,fg,true,true);
            }else{
                c.text(L"FPS",13,6,46,28,13,mint,true);
                c.text(fpsText(stats.fps),47,6,99,28,19,fg,true);
                if(fpsHistory){
                    double peak=60;
                    for(auto &v:fpsHistory->samples)peak=std::max(peak,v[0]);
                    c.spark(*fpsHistory,0,12,mint,102,float(right-115),16,float(peak));
                }
                c.rect(13,38,right-26,1,rule);
            }
        }
        for(int i=0;i<meters+memoryRows;++i){
            bool mem=i>=meters, vram=i==meters+1;
            double v=mem?(vram?frame.vram:frame.ram):(i==0?frame.cpu:frame.gpu[i-1]);
            double capacity=mem?(vram?hw.cards[0].capacity:frame.capacity):100.;
            float used=(v>=0 && capacity>0)?float(std::clamp(v/capacity,0.,1.)):0;
            Ink numberColor=used>=.95f?0xFF9A87:used>=.90f?amber:fg;
            auto label=mem?(vram?wstring(L"VRAM"):wstring(i18n::get(i18n::Key::ram))):(i==0?wstring(L"CPU"):hw.cards[i-1].name);
            Ink ink=mem?(vram?ice:amber):graphInk(i);
            double heat=temp(i)?(i==0?stats.cpu:stats.gpu[i-1]):unknown;
            Ink color=heat>=95?0xFF9A87:heat>=85?amber:heat>0?soft:ghost;
            if(strip){
                if(!mem && i) {
                    label=shortAdapter(label);
                    if(meters==3 && shortAdapter(hw.cards[0].name)==shortAdapter(hw.cards[1].name))
                        label=L"GPU "+std::to_wstring(i);
                }
                int end=start+span(i);
                int valueEnd=end-(temp(i)?tempWidth:0);
                int split=valueEnd-(mem?72:52);
                if(i || gaming)c.rect(start,10,1,16,rule);
                c.text(label,start+10,0,split,bottom,12,ink,true);
                c.text(mem?overlayBytes(v):pct(v),split,0,valueEnd-10,bottom,14,numberColor,true,true);
                if(temp(i))c.text(degrees(heat),valueEnd-4,0,end-10,bottom,14,color,true,true);
                start=end;
            }else{
                int y=10+(gaming?34:0)+line*i+(mem?9:0);
                if(i==meters)c.rect(13,y-5,right-26,1,rule);
                c.text(label,13,y,mem?59:98,line,13,ink,true);
                if(!mem){
                    c.spark(graph,i,y+4,ink,102,62,14);
                    c.text(pct(v),167,y,219,line,16,numberColor,true,true);
                    if(temp(i))c.text(degrees(heat),224,y,right-13,line,14,color,true,true);
                }else{
                    float bar=gaming?103.f:52.f;
                    c.rounded(61,float(y+9),bar,5,2.5f,channel);
                    if(used>0) c.rounded(61,float(y+9),std::max(2.f,bar*used),5,2.5f,ink);
                    c.text(memory(v,capacity),right-115,y,right-13,line,12,numberColor,true,true);
                }
            }
        }
        c.finish(10,edge,c.x(t));
    }
};

// This window has its own style and surface. The desktop widget is never raised.
// Layered + transparent gives the application underneath normal mouse input.
struct Overlay {
    OverlayOptions options;
    Monitor display;
    HWND hwnd{},listener{};
    GameMonitor game;
    History fpsHistory;
    u64 fpsTime{},moveUntil{};
    DWORD lastPid{};
    bool armed=false,dragging=false,waitRelease=false,placing=false;
    POINT grab{},pointer{};
    std::unique_ptr<Canvas> surface;
    bool active()const{return hwnd!=nullptr;}
    void redraw(bool save=false){
        if(listener && hwnd)SendMessageW(listener,overlayChanged,save,0);
    }
    void arm(bool on,bool save=false){
        if(!hwnd || armed==on || dragging)return;
        auto style=GetWindowLongPtrW(hwnd,GWL_EXSTYLE);
        SetWindowLongPtrW(hwnd,GWL_EXSTYLE,on?style&~LONG_PTR(WS_EX_TRANSPARENT):style|WS_EX_TRANSPARENT);
        armed=on;
        redraw(save);
    }
    void requestMove(){
        if(!active() || dragging)return;
        moveUntil=GetTickCount64()+20000;
        arm(true);
    }
    void beginMove(POINT client){
        if(!armed || dragging || !surface)return;
        grab=client;
        pointer=client;ClientToScreen(hwnd,&pointer);
        dragging=true;
        SetCapture(hwnd);
        SetTimer(hwnd,2,16,nullptr);
    }
    void move(POINT screen){
        if(!dragging)return;
        pointer=screen;
        SetWindowPos(hwnd,nullptr,screen.x-grab.x,screen.y-grab.y,0,0,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOSIZE);
    }
    void finishMove(bool commit){
        if(!dragging)return;
        dragging=false;
        if(GetCapture()==hwnd)ReleaseCapture();
        SetTimer(hwnd,2,60,nullptr);
        moveUntil=0;waitRelease=true;
        if(commit){
            display=pickMonitor(monitors(),L"",MonitorFromPoint(pointer,MONITOR_DEFAULTTONEAREST));
            if(display.handle){
                options.device=display.info.szDevice;
                placing=true;
            }
        }
        arm(false,placing); // redraw computes the final size at the destination DPI before saving
    }
    void poll(){
        if(!IsWindowVisible(hwnd))return;
        if(dragging){
            // A non-activating window does not always receive mouse messages
            // outside its bounds. Track the cursor while this drag is held.
            POINT p{};
            if(GetCursorPos(&p))move(p);
            if(GetAsyncKeyState(VK_ESCAPE)&0x8000)finishMove(false);
            else if(!(GetAsyncKeyState(VK_LBUTTON)&0x8000))finishMove(true);
            return;
        }
        bool chord=(GetAsyncKeyState(VK_CONTROL)&0x8000) && (GetAsyncKeyState(VK_MENU)&0x8000);
        if(!chord)waitRelease=false;
        if(moveUntil && ((GetAsyncKeyState(VK_ESCAPE)&0x8000) || GetTickCount64()>=moveUntil))moveUntil=0;
        arm(moveUntil || (chord && !waitRelease));
    }
    void running(bool enabled){
        if(!hwnd)return;
        if(enabled)SetTimer(hwnd,2,60,nullptr);
        else{
            moveUntil=0;placing=waitRelease=false;
            if(dragging)finishMove(false);
            arm(false);
            KillTimer(hwnd,2);
        }
        game.enable(enabled && options.gaming);
        if(!enabled || !options.gaming){fpsHistory.clear();fpsTime=0;lastPid=0;}
    }
    static LRESULT CALLBACK handle(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
        Overlay *self=reinterpret_cast<Overlay*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        switch(msg){
        case WM_NCCREATE:
            SetWindowLongPtrW(h,GWLP_USERDATA,LONG_PTR(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
            break;
        case WM_NCHITTEST:return self && self->armed?HTCLIENT:HTTRANSPARENT;
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_TIMER:if(self && wp==2)self->poll();return 0;
        case WM_SETCURSOR:
            if(self && self->armed){SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));return TRUE;}
            break;
        case WM_LBUTTONDOWN:
            if(self)self->beginMove({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});
            return 0;
        case WM_MOUSEMOVE:case WM_LBUTTONUP:
            if(self && self->dragging){
                POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
                ClientToScreen(h,&p);
                self->move(p);
                if(msg==WM_LBUTTONUP)self->finishMove(true);
            }
            return 0;
        case WM_CANCELMODE:case WM_CAPTURECHANGED:
            if(self && self->dragging)self->finishMove(false);
            return 0;
        case WM_DPICHANGED:return 0; // handle the monitor change on drop
        case WM_ERASEBKGND:return 1;
        case WM_PRINTCLIENT:
            if(self && self->surface){
                const auto &s=*self->surface;
                BitBlt(HDC(wp),0,0,s.w,s.h,s.dc,0,0,SRCCOPY);
            }
            return 0;
        case WM_CLOSE:return 0; // lifetime is owned by Widget
        case WM_NCDESTROY:
            if(self) self->hwnd=nullptr;
            break;
        }
        return DefWindowProcW(h,msg,wp,lp);
    }
    void reflow(bool chooseByPointer=false){
        POINT mouse{};
        GetCursorPos(&mouse);
        auto fallback=chooseByPointer?MonitorFromPoint(mouse,MONITOR_DEFAULTTOPRIMARY):display.handle;
        display=pickMonitor(monitors(),options.device,fallback);
    }
    bool start(HINSTANCE module,HWND notifications,HMONITOR initialScreen=nullptr) {
        if(active()) return true;
        WNDCLASSEXW wc{}; wc.cbSize=sizeof(wc); wc.lpfnWndProc=handle;
        wc.hInstance=module; wc.lpszClassName=overlayClass;
        if(!RegisterClassExW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return false;
        if(initialScreen)display=pickMonitor(monitors(),options.device,initialScreen);
        else reflow(true);
        if(!display.handle)return false;
        listener=notifications;
        auto area=display.info.rcWork;
        hwnd=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE,
            overlayClass,i18n::get(i18n::Key::overlayTitle),WS_POPUP,area.left+1,area.top+1,1,1,nullptr,nullptr,module,this);
        if(active())running(true);
        return active();
    }
    void stop(){
        listener=nullptr;
        if(hwnd){running(false);DestroyWindow(hwnd);}
        hwnd=nullptr;
        surface.reset();
    }
    bool paint(const Hardware &hw,const Frame &f,const History &graph,GameStats *observed=nullptr){
        if(!hwnd || !display.handle) return false;
        if(dragging)return true;
        auto layout=OverlayLayout::make(hw,options.strip,options.gaming);
        RECT area=display.info.rcWork;
        int dpi=display.dpi;
        if(layout.strip && px(layout.dx()+24,dpi)>area.right-area.left) layout.strip=false;
        SIZE size{px(layout.dx(),dpi),px(layout.dy(),dpi)};
        if(placing && surface){
            POINT p{pointer.x-MulDiv(grab.x,size.cx,surface->w),pointer.y-MulDiv(grab.y,size.cy,surface->h)};
            options.remember(area,p,size);placing=false;
        }
        if(!surface || surface->w!=px(layout.dx(),dpi) || surface->h!=px(layout.dy(),dpi) || surface->dpi!=dpi)
            surface=std::make_unique<Canvas>(layout.dy(),dpi,layout.dx());
        if(!surface->bits) return false;
        GameStats stats{};
        if(options.gaming){
            stats=game.read(hw);
            auto pid=foregroundPid();
            if(pid!=lastPid){fpsHistory.clear();fpsTime=0;lastPid=pid;}
            u64 now=GetTickCount64();
            if(now-fpsTime>=900){
                fpsHistory.samples.push_back({stats.fps,0,0});
                if(fpsHistory.samples.size()>History::count)fpsHistory.samples.pop_front();
                fpsTime=now;
            }
        }
        if(observed) *observed=stats;
        layout.paint(*surface,hw,f,graph,stats,&fpsHistory,armed);
        POINT pos=overlayOrigin(options,area,size,px(14,dpi)),src{};
        BLENDFUNCTION alpha{AC_SRC_OVER,0,BYTE(MulDiv(options.opacity,255,100)),AC_SRC_ALPHA};
        if(!UpdateLayeredWindow(hwnd,nullptr,&pos,&size,surface->dc,&src,0,&alpha,ULW_ALPHA))return false;
        if(!IsWindowVisible(hwnd) || !(GetWindowLongPtrW(hwnd,GWL_EXSTYLE)&WS_EX_TOPMOST))
            return SetWindowPos(hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW)!=FALSE;
        return true;
    }
    ~Overlay(){stop();}
};
}
