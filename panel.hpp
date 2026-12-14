#pragma once
#include <wbemidl.h>
#include <string>
template<class T> struct Ptr{
    T* p=nullptr;
    Ptr()=default;
    Ptr(const Ptr&)=delete;
    T* operator->(){return p;}
    void clear(){if(p)p->Release();p=nullptr;}
    ~Ptr(){clear();}
};
struct B{
    BSTR p;
    B(const wchar_t* s):p(SysAllocString(s)){}
    operator BSTR(){return p;}
    ~B(){SysFreeString(p);}
};
struct Val:VARIANT{
    Val(){VariantInit(this);}
    ~Val(){VariantClear(this);}
};
struct Panel{
    Ptr<IWbemServices> svc;
    Ptr<IWbemClassObject> params;
    unsigned id=0;
    std::wstring path,readPath;
    void reset(){svc.clear();params.clear();path.clear();readPath.clear();id=0;}
    bool one(const wchar_t* query,std::wstring& name,std::wstring& obj){
        Ptr<IEnumWbemClassObject> e;
        if(FAILED(svc->ExecQuery(B(L"WQL"),B(query),WBEM_FLAG_FORWARD_ONLY|WBEM_FLAG_RETURN_IMMEDIATELY,nullptr,&e.p)))return false;
        ULONG n=0;
        Ptr<IWbemClassObject> a,extra;
        if(e->Next(900,1,&a.p,&n)!=S_OK||!n||e->Next(900,1,&extra.p,&n)!=WBEM_S_FALSE)return false;
        Val v,w;
        if(FAILED(a->Get(L"InstanceName",0,&v,nullptr,nullptr))||v.vt!=VT_BSTR||
           FAILED(a->Get(L"__RELPATH",0,&w,nullptr,nullptr))||w.vt!=VT_BSTR)return false;
        name=v.bstrVal;obj=w.bstrVal;return true;
    }
    bool connect(){
        reset();
        Ptr<IWbemLocator> loc;
        if(FAILED(CoCreateInstance(CLSID_WbemLocator,nullptr,CLSCTX_INPROC_SERVER,IID_IWbemLocator,(void**)&loc.p))||
            FAILED(loc->ConnectServer(B(L"ROOT\\WMI"),nullptr,nullptr,nullptr,WBEM_FLAG_CONNECT_USE_MAX_WAIT,nullptr,nullptr,&svc.p))||
            FAILED(CoSetProxyBlanket(svc.p,RPC_C_AUTHN_WINNT,RPC_C_AUTHZ_NONE,nullptr,RPC_C_AUTHN_LEVEL_CALL,RPC_C_IMP_LEVEL_IMPERSONATE,nullptr,EOAC_NONE)))return false;
        std::wstring r,w;
        if(!one(L"SELECT * FROM WmiMonitorBrightness WHERE Active=TRUE",r,readPath)||
           !one(L"SELECT * FROM WmiMonitorBrightnessMethods WHERE Active=TRUE",w,path)||r!=w)return false;
        Ptr<IWbemClassObject> cls,def;
        if(FAILED(svc->GetObject(B(L"WmiMonitorBrightnessMethods"),0,nullptr,&cls.p,nullptr))||
           FAILED(cls->GetMethod(L"WmiSetBrightness",0,&def.p,nullptr))||FAILED(def->SpawnInstance(0,&params.p)))return false;
        Val t;t.vt=VT_I4;t.lVal=0;
        if(FAILED(params->Put(L"Timeout",0,&t,0)))return false;
        id=2166136261u;for(auto c:r)id=(id^c)*16777619u;
        return id!=0;
    }
    int read(){
        Ptr<IWbemClassObject> o;Val v;
        if(FAILED(svc->GetObject(B(readPath.c_str()),0,nullptr,&o.p,nullptr))||
           FAILED(o->Get(L"CurrentBrightness",0,&v,nullptr,nullptr))||v.vt!=VT_UI1||v.bVal>100)return -1;
        return v.bVal;
    }
    bool set(int value){
        if(value<0||value>100)return false;
        Val b;b.vt=VT_UI1;b.bVal=BYTE(value);
        Ptr<IWbemClassObject> out;
        if(FAILED(params->Put(L"Brightness",0,&b,0))||
           FAILED(svc->ExecMethod(B(path.c_str()),B(L"WmiSetBrightness"),0,nullptr,params.p,&out.p,nullptr)))return false;
        // Some providers return no output object. The worker verifies the panel itself.
        return true;
    }
};
