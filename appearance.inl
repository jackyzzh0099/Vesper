#include "art.hpp"
constexpr COLORREF bg=RGB(18,19,27),ink=RGB(241,241,251),sub=RGB(168,170,192),accent=RGB(195,179,255),
    surface=RGB(29,30,43),line=RGB(48,49,67),field=RGB(21,22,33),chip=RGB(40,41,57);
HBRUSH inputBrush;
HBITMAP banner;
void box(HDC dc,int x,int y,int w,int h,int radius,COLORREF color,COLORREF edge){
    HBRUSH brush=CreateSolidBrush(color);HPEN pen=CreatePen(PS_SOLID,1,edge);
    auto a=SelectObject(dc,brush),b=SelectObject(dc,pen);
    RoundRect(dc,px(x),px(y),px(x+w),px(y+h),px(radius),px(radius));
    SelectObject(dc,a);SelectObject(dc,b);DeleteObject(brush);DeleteObject(pen);
}
void label(HDC dc,int x,int y,int width,const wchar_t* t,int font=0,COLORREF col=ink,UINT align=DT_LEFT){
    auto f=SelectObject(dc,fonts[font]);SetTextColor(dc,col);SetBkMode(dc,TRANSPARENT);
    RECT r{px(x),px(y),px(x+width),px(y+32)};
    DrawTextW(dc,t,-1,&r,DT_SINGLELINE|DT_VCENTER|align|DT_NOPREFIX|DT_END_ELLIPSIS);
    SelectObject(dc,f);
}
void sky(HDC dc){
    int w=px(640),h=px(116);
    if(!banner){
        BITMAPINFO info{};auto& a=info.bmiHeader;
        a.biSize=sizeof(a);a.biWidth=w;a.biHeight=-h;a.biPlanes=1;a.biBitCount=32;
        void* pixels=nullptr;
        banner=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        if(!banner)return;
        unsigned seed=123;
        for(int x=0;x<w;x++)for(int y=0;y<h;y++){
            seed=1664525*seed+1013904223;
            static_cast<unsigned*>(pixels)[y*w+x]=art::sky(double(x)/w,double(y)/h,int(seed>>2));
        }
    }
    auto tmp=CreateCompatibleDC(dc);auto old=SelectObject(tmp,banner);
    BitBlt(dc,0,0,w,h,tmp,0,0,SRCCOPY);SelectObject(tmp,old);DeleteDC(tmp);
}
void card(HDC dc,int y,int h,const wchar_t* glyph,const wchar_t* name){
    box(dc,24,y,592,h,26,surface,line);
    box(dc,43,y+18,34,34,14,RGB(50,46,73),RGB(50,46,73));
    label(dc,43,y+19,34,glyph,5,accent,DT_CENTER);
    label(dc,90,y+6,300,name,3);
}
void paint(){
    PAINTSTRUCT ps;auto dest=BeginPaint(win,&ps);HDC dc=CreateCompatibleDC(dest);
    RECT r;GetClientRect(win,&r);auto bm=CreateCompatibleBitmap(dest,r.right,r.bottom);auto old=SelectObject(dc,bm);
    auto br=CreateSolidBrush(bg);FillRect(dc,&r,br);DeleteObject(br);
    sky(dc);
    label(dc,29,21,72,L"暮序",2);
    label(dc,106,25,190,L"V E S P E R",6,accent);
    label(dc,30,57,412,preview?L"预览模式   ·   不会更改屏幕亮度":status.load(),1,RGB(205,203,228));
    if(advanced)paintExtra(dc);
    else{
    card(dc,114,294,L"\uE708",L"闲置调暗");
    label(dc,90,31+114,445,L"视频播放且画面可见时暂停计时，输入后恢复亮度",1,sub);
    box(dc,44,183,552,1,0,line,line);
    const wchar_t* names[]={L"等待时间",L"调暗至",L"调暗速度",L"恢复速度",L"补偿强度"};
    const wchar_t* units[]={L"秒",L"%",L"% / ms",L"% / ms",L"−2 至 2"};
    card(dc,420,138,L"\uE706",L"自动亮度补偿");
    box(dc,214,435,39,18,8,RGB(75,54,54),RGB(75,54,54));
    label(dc,214,428,39,L"实验",7,RGB(255,197,155),DT_CENTER);
    label(dc,90,451,498,L"开启 Windows 自动亮度后生效，负值更暗，正值更亮",1,sub);
    box(dc,44,489,552,1,0,line,line);
    for(int i=0;i<5;i++){
        int y=i==4?506:201+i*52;
        label(dc,46,y,100,names[i]);label(dc,264,y,75,units[i],1,sub);
        box(dc,150,y-1,103,35,13,field,GetFocus()==edit[i]?accent:line);
    }
    card(dc,570,74,L"\uE7E8",L"开机自启动");
    label(dc,90,601,450,L"登录后自动在系统托盘运行",1,sub);
    }
    label(dc,162,666,180,dirty?L"有尚未应用的更改":updates::hint.c_str(),1,dirty?accent:sub);
    BitBlt(dest,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);
    SelectObject(dc,old);DeleteObject(bm);DeleteDC(dc);EndPaint(win,&ps);
}
const wchar_t* presets[]={L"60",L"600",L"3600",L"5",L"10",L"20",L"0.010",L"0.020",L"0.060",L"0.100",L"0.200",L"0.400",L"-0.5",L"0",L"0.5"};
LRESULT drawControl(DRAWITEMSTRUCT* d){
    auto dc=d->hDC;int id=int(d->CtlID);
    auto fill=CreateSolidBrush(id>=120&&id<=122?bg:surface);
    FillRect(dc,&d->rcItem,fill);DeleteObject(fill);
    bool press=d->itemState&ODS_SELECTED;
    if(id==122){
        wchar_t text[40]{};GetWindowTextW(d->hwndItem,text,40);
        bool ready=!updates::ready.tag.empty();
        box(dc,0,0,126,40,16,press?field:ready?RGB(61,53,89):chip,ready?accent:line);
        label(dc,0,4,126,text,4,ready?accent:ink,DT_CENTER);
    }else if(id==121){
        box(dc,0,0,124,40,16,press?field:chip,line);
        label(dc,0,4,124,advanced?L"返回基础设置":L"快捷键与场景",4,accent,DT_CENTER);
    }else if((id>=101&&id<=103)||(id>=300&&id<=305)){
        bool on=id>=300?flags[id-300]:toggled[id-101];
        label(dc,0,0,50,on?L"开启":L"关闭",1,on?accent:sub,DT_RIGHT);
        auto c=on?accent:RGB(73,75,94);
        box(dc,62,5,44,23,23,c,c);
        c=on?RGB(39,30,68):ink;
        box(dc,on?86:66,9,15,15,15,c,c);
    }else if(id>=200&&id<215){
        wchar_t v[32]{},name[32]{},*end;
        GetWindowTextW(edit[(id-200)/3],v,32);GetWindowTextW(d->hwndItem,name,32);
        double n=wcstod(v,&end);
        bool sel=end!=v&&!*end&&fabs(n-wcstod(presets[id-200],nullptr))<1e-7;
        auto col=press?RGB(77,68,110):sel?RGB(61,53,89):chip;
        box(dc,0,0,78,32,13,col,sel?RGB(112,94,161):col);
        label(dc,0,0,78,name,sel?4:1,sel?RGB(221,209,255):RGB(197,199,218),DT_CENTER);
    }else{
        auto col=press?RGB(162,144,229):accent;
        box(dc,0,0,134,40,17,col,col);label(dc,0,4,134,L"应用设置",4,RGB(31,24,54),DT_CENTER);
    }
    if(d->itemState&ODS_FOCUS){RECT r=d->rcItem;InflateRect(&r,-3,-3);DrawFocusRect(dc,&r);}
    return TRUE;
}
