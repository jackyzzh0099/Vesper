#include "main.cpp"
int main(){ SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    QUERY_USER_NOTIFICATION_STATE q{};
    SHQueryUserNotificationState(&q);
    printf("shell=%d idle=%llu desktop=%d full=%d\n",int(q),idleTime(clockMs()),desktop(),full());
    EnumWindows([](HWND h,LPARAM)->BOOL{
        if(fullWindow(h)){
            wchar_t c[128];GetClassNameW(h,c,128);
            DWORD id;GetWindowThreadProcessId(h,&id);
            printf("fullscreen class=%ls pid=%lu style=%lx extended=%lx\n",c,id,GetWindowLongW(h,GWL_STYLE),GetWindowLongW(h,GWL_EXSTYLE));
        }
        return TRUE;
    },0);
}
