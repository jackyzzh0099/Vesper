DWORD WINAPI run(LPVOID){
    HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if(FAILED(hr)){failed=true;status=L"系统接口不可用，请重新启动暮序";return 1;}
    {
    Panel p;Model m;Record rec{};Readback feedback;
    bool pending=load(L"Pending",rec),wasSafe=false,als=false,blocked=true;
    Tick nextCheck=0,nextRead=0,nextFull=0,nextPower=0,lastTick=0,quiet=0;
    bool fs=false,unstable=false;
    Tick changeWindow=0;
    int interruptions=0,dropped=0;
    DWORD delay=0;
    unsigned errors=0;
    auto reconnect=[&]{
        status=L"内屏读写暂时失败 · 等待重新连接";
        p.reset();wasSafe=false;feedback={};
        quiet=clockMs()+(250ULL<<std::min(5u,errors++));
        delay=250;
    };

    unsigned seen=0;
    for(;;){
        WaitForSingleObject(wake,delay);delay=500;
        Tick now=clockMs();
        bool quit=exiting.load();
        Settings s;Gate g;unsigned generation;
        {Lock lock;s=cfg;g=gate;generation=epoch;}
        if(quit){s.idle=s.compensate=0;if(!pending)break;}
        if(unstable&&!quit){
            status=L"多次检测到外部调光 · 已暂停，请关闭两项功能后重新启用";
            if(s.idle||s.compensate)continue;
            unstable=false;interruptions=0;
        }
        if(failed){status=L"调光已停止 · 设备或恢复记录异常，请退出后检查";if(quit)break;continue;}
        if(!s.idle&&!s.compensate&&!pending){
            status=L"待机 · 亮度由 Windows 管理";p.reset();m={};wasSafe=false;delay=3000;continue;
        }
        if(seen!=generation|| (lastTick&&now-lastTick>4000)){
            seen=generation;wasSafe=false;nextCheck=0;nextPower=0;
            if(lastTick&&now-lastTick>4000)quiet=now+5000;
        }
        lastTick=now;
        if(now>=nextCheck||quit){blocked=conflict();nextCheck=now+3000;}
        g.conflict=blocked;
        if(!g.safe(now)||now<quiet||!desktop()){
            status=blocked?L"已暂停 · 检测到 Lumos 或无法确认进程状态":L"已暂停 · 等待本地屏幕稳定";
            p.reset();wasSafe=false;if(quit)break;
            delay=1500;continue;
        }
        if(!wasSafe){
            if(!p.connect()){p.reset();status=L"未找到唯一可控的内屏 · 正在等待";delay=3000;if(quit)break;continue;}
            m={};feedback={};wasSafe=true;nextRead=nextFull=0;
            if(epoch!=generation)continue;
        }
        if(powerChanged.exchange(false)||now>=nextPower){als=adaptive();nextPower=now+5000;}
        if(s.idle&&now>=nextFull){fs=full();nextFull=now+600;}
        if(!s.idle)fs=false;
        Tick idle=idleTime(now);
        if(now>=nextRead||quit||feedback.candidate>=0){
            int b=p.read();
            if(b<0){reconnect();if(quit)break;continue;}
            if(epoch!=generation)continue;
            if(m.last<0&&pending){
                if(rec.panel!=p.id){status=L"屏幕标识变化 · 暂停恢复";wasSafe=false;if(quit)break;continue;}
                if(rec.matches(p.id,b)){m.base=rec.base;m.last=b;m.active=now;}
                else {pending=false;clearRecord();}
            }
            if(pending&&m.last>=0){
                auto state=feedback.check(rec,m.last,b,clockMs());
                if(state==Readback::wait){delay=32;continue;}
                if(state==Readback::previous){
                    // A dropped command must not turn a dim step into our baseline.
                    m.last=b;m.motion={};nextRead=0;
                    if(++dropped>=3){
                        dropped=0;
                        if(quit)break;
                        reconnect();
                    }
                    continue;
                }
                if(state==Readback::same&&m.last==rec.after){dropped=0;errors=0;}
            }
            if(m.last>=0&&m.last!=b){
                // External changes supersede our record. Avoid chasing a changing ALS target.
                if(pending){
                    clearRecord();pending=false;
                    if(now-changeWindow>30000){changeWindow=now;interruptions=0;}
                    if(++interruptions>=3)unstable=true;
                }
                quiet=now+1200;
                m.observe(b,now);nextRead=0;
                if(quit)break;
                continue;
            }
            m.observe(b,now);nextRead=now+(s.compensate?900:1800);
        }
        int target=m.target(s,now,idle,fs,als);
        bool dim=s.idle&&!fs&&idle>=1000ULL*s.seconds&&now-m.active>=1000ULL*s.seconds;
        status=dim?L"闲置调暗中 · 输入后恢复":fs?L"全屏保护 · 暂停闲置计时":
            s.compensate&&!als?L"自动亮度未开启 · 补偿已暂停":L"运行中 · 正在管理内屏亮度";
        delay=dim?40:400;
        if(target==m.last){
            m.motion={};
            if(pending&&m.base==m.last){clearRecord();pending=false;}
            if(quit)break;
            continue;
        }
        delay=16;
        int b=quit?target:m.motion.step(m.last,target,now,s);
        if(b==m.last)continue;
        if(epoch!=generation||(!quit&&exiting)||!desktop())continue;
        if(dim&&(idleTime(clockMs())<1000ULL*s.seconds||full())){nextFull=0;continue;}
        if(clockMs()-now>250) {nextRead=0;continue;}
        int actual=p.read();
        if(actual!=m.last){
            nextRead=0;
            if(actual<0){reconnect();if(quit)break;}
            continue;
        }
        if(!pending&&conflict()){nextCheck=0;continue;}
        if(dim&&idleTime(clockMs())<1000ULL*s.seconds)continue;
        rec={p.id,m.base,m.last,b};
        if(!save(L"Pending",rec)){failed=true;continue;}
        pending=true;
        if(epoch!=generation||(!quit&&exiting)||clockMs()-now>300)continue;
        if(!p.set(b)){reconnect();if(quit)break;continue;}
        m.last=b;nextRead=clockMs()+300;
        feedback={};
        if(b==m.base){
            // Only release the journal once the driver has actually restored it.
            nextRead=0;delay=24;continue;
        }
        if(quit)break;
    }
    }
    CoUninitialize();PostMessageW(win,doneMsg,0,0);return 0;
}
