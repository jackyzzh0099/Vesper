// Settings page, global keys, tray actions and non-activating display.
bool advanced=false;
bool flags[6]{};
HWND chords[2]{},luxInputs[2]{},pageButton,osd;
unsigned registered[2]{};
std::wstring notice;
NoticeFade fade;
const wchar_t* flagTitle[]={L"显示操作提示",L"可见视频播放保护",L"全屏应用保护",L"全屏音乐保护",L"HDMI 外接显示器保护",L"环境光跟随"};
void tray(DWORD action);
void unbind(){
    for(int i=0;i<2;i++)if(registered[i]){
        UnregisterHotKey(win,11+i);registered[i]=0;
    }
}
bool bindKeys(const Options& v){
    unbind();bool ok=true;
    for(int i=0;i<2;i++){
        unsigned c=i?v.pause:v.low;
        if(!c)continue;
        UINT mods=MOD_NOREPEAT;
        if(c&0x100)mods|=MOD_SHIFT;
        if(c&0x200)mods|=MOD_CONTROL;
        if(c&0x400)mods|=MOD_ALT;
        if(RegisterHotKey(win,11+i,mods,c&255))registered[i]=c;
        else ok=false;
    }
    return ok;
}
void fillExtra(const Options& v){
    bool values[]={bool(v.osd),bool(v.video),bool(v.fullscreen),bool(v.music),bool(v.hdmi),bool(v.follow)};
    for(int i=0;i<6;i++)flags[i]=values[i];
    SendMessageW(chords[0],HKM_SETHOTKEY,v.low,0);
    SendMessageW(chords[1],HKM_SETHOTKEY,v.pause,0);
    SetWindowTextW(luxInputs[0],std::to_wstring(v.percent).c_str());
    SetWindowTextW(luxInputs[1],std::to_wstring(v.interval).c_str());
}
void page(bool next){
    advanced=next;
    for(HWND h=GetWindow(win,GW_CHILD);h;h=GetWindow(h,GW_HWNDNEXT)){
        int id=GetDlgCtrlID(h);
        if(id>=120&&id<=122)continue;
        ShowWindow(h,((id>=300)==advanced)?SW_SHOWNA:SW_HIDE);
    }
    SetWindowTextW(pageButton,advanced?L"返回基础设置":L"快捷键与场景");
    RedrawWindow(win,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE|RDW_UPDATENOW);
}
LRESULT CALLBACK chordProc(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(msg==WM_SETFOCUS&&worker)unbind();
    if(msg==WM_KILLFOCUS&&worker&&!exiting)bindKeys(options);
    if(msg==WM_ERASEBKGND)return TRUE;
    if(msg==WM_PAINT||msg==WM_PRINTCLIENT){
        PAINTSTRUCT ps{};auto dc=msg==WM_PRINTCLIENT?(HDC)w:BeginPaint(h,&ps);
        RECT r{};GetClientRect(h,&r);auto brush=CreateSolidBrush(surface);FillRect(dc,&r,brush);DeleteObject(brush);
        box(dc,0,0,246,32,10,field,GetFocus()==h?accent:line);
        auto code=SendMessageW(h,HKM_GETHOTKEY,0,0);
        std::wstring keyName;
        if(code&0x200)keyName+=L"Ctrl  +  ";
        if(code&0x400)keyName+=L"Alt  +  ";
        if(code&0x100)keyName+=L"Shift  +  ";
        if(code&255){
            wchar_t key[64]{};
            LONG scan=MapVirtualKeyW(code&255,MAPVK_VK_TO_VSC)<<16;
            if(code&0x800)scan|=1<<24;
            if(GetKeyNameTextW(scan,key,64))keyName+=key;
            else keyName+=std::to_wstring(code&255);
        }
        label(dc,0,0,246,keyName.empty()?(GetFocus()==h?L"请按组合键":L"未绑定"):keyName.c_str(),4,code?accent:sub,DT_CENTER);
        if(msg==WM_PAINT)EndPaint(h,&ps);
        return 0;
    }
    auto result=DefSubclassProc(h,msg,w,l);
    if(msg==WM_SETFOCUS)HideCaret(h);
    if(msg==WM_SETFOCUS||msg==WM_KILLFOCUS||msg==WM_KEYUP||msg==WM_KEYDOWN||
       msg==WM_SYSKEYUP||msg==WM_SYSKEYDOWN||msg==HKM_SETHOTKEY)InvalidateRect(h,nullptr,FALSE);
    return result;
}
void initExtra(){
    pageButton=child(L"BUTTON",L"快捷键与场景",BS_OWNERDRAW,121,348,662,124,40);
    for(int i=0;i<2;i++){
        chords[i]=child(HOTKEY_CLASSW,L"",0,310+i,347,162+i*39,246,32);
        SetWindowLongPtrW(chords[i],GWL_EXSTYLE,GetWindowLongPtrW(chords[i],GWL_EXSTYLE)&~WS_EX_CLIENTEDGE);
        SetWindowPos(chords[i],nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOMOVE|SWP_NOZORDER);
        SetWindowSubclass(chords[i],chordProc,1,0);
        luxInputs[i]=child(L"EDIT",L"",ES_CENTER|ES_NUMBER,312+i,155+284*i,388,87,22);
        SendMessageW(luxInputs[i],EM_SETLIMITTEXT,5,0);
    }
    for(int i=0;i<6;i++){
        int y=i==0?240:i==5?302:486+(i-1)*39;
        child(L"BUTTON",flagTitle[i],BS_OWNERDRAW,300+i,487,y,108,32);
    }
    fillExtra(options);page(false);
}
bool readExtra(Options& v){
    unsigned keys[2]{};
    for(int i=0;i<2;i++)keys[i]=unsigned(SendMessageW(chords[i],HKM_GETHOTKEY,0,0))&0x7ff;
    v={keys[0],keys[1],flags[0],flags[1],flags[2],flags[3],flags[4],flags[5],
       int(GetDlgItemInt(win,312,nullptr,FALSE)),int(GetDlgItemInt(win,313,nullptr,FALSE))};
    if(!v.valid()){
        page(true);
        MessageBoxW(win,L"快捷键不能重复。请使用 Ctrl 或 Alt 组合键，也可单独使用功能键。光照阈值 1–100%，间隔 100–10000 毫秒。",title,MB_ICONWARNING);
        return false;
    }
    return true;
}
void paintExtra(HDC dc){
    box(dc,24,114,592,165,26,surface,line);
    label(dc,46,123,160,L"全局快捷键",3);
    label(dc,207,123,386,L"点击输入框按新组合键，按退格键取消绑定",1,sub,DT_RIGHT);
    label(dc,46,162,260,L"强制调暗 / 恢复亮度");
    label(dc,46,201,260,L"锁定亮度 / 解锁并测光");
    label(dc,46,240,350,flagTitle[0]);
    box(dc,24,291,592,143,26,surface,line);
    label(dc,46,302,300,flagTitle[5],3);
    label(dc,46,335,550,L"Windows 自适应亮度开启时，连续两次达到阈值才响应。恢复时立即取样。",1,sub);
    label(dc,46,382,108,L"变化阈值");
    label(dc,330,382,108,L"检测间隔");
    for(int i=0;i<2;i++)box(dc,150+284*i,381,97,34,12,field,line);
    label(dc,258,382,56,L"%",1,sub);label(dc,542,382,58,L"毫秒",1,sub);
    box(dc,24,446,592,198,26,surface,line);
    label(dc,46,453,420,L"暂停闲置调暗的场景",3);
    for(int i=1;i<=4;i++)label(dc,46,486+39*(i-1),400,flagTitle[i]);
}
LRESULT CALLBACK osdProc(HWND h,UINT msg,WPARAM,LPARAM);
void hideNotice(){
    if(!osd)return;
    KillTimer(osd,1);
    ShowWindow(osd,SW_HIDE);
    fade={};
}
void toast(const std::wstring& text,Tick lifetime=2000){
    if(!options.osd||preview||exiting||!desktop())return;
    if(!osd){
        WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=osdProc;wc.lpszClassName=L"Vesper.Overlay";
        RegisterClassW(&wc);
        osd=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_TRANSPARENT,
            wc.lpszClassName,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,inst,nullptr);
        if(!osd)return;
        SetWindowRgn(osd,CreateRoundRectRgn(0,0,px(300)+1,px(55)+1,px(8),px(8)),FALSE);
    }
    notice=text;
    bool visible=IsWindowVisible(osd);
    fade.show(clockMs(),lifetime,visible);
    if(!visible){
        MONITORINFO mi{};mi.cbSize=sizeof mi;
        POINT point{};GetCursorPos(&point);
        if(!GetMonitorInfoW(MonitorFromPoint(point,MONITOR_DEFAULTTOPRIMARY),&mi))return;
        auto r=mi.rcMonitor;
        SetLayeredWindowAttributes(osd,0,0,LWA_ALPHA);
        SetWindowPos(osd,HWND_TOPMOST,(r.left+r.right-px(300))/2,r.top+(r.bottom-r.top)*68/100-px(27),
                     px(300),px(55),SWP_NOACTIVATE|SWP_SHOWWINDOW);
    }
    RedrawWindow(osd,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_NOERASE);
    SetTimer(osd,1,16,nullptr);
}
LRESULT CALLBACK osdProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_NCHITTEST)return HTTRANSPARENT;
    if(msg==WM_ERASEBKGND)return TRUE;
    if(msg==WM_TIMER){
        auto now=clockMs();
        int previous=fade.alpha;
        if(!fade.advance(now)){hideNotice();return 0;}
        if(previous!=fade.alpha)SetLayeredWindowAttributes(h,0,BYTE(fade.alpha),LWA_ALPHA);
        // Sleep through the static part of the message.
        SetTimer(h,1,fade.alpha==NoticeFade::peak&&fade.until>now+180?UINT(fade.until-now-180):16,nullptr);
        return 0;
    }
    if(msg==WM_PAINT){
        PAINTSTRUCT p;auto dest=BeginPaint(h,&p);
        auto dc=CreateCompatibleDC(dest);
        auto bitmap=CreateCompatibleBitmap(dest,px(300),px(55));
        auto old=SelectObject(dc,bitmap);
        box(dc,0,0,300,55,8,RGB(19,19,23),RGB(107,107,119));
        box(dc,17,17,3,21,0,accent,accent);
        label(dc,30,11,248,notice.c_str(),3,RGB(255,255,255),DT_CENTER);
        BitBlt(dest,0,0,px(300),px(55),dc,0,0,SRCCOPY);
        SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
        EndPaint(h,&p);return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}
void changeMode(Action action){
    if(preview||exiting||!worker)return;
    auto now=clockMs();
    {Lock lock;control.change(action,now);}
    activity=now;SetEvent(wake);tray(NIM_MODIFY);
    // Allow for a full-range fade plus sensor and readback time. A confirmed
    // result replaces this message in place and starts its own two-second hold.
    Tick timeout=4500+100000/std::min(cfg.down,cfg.up);
    toast(control.mode==Mode::locked?L"正在锁定亮度":control.mode==Mode::low?L"正在调暗":L"正在重新检测环境光",timeout);
}
void confirmed(int value){
    std::wstring text;
    if(control.mode==Mode::locked){
        text=L"亮度已锁定  "+std::to_wstring(value)+L"%";
        if(control.until)text+=control.until>clockMs()+3600000?L"  ·  3h":L"  ·  1h";
    }else{
        text=control.mode==Mode::low?L"已强制调暗":(control.fromLow||control.recheck)?L"已恢复亮度":L"已解锁并恢复亮度";
        if(value>=0)text+=L"    "+std::to_wstring(value)+L"%";
    }
    toast(text);
}
