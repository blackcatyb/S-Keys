// Published S-Keys integration test. Only runs on an empty GitHub-hosted VM.
// Operates solely on our private desktop via S-Keys' own controls. No input injection.
#include "../update_http.hpp"
#include "../privilege.hpp"
#include "../ids.hpp"
#include "private_desktop.hpp"
#include <iostream>
using namespace sk;
using namespace sk::updates;

static void require(bool ok,const char* what){
    if(!ok){std::cerr<<"FAILED: "<<what<<" (Windows "<<GetLastError()<<")\n";exit(2);}
}
static std::string env(const char* key){auto p=getenv(key);return p?p:"";}
static fs::path target;
static HANDLE job=nullptr;
static DWORD owner(HWND h){DWORD pid=0;GetWindowThreadProcessId(h,&pid);return pid;}
static bool own(HWND h){
    if(!h||!IsWindow(h))return false;
    DWORD pid=0;auto tid=GetWindowThreadProcessId(h,&pid);
    if(!tid||sktest::objectName(GetThreadDesktop(tid))!=sktest::objectName(GetThreadDesktop(GetCurrentThreadId())))return false;
    auto proc=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!proc)return false;
    DWORD n=32768;wchar_t buf[32768]{};
    bool ok=QueryFullProcessImageNameW(proc,0,buf,&n)&&!_wcsicmp(buf,target.c_str());
    CloseHandle(proc);return ok;
}
static S readField(HWND h){
    if(!h)return {};
    wchar_t buf[4096]{};DWORD_PTR n=0;
    if(!SendMessageTimeoutW(h,WM_GETTEXT,4096,LPARAM(buf),SMTO_ABORTIFHUNG,2000,&n))return {};
    return buf;
}
static S status(HWND h){return readField(GetDlgItem(h,UpdateInfo));}
static void command(HWND h,int id){
    require(sktest::privateDesktop()&&own(h),"test window outside private desktop");
    auto ctrl=GetDlgItem(h,id);
    require(!ctrl||(IsWindowEnabled(ctrl)&&IsWindowVisible(ctrl)),"control not available");
    require(PostMessageW(h,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),LPARAM(ctrl)),"command");
}
template<class T> static void waitFor(T predicate,const char* label,int seconds=25){
    auto end=GetTickCount64()+seconds*1000;
    while(GetTickCount64()<end){if(predicate())return;Sleep(100);}
    require(false,label);
}
static HWND appWindow(DWORD previous=0){
    HWND found=nullptr;
    waitFor([&]{
        auto h=FindWindowW(L"SKeysWindow",nullptr);
        if(!h||owner(h)==previous||!own(h)||!IsWindowVisible(h))return false;
        found=h;return true;
    },"application not visible on isolated desktop",45);
    std::cout<<"Verified SKeysWindow pid="<<owner(found)<<" desktop="<<utf8(sktest::objectName(GetThreadDesktop(GetWindowThreadProcessId(found,nullptr))))<<"\n";
    return found;
}
static std::string fileDigest(){
    std::ifstream file(target,std::ios::binary);
    Bytes contents((std::istreambuf_iterator<char>(file)),{});
    return sha256(contents);
}
static bool visible(HWND h,int id){
    auto c=GetDlgItem(h,id);
    return c&&IsWindowVisible(c)&&IsWindowEnabled(c);
}
static void consent(HWND h,const S& desired,const std::string& digest,bool allow){
    command(h,UpdateInstall);
    HWND dlg=nullptr;
    waitFor([&]{
        auto d=FindWindowW(L"#32770",nullptr);
        if(!d||!own(d)||owner(d)!=owner(h))return false;
        dlg=d;return true;
    },"confirmation dialog");
    S content;
    for(HWND field=GetWindow(dlg,GW_CHILD);field;field=GetWindow(field,GW_HWNDNEXT))content+=readField(field);
    if(content.find(desired)==S::npos||utf8(content).find(digest)==std::string::npos){
        std::cerr<<"Unexpected confirmation: "<<utf8(content).substr(0,500)<<"\n";
        require(false,"target and SHA-256 in confirmation");
    }
    require(visible(dlg,IDYES)&&visible(dlg,IDNO),"both confirmation choices");
    int id=allow?IDYES:IDNO;
    require(PostMessageW(GetDlgItem(dlg,id),BM_CLICK,0,0),"confirmation button");
    waitFor([&]{return !IsWindow(dlg);},"dialog did not close");
}
static void retained(const Store& store){
    Options cfg;require(store.load(cfg)&&!cfg.checkUpdates&&cfg.wordLanguages[L"now"]==L"E"&&
        cfg.macrosMap[L"demo"]==L"Kiểm thử S-Keys","settings changed");
}
static void waitDownload(HWND h,const S& desired){
    S previous;
    for(int tries=0;tries<5;tries++){
        waitFor([&]{return visible(h,UpdateCheck);},"check button");
        command(h,UpdateCheck);
        Sleep(500);
        waitFor([&]{
            auto text=status(h);
            if(!text.empty()&&text!=previous){previous=text;std::cout<<utf8(text)<<"\n";}
            return visible(h,UpdateInstall)||visible(h,UpdateCheck);
        },"download took too long",165);
        if(visible(h,UpdateInstall)&&status(h).find(desired)!=S::npos)return;
        // The public GitHub endpoint can cache /latest for about a minute.
        if(tries!=4)Sleep(18000);
    }
    require(false,"updated package not available");
}
int main(int argc,char** argv){
    std::cout<<std::unitbuf;
    require(argc==4&&env("GITHUB_ACTIONS")=="true"&&env("SK_TEST_RUNNER")=="github-hosted"&&
        env("GITHUB_REPOSITORY")=="blackcatyb/S-Keys"&&sktest::privateDesktop(),"requires a fresh hosted VM and isolated desktop");
    require(integrityBand(GetCurrentProcess())==2,"test runner must have normal integrity");
    auto root=fs::absolute("tmp/build/upgrade");
    target=root/L"S-Keys.exe";S old=wide(argv[1],int(strlen(argv[1])));
    std::string oldHash=argv[2],newHash=argv[3];
    require(fileDigest()==oldHash&&newHash.size()==64,"prior package hash");
    Store store;
    DWORD disposition=0;HKEY key=nullptr;
    require(RegCreateKeyExW(HKEY_CURRENT_USER,Store::root,0,nullptr,REG_OPTION_VOLATILE,KEY_WRITE,nullptr,&key,&disposition)==ERROR_SUCCESS&&
        disposition==REG_CREATED_NEW_KEY,"fresh temporary test profile");
    auto dir=(root/L"settings").wstring();
    require(RegSetValueExW(key,L"DataFolder",0,REG_SZ,(BYTE*)dir.c_str(),DWORD((dir.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS,"volatile data folder");
    RegCloseKey(key);store.locate();require(store.dir==root/L"settings","data isolation");
    Options sample;sample.checkUpdates=false;sample.wordLanguages[L"now"]=L"E";sample.macrosMap[L"demo"]=L"Kiểm thử S-Keys";
    require(store.save(sample,false),"create disposable settings");
    job=CreateJobObjectW(nullptr,nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    require(job&&SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits)),"test process cleanup");
    S desktop=sktest::objectName(GetProcessWindowStation())+L"\\"+sktest::objectName(GetThreadDesktop(GetCurrentThreadId()));
    STARTUPINFOW si{};si.cb=sizeof(si);si.lpDesktop=desktop.data();PROCESS_INFORMATION pi{};
    require(CreateProcessW(target.c_str(),nullptr,nullptr,nullptr,FALSE,0,nullptr,root.c_str(),&si,&pi),"start prior official EXE");
    require(AssignProcessToJobObject(job,pi.hProcess),"contain release test");
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    auto first=appWindow();require(owner(first)==pi.dwProcessId,"prior pid");
    command(first,106);waitDownload(first,L"v"+version());
    consent(first,version(),newHash,false);
    require(own(first)&&fileDigest()==oldHash,"declining must keep old application");
    std::cout<<"Declined installation; original binary unchanged\n";
    auto before=owner(first);consent(first,version(),newHash,true);
    auto next=appWindow(before);require(fileDigest()==newHash,"installed EXE digest");
    retained(store);
    std::cout<<"UPGRADE PASS "<<utf8(old)<<" -> "<<SK_VERSION<<" "<<newHash<<" "<<utf8(status(next))<<"\n";
    waitFor([&]{return visible(next,UpdateDetails);},"support page after upgrade");
    command(next,UpdateDetails);
    waitFor([&]{return visible(next,UpdateRestore)&&visible(next,UpdateNotes);},"local backup and release notes");
    require(readField(GetDlgItem(next,UpdateRestore)).find(old)!=S::npos,"restore button version");
    auto notes=readField(GetDlgItem(next,UpdateNotes));
    require(notes.size()>80,"embedded notes");
    auto backup=store.dir/L"Updates"/L"previous.bin";
    require(fs::is_regular_file(backup),"backup file");
    std::fstream mutate(backup,std::ios::in|std::ios::out|std::ios::binary);char byte=0;
    mutate.seekg(-1,std::ios::end);mutate.get(byte);mutate.seekp(-1,std::ios::end);mutate.put(char(byte^1));mutate.close();
    command(next,UpdateRestore);
    waitFor([&]{return status(next).find(L"không khớp")!=S::npos;},"modified backup was not rejected");
    require(fileDigest()==newHash&&!visible(next,UpdateInstall),"untrusted backup cannot be installed");
    std::cout<<"Modified backup rejected. Release notes and personal settings verified.\n";
    mutate.open(backup,std::ios::in|std::ios::out|std::ios::binary);mutate.seekp(-1,std::ios::end);mutate.put(byte);mutate.close();
    command(next,UpdateRestore);
    waitFor([&]{return visible(next,UpdateInstall);},"restore staging");
    require(SendMessageW(GetDlgItem(next,UpdateProgress),PBM_GETPOS,0,0)==100,"verified backup at 100 percent");
    auto newerPid=owner(next);consent(next,old,oldHash,true);
    auto restored=appWindow(newerPid);require(fileDigest()==oldHash,"rollback EXE digest");
    retained(store);std::cout<<"RESTORE PASS "<<SK_VERSION<<" -> "<<utf8(old)<<" "<<oldHash<<"\n";
    command(restored,Quit);waitFor([&]{return !IsWindow(restored);},"exit test copy");
    CloseHandle(job);return 0;
}
