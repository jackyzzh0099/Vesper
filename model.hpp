#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
using Tick=uint64_t;
struct Settings {
    int idle=0, seconds=60, floor=10, down=20, up=200, compensate=0, bias=-5;
    bool valid() const {
        return (idle==0||idle==1)&&(compensate==0||compensate==1)
          && seconds>=1&&seconds<=86400&&floor>=0&&floor<=100
          &&down>=1&&down<=1000&&up>=1&&up<=1000&&bias>=-20&&bias<=20;
    }
};
inline int corrected(int b,int bias){
    double g=std::exp2(bias/10.);
    return std::clamp(int(std::lround(100*b*g/(100-b+b*g))),0,100);
}
struct Gate {
    bool console=false,session=false,locked=false,sleep=false,ending=false,conflict=true;
    Tick until=0;
    bool safe(Tick now) const {
        return console&&session&&!locked&&!sleep&&!ending&&!conflict&&now>=until;
    }
};
struct Motion {
    int start=0,goal=-1;
    Tick begin=0;
    double duration=0;
    int step(int nowValue,int target,Tick now,const Settings& s){
        if(goal!=target){
            start=nowValue; goal=target; begin=now;
            duration=1000.*std::abs(goal-start)/(goal<start?s.down:s.up);
        }
        if(now-begin>=duration)return goal;
        double t=(now-begin)/duration;
        return int(std::lround(start+(goal-start)*t*t*(3-2*t)));
    }
};
struct Model {
    int base=-1,last=-1;
    Tick active=0;
    Motion motion;
    void observe(int value,Tick now){
        if(value!=last){base=last=value; motion={}; active=now;}
    }
    int target(const Settings& s,Tick now,Tick idleMs,bool full,bool adaptive){
        if(full)active=now;
        int level=s.compensate&&adaptive ? corrected(base,s.bias):base;
        Tick wait=1000ULL*s.seconds;
        bool dim=s.idle&&!full&&idleMs>=wait&&now-active>=wait;
        return dim?std::min(level,s.floor):level;
    }
};
struct Record{
    unsigned panel;
    int base,before,after;
    bool matches(unsigned id,int b)const{
        return id==panel&&base>=0&&base<=100&&(b==before||b==after);
    }
};

// A provider may still return the previous step after a successful WMI call.
// Never use an unconfirmed sample as the next user brightness.
struct Readback {
    int candidate=-1;
    Tick since=0;
    enum Result {same, wait, previous, external};
    Result check(const Record& rec,int expected,int actual,Tick now){
        if(actual==expected){candidate=-1;return same;}
        if(actual!=candidate){candidate=actual;since=now;return wait;}
        if(now-since<220)return wait;
        candidate=-1;
        return actual==rec.before && expected==rec.after ? previous : external;
    }
};
