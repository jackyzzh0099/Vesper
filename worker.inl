DWORD WINAPI run(LPVOID){
    HRESULT hr=RoInitialize(RO_INIT_MULTITHREADED);
    if(FAILED(hr)){failed=true;status=L"系统接口不可用，请重新启动暮序";return 1;}
    {
    LightControl light;
    LightReference reference;
    if(!load(L"LightReference",reference))reference={};
    bool refreshTarget=false,holdDimLevel=false,idleDimmed=false,waking=false;
    LevelConfirmation confirmation;
    unsigned handled=0,reported=0;
    Panel p;Model m;Record rec{};Readback feedback;
    bool pending=load(L"Pending",rec),wasSafe=false,als=false,blocked=true;
    Tick nextCheck=0,nextRead=0,nextPower=0,lastTick=0,quiet=0;
    bool unstable=false,wasProtected=false;
    Tick changeWindow=0;
    int interruptions=0,dropped=0;
    DWORD delay=0;
    unsigned errors=0;
    auto reconnect=[&]{
        confirmation={};
        status=L"内屏读写暂时失败 · 等待重新连接";
        light.stop();if(reported!=handled)handled=0;
        p.reset();wasSafe=false;feedback={};
        quiet=clockMs()+(250ULL<<std::min(5u,errors++));
        delay=250;
    };

    unsigned seen=0;
    for(;;){
        WaitForSingleObject(wake,delay);delay=500;
        Tick now=clockMs();
        bool quit=exiting.load();
        Settings s;Gate g;unsigned generation;Options o;Control command;
        {Lock lock;s=cfg;g=gate;generation=epoch;o=options;command=control;}
        const bool low=!quit&&command.mode==Mode::low;
        const bool pause=!quit&&command.mode==Mode::paused;
        bool transition=handled!=command.serial;
        if(transition||pause||quit)light.stop();
        if(quit||pause)s.idle=s.compensate=0;
        if(quit&&!pending)break;
        if(pause&&!pending){
            idleDimmed=false;
            handled=command.serial;lastTick=now;
            status=L"已暂停接管 · 亮度由 Windows 管理";
            if(reported!=handled){report(handled,-1);reported=handled;}
            p.reset();wasSafe=false;delay=1000;continue;
        }
        if(unstable&&!quit&&!pause){
            light.stop();
            status=L"多次检测到外部调光 · 已暂停，请关闭两项功能后重新启用";
            if(!transition&&now<changeWindow+3000){delay=100;continue;}
            unstable=false;interruptions=0;
        }
        if(failed){light.stop();status=L"调光已停止 · 设备或恢复记录异常，请退出后检查";if(quit)break;continue;}
        if(!s.idle&&!s.compensate&&!pending&&!low&&!transition&&!light.refresh&&reported==handled){
            light.stop();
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
            confirmation={};
            status=blocked?L"已暂停 · 检测到 Lumos 或无法确认进程状态":L"已暂停 · 等待本地屏幕稳定";
            light.stop();
            if(reported!=handled)handled=0;
            p.reset();wasSafe=false;if(quit)break;
            delay=1500;continue;
        }
        if(!wasSafe){
            if(!p.connect()){p.reset();status=L"未找到唯一可控的内屏 · 正在等待";delay=3000;if(quit)break;continue;}
            m={};feedback={};wasSafe=true;nextRead=0;
            if(epoch!=generation)continue;
        }
        if(transition){
            holdDimLevel=false;
            confirmation={};
            handled=command.serial;
            m.motion={};m.active=now;nextRead=nextPower=0;
            refreshTarget=command.mode==Mode::automatic;idleDimmed=waking=false;
            if(!pause&&!quit)light.transition(command.mode,low&&light.response.origin<0);
        }
        if(powerChanged.exchange(false)||now>=nextPower){als=adaptive();nextPower=now+5000;}
        Scene scene=s.idle&&!low?protection(now):Scene::normal;
        bool fs=scene!=Scene::normal;
        Tick idle=idleTime(now);
        bool verified=now>=nextRead||quit||feedback.candidate>=0;
        if(verified){
            int b=p.read();
            if(b<0){reconnect();if(quit)break;continue;}
            if(b!=m.last)confirmation={};
            if(epoch!=generation)continue;
            if(m.last<0&&pending){
                if(rec.panel!=p.id){status=L"屏幕标识变化 · 暂停恢复";wasSafe=false;if(quit)break;continue;}
                if(rec.matches(p.id,b)||LightReference::dimReadback(rec,p.id,b,s.floor)){
                    m.base=rec.base;m.last=b;m.active=now;
                    if(!low&&!pause&&!quit&&LightReference::nearFloor(m.base,s.floor)&&als&&o.follow){
                        refreshTarget=true;
                        light.transition(Mode::automatic,false);
                    }
                }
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
                if(state==Readback::external&&LightReference::dimReadback(rec,p.id,b,s.floor)){
                    // Small upward drift at the bottom of an owned fade is
                    // not a new calibration. Keep the pre-dim recovery level.
                    m.last=b;m.motion={};nextRead=0;holdDimLevel=true;
                }
            }
            if(m.last>=0&&m.last!=b){
                // External changes supersede our record. Avoid chasing a changing ALS target.
                if(pending){
                    clearRecord();pending=false;
                    if(now-changeWindow>30000){changeWindow=now;interruptions=0;}
                    if(++interruptions>=3)unstable=true;
                }
                if(!refreshTarget&&!idleDimmed&&!low&&!pause)quiet=now+300;
                m.observe(b,now);light.response={};nextRead=0;
                holdDimLevel=false;
                if(quit)break;
                continue;
            }
            m.observe(b,now);nextRead=now+(s.compensate?900:1800);
        }
        if(idleDimmed&&!low&&!pause&&!quit&&(!s.idle||fs||idle<1000ULL*s.seconds||now-m.active<1000ULL*s.seconds)){
            idleDimmed=false;holdDimLevel=false;m.active=now;
            if(als&&o.follow&&s.idle){waking=refreshTarget=true;light.transition(Mode::automatic,false);}
        }
        if(!pause&&!quit)light.update(now,command.mode,o,als&&(s.idle||s.compensate),p.id,m.base);
        if(light.refresh&&!waking&&!low&&!quit){
            status=L"正在重新检测环境光…";delay=50;nextRead=0;continue;
        }
        if(refreshTarget&&!light.refresh&&!pause&&!low&&!quit){
            refreshTarget=waking=false;
            int level=Ambient::absolute(light.sample);
            if(level<0&&reference.valid(p.id))level=reference.base;
            if(level>=0){
                if(m.base!=level)m.motion={};
                m.base=level;m.active=now;
                light.baseline=level;
                light.response={light.sample,light.sample};
                if(light.sample>=0&&level>=20){
                    LightReference point{p.id,level,light.sample};
                    if(save(L"LightReference",point))reference=point;
                }
            }
        }
        if(fs||wasProtected||low||pause||reported!=handled)m.active=now;
        wasProtected=fs;
        const bool dim=!low&&s.idle&&!fs&&idle>=1000ULL*s.seconds&&now-m.active>=1000ULL*s.seconds;
        int desired=als&&!pause&&!quit&&o.follow&&(s.idle||s.compensate)?light.response.level(m.base):m.base;
        if(s.compensate&&als)desired=corrected(desired,s.bias);
        if(dim)idleDimmed=true;
        int target=low?std::min({m.base,m.last,s.floor}):dim?std::min(desired,s.floor):desired;
        if(!low&&!dim)holdDimLevel=false;
        if(holdDimLevel)target=m.last;
        status=low?(reported==handled?L"已强制调暗 · 再按快捷键恢复":L"正在调暗…"):pause?L"正在交还 Windows 亮度控制":
            dim?L"闲置调暗中 · 输入后恢复":fs?reason(scene):
            s.compensate&&!als?L"自动亮度未开启 · 补偿已暂停":reason(scene);
        delay=dim?40:400;
        if(light.refresh)delay=50;
        else if(light.period)delay=std::min<DWORD>(delay,DWORD(light.next>now?light.next-now:1));
        if(target==m.last){
            if(!quit&&reported!=handled){
                if(!verified||!confirmation.observe(m.last,clockMs(),m.motion)){
                    nextRead=confirmation.next;
                    Tick t=clockMs();
                    delay=std::min<DWORD>(delay,nextRead>t?DWORD(nextRead-t):1);
                    continue;
                }
                if(epoch!=generation||exiting||!desktop())continue;
            }
            m.motion={};
            if(!verified&&pending&&m.base==m.last){nextRead=0;delay=25;continue;}
            if(pending&&m.base==m.last){clearRecord();pending=false;}
            if(!quit&&reported!=handled){report(handled,m.last);reported=handled;m.active=now;}
            if(quit)break;
            continue;
        }
        confirmation={};
        delay=6;
        int b=quit?target:m.motion.step(m.last,target,now,s);
        if(!quit&&(dim||low))b=std::max(b,m.last-1);
        if(b==m.last)continue;
        if(epoch!=generation||(!quit&&exiting))continue;
        if(dim&&(idleTime(clockMs())<1000ULL*s.seconds||protection(clockMs())!=Scene::normal))continue;
        if(clockMs()-now>250) {nextRead=0;continue;}
        int actual=verified?m.last:p.read();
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
        if(epoch!=generation||(!quit&&exiting)||clockMs()-now>300||!desktop())continue;
        {Lock lock;if(control.serial!=command.serial)continue;}
        if(!p.set(b)){reconnect();if(quit)break;continue;}
        m.last=b;nextRead=clockMs()+300;
        if(dim||low)delay=1;
        feedback={};
        if(b==m.base||b==target){
            // Only release the journal once the driver has actually restored it.
            nextRead=0;delay=24;continue;
        }
        if(quit)break;
    }
    }
    RoUninitialize();PostMessageW(win,doneMsg,0,0);return 0;
}
