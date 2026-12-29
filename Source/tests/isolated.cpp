// Test launcher for S-Keys. No arbitrary program argument and no SwitchDesktop.
#define WIN32_LEAN_AND_MEAN
#include "private_desktop.hpp"
#include <iostream>
#include <filesystem>
using namespace sktest;
using S=std::wstring;
namespace fs=std::filesystem;
// The hosted Windows VM runs its build service as administrator. Only the
// disposable release-test launcher drops its own integrity to standard user.
// Never adjust the token of another process, a developer account, or the app.
static bool standardUser(){
    HANDLE t=nullptr;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY|TOKEN_ADJUST_DEFAULT,&t))return false;
    alignas(TOKEN_MANDATORY_LABEL) BYTE info[sizeof(TOKEN_MANDATORY_LABEL)+SECURITY_MAX_SID_SIZE]{};
    DWORD n=0;
    if(!GetTokenInformation(t,TokenIntegrityLevel,info,sizeof(info),&n)){CloseHandle(t);return false;}
    auto sid=reinterpret_cast<TOKEN_MANDATORY_LABEL*>(info)->Label.Sid;
    DWORD level=*GetSidSubAuthority(sid,*GetSidSubAuthorityCount(sid)-1);
    bool ok=level>=SECURITY_MANDATORY_MEDIUM_RID;
    if(level>=SECURITY_MANDATORY_HIGH_RID){
        BYTE medium[SECURITY_MAX_SID_SIZE]{};n=sizeof(medium);
        TOKEN_MANDATORY_LABEL label{{medium,SE_GROUP_INTEGRITY}};
        ok=CreateWellKnownSid(WinMediumLabelSid,nullptr,medium,&n)&&
           SetTokenInformation(t,TokenIntegrityLevel,&label,DWORD(sizeof(label))+n);
    }
    CloseHandle(t);return ok;
}
int wmain(int argc,wchar_t** argv){
    if(argc!=2)return 1;
    S action=argv[1];
    if(action==L"check"){
        auto station=objectName(GetProcessWindowStation());
        auto desk=objectName(GetThreadDesktop(GetCurrentThreadId()));
        std::wcout<<L"Test desktop "<<station<<L"\\"<<desk<<L", isolated="<<privateDesktop()<<std::endl;
        return privateDesktop()?0:2;
    }
    if(action!=L"build"&&action!=L"release-test")return 3;
    if(action==L"release-test"&&(!getenv("GITHUB_ACTIONS")||!getenv("SK_TEST_RUNNER")||
        S(_wgetenv(L"SK_TEST_RUNNER"))!=L"github-hosted"))return 4;
    if(action==L"release-test"&&!standardUser())return 11;
    S name=L"SKeysTest_"+std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(GetTickCount64());
    // Use a new, non-input desktop with a display device so Win32 can lay out
    // controls. Clipboard testing additionally creates its own window station.
    auto station=GetProcessWindowStation();
    auto desktop=CreateDesktopW(name.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);
    if(!desktop||!SetThreadDesktop(desktop)||!privateDesktop()){
        std::cerr<<"Cannot verify isolated desktop: "<<GetLastError()<<std::endl;return 6;
    }
    S full=objectName(station)+L"\\"+name;
    std::wcout<<L"Private test desktop: "<<full<<L", UOI_IO=0"<<std::endl;
    wchar_t system[MAX_PATH]{};
    if(!GetSystemDirectoryW(system,MAX_PATH))return 7;
    auto shell=fs::path(system)/L"WindowsPowerShell"/L"v1.0"/L"powershell.exe";
    auto script=fs::absolute(action==L"build"?L"Source\\Build.ps1":L"Source\\tests\\ReleaseTest.ps1");
    S command=L"\""+shell.wstring()+L"\" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \""+
        script.wstring()+L"\""+(action==L"build"?L" -Isolated":L"");
    STARTUPINFOW startup{};startup.cb=sizeof(startup);startup.lpDesktop=full.data();
    startup.dwFlags=STARTF_USESHOWWINDOW|STARTF_USESTDHANDLES;startup.wShowWindow=SW_HIDE;
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
    auto log=CreateFileW(action==L"build"?L"tmp\\build\\isolated.log":L"tmp\\build\\release-test.log",
        GENERIC_WRITE,FILE_SHARE_READ,&sa,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(log==INVALID_HANDLE_VALUE)return 8;
    startup.hStdOutput=log;startup.hStdError=log;
    startup.hStdInput=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
    PROCESS_INFORMATION pi{};
    if(!CreateProcessW(shell.c_str(),command.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,nullptr,&startup,&pi)){
        std::cerr<<"Failed to start isolated test: "<<GetLastError()<<std::endl;return 9;
    }
    CloseHandle(pi.hThread);CloseHandle(log);CloseHandle(startup.hStdInput);
    WaitForSingleObject(pi.hProcess,INFINITE);DWORD code=10;
    GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hProcess);
    return int(code);
}
