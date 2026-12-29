#pragma once
// Called by the matching system registrar only after explicit installation.
namespace sk::tsf {
inline S classKey(){return S(L"SOFTWARE\\Classes\\CLSID\\")+className;}
inline S serverKey(){return classKey()+L"\\InprocServer32";}
inline HRESULT setServer(const S&path){
    HKEY k=nullptr;
    auto status=RegCreateKeyExW(HKEY_LOCAL_MACHINE,serverKey().c_str(),0,nullptr,0,KEY_SET_VALUE,nullptr,&k,nullptr);
    if(status)return HRESULT_FROM_WIN32(status);
    auto set=[&](const wchar_t*name,const S&value){
        return RegSetValueExW(k,name,0,REG_SZ,(const BYTE*)value.c_str(),(DWORD)((value.size()+1)*sizeof(wchar_t)));
    };
    status=set(nullptr,path);if(!status)status=set(L"ThreadingModel",L"Apartment");
    RegCloseKey(k);return HRESULT_FROM_WIN32(status);
}
inline HRESULT clearServer(){
    for(auto k:{serverKey(),classKey()}){
        auto err=RegDeleteKeyW(HKEY_LOCAL_MACHINE,k.c_str());
        if(err&&err!=ERROR_FILE_NOT_FOUND&&err!=ERROR_PATH_NOT_FOUND)return HRESULT_FROM_WIN32(err);
    }
    return S_OK;
}
inline HRESULT registerProfile(bool add){
    wchar_t file[MAX_PATH]{};
    auto n=GetModuleFileNameW(module,file,MAX_PATH);
    if(!n||n>=MAX_PATH)return E_FAIL;
    wchar_t existing[MAX_PATH]{};DWORD cb=sizeof(existing);
    auto err=RegGetValueW(HKEY_LOCAL_MACHINE,serverKey().c_str(),nullptr,RRF_RT_REG_SZ,nullptr,existing,&cb);
    if(err!=ERROR_SUCCESS&&err!=ERROR_FILE_NOT_FOUND&&err!=ERROR_PATH_NOT_FOUND)return HRESULT_FROM_WIN32(err);
    if(!err&&_wcsicmp(existing,file))return HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);
    if(err&&!add)return S_OK;
    Local<ITfInputProcessorProfiles> profiles;
    Local<ITfCategoryMgr> categories;
    HRESULT hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&profiles.p));
    if(FAILED(hr))return hr;
    hr=CoCreateInstance(CLSID_TF_CategoryMgr,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&categories.p));
    if(FAILED(hr))return hr;
    if(add){
        const S name=L"S-Keys · Tiếng Việt";
        hr=setServer(file);
        if(SUCCEEDED(hr))hr=profiles->Register(service);
        if(SUCCEEDED(hr))hr=profiles->AddLanguageProfile(service,language,profile,name.c_str(),(ULONG)name.size(),file,n,0);
        if(SUCCEEDED(hr))hr=categories->RegisterCategory(service,GUID_TFCAT_TIP_KEYBOARD,service);
        if(SUCCEEDED(hr))return S_OK;
    }
    // Unregister removes this service's own language profile. It does not
    // change a global default, enable another keyboard, or touch user data.
    auto cat=categories->UnregisterCategory(service,GUID_TFCAT_TIP_KEYBOARD,service);
    auto tip=profiles->Unregister(service);
    if(!add&&FAILED(cat)&&cat!=HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND))return cat;
    if(!add&&FAILED(tip)&&tip!=HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND))return tip;
    auto cls=clearServer();
    return add?hr:cls;
}
inline HRESULT registration(bool add){
    auto hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(hr)&&hr!=RPC_E_CHANGED_MODE)return hr;
    HRESULT result=E_FAIL;
    try{result=registerProfile(add);}catch(...){result=E_OUTOFMEMORY;}
    if(SUCCEEDED(hr))CoUninitialize();
    return result;
}
}
extern "C" HRESULT WINAPI DllRegisterServer(){return sk::tsf::registration(true);}
extern "C" HRESULT WINAPI DllUnregisterServer(){return sk::tsf::registration(false);}
