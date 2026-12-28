#pragma once
#include "base.h"
#include "close.h"
#include <objidl.h>
#include <gdiplus.h>
#include <deque>
#include <memory>

namespace pulse {
using namespace Gdiplus;
using Ink=DWORD;
constexpr Ink bg=0x141920, border=0x353C46, channel=0x303743, rule=0x2C333E;
constexpr Ink fg=0xF1F4F8, soft=0xABB6C5, ghost=0x8693A5, hover=0x242C37;
constexpr Ink mint=0x64E5BF, ice=0x76B9FF, lilac=0xB6A1FF, amber=0xF6BB75;
constexpr int width=326, heading=49, row=49, memRow=43, appRow=27, numApps=5;
constexpr Ink graphInk(int i) { return i==0?mint:i==1?ice:lilac; }
inline double scaleOf(int dpi) {return dpi/96.;}
inline int px(int logical,int dpi){ return MulDiv(logical,dpi,96); }
inline wstring decimal(double value,int decimals=1) {
    wchar_t result[48]{};
    swprintf_s(result,L"%.*f",decimals,value);
    if(i18n::language==1 || i18n::language==2) std::replace(std::begin(result),std::end(result),L'.',L',');
    return result;
}
inline wstring pct(double v,bool fine=false){
    if(v<0) return L"—";
    if(fine && v>0 && v<.05) return L"0%";
    return decimal(v,(fine && v>0 && v<9.95)?1:0)+L"%";
}
inline wstring units(double v) {
    if(v<0) return L"—";
    if(v==0) return i18n::get(i18n::Key::zero);
    if(v<.5*MiB) return i18n::get(i18n::Key::tiny);
    if(v<GiB) return decimal(v/MiB,0)+i18n::get(i18n::Key::mb);
    return decimal(v/GiB,2)+i18n::get(i18n::Key::gb);
}
inline wstring memory(double used,double cap,bool precise=false) {
    if(used<0 || cap<=0) return i18n::get(i18n::Key::noData);
    wstring a=(used>0 && used<.1*GiB)?units(used):(used>0?decimal(used/GiB,precise?2:1):L"0");
    return a+L" / "+decimal(cap/GiB)+i18n::get(i18n::Key::gb);
}
struct History {
    static constexpr int count=31;
    std::deque<std::array<double,3>> samples;
    void append(const Frame &f){
        samples.push_back({f.cpu,f.gpu[0],f.gpu[1]});
        while(samples.size()>count) samples.pop_front();
    }
    void clear(){samples.clear();}
};
enum class Hit { none, drag, hide, fold, menu, overlay, cpu, gpu0, gpu1, ram, vram, balance, cpuCol, gpuCol, ramCol, apps, prev, next,
                 memory, back, closeWindow, row0, row1, row2, row3, row4 };
struct Layout {
    int devices=0;
    bool showVram=false,mini=false;
    int memoryTop()const{return heading+row*(devices+1)+7;}
    int tableTop()const{return memoryTop()+memRow*(1+int(showVram))+8;}
    int footer()const{return tableTop()+34+numApps*appRow+5;}
    int height()const{return mini?tableTop()+1:footer()+102;}
    Hit hit(int x,int y,Detail detail=Detail::list)const{
        if(x<0 || x>=width || y<0 || y>=height()) return Hit::none;
        if(y<heading) return x>=width-42?Hit::menu:x>=width-78?Hit::hide:x>=width-112?Hit::fold:x>=width-146?Hit::overlay:Hit::drag;
        if(y<memoryTop()-7) return (y-heading)/row==0?Hit::cpu:(y-heading)/row==1?Hit::gpu0:Hit::gpu1;
        if(y>=memoryTop() && y<memoryTop()+memRow) return Hit::ram;
        if(showVram && y>=memoryTop()+memRow && y<memoryTop()+2*memRow) return Hit::vram;
        if(!mini && detail!=Detail::list && y>=tableTop()){
            int dy=y-tableTop();
            if(dy<=36 && x<165) return Hit::back;
            if(detail!=Detail::memory && dy>=208 && dy<246){
                if(x>=19 && x<147) return Hit::back;
                if(x>=155 && x<307 && detail==Detail::confirm) return Hit::closeWindow;
            }
            return Hit::drag;
        }
        if(!mini && y>=tableTop() && y<tableTop()+34)
            return x<128?Hit::balance:x<183?Hit::cpuCol:x<244?Hit::gpuCol:Hit::ramCol;
        if(!mini && y>=footer() && y<footer()+32 && x<140)
            return x<47?Hit::prev:x>=106?Hit::next:Hit::balance;
        if(!mini && y>=tableTop()+34 && y<tableTop()+34+appRow*numApps)
            return Hit(int(Hit::row0)+(y-tableTop()-34)/appRow);
        if(!mini && y>=footer()+68 && y<footer()+95) return Hit::memory;
        return Hit::drag;
    }
};
inline Order orderOf(Hit hit) {
    switch(hit) {
    case Hit::cpu: case Hit::cpuCol: return Order::cpu;
    case Hit::gpu0: return Order::card0;
    case Hit::gpu1: return Order::card1;
    case Hit::gpuCol: return Order::gpu;
    case Hit::ram: case Hit::ramCol: return Order::ram;
    case Hit::vram: return Order::vram;
    default: return Order::balance;
    }
}

struct Canvas {
    int dpi, w{}, h{};
    HDC dc{};
    HBITMAP bmp{};
    HGDIOBJ original{};
    DWORD *bits{};
    std::map<int,HFONT> fonts;
    Canvas(const Canvas&)=delete;
    Canvas& operator=(const Canvas&)=delete;
    Canvas(int height,int resolution,int logicalWidth=width):dpi(resolution),w(px(logicalWidth,dpi)),h(px(height,dpi)){
        dc=CreateCompatibleDC(nullptr);
        BITMAPINFO bi{};
        bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth=w; bi.bmiHeader.biHeight=-h;
        bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32;
        bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,reinterpret_cast<void**>(&bits),nullptr,0);
        if(bmp) original=SelectObject(dc,bmp);
        SetBkMode(dc,TRANSPARENT);
    }
    ~Canvas(){
        if(original) SelectObject(dc,original);
        for(auto &f:fonts) DeleteObject(f.second);
        if(bmp) DeleteObject(bmp);
        if(dc) DeleteDC(dc);
    }
    int x(int i)const{return px(i,dpi);}
    static Color color(Ink ink,BYTE alpha=255){return Color((Ink(alpha)<<24)|ink);}
    static COLORREF rgb(Ink ink){return RGB((ink>>16)&255,(ink>>8)&255,ink&255);}
    void rect(int left,int y,int dx,int dy,Ink c){
        RECT r{x(left),x(y),x(left+dx),x(y+dy)};
        SetDCBrushColor(dc,rgb(c)); FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
    }
    void text(const wstring &s,int l,int top,int right,int dy,int size,Ink c,bool bold=false,bool alignRight=false){
        int key=size*2+int(bold);
        HFONT &font=fonts[key];
        if(!font) font=CreateFontW(-x(size),0,0,0,bold?FW_SEMIBOLD:FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                                   OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        auto old=SelectObject(dc,font);
        SetTextColor(dc,rgb(c));
        RECT r{x(l),x(top),x(right),x(top+dy)};
        DrawTextW(dc,s.c_str(),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS|(alignRight?DT_RIGHT:0));
        SelectObject(dc,old);
    }
    template<typename F> void draw(F fn){
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        float s=float(scaleOf(dpi));
        g.ScaleTransform(s,s);
        fn(g);
    }
    void rounded(float l,float y,float dx,float dy,float radius,Ink ink){
        if(dx<=0 || dy<=0) return;
        draw([&](Graphics &g){
            SolidBrush brush(color(ink));
            GraphicsPath p;
            float d=std::min({radius*2,dx,dy});
            p.AddArc(l,y,d,d,180.f,90.f);p.AddArc(l+dx-d,y,d,d,270.f,90.f);
            p.AddArc(l+dx-d,y+dy-d,d,d,0.f,90.f);p.AddArc(l,y+dy-d,d,d,90.f,90.f);
            p.CloseFigure();
            g.FillPath(&brush,&p);
        });
    }
    void stroke(std::initializer_list<PointF> pts,Ink c,float weight=1.6f){
        draw([&](Graphics& g){
            Pen p(color(c),weight);
            p.SetLineJoin(LineJoinRound); p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
            g.DrawLines(&p,pts.begin(),INT(pts.size()));
        });
    }
    void spark(const History &history,int index,int y,Ink ink,float l=119,float dx=119,float dy=28,float maximum=100) {
        draw([&](Graphics &g){
            float bottom=float(y)+dy;
            Pen base(color(channel),.85f);
            g.DrawLine(&base,l,bottom,l+dx,bottom);
            const auto &data=history.samples;
            if(data.empty()) return;
            PointF points[History::count+2]{};
            INT n=0;
            for(size_t i=0;i<data.size();++i){
                double v=data[i][index];
                if(v<0) {n=0; continue;}
                float pos=l+dx-dx*float(data.size()-1-i)/float(History::count-1);
                points[n++]={pos,bottom-float(v)*dy/maximum};
            }
            if(!n) return;
            auto last=points[n-1];
            if(n>1){
                points[n]={last.X,bottom}; points[n+1]={points[0].X,bottom};
                LinearGradientBrush fill(PointF(l,float(y)),PointF(l,bottom),color(ink,102),color(ink,12));
                g.FillPolygon(&fill,points,n+2);
                Pen pen(color(ink),1.6f); pen.SetLineJoin(LineJoinRound); pen.SetStartCap(LineCapRound);
                g.DrawLines(&pen,points,n);
            }
            SolidBrush dot(color(ink));
            g.FillEllipse(&dot,last.X-2.4f,last.Y-2.4f,4.8f,4.8f);
        });
    }
    // Premultiplied alpha only at the four corners. GDI draws crisp, opaque text inside.
    void finish(int rounding=17,Ink outline=border,int thickness=1){
        GdiFlush();
        if(!bits) return;
        for(int i=0; i<w*h; ++i) bits[i]|=0xFF000000;
        int radius=std::min({x(rounding),w/2-1,h/2-1});
        for(int j=0;j<=radius;++j) for(int i=0;i<=radius;++i) {
            double dist=radius-std::hypot(std::max(0.,radius-i-.5),std::max(0.,radius-j-.5));
            if(dist>thickness+.5) continue;
            double alpha=std::clamp(dist+.5,0.,1.);
            double edge=std::clamp(thickness+.5-dist,0.,1.);
            Ink c=Ink(std::round(alpha*255))<<24;
            for(int bit : {0,8,16}){
                double a=(bg>>bit)&255, b=(outline>>bit)&255;
                c|=Ink(std::round((a+(b-a)*edge)*alpha))<<bit;
            }
            bits[j*w+i]=bits[j*w+(w-1-i)]=bits[(h-1-j)*w+i]=bits[(h-1-j)*w+(w-1-i)]=c;
        }
    }
    void paint(const Layout &layout,const Hardware &hw,const Frame &frame,const History &history,Order order,Hit hot,
               size_t page=0,size_t *pageCount=nullptr,const Panel &panel={}){
        int height=layout.height();
        rect(0,0,width,height,bg);
        rect(0,0,width,1,border); rect(0,height-1,width,1,border);
        rect(0,0,1,height,border); rect(width-1,0,1,height,border);
        stroke({{18,26},{24,26},{28,17},{33,34},{37,23},{40,26},{44,26}},mint,2.2f);
        text(i18n::get(i18n::Key::usage),54,2,178,heading-2,17,fg,true);
        if(hot==Hit::overlay) rounded(182,11,30,28,8,hover);
        stroke({{197,31},{188,31},{188,19},{205,19},{205,23}},hot==Hit::overlay?mint:soft,1.5f);
        rounded(196,24,11,8,1.6f,hot==Hit::overlay?mint:soft);
        if(hot==Hit::menu || hot==Hit::fold || hot==Hit::hide)
            rounded(hot==Hit::menu?284.f:hot==Hit::fold?216.f:250.f,11,30,28,8,hover);
        float y=layout.mini?24.f:28.f;
        stroke({{226,y},{231,y+(layout.mini?5:-5)},{236,y}},hot==Hit::fold?fg:soft,1.8f);
        stroke({{259,26},{271,26}},hot==Hit::hide?fg:soft,1.8f);
        for(int i=0;i<3;++i) rounded(float(291+i*7),24,3.3f,3.3f,1.65f,hot==Hit::menu?fg:soft);
        rect(18,heading-1,width-36,1,rule);
        for(int i=0;i<=layout.devices;++i){
            int top=heading+i*row+1;
            Hit target=i==0?Hit::cpu:i==1?Hit::gpu0:Hit::gpu1;
            Ink ink=graphInk(i);
            bool active=!layout.mini && order==orderOf(target);
            if(hot==target) rounded(8,float(top+2),width-16,row-3,8,hover);
            if(active) rounded(8,float(top+15),3,20,1.5f,ink);
            text(i==0?L"CPU":L"GPU",19,top+5,114,21,14,ink,true);
            text(i==0?hw.cpu:hw.cards[i-1].name,19,top+24,114,19,12,soft);
            spark(history,i,top+10,ink);
            double load=i==0?frame.cpu:frame.gpu[i-1];
            text(pct(load),244,top,width-18,row,22,load>=90?amber:fg,true,true);
        }
        for(int i=0;i<=int(layout.showVram);++i){
            int top=layout.memoryTop()+memRow*i;
            Ink ink=i?ice:amber;
            Hit target=i?Hit::vram:Hit::ram;
            double val=i?frame.vram:frame.ram, cap=i?hw.cards[0].capacity:frame.capacity;
            double fraction=(val<0 || cap<=0)?unknown:percent(100.*val/cap);
            if(hot==target) rounded(8,float(top-2),width-16,memRow-1,8,hover);
            if(!layout.mini && order==orderOf(target)) rounded(8,float(top+7),3,19,1.5f,ink);
            text(i?L"VRAM":i18n::get(i18n::Key::ram),19,top,82,21,14,ink,true);
            text(memory(val,cap,i==0),82,top,249,21,13,soft,false,true);
            text(pct(fraction),253,top,width-18,21,14,fg,true,true);
            rounded(19,float(top+26),width-38,5,2.5f,channel);
            if(fraction>0) rounded(19,float(top+26),std::max(2.f,float((width-38)*fraction*.01)),5,2.5f,ink);
        }
        if(!layout.mini) {
            if(panel.kind==Detail::list) table(layout,frame,order,hot,page,pageCount);
            else details(layout,hw,frame,panel,hot);
        }
        finish();
    }
    void details(const Layout &layout,const Hardware &hw,const Frame &frame,const Panel &panel,Hit hot){
        int t=layout.tableTop();
        rect(18,t,width-36,1,rule);
        if(hot==Hit::back) rounded(12,float(t+5),130,28,8,hover);
        float y=float(t+19);
        stroke({{26,y-4},{22,y},{26,y+4}},mint);
        text(i18n::get(i18n::Key::apps),34,t+3,151,31,13,mint,true);
        if(panel.kind==Detail::memory) {
            text(i18n::get(i18n::Key::memory),165,t+3,307,31,13,fg,true,true);
            auto item=[&](int dy,const wstring &label,double bytes,Ink ink=fg){
                text(label,19,t+dy,230,21,13,soft);
                text(bytes<0?L"—":decimal(bytes/GiB,2)+i18n::get(i18n::Key::gb),234,t+dy,307,21,13,ink,true,true);
            };
            const auto part=breakdown(frame,{});
            item(37,i18n::get(i18n::Key::privateRam),part.valid?part.others*GiB/100:unknown,amber);
            item(59,i18n::get(i18n::Key::shared),part.valid?part.system*GiB/100:unknown,lilac);
            rect(19,t+88,288,1,rule);
            text(i18n::get(i18n::Key::overlap),19,t+93,307,20,12,soft,true);
            item(116,i18n::get(i18n::Key::pools),panel.pools);
            item(137,i18n::get(i18n::Key::cache),panel.cache);
            for(int i=0;i<layout.devices;++i) item(158+i*21,hw.cards[i].name+i18n::get(i18n::Key::inRam),panel.shared[i],graphInk(i+1));
            rect(19,t+207,288,1,rule);
            item(215,i18n::get(i18n::Key::available),frame.ram>=0?frame.capacity-frame.ram:unknown,mint);
            item(237,i18n::get(i18n::Key::standby),panel.standby);
            return;
        }
        bool confirm=panel.kind==Detail::confirm;
        text(panel.name,19,t+48,307,28,19,fg,true);
        wstring status=confirm?i18n::get(i18n::Key::confirm):panel.kind==Detail::sent?i18n::get(i18n::Key::sent):
                       panel.kind==Detail::cancelled?i18n::get(i18n::Key::cancelled):i18n::get(i18n::Key::unavailable);
        text(status,19,t+82,307,24,15,confirm?amber:soft,true);
        HFONT note=CreateFontW(-x(14),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        auto old=SelectObject(dc,note); SetTextColor(dc,rgb(soft));
        RECT area{x(19),x(t+115),x(303),x(t+202)};
        DrawTextW(dc,panel.hint.c_str(),-1,&area,DT_WORDBREAK|DT_NOPREFIX|DT_EDITCONTROL);
        SelectObject(dc,old); DeleteObject(note);
        rounded(19,float(t+208),128,38,10,hot==Hit::back?0x3E4856:channel);
        text(confirm?i18n::get(i18n::Key::cancel):i18n::get(i18n::Key::back),58,t+208,143,38,14,fg,true);
        if(confirm){
            rounded(155,float(t+208),152,38,10,hot==Hit::closeWindow?0x613337:0x452A31);
            text(i18n::get(i18n::Key::close),180,t+208,303,38,14,0xFFB5AE,true);
        }
    }
    void table(const Layout &layout,const Frame &f,Order order,Hit hot,size_t page,size_t *pageCount) {
        int t=layout.tableTop();
        rect(18,t,width-36,1,rule);
        bool hasGpu=f.gpu[0]>=0 || f.gpu[1]>=0;
        bool vram=order==Order::vram;
        bool card=order==Order::card0 || order==Order::card1;
        int id=order==Order::card1?1:0;
        auto headingText=[&](wstring s,int l,int r,Hit target,bool active,Ink ink,bool right=true){
            if(hot==target) rounded(float(l-3),float(t+6),float(r-l+7),24,6,hover);
            text(s,l,t+2,r-(active && right?14:0),32,12,active?ink:soft,true,right);
            if(active && right){
                float end=float(r-4);
                stroke({{end-3,float(t+17)},{end,float(t+20)},{end+3,float(t+17)}},ink,1.5f);
            }
        };
        headingText(i18n::get(i18n::Key::apps),19,122,Hit::balance,order==Order::balance,fg,false);
        headingText(L"CPU",132,178,Hit::cpuCol,order==Order::cpu,mint);
        headingText(vram?L"VRAM":L"GPU",183,242,Hit::gpuCol,order==Order::gpu || card || vram,card?graphInk(id+1):ice);
        headingText(i18n::get(i18n::Key::ram),249,307,Hit::ramCol,order==Order::ram,amber);
        size_t available{};
        auto apps=ranked(f,order,numApps,numApps*page,&available);
        size_t pages=std::max(size_t(1),(available+numApps-1)/numApps);
        if(page>=pages) {
            page=pages-1;
            apps=ranked(f,order,numApps,numApps*page);
        }
        if(pageCount) *pageCount=pages;
        if(apps.empty()){
            bool dataPresent=f.appsOk && (order!=Order::cpu || f.cpuAppsOk) && (!vram || f.vramAppsOk)
                           && (order!=Order::gpu || hasGpu) && (!card || f.gpu[id]>=0);
            text(dataPresent?i18n::get(i18n::Key::idle):i18n::get(i18n::Key::noData),19,t+39,307,27,13,soft);
        }
        int top=t+34;
        for(auto app:apps){
            bool hovering=int(hot)==int(Hit::row0)+(top-t-34)/appRow;
            if(hovering) rounded(10,float(top),width-20,appRow,7,hover);
            double load=card?app->gpu[id]:app->peak();
            Ink a=order==Order::cpu?mint:loadColor(app->cpu);
            Ink b=card?graphInk(id+1):order==Order::gpu || vram?ice:loadColor(load);
            bool offer=candidate(app->exe);
            text(app->name,19,top,offer || hovering?106:127,appRow,13,fg);
            if(offer) {
                float cy=float(top+14);
                Ink c=hovering?0xFFB5AE:ghost;
                stroke({{113,cy-3},{119,cy+3}},c,1.3f);
                stroke({{119,cy-3},{113,cy+3}},c,1.3f);
            } else if(hovering) {
                float cy=float(top+14);
                rounded(113,cy-1,8,6,1.5f,soft);
                stroke({{115,cy-1},{115,cy-4},{119,cy-4},{119,cy-1}},soft,1.3f);
            }
            text(f.cpuAppsOk?pct(app->cpu,true):L"—",130,top,178,appRow,13,a,false,true);
            text(vram?units(app->vram):pct((card?f.gpu[id]>=0:hasGpu)?load:unknown,true),180,top,242,appRow,13,b,false,true);
            text(units(app->ram),245,top,307,appRow,13,order==Order::ram?amber:fg,false,true);
            top+=appRow;
        }
        int bottom=layout.footer();
        rect(18,bottom,width-36,1,rule);
        float y=float(bottom+16);
        if(hot==Hit::prev && page) rounded(15,y-11,23,23,6,hover);
        if(hot==Hit::next && page+1<pages) rounded(108,y-11,23,23,6,hover);
        stroke({{29,y-4},{25,y},{29,y+4}},page?fg:channel);
        stroke({{122,y-4},{126,y},{122,y+4}},page+1<pages?fg:channel);
        auto range=apps.empty()?L"0":std::to_wstring(page*numApps+1)+L"–"+std::to_wstring(page*numApps+apps.size());
        text(range+i18n::get(i18n::Key::of)+std::to_wstring(available),38,bottom+1,118,30,11,soft);
        text(f.capacity>0 && f.ram>=0?i18n::get(i18n::Key::free)+decimal((f.capacity-f.ram)/GiB,2)+i18n::get(i18n::Key::gb):L"—",135,bottom+1,307,30,12,soft,false,true);
        Breakdown parts=breakdown(f,apps);
        if(!parts.valid) {
            text(i18n::get(i18n::Key::noBreakdown),19,bottom+36,307,28,13,soft); return;
        }
        if(f.capacity>0) {
            const float length=float((width-38)*GiB/(100.*f.capacity));
            const float barY=float(layout.memoryTop()+26);
            float left=19;
            auto segment=[&](int amount,Ink ink){
                float span=amount*length;
                if(span>1.5f) rounded(left,barY,span-1,5,1.5f,ink);
                left+=span;
            };
            rounded(19,barY,width-38,5,2.5f,channel);
            segment(parts.displayed,amber);segment(parts.others,mint);segment(parts.system,lilac);
        }
        auto part=[&](int i,PCWSTR name,int amount,Ink ink){
            int ty=bottom+30+i*20;
            rounded(19,float(ty+8),6,6,3,ink);
            text(name,33,ty,230,21,12,soft);
            text(decimal(amount/100.,2)+i18n::get(i18n::Key::gb),234,ty,307,21,12,fg,true,true);
        };
        part(0,i18n::get(i18n::Key::visible),parts.displayed,amber);
        part(1,i18n::get(i18n::Key::other),parts.others,mint);
        if(hot==Hit::memory) rounded(11,float(bottom+69),width-22,23,6,hover);
        part(2,i18n::get(i18n::Key::shared),parts.system,lilac);
        float more=float(bottom+81);
        stroke({{193,more-3},{196,more},{193,more+3}},lilac,1.5f);
    }
    Ink loadColor(double v)const {return v<.05?ghost:fg;}
};
}
