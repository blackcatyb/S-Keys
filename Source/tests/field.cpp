// Integration test on dedicated Win32 edit controls. Changes are confined
// to this process. Running under an arbitrary filename exercises discovery.
#include "../desktop.hpp"
#include <iostream>
using namespace sk;
int main(){
    std::atomic<bool> ready{false};HWND host=nullptr,normal=nullptr,secret=nullptr;
    std::thread windows([&]{
        CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        host=CreateWindowExW(0,L"STATIC",L"SKeys QA · Generic Editor",WS_OVERLAPPEDWINDOW,60,60,500,230,nullptr,nullptr,nullptr,nullptr);
        normal=CreateWindowExW(0,L"EDIT",L"bổ xung",WS_CHILD|WS_VISIBLE|ES_MULTILINE,0,0,440,110,host,nullptr,nullptr,nullptr);
        secret=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_PASSWORD,0,110,200,30,host,nullptr,nullptr,nullptr);
        ShowWindow(host,SW_SHOW);SetForegroundWindow(host);SetFocus(normal);
        SendMessageW(normal,EM_SETSEL,7,7);
        ready=true;
        MSG msg;
        while(GetMessageW(&msg,nullptr,0,0)>0){
            if(msg.message==WM_APP+7){SetFocus(secret);continue;}
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        DestroyWindow(host);CoUninitialize();
    });
    while(!ready)Sleep(5);
    // Allow the interactive desktop to activate our own window before testing.
    for(int i=0;i<300&&GetForegroundWindow()!=host;i++)Sleep(100);
    bool ok=false;
    {
        FieldCheck f;f.start();Target t{host,normal};f.watch(t);
        for(int i=0;i<30&&!f.active(t);i++)Sleep(50);
        auto active=f.active(t);auto target=eligible(t);
        bool hit=f.confirm(t,L"xung"),miss=f.confirm(t,L"tung");
        bool changed=hit&&!miss&&f.confirm(t,L"xung")&&
            pasteNative(t,{L"xung",L"sung"},nullptr,host,eligible,true)==PasteResult::Done&&
            f.confirm(t,L"bổ sung");
        auto receipt=[&](S after,S before){
            if(!f.startReceipt(t,after,before))return ProofResult::Pending;
            for(int i=0;i<60&&f.readReceipt()==ProofResult::Pending;++i)Sleep(10);
            auto result=f.readReceipt();f.dropReceipt();return result;
        };
        bool receipts=receipt(L"sung",L"xung")==ProofResult::Delivered&&
            receipt(L"xung",L"sung")==ProofResult::Unchanged&&
            receipt(L"tung",L"xung")==ProofResult::Inconclusive&&
            f.startReceipt(t,L"sung",L"xung");
        f.dropReceipt();Sleep(50);
        receipts=receipts&&f.readReceipt()==ProofResult::Inconclusive;
        SendMessageW(normal,EM_SETSEL,0,0);bool moved=f.confirm(t,L"sung");
        PostMessageW(host,WM_APP+7,0,0);Sleep(60);t.field=secret;f.watch(t);Sleep(200);
        bool blocked=!f.active(t)&&!directEdit(t)&&!f.startReceipt(t,L"abc",L"xyz");
        std::cout<<"Background checks and cancellation="<<receipts<<std::endl;
        std::cout<<"foreground="<<target<<" active="<<active<<" matched="<<hit<<" mismatch="<<miss<<" moved="<<moved<<" corrected="<<changed<<" passwordBlocked="<<blocked<<std::endl;
        ok=receipts&&target&&active&&hit&&!miss&&!moved&&changed&&blocked&&cadEditor(normal)&&!cadEditor(secret);
        ok=ok&&isCad(L"ustation.exe")&&isCad(L"acad.exe")&&blockedApp(L"cmd.exe")&&!blockedApp(L"excel.exe");
    }
    PostThreadMessageW(GetWindowThreadProcessId(host,nullptr),WM_QUIT,0,0);
    windows.join();return !ok;
}
