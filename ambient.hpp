#pragma once
#include "control.hpp"
// LightProbe is supplied by WinRT in production and a deterministic sensor in tests.
struct LightControl {
    rt::LightProbe probe;
    Ambient response;
    Tick next=0;
    int period=0,baseline=-1;
    unsigned panel=0;
    float sample=-1;
    bool sampling=false,refresh=false;
    void stop(){probe.stop();period=0;next=0;sampling=false;refresh=false;}
    void transition(Mode mode,bool needAnchor){
        stop();
        sample=-1;
        refresh=mode==Mode::automatic||needAnchor;
    }
    void update(Tick now,Mode mode,const Options& o,bool automatic,unsigned id,int base){
        if(id!=panel||baseline!=base){
            response={};panel=id;baseline=base;
        }
        bool stream=o.follow&&automatic&&mode==Mode::automatic;
        if(refresh){
            if(!sampling){probe.begin(now);sampling=true;}
            float lux=-1;
            if(!probe.poll(now,lux))return;
            sample=lux;
            response.accept(lux,o.percent,true);
            stop();next=now;
        }
        if(!stream){
            if(period)stop();
            if(!o.follow||!automatic)response={};
            return;
        }
        if(!period&&now<next)return;
        if(period!=o.interval){
            probe.stop();probe.begin(now,o.interval);
            period=o.interval;next=now+period;
        }
        if(now>=next){
            float lux=-1;
            if(probe.poll(now,lux,true)){
                response.accept(lux,o.percent,false);
                if(lux<0){stop();next=now+15000;return;}
            }
            next=now+period;
        }
    }
};
