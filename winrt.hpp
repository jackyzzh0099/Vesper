#pragma once
#include <roapi.h>
#include <winstring.h>
#include <vector>
#include <string>
#include <atomic>
#include "panel.hpp"

// Only the leading methods used here, in Windows 11 WinMetadata ABI order.
// MinGW does not ship Windows.Devices.Sensors or Windows.Media.Control.
namespace rt {
template<typename T> bool factory(const wchar_t* name,const wchar_t* iid,Ptr<T>& out){
    GUID guid{};HSTRING id{};
    if(FAILED(CLSIDFromString(iid,&guid))||FAILED(WindowsCreateString(name,wcslen(name),&id)))return false;
    HRESULT hr=RoGetActivationFactory(id,guid,(void**)&out.p);
    WindowsDeleteString(id);
    return SUCCEEDED(hr)&&out.p;
}
struct Reading:IInspectable{
    virtual HRESULT STDMETHODCALLTYPE Timestamp(INT64*)=0;
    virtual HRESULT STDMETHODCALLTYPE Lux(float*)=0;
};
struct Threshold:IInspectable{
    virtual HRESULT STDMETHODCALLTYPE Percent(float*)=0;
    virtual HRESULT STDMETHODCALLTYPE SetPercent(float)=0;
};
struct Light3:IInspectable{
    virtual HRESULT STDMETHODCALLTYPE GetThreshold(Threshold**)=0;
};
struct Light:IInspectable{
    virtual HRESULT STDMETHODCALLTYPE Current(Reading**)=0;
    virtual HRESULT STDMETHODCALLTYPE Minimum(UINT*)=0;
    virtual HRESULT STDMETHODCALLTYPE SetInterval(UINT)=0;
    virtual HRESULT STDMETHODCALLTYPE Interval(UINT*)=0;
    virtual HRESULT STDMETHODCALLTYPE Subscribe(IUnknown*,INT64*)=0;
    virtual HRESULT STDMETHODCALLTYPE Unsubscribe(INT64)=0;
};
struct Sensors:IInspectable{
    virtual HRESULT STDMETHODCALLTYPE GetDefault(Light**)=0;
};
struct Listener final: IUnknown{
    std::atomic<ULONG> refs{1};
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** p)override{
        constexpr GUID eventId{0x1ecf183a,0x9f0a,0x5f73,{0x92,0x25,0x5a,0x33,0xea,0xb5,0x59,0x4f}};
        *p=nullptr;
        if(id!=IID_IUnknown&&id!=IID_IAgileObject&&id!=eventId)return E_NOINTERFACE;
        *p=this;AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
    ULONG STDMETHODCALLTYPE Release()override{ULONG n=--refs;if(!n)delete this;return n;}
    virtual HRESULT STDMETHODCALLTYPE Invoke(IInspectable*,IInspectable*){return S_OK;}
};
inline INT64 fileTime(){
    FILETIME t;GetSystemTimeAsFileTime(&t);
    return (INT64(t.dwHighDateTime)<<32)|t.dwLowDateTime;
}
struct LightProbe{
    Ptr<Light> sensor;Ptr<Threshold> threshold;
    float previous=0;UINT interval=0;
    bool subscribed=false,changed=false;
    INT64 token=0,startStamp=0;Tick deadline=0;
    ~LightProbe(){stop();}
    void stop(){
        if(subscribed)sensor->Unsubscribe(token);
        if(changed)threshold->SetPercent(previous);
        if(sensor.p)sensor->SetInterval(interval);
        threshold.clear();sensor.clear();subscribed=changed=false;
    }
    void begin(Tick now,UINT period=150){
        stop();Ptr<Sensors> api;
        if(!factory(L"Windows.Devices.Sensors.LightSensor",L"{45db8c84-c3a8-471e-9a53-6457fad87c0e}",api)||
           FAILED(api->GetDefault(&sensor.p))||!sensor.p)return;
        UINT minimum=0;
        if(FAILED(sensor->Interval(&interval))){sensor.clear();return;}
        sensor->Minimum(&minimum);
        constexpr GUID iid{0x4876d0ff,0x9f4c,0x5f72,{0xad,0xbd,0xa3,0x47,0x1b,0x06,0x3c,0x00}};
        Ptr<Light3> extra;
        startStamp=fileTime();deadline=now+1600;
        if(SUCCEEDED(sensor->QueryInterface(iid,(void**)&extra.p))&&
           SUCCEEDED(extra->GetThreshold(&threshold.p))&&threshold.p&&
           SUCCEEDED(threshold->Percent(&previous)))changed=SUCCEEDED(threshold->SetPercent(0));
        sensor->SetInterval(std::max(period,minimum));
        auto cb=new Listener;
        subscribed=SUCCEEDED(sensor->Subscribe(cb,&token));cb->Release();
    }
    // Nonblocking. Never accept a cached value from before this request.
    bool poll(Tick now,float& lux,bool stream=false){
        if(!sensor.p){lux=-1;return true;}
        Ptr<Reading> r;INT64 t=0;float x=0;
        if(SUCCEEDED(sensor->Current(&r.p))&&r.p&&SUCCEEDED(r->Timestamp(&t))&&
           t>=startStamp&&t<=fileTime()+1000000&&SUCCEEDED(r->Lux(&x))&&std::isfinite(x)&&x>=0){
            lux=x;
            if(stream)startStamp=t+1;else stop();
            return true;
        }
        if(stream||now<deadline)return false;
        lux=-1;stop();return true;
    }
};

struct Number:IInspectable{virtual HRESULT STDMETHODCALLTYPE Value(int*)=0;};
struct Playback:IInspectable{
    virtual HRESULT STDMETHODCALLTYPE Controls(IInspectable**)=0;
    virtual HRESULT STDMETHODCALLTYPE Status(int*)=0;
    virtual HRESULT STDMETHODCALLTYPE Type(Number**)=0;
};
struct Session:IInspectable{
    virtual HRESULT STDMETHODCALLTYPE Source(HSTRING*)=0;
    virtual HRESULT STDMETHODCALLTYPE Properties(IInspectable**)=0;
    virtual HRESULT STDMETHODCALLTYPE Timeline(IInspectable**)=0;
    virtual HRESULT STDMETHODCALLTYPE Info(Playback**)=0;
};
struct Sessions:IInspectable{
    virtual HRESULT STDMETHODCALLTYPE At(UINT,Session**)=0;
    virtual HRESULT STDMETHODCALLTYPE Size(UINT*)=0;
};
struct Manager:IInspectable{
    virtual HRESULT STDMETHODCALLTYPE Current(Session**)=0;
    virtual HRESULT STDMETHODCALLTYPE List(Sessions**)=0;
};
struct Async:IInspectable{
    virtual HRESULT STDMETHODCALLTYPE Id(UINT*)=0;
    virtual HRESULT STDMETHODCALLTYPE Status(int*)=0;
};
struct Request:IInspectable{
    virtual HRESULT STDMETHODCALLTYPE SetCompleted(IUnknown*)=0;
    virtual HRESULT STDMETHODCALLTYPE Completed(IUnknown**)=0;
    virtual HRESULT STDMETHODCALLTYPE Results(Manager**)=0;
};
struct Media:IInspectable{virtual HRESULT STDMETHODCALLTYPE Start(Request**)=0;};
struct State {std::wstring app;int status,type;};
struct Player{
    Ptr<Manager> manager;Ptr<Request> pending;Tick retry=0;
    bool ready(Tick now){
        if(manager.p)return true;
        if(!pending.p){
            if(now<retry)return false;
            retry=now+15000;Ptr<Media> m;
            if(!factory(L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager",
                L"{2050c4ee-11a0-57de-aed7-c97c70338245}",m)||FAILED(m->Start(&pending.p))||!pending.p)return false;
        }
        constexpr GUID id{0x00000036,0x0000,0x0000,{0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
        Ptr<Async> async;int state=-1;
        if(SUCCEEDED(pending->QueryInterface(id,(void**)&async.p))&&SUCCEEDED(async->Status(&state))){
            if(!state&&now<retry)return false;
            if(state==1)pending->Results(&manager.p);
        }
        pending.clear();return manager.p;
    }
    std::vector<State> read(Tick now){
        std::vector<State> states;Ptr<Sessions> list;UINT n=0;
        if(!ready(now))return states;
        if(FAILED(manager->List(&list.p))||!list.p||FAILED(list->Size(&n))){manager.clear();return states;}
        for(UINT i=0;i<n&&i<64;++i){
            Ptr<Session> s;Ptr<Playback> info;Ptr<Number> type;State st{};
            HSTRING name{};
            if(FAILED(list->At(i,&s.p))||!s.p||FAILED(s->Info(&info.p))||!info.p||
               FAILED(info->Status(&st.status))||FAILED(s->Source(&name))||!name)continue;
            st.app=WindowsGetStringRawBuffer(name,nullptr);WindowsDeleteString(name);
            if(SUCCEEDED(info->Type(&type.p))&&type.p)type->Value(&st.type);
            if(!st.app.empty())states.push_back(st);
        }
        return states;
    }
};
}
