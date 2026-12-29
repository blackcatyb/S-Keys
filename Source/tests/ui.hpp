// Only included in the separate QA executable. No external input is intercepted.
void capture(HWND h,const std::string&name){
    RECT area{};GetClientRect(h,&area);int w=area.right,hgt=area.bottom;
    HDC display=GetDC(h),dc=CreateCompatibleDC(display);
    BITMAPINFO info{};auto&b=info.bmiHeader;b.biSize=sizeof(b);b.biWidth=w;b.biHeight=-hgt;
    b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;b.biSizeImage=w*hgt*4;
    void* data=nullptr;
    HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&data,nullptr,0);
    auto previous=SelectObject(dc,bitmap);
    PrintWindow(h,dc,PW_CLIENTONLY);
    GdiFlush();BITMAPFILEHEADER header{};header.bfType=0x4d42;
    header.bfOffBits=sizeof(header)+sizeof(b);header.bfSize=header.bfOffBits+b.biSizeImage;
    std::ofstream out("tmp/build/"+name+".bmp",std::ios::binary);
    out.write((const char*)&header,sizeof(header));out.write((const char*)&b,sizeof(b));
    out.write((const char*)data,b.biSizeImage);
    SelectObject(dc,previous);DeleteObject(bitmap);DeleteDC(dc);ReleaseDC(h,display);
}
#include "latency.hpp"
// Keep popup QA inside this window. End the native modal loop when Windows
// announces the popup, supplying the mouse press left by an outside click.
struct PopupCheck {
    int opened=0,withIcon=0,panelPairs=0,trayPairs=0;
    static LRESULT CALLBACK observe(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR ref){
        if(m==WM_INITMENUPOPUP&&u->popupActive){
            auto&check=*reinterpret_cast<PopupCheck*>(ref);
            HMENU menu=(HMENU)w;
            auto bitmap=[&](UINT id)->HBITMAP{
                MENUITEMINFOW item{};item.cbSize=sizeof(item);item.fMask=MIIM_BITMAP;
                return GetMenuItemInfoW(menu,id,FALSE,&item)?item.hbmpItem:nullptr;
            };
            if(u->menuOpen){
                ++check.opened;
                for(UINT id:{102,103,107,105,106})if(bitmap(id))++check.withIcon;
            }
            auto panel=bitmap(Open),exitIcon=bitmap(Quit);
            if(panel&&exitIcon&&panel!=exitIcon&&GetMenuDefaultItem(menu,FALSE,0)==Open&&
               panel==u->icons.bitmaps[NavigationIcons::Popup][NavigationIcons::Panel]&&
               exitIcon==u->icons.bitmaps[NavigationIcons::Popup][NavigationIcons::Exit]){
                if(u->menuOpen)++check.panelPairs;else ++check.trayPairs;
            }
            EndMenu();
            if(u->menuOpen&&check.opened!=2)PostMessageW(u->child(MainMenu),WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(5,5));
        }
        return DefSubclassProc(h,m,w,l);
    }
};
int uiTest(){
    std::ofstream log("tmp/build/ui.log");
    auto h=u->win;
    SetWindowPos(h,nullptr,-12000,-9000,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOZORDER);
    ShowWindow(h,SW_SHOWNOACTIVATE);UpdateWindow(h);
    HWND edit=nullptr;
    int errors=0;
    auto eq=[&](S a,S b){log<<(a==b?"OK   ":"FAIL ")<<utf8(a)<<" / "<<utf8(b)<<std::endl;errors+=a!=b;};
    auto checkIcon=[&](S label,HICON icon,int width,int height){
        ICONINFO info{};BITMAP pixels{};
        if(icon&&GetIconInfo(icon,&info)){
            if(info.hbmColor){GetObjectW(info.hbmColor,sizeof(pixels),&pixels);DeleteObject(info.hbmColor);}
            if(info.hbmMask)DeleteObject(info.hbmMask);
        }
        eq(label+numberText(pixels.bmWidth)+L"x"+numberText(pixels.bmHeight),
           label+numberText(width)+L"x"+numberText(height));
    };
    checkIcon(L"Sidebar ",u->logo,u->px(40),u->px(40));
    checkIcon(L"Window ",(HICON)GetClassLongPtrW(h,GCLP_HICON),GetSystemMetrics(SM_CXICON),GetSystemMetrics(SM_CYICON));
    checkIcon(L"Caption ",(HICON)GetClassLongPtrW(h,GCLP_HICONSM),GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON));
    eq(numberText(u->page),numberText(UI::Quick));
    for(auto title:{L"Text Editor - Word Processor",L" TEXT EDITOR – WORD PROCESSOR ",L"Text Editor: Word Processor",L"Text Editor—Word Processor",L"Text Editor"})
        eq(microEditorTitle(title)?L"V8i editor":L"Miss",L"V8i editor");
    for(auto title:{L"Key-in",L"Text Editor - Help",L"Word Processor",L"Text Editor - Word Processor Help"})
        eq(microEditorTitle(title)?L"Unexpected":L"Excluded",L"Excluded");
    {
        auto pane=CreateWindowExW(0,L"#32770",L"Text Editor - Dialog Box",WS_CHILD,0,0,50,50,h,nullptr,u->inst,nullptr);
        auto native=[&](DWORD flags){
            return CreateWindowExW(0,L"EDIT",L"",WS_CHILD|flags,0,0,20,20,pane,nullptr,u->inst,nullptr);
        };
        auto box=native(ES_MULTILINE);
        for(auto name:{L"Text Editor - Dialog Box",L"Text Editor - WYSIWYG"}){
            SetWindowTextW(pane,name);
            eq(microNative({h,box},L"ustation.exe")?L"CAD editor":L"Miss",L"CAD editor");
        }
        for(auto field:{native(0),native(ES_MULTILINE|ES_READONLY),native(ES_MULTILINE|ES_NUMBER),native(ES_MULTILINE|WS_DISABLED)})
            eq(microNative({h,field},L"ustation.exe")?L"Matched":L"Blocked",L"Blocked");
        eq(microNative({h,box},L"other.exe")?L"Matched":L"Other process",L"Other process");
        auto single=native(0);
        for(auto name:{L"Find/Replace text",L"Text Editor - Line Editor"}){
            SetWindowTextW(pane,name);
            eq(microNative({h,single},L"ustation.exe")?L"CAD text":L"Miss",L"CAD text");
            for(auto style:{ES_READONLY,ES_PASSWORD,ES_NUMBER,WS_DISABLED})
                eq(microNative({h,native(style)},L"ustation.exe")?L"Matched":L"Blocked",L"Blocked");
        }
        eq(formsEdit(L"windowsforms10.edit.app.0.201d787_r24_ad1")?L"Forms":L"Miss",L"Forms");
        eq(formsEdit(L"windowsforms10.editable")?L"Matched":L"Blocked",L"Blocked");
        for(auto title:{L"Name:",L" Description ",L"Ghi chú:",L"Level name",L"Text"})
            eq(microLabel(title)?L"Text label":L"Miss",L"Text label");
        for(auto title:{L"",L"Key-in:",L"Password:",L"Coordinate",L"Height",L"X",L"File name"})
            eq(microLabel(title)?L"Matched":L"Excluded",L"Excluded");
        SetWindowTextW(pane,L"Model Properties");
        eq(microCandidate({h,single},L"ustation.exe")?L"Check label":L"Miss",L"Check label");
        for(auto field:{box,native(ES_NUMBER),native(ES_PASSWORD),native(ES_READONLY)})
            eq(microCandidate({h,field},L"ustation.exe")?L"Matched":L"Blocked",L"Blocked");
        for(auto name:{L"Key-in",L"AccuDraw",L"Coordinates",L"Command",L"Find/Replace text - options"}){
            if(S(name)!=L"Find/Replace text - options"){
                SetWindowTextW(pane,name);
                eq(microCandidate({h,single},L"ustation.exe")?L"Matched":L"Blocked",L"Blocked");
            }
            SetWindowTextW(pane,name);
            for(auto field:{box,single})
                eq(microNative({h,field},L"ustation.exe")?L"Matched":L"CAD command",L"CAD command");
        }
        DestroyWindow(pane);
    }
    Options standard;
    for(S name:{L"mau.exe",L"zalo.exe",L"outlook.exe",L"chrome.exe",L"photoshop.exe",L"excel.exe",L"code.exe"})
        eq(appMode(standard,name),L"V");
    for(S name:{L"",L"consent.exe",L"keepass.exe",L"cmd.exe",L"bitwarden.exe",L"unikeynt.exe"})
        eq(appMode(standard,name),L"E");
    standard.apps[L"mau.exe"]=L"G";eq(appMode(standard,L"mau.exe"),L"G");
    standard.apps[L"mau.exe"]=L"E";eq(appMode(standard,L"mau.exe"),L"E");
    standard.perApp=false;eq(appMode(standard,L"mau.exe"),L"V");
    eq(numberText(imeFamily(L"unikeynt.exe")),L"1");
    eq(numberText(imeFamily(L"evkey64.exe")),L"2");
    eq(numberText(imeFamily(L"evkey32.exe")),L"2");
    eq(numberText(imeFamily(L"unrelated.exe")),L"0");
    // Exercise native classes in the test window, including the Excel grid-to-cell transition.
    for(auto cls:{L"EXCEL7",L"EXCEL6"}){
        WNDCLASSW wc{};wc.lpfnWndProc=DefWindowProcW;wc.lpszClassName=cls;wc.hInstance=u->inst;
        RegisterClassW(&wc);
    }
    auto field=[&](LPCWSTR name,DWORD flags=0){return CreateWindowExW(0,name,L"",WS_CHILD|flags,0,0,16,16,h,nullptr,u->inst,nullptr);};
    auto grid=field(L"EXCEL7"),cell=field(L"EXCEL6"),plain=field(L"EDIT"),secret=field(L"EDIT",ES_PASSWORD);
    auto ro=field(L"EDIT",ES_READONLY),num=field(L"EDIT",ES_NUMBER);
    eq(grid&&cell&&plain&&secret&&ro&&num?L"Created":L"",L"Created");
    eq(directEdit({h,plain})?L"Edit":L"",L"Edit");
    for(auto blocked:{secret,ro,num}){
        eq(directEdit({h,blocked})?L"Edit":L"Blocked",L"Blocked");
        eq(nativePasteField(blocked)?L"Paste":L"Blocked",L"Blocked");
    }
    u->current={h,grid};
    for(wchar_t c:S(L"boo"))u->gridLetter(c);
    eq(u->excelTail,L"boo");eq(u->session.keys,L"boo");
    eq(u->enteringCell({h,cell})?L"Excel":L"",L"Excel");
    eq(u->pendingCell(h,nullptr)?L"pending":L"no",L"pending");
    eq(u->pendingCell(h,cell,true)?L"transition":L"wrong",L"transition");
    eq(u->pendingCell(h,grid,true)?L"grid":L"wrong",L"grid");
    eq(u->pendingCell(h,plain)?L"wrong":L"other control",L"other control");
    eq(u->pendingCell(u->bubble,nullptr)?L"wrong":L"other window",L"other window");
    eq(u->enteringCell({u->bubble,cell})?L"Wrong":L"Other window",L"Other window");
    eq(u->enteringCell({h,plain})?L"Wrong":L"Other edit",L"Other edit");
    u->lastKey-=1000;eq(u->enteringCell({h,cell})?L"Wrong":L"Timeout",L"Timeout");
    eq(u->pendingCell(h,nullptr)?L"wrong":L"expired",L"expired");
    u->gridLetter(L'X');eq(u->excelTail,L"X");u->gridLetter(L'=');eq(u->excelTail,L"");
    u->gridLetter(L'1');eq(u->excelTail,L"");
    u->current={};u->reset();
    for(auto c:{grid,cell,plain,secret,ro,num})DestroyWindow(c);
    for(auto cls:{L"EXCEL7",L"EXCEL6"})UnregisterClassW(cls,u->inst);
    u->conflict.clear();u->opts.learning=true;u->show(UI::Quick);
    eq(u->opts.unicodeClipboard?L"on":L"off",L"off");
    SendMessageW(u->child(UnicodeClipboardMode),BM_CLICK,0,0);
    eq(u->opts.unicodeClipboard?L"on":L"off",L"on");
    SetFocus(u->child(PanelHide));
    capture(h,"panel");
    u->conflict=L"UniKey";u->show(UI::Quick);
    capture(h,"panel-alert");
    u->command(English,0);eq(u->enabled?L"V":L"E",L"E");
    u->command(Vietnamese,0);eq(u->enabled?L"V":L"E",L"V");
    SendMessageW(u->child(Auto),BM_CLICK,0,0);eq(u->opts.autoFix?L"on":L"off",L"off");
    SendMessageW(u->child(Auto),BM_CLICK,0,0);
    eq(u->opts.predict?L"on":L"off",L"on");
    SendMessageW(u->child(Predict),BM_CLICK,0,0);eq(u->opts.predict?L"on":L"off",L"off");
    SendMessageW(u->child(Predict),BM_CLICK,0,0);eq(u->opts.predict?L"on":L"off",L"on");
    u->command(PanelMore,0);eq(numberText(u->page),L"0");
    eq(u->checked(UnicodeClipboardMode)?L"on":L"off",L"on");
    SendMessageW(u->child(UnicodeClipboardMode),BM_CLICK,0,0);
    eq(u->opts.unicodeClipboard?L"on":L"off",L"off");
    u->command(PanelHome,0);eq(numberText(u->page),numberText(UI::Quick));
    eq(u->checked(UnicodeClipboardMode)?L"on":L"off",L"off");
    SendMessageW(u->child(UnicodeClipboardMode),BM_CLICK,0,0);
    u->command(PanelHide,0);eq(IsWindowVisible(h)?L"Open":L"Hidden",L"Hidden");
    ShowWindow(h,SW_SHOWNOACTIVATE);u->command(PanelMore,0);
    edit=u->child(Trial);SetFocus(edit);
    auto input=[&](S str){for(auto c:str)SendMessageW(edit,WM_CHAR,c,1);};
    eq(u->external?L"on":L"off",L"on");
    eq(u->get(101),L"Gợi ý");eq(u->get(104),L"Ứng dụng");
    eq(numberText(u->choice(OutputMode)),L"0");
    for(int n:{1,2,3,0}){
        SendMessageW(u->child(OutputMode),CB_SETCURSEL,n,0);u->command(OutputMode,CBN_SELCHANGE);
        eq(numberText(u->opts.outputMode),numberText(n));
        u->command(OutputMenu+(n+1)%4,BN_CLICKED);
        eq(numberText(u->choice(OutputMode)),numberText((n+1)%4));
    }
    u->command(OutputMenu,0);
    bool micro=u->opts.microClipboard;
    SendMessageW(u->child(MicroClipboardMode),BM_CLICK,0,0);
    eq(u->opts.microClipboard!=micro?L"change":L"wrong",L"change");
    SendMessageW(u->child(MicroClipboardMode),BM_CLICK,0,0);
    u->lastFont=L".VnArial";u->lastEncoding=Encoding::ABC;
    u->opts.unicodeClipboard=false;u->conflict.clear();u->show(0);edit=u->child(Trial);SetFocus(edit);
    input(L"Boor sung hoof sow ddiaj chinhs");
    eq(u->get(Trial),L"Bổ sung hồ sơ địa chính");
    capture(h,"compact");
    HWND mode=u->child(Mode),menu=u->child(MainMenu),other=u->child(101);
    int present=0;
    for(int i=0;i<NavigationIcons::Count;i++){
        int shade=i<NavigationIcons::Book||i==NavigationIcons::Erase?NavigationIcons::Active:NavigationIcons::Popup;
        if(u->icons.loaded&&u->icons.bitmaps[shade][i])present++;
    }
    eq(L"Navigation icons "+numberText(present),L"Navigation icons 11");
    auto validIcon=[](HBITMAP bitmap,int edge){
        BITMAP b{};
        if(!bitmap||!GetObjectW(bitmap,sizeof(b),&b)||!b.bmBits||b.bmBitsPixel!=32||
           b.bmWidth!=edge||b.bmHeight!=edge)return false;
        auto pixels=static_cast<const DWORD*>(b.bmBits);
        int ink=0,clear=0;
        for(int i=0;i<edge*edge;i++){
            auto alpha=pixels[i]>>24;
            if(alpha>128)ink++;
            if(alpha<12)clear++;
        }
        return ink>edge*edge/8&&clear>edge*edge/4;
    };
    for(auto icon:{NavigationIcons::Panel,NavigationIcons::Exit})
        eq(validIcon(u->icons.bitmaps[NavigationIcons::Popup][icon],MulDiv(17,u->monitorDpi,96))?L"Menu alpha":L"Invalid",L"Menu alpha");
    for(auto shade:{NavigationIcons::Active,NavigationIcons::LightBlue,NavigationIcons::Pressed})
        eq(validIcon(u->icons.bitmaps[shade][NavigationIcons::Panel],u->px(22))?L"Panel alpha":L"Invalid",L"Panel alpha");
    {
        int baseDpi=u->monitorDpi;
        RECT original{};GetWindowRect(h,&original);
        RECT roomy{0,0,3840,2100};
        SendMessageW(edit,EM_SETSEL,3,7);
        auto trial=u->get(Trial);
        auto selection=u->choice(Mode);
        SendMessageW(h,WM_DPICHANGED,MAKELONG(120,120),(LPARAM)&original);
        eq(numberText(u->monitorDpi),L"120");
        for(int d:{120,144,192,144,120,96}){
            u->scaleForMonitor(d,original,roomy);
            int pct=MulDiv(d,100,96);
            auto label=L"DPI "+numberText(pct)+L"% ";
            eq(numberText(u->dpi),numberText(d));
            int sm=UI::metric(SM_CXSMICON,d),big=UI::metric(SM_CXICON,d);
            checkIcon(label+L"Caption ",(HICON)SendMessageW(h,WM_GETICON,ICON_SMALL,0),sm,sm);
            checkIcon(label+L"Window ",(HICON)SendMessageW(h,WM_GETICON,ICON_BIG,0),big,big);
            for(auto icon:u->modeIcons)checkIcon(label+L"Tray ",icon,sm,sm);
            for(auto icon:{NavigationIcons::Panel,NavigationIcons::Exit})
                eq(validIcon(u->icons.bitmaps[NavigationIcons::Popup][icon],MulDiv(17,d,96))?label:L"Menu size error",label);
            eq(validIcon(u->icons.bitmaps[NavigationIcons::Active][NavigationIcons::Panel],MulDiv(22,d,96))?label:L"Button size error",label);
            auto prev=u->icons.bitmaps[NavigationIcons::Popup][NavigationIcons::Exit];
            u->scaleForMonitor(d,original,roomy);
            eq(prev==u->icons.bitmaps[NavigationIcons::Popup][NavigationIcons::Exit]?L"Cached":L"Recreated",L"Cached");
            DWORD start=0,stop=0;
            SendMessageW(edit,EM_GETSEL,(WPARAM)&start,(LPARAM)&stop);
            eq(u->get(Trial)==trial&&u->child(Trial)==edit&&start==3&&stop==7&&u->choice(Mode)==selection?L"Kept edit":L"Lost state",L"Kept edit");
            RECT bounds{};GetWindowRect(menu,&bounds);
            eq(numberText(bounds.right-bounds.left),numberText(MulDiv(108,d,96)));
            if(d!=96)capture(h,"scale"+std::to_string(pct));
        }
        eq(UI::fitDpi(192,RECT{0,0,1366,728})<192?L"Fits":L"Clipped",L"Fits");
        SendMessageW(h,WM_DPICHANGED,MAKELONG(baseDpi,baseDpi),(LPARAM)&original);
        eq(numberText(u->monitorDpi),numberText(baseDpi));
        SendMessageW(edit,EM_SETSEL,trial.size(),trial.size());
    }
    PopupCheck check;
    SetWindowSubclass(h,PopupCheck::observe,14,(DWORD_PTR)&check);
    MSG msg{};
    for(int i=0;i<3;i++){
        SendMessageW(menu,BM_CLICK,0,0);
        eq(!u->menuOpen&&!u->popupActive?L"Closed":L"Open",L"Closed");
        eq(PeekMessageW(&msg,menu,WM_LBUTTONDOWN,WM_LBUTTONDOWN,PM_REMOVE)?L"Reopened":L"Dismissed",L"Dismissed");
    }
    u->popupMenu(true);
    RemoveWindowSubclass(h,PopupCheck::observe,14);
    eq(L"Panel menu icon pairs "+numberText(check.panelPairs),L"Panel menu icon pairs 3");
    eq(L"Tray menu icon pairs "+numberText(check.trayPairs),L"Tray menu icon pairs 1");
    eq(L"Menus "+numberText(check.opened),L"Menus 3");
    eq(L"Popup images "+numberText(check.withIcon),L"Popup images 15");
    PostMessageW(other,WM_LBUTTONDOWN,MK_LBUTTON,0);
    PostMessageW(menu,WM_LBUTTONDOWN,MK_LBUTTON,0);
    eq(discardMenuReopen(menu)?L"Blocked":L"Other tab",L"Other tab");
    eq(PeekMessageW(&msg,other,WM_LBUTTONDOWN,WM_LBUTTONDOWN,PM_REMOVE)?L"Forwarded":L"Lost",L"Forwarded");
    eq(PeekMessageW(&msg,menu,WM_LBUTTONDOWN,WM_LBUTTONDOWN,PM_REMOVE)?L"Kept":L"Lost",L"Kept");
    PostMessageW(menu,WM_LBUTTONDBLCLK,MK_LBUTTON,0);
    PostMessageW(menu,WM_LBUTTONUP,0,0);
    PostMessageW(menu,WM_LBUTTONDOWN,MK_LBUTTON,0);
    eq(discardMenuReopen(menu)?L"Double":L"Miss",L"Double");
    eq(PeekMessageW(&msg,menu,WM_LBUTTONUP,WM_LBUTTONUP,PM_REMOVE)?L"Up":L"Lost",L"Up");
    eq(PeekMessageW(&msg,menu,WM_LBUTTONDOWN,WM_LBUTTONDOWN,PM_REMOVE)?L"Next":L"Lost",L"Next");
    u->command(101,0);
    eq(u->checked(DetectEnglish)?L"on":L"off",L"on");
    SendMessageW(u->child(DetectEnglish),BM_CLICK,0,0);
    eq(u->opts.detectEnglish?L"on":L"off",L"off");
    SendMessageW(u->child(DetectEnglish),BM_CLICK,0,0);
    eq(u->opts.detectEnglish?L"on":L"off",L"on");
    u->command(104,0);u->command(100,0);
    eq(u->child(Mode)==mode&&u->child(MainMenu)==menu?L"Reuse":L"Rebuilt",L"Reuse");
    eq(numberText((int)SendMessageW(mode,CB_GETCOUNT,0,0)),L"4");
    eq(u->get(Trial),L"Bổ sung hồ sơ địa chính");
    u->initialPath.clear();
    u->conflict=L"UniKey";u->opts.learning=false;u->show(0);edit=u->child(Trial);SetFocus(edit);
    input(L"boor xung");
    SendMessageW(h,WM_TIMER,2,0);
    capture(h,"page0");
    if(IsWindowVisible(u->bubble))capture(u->bubble,"bubble");
    eq(u->get(Trial),L"bổ xung");
    eq(u->session.items.empty()?L"":u->session.items.at(0).to,L"sung");
    u->opts.learning=true;u->accept(0);eq(u->get(Trial),L"bổ sung");
    eq(numberText((int)u->opts.counts.size()),L"2");
    u->hot(VK_BACK,true,false,false);eq(u->get(Trial),L"bổ xung");
    eq(numberText((int)u->opts.counts.size()),L"0");
    u->command(ResetTest,0);input(L"tris yueej");SendMessageW(h,WM_TIMER,2,0);u->accept(0);eq(u->get(Trial),L"trí tuệ");
    u->command(ResetTest,0);input(L"Tieengs Vieetj");eq(u->get(Trial),L"Tiếng Việt");
    for(bool restore:{false,true}){
        auto old=u->opts.restore;u->opts.restore=restore;
        u->command(ResetTest,0);input(L"w");eq(u->get(Trial),L"ư");
        input(L"w");eq(u->get(Trial),L"w");
        u->command(ResetTest,0);input(L"wngs dungj now test office excel");eq(u->get(Trial),L"ứng dụng now test office excel");
        u->command(ResetTest,0);input(L"now");u->hot(VK_ESCAPE,false,false,true);eq(u->get(Trial),L"nơ");
        eq(u->opts.wordLanguages.at(L"now"),L"v");
        u->command(ResetTest,0);input(L"now");eq(u->get(Trial),L"nơ");
        u->hot(VK_ESCAPE,false,false,true);eq(u->get(Trial),L"now");eq(u->opts.wordLanguages.at(L"now"),L"e");
        u->opts.wordLanguages.clear();
        u->command(ResetTest,0);input(L"please send me a car now thawts now");eq(u->get(Trial),L"please send me a car now thắt nơ");
        eq(u->opts.wordLanguages.empty()?L"none":L"unexpected",L"none");
        u->command(ResetTest,0);input(L"This is a test");eq(u->get(Trial),L"This is a test");
        u->command(ResetTest,0);input(L"w");eq(u->get(Trial),L"ư");
        input(L"e");eq(u->get(Trial),L"we");input(L"b");eq(u->get(Trial),L"web");
        input(L"\b\beb ");eq(u->get(Trial),L"web ");
        input(L"wweb WWW Web WEB website windows ");eq(u->get(Trial),L"web web WWW Web WEB website windows ");
        input(L"tieengs vieetj");eq(u->get(Trial),L"web web WWW Web WEB website windows tiếng việt");
        u->command(ResetTest,0);input(L"nuowcs web truowngf");eq(u->get(Trial),L"nước web trường");
        u->command(ResetTest,0);input(L"w ww uw ow aw uow");eq(u->get(Trial),L"ư w ư ơ ă ươ");
        u->opts.restore=old;
    }
    u->command(ResetTest,0);u->toggle();
    input(L"web wweb www Windows Word test office excel aw ow uw tieengs vieetj");
    eq(u->get(Trial),L"web wweb www Windows Word test office excel aw ow uw tieengs vieetj");
    u->toggle();input(L" dduwowngf");eq(u->get(Trial),L"web wweb www Windows Word test office excel aw ow uw tieengs vieetj đường");
    u->command(ResetTest,0);u->opts.mode=VNI;input(L"d9a6t1");eq(u->get(Trial),L"đất");
    u->command(ResetTest,0);input(L"tie6ng1 vie6t5 bo63 xung ");eq(u->get(Trial),L"tiếng việt bổ sung ");
    SendMessageW(h,WM_TIMER,2,0);eq(u->session.items.empty()?L"":u->session.items[0].to,L"hồ");
    input(L"\b");eq(u->get(Trial),L"tiếng việt bổ xung");
    u->command(ResetTest,0);input(L"xin ");SendMessageW(h,WM_TIMER,2,0);
    if(IsWindowVisible(u->bubble))capture(u->bubble,"prediction");
    auto beforePrediction=u->opts.counts;
    u->hot('1',true,false,false);eq(u->get(Trial),L"xin chào ");
    SendMessageW(h,WM_TIMER,2,0);eq(u->session.items.empty()?L"":u->session.items[0].to,L"bạn");
    input(L"\b");eq(u->get(Trial),L"xin ");eq(u->opts.counts==beforePrediction?L"clear":L"dirty",L"clear");
    input(L"cha2o ");eq(u->get(Trial),L"xin chào ");
    SendMessageW(h,WM_TIMER,2,0);SendMessageW(edit,EM_SETSEL,1,1);u->accept(0);eq(u->get(Trial),L"xin chào ");
    u->command(ResetTest,0);u->opts.mode=Telex;input(L"thuawr ddaats");eq(u->get(Trial),L"thửa đất");
    u->command(ResetTest,0);input(L"boor xung");SendMessageW(h,WM_TIMER,2,0);
    SendMessageW(edit,EM_SETSEL,0,0);u->accept(0);eq(u->get(Trial),L"bổ xung");
    u->command(ResetTest,0);input(L"boor xung ");eq(u->get(Trial),L"bổ sung ");
    input(L"\b");eq(u->get(Trial),L"bổ xung");
    u->command(ResetTest,0);input(L"tris yueej ");eq(u->get(Trial),L"trí tuệ ");
    u->command(TrayAuto,0);u->command(ResetTest,0);input(L"boor xung ");eq(u->get(Trial),L"bổ xung ");
    SendMessageW(h,WM_TIMER,2,0);
    eq(u->session.items.empty()?L"":u->session.items[0].to,L"sung");
    u->command(ResetTest,0);input(L"boor xung z");
    eq(u->pendingHint.shown.empty()?L"Hint cancelled":L"Stale",L"Hint cancelled");
    SendMessageW(h,WM_TIMER,2,0);
    eq(u->session.items.empty()||u->session.items[0].to!=L"sung"?L"Current":L"Stale",L"Current");
    u->command(TrayAuto,0);u->command(TrayExternal,0);eq(u->get(Switch),L"T   Chỉ thử gõ");
    u->command(TrayExternal,0);eq(u->get(Switch),L"V   Tiếng Việt");
    SendMessageW(h,Tray,1,WM_LBUTTONUP);eq(u->get(Switch),L"E   Tiếng Anh");
    SendMessageW(h,Tray,1,WM_LBUTTONUP);eq(u->get(Switch),L"V   Tiếng Việt");
    // Verify both automatic learning paths on a typo outside the fixed list.
    for(int i=0;i<3;i++){
        u->command(ResetTest,0);input(L"nghieejpp");SendMessageW(h,WM_TIMER,2,0);
        eq(u->session.items.empty()?L"":u->session.items.front().to,L"nghiệp");
        u->accept(0);eq(u->get(Trial),L"nghiệp");
    }
    u->command(ResetTest,0);input(L"nghieejpp ");eq(u->get(Trial),L"nghiệp ");
    input(L"\b");eq(u->get(Trial),L"nghiệpp");
    eq(u->lex.learned(u->opts,L"nghiệpp"),L"");
    u->opts.counts.clear();
    for(int i=0;i<3;i++){
        u->command(ResetTest,0);input(L"nghieejpp");SendMessageW(h,WM_TIMER,2,0);
        input(L"\b ");
    }
    eq(u->lex.learned(u->opts,L"nghiệpp"),L"nghiệp");
    u->command(ResetTest,0);input(L"nghieejpp ");eq(u->get(Trial),L"nghiệp ");
    u->command(ResetTest,0);input(L"camx own ");eq(u->get(Trial),L"cảm ơn ");
    u->command(ResetTest,0);
    S target;
    for(int n=0;n<50;n++){input(L"boor xung tris yueej camx own ");target+=L"bổ sung trí tuệ cảm ơn ";}
    eq(u->get(Trial)==target?L"150 instant fixes":L"Lost input",L"150 instant fixes");
    u->command(ResetTest,0);input(L"boor xung");
    SendMessageW(edit,WM_KILLFOCUS,0,0);SendMessageW(edit,WM_SETFOCUS,0,0);input(L" ");
    eq(u->get(Trial),L"bổ xung ");
    u->command(ResetTest,0);
    u->command(101,0);u->command(LanguagePage,BN_CLICKED);
    eq(numberText(u->page),L"12");
    eq(u->checked(SentenceMode)&&u->checked(RememberWord)?L"yes":L"no",L"yes");
    for(int id:{SentenceMode,RememberWord}){
        SendMessageW(u->child(id),BM_CLICK,0,0);
        eq((id==SentenceMode?u->opts.sentenceLanguage:u->opts.rememberLanguage)?L"on":L"off",L"off");
        SendMessageW(u->child(id),BM_CLICK,0,0);
    }
    u->write(LanguageKey,L"Now");u->command(LanguageSave,BN_CLICKED);
    eq(u->opts.wordLanguages[L"now"],L"E");
    u->write(LanguageKey,L"test");SendMessageW(u->child(LanguageChoice),CB_SETCURSEL,1,0);
    u->command(LanguageSave,BN_CLICKED);
    eq(u->opts.wordLanguages[L"test"],L"V");
    eq(numberText((int)u->opts.wordLanguages.count(L"now")),L"0");
    u->command(LanguageNew,BN_CLICKED);
    u->write(LanguageKey,L"wrong@name");u->command(LanguageSave,BN_CLICKED);
    eq(numberText((int)u->opts.wordLanguages.size()),L"1");
    u->write(LanguageKey,L"sksoft");u->command(LanguageSave,BN_CLICKED);
    eq(u->opts.wordLanguages[L"sksoft"],L"E");
    u->opts.wordLanguages[L"now"]=L"v";u->listLanguages(L"now");
    RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE|RDW_UPDATENOW);
    capture(h,"page12");
    u->write(LanguageSearch,L"tes");eq(numberText((int)u->languageRows.size()),L"1");
    u->chooseLanguage(0);u->command(LanguageRemove,BN_CLICKED);
    eq(numberText((int)u->opts.wordLanguages.size()),L"2");
    eq(numberText((int)u->opts.wordLanguages.count(L"test")),L"0");
    u->opts.wordLanguages.clear();u->command(LanguageBack,BN_CLICKED);
    eq(numberText(u->page),L"1");
    for(int i=1;i<=7;i++){
        u->show(i);
        if(i==6){
            eq(u->get(UpdateCheck),L"Kiểm tra cập nhật");
            eq(u->get(UpdateHistory),L"Lịch sử cập nhật");
            u->command(UpdateHistory,BN_CLICKED);
            eq(numberText(u->page),L"14");
            eq(u->get(HistoryLocal).find(L"1.8.11 → 1.8.12")!=S::npos?L"local history":L"",L"local history");
            eq(u->get(HistoryNotes).find(L"Tạm dừng")!=S::npos?L"notes":L"",L"notes");
            eq(u->historyNotes.size()>=13?L"all versions":L"",L"all versions");
            RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE|RDW_UPDATENOW);
            capture(h,"history");
            SendMessageW(u->child(HistoryVersions),CB_SETCURSEL,1,0);
            u->command(HistoryVersions,CBN_SELCHANGE);
            eq(u->get(HistoryNotes).find(L"24 giờ")!=S::npos?L"previous notes":L"",L"previous notes");
            u->command(UpdateBack,BN_CLICKED);
            eq(numberText(u->page),L"6");
            eq(IsWindowVisible(u->child(UpdateInstall))?L"visible":L"hidden",L"hidden");
            eq(u->checked(UpdateAuto)?L"daily":L"off",L"daily");
            SendMessageW(u->child(UpdateAuto),BM_CLICK,0,0);
            eq(u->opts.checkUpdates?L"daily":L"off",L"off");
            SendMessageW(u->child(UpdateAuto),BM_CLICK,0,0);
            eq(u->opts.checkUpdates?L"daily":L"off",L"daily");
            SendMessageW(u->child(UpdateCheck),BM_CLICK,0,0);
            eq(u->updater.busy()?L"network":L"offline",L"offline");
            u->updater.task=std::make_unique<updates::Task>();
            u->updater.task->available=true;u->updater.status=L"Đã tải bản thử  ·  SHA-256 khớp  ·  Chưa ký số";
            u->updateControls();
            eq(IsWindowVisible(u->child(UpdateInstall))?u->get(UpdateInstall):L"missing",L"Cài và mở lại");
            SendMessageW(u->child(UpdateInstall),BM_CLICK,0,0);
            eq(u->updater.restart.waiting()?L"restart":L"no restart",L"no restart");
            u->updater.tag=L"v"+version();u->updater.previous=L"v1.8.11";
            u->updater.notes=updates::plainNotes(asset(34));
            u->updater.progress=100;u->updater.count=L"8,0 / 8,0 MB  ·  100%";
            u->command(UpdateDetails,BN_CLICKED);
            eq(u->get(UpdateLabel),L"Thay đổi trong v"+version());
            eq(u->get(UpdateRestore),L"Khôi phục v1.8.11");
            eq(numberText(int(SendMessageW(u->child(UpdateProgress),PBM_GETPOS,0,0))),L"100");
            eq(u->get(UpdateNotes).find(L"Khôi phục")!=S::npos?L"notes":L"bad",L"notes");
            RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE|RDW_UPDATENOW);
            capture(h,"ready-update");
            u->command(UpdateLater,BN_CLICKED);
            eq(u->opts.deferredRelease,L"v"+version());
            eq(u->updater.ready()?L"ready":L"later",L"later");
            u->updater.task=std::make_unique<updates::Task>();
            u->updater.task->available=true;
            u->command(UpdateSkip,BN_CLICKED);eq(u->opts.skippedRelease,L"v"+version());
            u->opts.skippedRelease.clear();
            u->updater.task=std::make_unique<updates::Task>();
            auto& transfer=*u->updater.task;
            transfer.phase=updates::Phase::Downloading;transfer.package.release.size=8000000;
            transfer.http.received=5040000;
            u->updater.transferStatus(updates::Phase::Downloading);u->updateControls();
            eq(numberText(int(SendMessageW(u->child(UpdateProgress),PBM_GETPOS,0,0))),L"63");
            eq(IsWindowVisible(u->child(UpdatePause))?u->get(UpdatePause):L"",L"Tạm dừng");
            eq(IsWindowVisible(u->child(UpdateInstall))?L"early":L"hidden",L"hidden");
            RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE|RDW_UPDATENOW);
            capture(h,"progress-update");
            SendMessageW(u->child(UpdatePause),BM_CLICK,0,0);
            eq(u->updater.paused()?u->get(UpdatePause):L"",L"Tiếp tục");
            eq(u->get(UpdateCount),L"5,0 / 8,0 MB  ·  63%");
            u->command(UpdateBack,BN_CLICKED);
            eq(u->get(UpdatePause),L"Tiếp tục");
            u->command(UpdateDetails,BN_CLICKED);
            eq(IsWindowVisible(u->child(UpdatePause))?u->get(UpdatePause):L"",L"Tiếp tục");
            RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE|RDW_UPDATENOW);
            capture(h,"paused");
            u->command(UpdatePause,BN_CLICKED);
            eq(u->updater.paused()?L"":u->get(UpdatePause),L"Tạm dừng");
            transfer.http.retryAt=GetTickCount64()+15000;
            u->updater.transferStatus(updates::Phase::Downloading);u->updateControls();
            eq(IsWindowVisible(u->child(UpdateRetry))?u->get(UpdateRetry):L"",L"Thử lại ngay");
            eq(u->get(UpdateInfo).find(L"gián đoạn")!=S::npos?L"retry":L"",L"retry");
            RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE|RDW_UPDATENOW);
            capture(h,"reconnect");
            u->command(UpdateRetry,BN_CLICKED);
            eq(u->updater.waiting()?L"":L"retry now",L"retry now");
            u->command(UpdateCancel,BN_CLICKED);
            eq(transfer.http.cancel&&transfer.http.discard?L"cancel":L"",L"cancel");
            u->updater.stop();
            u->updater.previous.clear();u->updater.progress=0;u->updater.tag.clear();
            u->updater.count.clear();u->updater.notes.clear();u->updater.status.clear();
            u->command(UpdateBack,BN_CLICKED);eq(numberText(u->page),L"6");
            u->updater.stop();u->updater.status.clear();u->updateControls();
            SetFocus(u->child(UpdateCheck));
        }
        if(i==4){
            eq(u->checked(MicroClipboardMode)?L"on":L"off",L"on");
            bool global=u->opts.unicodeClipboard;
            SendMessageW(u->child(MicroClipboardMode),BM_CLICK,0,0);
            eq(!u->opts.microClipboard&&global==u->opts.unicodeClipboard?L"independent":L"wrong",L"independent");
            SendMessageW(u->child(MicroClipboardMode),BM_CLICK,0,0);
            eq(u->opts.microClipboard&&global==u->opts.unicodeClipboard?L"restored":L"wrong",L"restored");
            eq(u->checked(MicroAutomationMode)?L"on":L"off",L"off");
            SendMessageW(u->child(MicroAutomationMode),BM_CLICK,0,0);
            eq(u->opts.microAutomation&&u->opts.microClipboard?L"direct":L"wrong",L"direct");
            SendMessageW(u->child(MicroAutomationMode),BM_CLICK,0,0);
            eq(!u->opts.microAutomation&&u->opts.microClipboard?L"automatic":L"wrong",L"automatic");
            SetFocus(u->child(Apply));
        }
        if(i==3){u->write(ToolInput,L"tiếng Việt");u->command(ToolRun,0);eq(u->get(ToolOutput),L"tiÕng ViÖt");}
        RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE|RDW_UPDATENOW);
        capture(h,"page"+std::to_string(i));
    }
    u->show(5);SendMessageW(u->child(Night),BM_CLICK,0,0);
    eq(u->opts.dark?L"dark":L"light",L"dark");
    for(int i:{0,1,4,5,6,7,13,14}){
        u->show(i);
        RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE|RDW_UPDATENOW);
        capture(h,"page"+std::to_string(i+10));
    }
    HKEY scratch=nullptr;DWORD created=0;
    if(RegCreateKeyExW(HKEY_CURRENT_USER,LoginLaunch::key,0,nullptr,0,KEY_READ|KEY_WRITE,nullptr,&scratch,&created)==ERROR_SUCCESS){
        RegCloseKey(scratch);
        if(created==REG_CREATED_NEW_KEY){
            eq(LoginLaunch::set(true)&&LoginLaunch::on()?L"on":L"",L"on");
            eq(LoginLaunch::set(false)&&!LoginLaunch::on()?L"off":L"",L"off");
            RegDeleteKeyW(HKEY_CURRENT_USER,LoginLaunch::key);
        }
    }
    u->show(UI::Quick);
    capture(h,"dark-panel");
    u->external=false;u->profile=L"E";u->opts.switchKey=0;
    KBDLLHOOKSTRUCT keyEvent{};
    for(auto vk:{VK_LCONTROL,VK_LSHIFT}){keyEvent.vkCode=vk;u->hook(WM_KEYDOWN,keyEvent);}
    u->hook(WM_KEYUP,keyEvent);eq(u->enabled?L"V":L"E",L"E");
    keyEvent.vkCode=VK_LCONTROL;u->hook(WM_KEYUP,keyEvent);
    u->opts.switchKey=1;keyEvent.vkCode=VK_LMENU;u->hook(WM_SYSKEYDOWN,keyEvent);
    keyEvent.vkCode='Z';u->hook(WM_SYSKEYDOWN,keyEvent);eq(u->enabled?L"V":L"E",L"V");
    ShowWindow(h,SW_HIDE);SendMessageW(h,Tray,1,WM_RBUTTONUP);
    eq(IsWindowVisible(h)?L"Open":L"Menu only",L"Menu only");
    u->command(TrayAuto,0);eq(IsWindowVisible(h)?L"Open":L"Hidden",L"Hidden");
    u->command(Open,0);eq(IsWindowVisible(h)?L"Open":L"",L"Open");
    u->opts.counts={{L"@nghiệpp>nghiệp",4},{L"@thuếế>thuế",1},{L"~dấu",9}};
    u->show(1);u->command(Learned,0);
    eq(numberText((int)u->lessonRows.size()),L"2");
    capture(h,"learned-list");
    u->write(LearnFilter,L"nghiep");eq(u->get(LearnFrom),L"nghiệpp");
    u->write(LearnTo,L"1234");u->command(LearnSave,0);
    eq(numberText(u->opts.counts.at(L"@nghiệpp>nghiệp")),L"4");
    u->command(LearnRevert,0);eq(u->get(LearnTo),L"nghiệp");
    u->enabled=true;u->opts.mode=Telex;
    SendMessageW(u->child(LearnFrom),EM_SETSEL,0,-1);
    for(auto c:S(L"nghieejppp"))SendMessageW(u->child(LearnFrom),WM_CHAR,c,1);
    eq(u->get(LearnFrom),L"nghiệppp");u->command(LearnSave,0);
    eq(u->lex.learned(u->opts,L"nghiệppp"),L"nghiệp");
    eq(u->lex.learned(u->opts,L"nghiệpp"),L"");
    u->command(LearnPause,0);eq(u->lex.learned(u->opts,L"nghiệppp"),L"");
    eq(u->get(LearnPause),L"Bật lại");
    capture(h,"learned-pause");
    u->command(LearnDelete,0);eq(numberText((int)u->lessonRows.size()),L"1");
    u->command(LearnUndo,0);eq(numberText((int)u->lessonRows.size()),L"2");
    eq(u->get(LearnPause),L"Bật lại");eq(numberText(u->opts.counts.at(u->selectedLesson)),L"4");
    u->command(LearnPause,0);eq(u->lex.learned(u->opts,L"nghiệppp"),L"nghiệp");
    u->command(LearnDelete,0);
    eq(numberText(u->opts.counts.at(L"~dấu")),L"9");
    capture(h,"learned");
    u->command(LearnBack,0);eq(numberText(u->page),L"1");
    for(auto id:{L"typingArea",L"shippingAddress",L"stopping",L"shoppingCart"})eq(privateField(id)?L"protected":L"text",L"text");
    for(auto id:{L"otp1",L"pin1",L"OTP",L"pinCode",L"mật khẩu",L"one-time-code"})eq(privateField(id)?L"protected":L"text",L"protected");
    // Web editors can expose NBSP instead of the ordinary Space key.
    auto verify=[&](bool condition,S name){eq(condition?name:L"failed",name);};
    for(auto surface:{L"chrome_widgetwin_1",L"chrome_renderwidgethosthwnd",L"mozillawindowclass",L"webkitwebview"})
        verify(webSurface(L"custom",surface,L"",L""),L"Web engine without executable list");
    for(auto framework:{L"chrome",L"firefox",L"webkit",L"gecko",L"chromium"})
        verify(webSurface(L"unknown",L"renderer",framework,L""),L"UIA web engine");
    verify(webSurface(L"unknown",L"renderer",L"custom",L"searchbox"),L"Search by role");
    verify(!webSurface(L"unknown",L"button",L"win32",L"button"),L"Exclude ordinary button");
    verify(!extendedTextControl(UIA_ButtonControlTypeId,L"textbox",true,true),L"Reject button despite role");
    verify(!extendedTextControl(UIA_PaneControlTypeId,L"",false,false),L"Reject unknown pane");
    verify(extendedTextControl(UIA_PaneControlTypeId,L"",false,true),L"V8i automation pane");
    verify(extendedTextControl(UIA_CustomControlTypeId,L"textbox",false,false),L"Custom editor");
    verify(richEdit(L"windowsforms10.richedit50w.app.0.x"),L"WinForms RichEdit");
    verify(!richEdit(L"windowsforms10.button.app.0.x"),L"Ignore WinForms buttons");
    verify(richEditor(L"richinput",L"rich-input empty",L"")==Editor::Zalo,L"Zalo rich input");
    verify(richEditor(L"richinput",L"other",L"")==Editor::Generic,L"Ambiguous id");
    verify(richEditor(L"mobile-composer-prompt",L"",L"")==Editor::ChatGPT,L"ChatGPT guest");
    verify(richEditor(L"prompt-textarea",L"",L"")==Editor::ChatGPT,L"ChatGPT ID");
    verify(richEditor(L"",L"prosemirror prosemirror-focused",L"hỏi chatgpt")==Editor::ChatGPT,L"ChatGPT composer");
    verify(richEditor(L"",L"prosemirror",L"editor")==Editor::Generic,L"Unrelated rich editor");
    BSTR webValue=SysAllocString(L"bổ\u00a0xung");
    verify(sameWebText(L"bổ xung",webValue,Editor::ChatGPT),L"ChatGPT NBSP");
    verify(sameWebText(L"bổ xung",webValue,Editor::Zalo),L"Zalo NBSP");
    verify(!sameWebText(L"bổ sung",webValue,Editor::Zalo),L"Reject stale correction");
    verify(sameWebText(L"bổ xung",webValue,Editor::Web),L"Generic web NBSP");
    verify(sameWebText(L"bổ xung",webValue,Editor::MicroAutomation),L"V8i NBSP");
    verify(!sameWebText(L"bổ xung",webValue,Editor::Generic),L"Strict ordinary editor");
    SysFreeString(webValue);
    DocsRun run;
    verify(!run.matches(L"doc",L"bổ",11),L"No edits without previous typing");
    verify(run.track(L"doc",{L"",L"bổ xung"},100),L"Start Docs run");
    verify(run.matches(L"doc",L"bổ xung",104),L"Same document and suffix");
    verify(!run.matches(L"doc2",L"xung",105),L"Different Docs editor");
    verify(!run.matches(L"doc",L"sung",106),L"Wrong Docs suffix");
    verify(!run.matches(L"doc",L"xung",3100),L"Expire after idle");
    verify(run.track(L"doc",{L"bổ xung",L"bổ sung "},300)&&run.matches(L"doc",L"bổ sung ",302),L"Correct Docs");
    verify(run.track(L"doc",{L"bổ sung ",L"bổ xung"},400)&&run.matches(L"doc",L"bổ xung",410),L"Undo Docs");
    verify(!run.track(L"other",{L"xung",L"sung"},430)&&run.id.empty(),L"Clear cross document state");
    verify(run.track(L"doc",{L"",S(75,L'a')},500)&&run.tail.size()==64,L"Bound Docs run");
    run.clear();verify(run.tail.empty()&&run.id.empty(),L"Clear Docs run");
    u->docsRun.track(L"doc",{L"",L"tiếng"},700);
    u->hot(VK_LEFT,false,false,false);
    verify(u->docsRun.id.empty(),L"Arrow clears Docs run");
    u->docsRun.track(L"doc",{L"",L"việt"},800);
    u->docsInterrupted=true;u->syncDocs();
    verify(!u->docsInterrupted&&u->docsRun.id.empty(),L"Pointer cancels pending Docs correction");
    u->external=true;u->lastStatus=L"chrome.exe   ·   Sẵn sàng gõ tiếng Việt bằng bộ gõ thường.";
    u->show(4);u->command(TSFPage,0);eq(numberText(u->page),L"10");
    eq(u->get(LastApp),u->lastStatus);
    u->command(TSFInstall,0);u->command(TSFRemove,0);eq(u->setupProcess?L"started":L"blocked",L"blocked");
    for(int bits:{64,32})eq(tsf::bundled(fs::path("tmp/build")/tsf::dllName(bits),bits,false)?L"same":L"mismatch",L"same");
    capture(h,"diagnostic");
    u->command(TSFBack,0);eq(numberText(u->page),L"4");
    {
        verify(compareAccess(0,3)==AccessLevel::Unknown&&compareAccess(2,0)==AccessLevel::Unknown,L"Unknown privilege not flagged");
        verify(compareAccess(2,3)==AccessLevel::Higher&&compareAccess(3,2)==AccessLevel::Lower,L"Integrity mismatch both directions");
        verify(windowAccess(h)==AccessLevel::Same,L"Same process integrity");
        {
            auto oldApp=u->app,oldWarning=u->warningApp,oldStatus=u->lastStatus,oldProfile=u->profile;
            auto oldAccess=u->access;auto oldAt=u->warningAt;bool oldEnabled=u->enabled;
            u->enabled=true;u->warningAt=0;u->warningApp.clear();
            for(S name:{L"searchapp.exe",L"searchhost.exe",L"searchui.exe",L"other.exe"}){
                u->app=name;u->access=compareAccess(2,1);
                S mode=appMode(Options{},name);
                u->applyAccessPolicy(mode);
                verify(mode==L"V"&&!u->warningAt&&u->warningApp.empty(),L"Lower target stays enabled without notice: "+name);
            }
            u->app=L"excel.exe";u->profile=L"V";u->lastStatus.clear();
            u->diagnose(false);
            verify(u->lastStatus.find(u->keyboard?L"Excel":L"kết nối bàn phím")!=S::npos,L"Lower target keeps editor diagnostics");
            for(auto level:{AccessLevel::Lower,AccessLevel::Same,AccessLevel::Unknown}){
                u->access=level;S mode=L"G";u->applyAccessPolicy(mode);
                verify(mode==L"G"&&!u->warningAt,L"No warning or change to typing-only mode");
            }
            u->app=L"ustation.exe";u->access=AccessLevel::Higher;S mode=L"E";
            u->applyAccessPolicy(mode);
            verify(!u->warningAt,L"No warning for excluded application");
            u->enabled=false;mode=L"V";u->applyAccessPolicy(mode);
            verify(!u->warningAt,L"No warning when Vietnamese is disabled");
            u->enabled=true;u->applyAccessPolicy(mode);
            verify(mode==L"E"&&u->warningAt&&u->warningApp==u->app,L"Higher target suspends input and warns");
            auto first=u->warningAt;mode=L"G";u->applyAccessPolicy(mode);
            verify(mode==L"E"&&u->warningAt==first,L"Cooldown never re-enables blocked input");
            u->app=oldApp;u->access=oldAccess;u->enabled=oldEnabled;u->profile=oldProfile;
            u->warningAt=oldAt;u->warningApp=oldWarning;u->lastStatus=oldStatus;
        }
        auto initial=u->opts;bool active=u->enabled;
        u->enabled=true;u->opts.rememberInput=true;u->opts.inputMethods.clear();
        u->command(MethodsPage,0);eq(numberText(u->page),L"11");
        verify(u->checked(RememberInput)&&!IsWindowEnabled(u->child(ForgetMethod)),L"No saved method to forget");
        u->command(CheckEditor,0);verify(u->probeUntil!=0,L"Editor check armed");
        u->command(CheckEditor,0);verify(!u->probeUntil,L"Stop editor check");
        u->command(CheckEditor,0);u->probeUntil=1;u->checkEditorResult();
        verify(!u->probeUntil&&u->editorStatus.find(L"Chưa thấy")!=S::npos,L"Probe timeout");
        for(auto route:{L"ustation.exe|edit",L"ustation.exe|v8i"}){
            S name=ends(route,L"|edit")?L"native":L"uia";
            u->recordMethod(route,name,true);u->recordMethod(route,name,true);
        }
        verify(u->methodList.size()==2&&IsWindowEnabled(u->child(ForgetMethod)),L"List two verified methods");
        SendMessageW(u->child(MethodList),CB_SETCURSEL,1,0);
        u->editorStatus=L"Arial  ·  Unicode dựng sẵn\r\nWord Processor  sẵn sàng    ·    UI Automation  sẵn sàng\r\nClipboard có định dạng tương thích";
        u->write(CheckStatus,u->editorStatus);
        u->write(LastApp,L"ustation.exe  ·  MicroStation V8i đang nhập qua Windows UI Automation.");
        RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE|RDW_UPDATENOW);
        capture(h,"methods");
        u->command(ForgetMethod,0);
        verify(u->methodList.size()==1&&u->opts.inputMethods.count(L"ustation.exe|edit"),L"Forget one method only");
        SendMessageW(u->child(RememberInput),BM_CLICK,0,0);
        verify(!u->opts.rememberInput&&u->opts.inputMethods.size()==1,L"Pause retains saved entries");
        SendMessageW(u->child(RememberInput),BM_CLICK,0,0);verify(u->opts.rememberInput,L"Resume discovery");
        u->command(MethodsBack,0);eq(numberText(u->page),L"4");
        u->opts=initial;u->enabled=active;u->methods.trials.clear();u->editorStatus.clear();
    }
    {
        Store trial;
        trial.dir=fs::absolute("tmp/build")/(L"qa-prefs-"+numberText(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
        Options sample,saved;
        {
            PreferenceWriter writer;
            Store bad;bad.dir="relative";
            writer.submit(nullptr,bad,sample);
            eq(writer.drain()?L"Bad path accepted":L"Write failed",L"Write failed");
            for(int i=0;i<40;i++){
                sample.macrosMap[L"demo"]=numberText(i);
                writer.submit(nullptr,trial,sample);
            }
            eq(writer.drain()&&trial.load(saved)?saved.macrosMap[L"demo"]:L"Write failed",L"39");
            sample.macrosMap[L"demo"]=L"closing";
            writer.submit(nullptr,trial,sample);
        }
        eq(trial.load(saved)?saved.macrosMap[L"demo"]:L"Missing save",L"closing");
        std::error_code ec;
        fs::remove(trial.config(),ec);fs::remove(trial.dir,ec);
    }
    measureUI(*u,log);
    DestroyWindow(h);
    return errors;
}
