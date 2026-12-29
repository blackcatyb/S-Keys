#pragma once
namespace sk {
// Windows 10 builds predating the per-monitor metric APIs retain the system
// frame. Keep the original logical coordinates across repeated DPI changes.
inline int windowScale(HWND h,int fallback){
    using ForWindow=UINT (WINAPI*)(HWND);
    static auto get=reinterpret_cast<ForWindow>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow"));
    auto value=h&&get?get(h):0;
    return value?int(value):fallback;
}
inline int UI::metric(int index,int scale){
    using Metric=int (WINAPI*)(int,UINT);
    static auto fn=reinterpret_cast<Metric>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetSystemMetricsForDpi"));
    return fn?fn(index,scale):GetSystemMetrics(index);
}
inline void UI::frame(RECT&rect,DWORD style,int scale){
    using Frame=BOOL (WINAPI*)(LPRECT,DWORD,BOOL,DWORD,UINT);
    static auto fn=reinterpret_cast<Frame>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"AdjustWindowRectExForDpi"));
    if(!fn||!fn(&rect,style,FALSE,0,scale))AdjustWindowRect(&rect,style,FALSE);
}
inline int UI::fitDpi(int value,const RECT&work){
    RECT border{};
    frame(border,WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,value);
    int width=work.right-work.left-(border.right-border.left);
    int height=work.bottom-work.top-(border.bottom-border.top);
    return std::max(72,std::min({value,width*96/750,height*96/600}));
}
inline void UI::changeDpi(int value,const RECT&proposed){
    if(value<48||value>960)return;
    if(popupActive){
        // The native menu still owns references to the current bitmaps.
        pendingDpi=value;pendingRect=proposed;EndMenu();return;
    }
    MONITORINFO info{};info.cbSize=sizeof(info);
    if(GetMonitorInfoW(MonitorFromRect(&proposed,MONITOR_DEFAULTTONEAREST),&info))
        scaleForMonitor(value,proposed,info.rcWork);
}
inline void UI::scaleForMonitor(int value,const RECT&proposed,const RECT&work){
    int next=fitDpi(value,work);
    if(changingScale||popupActive||(monitorDpi==value&&dpi==next))return;
    changingScale=true;
    bool visible=IsWindowVisible(win),wasEditing=editing;
    editing=true;
    if(visible)SendMessageW(win,WM_SETREDRAW,FALSE,0);
    monitorDpi=value;dpi=next;
#ifndef SK_LIVE
    icons.load(dpi,monitorDpi);
#endif
    auto changeIcon=[](HICON&slot,HICON replacement){
        if(!replacement)return;
        auto old=slot;slot=replacement;
        if(old)DestroyIcon(old);
    };
    changeIcon(logo,loadLogo(px(40),px(40)));
    int small=metric(SM_CXSMICON,value);
    for(int i=0;i<2;i++){
        int side=i?metric(SM_CXICON,value):small;
        auto replacement=loadLogo(side,side);
        if(!replacement)continue;
        SendMessageW(win,WM_SETICON,i?ICON_BIG:ICON_SMALL,(LPARAM)replacement);
        changeIcon(windowIcons[i],replacement);
    }
    for(int i=0;i<3;i++)changeIcon(modeIcons[i],makeTray(i,std::max(16,small)));
    if(ni.hWnd)notify();
    // Do not rebuild the page. Existing text, selections and keyboard focus
    // belong to the controls, including those on an inactive cached tab.
    HFONT oldFont=font,oldBold=bold,oldEdit=editFont;
    font=makeFont(15);bold=makeFont(15,true);editFont=makeFont(20);
    for(auto&entry:placement){
        auto h=entry.first;auto b=entry.second;
        auto previous=(HFONT)SendMessageW(h,WM_GETFONT,0,0);
        auto nextFont=previous==oldEdit?editFont:previous==oldBold?bold:font;
        SendMessageW(h,WM_SETFONT,(WPARAM)nextFont,FALSE);
        SetWindowPos(h,nullptr,px(b.x),px(b.y),px(b.w),px(b.h),SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOREDRAW);
        auto cls=classOf(h);
        if(cls==L"combobox")SendMessageW(h,CB_SETITEMHEIGHT,(WPARAM)-1,px(26));
        if(cls==L"edit"){
            SendMessageW(h,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(px(10),px(8)));
            if(GetWindowLongPtrW(h,GWL_STYLE)&ES_MULTILINE){
                auto box=rc(12,9,b.w-44,b.h-18);SendMessageW(h,EM_SETRECTNP,0,(LPARAM)&box);
            }
        }
    }
    sizePanel(true,&proposed);
    if(visible)SendMessageW(win,WM_SETREDRAW,TRUE,0);
    for(auto old:{oldFont,oldBold,oldEdit})DeleteObject(old);
    if(IsWindowVisible(bubble))display();
    editing=wasEditing;changingScale=false;
    RedrawWindow(win,nullptr,nullptr,RDW_FRAME|RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_ERASE);
}
}
