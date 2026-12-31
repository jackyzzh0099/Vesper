namespace updates {
UpdateProcess helper;
UpdateInfo ready;
enum class Task {idle,check,install,restart};
Task task=Task::idle;
Tick nextCheck=0;
bool manual=false;
std::wstring hint=L"v" VESPER_VERSION;
bool installing(){return task==Task::install||task==Task::restart;}
void refresh(){
    auto button=GetDlgItem(win,122);
    const wchar_t* text=installing()?L"正在准备更新":task==Task::check?L"正在检查…":
        ready.tag.empty()?L"检查更新":L"立即重启更新";
    SetWindowTextW(button,text);
    InvalidateRect(button,nullptr,FALSE);
    InvalidateRect(win,nullptr,FALSE);
}
void check(bool requested){
    if(preview||exiting||installing())return;
    if(task==Task::check){manual|=requested;return;}
    if(!ready.tag.empty())return;
    nextCheck=clockMs()+3600000;
    manual=requested;
    if(helper.start())task=Task::check;
    else hint=L"无法启动更新检查";
    refresh();
}
void install(bool restart){
    if(preview||exiting||installing())return;
    if(ready.tag.empty()){if(!restart)finish();return;}
    if(restart&&dirty){
        MessageBoxW(win,L"请先应用尚未保存的设置，再重启更新。",title,MB_ICONINFORMATION);return;
    }
    if(!helper.start(ready,restart)){
        if(!restart){finish();return;}
        hint=L"无法启动更新";refresh();return;
    }
    task=restart?Task::restart:Task::install;
    EnableWindow(win,FALSE);
    refresh();
}
void tick(){
    if(preview||exiting||gate.ending)return;
    if(task==Task::idle){
        if(ready.tag.empty()&&clockMs()>=nextCheck)check(false);
        return;
    }
    auto line=helper.poll();
    if(line.empty())return;
    bool apply=installing(),restart=task==Task::restart;
    bool approved=apply&&line=="STAGED"&&helper.approve();
    helper.close();task=Task::idle;
    if(apply){
        if(approved||!restart){finish();return;}
        EnableWindow(win,TRUE);ready={};hint=L"更新准备失败";refresh();
        MessageBoxW(win,L"未替换当前版本。请检查目录写入权限，重新检查更新。",title,MB_ICONWARNING);
        return;
    }
    if(line=="CURRENT"){
        nextCheck=clockMs()+86400000;
        hint=L"v" VESPER_VERSION L" · 已是最新";
    }else if(ready.parse(line)){
        hint=ready.tag+L" · 已下载";
        if(!IsWindowVisible(win)){
            NOTIFYICONDATAW note{};note.cbSize=sizeof note;note.hWnd=win;note.uID=1;
            note.uFlags=NIF_INFO;note.dwInfoFlags=NIIF_INFO|NIIF_RESPECT_QUIET_TIME;
            wcscpy(note.szInfoTitle,L"暮序更新已就绪");
            swprintf(note.szInfo,256,L"%ls 将在彻底退出时安装。打开设置可立即重启更新。",ready.tag.c_str());
            Shell_NotifyIconW(NIM_MODIFY,&note);
        }
    }else{
        nextCheck=clockMs()+3600000;
        hint=manual?(line=="LIMIT"?L"GitHub 暂不可用，稍后重试":L"检查失败 · 请重试"):L"v" VESPER_VERSION;
    }
    refresh();
}
}
