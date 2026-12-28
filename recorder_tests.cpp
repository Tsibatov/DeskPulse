#include "recorder.h"
#include <fstream>
#include <filesystem>
#include <sstream>
using namespace pulse;
using namespace pulse::diagnostics;
namespace fs=std::filesystem;
static int checks=0;
#define CHECK_LOG(e) do{++checks;if(!(e)){std::fprintf(stderr,"Log failure %d: %s (%lu)\n",__LINE__,#e,GetLastError());return false;}}while(false)

static bool verify(const fs::path &temp){
    Peak p;
    p.add(L"_Total",5);p.add(L"1",40);p.add(L"15",87);p.add(L"16",13);
    p.add(L"bad",98);p.add(L"5",-1);
    CHECK_LOG(p.average==5 && p.max==87 && p.core==15);
    Sample s;s.up=10000;s.dpc=p;s.busy=25;
    Display d;d.mode=Mode::overlay;d.sensors=true;d.painted=9100;d.game.cpu=59;d.game.gpu[0]=62;d.game.fps=30;
    s.display(d);
    CHECK_LOG(s.cpuC==59 && s.gpuC==62 && s.fps==30);
    d.mode=Mode::hidden;
    Sample hidden;hidden.up=10000;hidden.display(d);
    CHECK_LOG(hidden.sensors==0 && hidden.cpuC<0 && hidden.fps<0 && hidden.gpuC<0);
    d.mode=Mode::overlay;
    Sample stale;stale.up=30000;stale.display(d);
    CHECK_LOG(stale.cpuC<0 && stale.fps<0);
    SYSTEMTIME time{2000,1,6,1,0,0,0,123};
    char formatted[Journal::rowSize+1]{};
    CHECK_LOG(Journal::format(formatted,19,time,s));
    CHECK_LOG(strlen(formatted)==Journal::rowSize);
    CHECK_LOG(strstr(formatted,"19,2000-01-01T00:00:00.123Z,10000,0,25.00,5.00,87.00,15,")==formatted);
    DWORD code=Journal::checksum(formatted);
    CHECK_LOG(strtoul(formatted+Journal::bodySize+1,nullptr,16)==code);
    formatted[45]^=1;CHECK_LOG(Journal::checksum(formatted)!=code);
    const auto ring=temp/L"ring.csv";
    {
        Journal log;
        CHECK_LOG(log.open(ring.wstring()));
        for(unsigned n=0;n<Journal::slots+8;++n){
            s.up+=2000;s.dt=2000;
            CHECK_LOG(log.write(s,time));
        }
    }
    Journal existing;
    CHECK_LOG(!existing.open(ring.wstring()));
    CHECK_LOG(fs::file_size(ring)==Journal::prefix+Journal::rowSize*Journal::slots);
    std::ifstream input(ring,std::ios::binary);
    std::string line;
    CHECK_LOG(std::getline(input,line) && line+"\n"==Journal::header);
    unsigned count=0;
    while(std::getline(input,line)){
        CHECK_LOG(line.size()+1==Journal::rowSize && line.back()=='\r');
        CHECK_LOG(std::count(line.begin(),line.end(),',')==31);
        CHECK_LOG(strtoul(line.c_str()+Journal::bodySize+1,nullptr,16)==Journal::checksum(line.data()));
        CHECK_LOG(strtoul(line.c_str(),nullptr,10)==count+1+(count<8?Journal::slots:0));
        ++count;
    }
    CHECK_LOG(count==Journal::slots);
    input.close();
    Hardware hw;
    Recorder recorder;
    CHECK_LOG(!recorder.enabled());
    recorder.start(hw,temp.wstring());
    CHECK_LOG(recorder.enabled());
    Frame f;
    recorder.publish(Mode::hidden,false,f,0);
    // A cold PDH provider can take over a second to initialize. Wait for
    // actual records rather than assuming when the worker got scheduled.
    for(unsigned n=0;n<100 && !recorder.error();++n){
        bool ready=false;
        for(const auto &item:fs::directory_iterator(temp))
            if(item.path()!=ring && item.file_size()>=Journal::prefix+2*Journal::rowSize)ready=true;
        if(ready)break;
        Sleep(100);
    }
    CHECK_LOG(!recorder.error());
    recorder.stop();
    CHECK_LOG(!recorder.enabled());
    int runs=0;
    for(const auto &item:fs::directory_iterator(temp)){
        if(item.path()==ring)continue;
        ++runs;
        std::ifstream live(item.path(),std::ios::binary);
        CHECK_LOG(std::getline(live,line) && line+"\n"==Journal::header);
        CHECK_LOG(std::getline(live,line) && std::getline(live,line));
        std::istringstream reader(line);
        std::string field;vector<std::string> values;
        while(std::getline(reader,field,','))values.push_back(field);
        CHECK_LOG(values.size()==32 && values[0]=="2" && values[27]=="2" && values[28]=="0");
        CHECK_LOG(atof(values[4].c_str())>=0 && atof(values[13].c_str())>0);
        printf("Hidden: cpu=%s dpc=%s peak=%s isr=%s peak=%s irq/s=%s dpc/s=%s disk_ms=%s gpu=%s vram=%s\n",
            values[4].c_str(),values[5].c_str(),values[6].c_str(),values[8].c_str(),values[9].c_str(),
            values[11].c_str(),values[12].c_str(),values[18].c_str(),values[21].c_str(),values[23].c_str());
    }
    CHECK_LOG(runs==1);
    recorder.start(hw,temp.wstring());
    for(unsigned n=0;n<50 && !recorder.error();++n){
        if(std::distance(fs::directory_iterator(temp),fs::directory_iterator())>=3)break;
        Sleep(50);
    }
    CHECK_LOG(!recorder.error());
    recorder.stop();
    int files=0;
    for(const auto &item:fs::directory_iterator(temp))if(item.path()!=ring)++files;
    CHECK_LOG(files==2);
    recorder.start(hw,L"");
    for(unsigned n=0;n<40 && !recorder.error();++n)Sleep(50);
    CHECK_LOG(recorder.error());recorder.stop();
    return true;
}
int main(){
    const fs::path temp=fs::temp_directory_path()/(L"DeskPulseLogTest-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    if(!fs::create_directory(temp))return 2;
    const bool ok=verify(temp);
    if(ok){
        for(const auto &item:fs::directory_iterator(temp))if(item.path().extension()==L".csv")fs::remove(item.path());
        fs::remove(temp);
    }
    printf("%d recorder assertions %s\n",checks,ok?"PASS":"FAIL");
    return ok?0:1;
}
