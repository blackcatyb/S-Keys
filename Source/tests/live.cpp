// Tests for dedicated disposable Office and browser fixtures only.
#define SK_LIVE
#include "../main.cpp"
#include <iostream>
using namespace sk;
S token,host,which,exe;
HWND testTop=nullptr;
S caption(HWND h){wchar_t buf[256]={};GetWindowTextW(h,buf,256);return buf;}
#include "web.hpp"
BOOL CALLBACK findHost(HWND h,LPARAM){
    if(caption(h).find(token)!=S::npos&&processOf(h)==exe){testTop=h;return FALSE;}return TRUE;
}
DWORD googlePid=0;
bool googleWindow(){
    DWORD pid=0;GetWindowThreadProcessId(testTop,&pid);
    return googlePid&&pid==googlePid&&processOf(testTop)==L"chrome.exe"&&
        (caption(testTop)==L"Google - Google Chrome"||caption(testTop)==L"Google");
}
HWND cadMain=nullptr;
int cadCount=0;
BOOL CALLBACK findCad(HWND h,LPARAM){
    if(classOf(h)==L"mstntop"&&starts(caption(h),token+L".dgn ")&&processOf(h)==exe){cadMain=h;cadCount++;}
    return TRUE;
}
bool owns(){
    if(host==L"Web")return webqa::ownsWindow();
    if(googlePid)return GetForegroundWindow()==testTop&&googleWindow();
    if(host==L"MicroStation"){
        DWORD a=0,b=0;GetWindowThreadProcessId(cadMain,&a);GetWindowThreadProcessId(testTop,&b);
        return a&&a==b&&cadCount==1&&starts(caption(cadMain),token+L".dgn ")&&processOf(cadMain)==exe&&
            GetForegroundWindow()==testTop&&
            ((which==L"findProbe"||which==L"findText"||which==L"replaceText")
                ?low(caption(testTop))==L"find/replace text"&&formsEdit(classOf(focused(testTop)))
                :microText({testTop,focused(testTop)},exe));
    }
    return testTop&&GetForegroundWindow()==testTop&&caption(testTop).find(token)!=S::npos&&processOf(testTop)==exe;}
