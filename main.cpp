
#define _UNICODE
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <initguid.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <powrprof.h>
#include <wtsapi32.h>
#include <tlhelp32.h>
#include <commctrl.h>
#include <atomic>
#include <cstdio>
#include "model.hpp"
#include "panel.hpp"

constexpr auto key=L"Software\\Vesper",runKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr auto cls=L"Vesper.Settings.1",title=L"暮序  Vesper";
constexpr UINT trayMsg=WM_APP+1,doneMsg=WM_APP+2;
HWND win;
HANDLE wake,worker;
Settings cfg;
Gate gate;
SRWLOCK guard=SRWLOCK_INIT;
struct Lock{Lock(){AcquireSRWLockExclusive(&guard);}~Lock(){ReleaseSRWLockExclusive(&guard);}};
std::atomic_uint epoch{0};
std::atomic_bool exiting{false},failed{false};
std::atomic<Tick> activity{0};
std::atomic<const wchar_t*> status{L"正在检查显示环境…"};
bool preview=false;
Tick clockMs(){return GetTickCount64();}
template<class T>bool load(const wchar_t* name,T& t){
    DWORD len=sizeof t;
    return RegGetValueW(HKEY_CURRENT_USER,key,name,RRF_RT_REG_BINARY,nullptr,&t,&len)==ERROR_SUCCESS&&len==sizeof t;
}
template<class T>bool save(const wchar_t* name,const T& t){
    return RegSetKeyValueW(HKEY_CURRENT_USER,key,name,REG_BINARY,&t,sizeof t)==ERROR_SUCCESS;
}
bool clearRecord(){
    auto r=RegDeleteKeyValueW(HKEY_CURRENT_USER,key,L"Pending");
    return r==ERROR_SUCCESS||r==ERROR_FILE_NOT_FOUND;
}
bool startup(){
    wchar_t value[2048];DWORD len=sizeof value;
    return !RegGetValueW(HKEY_CURRENT_USER,runKey,L"Vesper",RRF_RT_REG_SZ,nullptr,value,&len);
}
bool setStartup(bool enable){
    if(!enable)return !RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,L"Vesper");
    wchar_t path[1024];if(GetModuleFileNameW(nullptr,path,1024)>=1024)return false;
    std::wstring cmd=L"\""+std::wstring(path)+L"\" --tray";
    return !RegSetKeyValueW(HKEY_CURRENT_USER,runKey,L"Vesper",REG_SZ,cmd.c_str(),DWORD(2*(cmd.size()+1)));
}
bool conflict(){
    HANDLE h=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(h==INVALID_HANDLE_VALUE)return true;
    PROCESSENTRY32W p{};p.dwSize=sizeof p;
    bool found=!Process32FirstW(h,&p);
    if(!found)do{if(!_wcsicmp(p.szExeFile,L"lumos.exe")){found=true;break;}}while(Process32NextW(h,&p));
    CloseHandle(h);return found;
}
bool adaptive(){
    GUID* plan=nullptr;DWORD value=0;SYSTEM_POWER_STATUS ps{};
    if(!GetSystemPowerStatus(&ps)||ps.ACLineStatus==255||PowerGetActiveScheme(nullptr,&plan))return false;
    auto get=ps.ACLineStatus?PowerReadACValueIndex:PowerReadDCValueIndex;
    auto r=get(nullptr,plan,&GUID_VIDEO_SUBGROUP,&GUID_VIDEO_ADAPTIVE_DISPLAY_BRIGHTNESS,&value);
    LocalFree(plan);return !r&&value==1;
}
bool fullWindow(HWND h){
    if(!h||!IsWindowVisible(h)||IsIconic(h)||h==GetShellWindow()||h==GetDesktopWindow()||h==win)return false;
    wchar_t c[96]{};GetClassNameW(h,c,96);
    if(!wcscmp(c,L"WorkerW")||!wcscmp(c,L"Progman")||!wcscmp(c,L"Shell_TrayWnd"))return false;
    DWORD hidden=0;DwmGetWindowAttribute(h,DWMWA_CLOAKED,&hidden,sizeof hidden);
    auto ex=GetWindowLongPtrW(h,GWL_EXSTYLE);
    if(hidden||(ex&WS_EX_TRANSPARENT)||((ex&WS_EX_NOACTIVATE)&&(ex&WS_EX_TOOLWINDOW)))return false;
    auto style=GetWindowLongPtrW(h,GWL_STYLE);
    if((style&WS_CAPTION)==WS_CAPTION && !(style&WS_POPUP) && h!=GetForegroundWindow())return false;
    RECT r{};MONITORINFO mi{};mi.cbSize=sizeof mi;
    if(!GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi))return false;
    if(FAILED(DwmGetWindowAttribute(h,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof r))&&!GetWindowRect(h,&r))return false;
    auto m=mi.rcMonitor;
    return r.left<=m.left+2&&r.top<=m.top+2&&r.right>=m.right-2&&r.bottom>=m.bottom-2;
}
bool full(){
    QUERY_USER_NOTIFICATION_STATE q{};
    if(SUCCEEDED(SHQueryUserNotificationState(&q))&&(q==QUNS_RUNNING_D3D_FULL_SCREEN||q==QUNS_PRESENTATION_MODE))return true;
    bool result=false;
    EnumWindows([](HWND h,LPARAM p)->BOOL{
        if(!fullWindow(h))return TRUE;
        *reinterpret_cast<bool*>(p)=true;return FALSE;
    },(LPARAM)&result);
    return result;
}
bool desktop(){
    DWORD sid=0;
    if(!ProcessIdToSessionId(GetCurrentProcessId(),&sid)||sid!=WTSGetActiveConsoleSessionId())return false;
    HDESK d=OpenInputDesktop(0,FALSE,DESKTOP_READOBJECTS);
    if(!d)return false;
    wchar_t name[128]{};DWORD n;
    bool ok=GetUserObjectInformationW(d,UOI_NAME,name,sizeof name,&n)&&!_wcsicmp(name,L"Default");
    CloseDesktop(d);return ok;
}
Tick idleTime(Tick now){
    LASTINPUTINFO li{sizeof li,0};
    if(!GetLastInputInfo(&li))return 0;
    auto a=activity.load();
    return std::min<Tick>(DWORD(GetTickCount()-li.dwTime),now>a?now-a:0);
}
void invalidateGate(){
    ++epoch;gate.until=clockMs()+5000;activity=clockMs();SetEvent(wake);
}


