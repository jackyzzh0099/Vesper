#pragma once
#include <windows.h>
#include <shellapi.h>

inline bool sameScreen(const RECT& a,const RECT& b){
    return labs(a.left-b.left)<=1 && labs(a.top-b.top)<=1 &&
           labs(a.right-b.right)<=1 && labs(a.bottom-b.bottom)<=1;
}
inline bool immersive(RECT client,RECT monitor,RECT work,DWORD style,DWORD ex,
                      QUERY_USER_NOTIFICATION_STATE state,RECT outer){
    if(!sameScreen(client,monitor)||(ex&(WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE)))return false;
    if(state==QUNS_RUNNING_D3D_FULL_SCREEN)return true;
    if((style&(WS_DLGFRAME|WS_THICKFRAME))||(ex&WS_EX_WINDOWEDGE))return false;
    if((style&WS_MAXIMIZE)&&sameScreen(work,monitor))
        return state==QUNS_BUSY && EqualRect(&client,&monitor) && EqualRect(&outer,&monitor);
    return true;
}
