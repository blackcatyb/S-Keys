#include "desktop.hpp"
#ifdef SK_QA
#include "tests/private_desktop.hpp"
#endif
#include "preferences.hpp"
#include "updates.hpp"
#include "TSF/setup.hpp"
#include "convert.hpp"
#include "word.hpp"
#include "ids.hpp"
#include "shortcuts.hpp"
#include "visual.hpp"
#include "Icon/navigation.hpp"
#include "tray.hpp"
#include <windowsx.h>
#include <uxtheme.h>

namespace sk {
using namespace std::chrono;
static LRESULT CALLBACK styledControl(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
constexpr UINT Tray=WM_APP+1;
COLORREF NAV=RGB(16,46,60),DEEP=RGB(12,37,51),TEAL=RGB(0,111,94),INK=RGB(22,47,60),
 MUTED=RGB(75,100,113),BG=RGB(246,249,250),WHITE=RGB(255,255,255),MINT=RGB(218,242,234),
 RULE=RGB(205,219,224),AMBER=RGB(255,207,106),ACCENT=TEAL,SURFACE=WHITE;
struct Label{S text;int x,y,w,h,size;COLORREF color;bool bold;};
struct UI{
    PaintRuntime graphics;
    NavigationIcons icons,trayMenuIcons;
    bool menuOpen=false;
    bool popupActive=false;
    HINSTANCE inst=GetModuleHandleW(nullptr);
    HWND win=nullptr,bubble=nullptr;
    HFONT font=nullptr,bold=nullptr,editFont=nullptr;
    HBRUSH bg=CreateSolidBrush(BG),paper=CreateSolidBrush(WHITE);
    HWND hoverCtrl=nullptr;
    HICON logo=nullptr,modeIcons[3]{},windowIcons[2]{};
    int monitorDpi=96;
    bool changingScale=false;
    struct Placement {int x,y,w,h;};
    std::map<HWND,Placement> placement;
    RECT pendingRect{};int pendingDpi=0;
    static int fitDpi(int value,const RECT&work);
    static void frame(RECT&rect,DWORD style,int scale);
    static int metric(int index,int scale);
    void scaleForMonitor(int value,const RECT&proposed,const RECT&work);
    void changeDpi(int value,const RECT&proposed);
    HICON loadLogo(int width,int height)const{
        return (HICON)LoadImageW(inst,MAKEINTRESOURCEW(10),IMAGE_ICON,width,height,0);
    }
    static constexpr int Quick=9;
    int dpi=96,page=-1,group=0,hover=-1;
    int footerY()const;
    void panel();
    void sizePanel(bool anchored=false,const RECT*proposed=nullptr);
    void paintPanel(HDC dc);
    void panelButton(DRAWITEMSTRUCT*d);
    bool enabled=true,external=true,testing=false,editing=false,learningDirty=false;
    S conflict;
    DWORD tipThread=0,tipFlags=0;HWND tipField=nullptr;
    HANDLE setupProcess=nullptr;bool installing=false;
    S lastStatus=L"Chưa có ứng dụng nào được kiểm tra.";
    S tipNote=L"Chưa cần cài TSF để dùng bộ gõ thường. TSF chưa hỗ trợ gợi ý nổi và từ điển cá nhân.";
    void clearTip();
    bool syncTip();
    void diagnose(bool usingTip);
    void tipPage();
    void requestTip(bool install);
    void checkTip();
    Options opts;
    UnicodeClipboard clipboard;
    bool clipboardUsed=false,microDirect=false;
    Store store;
    updates::Manager updater;
    updates::Handle resumedMutex;
    S resumeArgs;
    void supportPage();
    void updatesPage();
    List historyNotes;
    void historyPage();
    void logUpdate(const S& row);
    void updateControls();
    void updateTimer();
    void checkUpdate(bool manual);
    void installUpdate();
    PreferenceWriter writer;
    bool saveFailed=false;
    Lexicon lex;
    Converter cv;
    Encoding outputCode=Encoding::Unicode;
    S lastFont;
    Encoding lastEncoding=Encoding::Unicode;
    S outputInfo()const{
        if(opts.outputMode)return L"Đã chọn thủ công";
        if(lastFont.empty())return L"Không rõ phông  ·  Unicode";
        return lastFont.substr(0,18)+L"  →  "+outputModes[1+int(lastEncoding)];
    }
    void selectEncoding(){
        if(local||!enabled||!external||profile==L"E"||!current.field)return;
        bool grid=app==L"excel.exe"&&classOf(current.field)==L"excel7";
        // EXCEL6 inherits the font sampled from the originating cell.
        if(app==L"excel.exe"&&(!grid||excelStart))return;
        auto status=checker.status(current);
        if(!grid&&status!=FieldState::Plain&&status!=FieldState::Typing)return;
        S family=checker.family(current);
        Encoding next=encodingFor(family,opts.outputMode);
        if(next!=outputCode){
            // MSHTML may first report a default font, then the chosen font
            // once the initial ASCII run exists. Keep that verified prefix.
            bool samePrefix=!grid&&session.context.empty()&&!session.undoReady&&
                session.shown==session.keys&&std::all_of(session.shown.begin(),session.shown.end(),[](wchar_t c){return c<128;});
            if(!samePrefix)reset();
            clearTip();outputCode=next;
        }
        lastFont=family;lastEncoding=opts.outputMode?encodingFor(family):next;
    }
    S encoded(const S&s)const{return cv.output(s,outputCode);}
    List lessonRows;
    S selectedLesson,lessonFrom,lessonTo,deletedKey;
    int deletedCount=0;bool deletedPaused=false;
    void modifyLesson(bool undo);
    bool lessonDirty();
    void chooseLesson(int at);
    void listLessons(S selectKey);
    void commitLesson(bool erase);
    void learnedPage();
    List languageRows;
    S selectedLanguage;
    int selectedChoice=0;
    bool languageDirty();
    void languagePage();
    void chooseLanguage(int index);
    void listLanguages(const S&key={});
    void commitLanguage(bool remove);
    bool chooseReading();
    WordWindows docs;
    WordReview review;
    void reviewList(int n=0){
        auto list=child(WordItems);
        SendMessageW(list,LB_RESETCONTENT,0,0);
        for(auto&f:review.findings){
            auto item=L"  "+review.area(f)+L"    ·    "+f.from+L"   →   "+f.to;
            SendMessageW(list,LB_ADDSTRING,0,(LPARAM)item.c_str());
        }
        int count=(int)review.findings.size();
        SendMessageW(list,LB_SETCURSEL,std::min(n,count-1),0);
        write(WordInfo,numberText(count)+L" mục cần xem lại."+(review.limited?L" Đã đạt giới hạn hoặc có vùng chưa đọc được.":L"  Chỉ sửa khi bạn chọn thay."));
    }
    void theme(){
        bool dark=opts.dark;
        NAV=dark?RGB(10,22,36):RGB(18,37,57);
        TEAL=dark?RGB(33,105,208):RGB(0,96,210);
        DEEP=RGB(10,60,144);
        SURFACE=dark?RGB(28,36,49):WHITE;
        BG=page==Quick?(dark?RGB(16,31,46):RGB(242,246,250)):SURFACE;
        INK=dark?RGB(237,243,254):RGB(23,29,39);
        MUTED=dark?RGB(179,197,218):RGB(78,94,113);
        RULE=dark?RGB(73,93,120):RGB(183,195,211);
        MINT=dark?RGB(36,62,94):RGB(227,241,255);
        ACCENT=dark?RGB(150,200,255):RGB(0,87,193);
        DeleteObject(bg);DeleteObject(paper);bg=CreateSolidBrush(BG);paper=CreateSolidBrush(SURFACE);
    }
    Session session;
    FieldCheck checker;
    Target current;
    MethodMemory methods;
    struct Attempt {Target target;S key,route,expected,original;ULONGLONG stamp=0;bool pending=false;};
    Attempt attempt;
    List methodList;
    AccessLevel access=AccessLevel::Unknown;
    S lastMethod,warningApp,editorStatus;
    ULONGLONG warningAt=0,probeUntil=0;
    void methodsPage();
    void refreshMethods();
    void beginEditorCheck();
    void checkEditorResult();
    void applyAccessPolicy(S& mode);
    void recordMethod(const S&key,const S&route,bool verified);
    void observeChange(const Change&ch,const S&key,const S&route,bool checkedBefore);
    void checkAttempt();
    void cancelAttempt(){
        if(attempt.pending)checker.dropReceipt();
        if(!attempt.key.empty()){attempt={};KillTimer(win,8);}
    }
    DocsRun docsRun;
    HHOOK docsMouse=nullptr;
    bool docsInterrupted=false;
    void syncDocs();
    S app,profile,initialPath;
    bool local=false;
    int pendingChoice=-1;
    ULONGLONG lastKey=0;
    HHOOK keyboard=nullptr;
    ULONGLONG lastPoll=0;
    bool reconnectPending=false;
    bool connectKeyboard(bool refresh=false);
    LanguageSwitch shortcut;
#ifdef SK_LIVE
    HOOKPROC fixtureCallback=nullptr;
#endif
    HWINEVENTHOOK focusHook=nullptr;
    UINT trayRebuild=0;
    std::vector<HWND> controls;
    std::vector<Label> labels;
    int contentOffset=0;
    // Only the three fixed-layout tabs share this cache. Detach the ID
    // while hidden so cross-tab checkboxes cannot alias one another.
    std::map<std::pair<int,int>,HWND> tabControls;
    bool cacheDark=false;
    static bool isTab(int p){return p==0||p==1||p==4;}
    std::vector<RECT> choices;
    NOTIFYICONDATAW ni{};
    const List pages={L"Bộ gõ",L"Gợi ý chính tả",L"Từ điển và gõ tắt",L"Chuyển mã",L"Ứng dụng",L"Cài đặt",L"Hỗ trợ",L"Rà soát Word",L"Lỗi đã học",L"",L"TSF và chẩn đoán",L"Phương thức nhập",L"Từ điển Anh – Việt",L"Cập nhật và khôi phục",L"Lịch sử cập nhật"};

    int px(int x)const{return MulDiv(x,dpi,96);}
    RECT rc(int x,int y,int w,int h)const{return {px(x),px(y),px(x+w),px(y+h)};}
    HFONT makeFont(int size,bool b=false)const{return CreateFontW(-px(size),0,0,0,b?600:400,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");}
    void fill(HDC dc,RECT r,COLORREF c){SetDCBrushColor(dc,c);FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));}
    void text(HDC dc,RECT r,const S&s,COLORREF col,HFONT f,UINT flags=DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX){
        auto prev=SelectObject(dc,f);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,col);DrawTextW(dc,s.c_str(),-1,&r,flags);SelectObject(dc,prev);
    }
    HWND child(int id)const{return GetDlgItem(win,id);}
    S get(int id){
        HWND h=child(id);int n=GetWindowTextLengthW(h);S s(n+1,0);
        s.resize(GetWindowTextW(h,s.data(),n+1));return s;
    }
    void write(int id,const S&v){SetWindowTextW(child(id),v.c_str());}
    int choice(int id){return (int)SendMessageW(child(id),CB_GETCURSEL,0,0);}
    bool checked(int id){return SendMessageW(child(id),BM_GETCHECK,0,0)==BST_CHECKED;}
    void msg(S s,bool err=false){MessageBoxW(win,s.c_str(),L"S-Keys",MB_OK|(err?MB_ICONWARNING:MB_ICONINFORMATION));}
    bool ask(S s){return MessageBoxW(win,s.c_str(),L"S-Keys",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES;}
    HWND add(int id,const wchar_t* cls,S str,int x,int y,int w,int h,DWORD style,DWORD ex=0,HFONT f=nullptr){
        auto previous=tabControls.find({page,id});
        if(previous!=tabControls.end()){
            HWND ctrl=previous->second;
            tabControls.erase(previous);
            SetWindowLongPtrW(ctrl,GWLP_ID,id);
            if(wcscmp(cls,L"COMBOBOX")&&get(id)!=str)SetWindowTextW(ctrl,str.c_str());
            controls.push_back(ctrl);
            ShowWindow(ctrl,SW_SHOWNOACTIVATE);
            return ctrl;
        }
        HWND ctrl=CreateWindowExW(ex,cls,str.c_str(),WS_CHILD|WS_VISIBLE|style,px(x+contentOffset),px(y),px(w),px(h),win,(HMENU)(INT_PTR)id,inst,nullptr);
        placement[ctrl]={x+contentOffset,y,w,h};
        SendMessageW(ctrl,WM_SETFONT,(WPARAM)(f?f:font),TRUE);controls.push_back(ctrl);
        if(S(cls)==L"BUTTON"&&(style&BS_TYPEMASK)==BS_OWNERDRAW)SetWindowSubclass(ctrl,styledControl,2,0);
        return ctrl;
    }
    void label(S s,int x,int y,int w=584,int h=24,int sz=15,COLORREF color=INK,bool b=false){labels.push_back({s,x+contentOffset,y,w,h,sz,color,b});}
    void button(int id,S s,int x,int y,int w,int h=36){add(id,L"BUTTON",s,x,y,w,h,BS_OWNERDRAW|WS_TABSTOP,0,bold);}
    void box(int id,S s,bool yes,int x,int y,int w=570){
        auto c=add(id,L"BUTTON",s,x,y,w,28,BS_AUTOCHECKBOX|WS_TABSTOP);
        DWORD_PTR data=0;
        if(GetWindowSubclass(c,styledControl,3,&data)){
            KillTimer(c,42);
            reinterpret_cast<ControlMotion*>(data)->amount=yes?100:0;
        }else{
            if(opts.dark)SetWindowTheme(c,L"",L"");
            SetWindowSubclass(c,styledControl,3,(DWORD_PTR)new ControlMotion{yes?100:0,false});
        }
        SendMessageW(c,BM_SETCHECK,yes?BST_CHECKED:BST_UNCHECKED,0);
    }
    HWND edit(int id,S s,int x,int y,int w,int h,bool ro=false,bool multi=true){
        auto c=add(id,L"EDIT",s,x,y,w,h,WS_TABSTOP|ES_NOHIDESEL|(multi?ES_MULTILINE|ES_WANTRETURN|WS_VSCROLL|ES_AUTOVSCROLL:ES_AUTOHSCROLL)|(ro?ES_READONLY:0),0,id==Trial?editFont:font);
        SendMessageW(c,EM_SETLIMITTEXT,500000,0);
        SendMessageW(c,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(px(10),px(8)));
        if(multi){RECT r=rc(12,9,w-44,h-18);SendMessageW(c,EM_SETRECT,0,(LPARAM)&r);}
        return c;
    }
    void combo(int id,const List&v,int n,int x,int y,int w){
        auto c=add(id,L"COMBOBOX",L"",x,y,w,250,CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL);
        if(SendMessageW(c,CB_GETCOUNT,0,0)==0)for(auto&s:v)SendMessageW(c,CB_ADDSTRING,0,(LPARAM)s.c_str());
        SendMessageW(c,CB_SETCURSEL,n,0);
        SendMessageW(c,CB_SETITEMHEIGHT,(WPARAM)-1,px(26));
        SetWindowSubclass(c,styledControl,4,0);
    }
    void paint(HDC dc){
        RECT r;GetClientRect(win,&r);fill(dc,r,BG);if(page==Quick){paintPanel(dc);return;}
        fill(dc,rc(26,99,698,1),RULE);
        if(page!=0&&page!=1&&page!=4)
            text(dc,rc(464,55,259,41),pages[page],ACCENT,bold,DT_SINGLELINE|DT_RIGHT|DT_VCENTER|DT_NOPREFIX);
        if(page==0){
            if(!conflict.empty()){
                rounded(dc,rc(27,490,696,24),px(5),opts.dark?RGB(62,55,40):RGB(255,247,225));
                auto small=makeFont(14);
                text(dc,rc(37,490,680,24),conflict+L" đang chạy. Chuyển bộ gõ kia sang E để tránh xử lý phím hai lần.",opts.dark?AMBER:RGB(135,68,16),small);
                DeleteObject(small);
            }
        }
        if(page==1)fill(dc,rc(79,451,589,1),RULE);
        for(auto h:controls)if(classOf(h)==L"edit"){
            RECT b{};GetWindowRect(h,&b);MapWindowPoints(nullptr,win,(POINT*)&b,2);
            InflateRect(&b,px(3),px(3));rounded(dc,b,px(6),SURFACE,GetFocus()==h?ACCENT:RULE);
        }
        for(auto&l:labels){
            auto f=makeFont(l.size,l.bold);
            text(dc,rc(l.x,l.y,l.w,l.h),l.text,l.color,f,DT_WORDBREAK|DT_NOPREFIX);DeleteObject(f);
        }
    }
    void drawButton(DRAWITEMSTRUCT*d){
        if(page==Quick){panelButton(d);return;}
        int id=(int)d->CtlID;bool menu=id>=100&&id<108;
        bool active=id==((page==8||page==12)?101:(page==10||page==11)?104:page+100),pressed=d->itemState&ODS_SELECTED;
        bool primary=id==LanguageSave||id==TSFInstall||id==LearnSave||id==Learned||id==Save||id==ToolRun||id==Apply||id==Folder||id==Switch||id==WordScan||id==WordFix||
            id==UpdateInstall||(id==UpdatePause&&!updater.waiting())||id==UpdateRetry||(id==UpdateCheck&&!updater.ready());
        HDC dc=d->hDC;RECT r=d->rcItem;bool over=hoverCtrl==d->hwndItem;
        fill(dc,r,SURFACE);
        if(menu){
            wchar_t icon=id==100?0xE765:id==101?0xE734:0xECA5;
            auto fg=active?ACCENT:INK;
            if(over||pressed)rounded(dc,rc(0,0,(id==104?151:122),40),px(6),pressed?MINT:mix(SURFACE,TEAL,6));
            auto kind=id==100?NavigationIcons::Keyboard:id==101?NavigationIcons::Sparks:NavigationIcons::Apps;
            if(!icons.draw(dc,kind,rc(12,0,31,41),active||over,opts.dark))
                glyph(dc,rc(12,0,31,41),icon,px(19),active?ACCENT:MUTED);
            RECT line=r;line.top=line.bottom-px(active?3:1);
            fill(dc,line,active?TEAL:RULE);
            r.left+=px(51);r.bottom-=px(4);
            auto navFont=makeFont(17,true);
            text(dc,r,get(id),fg,navFont,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
            DeleteObject(navFont);
        }else{
            bool disabled=(d->itemState&ODS_DISABLED)!=0;
            if(disabled)primary=pressed=over=false;
            COLORREF base=disabled?BG:primary?TEAL:id==MainMenu&&!menuOpen?SURFACE:MINT;
            if(id==ResetTest&&icons.loaded)base=over?MINT:SURFACE;
            rounded(dc,r,px(8),pressed?DEEP:over?mix(base,primary?WHITE:TEAL,10):base,id==MainMenu?RULE:CLR_INVALID);
            if(id==MainMenu){
                glyph(dc,rc(7,0,23,34),0xE712,px(16),pressed?WHITE:INK);
                glyph(dc,rc(82,0,20,34),menuOpen?0xE70E:0xE70D,px(11),pressed?WHITE:MUTED);
            }
            if(id==ResetTest&&icons.loaded){
                if(!pressed)icons.draw(dc,NavigationIcons::Erase,rc(3,0,27,32),true,opts.dark);
                r.left+=px(24);
            }
            if(id==PanelHome){
                auto slot=rc(8,0,26,34);
                if(!icons.draw(dc,NavigationIcons::Panel,slot,true,opts.dark,pressed))
                    glyph(dc,slot,0xE72B,px(16),pressed?WHITE:ACCENT);
                r.left+=px(27);
            }
            text(dc,r,get(id),disabled?MUTED:pressed||primary?WHITE:id==MainMenu?INK:ACCENT,bold,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_CENTER);
        }
        if(d->itemState&ODS_FOCUS){InflateRect(&r,-3,-3);DrawFocusRect(d->hDC,&r);}
    }
    S ruleText(){
        switch(group){
            case 0:return lines(opts.macrosMap);
            case 1:return lines(opts.preferences);
            case 2:return listLines(opts.preserve);
            case 3:return listLines(opts.ignore);
            default:return lines(opts.automatic);
        }
    }
    S hint(){
        static const List tips={
            L"Mỗi dòng một mã. Ví dụ  #gcn=Giấy chứng nhận quyền sử dụng đất",
            L"Mỗi dòng một cặp. Ví dụ  phân mền=phần mềm",
            L"Mỗi dòng một từ hoặc cụm cần giữ nguyên. Ví dụ  Nguyễn Văn An",
            L"Mỗi dòng một cặp bỏ qua. Ví dụ  xung=sung",
            L"Chỉ từ sai do bạn khai báo, chưa có trong từ điển. Ví dụ  vbnn=văn bản"};
        return tips[group];
    }
    void show(int n);
    void command(int id,int event);
    void redraw(){
        RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_NOERASE);
    }
    void saveError(){
        saveFailed=true;
        msg(L"Không thể lưu vào "+store.dir.wstring()+L". Hãy đổi sang thư mục có quyền ghi trong Cài đặt.",true);
    }
    void waitForSaves(){
        if(!writer.drain())saveFailed=true;
    }
    bool saveNow(const Options&next){
        waitForSaves();
        if(!store.save(next))return false;
        learningDirty=saveFailed=false;
        return true;
    }
    void finishSaves(){
        if(testing)return;
        waitForSaves();
        if(learningDirty||saveFailed)saveNow(opts);
    }
    void save(){
        if(testing)return;
        try{
            writer.submit(win,store,opts);
            learningDirty=saveFailed=false;
        }catch(...){
            if(!saveNow(opts))saveError();
        }
    }
    void configure();
    void notify(bool first=false);
    void loadMode(){
        // A second IME may be in English mode. Its presence is advisory.
        external=opts.desktop;
        conflict=otherIME();
    }
    S switchText()const{return !enabled?L"E   Tiếng Anh":external?L"V   Tiếng Việt":L"T   Chỉ thử gõ";}
    void syncMode(){
        if(page==0){
            write(Switch,switchText());InvalidateRect(child(Switch),nullptr,TRUE);
            SendMessageW(child(ToggleExternal),BM_SETCHECK,external,0);
        }
        if(page==0||page==1||page==Quick)SendMessageW(child(Auto),BM_SETCHECK,opts.autoFix,0);
        if(page==Quick)redraw();
        notify();
    }
    void toggle();
    void popupMenu(bool fromTray=false);
    void refreshConflict(){
        auto name=otherIME();
        if(conflict==name)return;
        conflict=name;notify();
        if(page==Quick&&!IsIconic(win)){sizePanel();redraw();}
        if(page==0){RECT area=rc(25,488,700,32);InvalidateRect(win,&area,FALSE);}
    }
    void updateTarget();
    // Excel exposes no UIA text range in the in-cell editor. Only accept the
    // single grid -> editor transition caused by a newly typed initial letter.
    HWND excelStart=nullptr,excelGrid=nullptr;
    S excelTail;
    void gridLetter(wchar_t c){
        // Excel can keep the grid focused while it creates the cell editor.
        // Track only the fresh run of letters. Never replace text in the grid.
        if(c>=128||lower(c)==upper(c)){reset();return;}
        if(excelStart!=current.top||GetTickCount64()-lastKey>=250||session.keys.size()>=12)reset();
        // Freeze the grid's last confirmed font while Excel creates EXCEL6.
        // NativeOM may already reject reads in cell-edit mode.
        if(!excelStart)checker.watch({});
        excelStart=current.top;excelGrid=current.field;lastKey=GetTickCount64();
        session.keys+=c;excelTail=session.shown=session.keys;
    }
    // Excel can focus its in-cell editor before making it visible. During
    // that brief interval retain the grid state, without typing into it.
    bool pendingCell(HWND top,HWND field,bool emptySample=false)const{
        return excelStart&&excelStart==top&&current.top==top&&current.field==excelGrid&&
               classOf(excelGrid)==L"excel7"&&GetTickCount64()-lastKey<220&&
               (!field||(emptySample&&field==excelGrid)||(classOf(field)==L"excel6"&&IsChild(top,field)&&
                  (emptySample||!IsWindowVisible(field)||!IsWindowEnabled(field))));
    }
    bool enteringCell(const Target&t)const{
        return excelStart&&excelStart==t.top&&classOf(current.field)==L"excel7"&&classOf(t.field)==L"excel6"&&GetTickCount64()-lastKey<900;
    }
    bool cell()const{return excelStart&&excelStart==current.top&&classOf(current.field)==L"excel6"&&eligible(current);}
    bool canEdit(bool firstKey=false){return app==L"excel.exe"?cell():checker.active(current,firstKey);}
    bool matches(const S&suffix){
        if(app==L"excel.exe")return cell()&&ends(excelTail,suffix);
        if(!docsRun.id.empty()){
            auto id=checker.document(current);
            return !docsInterrupted&&docsMouse&&docsRun.matches(id,suffix,GetTickCount64())&&
                checker.confirm(current,suffix,id)&&!docsInterrupted&&eligible(current);
        }
        if(!checker.confirm(current,encoded(suffix)))return false;
        if(opts.outputMode)return true;
        auto confirmed=checker.family(current);
        auto actual=encodingFor(confirmed);
        if(actual==outputCode)return true;
        // A fast second key can precede the next worker poll. Only the
        // common ASCII prefix may cross a newly resolved font boundary.
        if(!session.context.empty()||suffix.empty()||
           !std::all_of(suffix.begin(),suffix.end(),[](wchar_t c){return c<128;}))return false;
        outputCode=lastEncoding=actual;lastFont=confirmed;
        return true;
    }
    void track(const Change&c){
        if(app!=L"excel.exe"){
            auto id=checker.document(current);
            if(!id.empty()&&(!docsMouse||docsInterrupted||!docsRun.track(id,c,GetTickCount64())))reset();
            return;
        }
        if(!cell())return;
        if(!ends(excelTail,c.from)){reset();return;}
        excelTail.resize(excelTail.size()-c.from.size());excelTail+=c.to;
        if(excelTail.size()>192)excelTail.erase(0,excelTail.size()-192);
    }
    struct DeferredHint {S context,keys,shown;};
    DeferredHint pendingHint;
    void updateHints(){
        if(!pendingHint.shown.empty()){
            if(session.afterSpace&&session.items.empty()&&!session.dismissed){
                auto picks=lex.suggest(opts,pendingHint.context,pendingHint.keys,pendingHint.shown);
                if(!picks.empty()&&(!opts.predict||picks.front().score>=400))session.items=std::move(picks);
            }
            pendingHint={};
        }
        session.update(lex,opts);
    }
    wchar_t selectionSeed=0;
    void reset(){cancelAttempt();selectionSeed=0;pendingHint={};docsRun.clear();docsInterrupted=false;excelStart=excelGrid=nullptr;excelTail.clear();session.reset();pendingChoice=-1;hide();KillTimer(win,2);KillTimer(win,4);}
    void hide(){
        if(IsWindowVisible(bubble))ShowWindow(bubble,SW_HIDE);
        choices.clear();hover=-1;
    }
    void display();
    bool smart(){return local||(profile!=L"G"&&checker.status(current)!=FieldState::Typing);}
    void plan(){
        lastKey=GetTickCount64();hide();
        // Replacing an existing timer resets its deadline without two syscalls.
        if((!session.shown.empty()||session.afterSpace)&&!session.dismissed&&!session.pass&&!session.english&&
           (opts.spell||opts.predict)&&smart())SetTimer(win,2,35,nullptr);
        else KillTimer(win,2);
    }
    bool apply(Change ch,bool strict=false);
    bool accept(int n);
    bool undoChoice(){
        auto pick=session.lastChoice;S learned=session.lesson;bool wasAuto=session.automatic;
        bool ok=apply(session.undo(),true);
        if(ok&&!learned.empty()){lex.untrain(opts,learned,wasAuto);learningDirty=true;}
        if(ok&&!pick.to.empty()&&opts.learning){lex.learn(opts,pick,-1);learningDirty=true;}
        return ok;
    }
    bool hot(int vk,bool alt,bool ctrl,bool shift);
    bool key(wchar_t ch);
    LRESULT hook(UINT msg,const KBDLLHOOKSTRUCT&k);
    LRESULT trialProc(HWND h,UINT m,WPARAM w,LPARAM l);
    LRESULT wnd(HWND h,UINT m,WPARAM w,LPARAM l);
    LRESULT floatWnd(HWND h,UINT m,WPARAM w,LPARAM l);
    int run(int showCmd);
};
inline UI* u=nullptr;
}
#include "learned.hpp"
#include "language_panel.hpp"
#include "support.hpp"
#include "TSF/panel.hpp"
#include "methods_panel.hpp"
#include "panel.hpp"
#include "dpi.hpp"
namespace sk {
static LRESULT CALLBACK styledControl(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR kind,DWORD_PTR data){
    auto state=reinterpret_cast<ControlMotion*>(data);
    if(m==WM_NCDESTROY){
        KillTimer(h,42);RemoveWindowSubclass(h,styledControl,kind);delete state;
        return DefSubclassProc(h,m,w,l);
    }
    if(m==WM_SETCURSOR&&kind!=4){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}
    if(m==WM_MOUSEMOVE&&u->hoverCtrl!=h){
        u->hoverCtrl=h;TRACKMOUSEEVENT ev{sizeof(ev),TME_LEAVE,h,0};TrackMouseEvent(&ev);
        InvalidateRect(h,nullptr,FALSE);
    }
    if(m==WM_MOUSELEAVE){if(u->hoverCtrl==h)u->hoverCtrl=nullptr;InvalidateRect(h,nullptr,FALSE);}
    if(kind==2)return DefSubclassProc(h,m,w,l);
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_TIMER&&w==42&&state){
        int goal=SendMessageW(h,BM_GETCHECK,0,0)==BST_CHECKED?100:0;
        int diff=goal-state->amount;
        state->amount+=std::abs(diff)<=4?diff:diff*2/5;
        if(state->amount==goal)KillTimer(h,42);
        InvalidateRect(h,nullptr,FALSE);return 0;
    }
    if(m==WM_PAINT||m==WM_PRINTCLIENT){
        PAINTSTRUCT ps{};HDC dc=m==WM_PAINT?BeginPaint(h,&ps):(HDC)w;
        RECT r;GetClientRect(h,&r);u->fill(dc,r,SURFACE);
        int id=GetDlgCtrlID(h);bool focused=GetFocus()==h;
        if(kind==3&&state){
            int goal=SendMessageW(h,BM_GETCHECK,0,0)==BST_CHECKED?100:0;
            if(state->amount!=goal){
                BOOL animations=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animations,0);
                if(animations&&!u->testing)SetTimer(h,42,15,nullptr);else state->amount=goal;
            }
            auto shade=mix(u->opts.dark?RGB(86,111,128):RGB(162,178,192),TEAL,state->amount);
            bool right=u->page==UI::Quick;
            if(right){
                rounded(dc,u->rc(405,4,35,20),u->px(11),h==u->hoverCtrl?mix(shade,INK,11):shade);
                rounded(dc,u->rc(408+15*state->amount/100,7,14,14),u->px(8),WHITE);
                r.right-=u->px(46);
            }else{
                auto square=u->rc(1,4,21,21);
                rounded(dc,square,u->px(5),mix(SURFACE,TEAL,state->amount),
                        goal||h==u->hoverCtrl?TEAL:MUTED);
                if(goal)glyph(dc,square,0xE73E,u->px(15),WHITE);
                r.left+=u->px(32);
            }
            u->text(dc,r,u->get(id),INK,u->font,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
            if(focused){InflateRect(&r,-1,-2);DrawFocusRect(dc,&r);}
        }else if(kind==4){
            rounded(dc,r,u->px(7),SURFACE,focused||h==u->hoverCtrl?ACCENT:RULE);
            RECT arrow=r;arrow.left=arrow.right-u->px(34);glyph(dc,arrow,0xE70D,u->px(12),MUTED);
            r.left+=u->px(11);r.right=arrow.left;
            u->text(dc,r,u->get(id),INK,u->font,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
        }
        if(m==WM_PAINT)EndPaint(h,&ps);return 0;
    }
    return DefSubclassProc(h,m,w,l);
}
static LRESULT CALLBACK localInput(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){return u->trialProc(h,m,w,l);}
static LRESULT CALLBACK keyCallback(int n,WPARAM w,LPARAM l){
    if(n==HC_ACTION&&u&&u->hook((UINT)w,*reinterpret_cast<const KBDLLHOOKSTRUCT*>(l)))return 1;
    return CallNextHookEx(nullptr,n,w,l);
}
// During Docs editing only, invalidate the short run on any pointer action.
// Never collect coordinates or button history and never consume mouse input.
static LRESULT CALLBACK docsPointer(int code,WPARAM m,LPARAM l){
    if(code==HC_ACTION&&u&&m!=WM_MOUSEMOVE)u->docsInterrupted=true;
    return CallNextHookEx(nullptr,code,m,l);
}
void UI::syncDocs(){
    S id=checker.document(current);
    bool active=!id.empty()&&enabled&&external&&!local&&profile!=L"E"&&eligible(current);
    if(active&&!docsMouse)docsMouse=SetWindowsHookExW(WH_MOUSE_LL,docsPointer,inst,0);
    if(!active&&docsMouse){UnhookWindowsHookEx(docsMouse);docsMouse=nullptr;}
    if(docsInterrupted||(!docsRun.id.empty()&&(!active||!docsRun.live(id,GetTickCount64()))))reset();
}
static void CALLBACK changedFocus(HWINEVENTHOOK,DWORD,HWND h,LONG,LONG,DWORD,DWORD){
    if(u&&!u->local&&h!=u->bubble){
    HWND foreground=GetForegroundWindow();
    if(h&&GetAncestor(h,GA_ROOT)!=foreground&&h!=foreground)return;
    if(u->excelStart){
        HWND top=GetForegroundWindow();Target t{top,focused(top)};
        // EXCEL7 sometimes delivers its earlier focus event after EXCEL6 is
        // already editing this cell. Check the live caret and original grid.
        if(u->pendingCell(top,t.field)||u->enteringCell(t)||(u->cell()&&(h==t.field||
           (h==u->excelGrid&&GetTickCount64()-u->lastKey<250))))return;
        // Excel may report the grid gaining focus again between the first
        // character and the in-cell editor appearing.
        if(t==u->current&&h==t.field&&classOf(h)==L"excel7"&&GetTickCount64()-u->lastKey<250)return;
    }
    u->reset();u->checker.watch({});u->updateTarget();}
}
void UI::show(int n){
    bool keepHeader=page>=0&&page!=Quick&&n!=Quick;
    bool resize=!keepHeader||((page==0)!=(n==0));
    bool visible=IsWindowVisible(win);
    if(visible)SendMessageW(win,WM_SETREDRAW,FALSE,0);
    auto finish=[&]{
        contentOffset=0;editing=false;
        if(visible)SendMessageW(win,WM_SETREDRAW,TRUE,0);
        RedrawWindow(win,nullptr,nullptr,RDW_FRAME|RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_ERASE);
    };
    int previous=page;
    reset();local=false;editing=true;page=n;
    bool reuse=isTab(previous)&&isTab(n)&&opts.dark==cacheDark;
    if(!reuse){
        for(auto&item:tabControls){placement.erase(item.second);DestroyWindow(item.second);}
        tabControls.clear();
    }
    cacheDark=opts.dark;
    lessonRows.clear();selectedLesson.clear();lessonFrom.clear();lessonTo.clear();
    review=WordReview{};docs=WordWindows{};
    theme();
    hoverCtrl=nullptr;
    // The five fixed buttons stay in the same position and retain keyboard focus.
    for(auto it=controls.begin();it!=controls.end();){
        int id=GetDlgCtrlID(*it);
        if(keepHeader&&(id==PanelHome||id==MainMenu||id==100||id==101||id==104)){++it;continue;}
        if(reuse){
            if(GetFocus()==*it)SetFocus(child(100+n));
            ShowWindow(*it,SW_HIDE);
            SetWindowLongPtrW(*it,GWLP_ID,0);
            tabControls[{previous,id}]=*it;
        }else{placement.erase(*it);DestroyWindow(*it);}
        it=controls.erase(it);
    }
    labels.clear();
    if(resize)sizePanel(keepHeader);
    if(page==Quick){panel();finish();return;}
    if(!keepHeader){
        button(PanelHome,L"Bảng điều khiển",26,13,167,34);
        button(MainMenu,L"Menu",616,13,108,34);
        button(100,L"Bộ gõ",26,55,123,45);
        button(101,L"Gợi ý",160,55,123,45);
        button(104,L"Ứng dụng",294,55,152,45);
    }
    // The secondary tools share a centered, 592-unit content column.
    contentOffset=page==0?0:-145;
    switch(page){
    case 0:{
        label(L"Kiểu gõ",29,117,320,23,17,INK,true);
        label(L"Phím chuyển",398,117,320,23,17,INK,true);
        combo(Mode,{L"Telex",L"Telex giản lược",L"VNI",L"Không dấu + gợi ý"},opts.mode,29,145,323);
        combo(Hotkey,{L"Ctrl + Shift",L"Alt + Z",L"Chỉ dùng biểu tượng khay"},opts.switchKey,398,145,323);
        box(Auto,L"Tự sửa khi nhấn Space",opts.autoFix,29,190,341);
        box(MicroClipboardMode,L"Clipboard Unicode cho MicroStation V8i",opts.microClipboard,398,190,341);
        box(Predict,L"Gợi ý từ tiếp theo",opts.predict,29,225,341);
        box(Modern,L"Đặt dấu kiểu hoà, thuý",opts.modern,398,225,318);
        box(Restore,L"Trả phím cho từ ngoài tiếng Việt",opts.restore,29,260,341);
        box(ToggleExternal,L"Gõ trong ứng dụng khác",external,398,260,319);
        box(UnicodeClipboardMode,L"Luôn sử dụng clipboard cho Unicode",opts.unicodeClipboard,29,295,341);
        box(Learn,L"Học lỗi thường gặp",opts.learning,398,295,319);
        label(L"Bảng mã",29,343,92,25,16,INK,true);
        combo(OutputMode,outputModes,opts.outputMode,125,338,227);
        add(OutputStatus,L"STATIC",outputInfo(),398,344,328,25,SS_LEFT|SS_NOPREFIX|SS_ENDELLIPSIS);
        label(L"Thử gõ",29,390,115,25,17,INK,true);
        button(Switch,switchText(),429,380,142,32);
        button(ResetTest,L"Xóa nội dung",580,380,141,32);
        auto c=edit(Trial,L"",31,422,688,61);
        SetWindowSubclass(c,localInput,1,0);
        break;}
    case 1:
        box(Spell,L"Tự động gợi ý khi nghi gõ sai",opts.spell,225,125);
        box(Completion,L"Hoàn thành tiếng đang gõ",opts.complete,225,162);
        box(Accent,L"Khôi phục dấu cho từ và cụm không dấu",opts.accent,225,199);
        box(Predict,L"Gợi ý từ tiếp theo dựa trên ngữ cảnh sau khi nhấn Space",opts.predict,225,236);
        box(Domain,L"Ưu tiên cụm từ hành chính, địa chính",opts.domain,225,273);
        box(Shortcuts,L"Chọn bằng Alt + 1, Alt + 2, Alt + 3 khi bảng gợi ý đang mở",opts.shortcuts,225,310);
        box(Auto,L"Tự sửa khi nhấn Space theo danh sách có sẵn và quy tắc riêng",opts.autoFix,225,347);
        box(Learn,L"Học lỗi hay gặp và tự sửa sau 3 lần xác nhận",opts.learning,225,384);
        box(DetectEnglish,L"Tự nhận diện tiếng Anh khi bật V",opts.detectEnglish,225,420,366);
        button(LanguagePage,L"Từ điển Anh – Việt",606,415,209,32);
        label((lex.autoPairs.size()==approvedCount?S(L"5.000"):numberText((int)lex.autoPairs.size()))+L" lỗi có sẵn, ví dụ “bổ xung” → “bổ sung”. Esc để giữ nguyên. Backspace ngay sau khi sửa để hoàn tác.",224,461,592,57,15,MUTED);
        button(ClearLearn,L"Xóa thống kê chọn từ",224,525,205);
        button(Examples,L"Xem thống kê",441,525,148);
        button(Learned,L"Quản lý lỗi đã học",601,525,214);break;
    case 8:learnedPage();break;
    case 10:tipPage();break;
    case 11:methodsPage();break;
    case 12:languagePage();break;
    case 13:updatesPage();break;
    case 14:historyPage();break;
    case 2:
        combo(Rules,{L"Bảng gõ tắt",L"Cụm gợi ý riêng",L"Giữ nguyên từ",L"Bỏ qua cặp gợi ý",L"Quy tắc tự sửa"},group,224,126,290);
        box(Macros,L"Bật gõ tắt bằng Space",opts.macros,540,125,270);
        label(hint(),224,172,596,43,14,MUTED);
        edit(Pairs,ruleText(),224,213,591,282);
        button(ShortcutImport,L"Nhập TXT",224,518,122);
        button(ShortcutExport,L"Xuất TXT",360,518,122);
        button(Apply,L"Lưu danh sách",641,518,174);break;
    case 3:{
        List codes={L"Unicode dựng sẵn",L"TCVN3 (ABC)",L"VNI Windows"};
        combo(ToolFrom,codes,0,224,130,230);
        codes.push_back(L"Unicode bỏ dấu");combo(ToolTo,codes,1,482,130,213);
        button(ToolRun,L"Chuyển",708,125,107);
        label(L"Văn bản gốc",224,184,400,24,15,ACCENT,true);edit(ToolInput,L"",224,211,591,119);
        label(L"Xem trước",224,347,400,24,15,ACCENT,true);edit(ToolOutput,L"",224,374,591,119,true);
        add(ToolStatus,L"STATIC",L"Chỉ sao chép khi bạn yêu cầu.",224,512,407,58,SS_LEFT);
        button(CopyResult,L"Sao chép kết quả",653,516,162);break;}
    case 4:
        box(PerApp,L"Áp dụng lựa chọn V, G hoặc E theo tên ứng dụng",opts.perApp,224,124);
        label(L"V   Gõ và gợi ý       G   Chỉ gõ       E   Trả nguyên phím",224,167,590,27,15,ACCENT,true);
        label(L"Tự nhận ô gõ trong mọi ứng dụng và trình duyệt tương thích. Chỉ nhập ngoại lệ, mỗi dòng một tên, ví dụ notepad.exe=G.",224,202,592,53,15,MUTED);
        edit(Pairs,lines(opts.apps),224,261,591,106);
        box(ExcelMode,L"Excel   ·   Nhập mới vào ô, bắt đầu bằng chữ cái",opts.excel,224,378);
        box(CADMode,L"CAD   ·   Cho phép thêm ô Edit và RichEdit nhiều dòng",opts.cad,224,415,600);
        box(MicroClipboardMode,L"MicroStation V8i   ·   Tự bật clipboard Unicode",opts.microClipboard,224,452,591);
        box(MicroAutomationMode,L"Text Editor V8i   ·   Ưu tiên gõ trực tiếp qua Windows",opts.microAutomation,224,489,591);
        button(TSFPage,L"TSF và chẩn đoán",224,526,182);
        button(MethodsPage,L"Phương thức nhập",419,526,207);
        button(Apply,L"Lưu ứng dụng",641,526,174);break;
    case 5:
        label(L"Thư mục dữ liệu",224,127,400,25,16,ACCENT,true);
        edit(Path,store.dir.wstring(),224,163,591,34,true,false);
        button(Folder,L"Đổi thư mục",224,212,156);button(OpenFolder,L"Mở thư mục",396,212,157);
        label(L"Đổi thư mục sẽ sao chép cấu hình hiện tại đến vị trí mới. Bản cũ được giữ lại. S-Keys không lưu dữ liệu dự án trong AppData của hồ sơ Windows.",224,271,588,76,15,MUTED);
        label(L"Sao lưu và khôi phục",224,365,422,27,16,ACCENT,true);
        label(L"Tệp INI gồm thiết lập, từ điển riêng, gõ tắt và các cặp lỗi đã học nếu bạn bật học. Không ghi lại toàn bộ văn bản.",224,405,584,64,15,MUTED);
        button(Export,L"Sao lưu INI",224,488,147);button(Import,L"Khôi phục từ INI",384,488,181);
        box(Night,L"Giao diện tối",opts.dark,642,491,170);
        box(StartWindows,L"Khởi động cùng Windows và thu xuống khay",!testing&&LoginLaunch::on(),224,541,588);break;
    case 6:supportPage();break;
    case 7:
        label(L"Tài liệu đang mở trong Word",224,123,585,24,15,ACCENT,true);
        combo(WordList,{L"Nhấn Tìm tài liệu để liệt kê cửa sổ Word"},0,224,158,425);
        button(WordFind,L"Tìm tài liệu",660,152,155);
        button(WordScan,L"Rà soát",224,206,128);
        add(WordInfo,L"STATIC",L"Chọn tài liệu, sau đó nhấn Rà soát.",371,211,445,48,SS_LEFT);
        add(WordItems,L"LISTBOX",L"",224,263,591,172,WS_TABSTOP|WS_VSCROLL|LBS_NOINTEGRALHEIGHT|LBS_NOTIFY,WS_EX_CLIENTEDGE);
        button(WordGo,L"Đi tới",224,455,120);
        button(WordSkip,L"Bỏ qua",359,455,119);
        button(WordFix,L"Thay mục đã chọn",617,455,198);
        label(L"Dùng các cặp lỗi có sẵn và cụm gợi ý riêng. Kiểm tra lại trong Word trước khi lưu. Có thể nhấn Ctrl + Z trong Word để hoàn tác.",224,515,590,70,14,MUTED);
        break;
    }
    finish();
}

static S fileDialog(HWND owner,const fs::path&dir,bool saving,bool ini){
    wchar_t buf[1024]={};OPENFILENAMEW f{};f.lStructSize=sizeof(f);f.hwndOwner=owner;f.lpstrInitialDir=dir.c_str();
    f.lpstrFile=buf;f.nMaxFile=1024;f.lpstrDefExt=ini?L"ini":L"txt";
    f.lpstrFilter=ini?L"Cấu hình S-Keys\0*.ini\0\0":L"Văn bản UTF-8\0*.txt\0\0";
    f.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT|OFN_PATHMUSTEXIST|(saving?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    return (saving?GetSaveFileNameW(&f):GetOpenFileNameW(&f))?buf:L"";
}
static S chooseFolder(HWND owner){
    Com<IFileDialog> dialog;
    if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog.ptr))))return {};
    dialog->SetOptions(FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_DONTADDTORECENT|FOS_PATHMUSTEXIST);
    dialog->SetTitle(L"Chọn nơi lưu dữ liệu S-Keys");
    if(FAILED(dialog->Show(owner)))return {};
    Com<IShellItem> result;PWSTR value=nullptr;
    if(FAILED(dialog->GetResult(&result.ptr))||FAILED(result->GetDisplayName(SIGDN_FILESYSPATH,&value)))return {};
    S path=value;CoTaskMemFree(value);return path;
}
void UI::configure(){
    shortcut.clear();
    if(page==Quick||page==0)opts.unicodeClipboard=checked(UnicodeClipboardMode);
    if(page==Quick){
        opts.mode=(Method)choice(Mode);opts.switchKey=choice(Hotkey);opts.predict=checked(Predict);
        opts.autoFix=checked(Auto);opts.learning=checked(Learn);
    }
    if(page==0){
        opts.outputMode=choice(OutputMode);opts.microClipboard=checked(MicroClipboardMode);
        opts.predict=checked(Predict);opts.autoFix=checked(Auto);opts.learning=checked(Learn);
        write(OutputStatus,outputInfo());
        opts.mode=(Method)choice(Mode);opts.switchKey=choice(Hotkey);opts.modern=checked(Modern);opts.restore=checked(Restore);external=checked(ToggleExternal);opts.desktop=external;}
    if(page==1){
        opts.spell=checked(Spell);opts.complete=checked(Completion);opts.accent=checked(Accent);
        opts.predict=checked(Predict);opts.domain=checked(Domain);opts.shortcuts=checked(Shortcuts);
        opts.autoFix=checked(Auto);opts.learning=checked(Learn);opts.detectEnglish=checked(DetectEnglish);
    }
    if(page==2)opts.macros=checked(Macros);
    if(page==4){opts.perApp=checked(PerApp);opts.excel=checked(ExcelMode);opts.cad=checked(CADMode);opts.microClipboard=checked(MicroClipboardMode);opts.microAutomation=checked(MicroAutomationMode);}
    if(page==5){opts.dark=checked(Night);show(5);}
    reset();save();syncMode();
}
void UI::command(int id,int event){
    if(editing||updater.restart.waiting())return;
    if(page==14&&id==HistoryVersions&&event==CBN_SELCHANGE){
        int index=choice(HistoryVersions);
        if(index>=0&&size_t(index)<historyNotes.size())write(HistoryNotes,historyNotes[index]);
        return;
    }
    if((page==6||page==13||page==14)&&event==BN_CLICKED){
        if(id==UpdateHistory){show(14);return;}
        if(id==UpdateBack){show(6);return;}
        if(id==UpdatePause||id==UpdateRetry||id==UpdateCancel){
            if(id==UpdatePause)updater.togglePause();
            if(id==UpdateRetry&&updater.waiting())updater.task->http.resumeNow();
            if(id==UpdateCancel)updater.cancelDownload();
            if(updater.task&&updater.downloading())updater.transferStatus(updates::Phase::Downloading);
            if(!testing&&updater.worker.joinable())SetTimer(win,12,100,nullptr);
            updateControls();return;
        }
        if(id==UpdateDetails&&page==6){show(13);return;}
        if(id==UpdateRestore&&page==13&&!testing&&!updater.busy()&&!updater.previous.empty()){
            updater.begin(true,opts,store.dir,true);updateControls();SetTimer(win,12,100,nullptr);return;
        }
        if((id==UpdateSkip||id==UpdateLater)&&page==13&&updater.ready()&&!updater.restoring&&!updater.busy()){
            const bool skip=id==UpdateSkip;
            updates::defer(opts,updater.tag,skip,updates::utcMinute());
            logUpdate((skip?L"Bỏ qua   ":L"Hẹn lại sau 24 giờ   ")+updater.tag);
            updater.stop();updater.progress=0;updater.count.clear();
            updater.status=skip?L"Đã bỏ qua "+updater.tag+L". Kiểm tra thủ công để tải lại.":
                L"Đã hoãn "+updater.tag+L" trong 24 giờ. Bạn vẫn có thể kiểm tra thủ công.";
            save();updateControls();return;
        }
        if(id==UpdateAuto){
            opts.checkUpdates=checked(UpdateAuto);
            if(!opts.checkUpdates&&!updater.manual&&updater.worker.joinable())updater.task->http.cancel=true;
            save();updateControls();
            if(!testing&&!updater.busy())SetTimer(win,12,15000,nullptr);
            return;
        }
        if(id==UpdateCheck){if(!testing&&page==6)show(13);checkUpdate(true);return;}
        if(id==UpdateInstall){installUpdate();return;}
        if(id==UpdateWeb){if(!testing)ShellExecuteW(win,L"open",updates::releases,nullptr,nullptr,SW_SHOWNORMAL);return;}
    }
    auto dirty=[&](){return languageDirty()||lessonDirty()||(child(Pairs)&&get(Pairs)!=(page==2?ruleText():lines(opts.apps)));};
    if(page==4&&(id==TSFPage||id==MethodsPage)&&event==BN_CLICKED){
        if(!dirty()||ask(L"Bỏ thay đổi chưa lưu trong danh sách ứng dụng?"))show(id==MethodsPage?11:10);
        return;
    }
    if(page==11&&event==BN_CLICKED){
        if(id==MethodsBack){show(4);return;}
        if(id==RememberInput){
            opts.rememberInput=checked(RememberInput);methods.trials.clear();reset();save();refreshMethods();return;
        }
        if(id==ForgetMethod){
            int i=choice(MethodList);
            if(i>=0&&i<(int)methodList.size()){
                S key=methodList[i];methods.trials.erase(key);opts.inputMethods.erase(key);
                lastMethod.clear();reset();save();refreshMethods();
            }
            return;
        }
        if(id==CheckEditor){beginEditorCheck();return;}
    }
    if(page==10&&event==BN_CLICKED){
        if(id==TSFBack){show(4);return;}
        if(id==Reconnect){
            reset();clearTip();checker.watch({});shortcut.clear();
            bool ok=connectKeyboard(true);
            write(LastApp,ok?L"Đã kết nối lại bàn phím. Chọn V rồi quay lại ô soạn chữ.":L"Chưa thể kết nối lại bàn phím.");
            return;
        }
        if(id==TSFInstall||id==TSFRemove){requestTip(id==TSFInstall);return;}
    }
    if(page==1&&id==LanguagePage&&event==BN_CLICKED){show(12);return;}
    if(page==12){
        if(id==LanguageBack){command(101,0);return;}
        if(id==LanguageSearch&&event==EN_CHANGE){listLanguages();return;}
        if(id==LanguageList&&event==LBN_SELCHANGE){
            chooseLanguage((int)SendMessageW(child(LanguageList),LB_GETCURSEL,0,0));return;
        }
        if((id==LanguageKey&&event==EN_CHANGE)||(id==LanguageChoice&&event==CBN_SELCHANGE)){
            bool changed=languageDirty();
            EnableWindow(child(LanguageSearch),!changed);
            EnableWindow(child(LanguageList),!changed);
            EnableWindow(child(LanguageRemove),!changed&&!selectedLanguage.empty());
            write(LanguageStatus,changed?L"Lưu để áp dụng. Chọn Làm mới để bỏ thay đổi và nhập từ khác.":L"");
            return;
        }
        if(event==BN_CLICKED){
            if(id==SentenceMode||id==RememberWord){
                opts.sentenceLanguage=checked(SentenceMode);opts.rememberLanguage=checked(RememberWord);
                reset();clearTip();save();return;
            }
            if(id==LanguageNew){chooseLanguage(-1);SetFocus(child(LanguageKey));return;}
            if(id==LanguageRemove||id==LanguageSave){commitLanguage(id==LanguageRemove);return;}
        }
    }
    if(page==8){
        if(id==LearnFilter&&event==EN_CHANGE){listLessons({});return;}
        if((id==LearnFrom||id==LearnTo)&&event==EN_CHANGE){
            bool changed=lessonDirty();
            EnableWindow(child(LearnFilter),!changed);EnableWindow(child(LearnList),!changed);
            EnableWindow(child(LearnUndo),!changed&&!deletedKey.empty());
            EnableWindow(child(LearnPause),!changed&&!selectedLesson.empty());
            EnableWindow(child(LearnDelete),!changed&&!selectedLesson.empty());
            if(changed)write(LearnStatus,L"Lưu thay đổi hoặc chọn Hoàn nguyên để tiếp tục tìm và chọn cặp khác.");
            return;
        }
        if(id==LearnList&&event==LBN_SELCHANGE){chooseLesson((int)SendMessageW(child(id),LB_GETCURSEL,0,0));return;}
        if(event==BN_CLICKED&&(id==LearnPause||id==LearnUndo)){modifyLesson(id==LearnUndo);return;}
        if(id==LearnBack){command(101,0);return;}
        if(event==BN_CLICKED&&(id==LearnSave||id==LearnDelete)){commitLesson(id==LearnDelete);return;}
        if(event==BN_CLICKED&&id==LearnRevert){listLessons(selectedLesson);return;}
    }
    if(id==PanelHome){
        if(dirty()&&!ask(L"Bỏ các thay đổi chưa lưu?"))return;
        if(page==0)initialPath=get(Trial);
        if(page==3&&!get(ToolInput).empty()&&!ask(L"Đóng công cụ và bỏ văn bản chuyển mã đang mở?"))return;
        show(Quick);return;
    }
    if(page==Quick&&event==BN_CLICKED){
        if(id==Vietnamese||id==English){
            if(id==Vietnamese&&!external){opts.desktop=external=true;save();}
            if(enabled!=(id==Vietnamese))toggle();else syncMode();
            return;
        }
        if(id==PanelMore){command(100,0);return;}
        if(id==PanelHide){ShowWindow(win,SW_HIDE);reset();return;}
    }
    if(page==1&&id==Learned&&event==BN_CLICKED){show(8);return;}
    if(id>=100&&id<=107){
        if(id==100+page)return;
        if(page==3&&!get(ToolInput).empty()&&!ask(L"Đóng công cụ và bỏ văn bản chuyển mã đang mở?"))return;
        if(dirty()&&!ask(L"Bỏ các sửa đổi chưa lưu trong danh sách này?"))return;
        if(page==0)initialPath=get(Trial);
        show(id-100);if(page==0)write(Trial,initialPath);return;
    }
    if(id==Rules&&event==CBN_SELCHANGE){
        if(dirty()&&!ask(L"Bỏ thay đổi đang sửa?")){SendMessageW(child(Rules),CB_SETCURSEL,group,0);return;}
        group=choice(Rules);show(2);return;
    }
    if(((id==Mode||id==Hotkey||id==OutputMode)&&event==CBN_SELCHANGE)||
       (event==BN_CLICKED&&((id>=Modern&&id<=Learn)||id==ToggleExternal||id==Macros||id==PerApp||id==ExcelMode||id==CADMode||id==MicroClipboardMode||id==MicroAutomationMode||id==UnicodeClipboardMode||id==Night||id==DetectEnglish))){
        configure();return;
    }
    if(id==WordList&&event==CBN_SELCHANGE){
        review=WordReview{};reviewList();write(WordInfo,L"Nhấn Rà soát để kiểm tra tài liệu đã chọn.");return;
    }
    if(id==WordItems&&event==LBN_DBLCLK){command(WordGo,0);return;}
    if(id>=OutputMenu&&id<OutputMenu+4){
        opts.outputMode=id-OutputMenu;
        if(page==0){SendMessageW(child(OutputMode),CB_SETCURSEL,opts.outputMode,0);write(OutputStatus,outputInfo());}
        reset();clearTip();outputCode=encodingFor({},opts.outputMode);save();notify();return;
    }
    if(id>=TrayMode&&id<TrayMode+4){
        opts.mode=Method(id-TrayMode);reset();save();
        if(child(Mode))SendMessageW(child(Mode),CB_SETCURSEL,opts.mode,0);
        return;
    }
    if(event!=BN_CLICKED||id==Pairs||id==Trial||id==ToolInput||id==ToolOutput)return;
    switch(id){
    case WordFind:{
        docs.refresh();review=WordReview{};reviewList();
        HWND list=child(WordList);SendMessageW(list,CB_RESETCONTENT,0,0);
        for(auto&name:docs.names)SendMessageW(list,CB_ADDSTRING,0,(LPARAM)name.c_str());
        if(!docs.names.empty())SendMessageW(list,CB_SETCURSEL,0,0);
        write(WordInfo,docs.names.empty()?L"Chưa thấy tài liệu Word nào đang mở.":L"Chọn tài liệu, sau đó nhấn Rà soát.");break;}
    case WordScan:{
        int n=choice(WordList);wchar_t title[512]{};
        if(n<0||n>=(int)docs.handles.size()||!GetWindowTextW(docs.handles[n],title,512)||docs.names[n]!=title){
            write(WordInfo,L"Nhấn Tìm tài liệu rồi chọn cửa sổ Word cần kiểm tra.");break;
        }
        auto cursor=SetCursor(LoadCursorW(nullptr,IDC_WAIT));
        bool ok=review.scan(docs.handles[n],lex,opts);
        SetCursor(cursor);reviewList();
        if(!ok)write(WordInfo,L"Không đọc được. Kiểm tra Word, quyền truy cập và thử lại.");
        break;}
    case WordGo:case WordFix:case WordSkip:{
        int n=(int)SendMessageW(child(WordItems),LB_GETCURSEL,0,0);
        if(n<0||n>=(int)review.findings.size())break;
        if(id==WordSkip)review.findings.erase(review.findings.begin()+n);
        else if(!review.action(n,id==WordFix)){
            write(WordInfo,L"Tài liệu đã thay đổi hoặc bị khóa. Hãy rà soát lại.");break;
        }
        if(id!=WordGo)reviewList(n);
        break;}
    case Open:
        if(page!=Quick&&!dirty()&&!(page==3&&!get(ToolInput).empty())){
            if(page==0)initialPath=get(Trial);
            show(Quick);
        }
        if(!IsWindowVisible(win)||IsIconic(win))ShowWindow(win,testing?SW_SHOWNOACTIVATE:SW_RESTORE);
        if(!testing)SetForegroundWindow(win);
        break;
    case Quit:if(!dirty()||ask(L"Thoát và bỏ danh sách chưa lưu?"))DestroyWindow(win);break;
    case Switch:toggle();break;
    case StartWindows:{
        if(testing)break;
        if(!LoginLaunch::set(checked(StartWindows))){
            SendMessageW(child(StartWindows),BM_SETCHECK,LoginLaunch::on(),0);
            msg(L"Không thể đổi thiết lập khởi động. Kiểm tra quyền ghi và đường dẫn tệp S-Keys.exe.",true);
        }
        break;}
    case TraySpell:case TrayMacros:{
        auto& value=id==TraySpell?opts.spell:opts.macros;
        value=!value;
        if(auto c=child(id==TraySpell?Spell:Macros))SendMessageW(c,BM_SETCHECK,value,0);
        reset();save();break;}
    case TrayRules:
        if(dirty()&&!ask(L"Bỏ thay đổi chưa lưu?"))return;
        if(page==0)initialPath=get(Trial);
        group=0;show(2);break;
    case MainMenu:popupMenu();break;
    case TrayExternal:
        opts.desktop=external=!external;reset();save();syncMode();break;
    case TrayAuto:
        opts.autoFix=!opts.autoFix;reset();save();syncMode();break;
    case ClearLearn:if(ask(L"Xóa các cặp lỗi đã học, số lần chọn và thống kê dạng lỗi?")){opts.counts.clear();opts.paused.clear();deletedKey.clear();reset();save();}break;
    case Examples:{
        S s;for(auto&kv:opts.counts){if(s.size()>650){s+=L"\n… Xem đầy đủ trong bản sao lưu INI.";break;}auto key=kv.first;
            if(starts(key,L"@")||starts(key,L"^")){
                bool prediction=key.front()==L'^';
                key.erase(0,1);auto pos=key.find(L'>');if(pos!=S::npos)key.replace(pos,1,L"  →  ");
                if(prediction)key=L"Từ tiếp theo · "+key;
            }
            s+=key+L"   ·   "+numberText(kv.second)+L"\n";}
        msg(s.empty()?L"Chưa ghi nhớ lượt chọn nào.":s);break;}
    case ResetTest:write(Trial,L"");initialPath.clear();reset();SetFocus(child(Trial));break;
    case Apply:{
        Options candidate=opts;Table pairs;int bad=0;auto data=get(Pairs);
        if(page==2&&group==2){
            candidate.preserve.clear();
            for(auto&s:split(data,L'\n')){
                if(s.front()==L'['||s.size()>100||candidate.preserve.size()>=2000){msg(L"Mỗi mục tối đa 100 ký tự, tối đa 2.000 mục và không bắt đầu bằng dấu [.",true);return;}
                candidate.preserve.insert(low(s));
            }
        }else{
            if(!parsePairs(data,pairs,bad,page==4?120:group==0?33:64,group==0?1024:512)){
                msg(L"Kiểm tra mục thứ "+numberText(bad)+L". Cần có dấu =, không trùng khóa, không để trống hoặc vượt giới hạn.",true);return;
            }
            for(auto&kv:pairs){
                if(page==4){
                    kv.second=caps(kv.second);
                    if(!ends(kv.first,L".exe")||(kv.second!=L"V"&&kv.second!=L"G"&&kv.second!=L"E")||blockedApp(kv.first)){
                        msg(L"Ứng dụng bị loại trừ hoặc định dạng sai. Nhập tên.exe=V, G hoặc E.",true);return;}
                }else if(group==0&&(kv.first[0]!=L'#'||kv.first.size()<2||kv.first.find(' ')!=S::npos)){
                    msg(L"Mã gõ tắt bắt đầu bằng #, không có khoảng trắng.",true);return;
                }else if(group==4&&(kv.first.find(' ')!=S::npos||lex.known(kv.first)||kv.second.size()>60)){
                    msg(L"Tự sửa chỉ nhận một tiếng sai chưa có trong từ điển. Dùng Cụm gợi ý riêng cho trường hợp khác.",true);return;
                }
            }
            if(page==4)candidate.apps=pairs;
            else if(group==0)candidate.macrosMap=pairs;
            else if(group==1)candidate.preferences=pairs;
            else if(group==3){candidate.ignore.clear();for(auto&p:pairs)candidate.ignore.insert(p.first+L"="+low(p.second));}
            else candidate.automatic=pairs;
        }
        if(!saveNow(candidate)){msg(L"Chưa lưu được. Kiểm tra thư mục dữ liệu và nội dung.",true);return;}
        opts=std::move(candidate);write(Pairs,page==2?ruleText():lines(opts.apps));msg(L"Đã lưu và áp dụng danh sách.");break;}
    case ToolRun:{
        int loss=0;S result=cv.convert(get(ToolInput),choice(ToolFrom),choice(ToolTo),loss);
        write(ToolOutput,result);write(ToolStatus,loss?L"Có "+numberText(loss)+L" ký tự cần kiểm tra do khác bảng mã hoặc chữ hoa.":L"Đã chuyển "+numberText((int)result.size())+L" ký tự.");break;}
    case CopyResult:
        if(!get(ToolOutput).empty()){SendMessageW(child(ToolOutput),EM_SETSEL,0,-1);SendMessageW(child(ToolOutput),WM_COPY,0,0);write(ToolStatus,L"Đã sao chép kết quả.");}break;
    case Email:ShellExecuteW(win,L"open",L"mailto:vuhason91@gmail.com?subject=S-Keys",nullptr,nullptr,SW_SHOWNORMAL);break;
    case Website:msg(asset(23));break;
    case EnglishLicense:msg(asset(33));break;
    case OpenFolder:ShellExecuteW(win,L"open",store.dir.c_str(),nullptr,nullptr,SW_SHOWNORMAL);break;
    case Folder:{
        auto dest=chooseFolder(win);if(dest.empty())break;
        waitForSaves();
        if(!store.relocate(dest,opts))msg(L"Không thể đổi thư mục. Chọn thư mục ghi được, ngoài AppData của hồ sơ Windows và chưa có S-Keys.ini.",true);
        else{learningDirty=saveFailed=false;write(Path,dest);msg(L"Đã chuyển nơi lưu dữ liệu. Bản cũ được giữ nguyên.");}break;}
    case ShortcutImport:case ShortcutExport:case Import:case Export:{
        bool ini=id==Import||id==Export;bool saving=id==Export||id==ShortcutExport;
        S file=fileDialog(win,store.dir,saving,ini);
        if(file.empty())break;
        if(saving){
            if(low(file)==low(store.config().wstring())||!saveText(file,ini?optionsText(opts):get(Pairs)))msg(L"Không thể ghi. Hãy chọn tệp mới ngoài thư mục AppData của hồ sơ Windows.",true);
        }else{
            S text;if(!readText(file,text)){msg(L"Tệp cần là UTF-8 và nhỏ hơn 2 MB.",true);return;}
            if(!ini){
                S preview;for(auto& s:split(text,L'\n'))preview+=s+L"\r\n";
                write(Pairs,preview);msg(L"Hãy xem trước danh sách. Nhấn Lưu danh sách để kiểm tra và áp dụng.");break;
            }
            Options cand;
            if(!parseOptions(text,cand)){msg(L"Tệp cấu hình không hợp lệ.",true);return;}
            if(ask(L"Thay cấu hình hiện tại bằng bản sao lưu gồm "+numberText((int)cand.macrosMap.size())+L" mã gõ tắt?")){
                if(saveNow(cand)){deletedKey.clear();opts=std::move(cand);methods.trials.clear();lastMethod.clear();reset();loadMode();show(5);notify();msg(L"Đã khôi phục.");}
                else msg(L"Không ghi được tệp cấu hình.",true);
            }
        }break;}
    }
}
void UI::notify(bool first){
    if(testing)return;
    ni.cbSize=sizeof(ni);ni.hWnd=win;ni.uID=1;ni.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
    ni.uCallbackMessage=Tray;ni.hIcon=modeIcons[!enabled?0:external?1:2];
    lstrcpynW(ni.szTip,enabled?(external?(opts.autoFix?L"S-Keys · Tiếng Việt · Tự sửa khi nhấn Space":L"S-Keys · Tiếng Việt · Tự sửa tắt"):L"S-Keys · Chỉ thử gõ · Tắt gõ ngoài"):L"S-Keys · Tiếng Anh",128);
    if(!conflict.empty()&&enabled&&external){
        auto tip=L"S-Keys · Tiếng Việt · "+conflict+L" đang chạy, có thể trùng bộ gõ";
        lstrcpynW(ni.szTip,tip.c_str(),128);
    }
    Shell_NotifyIconW(first?NIM_ADD:NIM_MODIFY,&ni);
}
void UI::toggle(){
    enabled=!enabled;reset();clearTip();
    if(enabled)reconnectPending=true;
    if(!local&&eligible(current)&&app!=L"excel.exe"){
        bool allow=enabled&&profile!=L"E"&&access!=AccessLevel::Higher;
        checker.watch(allow?current:Target{},allow&&methods.preferWindows(opts)&&microText(current,app));
    }
    syncMode();
}
// TrackPopupMenu leaves the dismissing mouse-down in the queue when
// clicked outside. Consume only that event on the actual Menu button.
// A click on another control and the next independent click must survive.
static bool discardMenuReopen(HWND button){
    MSG m{};
    if(!button||!PeekMessageW(&m,nullptr,WM_LBUTTONDOWN,WM_LBUTTONDBLCLK,PM_NOREMOVE))return false;
    if(m.hwnd!=button||(m.message!=WM_LBUTTONDOWN&&m.message!=WM_LBUTTONDBLCLK))return false;
    return PeekMessageW(&m,button,m.message,m.message,PM_REMOVE)!=FALSE;
}
void UI::popupMenu(bool fromTray){
    if(popupActive)return;
    auto menu=CreatePopupMenu(),modes=CreatePopupMenu();
    auto item=[&](int id,const wchar_t*name,bool mark=false){
        AppendMenuW(menu,MF_STRING|(mark?MF_CHECKED:0),id,name);
    };
    auto line=[&](){AppendMenuW(menu,MF_SEPARATOR,0,nullptr);};
    if(!fromTray){item(102,L"Từ điển và gõ tắt…");item(103,L"Công cụ chuyển mã…");item(107,L"Rà soát Word…");item(105,L"Cài đặt và dữ liệu…");item(106,L"Hỗ trợ");line();}
    if(!fromTray){
        icons.attach(menu,102,NavigationIcons::Book);
        icons.attach(menu,103,NavigationIcons::Convert);
        icons.attach(menu,107,NavigationIcons::Review);
        icons.attach(menu,105,NavigationIcons::Settings);
        icons.attach(menu,106,NavigationIcons::Help);
    }
    if(!conflict.empty()){
        S warning=conflict+L" đang chạy";
        AppendMenuW(menu,MF_STRING|MF_GRAYED,0,warning.c_str());line();
    }
    item(TraySpell,L"Gợi ý chính tả",opts.spell);item(TrayAuto,L"Tự sửa bằng Space",opts.autoFix);
    item(TrayMacros,L"Bật gõ tắt",opts.macros);if(!fromTray)item(TrayRules,L"Soạn bảng gõ tắt…");line();
    int i=0;for(auto name:{L"Telex",L"Telex giản lược",L"VNI",L"Không dấu + gợi ý"})
        AppendMenuW(modes,MF_STRING,TrayMode+i++,name);
    CheckMenuRadioItem(modes,TrayMode,TrayMode+3,TrayMode+opts.mode,MF_BYCOMMAND);
    AppendMenuW(menu,MF_POPUP,(UINT_PTR)modes,L"Kiểu gõ");
    auto codes=CreatePopupMenu();
    for(int n=0;n<4;++n)AppendMenuW(codes,MF_STRING,OutputMenu+n,outputModes[n].c_str());
    CheckMenuRadioItem(codes,OutputMenu,OutputMenu+3,OutputMenu+opts.outputMode,MF_BYCOMMAND);
    AppendMenuW(menu,MF_POPUP,(UINT_PTR)codes,L"Bảng mã");
    item(Switch,opts.switchKey==0?L"Tiếng Việt\tCtrl + Shift":opts.switchKey==1?L"Tiếng Việt\tAlt + Z":L"Tiếng Việt",enabled);
    item(TrayExternal,L"Gõ trong ứng dụng khác",external);
    line();item(Open,L"Bảng điều khiển");SetMenuDefaultItem(menu,Open,FALSE);
    item(Quit,L"Thoát S-Keys");
    HWND button=fromTray?nullptr:child(MainMenu);
    POINT p{};GetCursorPos(&p);
    // The notification area may be on a different monitor than the panel.
    int popupScale=fromTray&&!testing?windowScale(WindowFromPoint(p),monitorDpi):monitorDpi;
    auto& actions=popupScale!=monitorDpi&&trayMenuIcons.load(popupScale,popupScale)?trayMenuIcons:icons;
    actions.attach(menu,Open,NavigationIcons::Panel);
    actions.attach(menu,Quit,NavigationIcons::Exit);
    TPMPARAMS pos{};pos.cbSize=sizeof(pos);
    if(button){
        GetWindowRect(button,&pos.rcExclude);
        p={pos.rcExclude.right,pos.rcExclude.bottom+px(3)};
        menuOpen=true;
        RedrawWindow(button,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
    }
    popupActive=true;
    if(!testing)SetForegroundWindow(win);
    UINT flags=TPM_RETURNCMD|TPM_RIGHTBUTTON|(button?TPM_RIGHTALIGN|TPM_NOANIMATION:0);
    int cmd=TrackPopupMenuEx(menu,flags,p.x,p.y,win,button?&pos:nullptr);
    if(button&&IsWindow(button)){
        if(!cmd)discardMenuReopen(button);
        menuOpen=false;
        InvalidateRect(button,nullptr,FALSE);
    }
    popupActive=false;
    DestroyMenu(menu);PostMessageW(win,WM_NULL,0,0);
    if(pendingDpi){int value=pendingDpi;pendingDpi=0;changeDpi(value,pendingRect);}
    if(cmd)command(cmd,0);
}

void UI::display(){
    if(session.items.empty()||!enabled)return hide();
    POINT p={-32000,-32000};
    if(local){
        if(GetFocus()!=child(Trial))return reset();
        GetCaretPos(&p);p.y+=px(28);ClientToScreen(child(Trial),&p);
    }else{
        if(!eligible(current)||!smart())return reset();
        focused(current.top,&p);
        if(p.x==-32000&&!checker.caret(current,p)){GetCursorPos(&p);p.y+=px(25);}
    }
    HDC dc=GetDC(bubble);auto old=SelectObject(dc,bold);
    choices.clear();int x=px(5);
    for(auto&item:session.items){
        SIZE s{};GetTextExtentPoint32W(dc,item.to.c_str(),(int)item.to.size(),&s);
        int w=std::min(px(245),std::max(px(session.items.size()==1?195:109),(int)s.cx+px(opts.shortcuts?73:30)));
        choices.push_back(RECT{x,px(29),x+w,px(67)});x+=w+px(3);
    }
    SelectObject(dc,old);ReleaseDC(bubble,dc);
    int w=x+px(2),h=px(72);
    MONITORINFO mi{};mi.cbSize=sizeof(mi);
    GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi);
    auto work=mi.rcWork;
    if(p.y+h+5>work.bottom)p.y-=h+px(36);
    p.y=std::max(work.top,p.y);p.x=std::max(work.left,std::min(work.right-w,p.x));
    SetWindowPos(bubble,HWND_TOPMOST,p.x,p.y+2,w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    InvalidateRect(bubble,nullptr,FALSE);
}
LRESULT UI::floatWnd(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_PAINT){
        PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);fill(dc,r,RULE);InflateRect(&r,-1,-1);fill(dc,r,SURFACE);
        HFONT f=makeFont(12,true);
        if(!session.items.empty()){
            auto&first=session.items.front();
            auto fix=session.correction(opts,lex);
            S title=first.from.empty()?L"Từ tiếp theo":!fix.to.empty()?L"Space để tự sửa":L"Gợi ý cho “"+first.from+L"”";
            RECT name={px(12),px(1),r.right-px(61),px(28)};
            text(dc,name,title,MUTED,f,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
            text(dc,RECT{r.right-px(59),px(1),r.right-px(9),px(28)},L"Esc  ×",MUTED,f,DT_SINGLELINE|DT_VCENTER|DT_RIGHT);
        }
        for(int i=0;i<(int)choices.size()&&i<(int)session.items.size();++i){
            RECT box=choices[i];bool focus=hover==-1?i==0:i==hover;rounded(dc,box,px(7),focus?TEAL:MINT);
            box.left+=px(10);
            if(opts.shortcuts){text(dc,box,L"Alt+"+numberText(i+1),focus?RGB(202,247,233):ACCENT,f);box.left+=px(44);}
            box.right-=px(7);
            text(dc,box,session.items[i].to,focus?WHITE:INK,bold,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
        }
        DeleteObject(f);EndPaint(h,&ps);return 0;
    }
    if(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN){
        POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)};int idx=-1;
        for(int j=0;j<(int)choices.size();++j)if(PtInRect(&choices[j],p)){idx=j;break;}
        if(m==WM_LBUTTONDOWN&&p.y<px(29)&&!choices.empty()&&p.x>choices.back().right-px(58)){session.dismiss();hide();return 0;}
        if(m==WM_LBUTTONDOWN&&idx>=0){accept(idx);return 0;}
        if(idx!=hover){hover=idx;InvalidateRect(h,nullptr,FALSE);}
        return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
bool UI::connectKeyboard(bool refresh){
    if(keyboard&&!refresh)return true;
    HOOKPROC callback=testing?nullptr:keyCallback;
#ifdef SK_LIVE
    callback=fixtureCallback;
#endif
    if(!callback)return false;
    // Windows can retire the callback if the message loop stalls. Install
    // a replacement before releasing the old handle. Never double-dispatch.
    auto next=SetWindowsHookExW(WH_KEYBOARD_LL,callback,inst,0);
    if(!next)return false;
    auto old=keyboard;keyboard=next;
    if(old&&old!=next)UnhookWindowsHookEx(old);
    reconnectPending=false;
    return true;
}
void UI::updateTarget(){
    if((selectionSeed&&GetTickCount64()-lastKey>1600)||
       (session.keys.size()+session.context.size()+session.undoNew.size()>0&&GetTickCount64()-lastKey>18000))reset();
    HWND top=GetForegroundWindow();
    if(top==win&&GetFocus()==child(Trial)&&child(Trial)){
        clearTip();
        if(!testing&&opts.switchKey!=2)connectKeyboard(reconnectPending);
        return;
    }
    if(local){local=false;reset();}
    Target t;
    if(external&&top&&top!=win&&top!=bubble){
        HWND f=focused(top);
        DWORD pid=0;GetWindowThreadProcessId(top,&pid);
        if(pid&&pid!=GetCurrentProcessId()&&f&&IsWindowEnabled(f)&&IsWindowVisible(f))t={top,f};
    }
    bool freshCell=enteringCell(t);
    if(!(current==t)){
        // Focus and visibility may change between the two Win32 checks.
        // Do not drop a pending first letter on a transient empty sample.
        if(!t.field&&top&&excelStart&&pendingCell(top,focused(top),true))return;
        if(!freshCell){reset();outputCode=encodingFor({},opts.outputMode);}
        if(t.top!=current.top)access=t.top?windowAccess(t.top):AccessLevel::Unknown;
        clipboardUsed=microDirect=false;current=t;app=t.top?processOf(t.top):L"";
    }
    S desired=appMode(opts,app);
    if((isCad(app)&&!microText(t,app)&&!microNative(t,app)&&!microCandidate(t,app)&&(!opts.cad||!cadEditor(t.field)))||(app==L"excel.exe"&&(!opts.excel||classOf(t.top)!=L"xlmain")))desired=L"E";
    applyAccessPolicy(desired);
    if(profile!=desired){profile=desired;reset();}
    const bool allowed=t.field&&profile!=L"E";
    bool sample=app!=L"excel.exe"||(!excelStart&&opts.outputMode==0&&classOf(t.field)==L"excel7");
    checker.watch(allowed&&enabled&&sample?t:Target{},allowed&&enabled&&microText(t,app)&&methods.preferWindows(opts));
    if(allowed&&enabled){
        auto old=lastEncoding;S oldFont=lastFont;
        selectEncoding();
        if(page==0&&(oldFont!=lastFont||old!=lastEncoding))write(OutputStatus,outputInfo());
    }
    if(allowed&&GetAsyncKeyState(VK_LBUTTON)<0){
        POINT pos{};GetCursorPos(&pos);
        if(WindowFromPoint(pos)!=bubble)reset();
    }
    // A mode shortcut must also work over the settings window and the tray.
    // Only the shortcut detector runs outside an approved editor.
    bool need=allowed||opts.switchKey!=2;
    if(need)connectKeyboard(reconnectPending);
    if(!need&&keyboard){shortcut.clear();UnhookWindowsHookEx(keyboard);keyboard=nullptr;}
    if(!allowed&&!local)hide();
    syncDocs();diagnose(syncTip());
    // Excel must receive a physical first key to create the in-cell
    // editor. Resolve a single w only at the matching grid -> edit switch.
    if(freshCell&&allowed&&enabled&&cell()&&opts.mode==Telex&&!opts.preserve.count(L"w")&&
       session.keys==excelTail&&low(excelTail)==L"w"&&GetTickCount64()-lastKey<250){
        session.shown=compose(session.keys,opts.mode,opts.modern);
        apply({excelTail,session.shown},true);
    }
    if(probeUntil)checkEditorResult();
}
bool UI::apply(Change ch,bool strict){
    if(!ch.handle)return false;
    if(ch.from==ch.to){plan();return true;}
    if(local){
        HWND edit=child(Trial);
        if(!edit||edit!=GetFocus()){reset();return false;}
        DWORD begin=0,end=0;SendMessageW(edit,EM_GETSEL,(WPARAM)&begin,(LPARAM)&end);
        if(!ch.from.empty()){
            if(begin!=end||begin<ch.from.size()){reset();return false;}
            S text=get(Trial);if(end>text.size()||text.compare(begin-ch.from.size(),ch.from.size(),ch.from)){reset();return false;}
        }
        compactChange(ch);
        // Show only the finished composition, never the transient selection.
        bool paint=IsWindowVisible(edit)!=FALSE;
        if(paint)SendMessageW(edit,WM_SETREDRAW,FALSE,0);
        SendMessageW(edit,EM_SETSEL,begin-ch.from.size(),end);
        SendMessageW(edit,EM_REPLACESEL,TRUE,(LPARAM)ch.to.c_str());
        if(paint){
            SendMessageW(edit,WM_SETREDRAW,TRUE,0);
            SendMessageW(edit,EM_SCROLLCARET,0,0);
            InvalidateRect(edit,nullptr,TRUE);
        }
    }else{
        if(!eligible(current)||!enabled||!external||profile==L"E"||access==AccessLevel::Higher){reset();return false;}
        bool wordProcessor=microText(current,app);
        bool micro=wordProcessor&&checker.surface(current)!=Editor::MicroAutomation;
        if(!wordProcessor&&!ch.from.empty()&&(strict||!starts(ch.to,ch.from))&&!matches(ch.from)){
            // Word may have capitalized the first letter at sentence start.
            // Reverify the complete phrase before replacing or undoing it.
            // Word treats some legacy glyphs (such as TCVN3 « for ô)
            // as punctuation and capitalizes the initial mid-composition.
            if(app!=L"winword.exe"||upper(ch.from.front())==ch.from.front()||
               (!strict&&outputCode==Encoding::Unicode)){reset();return false;}
            ch.from.front()=upper(ch.from.front());
            if(!matches(ch.from)){reset();return false;}
            if(!ch.to.empty()&&(strict||upper(ch.to.front())==ch.from.front()))ch.to.front()=upper(ch.to.front());
            if(session.automatic){session.undoOld=ch.from;session.undoNew=ch.to;}
        }
        // Keep the composition, suggestions and undo stack in Unicode.
        // Only the verified edit being sent to the application is encoded.
        bool autoMicro=micro&&!opts.outputMode;
        auto surface=checker.surface(current);
        bool native=!wordProcessor&&nativePasteField(current.field)&&checker.status(current)==FieldState::Plain;
        bool web=surface==Editor::Web||surface==Editor::ChatGPT||surface==Editor::Zalo;
        S family=wordProcessor?L"v8i":web?L"web":native?(richEdit(classOf(current.field))?L"rich":L"edit"):L"text";
        bool learn=opts.rememberInput&&app!=L"excel.exe"&&surface!=Editor::Docs&&
                   checker.status(current)==FieldState::Plain&&!(wordProcessor&&opts.microAutomation);
        S routeKey=learn?methodKey(app,family):S{};
        auto preferred=methods.preferred(opts,routeKey);
        Change wire=autoMicro?ch:Change{encoded(ch.from),encoded(ch.to)};
        bool nativeMicro=app==L"ustation.exe"&&!micro&&checker.status(current)==FieldState::Plain&&
            nativePasteField(current.field)&&(microNative(current,app)||microCandidate(current,app));
        bool useClipboard=opts.pasteUnicode(micro||nativeMicro,native);
        // Explicit global paste always takes precedence for compatible edits.
        if(!opts.unicodeClipboard&&(preferred==L"html"||preferred==L"native"||preferred==L"keys"))useClipboard=false;
        bool useNative=(nativeMicro||(native&&!web&&learn))&&(preferred!=L"keys"||opts.unicodeClipboard);
        S route;
        auto clip=useClipboard?&clipboard:nullptr;
        clipboardUsed=false;
        if(wordProcessor){
            bool matched=false;FieldState result=FieldState::Waiting;
            auto commit=[&]{
                return FieldCheck::microRange(current,wire.from,matched,result,&wire.to,clip,win,&clipboardUsed,
                                              nullptr,autoMicro?&cv:nullptr,&outputCode);
            };
            if(!micro||!commit()){
                // A different bridge is only safe before the first write.
                if(result!=FieldState::Waiting||!eligible(current)){reset();return false;}
                bool started=false;
                Change encodedText{encoded(ch.from),encoded(ch.to)};
                if(!FieldCheck::automationWrite(current,encodedText,started)){
                    if(started&&eligible(current))recordMethod(routeKey,L"uia",false);
                    reset();return started;
                }
                route=L"uia";
            }else route=clipboardUsed?L"paste":L"html";
        }else{
            bool appliedNative=false;
            if(!inject(current,wire,clip,win,&clipboardUsed,useNative,&appliedNative)){
                if(eligible(current))recordMethod(routeKey,clipboardUsed?L"paste":useNative?L"native":L"keys",false);
                reset();return false;
            }
            route=clipboardUsed?L"paste":appliedNative?L"native":L"keys";
        }
        microDirect=(wordProcessor||nativeMicro)&&!clipboardUsed;
        observeChange(ch,routeKey,route,wordProcessor||strict||!starts(ch.to,ch.from));
        track(ch);
    }
    plan();return true;
}
bool UI::accept(int n){
    if(!IsWindowVisible(bubble)||n<0||n>=(int)session.items.size())return false;
    if(!local&&(!eligible(current)||!canEdit())){reset();return false;}
    if(session.items[n].from.empty()){
        bool valid=false;
        if(local){
            DWORD a=0,b=0;SendMessageW(child(Trial),EM_GETSEL,(WPARAM)&a,(LPARAM)&b);
            S text=get(Trial);
            valid=a==b&&b<=text.size()&&ends(text.substr(0,b),session.context);
        }else valid=matches(session.context);
        if(!valid){reset();return false;}
    }
    auto old=opts.counts;
    auto change=session.select(n,lex,opts);
    bool done=apply(change,true);
    if(!done)opts.counts=std::move(old);
    else if(opts.counts!=old)learningDirty=true;
    return done;
}
bool UI::hot(int vk,bool alt,bool ctrl,bool shift){
    if(!enabled)return false;
    if(alt&&!ctrl&&!shift&&vk>='1'&&vk<='3'&&opts.shortcuts&&IsWindowVisible(bubble)){
        int i=vk-'1';if(i>=(int)session.items.size())return false;
        if(local)return accept(i);
        pendingChoice=i;SetTimer(win,4,15,nullptr);return true;
    }
    if(alt&&!ctrl&&vk==VK_BACK&&session.undoReady){
        if(local)return undoChoice();
        pendingChoice=-2;SetTimer(win,4,15,nullptr);return true;
    }
    if(shift&&!alt&&!ctrl&&vk==VK_ESCAPE&&!session.keys.empty()){
        if(local)return chooseReading();
        pendingChoice=-3;SetTimer(win,4,15,nullptr);return true;
    }
    if(vk==VK_ESCAPE&&IsWindowVisible(bubble)){session.dismiss();hide();return true;}
    if(ctrl||alt||(vk>=VK_PRIOR&&vk<=VK_DOWN)||vk==VK_DELETE||vk==VK_INSERT||vk==VK_TAB||vk==VK_RETURN||vk==VK_ESCAPE||(vk>=VK_F1&&vk<=VK_F24))reset();
    return false;
}
bool UI::key(wchar_t ch){
    if(!enabled||(!local&&(!external||!eligible(current))))return false;
    pendingHint={};
    // Exact corrections run in delimiter(). Computing other suggestions on
    // every fast Space stalls input even if the next key discards them.
    if((ch==L' '||(ch==L'\b'&&opts.learning))&&opts.spell&&smart()&&!session.dismissed&&
       !session.pass&&!session.english&&!session.keys.empty()&&session.items.empty()&&session.keys.size()<=16){
        if(ch==L' ')pendingHint={session.context,session.keys,session.shown};
        else session.update(lex,opts);
    }
    if(ch==L' '&&opts.learning&&smart()&&!session.dismissed&&!session.english&&
       !session.edited.from.empty()&&session.edited.to==session.shown){
        bool verified=false;
        if(local){
            DWORD a=0,b=0;SendMessageW(child(Trial),EM_GETSEL,(WPARAM)&a,(LPARAM)&b);
            S entered=get(Trial);
            verified=a==b&&b<=entered.size()&&ends(entered.substr(0,b),session.shown);
        }else{
            verified=matches(session.shown);
            if(!verified&&app==L"winword.exe"&&!session.shown.empty()){
                S cap=session.shown;cap.front()=upper(cap.front());verified=matches(cap);
            }
        }
        if(verified&&!lex.train(opts,session.context,session.edited).empty())learningDirty=true;
    }
    if(ch==L'\b'&&(session.automatic||session.inserted)&&session.undoReady)return undoChoice();
    Change change=session.type(ch,opts,lex,smart());
    if(ch==L' '&&(session.automatic||session.context.empty()||!session.afterSpace))pendingHint={};
    // Forward a plain append to the native edit control, including the
    // trial box. Compositions and deletes still go through verification.
    if(local&&change.handle&&ch!=L'\b'&&change.to==change.from+ch){
        plan();return false;
    }
    if(!local){
        if(change.handle&&((ch!=L'\b'&&change.to==change.from+ch)||
          (ch==L'\b'&&change.from.size()==change.to.size()+1&&starts(change.from,change.to)&&
           (outputCode!=Encoding::Vni||encoded(change.from).size()==encoded(change.to).size()+1)))){
            bool sent=ch!=L'\b'&&microLiteral(current,app,ch,app==L"ustation.exe"&&
                checker.surface(current)==Editor::MicroAutomation&&checker.status(current)==FieldState::Plain);
            if(!attempt.key.empty()){
                if(ch==L'\b'||attempt.expected.size()>=64)cancelAttempt();
                else{
                    if(attempt.pending){checker.dropReceipt();attempt.pending=false;}
                    attempt.expected+=ch;attempt.original+=ch;SetTimer(win,8,95,nullptr);
                }
            }
            track(change);plan();return sent;
        }
    }
    return apply(change,session.automatic||(session.english&&change.from.find(L' ')!=S::npos));
}
static bool pressed(int vk){return (GetAsyncKeyState(vk)&0x8000)!=0;}
static bool modifier(int k){return k==VK_LCONTROL||k==VK_RCONTROL||k==VK_LSHIFT||k==VK_RSHIFT||k==VK_LMENU||k==VK_RMENU||k==VK_SHIFT||k==VK_CONTROL||k==VK_MENU;}
LRESULT UI::hook(UINT m,const KBDLLHOOKSTRUCT& k){
    if(k.flags&LLKHF_INJECTED)return 0;
    bool down=m==WM_KEYDOWN||m==WM_SYSKEYDOWN;
    auto action=shortcut.feed(opts.switchKey,(int)k.vkCode,down);
    if(action==LanguageSwitch::Toggle||action==LanguageSwitch::ToggleConsume)toggle();
    if(action==LanguageSwitch::Consume||action==LanguageSwitch::ToggleConsume)return 1;
    // The language shortcut needs both edges. Text processing only needs key-down.
    int vk=k.vkCode;
    if(!down||modifier(vk)||local||!external||!enabled)return 0;
    if(!eligible(current)){
        if(GetForegroundWindow()==win)return 0;
        updateTarget();
        if(!eligible(current)){reset();return 0;}
    }
    if(profile==L"E"||access==AccessLevel::Higher)return 0;
    bool ctrl=pressed(VK_CONTROL),alt=pressed(VK_MENU),shift=pressed(VK_SHIFT);
    if(pendingChoice!=-1){KillTimer(win,4);pendingChoice=-1;}
    bool first=app==L"excel.exe"&&classOf(current.field)==L"excel7";
    if(first&&(ctrl||alt||vk<'A'||vk>'Z'||pressed(VK_LWIN)||pressed(VK_RWIN))){reset();return 0;}
    bool editable=first||canEdit(session.keys.empty());
    bool replacing=false;
    if(selectionSeed||(!editable&&app!=L"excel.exe")){
        // Focus may still be settling after Tab or after replacing selected text.
        // Read the target again before the first key. Never assume that an
        // unverified control is writable because of its executable name.
        wchar_t seed=selectionSeed;selectionSeed=0;
        auto state=checker.status(current);
        bool pending=state==FieldState::Waiting||state==FieldState::Plain||state==FieldState::Selection;
        bool editor=pending||seed||microText(current,app)||microNative(current,app)||
                    directEdit(current)||webSurface(classOf(current.top),classOf(current.field),L"",L"");
        if(!editor||state==FieldState::Protected||state==FieldState::ReadOnly||
           ctrl||alt||pressed(VK_LWIN)||pressed(VK_RWIN)){reset();return 0;}
        if(seed){
            if(GetTickCount64()-lastKey>1600||!checker.confirm(current,S(1,seed))||!eligible(current)){reset();return 0;}
            session.keys=session.shown=S(1,seed);editable=true;
        }else if(pending||state==FieldState::Unsupported){
            editable=checker.confirm(current,L"")&&eligible(current);
            replacing=!editable&&checker.status(current)==FieldState::Selection&&vk>='A'&&vk<='Z';
        }
    }
    selectEncoding();
    if(syncTip())return 0;
    if(!editable&&!replacing){reset();return 0;}
    if(docsMouse||checker.surface(current)==Editor::Docs){
        syncDocs();
        if(checker.surface(current)==Editor::Docs&&!docsMouse){reset();return 0;}
    }
    if(hot(vk,alt,ctrl,shift))return 1;
    if(ctrl||alt||pressed(VK_LWIN)||pressed(VK_RWIN)){reset();return 0;}
    if(vk==VK_BACK)return key(L'\b');
    if(vk==VK_SPACE)return key(L' ');
    if(vk==VK_PACKET||vk==VK_PROCESSKEY||vk<0x30||vk>=0x100){reset();return 0;}
    BYTE state[256]={};state[VK_SHIFT]=shift?0x80:0;state[VK_CAPITAL]=(BYTE)(GetKeyState(VK_CAPITAL)&1);
    wchar_t buf[6]={};
    int result=ToUnicodeEx(vk,k.scanCode,state,buf,6,4,GetKeyboardLayout(GetWindowThreadProcessId(current.field,nullptr)));
    if(replacing){
        reset();
        if(result==1&&((buf[0]>=L'a'&&buf[0]<=L'z')||(buf[0]>=L'A'&&buf[0]<=L'Z'))){
            selectionSeed=buf[0];lastKey=GetTickCount64();
            if(microLiteral(current,app,buf[0]))return 1;
        }
        return 0;
    }
    if(first){
        gridLetter(result==1?buf[0]:0);return 0;
    }
    if(result==1&&buf[0]>=32&&buf[0]<=126)return key(buf[0]);
    reset();return 0;
}
LRESULT UI::trialProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_SETFOCUS||m==WM_KILLFOCUS)InvalidateRect(win,nullptr,FALSE);
    if(m==WM_SETFOCUS){reset();local=true;checker.watch({});}
    if(m==WM_KILLFOCUS){reset();local=false;}
    if(m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN||m==WM_PASTE||m==WM_CUT||m==WM_CLEAR||m==WM_UNDO||m==WM_MOUSEWHEEL)reset();
    if(m==WM_GETDLGCODE)return DefSubclassProc(h,m,w,l)|DLGC_WANTALLKEYS;
    if(m==WM_KEYDOWN||m==WM_SYSKEYDOWN||m==WM_KEYUP||m==WM_SYSKEYUP){
        bool down=m==WM_KEYDOWN||m==WM_SYSKEYDOWN;
        bool ctrl=pressed(VK_CONTROL),alt=pressed(VK_MENU),shift=pressed(VK_SHIFT);
        if(!keyboard){
            auto a=shortcut.feed(opts.switchKey,(int)w,down);
            if(a==LanguageSwitch::Toggle||a==LanguageSwitch::ToggleConsume){toggle();return 0;}
        }
        if(down&&!modifier((int)w)&&hot((int)w,alt,ctrl,shift))return 0;
    }
    if(m==WM_SYSCHAR&&((w>='1'&&w<='3')||w==8||w=='z'||w=='Z'))return 0;
    if(m==WM_CHAR&&w>=32&&w<=126&&!pressed(VK_CONTROL)&&!pressed(VK_MENU)&&key((wchar_t)w))return 0;
    if(m==WM_CHAR&&w==8&&!pressed(VK_CONTROL)&&key(L'\b'))return 0;
    if(m==WM_CHAR&&(w<32||w>126))reset();
    if(m==WM_NCDESTROY)RemoveWindowSubclass(h,localInput,1);
    return DefSubclassProc(h,m,w,l);
}


