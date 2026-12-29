#pragma once
#include "storage.hpp"
#include "session.hpp"
#include "convert.hpp"
#include "dispatch.hpp"
#include <uiautomation.h>
#include <oleacc.h>
#include <mshtml.h>
#include <docobj.h>
#include "unicode_clipboard.hpp"
#include "privilege.hpp"
#include <atomic>
#include <mutex>
#include <thread>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <tlhelp32.h>
namespace sk {
inline S classOf(HWND hwnd){wchar_t text[150]={};GetClassNameW(hwnd,text,150);return low(text);}
inline HWND focused(HWND top,POINT* pt=nullptr){
    if(!top)return nullptr;
    GUITHREADINFO info{};info.cbSize=sizeof(info);
    if(!GetGUIThreadInfo(GetWindowThreadProcessId(top,nullptr),&info))return nullptr;
    if(pt&&info.hwndCaret){
        POINT p={info.rcCaret.left,info.rcCaret.bottom};
        ClientToScreen(info.hwndCaret,&p);*pt=p;
    }
    return info.hwndFocus;
}
inline S processOf(HWND top){
    DWORD pid=0;GetWindowThreadProcessId(top,&pid);
    auto proc=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!proc)return {};
    wchar_t path[2048]{};DWORD len=2048;
    BOOL ok=QueryFullProcessImageNameW(proc,0,path,&len);CloseHandle(proc);
    return ok?low(fs::path(path).filename().wstring()):L"";
}
inline unsigned imeFamily(const S&name){
    if(name==L"unikeynt.exe"||name==L"unikey.exe"||name==L"unikey64.exe")return 1;
    if(name==L"evkey64.exe"||name==L"evkey32.exe"||name==L"evkey.exe")return 2;
    return 0;
}
inline S otherIME(){
    auto h=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(h==INVALID_HANDLE_VALUE)return {};
    PROCESSENTRY32W p{};p.dwSize=sizeof(p);unsigned found=0;
    if(Process32FirstW(h,&p))do{found|=imeFamily(low(p.szExeFile));}while(found!=3&&Process32NextW(h,&p));
    CloseHandle(h);
    return found==3?L"UniKey và EVKey":found==1?L"UniKey":found==2?L"EVKey":L"";
}
inline bool isCad(const S&app){return app==L"acad.exe"||app==L"ustation.exe"||app==L"microstation.exe";}
inline bool cadEditor(HWND h){
    auto cls=classOf(h);auto flags=GetWindowLongPtrW(h,GWL_STYLE);
    return (cls==L"edit"||starts(cls,L"richedit"))&&(flags&ES_MULTILINE)&&!(flags&(ES_READONLY|ES_PASSWORD|ES_NUMBER|WS_DISABLED));
}
inline bool blockedApp(const S&app){
    static const Set a={L"cmd.exe",L"powershell.exe",L"pwsh.exe",L"windowsterminal.exe",L"conhost.exe",L"openconsole.exe",
        L"keepass.exe",L"keepassxc.exe",L"credentialuibroker.exe",L"consent.exe",L"1password.exe",L"bitwarden.exe",
        L"logonui.exe",L"mstsc.exe",L"putty.exe",L"mintty.exe",L"ssh.exe",L"s-keys.exe"};
    return app.empty()||a.count(app)||imeFamily(app);
}
// Application names only define exceptions. The focused field must also pass FieldCheck.
inline S appMode(const Options&opts,const S&app){
    if(blockedApp(app))return L"E";
    auto it=opts.apps.find(app);
    if(!opts.perApp||it==opts.apps.end())return L"V";
    return it->second==L"V"||it->second==L"G"?it->second:L"E";
}
template<typename T>struct Com{
    T* ptr=nullptr;
    Com()=default;Com(const Com&)=delete;
    T* operator->()const{return ptr;}
    ~Com(){if(ptr)ptr->Release();}
};
struct Target{
    HWND top=nullptr,field=nullptr;
    bool operator==(const Target& other)const{return top==other.top&&field==other.field;}
};
inline bool formsEdit(const S&cls){return starts(cls,L"windowsforms10.edit.");}
inline bool richEdit(const S&cls){
    return cls==L"richedit20w"||cls==L"richedit50w"||cls==L"richedit60w"||
           cls==L"richeditd2dpt"||cls==L"richeditd2d"||starts(cls,L"windowsforms10.richedit");
}
inline bool directEdit(const Target&t){
    auto style=GetWindowLongPtrW(t.field,GWL_STYLE);
    auto cls=classOf(t.field);
    return (cls==L"edit"||((formsEdit(cls)||richEdit(cls))&&IsWindowUnicode(t.field)))&&
           !(style&(ES_PASSWORD|ES_READONLY|ES_NUMBER|WS_DISABLED));
}
inline bool eligible(const Target&t){
    return t.top&&t.field&&t.top==GetForegroundWindow()&&t.field==focused(t.top)&&IsWindowVisible(t.field)&&IsWindowEnabled(t.field);
}
inline bool microEditorTitle(const S&title,bool native=false){
    auto text=low(trim(title));
    for(auto&c:text)if(c==0x2013||c==0x2014||c==L':')c=L'-';
    if(text==L"text editor")return true;
    auto split=text.find(L'-');
    if(split==S::npos||trim(text.substr(0,split))!=L"text editor")return false;
    auto mode=trim(text.substr(split+1));
    if(native)return mode==L"dialog box"||mode==L"wysiwyg";
    return mode==L"word processor";
}
// The Word Processor can float or live under the main CAD window.
// Match its actual ancestor, never another web view in the same process.
inline bool microHost(const Target&t,const S&name,bool native){
    if(name!=L"ustation.exe"||!IsChild(t.top,t.field))return false;
    if(native){
        auto cls=classOf(t.field);
        if(!(cls==L"edit"||formsEdit(cls)||richEdit(cls)||starts(cls,L"richedit"))||!IsWindowUnicode(t.field)||
           (GetWindowLongPtrW(t.field,GWL_STYLE)&(ES_READONLY|ES_PASSWORD|ES_NUMBER|WS_DISABLED)))return false;
    }else if(classOf(t.field)!=L"internet explorer_server")return false;
    DWORD a=0,b=0;GetWindowThreadProcessId(t.top,&a);GetWindowThreadProcessId(t.field,&b);
    if(!a||a!=b)return false;
    for(HWND h=GetParent(t.field);h;h=GetParent(h)){
        auto c=classOf(h);
        if(c==L"mstnchild"||c==L"#32770"||c==L"mstntop"||h==t.top||starts(c,L"windowsforms10.window.")){
            wchar_t title[128]{};GetWindowTextW(h,title,128);
            if(native){
                // The two V8i search fields are single-line WinForms EDITs without TextPattern.
                auto label=low(trim(title));
                if(label==L"find/replace text"||label==L"text editor - line editor")return true;
            }
            if(microEditorTitle(title,native)&&(!native||(GetWindowLongPtrW(t.field,GWL_STYLE)&ES_MULTILINE)))return true;
        }
        if(h==t.top)break;
    }
    return false;
}
inline bool microText(const Target&t,const S&name){return microHost(t,name,false);}
inline bool microNative(const Target&t,const S&name){return microHost(t,name,true);}
// V8i search history can select an auto-completed suffix on WM_CHAR.
// Insert a literal printable key into this control's current selection.
// No selection contents or search history are read.
inline bool microLiteral(const Target&t,const S&name,wchar_t ch,bool automation=false){
    if(name!=L"ustation.exe"||ch<32||ch>126)return false;
    // With UIA on V8i, a queued printable key can still be awaiting
    // TranslateMessage when the next key already requests its text range.
    // Keep literal and composed characters on the same synchronous path.
    if(automation&&microText(t,name)&&IsWindowUnicode(t.field)&&eligible(t)){
        DWORD_PTR result=0;SetLastError(ERROR_SUCCESS);
        if(SendMessageTimeoutW(t.field,WM_CHAR,ch,1,SMTO_ABORTIFHUNG|SMTO_BLOCK|SMTO_ERRORONEXIT,45,&result))return true;
        // A timed-out delivery may already have changed the editor.
        return GetLastError()==ERROR_TIMEOUT;
    }
    if(!formsEdit(classOf(t.field))||
       !microNative(t,name)||!eligible(t))return false;
    wchar_t title[128]{};GetWindowTextW(t.top,title,128);
    if(low(trim(title))!=L"find/replace text")return false;
    wchar_t value[2]={ch,0};DWORD_PTR result=0;
    return eligible(t)&&SendMessageTimeoutW(t.field,EM_REPLACESEL,TRUE,(LPARAM)value,
        SMTO_ABORTIFHUNG|SMTO_BLOCK|SMTO_ERRORONEXIT,45,&result)!=0;
}
// Other single-line V8i edits only qualify for a metadata check. This alone
// never authorizes reading a suffix, composing a word or changing a control.
inline bool microCandidate(const Target&t,const S&name){
    if(name!=L"ustation.exe"||!IsChild(t.top,t.field)||!IsWindowUnicode(t.field)||
       (GetWindowLongPtrW(t.field,GWL_STYLE)&ES_MULTILINE)||!directEdit(t))return false;
    DWORD a=0,b=0;GetWindowThreadProcessId(t.top,&a);GetWindowThreadProcessId(t.field,&b);
    if(!a||a!=b)return false;
    bool dialog=false;
    for(HWND h=GetParent(t.field);h;h=GetParent(h)){
        auto c=classOf(h);
        if(c==L"mstnchild"||c==L"#32770"||starts(c,L"windowsforms10.window.")){
            wchar_t title[128]{};GetWindowTextW(h,title,128);
            S text=low(trim(title));
            for(auto term:{L"key-in",L"keyin",L"command",L"accudraw",L"coordinate",L"password"})
                if(text.find(term)!=S::npos)return false;
            if(!text.empty())dialog=true;
        }
        if(h==t.top)break;
    }
    return dialog;
}
inline bool microLabel(S label){
    label=strip(low(trim(label)));
    if(!label.empty()&&label.back()==L':')label.pop_back();
    static const Set names={L"name",L"model name",L"level name",L"style name",L"description",L"note",L"notes",
        L"comment",L"comments",L"text",L"title",L"find",L"replace",L"replace with",
        L"ten",L"mo ta",L"noi dung",L"ghi chu",L"tieu de",L"tim",L"thay the"};
    return names.count(trim(label))!=0;
}
// UI Automation is isolated from the UI thread. Observe only approved controls.
// No Value property, document scan, clipboard access, or history.
enum class FieldState {Waiting,Unsupported,Protected,ReadOnly,Selection,Plain,Typing};
inline bool privateField(S meta){
    // Split camel-case ids before folding accents. "typingArea" is not "pin".
    S words=L" ";bool beforeLower=false;
    for(auto c:meta){
        if(lower(c)==upper(c)){if(words.back()!=L' ')words+=L' ';beforeLower=false;continue;}
        if(beforeLower&&lower(c)!=c)words+=L' ';
        beforeLower=upper(c)!=c;words+=lower(c);
    }
    words=strip(words)+L" ";
    for(auto term:{L" password ",L" password1 ",L" passcode ",L" mat khau ",L" otp ",L" one time ",L" pin ",L" email ",L" e mail ",L" verification ",L" ma xac ",L" ma bao mat ",L" credit card ",L" cvv ",L" cvc ",L" security code ",L" pass word ",L" pass code ",L" ma pin ",L" totp ",L" 2fa "})
        if(words.find(term)!=S::npos)return true;
    auto s=strip(low(meta));
    for(auto term:{L"password",L"passcode",L"pincode",L"pin_code",L"otpcode",L"one-time-code",L"creditcard",L"cc-number",L"cc-csc",L"email",L"2fa"})
        if(s.find(term)!=S::npos)return true;
    return false;
}
#include "webedit.hpp"
// Word's object model and Excel's active cell can expose the selected font
// before the editor has inserted a single glyph. Read only its family name.
inline S officeFamily(const Target&t,bool excel){
    if(!eligible(t)||classOf(t.field)!=(excel?L"excel7":L"_wwg"))return {};
    IDispatch*p=nullptr;
    if(FAILED(AccessibleObjectFromWindow(t.field,OBJID_NATIVEOM,IID_IDispatch,(void**)&p))||!p)return {};
    auto item=Dispatch(p).object(excel?L"ActiveCell":L"Selection");
    auto font=item.object(L"Font");
    VARIANT v{};S name;
    if(font.invoke(L"Name",DISPATCH_PROPERTYGET,&v)&&v.vt==VT_BSTR&&v.bstrVal&&SysStringLen(v.bstrVal)<=128)
        name=fontFamily(S(v.bstrVal,SysStringLen(v.bstrVal)));
    VariantClear(&v);
    return name;
}
inline S editFamily(const Target&t){
    if(!directEdit(t)||!eligible(t))return {};
    DWORD_PTR handle=0;LOGFONTW info{};
    if(!SendMessageTimeoutW(t.field,WM_GETFONT,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,20,&handle)||
       !handle||!GetObjectW((HFONT)handle,sizeof(info),&info))return {};
    return fontFamily(info.lfFaceName);
}
struct EditorCheck {
    bool ready=false,html=false,automation=false,formats=false;
    S face;
};
enum class ProofResult { Pending, Inconclusive, Delivered, Unchanged };
class FieldCheck {
    struct Receipt {
        S after,before;
        ProofResult result=ProofResult::Inconclusive;
    } receipt;
    unsigned receiptId=0;
    bool probeWanted=false;
    EditorCheck report;
    std::mutex guard;
    std::condition_variable changed;
    Target target,verified;
    S requested;
    unsigned ticket=0,done=0;
    ULONGLONG stamp=0;
    std::atomic<bool> stop{false};
    std::thread worker;
    bool ok=false,match=false,preferAutomation=false;
    FieldState state=FieldState::Waiting;
    Editor editor=Editor::Generic;
    S docId,face;
    POINT position{};
    bool hasPosition=false;
    // Legacy Edit may expose only ValuePattern. Never fetch the document
    // value. Bound the transient read to the current line up to the caret.
    static bool classic(const Target&t,const S&suffix,bool&matches,FieldState*state=nullptr){
        if(!directEdit(t))return false;
        auto send=[&](UINT m,WPARAM w,LPARAM l,DWORD_PTR&out){
            return SendMessageTimeoutW(t.field,m,w,l,SMTO_ABORTIFHUNG|SMTO_BLOCK,28,&out)!=0;
        };
        DWORD_PTR ignored=0,line=0,base=0;
        DWORD a=0,b=0;
        if(!send(EM_GETSEL,(WPARAM)&a,(LPARAM)&b,ignored))return false;
        if(a!=b){if(state)*state=FieldState::Selection;return false;}
        if(suffix.empty()){matches=true;return eligible(t);}
        if(!send(EM_LINEFROMCHAR,a,0,line)||!send(EM_LINEINDEX,line,0,base)||base>a)return false;
        size_t length=a-base;
        if(length<suffix.size()||length>4096)return false;
        S part(length+2,0);part[0]=static_cast<wchar_t>(length);
        DWORD_PTR copied=0;
        if(send(EM_GETLINE,line,(LPARAM)part.data(),copied)&&copied==length){
            matches=!part.compare(length-suffix.size(),suffix.size(),suffix);
        }
        SecureZeroMemory(part.data(),part.size()*sizeof(wchar_t));
        return eligible(t);
    }
    // Get a fresh document from the focused server. Some V8i configurations
    // expose the window through accessibility but not WM_HTML_GETOBJECT.
    static bool microDocument(const Target&t,Com<IHTMLDocument2>&doc){
        DWORD_PTR cookie=0;
        static UINT query=RegisterWindowMessageW(L"WM_HTML_GETOBJECT");
#ifdef SK_LIVE
        if(!withoutHtmlMessage)
#endif
        if(query&&SendMessageTimeoutW(t.field,query,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,35,&cookie)&&cookie&&
           SUCCEEDED(ObjectFromLresult(cookie,__uuidof(IHTMLDocument2),0,(void**)&doc.ptr))&&doc.ptr)return true;
#ifdef SK_LIVE
        if(withoutHtmlWindow)return false;
#endif
        Com<IAccessible> object;Com<IServiceProvider> provider;Com<IHTMLWindow2> window;
        return eligible(t)&&SUCCEEDED(AccessibleObjectFromWindow(t.field,OBJID_CLIENT,IID_PPV_ARGS(&object.ptr)))&&object.ptr&&
            SUCCEEDED(object->QueryInterface(IID_PPV_ARGS(&provider.ptr)))&&provider.ptr&&
            SUCCEEDED(provider->QueryService(IID_IHTMLWindow2,IID_PPV_ARGS(&window.ptr)))&&window.ptr&&
            SUCCEEDED(window->get_document(&doc.ptr))&&doc.ptr&&eligible(t);
    }
    // MicroStation V8i uses an editable MSHTML body. Never fetch the full body.
public:
#ifdef SK_LIVE
    static inline bool withoutHtmlMessage=false,withoutHtmlWindow=false;
#endif
    static bool microRange(const Target&t,const S&before,bool&matches,FieldState&result,const S*after=nullptr,
                           UnicodeClipboard*clip=nullptr,HWND owner=nullptr,bool*used=nullptr,
                           S*family=nullptr,const Converter*converter=nullptr,Encoding*activeCode=nullptr){
        if(!eligible(t)||!microText(t,processOf(t.top)))return false;
        Com<IHTMLDocument2> doc;Com<IHTMLElement> active;Com<IHTMLElement3> element;
        if(!microDocument(t,doc)||
           FAILED(doc->get_activeElement(&active.ptr))||!active.ptr||
           FAILED(active->QueryInterface(IID_PPV_ARGS(&element.ptr))))return false;
        VARIANT_BOOL editable=0;BSTR tag=nullptr;
        active->get_tagName(&tag);S node=tag?low(tag):L"";SysFreeString(tag);
        bool body=node==L"body"||node==L"p"||node==L"div"||node==L"span"||node==L"font";
        if(!body||FAILED(element->get_isContentEditable(&editable))||!editable){result=FieldState::ReadOnly;return false;}
        Com<IHTMLSelectionObject> sel;Com<IDispatch> d;Com<IHTMLTxtRange> r;
        if(FAILED(doc->get_selection(&sel.ptr))||!sel.ptr)return false;
        BSTR type=nullptr;sel->get_type(&type);S selection=type?low(type):L"";SysFreeString(type);
        if(selection!=L"none"){
            result=selection==L"text"?FieldState::Selection:FieldState::Unsupported;
            return false;
        }
        S suffix=before,replacementText;
        const S*replacement=after;
        if(family||converter){
            VARIANT value{};S name;BSTR command=SysAllocString(L"FontName");
            if(command&&SUCCEEDED(doc->queryCommandValue(command,&value))&&value.vt==VT_BSTR&&
               value.bstrVal&&SysStringLen(value.bstrVal)<=128)name=fontFamily(S(value.bstrVal,SysStringLen(value.bstrVal)));
            SysFreeString(command);VariantClear(&value);
            if(family)*family=name;
            if(converter&&activeCode&&after){
                // Resolve font, verify old glyphs and insert new glyphs in the
                // same MSHTML selection. Never reinterpret existing accents.
                auto next=encodingFor(name);
                suffix=converter->output(before,next);
                if(next!=*activeCode&&suffix!=converter->output(before,*activeCode))return false;
                replacementText=converter->output(*after,next);
                replacement=&replacementText;
                *activeCode=next;
            }
        }
        matches=suffix.empty();
        if(!suffix.empty()||replacement){
            if(suffix.size()>128||FAILED(sel->createRange(&d.ptr))||!d.ptr||
                FAILED(d->QueryInterface(IID_PPV_ARGS(&r.ptr))))return false;
        }
        if(!suffix.empty()){
            long moved=0;BSTR unit=SysAllocString(L"character");
            HRESULT hr=r->moveStart(unit,-(long)suffix.size(),&moved);SysFreeString(unit);
            if(SUCCEEDED(hr)&&moved==-(long)suffix.size()){
                BSTR part=nullptr;
                if(SUCCEEDED(r->get_text(&part))&&part){
                    // MSHTML can preserve a trailing space as a non-breaking space.
                    S plain(part,SysStringLen(part));
                    std::replace(plain.begin(),plain.end(),wchar_t(160),L' ');
                    matches=suffix==plain;
                }
                SysFreeString(part);
            }
        }
        if(replacement){
            if(!matches||!r.ptr||!eligible(t)||replacement->size()>100)return false;
            result=FieldState::Plain; // From here on, no caller retry after a possible write.
            if(clip&&!replacement->empty()){
                Com<IOleCommandTarget> commands;
                if(SUCCEEDED(doc->QueryInterface(IID_PPV_ARGS(&commands.ptr)))&&commands.ptr&&
                   clip->begin(owner,*replacement)){
                    // Select only the confirmed suffix, never issue Delete or
                    // Backspace before asking the Word Processor to paste.
                    if(!eligible(t)||!clip->current()||FAILED(r->select())){
                        clip->finish();return false;
                    }
                    HRESULT hr=eligible(t)&&clip->current()?commands->Exec(nullptr,OLECMDID_PASTE,
                        OLECMDEXECOPT_DONTPROMPTUSER,nullptr,nullptr):E_ABORT;
                    clip->finish();
                    if(hr==S_OK){if(used)*used=true;return true;}
                    if(!eligible(t)||FAILED(r->collapse(VARIANT_FALSE))||FAILED(r->select()))return false;
                    // Reconfirm the original characters before switching paths.
                    FieldState fallback{};
                    return microRange(t,before,matches,fallback,after,nullptr,nullptr,nullptr,nullptr,converter,activeCode);
                }
            }
            BSTR value=SysAllocStringLen(replacement->data(),(UINT)replacement->size());if(!value)return false;
            HRESULT hr=r->put_text(value);SysFreeString(value);
            if(FAILED(hr))return false;
            if(eligible(t)&&SUCCEEDED(r->collapse(VARIANT_FALSE)))r->select();
            return true;
        }
        result=FieldState::Plain;return eligible(t);
    }
private:
    static bool inspect(IUIAutomation*a,const Target&t,const S&suffix,bool&matches,POINT&pos,bool&located,
                        FieldState&result,Editor&kindOut,S&identity,S&family,IUIAutomationTextRange**verifiedRange=nullptr,bool prefer=false){
        family.clear();kindOut=Editor::Generic;identity.clear();result=FieldState::Unsupported;
        if(!eligible(t))return false;
        auto cls=classOf(t.field);
        if((cls==L"edit"||starts(cls,L"richedit")||formsEdit(cls)||richEdit(cls))&&
           (GetWindowLongPtrW(t.field,GWL_STYLE)&(ES_PASSWORD|ES_READONLY|ES_NUMBER|WS_DISABLED))){
            result=FieldState::Protected;return false;
        }
        S name=processOf(t.top);
        bool micro=microText(t,name);
        if(verifiedRange&&!micro)return false;
        if(micro&&!verifiedRange&&!prefer){
            result=FieldState::Waiting;
            if(microRange(t,suffix,matches,result,nullptr,nullptr,nullptr,nullptr,&family))return true;
            if(result!=FieldState::Waiting||!eligible(t))return false;
            // An unavailable HTML bridge is recoverable. A blocked, read-only
            // or selected range must never be retried as a different control.
            result=FieldState::Unsupported;
        }
        // Metadata only. The grid never becomes an editable field here.
        if(name==L"excel.exe"&&cls==L"excel7"){
            family=officeFamily(t,true);return false;
        }
        if(directEdit(t)&&((name==L"notepad.exe"&&cls==L"edit")||microNative(t,name))){
            bool valid=classic(t,suffix,matches,&result);if(valid){result=FieldState::Plain;family=editFamily(t);}return valid;
        }
        if(!a)return false;
        Com<IUIAutomationElement> e;
        if(FAILED(a->GetFocusedElement(&e.ptr))||!e.ptr)return false;
        DWORD pid=0,fieldPid=0;int owner=0;GetWindowThreadProcessId(t.top,&pid);
        GetWindowThreadProcessId(t.field,&fieldPid);
        if(!pid||!fieldPid||FAILED(e->get_CurrentProcessId(&owner)))return false;
        // Embedded renderers may live in another process. Require the focused
        // HWND to be a real child of this foreground window and owned by that provider.
        if((DWORD)owner!=pid&&((DWORD)owner!=fieldPid||!IsChild(t.top,t.field)||blockedApp(processOf(t.field))))return false;
        BOOL password=TRUE,focus=FALSE;
        CONTROLTYPEID type=0;
        if(FAILED(e->get_CurrentIsPassword(&password))||password){result=FieldState::Protected;return false;}
        if(FAILED(e->get_CurrentHasKeyboardFocus(&focus))||!focus||FAILED(e->get_CurrentControlType(&type)))return false;
        BSTR framework=nullptr,ariaRole=nullptr;
        auto root=classOf(t.top);
        if(!micro&&!webSurface(root,cls,L"",L""))e->get_CurrentFrameworkId(&framework);
        e->get_CurrentAriaRole(&ariaRole);
        S role=low(ariaRole?ariaRole:L"");
        bool web=!micro&&webSurface(root,cls,low(framework?framework:L""),role);
        SysFreeString(framework);SysFreeString(ariaRole);
        bool group=extendedTextControl(type,role,web,micro);
        bool combo=type==UIA_ComboBoxControlTypeId;
        if(type!=UIA_EditControlTypeId&&type!=UIA_DocumentControlTypeId&&!group&&!combo)return false;
        BSTR id=nullptr,desc=nullptr,aria=nullptr,klass=nullptr;
        e->get_CurrentAutomationId(&id);e->get_CurrentName(&desc);
        e->get_CurrentAriaProperties(&aria);e->get_CurrentClassName(&klass);
        S meta=S(id?id:L"")+L" "+(desc?desc:L"")+L" "+(aria?aria:L"");
        S kind=low(klass?klass:L""),label=low(desc?desc:L""),identifier=low(id?id:L"");
        SysFreeString(id);SysFreeString(desc);SysFreeString(aria);SysFreeString(klass);
        if(privateField(meta)){result=FieldState::Protected;return false;}
        if(role==L"password"||role==L"spinbutton"||role==L"slider"){result=FieldState::Protected;return false;}
        if(micro)kindOut=Editor::MicroAutomation;
        if(web){
            kindOut=richEditor(identifier,kind,label);
            if(kindOut==Editor::Generic)kindOut=Editor::Web;
        }
        auto folded=strip(low(meta));
        bool bare=web&&(kind==L"omniboxviewviews"||folded.find(L"omnibox")!=S::npos||
            folded.find(L"address bar")!=S::npos||folded.find(L"thanh dia chi")!=S::npos||folded.find(L"url")!=S::npos);
        bool needWritableRange=group||combo||micro;
        if(type==UIA_EditControlTypeId||combo){
            VARIANT prop;VariantInit(&prop);
            auto hr=e->GetCurrentPropertyValue(UIA_ValueIsReadOnlyPropertyId,&prop);
            bool known=SUCCEEDED(hr)&&prop.vt==VT_BOOL;
            bool deny=known&&prop.boolVal;
            VariantClear(&prop);
            if(deny){result=FieldState::ReadOnly;return false;}
            // A TextPattern-only provider can instead validate the caret range.
            needWritableRange=needWritableRange||!known;
        }
        if(name==L"ustation.exe"&&!(GetWindowLongPtrW(t.field,GWL_STYLE)&ES_MULTILINE)&&directEdit(t)){
            if(type!=UIA_EditControlTypeId||!microCandidate(t,name)||!microLabel(label))return false;
            UIA_HWND handle{};
            if(FAILED(e->get_CurrentNativeWindowHandle(&handle))||(HWND)handle!=t.field)return false;
            bool valid=classic(t,suffix,matches,&result);
            if(valid){result=FieldState::Plain;family=editFamily(t);}
            return valid;
        }
        Com<IUIAutomationTextPattern> pattern;
        if(FAILED(e->GetCurrentPatternAs(UIA_TextPatternId,__uuidof(IUIAutomationTextPattern),(void**)&pattern.ptr))||!pattern.ptr)
        {
            if(group||combo||micro||!directEdit(t)||!IsWindowUnicode(t.field))return false;
            UIA_HWND handle{};
            if(FAILED(e->get_CurrentNativeWindowHandle(&handle))||(HWND)handle!=t.field)return false;
            bool valid=classic(t,suffix,matches,&result);
            if(valid){result=FieldState::Plain;family=editFamily(t);}
            return valid;
        }
        Com<IUIAutomationTextRangeArray> ranges;Com<IUIAutomationTextRange> range;int count=0,diff=0;
        if(FAILED(pattern->GetSelection(&ranges.ptr))||!ranges.ptr||FAILED(ranges->get_Length(&count))||count!=1||
           FAILED(ranges->GetElement(0,&range.ptr))||!range.ptr||
           FAILED(range->CompareEndpoints(TextPatternRangeEndpoint_Start,range.ptr,TextPatternRangeEndpoint_End,&diff)))return false;
        VARIANT ro;VariantInit(&ro);
        bool hasState=SUCCEEDED(range->GetAttributeValue(UIA_IsReadOnlyAttributeId,&ro))&&ro.vt==VT_BOOL;
        bool readOnly=hasState&&ro.boolVal;
        VariantClear(&ro);if(readOnly||(needWritableRange&&!hasState)){result=FieldState::ReadOnly;return false;}
        if(web&&type==UIA_EditControlTypeId&&!bare&&hasState&&docsSurface(a,e.ptr,label,identity)){
            if(diff!=0&&!docsPlaceholder(range.ptr)){result=FieldState::Selection;return false;}
            kindOut=Editor::Docs;result=FieldState::Plain;return eligible(t);
        }
        if(diff!=0&&(!bare||!suffix.empty())){result=FieldState::Selection;return false;}
        result=bare?FieldState::Typing:FieldState::Plain;
        if(!bare&&!diff){
            // Read the format at the insertion point, before expanding the
            // range to verify a suffix. Never inspect a selected passage.
            if(name==L"winword.exe"&&cls==L"_wwg")family=officeFamily(t,false);
            if(family.empty()){
                VARIANT attr{};
                if(SUCCEEDED(range->GetAttributeValue(UIA_FontNameAttributeId,&attr))&&attr.vt==VT_BSTR&&
                   attr.bstrVal&&SysStringLen(attr.bstrVal)<=128)family=fontFamily(S(attr.bstrVal,SysStringLen(attr.bstrVal)));
                VariantClear(&attr);
            }
            if(family.empty()&&directEdit(t))family=editFamily(t);
        }
        if(suffix.empty()){
            matches=true;
            SAFEARRAY* arr=nullptr;
            if(SUCCEEDED(range->GetBoundingRectangles(&arr))&&arr){
                if(SafeArrayGetDim(arr)==1&&arr->rgsabound[0].cElements>=4&&SafeArrayGetElemsize(arr)==sizeof(double)){
                    double *v=nullptr;
                    if(SUCCEEDED(SafeArrayAccessData(arr,(void**)&v))){
                        if(v[3]>0&&v[3]<240&&v[2]<=30){
                            pos=POINT{LONG(v[0]),LONG(v[1]+v[3])};located=true;
                        }
                        SafeArrayUnaccessData(arr);
                    }
                }
                SafeArrayDestroy(arr);
            }
        }
        if(!suffix.empty()&&suffix.size()<=128){
            int moved=0,n=(int)suffix.size();
            if(SUCCEEDED(range->MoveEndpointByUnit(TextPatternRangeEndpoint_Start,TextUnit_Character,-n,&moved))&&moved==-n){
                BSTR val=nullptr;
                if(SUCCEEDED(range->GetText(n,&val))&&val)matches=sameWebText(suffix,val,kindOut);
                SysFreeString(val);
            }
        }
        if(!eligible(t))return false;
        if(verifiedRange&&micro&&matches&&result==FieldState::Plain&&!diff){
            *verifiedRange=range.ptr;range.ptr=nullptr;
        }
        return true;
    }
    void run(){
        CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        {
            Com<IUIAutomation> a;
            CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,__uuidof(IUIAutomation),(void**)&a.ptr);
            std::unique_lock<std::mutex> lk(guard);
            while(!stop){
                auto pending=[&]{return stop||ticket!=done||receipt.result==ProofResult::Pending;};
                if(!target.field)changed.wait(lk,pending);
                else changed.wait_for(lk,std::chrono::milliseconds(120),pending);
                if(stop)break;
                Target t=target;auto n=ticket;S suffix=requested;bool prefer=preferAutomation;
                // Idle verification is lower priority than an edit or focus change.
                // Its result never replaces the live selection / caret snapshot.
                bool verify=n==done&&receipt.result==ProofResult::Pending;
                auto id=receiptId;
                S before;
                if(verify){suffix=receipt.after;before=receipt.before;}
                bool probe=probeWanted&&suffix.empty();lk.unlock();
                bool same=false;
                bool located=false;POINT p{};
                FieldState reason=FieldState::Waiting;
                Editor kind=Editor::Generic;S identity,family;
                auto check=[&]{
                    if(!t.field)return false;
                    if(inspect(a.ptr,t,suffix,same,p,located,reason,kind,identity,family,nullptr,prefer))return true;
                    // Only fall back when the provider is absent, never after
                    // an explicit denial or a mismatch at the insertion point.
                    if(!prefer||reason!=FieldState::Unsupported||!eligible(t))return false;
                    same=false;return inspect(a.ptr,t,suffix,same,p,located,reason,kind,identity,family);
                };
                bool valid=check();
                if(verify){
                    auto result=ProofResult::Inconclusive;
                    if(valid&&reason==FieldState::Plain&&eligible(t)){
                        if(same)result=ProofResult::Delivered;
                        else{
                            lk.lock();bool retry=!stop&&ticket==n&&id==receiptId;lk.unlock();
                            if(retry&&!before.empty()){
                                suffix=before;same=false;reason=FieldState::Waiting;
                                if(check()&&same&&reason==FieldState::Plain&&eligible(t))result=ProofResult::Unchanged;
                            }
                        }
                    }
                    lk.lock();
                    if(id==receiptId){
                        receipt={};
                        if(n==ticket)receipt.result=result;
                    }
                    continue;
                }
                // A renderer can replace its UIA node during Tab navigation.
                // Retry a transient unsupported result, keeping explicit
                // password, selection and read-only responses final.
                if(!valid&&reason==FieldState::Unsupported&&suffix.empty()&&eligible(t)&&
                   webSurface(classOf(t.top),classOf(t.field),L"",L"")){
                    std::this_thread::sleep_for(std::chrono::milliseconds(12));
                    same=false;valid=check();
                }
                // A fast typist can get ahead of the text provider. Retry only the
                // same suffix in the same field, without relaxing equality.
                if(!suffix.empty()&&kind!=Editor::Docs&&!same&&eligible(t)&&(valid||classOf(t.field)==L"_wwg")){
                    std::this_thread::sleep_for(std::chrono::milliseconds(9));
                    same=false;valid=check();
                }
                EditorCheck sample;
                if(probe&&valid&&reason==FieldState::Plain&&microText(t,processOf(t.top))&&eligible(t)){
                    bool hit=false,hasRect=false;POINT at{};FieldState status=FieldState::Waiting;
                    S id,face;Editor route=Editor::Generic;
                    sample.html=microRange(t,L"",hit,status);
                    sample.automation=inspect(a.ptr,t,L"",hit,at,hasRect,status,route,id,face,nullptr,true)&&
                                      route==Editor::MicroAutomation&&status==FieldState::Plain;
                    sample.formats=UnicodeClipboard::compatibleFormats();
                    sample.face=family;sample.ready=eligible(t);
                }
                lk.lock();if(n==ticket){
                    if(sample.ready&&probeWanted){report=sample;probeWanted=false;}
                    if(suffix.empty()){hasPosition=located;position=p;}
                    face=valid||classOf(t.field)==L"excel7"?family:S{};
                    editor=valid?kind:Editor::Generic;docId=valid?identity:S{};
                    state=reason;verified=t;stamp=GetTickCount64();ok=valid;done=n;match=same;requested.clear();changed.notify_all();
                }
            }
        }
        CoUninitialize();
    }
