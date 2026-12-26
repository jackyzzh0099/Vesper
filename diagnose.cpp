#include "main.cpp"
int main(){ SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    QUERY_USER_NOTIFICATION_STATE q{};
    SHQueryUserNotificationState(&q);
    if(FAILED(RoInitialize(RO_INIT_MULTITHREADED)))return 1;
    scenes::Detector detector;
    printf("shell=%d idle=%llu desktop=%d\n",int(q),idleTime(clockMs()),desktop());
    for(int i=0;i<5&&desktop();++i){
        auto scene=detector.scan(clockMs(),options);
        printf("scene=%d media=%d gpuCounter=%d activeDecodePids=%zu\n",int(scene),bool(detector.player.manager.p),
               bool(detector.decoder.query),detector.decoder.recent.size());
        Sleep(600);
    }
    EnumWindows([](HWND h,LPARAM)->BOOL{
        if(fullWindow(h)){
            wchar_t c[128];GetClassNameW(h,c,128);
            DWORD id;GetWindowThreadProcessId(h,&id);
            printf("fullscreen class=%ls pid=%lu style=%lx extended=%lx\n",c,id,GetWindowLongW(h,GWL_STYLE),GetWindowLongW(h,GWL_EXSTYLE));
        }
        return TRUE;
    },0);
}
