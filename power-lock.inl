#include "plan-guard.hpp"
struct WindowsPlan {
    static constexpr auto name=L"LockPowerV1";
    bool loadSnapshot(LockSnapshot& s){return load(name,s);}
    bool saveSnapshot(const LockSnapshot& s){return save(name,s);}
    bool clearSnapshot(){
        auto r=RegDeleteKeyValueW(HKEY_CURRENT_USER,key,name);
        return r==ERROR_SUCCESS||r==ERROR_FILE_NOT_FOUND;
    }
    bool active(GUID& value){
        GUID* p=nullptr;
        if(PowerGetActiveScheme(nullptr,&p))return false;
        value=*p;LocalFree(p);return true;
    }
    const GUID* setting(int i){
        return i<2?&GUID_VIDEO_ADAPTIVE_DISPLAY_BRIGHTNESS:&GUID_VIDEO_DIM_TIMEOUT;
    }
    bool read(GUID& plan,int i,DWORD& value){
        auto get=i%2?PowerReadDCValueIndex:PowerReadACValueIndex;
        return get(nullptr,&plan,&GUID_VIDEO_SUBGROUP,setting(i),&value)==ERROR_SUCCESS;
    }
    bool write(GUID& plan,int i,DWORD value){
        auto set=i%2?PowerWriteDCValueIndex:PowerWriteACValueIndex;
        return set(nullptr,&plan,&GUID_VIDEO_SUBGROUP,setting(i),value)==ERROR_SUCCESS;
    }
    bool apply(GUID& plan){return PowerSetActiveScheme(nullptr,&plan)==ERROR_SUCCESS;}
};
using PowerLock=PlanGuard<WindowsPlan>;
