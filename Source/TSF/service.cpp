// An in-process Windows TSF keyboard. No keyboard hook, clipboard or file I/O.
// Only the selected text service receives keys, only the focused context can change.
#include "../storage.hpp"
#include "../session.hpp"
#include "shared.hpp"
#include <inputscope.h>
#include <atomic>
#include <new>
namespace sk::tsf {
static HMODULE module;
static std::atomic<long> objects{0};
static constexpr GUID scopeGuid={0x1713dd5a,0x68e7,0x4a5b,{0x9a,0xf6,0x59,0x2a,0x59,0x5c,0x77,0x8d}};
template<class T> struct Local {
    T* p=nullptr;
    Local()=default;
    Local(const Local&)=delete;
    T* operator->(){return p;}
    ~Local(){if(p)p->Release();}
};
static S resource(int id){
    auto r=FindResourceW(module,MAKEINTRESOURCEW(id),RT_RCDATA);
    if(!r)return {};
    auto p=LockResource(LoadResource(module,r));
    return p?wide((const char*)p,(int)SizeofResource(module,r)):S{};
}
static bool disabled(ITfContext*c){
    TF_STATUS s{};
    if(FAILED(c->GetStatus(&s))||s.dwDynamicFlags&(TS_SD_READONLY|TS_SD_LOADING))return true;
    Local<ITfCompartmentMgr> m;
    if(FAILED(c->QueryInterface(IID_PPV_ARGS(&m.p)))||!m.p)return true;
    for(auto guid:{GUID_COMPARTMENT_KEYBOARD_DISABLED,GUID_COMPARTMENT_EMPTYCONTEXT}){
        Local<ITfCompartment> v;
        if(FAILED(m->GetCompartment(guid,&v.p))||!v.p)return true;
        VARIANT flag{};auto hr=v->GetValue(&flag);
        bool bad=FAILED(hr)||(flag.vt==VT_I4&&flag.lVal)||(flag.vt==VT_BOOL&&flag.boolVal);
        VariantClear(&flag);if(bad)return true;
    }
    return false;
}
static bool safeScope(ITfContext*c,TfEditCookie cookie,ITfRange*r,unsigned&cfg){
    Local<ITfReadOnlyProperty> p;
    if(FAILED(c->GetAppProperty(scopeGuid,&p.p))||!p.p)return !(cfg&NeedScope);
    VARIANT v{};HRESULT hr=p->GetValue(cookie,r,&v);
    Local<ITfInputScope> scope;
    if(SUCCEEDED(hr)&&v.vt==VT_UNKNOWN&&v.punkVal)v.punkVal->QueryInterface(IID_PPV_ARGS(&scope.p));
    bool empty=v.vt==VT_EMPTY;
    VariantClear(&v);
    if(!scope.p)return empty&&!(cfg&NeedScope);
    InputScope* items=nullptr;UINT count=0;
    bool safe=SUCCEEDED(scope->GetInputScopes(&items,&count))&&items&&count>0&&count<=24;
    for(UINT i=0;safe&&i<count;i++){
        switch(items[i]){
        case IS_TEXT:case IS_CHAT:case IS_CHAT_WITHOUT_EMOJI:case IS_SEARCH:case IS_SEARCH_INCREMENTAL:break;
        case IS_DEFAULT:if(cfg&NeedScope)safe=false;break;
        case IS_URL:cfg&=~Correct;break;
        default:safe=false;break;
        }
    }
    CoTaskMemFree(items);return safe;
}
struct Object{
    std::atomic<ULONG> refs{1};
    Object(){++objects;}
    virtual ~Object(){--objects;}
    ULONG add(){return ++refs;}
    ULONG release(){auto n=--refs;if(!n)delete this;return n;}
};
#define SK_REFS ULONG STDMETHODCALLTYPE AddRef()override{return add();} ULONG STDMETHODCALLTYPE Release()override{return release();}
struct Edit final:ITfEditSession,Object{
    ITfContext* ctx;
    unsigned flagsIn;
    wchar_t typed;
    Session state;
    const Lexicon& lex;
    bool consumed=false,accepted=false;
    Edit(ITfContext*c,unsigned f,wchar_t ch,const Session&s,const Lexicon&l):
        ctx(c),flagsIn(f),typed(ch),state(s),lex(l){ctx->AddRef();}
    ~Edit(){ctx->Release();}
    SK_REFS
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void**out)override{
        if(!out)return E_POINTER;
        *out=nullptr;
        if(id!=IID_IUnknown&&id!=__uuidof(ITfEditSession))return E_NOINTERFACE;
        *out=static_cast<ITfEditSession*>(this);AddRef();return S_OK;
    }
    HRESULT change(TfEditCookie cookie){
        TF_SELECTION sel{};ULONG count=0;
        if(ctx->GetSelection(cookie,TF_DEFAULT_SELECTION,1,&sel,&count)!=S_OK||count!=1||!sel.range)return S_FALSE;
        Local<ITfRange> range;range.p=sel.range;BOOL empty=FALSE;
        if(sel.style.fInterimChar||FAILED(range->IsEmpty(cookie,&empty))||!empty||!safeScope(ctx,cookie,range.p,flagsIn))return S_FALSE;
        Options opt;opt.mode=Method(flagsIn&3);opt.modern=(flagsIn&ModernAccent)!=0;
        opt.detectEnglish=!(flagsIn&NoEnglish);
        opt.sentenceLanguage=!(flagsIn&NoSentence);
        opt.autoFix=(flagsIn&Correct)!=0;opt.learning=false;opt.predict=false;
        Change edit=state.type(typed,opt,lex,opt.autoFix);
        if(!edit.handle||edit.from.size()>96||edit.to.size()>100)return S_FALSE;
        // Ordinary text goes through the application's normal key handling.
        if(edit.to==edit.from+typed||
           (typed==8&&edit.from.size()==edit.to.size()+1&&starts(edit.from,edit.to))){
            accepted=true;return S_OK;
        }
        if(edit.from.empty()){
            // First keystroke in a verified, collapsed range.
            if(opt.mode!=Telex||lower(typed)!=L'w'||edit.to!=compose(S(1,typed),Telex))return S_FALSE;
        }else{
            LONG n=0,len=(LONG)edit.from.size();
            if(FAILED(range->ShiftStart(cookie,-len,&n,nullptr))||n!=-len)return S_FALSE;
            wchar_t text[97]{};ULONG copied=0;
            auto hr=range->GetText(cookie,0,text,len,&copied);
            bool equal=SUCCEEDED(hr)&&copied==edit.from.size()&&edit.from.compare(0,copied,text,copied)==0;
            SecureZeroMemory(text,sizeof(text));
            if(!equal)return S_FALSE;
        }
        if(FAILED(range->SetText(cookie,0,edit.to.data(),(LONG)edit.to.size())))return S_FALSE;
        consumed=true;
        sel.style={TF_AE_NONE,FALSE};
        if(FAILED(range->Collapse(cookie,TF_ANCHOR_END))||FAILED(ctx->SetSelection(cookie,1,&sel)))return S_FALSE;
        accepted=true;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie cookie)override{
        try{return change(cookie);}catch(...){return E_FAIL;}
    }
};
struct Processor final:ITfTextInputProcessor,ITfKeyEventSink,Object{
    ITfKeystrokeMgr* keys=nullptr;
    TfClientId tid=0;
    HWND window=nullptr;
    Session state;
    Lexicon lex;
    ITfContext* prior=nullptr;
    unsigned lastFlags=0;
    ULONGLONG stamp=0;
    bool inside=false;
    SK_REFS
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void**out)override{
        if(!out)return E_POINTER;
        *out=nullptr;
        if(id==IID_IUnknown||id==__uuidof(ITfTextInputProcessor))*out=static_cast<ITfTextInputProcessor*>(this);
        else if(id==__uuidof(ITfKeyEventSink))*out=static_cast<ITfKeyEventSink*>(this);
        else return E_NOINTERFACE;
        AddRef();return S_OK;
    }
    void reset(){
        state.reset();if(prior)prior->Release();prior=nullptr;
    }
    void mark(HWND h){
        if(window==h&&(!h||ownsFocus(h)))return;
        reset();
        if(window&&threadOf(window)==GetCurrentThreadId()&&(ULONG_PTR)GetPropW(window,active)==GetCurrentThreadId())
            RemovePropW(window,active);
        window=nullptr;
        if(h&&threadOf(h)==GetCurrentThreadId()&&SetPropW(h,active,(HANDLE)(ULONG_PTR)GetCurrentThreadId()))window=h;
    }
    ~Processor(){mark(nullptr);reset();if(keys)keys->Release();}
    HRESULT STDMETHODCALLTYPE Activate(ITfThreadMgr* manager,TfClientId client)override{
        if(!manager||keys||client==0)return E_INVALIDARG;
        try{lex.build(L"",L"",resource(22),L"",resource(26),L"",resource(32));}catch(...){return E_FAIL;}
        if(lex.autoPairs.size()!=approvedCount||lex.english.size()<110000)return E_FAIL;
        auto hr=manager->QueryInterface(IID_PPV_ARGS(&keys));if(FAILED(hr))return hr;
        tid=client;hr=keys->AdviseKeyEventSink(tid,this,TRUE);
        if(FAILED(hr)){keys->Release();keys=nullptr;tid=0;return hr;}
        mark(GetForegroundWindow());return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Deactivate()override{
        mark(nullptr);reset();
        if(keys){auto old=keys;keys=nullptr;old->UnadviseKeyEventSink(tid);old->Release();tid=0;}
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnSetFocus(BOOL focus)override{mark(focus?GetForegroundWindow():nullptr);reset();return S_OK;}
    unsigned config(){
        if(!keys)return 0;
        mark(GetForegroundWindow());
        if(!window||!ownsFocus(window))return 0;
        auto controller=FindWindowW(L"SKeysWindow",nullptr);
        if(!controller||(ULONG_PTR)GetPropW(controller,owner)!=GetCurrentThreadId())return 0;
        if(!GetFocus()||GetPropW(controller,field)!=GetFocus())return 0;
        return (unsigned)(ULONG_PTR)GetPropW(controller,flags);
    }
    static wchar_t letter(WPARAM v){
        auto down=[](int k){return (GetKeyState(k)&0x8000)!=0;};
        if(down(VK_CONTROL)||down(VK_MENU)||down(VK_LWIN)||down(VK_RWIN))return 0;
        if(v>='A'&&v<='Z')return (wchar_t)(v+((down(VK_SHIFT)!=((GetKeyState(VK_CAPITAL)&1)!=0))?0:32));
        if((v>='0'&&v<='9'&&!down(VK_SHIFT))||v==VK_SPACE||v==VK_BACK)return (wchar_t)v;
        if((v>='0'&&v<='9')||(v>=VK_OEM_1&&v<=VK_OEM_3)||(v>=VK_OEM_4&&v<=VK_OEM_8)){
            BYTE state[256]{};wchar_t out[4]{};
            state[VK_SHIFT]=down(VK_SHIFT)?0x80:0;
            if(ToUnicodeEx((UINT)v,MapVirtualKeyW((UINT)v,MAPVK_VK_TO_VSC),state,out,4,4,GetKeyboardLayout(0))==1&&
               std::wstring_view(L"@./\\_:=-+?&%~").find(out[0])!=S::npos)return out[0];
        }
        return 0;
    }
    HRESULT STDMETHODCALLTYPE OnTestKeyDown(ITfContext*c,WPARAM v,LPARAM,BOOL*eat)override{
        if(!eat)return E_POINTER;
        *eat=FALSE;
        if(inside)return S_OK;
        if(!c||!(config()&Enabled)||!letter(v)){
            if(v!=VK_SHIFT&&v!=VK_LSHIFT&&v!=VK_RSHIFT)reset();
            return S_OK;
        }
        if(disabled(c)){reset();return S_OK;}
        *eat=TRUE;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnKeyDown(ITfContext*c,WPARAM v,LPARAM,BOOL*eat)override{
        if(!eat)return E_POINTER;
        *eat=FALSE;
        if(inside)return S_OK;
        return process(c,config(),letter(v),eat);
    }
    HRESULT process(ITfContext*c,unsigned cfg,wchar_t ch,BOOL*eat){
        *eat=FALSE;
        if(!c||!(cfg&Enabled)||!ch||disabled(c)){reset();return S_OK;}
        inside=true;
        try{
            auto now=GetTickCount64();
            if(prior!=c||lastFlags!=cfg||now-stamp>15000)reset();
            if(!prior){prior=c;prior->AddRef();}
            stamp=now;lastFlags=cfg;
            Local<Edit> request;request.p=new Edit(c,cfg,ch,state,lex);
            HRESULT result=E_FAIL;
            auto hr=c->RequestEditSession(tid,request.p,TF_ES_SYNC|TF_ES_READWRITE,&result);
            *eat=request->consumed;
            if(hr==S_OK&&result==S_OK&&request->accepted&&prior==c)state=std::move(request->state);
            else reset();
        }catch(...){reset();}
        inside=false;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnTestKeyUp(ITfContext*,WPARAM,LPARAM,BOOL*e)override{if(!e)return E_POINTER;*e=FALSE;return S_OK;}
    HRESULT STDMETHODCALLTYPE OnKeyUp(ITfContext*c,WPARAM w,LPARAM l,BOOL*e)override{return OnTestKeyUp(c,w,l,e);}
    HRESULT STDMETHODCALLTYPE OnPreservedKey(ITfContext*,REFGUID,BOOL*e)override{if(!e)return E_POINTER;*e=FALSE;return S_OK;}
};
struct Factory final:IClassFactory,Object{
    SK_REFS
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void**out)override{
        if(!out)return E_POINTER;*out=nullptr;
        if(id!=IID_IUnknown&&id!=IID_IClassFactory)return E_NOINTERFACE;
        *out=static_cast<IClassFactory*>(this);AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown*outer,REFIID id,void**out)override{
        if(!out)return E_POINTER;*out=nullptr;
        if(outer)return CLASS_E_NOAGGREGATION;
        try{auto p=new Processor;HRESULT hr=p->QueryInterface(id,out);p->Release();return hr;}
        catch(...){return E_OUTOFMEMORY;}
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock)override{objects+=lock?1:-1;return S_OK;}
};
}
extern "C" BOOL WINAPI DllMain(HINSTANCE dll,DWORD reason,LPVOID){
    if(reason==DLL_PROCESS_ATTACH)sk::tsf::module=dll;
    return TRUE;
}
extern "C" HRESULT WINAPI DllGetClassObject(REFCLSID cls,REFIID iid,void**out){
    if(!out)return E_POINTER;*out=nullptr;
    if(cls!=sk::tsf::service)return CLASS_E_CLASSNOTAVAILABLE;
    auto f=new(std::nothrow) sk::tsf::Factory;if(!f)return E_OUTOFMEMORY;
    auto hr=f->QueryInterface(iid,out);f->Release();return hr;
}
extern "C" HRESULT WINAPI DllCanUnloadNow(){
    return sk::tsf::objects==0?S_OK:S_FALSE;
}
#include "registration.hpp"