public:
    // V8i can drop VK_PACKET even when UI Automation has a valid caret.
    // Select just the verified range and send UTF-16 straight to the focused
    // Unicode editor. Never erase a word with a speculative Backspace sequence.
    static bool automationWrite(const Target&t,const Change&wire,bool&started){
        if(!eligible(t)||!IsWindowUnicode(t.field)||wire.from.size()>100||wire.to.size()>100)return false;
        Com<IUIAutomation> api;Com<IUIAutomationTextRange> range;
        if(FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&api.ptr)))||!api.ptr)return false;
        S identity,family;POINT p{};FieldState state;Editor kind;
        bool match=false,located=false;
        if(!inspect(api.ptr,t,wire.from,match,p,located,state,kind,identity,family,&range.ptr)||
           !match||!range.ptr||kind!=Editor::MicroAutomation||!eligible(t))return false;
        if(!wire.from.empty()&&FAILED(range->Select()))return false;
        if(!eligible(t))return false;
        if(wire.to.empty()){
            if(wire.from.empty())return true;
            INPUT keys[2]{};
            for(auto&key:keys){key.type=INPUT_KEYBOARD;key.ki.wVk=VK_BACK;}
            keys[1].ki.dwFlags=KEYEVENTF_KEYUP;
            started=SendInput(2,keys,sizeof(INPUT))!=0;return started;
        }
        const auto deadline=GetTickCount64()+175;
        for(auto ch:wire.to){
            if(!eligible(t)||GetTickCount64()>deadline)return false;
            DWORD_PTR result=0;started=true;
            if(!SendMessageTimeoutW(t.field,WM_CHAR,ch,1,SMTO_ABORTIFHUNG|SMTO_BLOCK|SMTO_ERRORONEXIT,45,&result))return false;
        }
        return eligible(t);
    }
    bool startReceipt(Target t,const S&after,const S&before){
        std::lock_guard<std::mutex> lk(guard);
        if(!(t==target)||!ok||state!=FieldState::Plain||after.empty()||ticket!=done)return false;
        ++receiptId;receipt={after,before,ProofResult::Pending};changed.notify_all();return true;
    }
    ProofResult readReceipt(){
        std::lock_guard<std::mutex> lk(guard);
        return receipt.result;
    }
    void dropReceipt(){
        std::lock_guard<std::mutex> lk(guard);
        ++receiptId;receipt={};
    }
    void requestProbe(bool enable){
        std::lock_guard<std::mutex> lk(guard);
        probeWanted=enable;report={};changed.notify_all();
    }
    EditorCheck probeResult(){
        std::lock_guard<std::mutex> lk(guard);
        return report;
    }
    void start(){worker=std::thread([this]{run();});}
    ~FieldCheck(){
        {std::lock_guard<std::mutex> lk(guard);stop=true;}
        changed.notify_all();if(worker.joinable())worker.join();
    }
    void watch(Target t,bool prefer=false){
        std::lock_guard<std::mutex> lk(guard);
        // Re-evaluate a learned preference at the next poll. Keep the
        // verified field active between keystrokes in the same editor.
        preferAutomation=prefer;
        if(t==target)return;
        ++receiptId;receipt={};
        face.clear();target=t;state=FieldState::Waiting;ok=false;hasPosition=false;ticket++;requested.clear();changed.notify_all();
    }
    S family(Target t){
        std::lock_guard<std::mutex> lk(guard);
        return target==t&&verified==t&&GetTickCount64()-stamp<300?face:S{};
    }
    Editor surface(Target t){
        std::lock_guard<std::mutex> lk(guard);
        return target==t&&verified==t&&ok?editor:Editor::Generic;
    }
    S document(Target t){
        std::lock_guard<std::mutex> lk(guard);
        return target==t&&verified==t&&ok&&editor==Editor::Docs?docId:S{};
    }
    FieldState status(Target t){
        std::lock_guard<std::mutex> lk(guard);
        return target==t&&verified==t?state:FieldState::Waiting;
    }
    bool active(Target t,bool firstKey=false){
        std::unique_lock<std::mutex> lk(guard);
        if(firstKey&&t==target&&ticket!=done){
            auto n=ticket;
            changed.wait_for(lk,std::chrono::milliseconds(34),[&]{return done==n||ticket!=n;});
        }
        return t==target&&t==verified&&done==ticket&&ok&&GetTickCount64()-stamp<300;
    }
    bool caret(Target t,POINT&pt){
        std::lock_guard<std::mutex> lk(guard);
        if(!(t==verified)||!ok||!hasPosition)return false;
        pt=position;return true;
    }
    bool confirm(Target t,const S&suffix,const S&expectedDoc={}){
        std::unique_lock<std::mutex> lk(guard);
        if(!(t==target))return false;
        requested=suffix;auto n=++ticket;changed.notify_all();
        // The V8i MSHTML provider may be finishing a periodic font read
        // before it can check the caret. Wake as soon as the proof arrives.
        auto cls=classOf(t.field);
        int limit=cls==L"_wwg"?115:cls==L"internet explorer_server"&&editor!=Editor::MicroAutomation?155:60;
        bool ready=changed.wait_for(lk,std::chrono::milliseconds(limit),[&]{return done==n||ticket!=n;});
        if(!ready)requested.clear();
        return ready&&done==n&&ticket==n&&ok&&verified==t&&
               (expectedDoc.empty()?match:editor==Editor::Docs&&expectedDoc==docId);
    }
};
inline void compactChange(Change& ch){
    size_t i=0;
    while(i<ch.from.size()&&i<ch.to.size()&&ch.from[i]==ch.to[i])i++;
    ch.from.erase(0,i);ch.to.erase(0,i);
}
inline bool nativePasteField(HWND field){
    auto name=classOf(field);
    auto flags=GetWindowLongPtrW(field,GWL_STYLE);
    return (name==L"edit"||richEdit(name)||formsEdit(name))&&IsWindowUnicode(field)&&
        !(flags&(ES_READONLY|ES_PASSWORD|ES_NUMBER|WS_DISABLED));
}
enum class PasteResult{Skip,Done,Uncertain};
// The caller has verified the current text against the edit session. Recheck
// the selection and focus before replacing only the changed portion.
inline PasteResult pasteNative(const Target&t,const Change&ch,UnicodeClipboard*clip,HWND owner,
                               bool(*inFocus)(const Target&),bool allowDirect=false,bool*used=nullptr){
    if(!nativePasteField(t.field)||!inFocus(t)||ch.from.size()>100||ch.to.empty())return PasteResult::Skip;
    auto send=[&](UINT msg,WPARAM w,LPARAM l){
        DWORD_PTR result=0;
        return SendMessageTimeoutW(t.field,msg,w,l,SMTO_ABORTIFHUNG|SMTO_BLOCK|SMTO_ERRORONEXIT,65,&result)!=0;
    };
    DWORD start=0,end=0;
    auto position=[&]{return send(EM_GETSEL,(WPARAM)&start,(LPARAM)&end);};
    if(!position()||start!=end||start<ch.from.size())return PasteResult::Uncertain;
    DWORD caret=start,begin=caret-(DWORD)ch.from.size();
    // V8i intercepts Backspace / VK_PACKET in the Windows Forms search dialog.
    // When a paste is not safe, let the verified Unicode edit replace its selection.
    bool paste=clip&&clip->begin(owner,ch.to);
    if(!paste&&!allowDirect)return PasteResult::Skip;
    bool ok=inFocus(t)&&position()&&start==caret&&end==caret&&(!paste||clip->current());
    if(ok)ok=send(EM_SETSEL,begin,caret)&&position()&&start==begin&&end==caret;
    bool sent=ok&&inFocus(t)&&nativePasteField(t.field)&&
              (paste?(clip->current()&&send(WM_PASTE,0,0)):send(EM_REPLACESEL,TRUE,(LPARAM)ch.to.c_str()));
    if(paste)clip->finish();
    if(used)*used=paste&&sent;
    if(!inFocus(t)||!position())return PasteResult::Uncertain;
    if(sent&&start==end&&start==begin+ch.to.size())return PasteResult::Done;
    if(start==begin&&end==caret)send(EM_SETSEL,caret,caret);
    return PasteResult::Uncertain;
}
inline bool inject(const Target&t,Change ch,UnicodeClipboard*clip=nullptr,HWND owner=nullptr,bool*used=nullptr,bool nativeDirect=false,bool*nativeUsed=nullptr){
    if(!eligible(t))return false;
    compactChange(ch);
    if(ch.from.size()>100||ch.to.size()>1025)return false;
    std::vector<INPUT> v;
    auto emit=[&](WORD vk,WORD scan,DWORD flags){
        INPUT k{};k.type=INPUT_KEYBOARD;k.ki.wVk=vk;k.ki.wScan=scan;k.ki.dwFlags=flags;
        v.push_back(k);k.ki.dwFlags|=KEYEVENTF_KEYUP;v.push_back(k);
    };
    if(nativeUsed)*nativeUsed=false;
    if((clip||nativeDirect)&&!ch.to.empty()&&nativePasteField(t.field)){
        auto result=pasteNative(t,ch,clip,owner,eligible,nativeDirect,used);
        if(result!=PasteResult::Skip){
            if(nativeUsed)*nativeUsed=result==PasteResult::Done;
            return result==PasteResult::Done;
        }
    }
    for(size_t i=0;i<ch.from.size();i++)emit(VK_BACK,0,0);
    for(auto c:ch.to)emit(0,c,KEYEVENTF_UNICODE);
    return v.empty()||(eligible(t)&&SendInput((UINT)v.size(),v.data(),sizeof(INPUT))==v.size());
}
}