DWORD WINAPI run(LPVOID){
    HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if(FAILED(hr)){failed=true;status=L"系统接口不可用，请重新启动暮序";return 1;}
    {
    Panel p;Model m;Record rec{};
    bool pending=load(L"Pending",rec),wasSafe=false,als=false,blocked=true;
    Tick nextCheck=0,nextRead=0,nextFull=0,nextPower=0,lastTick=0,quiet=0;
    bool fs=false,unstable=false;
    Tick changeWindow=0;
    int interruptions=0;
    DWORD delay=0;
    unsigned seen=0;
    for(;;){
        WaitForSingleObject(wake,delay);delay=500;
        Tick now=clockMs();
        bool quit=exiting.load();
        Settings s;Gate g;unsigned generation;
        {Lock lock;s=cfg;g=gate;generation=epoch;}
        if(quit){s.idle=s.compensate=0;if(!pending)break;}
        if(unstable&&!quit){
            status=L"多次检测到外部调光 · 已暂停，请关闭两项功能后重新启用";
            if(s.idle||s.compensate)continue;
            unstable=false;interruptions=0;
        }
        if(failed){status=L"调光已停止 · 设备或恢复记录异常，请退出后检查";if(quit)break;continue;}
        if(!s.idle&&!s.compensate&&!pending){
            status=L"待机 · 亮度由 Windows 管理";p.reset();m={};wasSafe=false;delay=3000;continue;
        }
        if(seen!=generation|| (lastTick&&now-lastTick>4000)){
            seen=generation;wasSafe=false;nextCheck=0;nextPower=0;
            if(lastTick&&now-lastTick>4000)quiet=now+5000;
        }
        lastTick=now;
        if(now>=nextCheck||quit){blocked=conflict();nextCheck=now+3000;}
        g.conflict=blocked;
        if(!g.safe(now)||now<quiet||!desktop()){
            status=blocked?L"已暂停 · 检测到 Lumos 或无法确认进程状态":L"已暂停 · 等待本地屏幕稳定";
            p.reset();wasSafe=false;if(quit)break;
            delay=1500;continue;
        }
        if(!wasSafe){
            if(!p.connect()){p.reset();status=L"未找到唯一可控的内屏 · 正在等待";delay=3000;if(quit)break;continue;}
            m={};wasSafe=true;nextRead=nextFull=0;
            if(epoch!=generation)continue;
        }
        if(now>=nextPower){als=adaptive();nextPower=now+5000;}
        if(s.idle&&now>=nextFull){fs=full();nextFull=now+600;}
        if(!s.idle)fs=false;
        Tick idle=idleTime(now);
        if(now>=nextRead||quit){
            int b=p.read();
            if(b<0){failed=true;continue;}
            if(m.last<0&&pending){
                if(rec.panel!=p.id){status=L"屏幕标识变化 · 暂停恢复";wasSafe=false;if(quit)break;continue;}
                if(rec.matches(p.id,b)){m.base=rec.base;m.last=b;m.active=now;}
                else {pending=false;clearRecord();}
            }
            if(m.last>=0&&m.last!=b){
                // External changes supersede our record. Avoid chasing a changing ALS target.
                if(pending){
                    clearRecord();pending=false;
                    if(now-changeWindow>30000){changeWindow=now;interruptions=0;}
                    if(++interruptions>=3)unstable=true;
                }
                quiet=now+1200;
                m.observe(b,now);nextRead=0;
                if(quit)break;
                continue;
            }
            m.observe(b,now);nextRead=now+(s.compensate?900:1800);
        }
        int target=m.target(s,now,idle,fs,als);
        bool dim=s.idle&&!fs&&idle>=1000ULL*s.seconds&&now-m.active>=1000ULL*s.seconds;
        status=dim?L"闲置调暗中 · 输入后恢复":fs?L"全屏保护 · 暂停闲置计时":
            s.compensate&&!als?L"自动亮度未开启 · 补偿已暂停":L"运行中 · 正在管理内屏亮度";
        delay=dim?40:400;
        if(target==m.last){
            m.motion={};
            if(pending&&m.base==m.last){clearRecord();pending=false;}
            if(quit)break;
            continue;
        }
        delay=16;
        int b=quit?target:m.motion.step(m.last,target,now,s);
        if(b==m.last)continue;
        if(epoch!=generation||(!quit&&exiting)||!desktop())continue;
        if(dim&&(idleTime(clockMs())<1000ULL*s.seconds||full())){nextFull=0;continue;}
        if(clockMs()-now>250) {nextRead=0;continue;}
        int actual=p.read();
        if(actual!=m.last){nextRead=0;if(actual<0)failed=true;continue;}
        if(!pending&&conflict()){nextCheck=0;continue;}
        if(dim&&idleTime(clockMs())<1000ULL*s.seconds)continue;
        rec={p.id,m.base,m.last,b};
        if(!save(L"Pending",rec)){failed=true;continue;}
        pending=true;
        if(epoch!=generation||(!quit&&exiting)||clockMs()-now>300)continue;
        if(!p.set(b)){failed=true;continue;}
        m.last=b;nextRead=clockMs()+300;
        if(b==m.base){
            if(epoch==generation&&p.read()==b){clearRecord();pending=false;}
            else if(quit)break;
        }
        if(quit)break;
    }
    }
    CoUninitialize();PostMessageW(win,doneMsg,0,0);return 0;
}


