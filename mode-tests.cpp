// Drive production worker with a deterministic clock, no brightness or sensor access.
#define NOMINMAX
#include <windows.h>
#include <roapi.h>
#include <cstdio>
#include <cassert>
#include <atomic>
#include <functional>
#include <vector>
#include "control.hpp"
namespace rt {
float lux=100;
bool available=true,listening=false;
int requests=0;
struct LightProbe{
    Tick ready=0;
    void stop(){listening=false;}
    ~LightProbe(){stop();}
    void begin(Tick t,int interval=150){ready=t+interval;listening=true;++requests;}
    bool poll(Tick t,float& value,bool stream=false){
        if(t<ready)return false;
        value=available?lux:-1;if(!stream)stop();return true;
    }
};
}
#include "ambient.hpp"
namespace sim {
Settings cfg;Options options;Control control;
Gate gate{};
std::atomic_bool failed{false},exiting{false},powerChanged{false};
std::atomic_uint epoch{0};
struct Lock { Lock(){} ~Lock(){} };
const wchar_t* status=nullptr;
HANDLE wake=nullptr;HWND win=nullptr;UINT doneMsg=0;
Tick now=0,input=0;
Tick firstLow=0,lastMatch=0;
int matched=0;
bool glitch=false;
int brightness=0,writes=0,acks=0,reads=0;
bool pending=false,allowAccess=true,automatic=false;
Record journal;
LightReference stored;
bool load(const wchar_t*,LightReference& v){v=stored;return stored.panel!=0;}
bool save(const wchar_t*,const LightReference& v){
    assert(v.valid(12)&&control.mode==Mode::automatic);
    stored=v;return true;
}
Scene scene=Scene::normal;
Tick clockMs(){return now;}
Tick idleTime(Tick t){return t-input;}
bool desktop(){return !gate.locked;}
bool adaptive(){return automatic;}
bool conflict(){return false;}
Scene protection(Tick){return scene;}
bool load(const wchar_t*,Record& rec){rec=journal;return pending;}
bool clearRecord(){pending=false;return true;}
bool save(const wchar_t*,const Record& rec){assert(allowAccess);pending=true;journal=rec;return true;}
void report(unsigned n,int value){
    assert(control.serial==n);
    if(control.mode==Mode::locked){assert(!rt::listening&&value==brightness);}
    if(value>=0)assert(value==brightness);
    if(value==5&&control.mode==Mode::low){
        assert(matched>=5&&now>=firstLow+640);
        printf("Low confirmed after %llu ms and %d matching reads\n",now-firstLow,matched);
    }
    ++acks;
}
bool failRead=false;
struct Panel {
    unsigned id=12;
    bool connect(){assert(allowAccess&&gate.safe(now));return true;}
    void reset(){}
    int read(){
        assert(allowAccess&&gate.safe(now));reads++;if(failRead){failRead=false;return -1;}
        if(brightness==5&&control.mode==Mode::low){
            if(glitch&&matched==2){glitch=false;matched=0;return 6;}
            if(!matched)firstLow=now;
            if(!matched||now>=lastMatch+160){lastMatch=now;++matched;}
        }else matched=0;
        return brightness;
    }
    bool set(int b){
        assert(allowAccess&&gate.safe(now)&&pending&&journal.after==b&&journal.before==brightness);
        assert(b>=0&&b<=100);brightness=b;writes++;return true;
    }
};
void action(Action a){control.change(a,now);input=now;}
std::function<void()> step;
DWORD WaitForSingleObject(HANDLE,DWORD delay){
    now+=std::max<DWORD>(1,delay);
    assert(now<12000000);
    if(control.expired(now))action(Action::resume);
    if(!exiting)step();
    return 0;
}
#include "fake-power.hpp"
#include "worker.inl"
void reset(){
    cfg={1,5,5,200,300,0,-2};control={};options={};now=input=0;
    failed=exiting=powerChanged=false;epoch=0;
    gate={true,true,false,false,false,false,0};
    writes=acks=reads=rt::requests=0;brightness=73;pending=false;
    glitch=false;matched=0;firstLow=lastMatch=0;
    stored={};
    automatic=false;allowAccess=true;scene=Scene::normal;
    rt::lux=150;rt::available=true;
}
void runTest(const char* name,std::function<void()> f,int final=73){
    step=f;run(nullptr);
    if(brightness!=final)fprintf(stderr,"%s: final %d expected %d\n",name,brightness,final);
    assert(!pending&&!failed&&brightness==final&&!rt::listening);
    printf("PASS %s (writes %d, confirmations %d, samples started %d)\n",name,writes,acks,rt::requests);
}
void check(){
    reset();int phase=0;
    automatic=true;cfg.compensate=1;cfg.down=60;cfg.up=400;options.interval=100;options.percent=5;
    int previous=73;
    runTest("idle no skipped downward steps, mouse restores with fresh lux",[&]{
        if(now>5000&&now<7000)assert(previous-brightness<=1);
        previous=brightness;
        if(!phase&&now>=7000){assert(brightness==5);input=now;phase++;}
        if(now>=8500){assert(brightness==corrected(73,-2));exiting=true;}
    });
    for(int drift:{-1,4,6,8,11,64}){
        reset();automatic=true;cfg={1,60,5,60,400,1,-2};options.interval=100;options.percent=5;
        brightness=67;rt::lux=110;phase=0;
        runTest("idle drift or failed read does not wake, input still restores",[&]{
            if(!phase&&now>=61500){
                assert(brightness==5);
                if(drift<0)failRead=true;else brightness=drift;
                phase++;
            }
            if(phase==1&&now>=63600)assert(brightness<=5&&journal.base==67);
            if(phase==1&&now>=70000){input=now;phase++;}
            if(now>=73000){assert(phase==2&&brightness==corrected(67,-2));exiting=true;}
        },67);
    }
    for(int start:{2,18,44,95}){
        reset();brightness=start;automatic=true;cfg.compensate=1;stored={12,42,150};
        action(Action::recheck);
        runTest("fresh lux ignores manual level and stale reference",[&]{
            if(now>=3000){assert(brightness==corrected(73,-2)&&acks==1);exiting=true;}
        });
    }
    reset();phase=0;
    cfg.down=60;glitch=true;action(Action::low);
    runTest("transient driver echo resets completion window",[&]{
        if(now<1900)assert(!acks);
        if(now>3000){assert(acks==1&&!glitch&&brightness==5);exiting=true;}
    });
    reset();action(Action::low);
    runTest("reverse during settling suppresses old confirmation",[&]{
        if(!phase&&matched>=2){assert(!acks);action(Action::low);phase++;}
        if(now>2800){assert(phase==1&&acks==1&&brightness==73);exiting=true;}
    });
    reset();phase=0;
    scene=Scene::hdmi;action(Action::low);
    runTest("force over HDMI, ignore input, toggle restore",[&]{
        input=now;
        if(!phase&&now>2000){assert(brightness==5&&acks==1);action(Action::low);phase++;}
        if(now>4500){assert(brightness==73&&acks==2);exiting=true;}
    });
    reset();automatic=true;cfg.compensate=1;phase=0;
    runTest("lock pins compensated level through drift, unlock samples new lux and applies bias once",[&]{
        if(!phase&&now>2400){assert(brightness==corrected(73,-2));action(Action::toggle);phase++;}
        if(phase==1&&now>3700){
            assert(acks==1&&brightness==corrected(73,-2)&&!rt::listening);rt::lux=210;brightness=59;phase++;
        }
        if(phase==2&&now>14000){assert(brightness==corrected(73,-2)&&!rt::listening);action(Action::toggle);phase++;}
        if(now>17000){assert(brightness==corrected(80,-2)&&acks==2);exiting=true;}
    },80);
    reset();automatic=true;cfg.compensate=1;cfg.seconds=60;phase=0;
    rt::lux=110;brightness=52;action(Action::toggle);
    runTest("delayed ALS write after unlock cannot override fresh lux; new input wins",[&]{
        if(!phase&&now>1300){assert(acks==1&&brightness==52);action(Action::toggle);phase++;}
        if(phase==1&&now>4400){assert(acks==2&&brightness==64);brightness=55;phase++;}
        if(phase==2&&now>5700){assert(brightness==64&&journal.base==67);input=now;brightness=44;phase++;}
        if(now>8500){assert(phase==3&&brightness==corrected(44,-2));exiting=true;}
    },44);
    reset();phase=0;action(Action::low);
    runTest("force to lock and back, replace and cancel deadline",[&]{
        if(!phase&&now>1300){assert(brightness==5);action(Action::hour);phase++;}
        if(phase==1&&now>3500){assert(brightness==5);action(Action::threeHours);assert(control.until==now+10800000);phase++;}
        if(phase==2&&now>5500){action(Action::low);assert(control.until==0);phase++;}
        if(now>8000){assert(brightness==5&&acks==4);exiting=true;}
    });
    reset();phase=0;action(Action::hour);
    runTest("expiry under lock, delayed resume after unlock",[&]{
        if(!phase&&now>5000){gate.locked=true;++epoch;allowAccess=false;phase++;}
        if(phase==1&&now>3602500){assert(acks==1&&control.mode==Mode::automatic&&writes==0);gate.locked=false;gate.until=now+5000;++epoch;phase++;}
        if(phase==2&&now>=gate.until){allowAccess=true;phase++;}
        if(now>3612000){assert(acks==2);exiting=true;}
    });
    reset();automatic=true;phase=0;cfg.compensate=1;
    runTest("fresh lux on recovery and no baseline drift",[&]{
        if(!phase&&now>2600){action(Action::low);phase++;}
        if(phase==1&&now>4000){assert(brightness==5);rt::lux=210;action(Action::low);phase++;}
        if(now>6500){assert(brightness==corrected(80,-2));exiting=true;}
    },80);
    reset();phase=0;automatic=true;rt::available=false;action(Action::low);
    runTest("missing sensor fallback",[&]{
        if(!phase&&now>2400){assert(brightness==5);action(Action::low);phase++;}
        if(now>4700){assert(brightness==73&&acks==2);exiting=true;}
    });
    reset();scene=Scene::video;phase=0;Tick stopped=0;
    runTest("visible playback, pause resets wait, resume without input",[&]{
        if(!phase&&now>14000){assert(brightness==73);stopped=now;scene=Scene::normal;phase++;}
        if(phase==1&&now<stopped+5000)assert(brightness==73);
        if(phase==1&&now>stopped+5700){assert(brightness==5);scene=Scene::video;phase++;}
        if(now>22000){assert(brightness==73);exiting=true;}
    });
    reset();cfg.idle=0;phase=0;action(Action::low);
    runTest("low with automatic features off, quick reversal",[&]{
        if(!phase&&brightness<60){action(Action::low);phase++;}
        if(now>3000){assert(phase==1&&brightness==73);exiting=true;}
    });
    reset();brightness=3;action(Action::low);
    runTest("never raise already dim level",[&]{if(now>2000){assert(writes==0);exiting=true;}},3);
    reset();phase=0;automatic=true;rt::lux=100;cfg.seconds=60;options.interval=200;options.percent=30;
    runTest("live cadence and two-sample threshold, ignore short spike",[&]{
        if(now>=600&&phase==0){rt::lux=210;phase++;}
        else if(phase==1&&now>=800){rt::lux=100;phase++;}
        else if(phase==2&&now>=1200){assert(writes==0);rt::lux=210;phase++;}
        if(now>2200){assert(brightness==85);exiting=true;}
    });
    reset();phase=0;action(Action::low);
    runTest("session locked mid-fade, pin only when safe",[&]{
        if(!phase&&brightness<65){previous=brightness;gate.locked=true;++epoch;allowAccess=false;action(Action::toggle);phase++;}
        if(phase==1&&now>8000){assert(pending&&acks==0);gate.locked=false;gate.until=now+5000;++epoch;phase++;}
        if(phase==2&&now>=gate.until){allowAccess=true;phase++;}
        if(now>17000){assert(phase==3&&acks==1&&brightness==previous);exiting=true;}
    });
    reset();phase=0;action(Action::low);
    runTest("lock actual external level while low",[&]{
        if(!phase&&now>1800){brightness=47;action(Action::toggle);phase++;}
        if(now>5000){assert(brightness==47&&!pending&&acks==2);exiting=true;}
    },47);
    reset();pending=true;journal={12,73,6,5};brightness=5;
    runTest("locked upgrade recovery journal on next safe desktop",[&]{if(now>2800){assert(brightness==73&&!pending);exiting=true;}});
    reset();pending=true;journal={12,8,8,7};brightness=7;cfg.compensate=1;
    automatic=true;rt::lux=151;stored={12,73,151};
    runTest("startup repairs poisoned 8 percent journal from same-panel reference",[&]{
        if(now>3000){assert(brightness==corrected(73,-2)&&journal.base==73);exiting=true;}
    });
    reset();pending=true;journal={12,73,6,5};brightness=8;
    runTest("reconnect at 8 after owned 5 percent dim",[&]{
        if(now>2800){assert(brightness==73&&!pending);exiting=true;}
    });
    reset();automatic=true;cfg.compensate=1;rt::lux=151;phase=0;
    cfg.seconds=60;options.percent=5;options.interval=100;
    runTest("learn 73 at 151 lux, drift while low cannot replace normal level",[&]{
        if(phase==0&&now>3500){action(Action::low);phase++;}
        if(phase==1&&now>5200){assert(brightness==5);brightness=8;phase++;}
        if(phase==2&&now>6000){assert(journal.base==73);action(Action::low);phase++;}
        if(now>8500){assert(brightness==corrected(73,-2)&&stored.base==73&&acks==2);exiting=true;}
    });
    reset();brightness=8;stored={12,73,151};automatic=true;rt::lux=151;phase=0;
    runTest("same lux after low still restores known baseline",[&]{
        if(!phase){action(Action::low);phase++;}
        if(phase==1&&now>1900){assert(brightness==5);action(Action::low);phase++;}
        if(now>4100){assert(acks==2&&brightness==73);exiting=true;}
    });
    reset();brightness=8;automatic=true;rt::lux=151;stored={33,94,151};action(Action::recheck);
    runTest("explicit recovery without matching reference uses lux estimate",[&]{
        if(now>2700){assert(brightness==73&&acks==1);exiting=true;}
    });
    reset();automatic=true;brightness=8;rt::available=false;stored={12,73,151};action(Action::recheck);
    runTest("sensor timeout restores independent reference",[&]{
        if(now>2500){assert(brightness==73&&acks==1);exiting=true;}
    });
    reset();automatic=true;phase=0;rt::lux=151;stored={12,73,151};
    runTest("manual low during lock is reset on resume",[&]{
        if(phase==0&&now>2400){action(Action::toggle);phase++;}
        if(phase==1&&now>3600){assert(acks==1);brightness=8;action(Action::toggle);phase++;}
        if(now>5800){assert(acks==2&&brightness==73);exiting=true;}
    });
    reset();automatic=true;rt::lux=2;brightness=8;stored={12,73,151};phase=0;action(Action::low);
    runTest("dark room does not force bright fallback",[&]{
        if(!phase&&now>1800){action(Action::low);phase++;}
        if(now>4300){assert(brightness==15&&acks==2);exiting=true;}
    },15);
}
}
int main(){sim::check();}
