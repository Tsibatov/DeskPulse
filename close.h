#pragma once
#include "base.h"
#include <appmodel.h>
#include <dwmapi.h>

namespace pulse {
struct LocalHandle {
    HANDLE value{};
    explicit LocalHandle(HANDLE h=nullptr):value(h){}
    LocalHandle(const LocalHandle &)=delete;
    LocalHandle &operator=(const LocalHandle &)=delete;
    ~LocalHandle(){ if(value && value!=INVALID_HANDLE_VALUE) CloseHandle(value); }
};

inline bool codexPackage(HANDLE proc){
    wchar_t family[PACKAGE_FAMILY_NAME_MAX_LENGTH+1]{};
    UINT32 n=ARRAYSIZE(family);
    return GetPackageFamilyName(proc,&n,family)==ERROR_SUCCESS &&
           _wcsicmp(family,L"OpenAI.Codex_2p2nqsd0c76g0")==0;
}
inline bool codexPackage(DWORD pid){
    LocalHandle proc(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid));
    return proc.value && codexPackage(proc.value);
}
// Positive list of desktop applications only. No shell, services, remote
// clients, terminals, launchers, build tools or arbitrary task termination.
inline bool candidate(wstring_view exe){
#ifdef DESKPULSE_INTERNAL_TEST
    // The test program launches a copy of itself with one disposable window.
    if(exe==L"checks.exe") return true;
#endif
    for(auto allowed:{L"chatgpt.exe",L"claude.exe",L"chrome.exe",L"msedge.exe",L"firefox.exe",
                      L"brave.exe",L"vivaldi.exe",L"opera.exe",L"telegram.exe",L"discord.exe",
                      L"spotify.exe",L"vlc.exe",L"notepad.exe",L"mspaint.exe",L"calculatorapp.exe"})
        if(exe==allowed) return true;
    return false;
}
inline bool sameUserWithoutElevation(HANDLE process) {
    LocalHandle a,b;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&a.value) ||
       !OpenProcessToken(process,TOKEN_QUERY,&b.value)) return false;
    TOKEN_ELEVATION elevation{};
    DWORD n{};
    if(!GetTokenInformation(b.value,TokenElevation,&elevation,sizeof(elevation),&n) || elevation.TokenIsElevated) return false;
    alignas(TOKEN_USER) BYTE self[sizeof(TOKEN_USER)+SECURITY_MAX_SID_SIZE]{};
    alignas(TOKEN_USER) BYTE other[sizeof(TOKEN_USER)+SECURITY_MAX_SID_SIZE]{};
    if(!GetTokenInformation(a.value,TokenUser,self,sizeof(self),&n) ||
       !GetTokenInformation(b.value,TokenUser,other,sizeof(other),&n)) return false;
    return EqualSid(reinterpret_cast<TOKEN_USER*>(self)->User.Sid,reinterpret_cast<TOKEN_USER*>(other)->User.Sid)!=FALSE;
}
struct CloseTarget {
    HWND window{};
    DWORD thread{};
    Owner owner{};
    wstring name,exe;
};
struct FindWindows {
    const vector<Owner> &owners;
    unsigned count{};
    CloseTarget result;
    static BOOL CALLBACK collect(HWND hwnd,LPARAM ctx){
        auto &search=*reinterpret_cast<FindWindows*>(ctx);
        if(!IsWindowVisible(hwnd) || GetWindow(hwnd,GW_OWNER) ||
           (GetWindowLongPtrW(hwnd,GWL_EXSTYLE)&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE))) return TRUE;
        DWORD pid{};
        DWORD tid=GetWindowThreadProcessId(hwnd,&pid);
        auto it=std::find_if(search.owners.begin(),search.owners.end(),[&](const Owner &owner){return owner.pid==pid;});
        if(it==search.owners.end()) return TRUE;
        DWORD cloaked{};
        if(SUCCEEDED(DwmGetWindowAttribute(hwnd,DWMWA_CLOAKED,&cloaked,sizeof(cloaked))) && cloaked) return TRUE;
        ++search.count;
        search.result.window=hwnd; search.result.thread=tid; search.result.owner=*it;
        return TRUE;
    }
};
inline bool validateTarget(const CloseTarget &target,HANDLE process){
    DWORD pid{},session{},selfSession{};
    HWND h=target.window;
    if(!h || !process || WaitForSingleObject(process,0)!=WAIT_TIMEOUT ||
       GetWindowThreadProcessId(h,&pid)!=target.thread || pid!=target.owner.pid ||
       pid==GetCurrentProcessId() || pid<=4 || GetProcessId(process)!=pid ||
       !ProcessIdToSessionId(pid,&session) || !session ||
       !ProcessIdToSessionId(GetCurrentProcessId(),&selfSession) || session!=selfSession ||
       !sameUserWithoutElevation(process)) return false;
    FILETIME born{},dead{},kernel{},user{};
    if(!GetProcessTimes(process,&born,&dead,&kernel,&user) || number(born)!=target.owner.born) return false;
    wchar_t path[1024]{};
    DWORD size=ARRAYSIZE(path);
    if(!QueryFullProcessImageNameW(process,0,path,&size)) return false;
    auto leaf=wcsrchr(path,L'\\');
    if(!leaf || _wcsicmp(leaf+1,target.exe.c_str())) return false;
    if(target.exe==L"chatgpt.exe" && (target.name==L"Codex")!=codexPackage(process)) return false;
    DWORD cloaked{};
    if(FAILED(DwmGetWindowAttribute(h,DWMWA_CLOAKED,&cloaked,sizeof(cloaked))) || cloaked ||
       !IsWindowVisible(h) || !IsWindowEnabled(h) || IsHungAppWindow(h) || GetWindow(h,GW_OWNER) ||
       GetAncestor(h,GA_ROOT)!=h || (GetWindowLongPtrW(h,GWL_EXSTYLE)&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE))) return false;
    HWND popup=GetLastActivePopup(h);
    if(popup && popup!=h && IsWindowVisible(popup)) return false;
    auto style=GetWindowLongPtrW(h,GWL_STYLE);
    if((style&WS_CHILD) || !(style&(WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX))) return false;
    HMENU sys=GetSystemMenu(h,FALSE);
    if(!sys) return false;
    UINT state=GetMenuState(sys,SC_CLOSE,MF_BYCOMMAND);
    return state!=UINT(-1) && !(state&(MF_DISABLED|MF_GRAYED));
}
inline wstring findTarget(const App &app,CloseTarget &out) {
    out={};
    if(app.exe==L"parsecd.exe" || app.exe==L"pservice.exe" || app.exe==L"parsec.exe")
        return i18n::get(i18n::Key::parsec);
    if(!candidate(app.exe)) return i18n::get(i18n::Key::unsafe);
    FindWindows search{app.owners,0,{}};
    if(!EnumWindows(FindWindows::collect,LPARAM(&search)) || !search.count)
        return i18n::get(i18n::Key::noWindow);
    if(search.count!=1)
        return i18n::get(i18n::Key::many);
    auto target=search.result;
    target.name=app.name;target.exe=app.exe;
    LocalHandle p(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,target.owner.pid));
    if(!validateTarget(target,p.value))
        return i18n::get(i18n::Key::busy);
    out=std::move(target);return {};
}
inline bool requestClose(const CloseTarget &target,const App &current) {
    if(!candidate(target.exe) || target.exe!=current.exe || target.name!=current.name) return false;
    CloseTarget now;
    if(!findTarget(current,now).empty() || now.window!=target.window || now.thread!=target.thread ||
       now.owner.pid!=target.owner.pid || now.owner.born!=target.owner.born) return false;
    LocalHandle p(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,target.owner.pid));
    if(!validateTarget(target,p.value)) return false;
    // The application decides whether to prompt for saving, cancel or minimize.
    // Send once, with no fallback if the window vanishes or refuses.
    return PostMessageW(target.window,WM_SYSCOMMAND,SC_CLOSE,0)!=FALSE;
}
}
