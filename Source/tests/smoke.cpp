#include "../storage.hpp"
#include "../ids.hpp"
#include <iostream>
using namespace sk;
int main(){
    if(FindWindowW(L"SKeysWindow",nullptr))return 6;
    STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
    PROCESS_INFORMATION pi{};
    auto path=fs::absolute(L"Release/S-Keys.exe");
    S launch=S(1,34)+path.wstring()+S(1,34)+L" --tray";
    if(!CreateProcessW(path.c_str(),launch.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))return 1;
    HWND owned=nullptr;DWORD pid=0;
    for(int i=0;i<100;i++){
        Sleep(45);owned=FindWindowW(L"SKeysWindow",nullptr);
        if(owned&&GetWindowThreadProcessId(owned,&pid)&&pid==pi.dwProcessId&&GetDlgItem(owned,PanelMore)&&GetDlgItem(owned,PanelHide))break;
    }
    if(!owned||pid!=pi.dwProcessId||!GetDlgItem(owned,PanelHide))return 2;
    WaitForInputIdle(pi.hProcess,4000);
    Store store;Options o;store.locate();
    auto cfg=fs::exists(store.config())&&store.load(o);
    std::cout<<"Win32 main window ready. Settings: "<<utf8(store.config().wstring())<<" parsed="<<cfg<<"\n";
    // Exercise only the window we just created. Compare persisted flags
    // with the actual controls after startup, including when another IME runs.
    auto command=[&](int id){return SendMessageW(owned,WM_COMMAND,id,0);};
    auto checked=[&](int id){return SendMessageW(GetDlgItem(owned,id),BM_GETCHECK,0,0)==BST_CHECKED;};
    command(PanelMore);bool external=checked(ToggleExternal);bool hidden=!IsWindowVisible(owned);
    command(101);bool automatic=checked(Auto),learn=checked(Learn);command(100);
    bool settings=external==o.desktop&&automatic==o.autoFix&&learn==o.learning&&hidden;
    std::cout<<"Startup external="<<external<<" autoFix="<<automatic<<" learning="<<learn<<" hidden="<<hidden<<" matches config="<<settings<<"\n";
    bool passed=true;
    if(o.autoFix&&o.mode==Telex&&o.preserve.empty()&&o.ignore.empty()&&o.preferences.empty()&&o.automatic.empty()){
        auto edit=GetDlgItem(owned,Trial);
        command(ResetTest);
        if(!edit)passed=false;
        auto expect=[&](const S&want){
            wchar_t buffer[32]{};SendMessageW(edit,WM_GETTEXT,32,(LPARAM)buffer);
            bool match=want==buffer;std::cout<<"Trial expected "<<utf8(want)<<" match="<<match<<"\n";
            if(!match)passed=false;
        };
        for(auto c:S(L"boor xung "))SendMessageW(edit,WM_CHAR,c,1);
        expect(L"bổ sung ");
        SendMessageW(edit,WM_CHAR,VK_BACK,1);expect(L"bổ xung");
        command(ResetTest);
    }
    // Target the tray handler in this disposable instance only.
    auto mode=[&](){wchar_t buf[32]{};SendMessageW(GetDlgItem(owned,Switch),WM_GETTEXT,32,(LPARAM)buf);return buf[0];};
    auto before=mode();
    SendMessageW(owned,WM_APP+1,1,WM_LBUTTONUP);
    bool left=mode()==L'E';
    SendMessageW(owned,WM_APP+1,1,WM_LBUTTONUP);
    left=left&&mode()==before;
    PostMessageW(owned,WM_APP+1,1,WM_RBUTTONUP);
    bool right=false;
    for(int n=0;n<40&&!right;n++){
        Sleep(25);GUITHREADINFO info{};info.cbSize=sizeof(info);
        right=GetGUIThreadInfo(pi.dwThreadId,&info)&&info.hwndMenuOwner==owned&&!IsWindowVisible(owned);
    }
    PostMessageW(owned,WM_CANCELMODE,0,0);
    Sleep(100);
    bool hiddenAfterCancel=!IsWindowVisible(owned);
    command(Open);bool opened=IsWindowVisible(owned)&&GetDlgItem(owned,PanelMore);
    std::cout<<"Tray left="<<left<<" right only menu="<<right<<" cancel hidden="<<hiddenAfterCancel<<" open panel="<<opened<<std::endl;
    passed=passed&&left&&right&&hiddenAfterCancel&&opened;
    PostMessageW(owned,WM_COMMAND,Quit,0);
    auto closed=WaitForSingleObject(pi.hProcess,5000)==WAIT_OBJECT_0;
    DWORD code=10;GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    std::cout<<"Exit="<<code<<"\n";return (cfg&&settings&&passed&&closed&&code==0)?0:3;
}