#include <vector>
#include <map>
#include <cwctype>
HINSTANCE inst;
HFONT fonts[8];
HICON icon;
HWND edit[5],buttons[4],apply;
HPOWERNOTIFY powerHooks[3]{};
UINT taskbar;
bool notifications=false,dirty=false;
bool toggled[3]{};
double scale=1;
int px(int n){return int(n*scale+.5);}
#include "appearance.inl"
HWND child(const wchar_t* type,const wchar_t* name,DWORD styles,int id,int x,int y,int w,int h){
    HWND c=CreateWindowExW(0,type,name,WS_CHILD|WS_VISIBLE|WS_TABSTOP|styles,px(x),px(y),px(w),px(h),win,(HMENU)(INT_PTR)id,inst,nullptr);
    SendMessageW(c,WM_SETFONT,(WPARAM)fonts[0],TRUE);return c;
}
void initUI(){
    int size[]={15,13,28,17,14,18,14,11};
    for(int i=0;i<8;i++)fonts[i]=CreateFontW(-px(size[i]),0,0,0,i>=2?600:400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,i==5?L"Segoe Fluent Icons":i==6?L"Segoe UI":L"Microsoft YaHei UI");
    const wchar_t* name[]={L"闲置调暗",L"自动亮度补偿",L"开机自启动"};
    int ys[]={132,438,589},checks[]={cfg.idle,cfg.compensate,startup()};
    for(int i=0;i<3;i++){
        toggled[i]=checks[i];
        buttons[i]=child(L"BUTTON",name[i],BS_OWNERDRAW,101+i,487,ys[i],108,32);
    }
    const wchar_t* choices[][3]={{L"60",L"600",L"3600"},{L"5%",L"10%",L"20%"},{L"慢",L"舒适",L"快"},{L"慢",L"舒适",L"快"},{L"−0.5",L"0",L"+0.5"}};
    wchar_t values[5][32];
    swprintf(values[0],32,L"%d",cfg.seconds);swprintf(values[1],32,L"%d",cfg.floor);
    swprintf(values[2],32,L"%.3f",cfg.down/1000.);swprintf(values[3],32,L"%.3f",cfg.up/1000.);
    swprintf(values[4],32,L"%.1f",cfg.bias/10.);
    for(int i=0;i<5;i++){
        int y=i==4?506:201+i*52;
        edit[i]=child(L"EDIT",values[i],ES_CENTER|ES_AUTOHSCROLL,110+i,155,y+6,93,23);
        SendMessageW(edit[i],EM_SETLIMITTEXT,12,0);
        for(int j=0;j<3;j++)child(L"BUTTON",choices[i][j],BS_OWNERDRAW,200+i*3+j,350+83*j,y,78,32);
    }
    apply=child(L"BUTTON",L"应用设置",BS_OWNERDRAW,120,480,662,134,40);
    dirty=false;
}
bool checked(int i){return toggled[i];}
void applySettings(){
    if(preview)return;
    int vals[5],factor[]={1,1,1000,1000,10};
    for(int i=0;i<5;i++){
        wchar_t v[32],*end;GetWindowTextW(edit[i],v,32);
        double d=wcstod(v,&end)*factor[i];
        if(end==v||*end||!std::isfinite(d)||fabs(d)>100000||fabs(d-round(d))>0.000001){
            MessageBoxW(win,L"请输入有效数字。秒数和亮度用整数，速度最多三位小数，补偿最多一位小数。",title,MB_ICONWARNING);SetFocus(edit[i]);return;
        }
        vals[i]=int(round(d));
    }
    Settings s{checked(0),vals[0],vals[1],vals[2],vals[3],checked(1),vals[4]};
    if(!s.valid()){MessageBoxW(win,L"等待 1–86400 秒，目标 0–100%，速度 0.001–1 %/ms，补偿 −2 至 2。",title,MB_ICONWARNING);return;}
    if(!notifications){MessageBoxW(win,L"系统电源通知不可用，未启用调光。",title,MB_ICONERROR);return;}
    if(s.compensate&&!cfg.compensate&&MessageBoxW(win,L"补偿会根据读到的亮度调整真实内屏。系统自动变化与手动调整无法完全区分。若出现反复变化，请关闭补偿。继续吗？",title,MB_YESNO|MB_DEFBUTTON2|MB_ICONINFORMATION)!=IDYES)return;
    bool was=startup();
    if(was!=checked(2)&&!setStartup(checked(2))){MessageBoxW(win,L"登录启动设置保存失败。",title,MB_ICONERROR);return;}
    if(!save(L"Options",s)){if(was!=checked(2))setStartup(was);MessageBoxW(win,L"配置保存失败。",title,MB_ICONERROR);return;}
    {Lock lock;cfg=s;}
    dirty=false;activity=clockMs();SetEvent(wake);InvalidateRect(win,nullptr,FALSE);
}
void tray(DWORD action){
    NOTIFYICONDATAW d{};d.cbSize=sizeof d;d.hWnd=win;d.uID=1;d.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;
    d.hIcon=icon;d.uCallbackMessage=trayMsg;wcscpy(d.szTip,title);
    if(!Shell_NotifyIconW(action,&d)&&action==NIM_ADD)ShowWindow(win,SW_SHOW);
}
void show(){ShowWindow(win,SW_RESTORE);SetForegroundWindow(win);}
void finish(){
    if(exiting.exchange(true))return;
    if(!worker||WaitForSingleObject(worker,0)==WAIT_OBJECT_0){DestroyWindow(win);return;}
    EnableWindow(win,FALSE);SetEvent(wake);SetTimer(win,2,3500,nullptr);
}


