#include "main.cpp"
#include <cassert>

void verifyScenes(){
    using namespace scenes;
    Options o;
    App browser{L"chrome.exe",L""},player{L"vlc.exe",L""},music{L"cloudmusic.exe",L""},game{L"game.exe",L""};
    auto see=[&](const App& a,Evidence e,bool shown=true,bool full=false){return classify(a,e,shown,full,o);};
    auto video=evidence(player,10,{},{{L"VLC.exe",4,2}});
    auto stopped=evidence(player,10,{10},{{L"VLC.exe",5,2}});
    auto song=evidence(player,10,{},{{L"VLC.exe",4,1}});
    auto page=evidence(browser,11,{11},{{L"Chrome",4,1}});
    assert(see(player,video)==Scene::video);
    assert(see(player,video,false,true)==Scene::normal);
    assert(see(player,stopped,true,true)==Scene::normal);
    assert(see(player,song)==Scene::normal);
    assert(see(player,song,true,true)==Scene::music);
    assert(see(browser,page)==Scene::video);
    assert(see(browser,page,false)==Scene::normal);
    assert(see(browser,{},true,true)==Scene::normal);
    assert(see(browser,evidence(browser,11,{11},{}))==Scene::video);
    assert(see(browser,evidence(browser,11,{},{{L"chrome",4,1}}))==Scene::normal);
    assert(see(browser,evidence(browser,11,{11},{{L"chrome",5,1}}),true,true)==Scene::normal);
    assert(see(game,{},true,true)==Scene::immersive);
    assert(see(music,{},true,true)==Scene::music);
    assert(see(music,{})==Scene::normal);
    o.video=0;o.music=0;o.fullscreen=0;
    assert(see(player,video,true,true)==Scene::normal&&see(music,{},true,true)==Scene::normal&&see(game,{},true,true)==Scene::normal);
    Region r;RECT a{-1000,0,0,500};
    r.add(a,RGN_OR);assert(r.enough(a,false));
    r.add({-1000,0,-500,500},RGN_DIFF);
    assert(r.enough(a,false)&&!r.enough({-1000,0,-500,500},false));
    r.add({-500,0,-150,500},RGN_DIFF);
    assert(!r.enough(a,false)&&r.enough({-140,0,-20,80},true));
    r.add(a,RGN_DIFF);assert(!r.enough(a,false));
    puts("PASS: video/audio/playback/paused, uncovered/partial/occluded/PiP, negative monitor, independent switches");
}
void verifyControls(){
    NoticeFade f;
    f.show(0,6000,false);
    assert(f.advance(50)&&f.alpha>0&&f.alpha<NoticeFade::peak);
    int last=f.alpha;
    f.show(55,2000,true);
    assert(f.alpha==last&&f.advance(105)&&f.alpha==NoticeFade::peak);
    for(int i=0;i<100;i++){
        Tick t=200+i*30;
        f.show(t,2000,true);
        assert(f.advance(t)&&f.alpha==NoticeFade::peak);
    }
    assert(f.advance(f.until-90)&&f.alpha>0&&f.alpha<NoticeFade::peak);
    last=f.alpha;
    Tick reverse=f.until-90;
    f.show(reverse,2000,true);
    assert(f.advance(reverse)&&f.alpha==last);
    assert(f.advance(reverse+100)&&f.alpha==NoticeFade::peak);
    assert(!f.advance(f.until)&&f.alpha==0);
    LevelConfirmation stable;
    Motion motion{73,5,0,1300};
    for(Tick t=100;t<1300;t+=10)assert(!stable.observe(5,t,motion));
    assert(stable.observe(5,1300,motion));
    assert(!stable.observe(6,1310,motion));
    assert(!stable.observe(5,1320,motion));
    assert(!stable.observe(5,2500,motion)); // a timer gap is not five samples
    puts("PASS: continuous OSD opacity on replacement and reversal, confirmation waits for motion and samples");
    Options v;assert(v.valid());v.low=v.pause;assert(!v.valid());
    v.low=0;v.pause=0;assert(v.valid());
    v.percent=0;assert(!v.valid());v.percent=100;v.interval=100;assert(v.valid());
    v.interval=10001;assert(!v.valid());v.interval=10000;assert(v.valid());
    assert(!Options::chord('L')&&Options::chord(0x355)&&Options::chord(0x24a));
    Control c;c.change(Action::hour,20);assert(!c.expired(3600019)&&c.expired(3600020));
    c.change(Action::threeHours,50);assert(!c.expired(10800049)&&c.expired(10800050));
    c.change(Action::toggle,51);assert(c.mode==Mode::automatic&&!c.until);
    Ambient x;
    x.accept(100,25,false);x.accept(124,25,false);x.accept(123,25,false);
    assert(x.accepted==100);x.accept(125,25,false);assert(x.accepted==100);
    x.accept(70,25,false);assert(x.accepted==100);x.accept(74,25,false);assert(x.accepted==74);
    x.accept(100,25,true);assert(x.level(73)==73);
    x.accept(210,25,true);assert(x.level(73)==85);
    x.accept(-1,25,true);x.accept(NAN,25,true);assert(x.level(73)==85);
    for(int i=0;i<10000;i++){
        x.accept(float(i%1300),1+i%100,i%3==0);
        int b=x.level(i%101);assert(b>=0&&b<=100);
    }
    puts("PASS: hotkey validation, timed locks, ambient hysteresis, sensor bounds");
}
// Create only our own off-screen settings window. No real hotkeys, tray or panel.
void verifyPage(){
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 preview=true;inst=GetModuleHandleW(nullptr);scale=1;
 WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=windowProc;wc.lpszClassName=L"Vesper.UITest";RegisterClassW(&wc);
 win=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,L"test",WS_POPUP|WS_CLIPCHILDREN,-9000,-9000,640,728,0,0,inst,0);assert(win);
 INITCOMMONCONTROLSEX ic{sizeof ic,ICC_HOTKEY_CLASS};InitCommonControlsEx(&ic);
 inputBrush=CreateSolidBrush(field);initUI();
 assert(chords[0]&&chords[1]&&luxInputs[1]);
 ShowWindow(win,SW_SHOWNA);UpdateWindow(win);
 assert(IsWindowVisible(edit[0])&&!IsWindowVisible(chords[0])&&IsWindowVisible(GetDlgItem(win,122)));

 SendMessageW(win,WM_COMMAND,121,0);UpdateWindow(win);
 assert(!IsWindowVisible(edit[0])&&IsWindowVisible(chords[1])&&IsWindowVisible(GetDlgItem(win,122)));
 SendMessageW(win,WM_COMMAND,122,0);assert(!updates::helper.process);

 assert(SendMessageW(chords[0],HKM_GETHOTKEY,0,0)==0x34c);
 Options o;assert(readExtra(o));assert(o.low==0x34c&&o.pause==0x355&&o.percent==25&&o.interval==1000);
 SendMessageW(chords[1],HKM_SETHOTKEY,0x24b,0);SetWindowTextW(luxInputs[0],L"9");
 SendMessageW(win,WM_COMMAND,304,0);assert(readExtra(o)&&!o.hdmi&&o.percent==9&&o.pause==0x24b);
 SendMessageW(win,WM_CLOSE,0,0);assert(!IsWindowVisible(win));
 puts("PASS: UI pages, custom keys, defaults, threshold, protection toggle, close to tray");
}
struct PlanTest {
    GUID current{1,0,0,{}};
    DWORD settings[2][4]{{1,0,180,75},{0,1,60,0}};
    int refuse=-1,applied=0;
    bool recorded=false,denySave=false,denyApply=false;
    LockSnapshot snapshot{};
    bool loadSnapshot(LockSnapshot& s){s=snapshot;return recorded;}
    bool saveSnapshot(const LockSnapshot& s){
        if(denySave)return false;
        snapshot=s;return recorded=true;
    }
    bool clearSnapshot(){recorded=false;return true;}
    bool active(GUID& id){id=current;return true;}
    bool read(GUID& id,int i,DWORD& v){v=settings[id.Data1-1][i];return true;}
    bool write(GUID& id,int i,DWORD v){
        assert(recorded&&snapshot.plan==id);
        if(i==refuse)return false;
        settings[id.Data1-1][i]=v;return true;
    }
    bool apply(GUID& id){assert(current==id);applied++;return !denyApply;}
};
void verifyLock(){
    PlanGuard<PlanTest> guard{};
    auto& io=guard.io;
    PlanTest original;
    auto restored=[&]{return !memcmp(io.settings,original.settings,sizeof io.settings);};
    io.denySave=true;
    assert(!guard.hold()&&restored()&&!io.recorded);
    io.denySave=false;io.refuse=2;
    assert(!guard.hold()&&restored()&&!io.recorded);
    io.refuse=-1;io.denyApply=true;
    assert(!guard.hold()&&restored()&&io.recorded);
    io.denyApply=false;
    assert(guard.release()&&!io.recorded);
    assert(guard.hold()&&io.recorded);
    for(auto v:io.settings[0])assert(v==0);
    int applied=io.applied;
    assert(guard.hold()&&io.applied==applied);
    io.current.Data1=2;
    assert(guard.hold()&&io.applied==applied+1);
    assert(!memcmp(io.settings[0],original.settings[0],sizeof io.settings[0]));
    for(auto v:io.settings[1])assert(v==0);
    io.refuse=1;assert(!guard.release()&&io.recorded);
    io.refuse=-1;
    PlanGuard<PlanTest> restarted{io};
    assert(restarted.recover()&&!restarted.io.recorded);
    assert(!memcmp(restarted.io.settings,original.settings,sizeof io.settings));
    assert(guard.release()&&restored());
    assert(guard.hold());io.settings[1][2]=30;
    assert(guard.release()&&io.settings[1][2]==30);
    puts("PASS: lock AC/DC, scheme change, write/apply rollback, restart recovery, external edit");
}
int main(){
    verifyLock();
    WTSINFOEXW info{};info.Level=1;
    auto& state=info.Data.WTSInfoExLevel1;state.SessionId=4;state.SessionState=WTSActive;
    state.SessionFlags=WTS_SESSIONSTATE_LOCK;
    assert(!sessionReady(&info,sizeof info,4));
    state.SessionFlags=WTS_SESSIONSTATE_UNLOCK;
    assert(sessionReady(&info,sizeof info,4));
    assert(!sessionReady(&info,sizeof info,3));
    assert(!sessionReady(&info,sizeof info-1,4)&&!sessionReady(nullptr,0,4));
    state.SessionState=WTSDisconnected;
    assert(!sessionReady(&info,sizeof info,4));
    puts("PASS: startup under lock, unlocked, disconnected, malformed, other session");
    verifyScenes();verifyControls();
    wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    assert(wake);
    gate={true,true,false,false,false,false,0};
    activity=123;
    auto notify=[](GUID id,BYTE value){
        POWERBROADCAST_SETTING p{id,sizeof(DWORD),{value}};
        windowProc(nullptr,WM_POWERBROADCAST,PBT_POWERSETTINGCHANGE,(LPARAM)&p);
    };
    for(int i=0;i<11;++i){
        windowProc(nullptr,WM_POWERBROADCAST,PBT_APMPOWERSTATUSCHANGE,0);
        assert(powerChanged.exchange(false));
        notify(GUID_ACDC_POWER_SOURCE,i%2);
        assert(powerChanged.exchange(false));
        notify(GUID_CONSOLE_DISPLAY_STATE,1);
        notify(GUID_SESSION_DISPLAY_STATUS,1);
        assert(epoch==0&&activity==123&&gate.safe(0));
    }
    notify(GUID_CONSOLE_DISPLAY_STATE,0);
    assert(epoch==1&&!gate.console&&!gate.safe(UINT64_MAX));
    notify(GUID_CONSOLE_DISPLAY_STATE,1);
    assert(epoch==2&&gate.console&&gate.until>0&&!gate.safe(gate.until-1));
    notify(GUID_SESSION_DISPLAY_STATUS,2);
    assert(epoch==3&&!gate.session);
    notify(GUID_SESSION_DISPLAY_STATUS,1);
    assert(epoch==4&&gate.session);
    windowProc(nullptr,WM_POWERBROADCAST,PBT_APMSUSPEND,0);
    assert(epoch==5&&gate.sleep);
    windowProc(nullptr,WM_POWERBROADCAST,PBT_APMRESUMEAUTOMATIC,0);
    assert(epoch==6&&!gate.sleep&&gate.safe(gate.until));
    CloseHandle(wake);
    verifyPage();
    puts("PASS: power reports preserve idle, display and sleep transitions still protected");
}
