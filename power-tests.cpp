#include "main.cpp"
#include <cassert>

int main(){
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
    puts("PASS: power reports preserve idle, display and sleep transitions still protected");
}