void gameInput(HRAWINPUT h){
    alignas(RAWINPUT) BYTE buf[8192];UINT len=sizeof buf;
    if(GetRawInputData(h,RID_INPUT,buf,&len,sizeof(RAWINPUTHEADER))==UINT(-1))return;
    auto r=(RAWINPUT*)buf;if(r->header.dwType!=RIM_TYPEHID)return;
    auto& hid=r->data.hid;auto n=hid.dwSizeHid;
    if(!n||n>4096||!hid.dwCount)return;
    static std::map<HANDLE,std::vector<BYTE>> cache;
    auto& old=cache[r->header.hDevice];
    if(old.size()!=n||memcmp(old.data(),hid.bRawData,n)){
        old.assign(hid.bRawData,hid.bRawData+n);activity=clockMs();SetEvent(wake);
    }
}
LRESULT CALLBACK windowProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(taskbar&&msg==taskbar){tray(NIM_ADD);return 0;}
    switch(msg){
    case WM_PAINT:if(fonts[0]){paint();return 0;}break;
    case WM_ERASEBKGND:return TRUE;

    case WM_DRAWITEM:return drawControl((DRAWITEMSTRUCT*)l);
    case WM_CTLCOLOREDIT:SetTextColor((HDC)w,ink);SetBkColor((HDC)w,field);return (LRESULT)inputBrush;
    case WM_SHOWWINDOW:if(!w&&banner){DeleteObject(banner);banner=nullptr;}break;
    case WM_INPUT:if(wake)gameInput((HRAWINPUT)l);break;
    case WM_POWERBROADCAST:{
        Lock lock;
        if(w==PBT_POWERSETTINGCHANGE){
            auto p=(POWERBROADCAST_SETTING*)l;
            if(p->DataLength==4){
                bool on=*reinterpret_cast<DWORD*>(p->Data)==1;
                if(p->PowerSetting==GUID_CONSOLE_DISPLAY_STATE)gate.console=on;
                if(p->PowerSetting==GUID_SESSION_DISPLAY_STATUS)gate.session=on;
                invalidateGate();
            }
        }else if(w==PBT_APMSUSPEND){gate.sleep=true;invalidateGate();}
        else if(w==PBT_APMRESUMEAUTOMATIC||w==PBT_APMRESUMESUSPEND){gate.sleep=false;invalidateGate();}
        else if(w==PBT_APMPOWERSTATUSCHANGE)invalidateGate();
        return TRUE;
    }
    case WM_DISPLAYCHANGE:{Lock lock;invalidateGate();return 0;}
    case WM_WTSSESSION_CHANGE:{
        Lock lock;
        if(w==WTS_SESSION_LOCK||w==WTS_CONSOLE_DISCONNECT||w==WTS_REMOTE_CONNECT)gate.locked=true;
        if(w==WTS_SESSION_UNLOCK||w==WTS_CONSOLE_CONNECT)gate.locked=false;
        invalidateGate();return 0;
    }
    case WM_QUERYENDSESSION:{Lock lock;gate.ending=true;invalidateGate();return TRUE;}
    case WM_ENDSESSION:{
        if(w){DestroyWindow(h);}
        else{Lock lock;gate.ending=false;invalidateGate();}
        return 0;
    }
    case WM_TIMER:
        if(w==2){DestroyWindow(h);return 0;}
        if(IsWindowVisible(h)){static const wchar_t* last=nullptr;if(last!=status.load()){last=status;InvalidateRect(h,nullptr,FALSE);}}
        return 0;
    case WM_COMMAND:{
        int id=LOWORD(w);
        if(id==120)applySettings();
        else if(id>=101&&id<=103){
            toggled[id-101]=!checked(id-101);InvalidateRect(buttons[id-101],nullptr,FALSE);dirty=true;
        }else if(id>=200&&id<215){
            SetWindowTextW(edit[(id-200)/3],presets[id-200]);dirty=true;
        }else if(id>=110&&id<=114&&HIWORD(w)==EN_CHANGE){
            dirty=true;
            for(int j=0;j<3;j++)if(auto b=GetDlgItem(win,200+(id-110)*3+j))InvalidateRect(b,nullptr,FALSE);
        }
        else if(id==400)show();
        else if(id==401)finish();
        else if(id==IDCANCEL)ShowWindow(h,SW_HIDE);
        InvalidateRect(h,nullptr,FALSE);return 0;
    }
    case trayMsg:
        if(l==WM_LBUTTONUP)show();
        if(l==WM_RBUTTONUP){
            HMENU menu=CreatePopupMenu();AppendMenuW(menu,MF_STRING,400,L"打开设置");
            AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,MF_STRING,401,L"彻底退出");
            POINT pt;GetCursorPos(&pt);SetForegroundWindow(h);
            TrackPopupMenu(menu,TPM_RIGHTBUTTON,pt.x,pt.y,0,h,nullptr);DestroyMenu(menu);PostMessageW(h,WM_NULL,0,0);
        }return 0;
    case WM_CLOSE:ShowWindow(h,SW_HIDE);return 0;
    case doneMsg:if(exiting)DestroyWindow(h);return 0;
    case WM_DESTROY:tray(NIM_DELETE);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR args,int){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    preview=!wcscmp(args,L"--preview");
    auto mutex=CreateMutexW(nullptr,FALSE,L"Local\\Vesper-v1");
    if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS){
        if(auto h=FindWindowW(cls,nullptr))PostMessageW(h,WM_COMMAND,400,0);
        return 0;
    }
    inst=instance;wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(!wake)return 1;
    Settings s;if(load(L"Options",s)&&s.valid())cfg=s;
    WNDCLASSW wc{};wc.lpfnWndProc=windowProc;wc.hInstance=instance;wc.lpszClassName=cls;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=icon=LoadIconW(instance,MAKEINTRESOURCEW(1));
    if(!RegisterClassW(&wc))return 2;
    RECT work;SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    scale=std::min({GetDpiForSystem()/96.,(work.bottom-work.top-64)/732.,(work.right-work.left-24)/640.});
    DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
    RECT rect{0,0,px(640),px(728)};AdjustWindowRectExForDpi(&rect,style,FALSE,0,GetDpiForSystem());
    int width=rect.right-rect.left,height=rect.bottom-rect.top;
    win=CreateWindowExW(0,cls,title,style,(work.left+work.right-width)/2,(work.top+work.bottom-height)/2,width,height,nullptr,nullptr,instance,nullptr);
    if(!win)return 3;
    BOOL dark=TRUE;DwmSetWindowAttribute(win,20,&dark,sizeof dark);
    COLORREF caption=RGB(25,26,42);DwmSetWindowAttribute(win,35,&caption,sizeof caption);
    inputBrush=CreateSolidBrush(field);
    initUI();taskbar=RegisterWindowMessageW(L"TaskbarCreated");
    powerHooks[0]=RegisterPowerSettingNotification(win,&GUID_CONSOLE_DISPLAY_STATE,0);
    powerHooks[1]=RegisterPowerSettingNotification(win,&GUID_SESSION_DISPLAY_STATUS,0);
    powerHooks[2]=RegisterPowerSettingNotification(win,&GUID_ACDC_POWER_SOURCE,0);
    RAWINPUTDEVICE hid[]={{1,4,RIDEV_INPUTSINK,win},{1,5,RIDEV_INPUTSINK,win},{1,8,RIDEV_INPUTSINK,win}};
    notifications=powerHooks[0]&&powerHooks[1]&&WTSRegisterSessionNotification(win,NOTIFY_FOR_THIS_SESSION)&&RegisterRawInputDevices(hid,3,sizeof *hid);
    if(notifications&&!preview)worker=CreateThread(nullptr,0,run,nullptr,0,nullptr);
    if(!worker&&!preview)status=L"无法注册系统通知或启动后台 · 调光已停用";
    if(preview)EnableWindow(apply,FALSE);
    tray(NIM_ADD);SetTimer(win,1,1000,nullptr);
    if(wcscmp(args,L"--tray"))ShowWindow(win,SW_SHOW);
    MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){
        if(!IsDialogMessageW(win,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    ExitProcess(0);
}