#ifdef SK_QA
int uiTest();
#endif
LRESULT UI::wnd(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_PAINT:{PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);paint(dc);EndPaint(h,&ps);return 0;}
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
        if(h==win&&page>=0&&!changingScale&&(m==WM_DISPLAYCHANGE||w==SPI_SETWORKAREA)){
            RECT r{};GetWindowRect(win,&r);changeDpi(windowScale(win,monitorDpi),r);
        }
        break;
    case WM_DPICHANGED:
        if(win&&l&&page>=0&&!changingScale)changeDpi(HIWORD(w),*reinterpret_cast<const RECT*>(l));
        return 0;
    case WM_PRINTCLIENT:paint((HDC)w);return 0;
    case WM_ERASEBKGND:return 1;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:
    case WM_CTLCOLORLISTBOX:case WM_CTLCOLOREDIT:SetTextColor((HDC)w,INK);SetBkColor((HDC)w,SURFACE);return (LRESULT)paper;
    case WM_DRAWITEM:drawButton((DRAWITEMSTRUCT*)l);return TRUE;
    case WM_COMMAND:command(LOWORD(w),HIWORD(w));return 0;
    case WM_CLOSE:ShowWindow(h,SW_HIDE);reset();return 0;
    case WM_SYSCOMMAND:
        if((w&0xfff0)==SC_MINIMIZE){ShowWindow(h,SW_HIDE);reset();return 0;}
        break;
    case WM_QUERYENDSESSION:return TRUE;
    case PreferenceWriter::Failed:if(writer.latest(w))saveError();return 0;
    case WM_ENDSESSION:if(w)finishSaves();return 0;
    case WM_DESTROY:
        clipboard.close();
        clearTip();if(setupProcess){CloseHandle(setupProcess);setupProcess=nullptr;}
        if(docsMouse)UnhookWindowsHookEx(docsMouse);
        if(focusHook)UnhookWinEvent(focusHook);
        if(keyboard)UnhookWindowsHookEx(keyboard);
        if(!testing){Shell_NotifyIconW(NIM_DELETE,&ni);finishSaves();}
        PostQuitMessage(0);return 0;
    case Tray:
        if(updater.restart.waiting())return 0;
        if(l==NIN_BALLOONUSERCLICK&&updater.ready()){
            command(106,BN_CLICKED);if(page==6)show(13);
            ShowWindow(win,SW_RESTORE);SetForegroundWindow(win);return 0;
        }
        if(l==WM_LBUTTONUP)toggle();
        if(l==WM_RBUTTONUP&&!testing)popupMenu(true);
        return 0;
    case WM_TIMER:
        if(w==12){if(!testing)updateTimer();return 0;}
        if(w==UnicodeClipboard::timer){clipboard.tick();return 0;}
        if(w==1&&!popupActive){
            auto now=GetTickCount64();
            if(lastPoll&&now-lastPoll>1200){reconnectPending=true;reset();shortcut.clear();}
            lastPoll=now;updateTarget();
        }
        if(w==6)checkTip();
        if(w==8)checkAttempt();
        if(w==9){KillTimer(win,9);if(learningDirty)save();}
        if(w==2){
            KillTimer(h,2);updateHints();display();
        }
        if(w==3&&learningDirty)save();
        if(w==5&&!testing&&!popupActive){
            // Scanning the process list can block input. Retry during a pause.
            bool typing=GetTickCount64()-lastKey<600;
            if(!typing)refreshConflict();
            SetTimer(h,5,typing?1000:5000,nullptr);
        }
        if(w==4&&!pressed(VK_MENU)&&!pressed(VK_SHIFT)){
            KillTimer(win,4);int n=pendingChoice;pendingChoice=-1;
            if(pressed(VK_CONTROL)||!eligible(current))return 0;
            // Word can still be refreshing its caret on Shift release.
            // Wait for the in-flight check, then revalidate stale samples
            // once. chooseReading also checks the original suffix exactly.
            bool ready=canEdit(n==-3);
            if(!ready&&n==-3&&app==L"winword.exe"&&!session.keys.empty()){
                auto state=checker.status(current);
                if(state==FieldState::Plain||state==FieldState::Waiting)
                    ready=checker.confirm(current,L"")&&eligible(current);
            }
            if(ready){
                if(n==-2)undoChoice();
                else if(n==-3)chooseReading();
                else if(n>=0)accept(n);
            }
        }
        return 0;
    }
    if(trayRebuild&&m==trayRebuild){notify(true);return 0;}
    return DefWindowProcW(h,m,w,l);
}
static LRESULT CALLBACK mainProc(HWND h,UINT m,WPARAM w,LPARAM l){return u->wnd(h,m,w,l);}
static LRESULT CALLBACK hintProc(HWND h,UINT m,WPARAM w,LPARAM l){return u->floatWnd(h,m,w,l);}
int UI::run(int cmd){
    INITCOMMONCONTROLSEX cc={sizeof(cc),ICC_STANDARD_CLASSES|ICC_WIN95_CLASSES|ICC_PROGRESS_CLASS};InitCommonControlsEx(&cc);
    if(!testing){
        store.locate();
        if(!store.load(opts)){
            if(!resumeArgs.empty())return 2;
            msg(L"Không đọc được S-Keys.ini. Tệp chưa bị ghi đè. Hãy kiểm tra định dạng UTF-8 hoặc khôi phục bản sao lưu.",true);return 2;
        }
        std::error_code ec;
        if(!fs::exists(store.config(),ec)&&!store.save(opts)){
            if(!resumeArgs.empty())return 2;
            msg(L"Không thể ghi vào D:\\AppData\\S-Keys. Vui lòng chọn thư mục dữ liệu khác.",true);
            auto path=chooseFolder(nullptr);
            if(path.empty()||!store.relocate(path,opts)){msg(L"Chưa lưu được cấu hình, S-Keys sẽ đóng.",true);return 2;}
        }
    }
    loadMode();
    lex.build(asset(20),asset(21),asset(22),asset(25),asset(26),asset(29),asset(32));
    if(lex.size()<6000||lex.english.size()<110000||lex.autoPairs.size()!=approvedCount||!lex.contextCount()){
        if(resumeArgs.empty())msg(L"Tài nguyên từ điển chưa được đóng gói đúng.",true);
        return 3;
    }
    auto dc=GetDC(nullptr);dpi=GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(nullptr,dc);
    RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    monitorDpi=dpi;dpi=fitDpi(monitorDpi,work);
    font=makeFont(15);bold=makeFont(15,true);editFont=makeFont(20);
    logo=loadLogo(px(40),px(40));
#ifndef SK_LIVE
    icons.load(dpi,monitorDpi);
#endif
    int traySize=std::max(16,metric(SM_CXSMICON,monitorDpi));
    for(int i=0;i<3;i++)modeIcons[i]=makeTray(i,traySize);
    WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.style=CS_HREDRAW|CS_VREDRAW;wc.lpfnWndProc=mainProc;
    wc.hInstance=inst;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hIcon=loadLogo(GetSystemMetrics(SM_CXICON),GetSystemMetrics(SM_CYICON));
    wc.hIconSm=loadLogo(GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON));
    wc.lpszClassName=L"SKeysWindow";RegisterClassExW(&wc);
    wc.lpszClassName=L"SKeysCandidates";wc.lpfnWndProc=hintProc;wc.hCursor=LoadCursorW(nullptr,IDC_HAND);
    wc.style=CS_DROPSHADOW;RegisterClassExW(&wc);
    DWORD style=WS_CLIPCHILDREN|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    RECT r=rc(0,0,750,600);frame(r,style,monitorDpi);
    int width=r.right-r.left,height=r.bottom-r.top;
    win=CreateWindowExW(0,L"SKeysWindow",L"S-Keys  •  Bộ gõ tiếng Việt",style,(work.right+work.left-width)/2,(work.bottom+work.top-height)/2,width,height,nullptr,nullptr,inst,nullptr);
    bubble=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,L"SKeysCandidates",L"Gợi ý S-Keys",WS_POPUP,0,0,10,10,nullptr,nullptr,inst,nullptr);
    if(!win||!bubble)return 4;
    show(Quick);
    RECT initial{};GetWindowRect(win,&initial);
    changeDpi(windowScale(win,monitorDpi),initial);
