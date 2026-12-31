// Exercise the same control loop as the tray process, with a virtual clock and panel.
#define NOMINMAX
#include <windows.h>
#include <roapi.h>
#include <atomic>
#include <cstdio>
#include <cassert>
#include "control.hpp"
namespace rt {
struct LightProbe {
    void stop(){}
    void begin(Tick,int=150){}
    bool poll(Tick,float& lux,bool=false){lux=100;return true;}
};
}
#include "ambient.hpp"
namespace sim {
Settings cfg{1,60,5,20,200,0,0};
Gate gate{true,true,false,false,false,false,0};
std::atomic_bool failed{false},exiting{false};
std::atomic_uint epoch{0};
std::atomic_bool powerChanged{false};
struct Lock {Lock(){} ~Lock(){}};
const wchar_t* status=nullptr;
HANDLE wake=nullptr;
HWND win=nullptr;
UINT doneMsg=0;
Tick now=0;
int value=67,minimum=67;
bool recorded=false,injected=false,recovered=false;
Record journal{};
enum Scenario {normal, delayedRead, readError, writeError, missedWrite, manual, earlyInput, screenOff, fullscreen, exitWhileDim};
Scenario test;
Tick clockMs(){return now;}
Tick idleTime(Tick t){Tick input=test==earlyInput?61500:test==manual?64200:65000;return t<input?t:t-input;}
bool desktop(){return true;}
bool adaptive(){return false;}
Control control;
Options options;
void report(unsigned,int){}
Scene protection(Tick){return test==fullscreen?Scene::immersive:Scene::normal;}
bool conflict(){return false;}
bool load(const wchar_t*,Record&){return false;}
bool load(const wchar_t*,LightReference&){return false;}
bool save(const wchar_t*,const LightReference&){return true;}
bool clearRecord(){recorded=false;return true;}
bool save(const wchar_t*,const Record& rec){recorded=true;journal=rec;return true;}
DWORD WaitForSingleObject(HANDLE,DWORD delay){
    now+=std::max<DWORD>(1,delay);
    if(test==manual&&now>=64200&&!injected){value=43;injected=true;}
    if(test==screenOff&&now>=64000&&!injected){
        gate.console=false;++epoch;injected=true;
    }
    if(test==screenOff&&!gate.console&&now>=69000){
        gate.console=true;gate.until=now+5000;++epoch;
    }
    if(now>=67000&&value==67&&!recorded)recovered=true;
    if(now>85000||(test==exitWhileDim&&now>64000))exiting=true;
    assert(now<90000);
    return 0;
}
struct Panel {
    unsigned id=12;
    bool connect(){return true;}
    void reset(){}
    int read(){
        assert(gate.console&&now>=gate.until);
        if(!injected&&value==5&&now>=65000){
            if(test==delayedRead){injected=true;return 6;}
            if(test==readError){injected=true;return -1;}
        }
        return value;
    }
    bool set(int b){
        assert(gate.console&&now>=gate.until&&recorded&&journal.after==b);
        if(!injected&&value==5&&b>5&&(test==writeError||test==missedWrite)){
            injected=true;return test==missedWrite;
        }
        value=b;minimum=std::min(minimum,b);return true;
    }
};
#include "fake-power.hpp"
#include "worker.inl"
void check(Scenario s){
    now=0;test=s;value=minimum=67;
    epoch=0;gate={true,true,false,false,false,false,0};
    recovered=injected=recorded=false;exiting=false;failed=false;
    run(nullptr);
    printf("scenario=%d low=%d final=%d pending=%d recovered=%d\n",int(s),minimum,value,recorded,recovered);
    fflush(stdout);
    assert(!recorded&&!failed&&value==(s==manual?43:67));
    if(s==earlyInput)assert(minimum>5&&minimum<67);
    else assert(minimum==(s==fullscreen?67:5));
    if(s!=manual&&s!=exitWhileDim)assert(recovered);
    if((s>=delayedRead&&s<=manual)||s==screenOff)assert(injected);
}
}
int main(){for(int i=0;i<=sim::exitWhileDim;++i)sim::check(sim::Scenario(i));}
