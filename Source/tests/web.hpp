#pragma once
// Manual, opt-in integration test. Inspect only the specified foreground
// Chrome window, never open/close a tab or press Enter. Don't log text.
namespace webqa{
static HWND window;
static S title;
static DWORD pid;
static bool ownsWindow(){
    DWORD p=0;GetWindowThreadProcessId(window,&p);
    return p&&p==pid&&GetForegroundWindow()==window&&caption(window)==title&&processOf(window)==L"chrome.exe";
}
static bool attach(const S&arg){
    window=(HWND)(ULONG_PTR)wcstoul(arg.c_str(),nullptr,10);
    if(!window||GetForegroundWindow()!=window)return false;
    GetWindowThreadProcessId(window,&pid);title=caption(window);
    return ownsWindow()&&classOf(window)==L"chrome_widgetwin_1"&&
        (starts(title,L"S-Keys · Kiểm tra gõ tiếng Việt")||title.find(L"ChatGPT")!=S::npos||title.find(L"Zalo")!=S::npos);
}
static S id(IUIAutomationElement*e){
    BSTR text=nullptr;e->get_CurrentAutomationId(&text);S v=text?text:L"";SysFreeString(text);return v;
}
// Require the same editor before every sample key. A real chat must be an
// empty draft in a new ChatGPT page or Zalo's own My Documents, never a contact.
struct Fixture {
    Com<IUIAutomation> api;
    Com<IUIAutomationElement> original;
    Com<IUIAutomationElement> privateHeader;
    static bool myDocuments(S v){
        std::replace(v.begin(),v.end(),(wchar_t)160,L' ');
        return trim(v)==L"My Documents";
    }
    bool isMyDocuments(){
        Com<IUIAutomationTreeWalker> w;Com<IUIAutomationElement> owner;
        if(FAILED(api->get_RawViewWalker(&w.ptr))||!w.ptr)return false;
        auto current=original.ptr;
        for(int i=0;i<13&&id(current)!=L"chatViewContainer";i++){
            Com<IUIAutomationElement> next;
            if(FAILED(w->GetParentElement(current,&next.ptr))||!next.ptr)return false;
            std::swap(owner.ptr,next.ptr);current=owner.ptr;
        }
        if(id(current)!=L"chatViewContainer")return false;
        auto find=[&](IUIAutomationElement*root,int property,const wchar_t*text,IUIAutomationElement**out){
            Com<IUIAutomationCondition> rule;
            VARIANT v{};v.vt=VT_BSTR;v.bstrVal=SysAllocString(text);
            auto hr=api->CreatePropertyCondition(property,v,&rule.ptr);VariantClear(&v);
            return SUCCEEDED(hr)&&rule.ptr&&SUCCEEDED(root->FindFirst(TreeScope_Descendants,rule.ptr,out))&&*out;
        };
        Com<IUIAutomationElement> head;
        bool header=find(current,UIA_AutomationIdPropertyId,L"header",&head.ptr);
        if(!header)return false;
        Com<IUIAutomationCondition> rule;
        VARIANT type{};type.vt=VT_I4;type.lVal=UIA_TextControlTypeId;
        Com<IUIAutomationElementArray> items;
        if(FAILED(api->CreatePropertyCondition(UIA_ControlTypePropertyId,type,&rule.ptr))||
           FAILED(head->FindAll(TreeScope_Descendants,rule.ptr,&items.ptr))||!items.ptr)return false;
        int count=0;items->get_Length(&count);
        for(int i=0;i<count&&i<15;i++){
            Com<IUIAutomationElement> item;
            if(FAILED(items->GetElement(i,&item.ptr))||!item.ptr)continue;
            BSTR n=nullptr;item->get_CurrentName(&n);
            S text=n?trim(n):L"";SysFreeString(n);
            if(myDocuments(text)){std::swap(item.ptr,privateHeader.ptr);return true;}
        }
        return false;
    }
    bool focused(){
        if(!ownsWindow()||!api.ptr||!original.ptr)return false;
        if(privateHeader.ptr){
            BSTR label=nullptr;BOOL hidden=TRUE;
            bool self=SUCCEEDED(privateHeader->get_CurrentName(&label))&&label&&myDocuments(label)&&
                SUCCEEDED(privateHeader->get_CurrentIsOffscreen(&hidden))&&!hidden;
            SysFreeString(label);if(!self)return false;
        }
        Com<IUIAutomationElement> e;BOOL same=FALSE;
        return SUCCEEDED(api->GetFocusedElement(&e.ptr))&&e.ptr&&
            SUCCEEDED(api->CompareElements(original.ptr,e.ptr,&same))&&same&&ownsWindow();
    }
    bool attach(Editor editor){
        if(!ownsWindow()||FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&api.ptr)))||
           FAILED(api->GetFocusedElement(&original.ptr))||!original.ptr)return false;
        if(editor==Editor::Docs)return starts(title,L"S-Keys · Kiểm tra gõ tiếng Việt (")&&focused();
        if(editor==Editor::Zalo){
            BSTR cls=nullptr;original->get_CurrentClassName(&cls);
            bool empty=cls&&webToken(cls,L"empty");SysFreeString(cls);
            bool self=title.find(L"Zalo")!=S::npos&&empty&&id(original.ptr)==L"richInput"&&isMyDocuments();
            std::cout<<"empty="<<empty<<" My Documents="<<self<<std::endl;
            return self&&focused();
        }
        if(editor!=Editor::ChatGPT||(!starts(title,L"ChatGPT - Google Chrome")&&
            title!=L"ChatGPT: Chat, Work, Create & Code with AI - Google Chrome"))return false;
        Com<IUIAutomationTextPattern> pt;Com<IUIAutomationTextRange> r;
        if(FAILED(original->GetCurrentPatternAs(UIA_TextPatternId,IID_PPV_ARGS(&pt.ptr)))||!pt.ptr||
           FAILED(pt->get_DocumentRange(&r.ptr))||!r.ptr)return false;
        BSTR s=nullptr;
        bool empty=SUCCEEDED(r->GetText(-1,&s))&&(!s||!SysStringLen(s)||S(s)==L"\n"||S(s)==L"\r\n"||S(s)==L"\x200b"||S(s)==L"\r");
        if(!empty&&s&&id(original.ptr)==L"mobile-composer-prompt"){
            Com<IUIAutomationValuePattern> v;BSTR value=nullptr;
            bool blank=SUCCEEDED(original->GetCurrentPatternAs(UIA_ValuePatternId,IID_PPV_ARGS(&v.ptr)))&&v.ptr&&
                SUCCEEDED(v->get_CurrentValue(&value))&&!SysStringLen(value);
            empty=blank&&(trim(s)==L"Trò chuyện với ChatGPT"||trim(s)==L"Hỏi ChatGPT"||trim(s)==L"Ask ChatGPT"||trim(s).empty());
            std::cout<<"Guest: empty value="<<blank<<" placeholder="<<empty<<" length="<<SysStringLen(s)<<std::endl;
            SysFreeString(value);
        }
        SysFreeString(s);
        if(!empty)std::cout<<"Draft not empty or unavailable, no input sent."<<std::endl;
        return empty&&focused();
    }
};
}
