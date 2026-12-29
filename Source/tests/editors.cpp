// Background integration checks for standard Windows controls owned by this process.
// Drive Session and apply its proposed changes through the edit control API.
// No global hook, SendInput or foreground activation. Live tests cover those separately.
#include "../desktop.hpp"
#include <iostream>
using namespace sk;
static S value(HWND h){
    S data(GetWindowTextLengthW(h)+1,0);
    data.resize(GetWindowTextW(h,data.data(),(int)data.size()));
    return data;
}
static bool commit(HWND edit,Change ch){
    if(!ch.handle)return false;
    DWORD start=0,end=0;
    SendMessageW(edit,EM_GETSEL,(WPARAM)&start,(LPARAM)&end);
    S text=value(edit);
    if(start!=end||end>text.size()||start<ch.from.size()||text.compare(start-ch.from.size(),ch.from.size(),ch.from))return false;
    compactChange(ch);
    SendMessageW(edit,EM_SETSEL,start-ch.from.size(),end);
    SendMessageW(edit,EM_REPLACESEL,TRUE,(LPARAM)ch.to.c_str());
    return true;
}
int main(){
    HMODULE rich=LoadLibraryExW(L"Msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!rich)return 2;
    auto host=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",L"S-Keys QA",WS_POPUP,0,0,500,200,nullptr,nullptr,nullptr,nullptr);
    auto make=[&](LPCWSTR cls){return CreateWindowExW(0,cls,L"",WS_CHILD|ES_MULTILINE,0,0,480,160,host,nullptr,nullptr,nullptr);};
    HWND edit=make(L"EDIT"),richText=make(L"RICHEDIT50W");
    if(!host||!edit||!richText)return 3;
    Lexicon lex;lex.build(asset(20),asset(21),asset(22),asset(25),asset(26),asset(29),asset(32));
    Options opts;opts.learning=true;
    int ok=0,bad=0;
    auto check=[&](bool match){if(match)++ok;else ++bad;};
    Session session;
    auto type=[&](HWND h,const S&raw){
        for(auto key:raw){
            if(key==' '||key==8)session.update(lex,opts);
            if(!commit(h,session.type(key,opts,lex)))return false;
        }
        return true;
    };
    for(auto h:{edit,richText}){
        int before=ok;
        for(int i=0;i<50;i++){
            opts.mode=VNI;session.reset();SetWindowTextW(h,L"");
            check(type(h,L"tie6ng1 vie6t5 bo63 xung ")&&value(h)==L"tiếng việt bổ sung ");
            session.update(lex,opts);
            check(!session.items.empty()&&session.items[0].to==L"hồ");
            check(type(h,L"\b")&&value(h)==L"tiếng việt bổ xung");
            session.reset();SetWindowTextW(h,L"");
            check(type(h,L"su73 ly1 ")&&value(h)==L"xử lý ");
            check(type(h,L"\b")&&value(h)==L"sử lý");
            opts.mode=Telex;session.reset();SetWindowTextW(h,L"");
            check(type(h,L"boor xung ")&&value(h)==L"bổ sung ");
            check(type(h,L"\b")&&value(h)==L"bổ xung");
            session.reset();SetWindowTextW(h,L"");
            check(type(h,L"tris yueej camx own ")&&value(h)==L"trí tuệ cảm ơn ");
            session.reset();SetWindowTextW(h,L"");
            check(type(h,L"w")&&value(h)==L"ư");
            check(type(h,L"w")&&value(h)==L"w");
            check(type(h,L"eb wngs dungj now test")&&value(h)==L"web ứng dụng now test");
            check(commit(h,session.restoreKeys(opts))&&value(h)==L"web ứng dụng now tét");
            session.reset();SetWindowTextW(h,L"");
            check(type(h,L"this is a test boor xung ")&&value(h)==L"this is a test bổ sung ");
            check(type(h,L"\b")&&value(h)==L"this is a test bổ xung");
            session.reset();SetWindowTextW(h,L"");
            check(type(h,L"cos_name test@example.com")&&value(h)==L"cos_name test@example.com");
            session.reset();SetWindowTextW(h,L"");
            check(type(h,L"Tieengs Vieetj")&&value(h)==L"Tiếng Việt");
            SendMessageW(h,EM_SETSEL,0,0);
            check(!commit(h,{L"Việt",L"khác"})&&value(h)==L"Tiếng Việt");
        }
        std::cout<<utf8(classOf(h))<<" "<<ok-before<<"/850\n";
    }
    session.reset();SetWindowTextW(edit,L"");SetWindowTextW(richText,L"");
    check(type(edit,L"boor xung"));session.reset();
    check(type(richText,L" ")&&value(edit)==L"bổ xung"&&value(richText)==L" ");
    DestroyWindow(host);FreeLibrary(rich);
    std::cout<<ok<<" checks passed, "<<bad<<" failed.\n";
    return bad?1:0;
}
