#pragma once
#include "winrt.hpp"
#include <appmodel.h>
#include <pdh.h>
#include <uiautomationclient.h>
#include <pdhmsg.h>
#include <map>
#include <set>
#include <cwctype>

namespace scenes {
// The GPU process of a browser is usually a child of its window process.
// Correlate hardware video decode only, never generic GPU or sound activity.
struct Decoder {
    PDH_HQUERY query=nullptr;PDH_HCOUNTER counter=nullptr;
    Tick next=0;
    std::map<DWORD,Tick> recent;
    ~Decoder(){if(query)PdhCloseQuery(query);}
    std::set<DWORD> sample(Tick now){
        if(!query&&now>=next){
            next=now+30000;
            if(PdhOpenQueryW(nullptr,0,&query)==ERROR_SUCCESS&&
               PdhAddEnglishCounterW(query,L"\\GPU Engine(*)\\Utilization Percentage",0,&counter)!=ERROR_SUCCESS){
                PdhCloseQuery(query);query=nullptr;
            }
        }
        std::set<DWORD> active;
        if(query&&PdhCollectQueryData(query)==ERROR_SUCCESS){
            DWORD bytes=0,n=0;
            if(PdhGetFormattedCounterArrayW(counter,PDH_FMT_DOUBLE,&bytes,&n,nullptr)==PDH_STATUS(PDH_MORE_DATA)&&bytes<=16777216){
                std::vector<BYTE> buf(bytes);
                auto items=(PDH_FMT_COUNTERVALUE_ITEM_W*)buf.data();
                if(PdhGetFormattedCounterArrayW(counter,PDH_FMT_DOUBLE,&bytes,&n,items)==ERROR_SUCCESS){
                    for(DWORD i=0;i<n;i++){
                        auto name=items[i].szName;
                        const auto& v=items[i].FmtValue;
                        if(!name||v.CStatus>1||v.doubleValue<=0.001||!wcsstr(name,L"engtype_VideoDecode"))continue;
                        if(auto pid=wcsstr(name,L"pid_"))active.insert(wcstoul(pid+4,nullptr,10));
                    }
                }
            }
        }
        if(!active.empty()){
            HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
            if(snap!=INVALID_HANDLE_VALUE){
                PROCESSENTRY32W proc{};proc.dwSize=sizeof proc;
                std::map<DWORD,DWORD> parents;
                if(Process32FirstW(snap,&proc))do{parents[proc.th32ProcessID]=proc.th32ParentProcessID;}while(Process32NextW(snap,&proc));
                CloseHandle(snap);
                for(auto id:active)if(parents.contains(id))recent[parents[id]]=now;
            }
            for(auto id:active)recent[id]=now;
        }
        active.clear();
        std::erase_if(recent,[now](auto& v){return now-v.second>1150;});
        for(auto& [id,t]:recent)active.insert(id);
        return active;
    }
};
inline bool hdmi(){
    UINT n=0,m=0;
    for(int i=0;i<3;i++){
        if(GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS,&n,&m)!=ERROR_SUCCESS)return false;
        std::vector<DISPLAYCONFIG_PATH_INFO> paths(n);
        std::vector<DISPLAYCONFIG_MODE_INFO> modes(m);
        LONG r=QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&n,paths.data(),&m,modes.data(),nullptr);
        if(r==ERROR_INSUFFICIENT_BUFFER)continue;
        if(r!=ERROR_SUCCESS)return false;
        for(UINT j=0;j<n;j++)if(paths[j].targetInfo.outputTechnology==DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HDMI)return true;
        break;
    }
    return false;
}
inline std::wstring lower(std::wstring a){
    for(auto& c:a)c=towlower(c);
    return a;
}
struct App {
    std::wstring exe,id;
    bool browser()const{
        return exe==L"chrome.exe"||exe==L"msedge.exe"||exe==L"firefox.exe"||
               exe==L"brave.exe"||exe==L"vivaldi.exe"||exe==L"opera.exe"||exe==L"arc.exe";
    }
    bool player()const{
        return exe==L"mpv.exe"||exe==L"vlc.exe"||exe==L"potplayermini64.exe"||
               exe==L"potplayermini.exe"||exe==L"wmplayer.exe"||exe==L"microsoft.media.player.exe"||
               exe==L"mpc-hc64.exe"||exe==L"mpc-be64.exe"||exe==L"mpvnet.exe";
    }
    bool music()const{
        return exe==L"cloudmusic.exe"||exe==L"qqmusic.exe"||exe==L"spotify.exe"||exe==L"applemusic.exe"||exe==L"kugou.exe";
    }
    bool matches(const std::wstring& a)const{
        if(!id.empty()&&id==a)return true;
        if(exe.empty())return false;
        if(exe==a||a.ends_with(L"\\"+exe))return true;
        if(exe==L"chrome.exe")return a.starts_with(L"chrome");
        if(exe==L"msedge.exe")return a.starts_with(L"msedge")||a.starts_with(L"microsoft.microsoftedge");
        if(exe==L"firefox.exe")return a.starts_with(L"mozilla.firefox")||a.starts_with(L"firefox");
        return exe.size()>4&&a==exe.substr(0,exe.size()-4);
    }
};
inline App identify(DWORD pid){
    App app;auto p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!p)return app;
    wchar_t buf[1024];DWORD len=1024;
    if(QueryFullProcessImageNameW(p,0,buf,&len)){
        auto s=wcsrchr(buf,L'\\');app.exe=lower(s?s+1:buf);
    }
    UINT32 cap=1024;
    if(!GetApplicationUserModelId(p,&cap,buf))app.id=lower(buf);
    CloseHandle(p);return app;
}
struct Evidence {
    bool playing=false,paused=false,audio=false,decode=false,stream=false,element=false;
    bool video(const App& app)const{
        if(playing)return true;
        if((paused&&!stream)||audio)return false;
        return (decode&&(app.player()||app.browser()||stream))||(stream&&element);
    }
};
inline Evidence evidence(const App& app,DWORD pid,const std::set<DWORD>& active,const std::vector<rt::State>& states){
    Evidence e;
    e.decode=active.contains(pid);
    for(auto& s:states)if(app.matches(lower(s.app))){
        if(s.status==4){
            e.stream=true;
            if(s.type==2)e.playing=true;
            else if(s.type==1&&!app.browser())e.audio=true;
        }else if(s.status==2||s.status==3||s.status==5)e.paused=true;
    }
    return e;
}
inline bool visible(HWND h,RECT& r){
    if(!IsWindowVisible(h)||IsIconic(h))return false;
    DWORD hidden=0;
    if(SUCCEEDED(DwmGetWindowAttribute(h,DWMWA_CLOAKED,&hidden,sizeof hidden))&&hidden)return false;
    if(FAILED(DwmGetWindowAttribute(h,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof r))&&!GetWindowRect(h,&r))return false;
    return !IsRectEmpty(&r);
}
struct Region {
    HRGN h=CreateRectRgn(0,0,0,0);
    ~Region(){DeleteObject(h);}
    void add(const RECT& r,int op){
        auto clip=CreateRectRgnIndirect(&r);
        if(clip){CombineRgn(h,h,clip,op);DeleteObject(clip);}
    }
    bool enough(RECT r,bool pip)const{
        auto clip=CreateRectRgnIndirect(&r);
        if(!clip)return false;
        CombineRgn(clip,clip,h,RGN_AND);
        DWORD bytes=GetRegionData(clip,0,nullptr);
        std::vector<BYTE> buf(bytes);auto d=(RGNDATA*)buf.data();
        long long area=0;
        if(bytes&&GetRegionData(clip,bytes,d)){
            auto p=(RECT*)d->Buffer;
            for(DWORD j=0;j<d->rdh.nCount;++j)area+=1LL*(p[j].right-p[j].left)*(p[j].bottom-p[j].top);
        }
        DeleteObject(clip);
        return area>=(pip?4800:14400)&&area*5>=1LL*(r.right-r.left)*(r.bottom-r.top);
    }
};
struct Window { HWND h; DWORD pid; RECT bounds,client; bool pip,shown; };
inline std::vector<Window> windows(){
    Region region;
    EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR,HDC,LPRECT r,LPARAM p)->BOOL{
        reinterpret_cast<Region*>(p)->add(*r,RGN_OR);return TRUE;
    },(LPARAM)&region);
    std::vector<Window> items;
    struct Context{Region& region;std::vector<Window>& items;} ctx{region,items};
    EnumWindows([](HWND h,LPARAM p)->BOOL{
        auto& c=*reinterpret_cast<Context*>(p);
        RECT r{},client{};
        if(!visible(h,r)||h==GetDesktopWindow()||h==GetShellWindow())return TRUE;
        DWORD ex=GetWindowLongW(h,GWL_EXSTYLE);
        if(ex&WS_EX_LAYERED){
            BYTE alpha=255;DWORD flags=0;
            if((ex&WS_EX_TRANSPARENT)||!GetLayeredWindowAttributes(h,nullptr,&alpha,&flags)||
               ((flags&LWA_ALPHA)&&alpha<230))return TRUE;
        }
        if(!GetClientRect(h,&client))client=r;
        else MapWindowPoints(h,nullptr,(POINT*)&client,2);
        DWORD pid=0;GetWindowThreadProcessId(h,&pid);
        bool pip=(ex&WS_EX_TOPMOST)&&!(GetWindowLongW(h,GWL_STYLE)&WS_CAPTION);
        if((!(ex&WS_EX_TOOLWINDOW)||pip)&&client.right-client.left>=100&&client.bottom-client.top>=60)
            c.items.push_back({h,pid,r,client,pip,c.region.enough(client,pip)});
        if(!(ex&WS_EX_TRANSPARENT))c.region.add(r,RGN_DIFF);
        return TRUE;
    },(LPARAM)&ctx);
    return items;
}
// Media eligibility is evaluated before the independent immersive-app rule.
// A paused player, a browser in F11, or a music player cannot acquire a
// second video exemption just by filling the screen.
inline Scene classify(const App& a,Evidence e,bool visible,bool full,const Options& o){
    if(!visible)return Scene::normal;
    if(e.video(a))return o.video?Scene::video:Scene::normal;
    if(!full)return Scene::normal;
    if(a.music()||e.audio)return o.music?Scene::music:Scene::normal;
    if(a.browser()||a.player()||e.paused)return Scene::normal;
    return o.fullscreen?Scene::immersive:Scene::normal;
}
// Ask only for media control geometry, never page text or screenshots.
// This runs off the UI and panel threads because an accessibility provider
// can be slow. Some players do not expose a video control at all.
struct VideoRegion {
    Ptr<IUIAutomation> client;
    Ptr<IUIAutomationCondition> condition;
    bool init(){
        if(condition.p)return true;
        if(!client.p&&FAILED(CoCreateInstance(CLSID_CUIAutomation,nullptr,CLSCTX_INPROC_SERVER,
            IID_IUIAutomation,(void**)&client.p)))return false;
        Ptr<IUIAutomationCondition> en,zh;
        auto match=[&](const wchar_t* t,Ptr<IUIAutomationCondition>& out){
            Val v;v.vt=VT_BSTR;v.bstrVal=SysAllocString(t);
            return SUCCEEDED(client->CreatePropertyConditionEx(UIA_LocalizedControlTypePropertyId,v,
                PropertyConditionFlags_IgnoreCase,&out.p));
        };
        return match(L"video",en)&&match(L"视频",zh)&&SUCCEEDED(client->CreateOrCondition(en.p,zh.p,&condition.p));
    }
    // Bound the cost of querying large Chromium accessibility trees.
    struct Cached { Tick until; RECT area; int result; };
    std::map<HWND,Cached> cache;
    int lookup(Tick now,const Window& w,const std::vector<Window>& items){
        if(auto i=cache.find(w.h);i!=cache.end()&&now<i->second.until&&EqualRect(&w.client,&i->second.area))
            return i->second.result;
        if(cache.size()>32)cache.clear();
        int result=find(w,items);
        cache[w.h]={now+(result<0?3500u:1100u),w.client,result};
        return result;
    }
    // -1 no exposed control, 0 hidden, 1 sufficiently visible.
    int find(const Window& w,const std::vector<Window>& items){
        if(!init())return -1;
        Ptr<IUIAutomationElement> root;Ptr<IUIAutomationElementArray> list;
        int n=0;
        if(FAILED(client->ElementFromHandle(w.h,&root.p))||!root.p||
           FAILED(root->FindAll(TreeScope_Descendants,condition.p,&list.p))||!list.p||
           FAILED(list->get_Length(&n))||!n)return -1;
        Region region;region.add(w.client,RGN_OR);
        for(auto& item:items){
            if(item.h==w.h)break;
            region.add(item.bounds,RGN_DIFF);
        }
        for(int i=0;i<n&&i<24;i++){
            Ptr<IUIAutomationElement> element;BOOL off=FALSE;RECT r{};
            if(FAILED(list->GetElement(i,&element.p))||!element.p)continue;
            element->get_CurrentIsOffscreen(&off);
            if(!off&&SUCCEEDED(element->get_CurrentBoundingRectangle(&r))&&region.enough(r,false))return 1;
        }
        return 0;
    }
};
struct Detector {
    VideoRegion region;
    rt::Player player;
    Decoder decoder;
    std::map<DWORD,HWND> bound;
    Tick nextHdmi=0;
    bool external=false;
    Scene scan(Tick now,const Options& o){
        if(o.hdmi&&now>=nextHdmi){external=hdmi();nextHdmi=now+2000;}
        if(o.hdmi&&external)return Scene::hdmi;
        QUERY_USER_NOTIFICATION_STATE q=QUNS_ACCEPTS_NOTIFICATIONS;
        SHQueryUserNotificationState(&q);
        if(q==QUNS_PRESENTATION_MODE&&o.fullscreen)return Scene::presentation;
        auto states=player.read(now);
        auto active=o.video?decoder.sample(now):std::set<DWORD>{};
        HWND focus=GetForegroundWindow();
        auto items=windows();
        std::map<DWORD,App> apps;
        std::map<DWORD,HWND> next;
        Scene fallback=Scene::normal;
        for(auto& w:items){
            bool full=(w.h==focus&&q==QUNS_RUNNING_D3D_FULL_SCREEN)||fullWindow(w.h,w.h==focus?q:QUNS_ACCEPTS_NOTIFICATIONS);
            if(!full&&!active.contains(w.pid)&&states.empty())continue;
            if(!apps.contains(w.pid))apps[w.pid]=identify(w.pid);
            auto& app=apps[w.pid];
            auto e=evidence(app,w.pid,active,states);
            if(o.video&&app.browser()&&w.shown&&!w.pip&&(e.stream||e.decode)){
                int video=region.lookup(now,w,items);
                if(video==0)continue;
                e.element=video>0;
            }
            if(e.video(app)){
                // Prefer the floating player. Keep an existing browser-window
                // association even when another window of that browser is on top.
                if(!next.contains(w.pid)||w.pip||e.element){
                    HWND chosen=w.h;
                    if(!w.pip&&!e.element&&bound.contains(w.pid)){
                        HWND old=bound[w.pid];DWORD owner=0;GetWindowThreadProcessId(old,&owner);
                        if(owner==w.pid&&IsWindowVisible(old))chosen=old;
                    }
                    next[w.pid]=chosen;
                }
            }
            auto kind=classify(app,e,w.shown,full,o);
            if(kind!=Scene::normal&&kind!=Scene::video&&(w.h==focus||MonitorFromWindow(w.h,0)!=MonitorFromWindow(focus,0)))fallback=kind;
        }
        bound=next;
        if(o.video)for(auto& w:items)if(w.shown&&bound.contains(w.pid)&&bound[w.pid]==w.h)return Scene::video;
        return fallback;
    }
};
}
