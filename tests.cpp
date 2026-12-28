#define DESKPULSE_INTERNAL_TEST
#include "main.cpp"
#include <cstdio>

using namespace pulse;
static int checks=0;
#define CHECK(expr) do { ++checks; if(!(expr)){std::fprintf(stderr,"Failed at line %d: %s\n",__LINE__,#expr);return false;} } while(false)

static bool summary(){
    Frame f;
    f.appsOk=true;f.ram=21.25*GiB;f.capacity=64.0*GiB;
    for(int i=0;i<109;++i) {
        App a; a.name=std::to_wstring(i);
        a.ram=i<5?1.1*GiB:4.15*GiB/104;
        if(i==63) a.cpu=9;
        if(i==55) a.gpu[1]=87;
        if(i==12) a.gpu[0]=23;
        f.apps.push_back(a);
    }
    auto part=breakdown(f,ranked(f,Order::ram,5));
    CHECK(part.valid && part.displayed==550 && part.others==415 && part.system==1160);
    size_t count{};
    auto last=ranked(f,Order::ram,5,105,&count);
    CHECK(count==109 && last.size()==4);
    CHECK(ranked(f,Order::ram,5,110).empty());
    CHECK(ranked(f,Order::card0,5)[0]->gpu[0]==23);
    CHECK(ranked(f,Order::gpu,5)[0]->gpu[1]==87);
    CHECK(ranked(f,Order::cpu,5).size()==1);
    auto top=ranked(f,Order::balance,5);
    CHECK(std::find(top.begin(),top.end(),&f.apps[55])!=top.end());
    CHECK(std::find(top.begin(),top.end(),&f.apps[63])!=top.end());
    CHECK(top[0]->ram==1.1*GiB);
    for(size_t i=0;i<f.apps.size();i+=5){
        auto split=breakdown(f,ranked(f,Order::ram,5,i));
        CHECK(split.valid && split.displayed+split.others+split.system==2125);
    }
    f.ram=0;
    CHECK(!breakdown(f,{}).valid);
    f.appsOk=false;
    CHECK(!breakdown(f,{}).valid);
    GpuKey k;
    CHECK(parseKey(L"pid_100_luid_0x00000001_0x1234ABCD_phys_0_eng_12_engtype_3D",k,true,true));
    CHECK(k.pid==100 && k.engine==12 && k.id==0x11234abcdULL);
    CHECK(!parseKey(L"pid_x_luid_0x1_0x1_phys_0",k,true,false));
    CHECK(!parseKey(L"pid_99999999999_luid_0x1_0x1_phys_0",k,true,false));
    CHECK(!parseKey(L"luid_0x1_0x1_phys_0",k,true,false));
    CHECK(parseKey(L"luid_0x00000000_0x0000001f_phys_0",k,false,false) && k.id==31);
    CHECK(pct(-1)==L"—" && pct(10.49)==L"10%" && pct(.33,true)==L"0,3%");
    CHECK(units(1.25*GiB)==L"1,25 ГБ");
    CHECK(memory(21.25*GiB,64.0*GiB,true)==L"21,25 / 64,0 ГБ");
    return true;
}
static bool controls(){
    Layout l{2,true,false};
    CHECK(l.hit(265,24)==Hit::hide);
    CHECK(l.hit(197,24)==Hit::overlay && l.hit(160,24)==Hit::drag);
    CHECK(l.hit(232,24)==Hit::fold);
    CHECK(l.hit(299,24)==Hit::menu);
    CHECK(l.hit(40,l.tableTop()+49)==Hit::row0);
    CHECK(l.hit(40,l.tableTop()+49+4*appRow)==Hit::row4);
    CHECK(l.hit(19,l.footer()+15)==Hit::prev && l.hit(122,l.footer()+15)==Hit::next);
    CHECK(l.hit(124,l.footer()+83)==Hit::memory);
    CHECK(l.hit(196,l.tableTop()+229,Detail::confirm)==Hit::closeWindow);
    for(auto d:{Detail::blocked,Detail::list,Detail::sent,Detail::memory,Detail::cancelled}){
        CHECK(l.hit(196,l.tableTop()+229,d)!=Hit::closeWindow);
    }
    CHECK(l.hit(53,l.tableTop()+229,Detail::confirm)==Hit::back);
    CHECK(l.hit(53,l.tableTop()+20,Detail::memory)==Hit::back);
    CHECK(l.hit(0,-1)==Hit::none && l.hit(0,600)==Hit::none);
    for(auto name:{L"parsecd.exe",L"pservice.exe",L"svchost.exe",L"explorer.exe",L"lsass.exe",L"dwm.exe",
                   L"cmd.exe",L"steamwebhelper.exe",L"ollama.exe",L"codex.exe",L"sync-client.exe",L"unknown.exe"}){
        CHECK(!candidate(name));
        App app;app.name=name;app.exe=name;CloseTarget target;
        CHECK(!findTarget(app,target).empty() && !target.window);
    }
    CHECK(candidate(L"chatgpt.exe") && candidate(L"chrome.exe"));
    l.mini=true;
    CHECK(l.hit(60,l.tableTop()+49)==Hit::none);
    CHECK(l.hit(19,l.memoryTop()+8)==Hit::ram);
    RECT work{-2560,0,0,1320};
    auto p=clampTo({-4000,2900},work,489,860);
    CHECK(p.x==-2560 && p.y==460);
    OverlayOptions options;
    options.opacity=-1;options.corner=Corner(50);
    options.sanitize();
    CHECK(options.opacity==90 && options.corner==Corner::topRight);
    auto corner=overlayPosition(work,Corner::bottomRight,420,130,21);
    CHECK(corner.x==-441 && corner.y==1169);
    CHECK(overlayBytes(12.25*GiB).find(L"ГБ")!=wstring::npos);
    CHECK(overlayBytes(-1)==L"—");
    CHECK(shortAdapter(L"RTX Example")==L"RTX" && shortAdapter(L"Intel Iris Example")==L"Iris");
    options.remember(work,{-1092,249},{700,55});
    CHECK(options.custom());
    auto place=overlayOrigin(options,work,{700,55},21);
    CHECK(place.x==-1092 && place.y==249);
    options.remember(work,{-8000,4000},{700,55});
    place=overlayOrigin(options,work,{330,325},21);
    CHECK(place.x==work.left && place.y==work.bottom-325);
    options.relative={100002,100};
    options.sanitize();
    CHECK(!options.custom());
    CHECK(degrees(-1)==L"—" && degrees(0)==L"—" && degrees(66.7)==L"67°C");
    CHECK(fpsText(-1)==L"—" && fpsText(9999)==L"—" && fpsText(59.87)==L"60");
    return true;
}
static bool telemetry(){
    PresentStream frames{1000000};
    frames.select(42);
    frames.feed("ProcessId,SwapChainAddress,QpcTime,columns\n99,5,1200000,8\n42,0xC");
    frames.feed("afe,1000000,20.0\r\n42,0xCAFE,1050000,20.0\n42,0xCAFE,1050000,20\n");
    CHECK(frames.chains.size()==1 && frames.chains.front().ticks.size()==2);
    CHECK(frames.rate(1100000)==unknown);
    for(u64 i=2;i<=20;++i){
        frames.feed("42,0xcafe,"+std::to_string(1000000+i*50000)+",50\n");
        frames.feed("999,1,"+std::to_string(1000000+i*10000)+",10\n");
        if(i%3==0)frames.present(0x11,1000000+i*50000);
    }
    CHECK(frames.rate(2000000)==20);
    for(u64 i=1;i<=40;++i)frames.present(0xcafe,2000000+i*25000);
    CHECK(frames.rate(3000000)==40);
    CHECK(frames.rate(6100000)==unknown);
    frames.select(73);
    CHECK(frames.chains.empty() && frames.rate(3100000)==unknown);
    frames.feed("73,1234,\n73,,2000000,\n73,22,no-time,\n");
    CHECK(frames.chains.empty());
    frames.feed(std::string(4096,'a'));frames.feed("\n");
    CHECK(frames.partial.empty() && frames.chains.empty());
    for(u64 i=1;i<=25;++i)frames.present(i,i*1000);
    CHECK(frames.chains.size()==16);
    Hardware hw;
    hw.cards={{2,L"RTX",8*GiB,true,0x10de},{1,L"Iris",128*MiB,false,0x8086}};
    GameData d;
    d.pid=42;d.fps=120;d.updated=5000;
    d.cpu.accept(71,5000);
    d.cpu.accept(9999,5100);
    d.gpu[0].vendor=0x8086;d.gpu[0].temp.accept(-1,5000);
    d.gpu[1].vendor=0x10de;d.gpu[1].temp.accept(53,5000);
    auto data=d.read(hw,42,5200);
    CHECK(data.fps==120 && data.cpu==71 && data.gpu[0]==53 && data.gpu[1]==unknown);
    CHECK(d.read(hw,77,5200).fps==unknown && d.read(hw,0,5200).fps==unknown);
    CHECK(d.read(hw,42,6500).fps==unknown);
    CHECK(d.read(hw,42,9800).cpu==unknown && d.read(hw,42,9800).gpu[0]==unknown);
    hw.cards[1].vendor=0x10de;
    CHECK(d.read(hw,42,5200).gpu[0]==unknown && d.read(hw,42,5200).gpu[1]==unknown);
    return true;
}
static bool live(){
    Sampler s;
    auto first=s.sample();
    CHECK(first.cpu<0);
    Sleep(650);
    auto f=s.sample();
    CHECK(f.appsOk && f.cpuAppsOk && !f.apps.empty() && f.ram>0 && f.capacity>=f.ram);
    CHECK(f.cpu>=0 && f.cpu<=100);
    CHECK(breakdown(f,ranked(f,Order::ram,5)).valid);
    std::printf("Live sample CPU %.1f%%, RAM %.2f of %.2f GiB, %zu application groups\n",f.cpu,f.ram/GiB,f.capacity/GiB,f.apps.size());
    MemoryQuery query;
    Panel mem; query.read(mem,s.hardware,s.gpu);
    for(int i=0;i<int(s.hardware.cards.size());++i){
        std::printf("Adapter %d utilization %.1f%%, shared %.2f GiB\n",i,f.gpu[i],mem.shared[i]/GiB);
        CHECK(f.gpu[i]>=0 && f.gpu[i]<=100 && mem.shared[i]>=0);
    }
    CHECK(mem.pools>0 && mem.cache>=0 && mem.standby>=0);
    if(s.hardware.hasVram()) CHECK(f.vram>=0);
    auto compact=s.sample(false);
    CHECK(compact.apps.empty() && compact.ram>0);
    s.restart();
    CHECK(s.sample().cpu<0);
    History history;
    for(int i=0;i<40;++i) history.append(f);
    CHECK(history.samples.size()==History::count);
    Layout layout{int(s.hardware.cards.size()),s.hardware.hasVram(),false};
    auto before=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    for(int dpi:{96,120,144,192}){
        for(bool mini:{false,true}){
            layout.mini=mini;
            Canvas canvas(layout.height(),dpi);
            CHECK(canvas.bits && canvas.w==px(width,dpi) && canvas.h==px(layout.height(),dpi));
            for(auto detail:{Detail::list,Detail::memory,Detail::confirm,Detail::blocked,Detail::sent}){
                mem.kind=detail;
                canvas.paint(layout,s.hardware,f,history,Order::ram,Hit::none,0,nullptr,mem);
                CHECK(canvas.bits[0]==0 && canvas.bits[canvas.w*canvas.h-1]==0);
                CHECK((canvas.bits[(canvas.h/2)*canvas.w+50]>>24)==255);
            }
        }
    }
    CHECK(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<=before+3);
    for(int count=0;count<=2;++count){
        Hardware hw=s.hardware;
        hw.cards.clear();
        if(count>0) hw.cards.push_back({1,L"RTX Example",8*GiB,true});
        if(count>1) hw.cards.push_back({2,L"Intel Iris Example",128*MiB,false});
        for(int dpi:{96,120,144,192}) for(bool strip:{false,true})for(bool game:{false,true}){
            auto ol=OverlayLayout::make(hw,strip,game);
            CHECK(ol.meters==count+1 && ol.memoryRows==(count?2:1));
            Canvas hud(ol.dy(),dpi,ol.dx());
            ol.paint(hud,hw,f,history,{144,100,{105,unknown}},&history);
            CHECK(hud.w==px(ol.dx(),dpi) && hud.h==px(ol.dy(),dpi));
            CHECK(hud.bits[0]==0 && hud.bits[hud.w*hud.h-1]==0);
            if(strip) {
                for(int i=0;i<ol.meters+ol.memoryRows;++i){
                    const bool memoryCell=i>=ol.meters;
                    auto label=memoryCell?(i==ol.meters?L"ОЗУ":L"VRAM"):(i==0?L"CPU":i==1?L"RTX":L"Iris");
                    HFONT old=(HFONT)SelectObject(hud.dc,hud.fonts.at(25));
                    SIZE sz{};GetTextExtentPoint32W(hud.dc,label,int(wcslen(label)),&sz);
                    SelectObject(hud.dc,old);
                    CHECK(sz.cx<=px(ol.span(i)-(memoryCell?72:52)-10-(ol.temp(i)?ol.tempWidth:0),dpi));
                    if(ol.temp(i)){
                        old=(HFONT)SelectObject(hud.dc,hud.fonts.at(29));
                        GetTextExtentPoint32W(hud.dc,L"100°C",5,&sz);
                        SelectObject(hud.dc,old);
                        CHECK(sz.cx<=px(ol.tempWidth-6,dpi));
                    }
                }
            }
        }
    }
    return true;
}

