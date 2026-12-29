#pragma once
// Only web controls which passed the shared password and metadata checks.
enum class Editor { Generic, Zalo, ChatGPT, Docs, Web, MicroAutomation };
// Identify the renderer on the focused window. Chromium derivatives and
// embedded WebViews can be hosted by an arbitrary application executable.
inline bool webSurface(const S&root,const S&field,const S&framework,const S&role){
    auto rendered=[](const S&cls){
        return starts(cls,L"chrome_widgetwin_")||cls==L"chrome_renderwidgethosthwnd"||
            cls==L"mozillawindowclass"||cls==L"mozillacompositorwindowclass"||
            cls==L"webviewwindowclass"||cls==L"webkitwebview"||cls==L"internet explorer_server";
    };
    return rendered(field)||rendered(root)||framework==L"chrome"||framework==L"chromium"||
           framework==L"firefox"||framework==L"gecko"||framework==L"edge"||framework==L"webkit"||
           role==L"textbox"||role==L"searchbox"||role==L"combobox";
}
inline bool extendedTextControl(CONTROLTYPEID type,const S&role,bool web,bool micro){
    if(type==UIA_GroupControlTypeId)return web;
    if(type!=UIA_CustomControlTypeId&&type!=UIA_PaneControlTypeId)return false;
    return micro||role==L"textbox"||role==L"searchbox"||role==L"document"||web;
}
inline bool webToken(const S&classes,const S&word){
    return (L" "+classes+L" ").find(L" "+word+L" ")!=S::npos;
}
inline Editor richEditor(const S&identifier,const S&classes,const S&label){
    if(identifier==L"richinput"&&webToken(classes,L"rich-input"))return Editor::Zalo;
    if(identifier==L"prompt-textarea"||identifier==L"mobile-composer-prompt"||
       (webToken(classes,L"prosemirror")&&label.find(L"chatgpt")!=S::npos))
        return Editor::ChatGPT;
    return Editor::Generic;
}
inline bool sameWebText(const S&suffix,BSTR value,Editor editor){
    if(!value||suffix.size()!=SysStringLen(value))return false;
    for(size_t i=0;i<suffix.size();i++){
        if(value[i]==suffix[i])continue;
        if((editor==Editor::Zalo||editor==Editor::ChatGPT||editor==Editor::Web||editor==Editor::MicroAutomation)&&suffix[i]==L' '&&value[i]==0xa0)continue;
        return false;
    }
    return true;
}
inline S webId(IUIAutomationElement*e){
    BSTR id=nullptr;e->get_CurrentAutomationId(&id);S result=low(id?id:L"");SysFreeString(id);return result;
}
inline bool docsSurface(IUIAutomation*a,IUIAutomationElement*e,const S&label,S&identity){
    if(label!=L"nội dung tài liệu"&&label!=L"document content")return false;
    BOOL off=FALSE;
    if(FAILED(e->get_CurrentIsOffscreen(&off))||!off)return false;
    Com<IUIAutomationTreeWalker> walker;
    if(FAILED(a->get_RawViewWalker(&walker.ptr))||!walker.ptr)return false;
    Com<IUIAutomationElement> parent;auto node=e;
    for(int i=0;i<3;i++){
        Com<IUIAutomationElement> next;
        if(FAILED(walker->GetParentElement(node,&next.ptr))||!next.ptr)return false;
        std::swap(parent.ptr,next.ptr);node=parent.ptr;
        CONTROLTYPEID type=0;if(FAILED(node->get_CurrentControlType(&type)))return false;
        if(i<2&&type!=UIA_DocumentControlTypeId)return false;
        if(i==0&&webId(node)!=L"rootwebarea")return false;
    }
    BSTR classes=nullptr,role=nullptr;node->get_CurrentClassName(&classes);node->get_CurrentAriaRole(&role);
    S cls=low(classes?classes:L"");
    bool docs=role&&S(role)==L"application"&&webToken(cls,L"docs-gm")&&webToken(cls,L"docscommonwiz");
    SysFreeString(classes);SysFreeString(role);if(!docs)return false;
    SAFEARRAY* ids=nullptr;
    if(FAILED(e->GetRuntimeId(&ids))||!ids)return false;
    if(SafeArrayGetDim(ids)==1&&SafeArrayGetElemsize(ids)==sizeof(int)&&ids->rgsabound[0].cElements<=32){
        int *p=nullptr;
        if(SUCCEEDED(SafeArrayAccessData(ids,(void**)&p))){
            for(ULONG i=0;i<ids->rgsabound[0].cElements;i++)identity+=numberText(p[i])+L"/";
            SafeArrayUnaccessData(ids);
        }
    }
    SafeArrayDestroy(ids);return !identity.empty();
}
inline bool docsPlaceholder(IUIAutomationTextRange*r){
    BSTR s=nullptr;
    bool marker=SUCCEEDED(r->GetText(2,&s))&&s&&SysStringLen(s)==1&&s[0]==0xa0;
    SysFreeString(s);return marker;
}
// Docs exposes a selected NBSP or an empty caret in an off-screen iframe.
// The canvas text is not present in this UIA text range. Keep at most
// a short uninterrupted run typed by this keyboard in that exact editor.
struct DocsRun {
    S id,tail;
    ULONGLONG stamp=0;
    void clear(){id.clear();tail.clear();stamp=0;}
    bool live(const S&key,ULONGLONG now)const{return !key.empty()&&id==key&&now-stamp<3000;}
    bool matches(const S&key,const S&suffix,ULONGLONG now)const{
        return live(key,now)&&!suffix.empty()&&suffix.size()<=64&&ends(tail,suffix);
    }
    bool track(const S&key,const Change&change,ULONGLONG now){
        if(key.empty()||(!id.empty()&&!live(key,now))||!ends(tail,change.from)){clear();return false;}
        tail.resize(tail.size()-change.from.size());tail+=change.to;
        if(tail.size()>64)tail.erase(0,tail.size()-64);
        id=key;stamp=now;return true;
    }
};
