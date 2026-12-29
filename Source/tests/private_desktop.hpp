#pragma once
#include <windows.h>
#include <string>

namespace sktest {
inline std::wstring objectName(HANDLE h){
    wchar_t name[260]{};DWORD n=0;
    return GetUserObjectInformationW(h,UOI_NAME,name,sizeof(name),&n)?name:L"";
}
inline bool privateDesktop(){
    auto desktop=GetThreadDesktop(GetCurrentThreadId());
    BOOL input=TRUE;DWORD n=0;
    return objectName(desktop).find(L"SKeysTest_")==0&&
        GetUserObjectInformationW(desktop,UOI_IO,&input,sizeof(input),&n)&&!input;
}
}
