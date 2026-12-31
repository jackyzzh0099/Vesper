#pragma once
// Four video settings only: AC/DC adaptive brightness and AC/DC dim timeout.
// Save before the first write. Never activate an old plan after a plan switch.
struct LockSnapshot {
    GUID plan{};
    DWORD original[4]{};
};
template<class Backend> struct PlanGuard {
    Backend io;
    LockSnapshot saved{};
    bool owned=false;
    bool recover(){
        if(!owned)owned=io.loadSnapshot(saved);
        return release();
    }
    bool release(){
        if(!owned)return true;
        GUID active{};
        if(!io.active(active))return false;
        bool ok=true;
        for(int i=0;i<4;i++){
            if(!saved.original[i])continue;
            DWORD value=0;
            if(!io.read(saved.plan,i,value)){ok=false;continue;}
            // Leave a newer user or policy change alone.
            if(!value&&!io.write(saved.plan,i,saved.original[i]))ok=false;
        }
        if(!io.active(active))return false;
        if(active==saved.plan&&!io.apply(active))ok=false;
        if(!ok||!io.clearSnapshot())return false;
        owned=false;
        return true;
    }
    bool hold(){
        GUID plan{};
        if(!io.active(plan))return false;
        if(owned&&plan!=saved.plan&&!release())return false;
        LockSnapshot next=owned?saved:LockSnapshot{};
        next.plan=plan;
        DWORD values[4]{};
        bool changed=false;
        for(int i=0;i<4;i++){
            if(!io.read(plan,i,values[i]))return false;
            if(values[i]){next.original[i]=values[i];changed=true;}
        }
        if(!changed)return true;
        if(!io.saveSnapshot(next))return false;
        saved=next;owned=true;
        for(int i=0;i<4;i++){
            if(values[i]&&!io.write(plan,i,0)){release();return false;}
        }
        GUID active{};
        if(!io.active(active)||active!=plan||!io.apply(plan)){release();return false;}
        for(int i=0;i<4;i++){
            DWORD value=0;
            if(!io.read(plan,i,value)||value){release();return false;}
        }
        return true;
    }
};
