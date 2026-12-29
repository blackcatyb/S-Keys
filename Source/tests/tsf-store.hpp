#pragma once
// In-memory text store for the real Windows TSF manager. Never attaches to another app.
struct StoreACP final:ITextStoreACP,sk::tsf::Object{
    ITextStoreACPSink* sink=nullptr;
    sk::S value;
    LONG a=0,b=0;
    bool readonly=false;
    SK_REFS
    ~StoreACP(){if(sink)sink->Release();}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override{
        if(!out)return E_POINTER;*out=nullptr;
        if(id!=IID_IUnknown&&id!=__uuidof(ITextStoreACP))return E_NOINTERFACE;
        *out=static_cast<ITextStoreACP*>(this);AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE AdviseSink(REFIID id,IUnknown* s,DWORD) override {
        if(id!=__uuidof(ITextStoreACPSink))return E_NOINTERFACE;
        if(sink)sink->Release();sink=nullptr;
        return s->QueryInterface(IID_PPV_ARGS(&sink));
    }
    HRESULT STDMETHODCALLTYPE UnadviseSink(IUnknown*) override{
        if(sink)sink->Release();sink=nullptr;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE RequestLock(DWORD flags,HRESULT* hr) override{
        if(!sink)return E_FAIL;
        *hr=sink->OnLockGranted(flags);return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetStatus(TS_STATUS* s)override{*s={readonly?1u:0u,0};return S_OK;}
    HRESULT STDMETHODCALLTYPE QueryInsert(LONG first,LONG last,ULONG,LONG* start,LONG* end) override {
        *start=first;*end=last;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetSelection(ULONG,ULONG n,TS_SELECTION_ACP* sel,ULONG* count) override{
        if(!n)return E_INVALIDARG;
        *sel={a,b,{TS_AE_END,FALSE}};*count=1;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetSelection(ULONG n,const TS_SELECTION_ACP* sel)override{
        if(!n)return E_INVALIDARG;a=sel->acpStart;b=sel->acpEnd;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetText(LONG x,LONG y,WCHAR* out,ULONG max,ULONG* len,TS_RUNINFO* run,ULONG cap,ULONG* count,LONG* next)override{
        if(y<0)y=(LONG)value.size();
        if(x<0||x>y||y>(LONG)value.size())return TS_E_INVALIDPOS;
        ULONG n=out?std::min(max,ULONG(y-x)):ULONG(y-x);
        if(out&&n)std::copy_n(value.data()+x,n,out);
        if(len)*len=out?n:0;
        if(count)*count=cap&&run&&n?1:0;
        if(cap&&run&&n)*run={n,TS_RT_PLAIN};
        if(next)*next=x+n;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetText(DWORD,LONG x,LONG y,const WCHAR* str,ULONG n,TS_TEXTCHANGE* change)override{
        if(readonly||x<0||y<x||y>(LONG)value.size())return E_FAIL;
        value.replace(x,y-x,str,n);a=b=x+(LONG)n;
        if(change)*change={x,y,a};return S_OK;
    }
    HRESULT STDMETHODCALLTYPE InsertTextAtSelection(DWORD f,const WCHAR* str,ULONG n,LONG*x,LONG*y,TS_TEXTCHANGE*ch) override{
        if(x)*x=a;if(y)*y=a+(LONG)n;
        return f&TS_IAS_QUERYONLY?S_OK:SetText(0,a,b,str,n,ch);
    }
    HRESULT STDMETHODCALLTYPE GetEndACP(LONG*end) override{*end=(LONG)value.size();return S_OK;}
    HRESULT STDMETHODCALLTYPE GetActiveView(TsViewCookie*v) override{*v=1;return S_OK;}
    HRESULT STDMETHODCALLTYPE GetWnd(TsViewCookie,HWND*h)override{*h=nullptr;return S_OK;}
    HRESULT STDMETHODCALLTYPE RetrieveRequestedAttrs(ULONG,TS_ATTRVAL*,ULONG*n)override{*n=0;return S_OK;}
    HRESULT STDMETHODCALLTYPE RequestSupportedAttrs(DWORD,ULONG,const TS_ATTRID*)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE RequestAttrsAtPosition(LONG,ULONG,const TS_ATTRID*,DWORD)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE RequestAttrsTransitioningAtPosition(LONG,ULONG,const TS_ATTRID*,DWORD)override{return S_OK;}
#define UNUSED(method,...) HRESULT STDMETHODCALLTYPE method(__VA_ARGS__)override{return E_NOTIMPL;}
    UNUSED(GetFormattedText,LONG,LONG,IDataObject**)
    UNUSED(GetEmbedded,LONG,REFGUID,REFIID,IUnknown**)
    UNUSED(QueryInsertEmbedded,const GUID*,const FORMATETC*,BOOL*)
    UNUSED(InsertEmbedded,DWORD,LONG,LONG,IDataObject*,TS_TEXTCHANGE*)
    UNUSED(InsertEmbeddedAtSelection,DWORD,IDataObject*,LONG*,LONG*,TS_TEXTCHANGE*)
    UNUSED(FindNextAttrTransition,LONG,LONG,ULONG,const TS_ATTRID*,DWORD,LONG*,BOOL*,LONG*)
    UNUSED(GetACPFromPoint,TsViewCookie,const POINT*,DWORD,LONG*)
    UNUSED(GetTextExt,TsViewCookie,LONG,LONG,RECT*,BOOL*)
    UNUSED(GetScreenExt,TsViewCookie,RECT*)
#undef UNUSED
};
