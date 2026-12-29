#pragma once
namespace sk {
inline int UI::footerY()const{return conflict.empty()?368:412;}
inline void UI::sizePanel(bool anchored,const RECT*proposed){
    bool compact=page==Quick;
    auto r=rc(0,0,compact?480:750,compact?footerY()+56:page==0?520:600);
    frame(r,(DWORD)GetWindowLongPtrW(win,GWL_STYLE)&~(WS_VISIBLE|WS_MINIMIZE),monitorDpi);
    int w=r.right-r.left,h=r.bottom-r.top;
    RECT old{};GetWindowRect(win,&old);
    int x=(old.left+old.right-w)/2,y=(old.top+old.bottom-h)/2;
    if(anchored){x=old.left;y=old.top;}
    if(proposed){x=proposed->left;y=proposed->top;}
    MONITORINFO mi{};mi.cbSize=sizeof(mi);
    auto monitor=proposed?MonitorFromRect(proposed,MONITOR_DEFAULTTONEAREST):MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST);
    if(GetMonitorInfoW(monitor,&mi)){
        auto work=mi.rcWork;
        x=std::max((int)work.left,std::min((int)work.right-w,x));
        y=std::max((int)work.top,std::min((int)work.bottom-h,y));
    }
    SetWindowPos(win,nullptr,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE|(testing?SWP_NOMOVE:0));
    if(compact&&child(PanelMore)){
        SetWindowPos(child(PanelMore),nullptr,px(20),px(footerY()+11),0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER);
        SetWindowPos(child(PanelHide),nullptr,px(373),px(footerY()+11),0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER);
    }
    SetWindowTextW(win,compact?L"S-Keys  ·  Bảng điều khiển":L"S-Keys  ·  Cài đặt khác");
}
inline void UI::panel(){
    button(Vietnamese,L"Tiếng Việt",23,21,215,40);
    button(English,L"Tiếng Anh",242,21,215,40);
    combo(Mode,{L"Telex",L"Telex giản lược",L"VNI",L"Không dấu + gợi ý"},opts.mode,20,106,214);
    combo(Hotkey,{L"Ctrl + Shift",L"Alt + Z",L"Chỉ dùng biểu tượng khay"},opts.switchKey,246,106,214);
    box(Auto,L"Tự sửa khi nhấn Space",opts.autoFix,20,168,440);
    box(Learn,L"Học lỗi thường gặp",opts.learning,20,207,440);
    box(Predict,L"Gợi ý từ tiếp theo",opts.predict,20,246,440);
    box(UnicodeClipboardMode,L"Luôn sử dụng clipboard cho Unicode",opts.unicodeClipboard,20,285,440);
    box(StartWindows,L"Khởi động cùng Windows",!testing&&LoginLaunch::on(),20,324,440);
    button(PanelMore,L"Cài đặt khác",20,footerY()+11,126,34);
    button(PanelHide,L"Đóng",373,footerY()+11,87,34);
}
inline void UI::paintPanel(HDC dc){
    fill(dc,rc(0,0,480,footerY()),SURFACE);
    rounded(dc,rc(20,18,440,46),px(10),MINT);
    text(dc,rc(20,77,214,23),L"Kiểu gõ",INK,bold);
    text(dc,rc(246,77,214,23),L"Phím chuyển",INK,bold);
    fill(dc,rc(20,154,440,1),RULE);
    if(!conflict.empty()){
        rounded(dc,rc(20,359,440,45),px(7),opts.dark?RGB(62,55,40):RGB(255,247,225));
        auto small=makeFont(13);
        text(dc,rc(31,364,418,39),conflict+L" đang chạy. Nên chuyển bộ gõ kia sang E để tránh xử lý phím hai lần.",opts.dark?AMBER:RGB(135,68,16),small,DT_WORDBREAK|DT_NOPREFIX);
        DeleteObject(small);
    }
    fill(dc,rc(0,footerY(),480,1),RULE);
    if(enabled&&!external)text(dc,rc(151,footerY()+11,213,34),L"T · Chỉ thử gõ",MUTED,font,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
}
inline void UI::panelButton(DRAWITEMSTRUCT*d){
    int id=(int)d->CtlID;HDC dc=d->hDC;RECT r=d->rcItem;
    bool language=id==Vietnamese||id==English;
    bool selected=id==PanelHide||(id==Vietnamese&&enabled&&external)||(id==English&&!enabled);
    bool over=d->hwndItem==hoverCtrl;
    COLORREF base=language?MINT:BG;
    fill(dc,r,base);
    if(selected||over)rounded(dc,r,px(7),selected?((d->itemState&ODS_SELECTED)?DEEP:over?mix(TEAL,WHITE,9):TEAL):mix(base,TEAL,10));
    auto fg=selected?WHITE:id==PanelMore?ACCENT:INK;
    text(dc,r,get(id),fg,selected||id==PanelMore?bold:font,DT_SINGLELINE|DT_VCENTER|DT_CENTER|DT_NOPREFIX);
    if(d->itemState&ODS_FOCUS){InflateRect(&r,-3,-3);DrawFocusRect(dc,&r);}
}
}
