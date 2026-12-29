#pragma once
#include "typing.hpp"
#include <memory>
#include <oleacc.h>
namespace sk {
struct Dispatch {
    std::shared_ptr<IDispatch> ptr;
    Dispatch()=default;
    explicit Dispatch(IDispatch*p):ptr(p,[](IDispatch*q){if(q)q->Release();}){}
    explicit operator bool()const{return ptr!=nullptr;}
    bool invoke(const wchar_t*name,WORD flags,VARIANT*out=nullptr,VARIANT*args=nullptr,UINT n=0)const{
        if(!ptr)return false;
        DISPID id,put=DISPID_PROPERTYPUT;LPOLESTR method=const_cast<LPOLESTR>(name);
        if(FAILED(ptr->GetIDsOfNames(IID_NULL,&method,1,LOCALE_USER_DEFAULT,&id)))return false;
        DISPPARAMS params{args,flags==DISPATCH_PROPERTYPUT?&put:nullptr,n,flags==DISPATCH_PROPERTYPUT?1u:0u};
        return SUCCEEDED(ptr->Invoke(id,IID_NULL,LOCALE_USER_DEFAULT,flags,&params,out,nullptr,nullptr));
    }
    Dispatch object(const wchar_t*name,int index=0)const{
        VARIANT v{},arg{};arg.vt=VT_I4;arg.lVal=index;
        IDispatch* result=nullptr;
        if(invoke(name,index?DISPATCH_PROPERTYGET|DISPATCH_METHOD:DISPATCH_PROPERTYGET,&v,index?&arg:nullptr,index?1:0)&&v.vt==VT_DISPATCH){
            result=v.pdispVal;v.vt=VT_EMPTY;
        }
        VariantClear(&v);return Dispatch(result);
    }
    bool read(S&text)const{
        VARIANT v{};bool ok=invoke(L"Text",DISPATCH_PROPERTYGET,&v)&&v.vt==VT_BSTR;
        if(ok)text.assign(v.bstrVal?v.bstrVal:L"",SysStringLen(v.bstrVal));
        VariantClear(&v);return ok;
    }
    bool setRange(int first,int end)const{
        VARIANT a[2]{};a[0].vt=a[1].vt=VT_I4;a[0].lVal=end;a[1].lVal=first;
        return invoke(L"SetRange",DISPATCH_METHOD,nullptr,a,2);
    }
    bool write(const S&s)const{
        VARIANT v{};v.vt=VT_BSTR;v.bstrVal=SysAllocStringLen(s.data(),(UINT)s.size());
        bool ok=v.bstrVal&&invoke(L"Text",DISPATCH_PROPERTYPUT,nullptr,&v,1);VariantClear(&v);return ok;
    }
};
}
