// Run only on a newly created, non-interactive window station. Never replace
// data on the interactive desktop as part of build or automated testing.
#include "../desktop.hpp"
#include <iostream>
using namespace sk;

static UnicodeClipboard* temp=nullptr;
static LRESULT CALLBACK handler(HWND w,UINT m,WPARAM key,LPARAM arg){
    if(m==WM_TIMER&&temp){temp->tick();return 0;}
    return DefWindowProcW(w,m,key,arg);
}
static bool seed(HWND w,const S&s,UINT format=CF_UNICODETEXT,bool extra=false){
    if(!OpenClipboard(w))return false;
    auto set=[&](UINT id){
        auto data=GlobalAlloc(GMEM_MOVEABLE,(s.size()+1)*sizeof(wchar_t));
        if(!data)return false;
        auto bytes=GlobalLock(data);
        if(!bytes){GlobalFree(data);return false;}
        std::memcpy(bytes,s.c_str(),(s.size()+1)*sizeof(wchar_t));GlobalUnlock(data);
        if(SetClipboardData(id,data))return true;
        GlobalFree(data);return false;
    };
    bool ok=EmptyClipboard()&&set(format)&&(!extra||set(RegisterClipboardFormatW(L"HTML Format")));
    CloseClipboard();return ok;
}
static bool same(HWND w,const S&expected,UINT id=CF_UNICODETEXT){
    if(!OpenClipboard(w))return false;
    HANDLE h=GetClipboardData(id);
    auto p=h?static_cast<wchar_t*>(GlobalLock(h)):nullptr;
    bool ok=p&&GlobalSize(h)>=(expected.size()+1)*2&&!std::memcmp(expected.c_str(),p,(expected.size()+1)*2);
    if(p)GlobalUnlock(h);
    CloseClipboard();return ok;
}
static int run(){
    UnicodeClipboard clip;temp=&clip;
    auto inst=GetModuleHandleW(nullptr);
    WNDCLASSW cls{};cls.hInstance=inst;cls.lpfnWndProc=handler;cls.lpszClassName=L"SKeysClipboardQA";
    if(!RegisterClassW(&cls))return 3;
    auto create=[&](){return CreateWindowExW(0,cls.lpszClassName,L"",0,0,0,1,1,HWND_MESSAGE,nullptr,inst,nullptr);};
    auto w=create(),other=create();if(!w||!other)return 4;
    unsigned total=0,errors=0;
    auto check=[&](bool ok,const char*label){++total;if(!ok){std::cerr<<"Failure: "<<label<<"\n";++errors;}};
    S old=L"Văn bản ban đầu 123 ✓",added=L"đường đất",newer=L"Nội dung mới";
    check(!clip.begin(w,L""),"empty rejected");
    check(!clip.begin(w,L"line\nbreak"),"multi-line rejected");
    check(!UnicodeClipboard::supported(CF_HDROP)&&!UnicodeClipboard::supported(CF_BITMAP),"reject non-text");
    check(clip.begin(w,added)&&clip.current()&&same(other,added),"initial paste");
    check(clip.finish()&&CountClipboardFormats()==0,"empty before and after");
    for(bool rich:{false,true}){
        check(seed(other,old,CF_UNICODETEXT,rich),"seed");
        check(clip.begin(w,added)&&clip.current(),"prepare");
        check(IsClipboardFormatAvailable(RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing")),"exclude history");
        check(!clip.begin(w,newer),"no overwriting pending paste");
        check(same(other,added),"pasted text");
        check(clip.finish()&&!clip.active(),"restore");
        check(same(other,old)&&(!rich||same(other,old,RegisterClipboardFormatW(L"HTML Format"))),"restore multi-format text");
        check(clip.begin(w,added)&&seed(other,newer),"concurrent copy");
        check(!clip.finish()&&!clip.active()&&same(other,newer),"preserve external owner");
    }
    UINT custom=RegisterClipboardFormatW(L"SKeysTestObject");
    check(seed(other,old,custom),"custom");
    auto seq=GetClipboardSequenceNumber();
    check(!clip.begin(w,added)&&same(other,old,custom)&&seq==GetClipboardSequenceNumber(),"unknown format left intact");
    check(seed(other,old)&&clip.begin(w,added),"shutdown");
    clip.close();check(same(other,old),"close restores text");
    for(int i=0;i<50;i++){
        check(clip.begin(w,added)&&same(other,added)&&clip.finish()&&same(other,old),"rapid sequence");
    }
    check(clip.begin(w,added)&&OpenClipboard(other),"hold clipboard during restore");
    check(!clip.finish()&&clip.active(),"defer locked restore");CloseClipboard();
    Sleep(30);clip.tick();check(same(other,old)&&!clip.active(),"retry restores original");
    auto rich=LoadLibraryExW(L"Msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!rich)return 7;
    for(auto type:{L"EDIT",L"RICHEDIT50W"}){
        HWND edit=CreateWindowExW(0,type,L"",WS_CHILD|ES_MULTILINE,0,0,320,80,w,nullptr,inst,nullptr);
        if(!edit)return 8;
        Target t{w,edit};auto valid=[](const Target&){return true;};
        auto content=[&](){wchar_t chars[140]={};GetWindowTextW(edit,chars,140);return S(chars);};
        SetWindowTextW(edit,L"trước bo sau");SendMessageW(edit,EM_SETSEL,8,8);
        check(pasteNative(t,{L"bo",L"bổ"},&clip,w,valid)==PasteResult::Done&&content()==L"trước bổ sau","native middle");
        check(pasteNative(t,{L"",L" sung"},&clip,w,valid)==PasteResult::Done&&content()==L"trước bổ sung sau","native insert");
        check(pasteNative(t,{L"bổ sung",L"bổ xung"},&clip,w,valid)==PasteResult::Done&&content()==L"trước bổ xung sau","native undo");
        check(same(other,old),"native clipboard restored");
        auto prior=GetClipboardSequenceNumber();
        check(pasteNative(t,{L"bổ xung",L"đất đai"},nullptr,w,valid,true)==PasteResult::Done&&content()==L"trước đất đai sau","direct Unicode replacement");
        check(prior==GetClipboardSequenceNumber(),"direct input preserves clipboard");
        SendMessageW(edit,EM_SETSEL,0,5);auto before=GetClipboardSequenceNumber();
        check(pasteNative(t,{L"",added},&clip,w,valid)==PasteResult::Uncertain&&before==GetClipboardSequenceNumber(),"reject selection");
        SendMessageW(edit,EM_SETREADONLY,TRUE,0);
        check(!nativePasteField(edit),"reject read only");
        DestroyWindow(edit);
    }
    FreeLibrary(rich);
    check(OpenClipboard(w)!=0&&EmptyClipboard()!=0,"empty private clipboard");CloseClipboard();
    temp=nullptr;DestroyWindow(other);DestroyWindow(w);
    std::cout<<"Private clipboard: "<<total-errors<<" passed, "<<errors<<" failed\n";return errors?5:0;
}
int main(){
    auto interactive=GetProcessWindowStation();
    S name=L"SKeysQA"+std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(GetTickCount64());
    auto station=CreateWindowStationW(nullptr,0,WINSTA_ALL_ACCESS,nullptr);
    if(!station||station==interactive||!SetProcessWindowStation(station)){
        std::cerr<<"Station creation failed "<<GetLastError()<<" station="<<(station!=nullptr)<<"\n";return 1;
    }
    auto desk=CreateDesktopW(name.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);
    if(!desk||!SetThreadDesktop(desk))return 2;
    USEROBJECTFLAGS flags{};DWORD len=0;
    if(!GetUserObjectInformationW(GetProcessWindowStation(),UOI_FLAGS,&flags,sizeof(flags),&len)||
        (flags.dwFlags&WSF_VISIBLE)){
        std::cerr<<"Station flags="<<flags.dwFlags<<" count="<<CountClipboardFormats()<<"\n";return 6;
    }
    if(CountClipboardFormats()!=0)return 9;
    return run();
}
