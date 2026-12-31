#pragma once
#include "model.hpp"

// Each notification reuses the opacity already on screen, including when a
// new action reverses a fade-out. Only a hidden window starts from scratch.
struct NoticeFade {
    static constexpr int peak=217;
    Tick since=0,until=0;
    int first=0,alpha=0;
    void show(Tick now,Tick lifetime,bool visible){
        since=now;until=now+lifetime;
        first=alpha=visible?alpha:0;
    }
    bool advance(Tick now){
        if(now>=until){alpha=0;return false;}
        int rise=first+(int(std::min<Tick>(100,now-since))*peak+50)/100;
        int fall=int(std::min<Tick>(180,until-now))*peak/180;
        alpha=std::min({peak,rise,fall});
        return true;
    }
};

// The driver may echo the requested level while the panel is still fading.
// Require independent observations, including one after the easing deadline.
struct LevelConfirmation {
    static constexpr Tick interval=160,settle=640;
    Tick first=0,next=0;
    int value=-1,count=0;
    bool observe(int actual,Tick now,const Motion& motion){
        if(actual!=value){
            value=actual;first=now;count=0;next=now;
        }
        if(now>=next){++count;next=now+interval;}
        return count>=5&&now>=first+settle&&
               (motion.goal!=actual||now-motion.begin>=motion.duration);
    }
};

enum class Mode { automatic, low, locked };
enum class Action { low, toggle, hour, threeHours, resume, recheck };
struct Control {
    Mode mode=Mode::automatic;
    Tick until=0;
    unsigned serial=0;
    bool fromLow=false,recheck=false;
    bool expired(Tick t) const {return mode==Mode::locked && until && t>=until;}
    void change(Action a,Tick t){
        fromLow=mode==Mode::low;
        recheck=a==Action::recheck;
        ++serial;
        until=0;
        if(a==Action::low) mode=fromLow?Mode::automatic:Mode::low;
        else if(recheck||a==Action::resume||(a==Action::toggle&&mode==Mode::locked))mode=Mode::automatic;
        else {
            mode=Mode::locked;
            if(a!=Action::toggle)until=t+(a==Action::hour?1:3)*3600000ULL;
        }
    }
};
struct Options {
    // HOTKEY control encoding (virtual key in low byte, HOTKEYF flags in high byte).
    unsigned low=0x034c, pause=0x0355;
    int osd=1, video=1, fullscreen=1, music=1, hdmi=1;
    int follow=1, percent=25, interval=1000;
    static bool chord(unsigned x){
        return !x||(!(x&~0x7ffu)&&(x&255)&&((x&0x600)||((x&255)>=112&&(x&255)<=135)));
    }
    bool valid()const{
        return chord(low)&&chord(pause)&&(!low||low!=pause)&&
            percent>=1&&percent<=100&&interval>=100&&interval<=10000&&
            !((follow|osd|video|fullscreen|music|hdmi)&~1);
    }
};
enum class Scene { normal, video, hdmi, music, immersive, presentation };
inline const wchar_t* reason(Scene s){
    switch(s){
    case Scene::video:return L"正在播放可见视频 · 暂停闲置计时";
    case Scene::music:return L"全屏音乐 · 暂停闲置计时";
    case Scene::hdmi:return L"HDMI 外屏已启用 · 暂停闲置计时";
    case Scene::immersive:return L"全屏应用 · 暂停闲置计时";
    case Scene::presentation:return L"演示模式 · 暂停闲置计时";
    default:return L"运行中 · 正在管理内屏亮度";
    }
}
// Relative, bounded response anchored to an observed baseline. Do not add
// successive deltas to the last WMI write (drift and duplicate compensation).
struct Ambient {
    // Absolute recovery curve. 150 lux -> 73% before compensation on this panel.
    static int absolute(float lux){
        if(!std::isfinite(lux)||lux<0)return -1;
        return std::clamp(int(std::lround(10+63*std::log1p(lux/8.)/std::log1p(150./8))),10,100);
    }
    float origin=-1,accepted=-1;
    int direction=0;
    void accept(float lux,int percent,bool immediate){
        if(lux<0||!std::isfinite(lux)){direction=0;return;}
        if(origin<0){origin=accepted=lux;direction=0;return;}
        const float delta=lux-accepted;
        int next=delta<0?-1:1;
        if(!immediate){
            if(std::abs(delta)<std::max(1.f,accepted*percent/100.f)){direction=0;return;}
            if(direction!=next){direction=next;return;}
        }
        accepted=lux;direction=0;
    }
    int level(int base)const{
        if(origin<0||accepted<0)return base;
        int offset=int(std::lround(12*std::log2((accepted+10.)/(origin+10.))));
        return std::clamp(base+offset,std::min(10,base),100);
    }
};

// A recovery point is independent of Pending (which describes an in-flight
// write). Pair the uncompensated level with its original, not current, lux.
struct LightReference {
    unsigned panel=0;
    int base=-1;
    float lux=-1;
    bool valid(unsigned id)const{
        return id&&panel==id&&base>=20&&base<=100&&lux>=0&&lux<=200000&&std::isfinite(lux);
    }
    static bool nearFloor(int level,int floor){
        return level>=0&&level<=std::clamp(floor+5,10,15);
    }
    static bool dimReadback(const Record& r,unsigned id,int actual,int floor){
        return r.panel==id&&r.base>=20&&r.base<=100&&nearFloor(r.after,floor)&&
               nearFloor(actual,floor)&&actual>=r.after&&actual-r.after<=5;
    }
};