void press(WORD vk){
    if(!owns())return;
    INPUT in[2]{};in[0].type=INPUT_KEYBOARD;in[0].ki.wVk=vk;in[1]=in[0];in[1].ki.dwFlags=KEYEVENTF_KEYUP;
    SendInput(2,in,sizeof(INPUT));Sleep(180);
}
void pump(int ms){
    auto until=GetTickCount64()+ms;
    do{
        MSG m;
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
        Sleep(4);
    }while(GetTickCount64()<until);
}
// Test-only driver. Process synthetic events from this one run, exclusively
// in the tagged disposable fixture. Physical input is never passed to this hook logic.
ULONG_PTR runId=0;
std::vector<double> keyTimings;
LRESULT CALLBACK fixtureKeys(int code,WPARAM w,LPARAM l){
    if(code==HC_ACTION&&runId){
        auto event=*reinterpret_cast<KBDLLHOOKSTRUCT*>(l);
        if(event.dwExtraInfo==runId&&(event.flags&LLKHF_INJECTED)&&owns()&&u->current.top==testTop){
            event.flags&=~LLKHF_INJECTED;
            auto start=std::chrono::steady_clock::now();
            auto handled=u->hook((UINT)w,event);
            keyTimings.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count());
            if(handled)return 1;
        }
    }
    return CallNextHookEx(nullptr,code,w,l);
}
bool keyEvent(WORD vk,bool up=false){
    if(!owns()||u->current.top!=testTop)return false;
    INPUT in{};in.type=INPUT_KEYBOARD;in.ki.wVk=vk;
    in.ki.wScan=(WORD)MapVirtualKeyW(vk,MAPVK_VK_TO_VSC);
    in.ki.dwExtraInfo=runId;in.ki.dwFlags=up?KEYEVENTF_KEYUP:0;
    return SendInput(1,&in,sizeof(in))==1;
}
bool stroke(WORD vk){
    if(!keyEvent(vk)||!keyEvent(vk,true))return false;
    pump(which==L"speed"||which==L"faceABCFast"||which==L"rapidTelex"||which==L"rapidVNI"||which==L"editText"||which==L"rapidUndo"||which==L"replaceSelection"||which==L"freshText"?18:75);return owns();
}
bool chord(WORD vk){
    if(!keyEvent(VK_LMENU))return false;
    pump(40);bool ok=stroke(vk);
    // Release our own Alt in case focus moved while the shortcut was pressed.
    INPUT release{};release.type=INPUT_KEYBOARD;release.ki.wVk=VK_LMENU;
    release.ki.dwFlags=KEYEVENTF_KEYUP;release.ki.dwExtraInfo=runId;
    SendInput(1,&release,sizeof(INPUT));pump(250);
    return ok&&owns();
}
static void describeFixture(){
    if(!owns())return;
    Com<IUIAutomation> api;Com<IUIAutomationElement> e;
    if(FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&api.ptr)))||
       FAILED(api->GetFocusedElement(&e.ptr))||!e.ptr||!owns())return;
    DWORD pid=0;int owner=0;GetWindowThreadProcessId(testTop,&pid);
    if(FAILED(e->get_CurrentProcessId(&owner))||pid!=(DWORD)owner)return;
    int type=0;BOOL focus=false;e->get_CurrentControlType(&type);e->get_CurrentHasKeyboardFocus(&focus);
    BSTR cls{},role{};e->get_CurrentClassName(&cls);e->get_CurrentAriaRole(&role);
    VARIANT prop{};e->GetCurrentPropertyValue(UIA_ValueIsReadOnlyPropertyId,&prop);
    Com<IUIAutomationTextPattern> p;e->GetCurrentPatternAs(UIA_TextPatternId,IID_PPV_ARGS(&p.ptr));
    std::cout<<" type="<<type<<" focus="<<focus<<" class="<<utf8(cls?cls:L"")<<" role="<<utf8(role?role:L"")<<" ro="<<(prop.vt==VT_BOOL?prop.boolVal:7)<<" pattern="<<(p.ptr!=nullptr)<<std::endl;
    SysFreeString(cls);SysFreeString(role);VariantClear(&prop);
}
int sk::fixtureRun(){
    auto& a=*u;
    if(which==L"review"||which==L"stale"){
        WordReview review;
        if(!owns()||host!=L"Word"||!review.scan(testTop,a.lex,a.opts))return 21;
        std::cout<<"stories="<<review.stories.size()<<" findings="<<review.findings.size()<<std::endl;
        for(auto&f:review.findings)std::cout<<f.offset<<" "<<utf8(f.from)<<" -> "<<utf8(f.to)<<std::endl;
        if(review.findings.size()!=3)return 22;
        if(which==L"stale"){
            auto insert=review.stories[0].range.object(L"Duplicate");
            if(!owns()||!insert.setRange(0,0)||!insert.write(L"Mới "))return 28;
            return review.action(0,true)?29:0;
        }
        if(!review.action(0,true)||!review.action(0,true)||!review.action(0,true))return 23;
        return review.findings.empty()?0:24;
    }
    if(host==L"MicroStation"&&starts(which,L"preferred_")){
        a.opts.microAutomation=true;which=which.substr(10);
    }
    const bool learnMethod=which==L"learnMethod"||which==L"learnDefault";
    const bool recall=which==L"recallMethod"||which==L"recallDefault"||which==L"recallEdit";
    const bool expectedUIA=which==L"learnMethod"||which==L"recallMethod"||which==L"recallEdit";
    if(learnMethod||recall){
        if(host!=L"MicroStation"||!std::all_of(token.begin(),token.end(),[](wchar_t c){return iswalnum(c)!=0;}))return 86;
        a.store.dir=fs::absolute("tmp/build")/(token+(expectedUIA?L"-windows":L"-default"));
        if(recall&&(!a.store.load(a.opts)||!a.opts.inputMethods.count(L"ustation.exe|v8i")))return 87;
        if(a.opts.microAutomation||a.opts.unicodeClipboard||!a.opts.rememberInput)return 88;
        std::cout<<"Initial route="<<utf8(a.methods.preferred(a.opts,L"ustation.exe|v8i"))
                 <<" manual="<<a.opts.microAutomation<<" HTML unavailable="<<FieldCheck::withoutHtmlMessage<<std::endl;
        if(which==L"recallEdit")which=L"editText";
    }
    a.fixtureCallback=fixtureKeys;
    a.focusHook=SetWinEventHook(EVENT_OBJECT_FOCUS,EVENT_OBJECT_FOCUS,nullptr,changedFocus,0,0,WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
    SetTimer(a.win,1,70,nullptr);
    a.updateTarget();pump(450);
    if(!owns()||a.current.top!=testTop)return 7;
    if(which==L"reconnect"){
        if(!a.keyboard||!owns()||host!=L"MicroStation")return 84;
        // Simulate a stale handle after a Windows timeout, without user keys.
        if(!UnhookWindowsHookEx(a.keyboard))return 84;
        a.lastPoll=GetTickCount64()-1400;
        pump(180);
        if(!owns()||a.reconnectPending||!a.keyboard)return 85;
        which=L"burstTelex";
    }
    bool fontTest=starts(which,L"font");
    if(fontTest){
        auto expected=which==L"fontABC"?Encoding::ABC:starts(which,L"fontVNI")?Encoding::Vni:Encoding::Unicode;
        std::cout<<"Face="<<utf8(a.checker.family(a.current))<<" output="<<int(a.outputCode)<<std::endl;
        if(a.opts.outputMode||a.outputCode!=expected||a.checker.family(a.current).empty())return 71;
        if(which==L"fontVNIBack"){
            if((host!=L"Word"&&host!=L"Excel")||!a.keyboard||pressed(VK_MENU)||pressed(VK_SHIFT)||pressed(VK_CONTROL))return 73;
            runId=std::hash<S>{}(token);
            for(auto c:S(L"BOOR"))if(!stroke(c))return 74;
            std::cout<<"VNI suffix="<<a.matches(L"ổ")<<" cell="<<a.cell()<<" mode="<<int(a.outputCode)<<std::endl;
            if(!a.matches(L"ổ")||!stroke(VK_BACK))return 75;
            pump(180);
            if(host==L"Excel"&&owns())press(VK_RETURN);
            return 0;
        }
        which=host==L"MicroStation"?L"clipUndo":L"autoUndo";
    }
    if(host==L"Web"){
        describeFixture();std::cout<<"canEdit="<<a.canEdit()<<" status="<<(int)a.checker.status(a.current)<<" kind="<<(int)a.checker.surface(a.current)<<std::endl;
        if(which==L"probe")return a.canEdit()?0:60;
        auto editor=a.checker.surface(a.current);webqa::Fixture guard;
        bool vni=which==L"vni"||which==L"vnifix"||which==L"vninext";
        if((!vni&&which!=L"sample")||!a.keyboard||!a.canEdit()||!a.smart()||!guard.attach(editor))return 62;
        runId=std::hash<S>{}(token+L"editor-check");
        auto sample=[&](const S&input){
            for(auto c:input){
                if(pressed(VK_CONTROL)||pressed(VK_SHIFT)||pressed(VK_MENU)||pressed(VK_LWIN)||!guard.focused()||
                    a.checker.surface(a.current)!=editor||!stroke(c==L' '?VK_SPACE:upper(c))){
                    std::cout<<"Stopped: same="<<guard.focused()<<" state="<<(int)a.checker.status(a.current)
                        <<" kind="<<(int)a.checker.surface(a.current)<<std::endl;return false;
                }
            }
            pump(190);return guard.focused();
        };
        a.opts.mode=vni?VNI:Telex;
        if(!sample(vni?L"tie6ng1 vie6t5":L"tieengs vieetj"))return 63;
        bool vi=a.matches(L"tiếng việt");
        std::cout<<(vni?"VNI=":"Telex=")<<vi<<std::endl;
        if(!vi||!sample(vni?L" bo63 xung ":L" boor xung "))return 64;
        bool ok=a.session.automatic&&a.matches(L"tiếng việt bổ sung ");
        std::cout<<"Auto="<<a.session.automatic<<(editor==Editor::Docs?" local sequence (verify canvas separately)=":" verified range=")<<ok<<std::endl;
        if(!ok)return 65;
        if(!vni)return 0;
        bool next=IsWindowVisible(a.bubble)&&!a.session.items.empty()&&a.session.items[0].from.empty()&&a.session.items[0].to==L"hồ";
        std::cout<<"Next word="<<next<<std::endl;
        if(which==L"vnifix")return next?0:66;
        auto safe=[&]{return guard.focused()&&a.checker.surface(a.current)==editor&&!pressed(VK_CONTROL)&&
            !pressed(VK_SHIFT)&&!pressed(VK_MENU)&&!pressed(VK_LWIN)&&!pressed(VK_RWIN);};
        if(which==L"vninext"){
            if(!next||!safe()||!chord('1')||!a.session.inserted||!a.matches(L"tiếng việt bổ sung hồ "))return 68;
            bool chain=!a.session.items.empty()&&a.session.items[0].to==L"sơ";
            std::cout<<"Prediction inserted and chained="<<chain<<std::endl;
            if(!chain)return 69;
        }
        if(!safe()||!stroke(VK_BACK))return 67;
        pump(260);
        bool recovered=guard.focused()&&!a.session.undoReady&&a.matches(which==L"vninext"?L"tiếng việt bổ sung ":L"tiếng việt bổ xung");
        std::cout<<"Backspace="<<recovered<<std::endl;
        return recovered&&next?0:70;
    }
    if(host==L"MicroStation"){
        std::cout<<"MicroStation editor active="<<a.canEdit()<<" state="<<(int)a.checker.status(a.current)
                 <<" automation="<<(a.checker.surface(a.current)==Editor::MicroAutomation)<<std::endl;
        if(a.opts.microAutomation&&a.canEdit()&&a.checker.surface(a.current)!=Editor::MicroAutomation)return 83;
        if(FieldCheck::withoutHtmlMessage&&a.canEdit()&&
           FieldCheck::withoutHtmlWindow!=(a.checker.surface(a.current)==Editor::MicroAutomation))return 82;
        if(which==L"diagnostic"){
            auto seq=GetClipboardSequenceNumber();
            a.beginEditorCheck();
            for(int i=0;i<60&&a.probeUntil&&owns();i++)pump(55);
            bool ready=!a.probeUntil&&a.editorStatus.find(L"UI Automation")!=S::npos;
            bool unchanged=seq==GetClipboardSequenceNumber();
            std::cout<<"tool="<<ready<<" clipboard unchanged="<<unchanged<<" access="<<int(a.access)<<std::endl
                     <<utf8(a.editorStatus)<<std::endl;
            return ready&&unchanged?0:89;
        }
        if(which==L"editorProbe"){
            if(!owns())return 49;
            describeFixture();
            GUITHREADINFO gi{};gi.cbSize=sizeof(gi);
            GetGUIThreadInfo(GetWindowThreadProcessId(testTop,nullptr),&gi);
            std::cout<<"class="<<utf8(classOf(a.current.field))<<" caret="<<bool(gi.hwndCaret)
                     <<" font="<<utf8(a.checker.family(a.current))<<" profile="<<utf8(a.profile)<<std::endl;
            return a.canEdit()?0:46;
        }
        if(which==L"findProbe"){
            if(!owns())return 49;
            std::cout<<"native="<<microNative(a.current,a.app)<<" profile="<<utf8(a.profile)
                     <<" direct="<<directEdit(a.current)<<" child="<<IsChild(testTop,a.current.field)<<std::endl;
            std::cout<<"Top="<<utf8(classOf(testTop))<<" control="<<utf8(classOf(a.current.field))
                     <<" Unicode="<<IsWindowUnicode(a.current.field)<<" style="<<std::hex<<GetWindowLongPtrW(a.current.field,GWL_STYLE)<<std::dec
                     <<" id="<<GetDlgCtrlID(a.current.field)<<std::endl;
            describeFixture();
            return a.canEdit()?0:46;
        }
        bool editText=which==L"editText";
        if(!a.keyboard||pressed(VK_MENU)||pressed(VK_CONTROL)||pressed(VK_SHIFT))return 46;
        bool search=which==L"findText"||which==L"replaceText";
        bool selection=a.checker.status(a.current)==FieldState::Selection;
        if(editText?!selection:!(a.canEdit()||(search&&selection)))return 46;
        runId=std::hash<S>{}(token);
        if(learnMethod||(recall&&!editText)){
            bool selectedUIA=a.checker.surface(a.current)==Editor::MicroAutomation;
            if(expectedUIA!=selectedUIA)return 90;
            a.opts.mode=recall?VNI:Telex;
            S test=recall?L" d9a61t d9ai bo63 sung ho62 so7":L" ddaats ddai boor sung hoof sow";
            for(auto c:test){
                if(!owns()||pressed(VK_CONTROL)||pressed(VK_MENU)||pressed(VK_SHIFT)||!stroke(c==' '?VK_SPACE:upper(c)))return 47;
            }
            pump(300);
            bool ok=owns()&&a.matches(L"đất đai bổ sung hồ sơ");
            auto saved=a.opts.inputMethods.find(L"ustation.exe|v8i");
            if(!ok||saved==a.opts.inputMethods.end())return 91;
            std::cout<<"Remembered="<<utf8(saved->second)<<" selectedUIA="<<selectedUIA
                     <<" VNI="<<recall<<" verified="<<ok<<" observed="<<utf8(a.lastMethod)<<std::endl;
            if((saved->second==L"uia")!=expectedUIA||a.opts.inputMethods.size()!=1)return 92;
            if(learnMethod){
                a.writer.submit(a.win,a.store,a.opts);
                if(!a.writer.drain())return 93;
                Options read;
                if(!a.store.load(read)||read.inputMethods!=a.opts.inputMethods)return 94;
            }
            return 0;
        }
        if(search){
            bool vni=which==L"replaceText";
            HWND field=a.current.field;
            if(!owns()||!microNative(a.current,a.app))return 49;
            // V8i selects the previous search term when the dialog reopens.
            // Type only in a fresh field or over a complete selection in the test dialog.
            DWORD begin=0,end=0;
            SendMessageW(field,EM_GETSEL,(WPARAM)&begin,(LPARAM)&end);
            if(begin!=0||end!=SendMessageW(field,WM_GETTEXTLENGTH,0,0))return 79;
            a.opts.mode=vni?VNI:Telex;
            a.opts.unicodeClipboard=false;
            S input=vni?L"bo63 sung ho62 so7":L"ddaats ddai";
            for(auto c:input)if(!owns()||pressed(VK_CONTROL)||pressed(VK_MENU)||pressed(VK_SHIFT)||
                                 !stroke(c==' '?VK_SPACE:upper(c)))return 47;
            pump(210);
            S wanted=vni?L"bổ sung hồ sơ":L"đất đai";
            bool ok=owns()&&a.current.field==field&&a.matches(wanted)&&
                    SendMessageW(field,WM_GETTEXTLENGTH,0,0)==(LRESULT)wanted.size();
            std::cout<<(vni?"Replace VNI":"Find Telex")<<" selection="<<selection<<" verified="<<ok<<std::endl;
            if(!ok||!owns()||focused(testTop)!=field)return 78;
            // Clear only the exact test phrase. Never execute Find, Replace or Replace All.
            SendMessageW(field,EM_SETSEL,0,wanted.size());
            if(!owns()||focused(testTop)!=field)return 49;
            SendMessageW(field,EM_REPLACESEL,TRUE,(LPARAM)L"");
            return SendMessageW(field,WM_GETTEXTLENGTH,0,0)==0?0:80;
        }
        if(which==L"burstTelex"||which==L"burstVNI"||which==L"normalTelex"){
            bool vni=which==L"burstVNI";
            a.opts.mode=vni?VNI:Telex;a.opts.learning=true;
            a.opts.unicodeClipboard=false;
            S input=vni?L" d9a61t d9ai":L" ddaats ddai";
            for(wchar_t c:input){
                if(!owns()||pressed(VK_CONTROL)||pressed(VK_MENU)||pressed(VK_SHIFT))return 47;
                WORD vk=c==' '?VK_SPACE:upper(c);
                if(!keyEvent(vk)||!keyEvent(vk,true))return 47;
                pump(which==L"normalTelex"?130:2);
            }
            pump(350);
            const Target field=a.current;
            int reads=0;bool ok=false;
            while(!ok&&reads<3&&owns()&&a.current==field&&eligible(field)){
                if(reads)pump(100);
                if(!owns()||!(a.current==field)||!eligible(field))return 49;
                ++reads;ok=a.matches(L"đất đai");
            }
            std::cout<<"VNI="<<vni<<" default clipboard="<<a.opts.microClipboard<<" verified="<<ok<<" reads="<<reads<<std::endl;
            return ok?0:81;
        }
        if(editText){
            // Double-clicking the test element selects the whole label in V8i.
            for(auto c:S(L"ddaats ddai vaf hoof sow ddiaj chinhs")){
                if(!owns()||!stroke(c==' '?VK_SPACE:upper(c)))return 47;
            }
            pump(180);
            bool ok=owns()&&a.matches(L"đất đai và hồ sơ địa chính");
            if(recall){
                bool restored=a.checker.surface(a.current)==Editor::MicroAutomation&&
                    !a.opts.microAutomation&&a.opts.inputMethods.at(L"ustation.exe|v8i")==L"uia";
                std::cout<<"Restored Windows route="<<restored<<std::endl;
                ok=ok&&restored;
            }
            std::cout<<"Edit Text verified="<<ok<<std::endl;
            return ok?0:77;
        }
        if(which==L"faceABC"||which==L"faceUnicode"||which==L"faceABCUndo"||which==L"faceABCFast"){
            a.opts.unicodeClipboard=false;
            bool undo=which==L"faceABCUndo";
            bool fast=which==L"faceABCFast";
            auto expected=which==L"faceUnicode"?Encoding::Unicode:Encoding::ABC;
            if(!a.opts.microClipboard||a.opts.outputMode)return 51;
            unsigned pastes=0;
            S input=undo?L"boor xung ":fast?L"ddaats":L"ddiaj chinhs boor sung hoof sow";
            for(auto c:input){
                if(!owns()||pressed(VK_CONTROL)||pressed(VK_MENU)||pressed(VK_SHIFT)||!stroke(c==' '?VK_SPACE:upper(c)))return 47;
                if(a.clipboardUsed){++pastes;a.clipboardUsed=false;}
            }
            pump(250);
            S wanted=undo?L"bổ sung ":fast?L"đất":L"địa chính bổ sung hồ sơ";
            bool ok=owns()&&a.outputCode==expected&&a.matches(wanted);
            std::cout<<"Family="<<utf8(a.checker.family(a.current))<<" code="<<int(a.outputCode)
                     <<" pastes="<<pastes<<" actual suffix equals "<<utf8(a.encoded(wanted))<<" verified="<<ok<<std::endl;
            if(undo&&ok){ok=a.session.automatic&&stroke(VK_BACK)&&a.matches(L"bổ xung");std::cout<<"Backspace="<<ok<<std::endl;}
            return ok&&!a.clipboard.active()?0:72;
        }
        if(which==L"replaceSelection"||which==L"freshText"){
            if(!stroke(VK_SPACE)||!stroke('A')||!a.matches(L" a"))return 73;
            if(which==L"replaceSelection"){
                // Only select the synthetic 'a' just verified in our disposable DGN.
                Com<IHTMLDocument2> doc;Com<IHTMLSelectionObject> sel;Com<IDispatch>d;Com<IHTMLTxtRange> range;
                DWORD_PTR handle=0;long moved=0;
                if(!owns()||!SendMessageTimeoutW(a.current.field,RegisterWindowMessageW(L"WM_HTML_GETOBJECT"),
                    0,0,SMTO_ABORTIFHUNG,60,&handle)||!handle||
                   FAILED(ObjectFromLresult(handle,__uuidof(IHTMLDocument2),0,(void**)&doc.ptr))||!doc.ptr||
                   FAILED(doc->get_selection(&sel.ptr))||!sel.ptr||FAILED(sel->createRange(&d.ptr))||!d.ptr||
                   FAILED(d->QueryInterface(IID_PPV_ARGS(&range.ptr))))return 74;
                auto unit=SysAllocString(L"character");
                auto hr=range->moveStart(unit,-1,&moved);SysFreeString(unit);
                BSTR original=nullptr;
                bool single=SUCCEEDED(hr)&&moved==-1&&SUCCEEDED(range->get_text(&original))&&original&&S(original)==L"a";
                SysFreeString(original);
                if(!single||!owns()||FAILED(range->select()))return 74;
                pump(210);
                auto status=a.checker.status(a.current);
                std::cout<<"Selection="<<(status==FieldState::Selection)<<" state="<<int(status)<<std::endl;
                if(status!=FieldState::Selection||a.canEdit())return 74;
            }else{
                if(!stroke(VK_SPACE))return 75;
                a.reset();a.checker.watch({});a.updateTarget();
            }
            for(auto c:S(L"ddaats"))if(!stroke(upper(c)))return 47;
            pump(180);
            bool ok=owns()&&a.matches(L" đất");
            std::cout<<"Replaced with đất="<<ok<<std::endl;
            return ok?0:76;
        }
        bool rapid=which==L"rapidTelex"||which==L"rapidVNI"||which==L"rapidUndo";
        bool placement=which==L"rapidTelex"||which==L"rapidVNI"||which==L"placeTelex"||which==L"placeVNI";
        if(starts(which,L"clip")||placement||rapid){
            // Automatic V8i routing must work without the global clipboard flag.
            a.opts.unicodeClipboard=rapid;
            if(!a.opts.microClipboard||!a.opts.pasteUnicode(true,false))return 51;
            bool vni=which==L"clipVNI"||which==L"placeVNI"||which==L"rapidVNI";
            a.opts.mode=vni?VNI:Telex;
            bool fix=which==L"clipUndo"||which==L"clipAuto"||which==L"rapidUndo";
            S phrase=fix?L"boor xung ":vni?L"tie6ng1 vie6t5":L"tieengs vieetj";
            if(placement)phrase=vni?L"bo63 sung ho62 so7 d9ia5 chinh1":L"boor sung hoof sow ddiaj chinhs";
            if(rapid)phrase=L" "+phrase;
            unsigned pastes=0;
            for(auto c:phrase){
                if(!owns()||pressed(VK_CONTROL)||pressed(VK_MENU)||pressed(VK_SHIFT)||!stroke(c==' '?VK_SPACE:upper(c)))return 47;
                if(a.clipboardUsed){++pastes;a.clipboardUsed=false;}
            }
            pump(240);
            bool ok=owns()&&a.matches(placement?L"bổ sung hồ sơ địa chính":fix?L"bổ sung ":L"tiếng việt");
            if(fontTest)std::cout<<"Output="<<utf8(a.encoded(L"bổ sung "))<<" ";
            std::cout<<"Global="<<a.opts.unicodeClipboard<<" MicroStation="<<a.opts.microClipboard<<" VNI="<<vni<<" ";
            std::cout<<"Unicode pastes="<<pastes<<" verified="<<ok<<" restored="<<!a.clipboard.active()<<std::endl;
            if(ok&&(which==L"clipUndo"||which==L"rapidUndo")){
                if(!stroke(VK_BACK))return 48;
                pump(180);ok=owns()&&a.matches(L"bổ xung");
                std::cout<<"Backspace="<<ok<<std::endl;
            }
            return ok&&(pastes>0||rapid)&&!a.clipboard.active()?0:50;
        }
        S sample=which==L"auto"?L"boor xung ":L"tieengs vieetj";
        for(auto c:sample)if(!stroke(c==' '?VK_SPACE:upper(c)))return 47;
        pump(350);
        bool ok=owns()&&a.matches(which==L"auto"?L"bổ sung ":L"tiếng việt");
        std::cout<<"MicroStation verified="<<ok<<std::endl;
        return ok?0:48;
    }
    if(host==L"Word"||host==L"Excel"){
        std::cout<<"app="<<utf8(a.app)<<" profile="<<utf8(a.profile)<<" field="<<utf8(classOf(a.current.field))<<" state="<<(int)a.checker.status(a.current)<<std::endl;
        describeFixture();
    }
    if(which==L"hotkeys"){
        if(pressed(VK_MENU)||pressed(VK_CONTROL)||pressed(VK_SHIFT)||!a.keyboard)return 35;
        runId=std::hash<S>{}(token);
        auto combo=[&](WORD first,WORD second){
            if(!owns()||!keyEvent(first))return false;
            pump(35);bool ok=stroke(second);
            INPUT release{};release.type=INPUT_KEYBOARD;release.ki.wVk=first;
            release.ki.dwFlags=KEYEVENTF_KEYUP;release.ki.dwExtraInfo=runId;
            SendInput(1,&release,sizeof(INPUT));pump(170);
            return ok&&owns();
        };
        bool ctrl=combo(VK_LCONTROL,VK_LSHIFT)&&!a.enabled;
        bool shift=combo(VK_LSHIFT,VK_LCONTROL)&&a.enabled;
        a.opts.switchKey=1;
        bool alt=chord('Z')&&!a.enabled;
        bool back=chord('Z')&&a.enabled;
        std::cout<<"CtrlShift="<<ctrl<<" ShiftCtrl="<<shift<<" AltZ="<<alt<<" restore="<<back<<std::endl;
        return ctrl&&shift&&alt&&back?0:36;
    }
    if(which==L"google"){
        if(host!=L"Chrome"||!starts(caption(testTop),token+L" | Google QA")||!a.keyboard||
            pressed(VK_CONTROL)||pressed(VK_SHIFT)||pressed(VK_MENU)||pressed(VK_LWIN))return 54;
        DWORD pid=0;GetWindowThreadProcessId(testTop,&pid);
        press(VK_F8);googlePid=pid;
        for(int i=0;i<130&&GetForegroundWindow()==testTop;i++){
            pump(110);
            if(owns()&&a.canEdit())break;
        }
        if(!owns()){std::cout<<"Google unavailable, no input sent."<<std::endl;return 55;}
        pump(700);
        std::cout<<"Google Search active="<<a.canEdit()<<" state="<<(int)a.checker.status(a.current)<<std::endl;
        describeFixture();
        Com<IUIAutomation> api;Com<IUIAutomationElement> e;
        if(!a.canEdit()||!a.smart()||!owns()||
            FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&api.ptr)))||
            FAILED(api->GetFocusedElement(&e.ptr))||!e.ptr)return 56;
        int type=0;BSTR id=nullptr,name=nullptr;
        e->get_CurrentControlType(&type);e->get_CurrentAutomationId(&id);e->get_CurrentName(&name);
        bool search=type==UIA_ComboBoxControlTypeId&&((id&&S(id)==L"APjFqb")||
            (name&&(S(name)==L"Tìm kiếm"||S(name)==L"Search")));
        SysFreeString(id);SysFreeString(name);
        if(!search)return 57;
        runId=std::hash<S>{}(token);
        for(auto c:S(L"boor sung")){
            if(!owns()||!stroke(c==' '?VK_SPACE:upper(c)))return 58;
            pump(115);
        }
        pump(550);bool ok=owns()&&a.matches(L"bổ sung");
        std::cout<<"Google Search boor sung -> bổ sung: "<<ok<<std::endl;
        return ok?0:59;
    }
    if(which==L"search"){
        if(host!=L"Chrome"||!a.keyboard||pressed(VK_MENU)||pressed(VK_CONTROL)||pressed(VK_SHIFT))return 40;
        runId=std::hash<S>{}(token);int failed=0;
        for(auto id:{L"search",L"lookup",L"pin2",L"readonly",L"select",L"next"}){
            if(S(id)!=L"search"){press(VK_TAB);pump(350);}
            S head=token+L" | "+id+L" | ";
            if(!owns()||!starts(caption(testTop),head))return 51;
            bool allowed=a.canEdit();std::cout<<utf8(id)<<" editable="<<allowed;
            describeFixture();
            if(S(id)==L"pin2"||S(id)==L"readonly"||S(id)==L"select"){if(allowed)++failed;continue;}
            S input=S(id)==L"lookup"?L"boor xung ":L"boor sung";
            for(auto c:input)if(!stroke(c==' '?VK_SPACE:upper(c)))return 52;
            pump(400);
            bool ok=allowed&&starts(caption(testTop),head+L"bổ sung | "+(S(id)==L"lookup"?L"8":L"7"));
            std::cout<<" result="<<utf8(caption(testTop))<<" ok="<<ok<<std::endl;
            if(!ok)++failed;
        }
        return failed?53:0;
    }
    if(which==L"mixedW"||which==L"sentence"){
        if((host!=L"Chrome"&&host!=L"Word"&&host!=L"Excel")||!owns()||!a.keyboard||
           !a.enabled||pressed(VK_MENU)||pressed(VK_CONTROL)||pressed(VK_SHIFT)||pressed(VK_CAPITAL))return 95;
        runId=std::hash<S>{}(token);
        a.opts.mode=Telex;a.opts.learning=true;
        auto row=[&](S input){
            for(auto c:input){
                if(!owns()||pressed(VK_MENU)||pressed(VK_CONTROL)||pressed(VK_SHIFT)||
                   !stroke(c==' '?VK_SPACE:c==8?VK_BACK:upper(c)))return false;
            }
            pump(220);return owns();
        };
        if(which==L"sentence"){
            auto choose=[&](){
                if(!owns()||pressed(VK_MENU)||pressed(VK_CONTROL)||pressed(VK_SHIFT)||!keyEvent(VK_LSHIFT))return false;
                pump(50);bool ok=stroke(VK_ESCAPE);
                int pending=a.pendingChoice;
                INPUT release{};release.type=INPUT_KEYBOARD;release.ki.wVk=VK_LSHIFT;
                release.ki.dwFlags=KEYEVENTF_KEYUP;release.ki.dwExtraInfo=runId;
                SendInput(1,&release,sizeof(INPUT));pump(300);
                std::cout<<"Choice queued="<<(pending==-3)<<" pending="<<a.pendingChoice<<" Shift="<<pressed(VK_SHIFT)
                    <<" pass="<<a.session.pass<<" smart="<<a.smart()<<" editable="<<a.canEdit()
                    <<" selected="<<a.opts.wordLanguages.size()<<" current="<<a.session.shown.size()<<std::endl;
                return ok&&owns();
            };
            if(!row(L"tooi caanf guwri file cho banj please send me a car now thawts now banhs test wngs dungj boor xung now"))return 101;
            if(a.session.shown!=L"now"||!a.opts.wordLanguages.empty())return 102;
            if(!choose()||a.opts.wordLanguages!=Table{{L"now",L"v"}})return 103;
            Store isolated;isolated.dir=fs::absolute("tmp/build")/token;
            Options loaded;
            if(!isolated.save(a.opts,false)||!isolated.load(loaded)||loaded.wordLanguages!=a.opts.wordLanguages)return 104;
            a.opts=loaded;
            if(!row(L" now now")||a.session.shown!=L"nơ")return 105;
            if(!choose()||a.opts.wordLanguages!=Table{{L"now",L"e"}})return 106;
            if(!row(L" now")||a.session.shown!=L"now")return 107;
            a.toggle();pump(200);
            if(a.enabled||!row(L" web wweb"))return 108;
            if(host==L"Excel")press(VK_RETURN);
            if(host==L"Chrome"&&!starts(caption(testTop),token+L" | plain | tôi cần gửi file cho bạn please send me a car now thắt nơ bánh tét ứng dụng bổ sung nơ nơ now now web wweb |"))return 109;
            std::cout<<"Sentence, auto-fix, Shift+Esc, INI reload, reverse choice and E: OK"<<std::endl;
            return 0;
        }
        if(!a.opts.detectEnglish||!row(L"w"))return 96;
        if(a.session.shown!=L"ư"||(host==L"Chrome"&&!starts(caption(testTop),token+L" | plain | ư |")))return 99;
        if(!row(L"eb wweb "))return 96;
        a.opts.restore=true;
        if(!row(L"web\b\beb www website windows tieengs vieetj nuowcs now test office excel hello world this is a test wngs dungj w ww boor xung "))return 96;
        a.toggle();pump(200);
        if(a.enabled||!row(L"web wweb office test aw uw"))return 97;
        if(host==L"Excel")press(VK_RETURN);
        if(host==L"Chrome"){
            S expected=L"web web web www website windows tiếng việt nước now test office excel hello world this is a test ứng dụng ư w bổ sung web wweb office test aw uw";
            if(!starts(caption(testTop),token+L" | plain | "+expected+L" |"))return 98;
        }
        std::cout<<"Mixed W: Vietnamese, restoration, Backspace and English complete"<<std::endl;
        return 0;
    }
    if(which==L"browser"||which==L"omnibox"){
        if(host!=L"Chrome"||!a.keyboard||pressed(VK_MENU)||pressed(VK_CONTROL)||pressed(VK_SHIFT))return 40;
        runId=std::hash<S>{}(token);
        auto typeText=[&](){
            for(auto c:S(L"tieengs vieetj"))if(!stroke(c==' '?VK_SPACE:upper(c)))return false;
            pump(370);return owns();
        };
        if(which==L"omnibox"){
            if(!chord('D'))return 41;
            pump(500);
            std::cout<<"Chrome toolbar active="<<a.canEdit()<<" field="<<utf8(classOf(a.current.field))<<std::endl;
            describeFixture();if(!a.canEdit())return 42;
            bool ok=!a.smart()&&typeText()&&a.matches(L"tiếng việt");
            press(VK_ESCAPE);
            std::cout<<"toolbar Vietnamese="<<ok<<std::endl;
            return ok?0:43;
        }
        int failures=0;
        for(auto id:{L"plain",L"line",L"secret",L"find",L"rich",L"chat",L"shippingAddress",L"typingArea",L"richInput",L"composer",L"otp"}){
            if(S(id)!=L"plain"){press(VK_TAB);pump(310);}
            if(!owns()||!starts(caption(testTop),token+L" | "+id+L" |"))return 44;
            bool allowed=a.canEdit(),ok=false;if(!allowed)describeFixture();
            if(S(id)==L"secret"||S(id)==L"otp")ok=!allowed;
            else if(typeText())ok=a.smart()&&caption(testTop).find(L"test=tiếng việt")!=S::npos;
            if(S(id)==L"richInput")ok=ok&&a.checker.surface(a.current)==Editor::Zalo;
            if(S(id)==L"composer")ok=ok&&a.checker.surface(a.current)==Editor::ChatGPT;
            std::cout<<utf8(id)<<" active="<<allowed<<" ok="<<ok<<std::endl;
            if(!ok){std::cout<<" state="<<int(a.checker.status(a.current))<<" editor="<<int(a.checker.surface(a.current))<<std::endl;failures++;}
        }
        std::cout<<"Remembered web route="<<utf8(a.methods.preferred(a.opts,methodKey(a.app,L"web")))<<std::endl;
        return failures?45:0;
    }
    if(which==L"learn"||which==L"common"){
        if(!a.keyboard||pressed(VK_MENU)||pressed(VK_SHIFT)||pressed(VK_CONTROL))return 37;
        runId=std::hash<S>{}(token);
        a.opts.learning=true;
        auto row=[&](S input){
            for(auto c:input)if(!stroke(c==' '?VK_SPACE:(WORD)upper(c)))return false;
            return true;
        };
        bool learning=which==L"learn",ok=true;
        if(learning){
            for(int n=0;n<3&&ok;n++){
                ok=row(L"nghieejpp")&&stroke(VK_BACK);
                bool hasEdit=!a.session.edited.from.empty();
                ok=ok&&stroke(VK_SPACE);
                std::cout<<" edit="<<hasEdit<<" n="<<a.opts.counts[L"@nghiệpp>nghiệp"];
            }
            ok=ok&&a.lex.learned(a.opts,L"nghiệpp")==L"nghiệp"&&row(L"nghieejpp ");
        }else ok=row(L"camx own ");
        pump(410);ok=ok&&a.session.automatic;
        if(host==L"Chrome")ok=ok&&caption(testTop).find(learning?L"plain | nghiệp nghiệp nghiệp nghiệp":L"plain | cảm ơn")!=S::npos;
        if(host==L"Excel"&&owns())press(VK_RETURN);
        std::cout<<"Space correction="<<ok<<std::endl;
        return ok?0:38;
    }
    bool forceClipboard=which==L"clipboard";
    if(forceClipboard){a.opts.unicodeClipboard=true;which=L"autoUndo";}
    bool automatic=starts(which,L"auto")||which==L"speed";
    if(automatic||which==L"keys"||which==L"undo"||which==L"escape"||which==L"spell"||which==L"double"){
        if(pressed(VK_MENU)||pressed(VK_SHIFT)||pressed(VK_CONTROL)||pressed(VK_LWIN))return 25;
        runId=std::hash<S>{}(token);
        if(!a.keyboard)return 26;
        bool ok=true;
        bool spell=which==L"spell"||(automatic&&which!=L"autoTypo");
        for(auto c:S(spell?L"boor xung":which==L"double"?L"tris yuueej":L"tris yueej")){
            if(!stroke(c==' '?VK_SPACE:(WORD)upper(c))){ok=false;break;}
            std::cout<<utf8(a.session.context+a.session.shown)<<"|";
        }
        pump(150);
        if(!ok||a.session.keys.empty())std::cout<<" stopped owned="<<owns()<<" current="<<(a.current.top==testTop)<<" field="<<utf8(classOf(a.current.field))<<" state="<<(int)a.checker.status(a.current)<<std::endl;
        ok=ok&&IsWindowVisible(a.bubble)&&!a.session.items.empty()&&a.session.items.front().to==(spell?L"sung":L"tuệ");
        std::cout<<" suggestion="<<ok<<std::endl;
        if(automatic){
            if(which==L"autoSkip")ok=ok&&stroke(VK_ESCAPE);
            ok=ok&&stroke(VK_SPACE);pump(170);
            ok=ok&&(a.session.automatic==(which!=L"autoSkip"));
            if(which==L"autoUndo"){
                ok=ok&&stroke(VK_BACK)&&!a.session.undoReady&&a.session.pass;
                // Browser title updates lag the input event on the page.
                if(host==L"Chrome")pump(350);
            }
            if(host==L"Excel"&&owns())press(VK_RETURN);
            if(host==L"Chrome"){
                S expected=which==L"autoTypo"?L"trí tuệ ":which==L"autoUndo"?L"bổ xung":which==L"autoSkip"?L"bổ xung ":L"bổ sung ";
                for(int i=0;i<20&&owns()&&caption(testTop).find(L"plain | "+trim(expected))==S::npos;i++)pump(25);
                ok=ok&&caption(testTop).find(L"plain | "+trim(expected))!=S::npos&&
                    caption(testTop).find(L"size="+numberText((int)expected.size()))!=S::npos;
            }
            if(forceClipboard){
                pump(180);std::cout<<"Clipboard used="<<a.clipboardUsed<<" restored="<<!a.clipboard.active()<<std::endl;
                // Office and Chrome use native Unicode when paste is asynchronous.
                ok=ok&&!a.clipboardUsed&&!a.clipboard.active();
            }
            return ok?0:32;
        }
        if(which==L"escape")ok=ok&&stroke(VK_ESCAPE)&&!IsWindowVisible(a.bubble);
        else{
            ok=ok&&chord('1')&&a.session.undoReady;
            if(which==L"undo")ok=ok&&chord(VK_BACK)&&!a.session.undoReady;
        }
        if(owns()&&host==L"Excel")press(VK_RETURN);
        if(host==L"Chrome"){
            ok=ok&&caption(testTop).find(spell?L"plain | bổ sung":which==L"undo"||which==L"escape"?L"plain | trí yuệ":L"plain | trí tuệ")!=S::npos;
            if(spell){
                press(VK_TAB);pump(400);
                ok=ok&&a.canEdit()&&caption(testTop).find(L"line | bổ sung")!=S::npos;
                press(VK_TAB);pump(400);
                std::cout<<" protected="<<!a.canEdit()<<std::endl;
                ok=ok&&!a.canEdit()&&caption(testTop).find(L"secret | bổ sung")!=S::npos;
            }
        }
        return ok?0:27;
    }
    auto type=[&](S text){
        for(auto c:text){
            if(!owns()||a.current.top!=testTop)return false;
            KBDLLHOOKSTRUCT k{};
            k.vkCode=c==' '?VK_SPACE:c=='='?VK_OEM_PLUS:upper(c);
            k.scanCode=MapVirtualKeyW(k.vkCode,MAPVK_VK_TO_VSC);
            bool eaten=a.hook(WM_KEYDOWN,k);
            if(!owns())return false;
            if(!eaten){
                if(host==L"Excel"&&classOf(a.current.field)==L"excel7")press((WORD)k.vkCode);
                else if(!inject(a.current,{L"",S(1,c)}))return false;
            }
            pump(75);a.updateTarget();
            std::cout<<utf8(S(1,c))<<":"<<(eaten?"*":"")<<utf8(a.session.context+a.session.shown)<<" ";
        }
        pump(150);return owns();
    };
    if(which==L"formula"||which==L"number"){
        if(!type(which==L"formula"?L"=abs(-2)":L"1205"))return 15;
        bool safe=!a.canEdit()&&a.session.keys.empty();
        press(VK_RETURN);pump(150);return safe?0:16;
    }
    if(which==L"f2"){
        press(VK_F2);pump(200);
        bool safe=!a.canEdit()&&a.session.keys.empty();
        press(VK_ESCAPE);return safe?0:17;
    }
    return 8;
}
int wmain(int argc,wchar_t**argv){
    if(argc!=4)return 3;
    host=argv[1];token=argv[2];which=argv[3];
    if(host==L"Web"){
        if(!webqa::attach(token))return 61;
        testTop=webqa::window;
    }else if(!starts(token,L"SKeysQA")||token.size()!=19)return 4;
    exe=host==L"Word"?L"winword.exe":host==L"Excel"?L"excel.exe":host==L"Edge"?L"msedge.exe":L"chrome.exe";
    if(host==L"Edge")host=L"Chrome"; // Same offline fixture, distinct verified executable.
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(host==L"MicroStation"){
        bool secondary=starts(which,L"accessible_"),automation=starts(which,L"automation_");
        FieldCheck::withoutHtmlWindow=automation;
        FieldCheck::withoutHtmlMessage=secondary||automation;
        if(secondary||automation)which=which.substr(which.find(L'_')+1);
        exe=L"ustation.exe";EnumWindows(findCad,0);testTop=GetForegroundWindow();
        if(!owns())return 49;
    }
    for(int i=0;i<65&&!testTop;i++){EnumWindows(findHost,0);Sleep(100);}
    if(!testTop){std::cerr<<"No isolated window for "<<utf8(host)<<std::endl;return 5;}
    if(!cadMain&&host!=L"Web"){ShowWindow(testTop,SW_RESTORE);SetForegroundWindow(testTop);Sleep(650);}
    for(int i=0;i<220&&!owns()&&IsWindow(testTop);i++)Sleep(100);
    if(!owns()){
        std::cout<<"Could not activate fixture, no test input sent.\n";
        if(host==L"Chrome"&&processOf(testTop)==exe&&starts(caption(testTop),token+L" | "))PostMessageW(testTop,WM_CLOSE,0,0);
        CoUninitialize();return 6;
    }
    int rc=0;
    {
        UI app;u=&app;app.testing=true;
        rc=app.run(0);if(app.win)DestroyWindow(app.win);if(app.bubble)DestroyWindow(app.bubble);
        u=nullptr;
    }
    if(!keyTimings.empty()){
        std::sort(keyTimings.begin(),keyTimings.end());
        auto n=keyTimings.size();
        std::cout<<"Callback n="<<n<<" median_us="<<keyTimings[n/2]<<" p95_us="<<keyTimings[(n*95-1)/100]<<std::endl;
    }
    bool stillOurs=IsWindow(testTop)&&processOf(testTop)==exe&&starts(caption(testTop),token);
    if(!owns()&&which!=L"review"&&which!=L"stale"){
        std::cerr<<"Test window lost focus; results invalid."<<std::endl;
        if(!rc)rc=6;
    }
    if(googleWindow())PostMessageW(testTop,WM_CLOSE,0,0);
    if(stillOurs&&host==L"Chrome"&&starts(caption(testTop),token+L" | ")){
        std::cout<<utf8(caption(testTop))<<std::endl;PostMessageW(testTop,WM_CLOSE,0,0);
    }
    if(stillOurs&&host==L"Excel"&&rc&&classOf(testTop)==L"xlmain"&&starts(caption(testTop),token+L" - ")){
        // Leave edit mode so COM can close only this disposable workbook.
        PostMessageW(testTop,WM_KEYDOWN,VK_ESCAPE,0x10001);
        PostMessageW(testTop,WM_KEYUP,VK_ESCAPE,0xc0010001);
        Sleep(350);
    }
    CoUninitialize();return rc;
}