#ifdef SK_LIVE
    extern int fixtureRun();
    checker.start();return fixtureRun();
#endif
#ifdef SK_QA
    if(testing)return uiTest();
#endif
    if(!resumeArgs.empty()){
        // The new process has loaded its settings, dictionaries and windows.
        // Hand over the desktop mutex only now, before installing any hooks.
        if(!updates::resume(resumeArgs,store.dir,&updater.status))return 5;
        resumedMutex.h=CreateMutexW(nullptr,FALSE,L"Local\\S-Keys.Desktop");
        if(!resumedMutex.h||GetLastError()==ERROR_ALREADY_EXISTS)return 5;
        show(6);
    }
    checker.start();trayRebuild=RegisterWindowMessageW(L"TaskbarCreated");notify(true);
    focusHook=SetWinEventHook(EVENT_OBJECT_FOCUS,EVENT_OBJECT_FOCUS,nullptr,changedFocus,0,0,WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
    SetTimer(win,1,55,nullptr);SetTimer(win,3,30000,nullptr);SetTimer(win,5,5000,nullptr);
    SetTimer(win,12,15000,nullptr);
    updateTarget();
    if(cmd!=SW_HIDE){ShowWindow(win,cmd);UpdateWindow(win);}
    MSG m;
    while(GetMessageW(&m,nullptr,0,0)>0){
        if(IsDialogMessageW(win,&m))continue;
        TranslateMessage(&m);DispatchMessageW(&m);
    }
    if(IsWindow(bubble))DestroyWindow(bubble);
    for(auto f:{font,bold,editFont})DeleteObject(f);
    DeleteObject(bg);DeleteObject(paper);DestroyIcon(modeIcons[0]);DestroyIcon(modeIcons[1]);DestroyIcon(modeIcons[2]);DestroyIcon(logo);
    for(auto icon:windowIcons)if(icon)DestroyIcon(icon);
    DestroyIcon(wc.hIcon);DestroyIcon(wc.hIconSm);
    return 0;
}
#ifdef SK_QA
#include "tests/ui.hpp"
#endif
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR args,int n){
    using namespace sk;
#ifdef SK_QA
    if(!sktest::privateDesktop())return 91;
#endif
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
#if !defined(SK_QA) && !defined(SK_LIVE)
    if(args&&(S(args)==L"--install-tsf"||S(args)==L"--remove-tsf")){
        int result=tsf::setup(S(args)==L"--install-tsf");CoUninitialize();return result;
    }
#endif
    bool login=args&&S(args)==L"--tray";
    int rc=0;
    {
        UI app;u=&app;
#ifdef SK_QA
        app.testing=true;
#endif
#if !defined(SK_QA) && !defined(SK_LIVE)
        if(args&&S(args).compare(0,10,L"--updated ")==0)app.resumeArgs=args;
#endif
        HANDLE mutex=app.resumeArgs.empty()?CreateMutexW(nullptr,FALSE,app.testing?L"Local\\S-Keys.QA":L"Local\\S-Keys.Desktop"):nullptr;
        if(mutex&&GetLastError()==ERROR_ALREADY_EXISTS){
            HWND h=FindWindowW(L"SKeysWindow",nullptr);if(h&&!login){PostMessageW(h,WM_COMMAND,Open,0);}
        }else rc=app.run(login?SW_HIDE:n);
        if(mutex)CloseHandle(mutex);
    }
    CoUninitialize();return rc;
}

