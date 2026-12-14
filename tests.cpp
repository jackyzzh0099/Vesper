#define NOMINMAX
#include <windows.h>
#include "panel.hpp"
#include "model.hpp"
#include "fullscreen.hpp"

#include <cassert>
#include <cstdio>
int main(int argc,char** argv){
    if(argc==2&&!strcmp(argv[1],"--probe")){
        if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 1;
        Panel p;
        if(!p.connect()){puts("WMI binding failed");return 2;}
        int value=p.read();printf("Unique active panel, WMI read=%d\n",value);return value<0;
    }
    RECT monitor{-1920,-100,0,980},work{-1920,-100,0,932};
    assert(!immersive(monitor,monitor,monitor,WS_OVERLAPPEDWINDOW|WS_MAXIMIZE,0,QUNS_BUSY,monitor));
    assert(!immersive(monitor,monitor,monitor,WS_MAXIMIZE,0,QUNS_ACCEPTS_NOTIFICATIONS,monitor));
    assert(!immersive(work,monitor,work,0,0,QUNS_BUSY,work));
    assert(immersive(monitor,monitor,work,WS_MAXIMIZE,0,QUNS_ACCEPTS_NOTIFICATIONS,monitor));
    assert(immersive(monitor,monitor,monitor,WS_MAXIMIZE,0,QUNS_BUSY,monitor));
    assert(immersive(monitor,monitor,work,WS_POPUP,0,QUNS_ACCEPTS_NOTIFICATIONS,monitor));
    assert(!immersive(monitor,monitor,work,0,WS_EX_TRANSPARENT,QUNS_BUSY,monitor));
    assert(immersive(monitor,monitor,work,WS_OVERLAPPEDWINDOW,0,QUNS_RUNNING_D3D_FULL_SCREEN,monitor));
    puts("PASS: fullscreen classification, hidden taskbar, negative monitor, overlays");
    Settings s;
    assert(s.valid());
    for(int k=-20;k<=20;k++){
        assert(corrected(0,k)==0&&corrected(100,k)==100);
        for(int b=1;b<=100;b++)assert(corrected(b,k)>=corrected(b-1,k));
    }
    Gate g;
    for(int mask=0;mask<64;mask++){
        g={bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8),bool(mask&16),bool(mask&32),5000};
        assert(!g.safe(4999));assert(g.safe(5000)==(mask==3));
        assert(g.safe(864000000)==(mask==3));
    }
    s.idle=1;
    Model m;m.observe(75,0);
    assert(m.target(s,59999,59999,false,true)==75);
    assert(m.target(s,60000,60000,false,true)==10);
    assert(m.target(s,80000,80000,true,true)==75);
    assert(m.target(s,139999,139999,false,true)==75);
    assert(m.target(s,140000,140000,false,true)==10);
    assert(m.target(s,140001,0,false,true)==75);
    s.compensate=1;
    assert(m.target(s,140002,0,false,true)==corrected(75,-5));
    assert(m.target(s,140002,0,false,false)==75);
    m.observe(4,150000);assert(m.target(s,230000,230000,false,false)==4);
    Motion f;
    int b=70;
    for(int t=0;t<=1500;t++){int next=f.step(b,10,t,s);assert(next<=b);b=next;}
    assert(b==40&&f.step(b,70,1500,s)==40&&f.step(b,70,1650,s)==70);
    Record r{12,75,40,39};
    assert(r.matches(12,39)&&r.matches(12,40)&&!r.matches(12,45)&&!r.matches(15,39));
    puts("PASS: gate combinations, long off, nonlinear bounds, idle, fullscreen, reversal, recovery ownership");
    for(int i=0;i<10000;i++){
        Model sim;
        int original=20+i%81;
        sim.observe(original,0);
        s.compensate=i%2;
        s.seconds=1;
        s.bias=i%41-20;
        int target=sim.target(s,1000,1000,false,true);
        Motion move;
        int value=move.step(original,target,1000,s);
        value=move.step(value,target,1000+i%5000,s);
        assert(value<=original&&value>=target);
        Record journal{1,original,original,value};
        Gate state{false,false,false,false,false,false,0};
        Tick resume=3600000ULL*(1+i%168);
        assert(!state.safe(resume));
        state.console=state.session=true;state.until=resume+5000;
        assert(!state.safe(resume+4999)&&state.safe(resume+5000));
        Model fresh;fresh.active=state.until;
        assert(journal.matches(1,value));
        fresh.base=journal.base;fresh.last=value;
        Settings disabled;
        assert(fresh.target(disabled,state.until,0,false,true)==original);
        assert(fresh.target(s,state.until,resume,false,true)==(s.compensate?corrected(original,s.bias):original));
    }
    puts("PASS: 10000 model scenarios with simulated 1-168 hour off intervals");
}