// The only close request in the suite targets a child created below, by PID
// and creation time, with an offscreen transparent test window.
static LRESULT CALLBACK fixtureProc(HWND hwnd,UINT m,WPARAM wp,LPARAM lp) {
    static int requests=0;
    if(m==WM_SYSCOMMAND && (wp&0xfff0)==SC_CLOSE){++requests;return 0;}
    if(m==WM_APP+61) return requests;
    if(m==WM_TIMER || m==WM_APP+62){DestroyWindow(hwnd);return 0;}
    if(m==WM_DESTROY){PostQuitMessage(0);return 0;}
    return DefWindowProcW(hwnd,m,wp,lp);
}
static int fixture() {
    WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=fixtureProc;cls.lpszClassName=L"DeskPulse.Fixture";
    if(!RegisterClassW(&cls))return 1;
    HWND h=CreateWindowExW(WS_EX_LAYERED,cls.lpszClassName,L"DeskPulse test",WS_OVERLAPPEDWINDOW,
                           -30000,-30000,240,100,nullptr,nullptr,cls.hInstance,nullptr);
    if(!h) return 1;
    SetLayeredWindowAttributes(h,0,0,LWA_ALPHA);
    SetWindowPos(h,HWND_BOTTOM,0,0,0,0,SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    SetTimer(h,2,9000,nullptr);
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0)DispatchMessageW(&msg);
    return 0;
}
static bool exerciseClose() {
    wchar_t file[MAX_PATH]{};
    CHECK(GetModuleFileNameW(nullptr,file,MAX_PATH)>0);
    STARTUPINFOW start{};start.cb=sizeof(start);
    PROCESS_INFORMATION process{};
    wstring args=wstring(L"\"")+file+L"\" --window";
    CHECK(CreateProcessW(file,args.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&start,&process));
    pulse::LocalHandle p(process.hProcess),thread(process.hThread);
    FILETIME born{},dead{},user{},kernel{};
    CHECK(GetProcessTimes(p.value,&born,&dead,&kernel,&user));
    App app;app.name=L"DeskPulse test";app.exe=L"checks.exe";app.owners.push_back({process.dwProcessId,number(born)});
    CloseTarget t;
    for(int i=0;i<30;++i){Sleep(50);if(findTarget(app,t).empty())break;}
    CHECK(t.window && t.owner.pid==process.dwProcessId && t.owner.born==number(born));
    CHECK(SendMessageW(t.window,WM_APP+61,0,0)==0);
    auto stale=t;stale.owner.born++;
    CHECK(!requestClose(stale,app));
    stale=t;stale.window=nullptr;
    CHECK(!requestClose(stale,app));
    CHECK(SendMessageW(t.window,WM_APP+61,0,0)==0);
    CHECK(requestClose(t,app));
    Sleep(80);
    CHECK(SendMessageW(t.window,WM_APP+61,0,0)==1);
    PostMessageW(t.window,WM_APP+62,0,0);
    CHECK(WaitForSingleObject(p.value,2000)==WAIT_OBJECT_0);
    CHECK(!requestClose(t,app));
    return true;
}
int wmain(int argc,wchar_t **argv){
    if(argc==2 && !wcscmp(argv[1],L"--window")) return fixture();
    ULONG_PTR token{};
    Gdiplus::GdiplusStartupInput input;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok) return 1;
    for(DWORD lang=0;lang<ARRAYSIZE(i18n::names);++lang){
        i18n::language=lang;
        for(auto &entry:i18n::labels)if(!entry[lang] || !*entry[lang])return 1;
        if(units(1.25*GiB)!=(lang==1?L"1,25 ГБ":lang==2?L"1,25 GB":L"1.25 GB"))return 1;
        if(wcslen(i18n::get(i18n::Key::tipOverlay))+wcslen(i18n::get(i18n::Key::tipHide))+
           wcslen(i18n::get(i18n::Key::tipSwitch))>=128)return 1;
    }
    i18n::language=1;
    bool ok=summary() && controls() && telemetry() && live() && exerciseClose();
    Gdiplus::GdiplusShutdown(token);
    std::printf("%d checks, %s\n",checks,ok?"PASS":"FAIL");
    return ok?0:1;
}
