#pragma once
#include "shared.hpp"
namespace sk::tsf {
// No path or executable is accepted from the command line. The only inputs
// are the two DLL resources in this EXE. Setup is never part of normal launch.
inline constexpr int payload(int bits){return bits==64?27:28;}
inline S dllName(int bits){return bits==64?L"SKeysTSF64.dll":L"SKeysTSF32.dll";}
inline fs::path destination(bool create=false){
    wchar_t* root=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFilesX64,KF_FLAG_DEFAULT,nullptr,&root)))return {};
    fs::path dir(root);CoTaskMemFree(root);
    for(S part:{S(L"S-Keys"),S(L"TSF"),version()}){
        dir/=part;
        if(create&&!CreateDirectoryW(dir.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return {};
        DWORD attr=GetFileAttributesW(dir.c_str());
        if(attr==INVALID_FILE_ATTRIBUTES||!(attr&FILE_ATTRIBUTE_DIRECTORY)||(attr&FILE_ATTRIBUTE_REPARSE_POINT))return {};
    }
    return dir;
}
inline bool bundled(const fs::path&file,int bits,bool create){
    auto r=FindResourceW(nullptr,MAKEINTRESOURCEW(payload(bits)),RT_RCDATA);
    if(!r)return false;
    DWORD size=SizeofResource(nullptr,r);
    auto data=(const BYTE*)LockResource(LoadResource(nullptr,r));
    if(!data||size<4096||size>16000000)return false;
    if(create){
        HANDLE out=CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(out!=INVALID_HANDLE_VALUE){
            DWORD n=0;bool ok=WriteFile(out,data,size,&n,nullptr)&&n==size&&FlushFileBuffers(out);
            CloseHandle(out);
            if(!ok){DeleteFileW(file.c_str());return false;}
        }else if(GetLastError()!=ERROR_FILE_EXISTS)return false;
    }
    HANDLE h=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    BY_HANDLE_FILE_INFORMATION info{};DWORD read=0;
    bool ok=GetFileInformationByHandle(h,&info)&&!(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&
        !info.nFileSizeHigh&&info.nFileSizeLow==size&&info.nNumberOfLinks==1;
    BYTE block[8192]{};
    for(DWORD pos=0;ok&&pos<size;pos+=sizeof(block)){
        DWORD n=std::min<DWORD>(sizeof(block),size-pos);
        ok=ReadFile(h,block,n,&read,nullptr)&&read==n&&memcmp(block,data+pos,n)==0;
    }
    CloseHandle(h);return ok;
}
enum class InstallState {Absent,Present,Other};
inline InstallState status(int bits){
    S key=S(L"SOFTWARE\\Classes\\CLSID\\")+className+L"\\InprocServer32";
    wchar_t path[MAX_PATH]{};DWORD cb=sizeof(path);
    HKEY k=nullptr;
    auto err=RegOpenKeyExW(HKEY_LOCAL_MACHINE,key.c_str(),0,KEY_QUERY_VALUE|
        (bits==64?KEY_WOW64_64KEY:KEY_WOW64_32KEY),&k);
    if(!err){
        err=RegGetValueW(k,nullptr,nullptr,RRF_RT_REG_SZ,nullptr,path,&cb);
        RegCloseKey(k);
        if(err)return InstallState::Other;
    }
    if(err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND)return InstallState::Absent;
    auto dir=destination();
    if(err||dir.empty()||_wcsicmp((dir/dllName(bits)).c_str(),path)||!bundled(path,bits,false))return InstallState::Other;
    return InstallState::Present;
}
inline S statusText(int bits){
    auto state=status(bits);
    return numberText(bits)+L" bit   ·   "+(state==InstallState::Present?L"Đã đăng ký COM":state==InstallState::Other?L"Cần kiểm tra":L"Chưa cài");
}
inline bool registrar(const fs::path&dir,int bits,bool add){
    auto path=dir/dllName(bits);
    if(!bundled(path,bits,false))return false;
    wchar_t sys[MAX_PATH]{};
    auto n=bits==64?GetSystemDirectoryW(sys,MAX_PATH):GetSystemWow64DirectoryW(sys,MAX_PATH);
    if(!n||n>=MAX_PATH)return false;
    auto exe=fs::path(sys)/L"regsvr32.exe";
    S line=L"\""+exe.wstring()+L"\" /s "+(add?L"":L"/u ")+L"\""+path.wstring()+L"\"";
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),line.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,sys,&si,&pi))return false;
    CloseHandle(pi.hThread);DWORD code=1;
    if(WaitForSingleObject(pi.hProcess,INFINITE)==WAIT_OBJECT_0)GetExitCodeProcess(pi.hProcess,&code);
    CloseHandle(pi.hProcess);
    return !code&&status(bits)==(add?InstallState::Present:InstallState::Absent);
}
inline int setup(bool add){
    if(!IsUserAnAdmin())return ERROR_ELEVATION_REQUIRED;
    for(int b:{64,32})if(status(b)==InstallState::Other)return ERROR_ALREADY_EXISTS;
    const auto dir=destination(add);
    if(dir.empty())return add?ERROR_PATH_NOT_FOUND:0;
    if(add){
        for(int b:{64,32})if(!bundled(dir/dllName(b),b,true))return ERROR_BAD_FORMAT;
        bool new64=status(64)==InstallState::Absent;
        if(new64&&!registrar(dir,64,true))return 64;
        if(status(32)==InstallState::Absent&&!registrar(dir,32,true)){
            if(new64)registrar(dir,64,false);
            return 32;
        }
        return 0;
    }
    for(int b:{32,64})if(status(b)==InstallState::Present&&!registrar(dir,b,false))return b;
    bool locked=false;
    for(int b:{32,64}){
        auto file=dir/dllName(b);
        if(bundled(file,b,false)&&!DeleteFileW(file.c_str()))locked=true;
    }
    if(!locked)RemoveDirectoryW(dir.c_str());
    return locked?ERROR_SHARING_VIOLATION:0;
}
inline HANDLE request(HWND parent,bool install){
    wchar_t file[MAX_PATH]{};auto n=GetModuleFileNameW(nullptr,file,MAX_PATH);
    if(!n||n>=MAX_PATH)return nullptr;
    SHELLEXECUTEINFOW info{};info.cbSize=sizeof(info);info.hwnd=parent;
    info.lpVerb=L"runas";info.lpFile=file;info.nShow=SW_SHOWNORMAL;
    info.lpParameters=install?L"--install-tsf":L"--remove-tsf";
    info.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_FLAG_NO_UI;
    return ShellExecuteExW(&info)?info.hProcess:nullptr;
}
}
