#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <commdlg.h>
#include <filesystem>
#include <fstream>
#include "suggest.hpp"
#include "methods.hpp"
#include "version.h"
namespace sk {
namespace fs=std::filesystem;
inline S wide(const char* p,int size){
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,p,size,nullptr,0);
    S s(n,0);if(n)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,p,size,s.data(),n);return s;
}
inline std::string utf8(const S&s){
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0,nullptr,nullptr);
    std::string r(n,0);if(n)WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),r.data(),n,nullptr,nullptr);return r;
}
inline S asset(int id){
    auto r=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
    if(!r)return {};
    return wide((const char*)LockResource(LoadResource(nullptr,r)),(int)SizeofResource(nullptr,r));
}
inline S version(){return wide(SK_VERSION,sizeof(SK_VERSION)-1);}
inline bool readText(const fs::path& file,S& out){
    std::ifstream f(file,std::ios::binary|std::ios::ate);
    if(!f||f.tellg()<0||f.tellg()>2097152)return false;
    std::string b((size_t)f.tellg(),0);f.seekg(0);
    if(!f.read(b.data(),b.size())||b.find('\0')!=std::string::npos)return false;
    out=wide(b.data(),(int)b.size());
    if(!out.empty()&&out.front()==0xfeff)out.erase(0,1);
    return !out.empty()||b.empty();
}
inline bool allowedPath(const fs::path& path){
    std::error_code ec;
    if(!path.is_absolute()||path.native().size()>235)return false;
    auto canon=fs::weakly_canonical(path,ec);
    if(ec||canon.native().size()<3||canon.native()[1]!=L':')return false;
    S s=low(canon.native()+L"\\");
    return !(starts(s,L"c:\\users\\")&&s.find(L"\\appdata\\")!=S::npos);
}
inline bool saveText(const fs::path& file,const S& contents,bool overwrite=true){
    if(!allowedPath(file))return false;
    auto tmp=file.wstring()+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    auto h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    auto b=utf8(contents);DWORD n=0;
    bool good=WriteFile(h,b.data(),(DWORD)b.size(),&n,nullptr)&&n==b.size()&&FlushFileBuffers(h);
    CloseHandle(h);
    if(!good||!MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_WRITE_THROUGH|(overwrite?MOVEFILE_REPLACE_EXISTING:0))){
        DeleteFileW(tmp.c_str());return false;
    }
    return true;
}
inline S numberText(int n){return std::to_wstring(n);}
inline S lines(const Table&t){
    S text;
    for(auto&kv:t)text+=kv.first+L"="+kv.second+L"\r\n";
    return text;
}
inline S listLines(const Set&t){
    List a(t.begin(),t.end());std::sort(a.begin(),a.end());S text;
    for(auto&s:a)text+=s+L"\r\n";
    return text;
}
inline bool parsePairs(const S&text,Table&t,int&bad,int maxKey=64,int maxVal=512){
    Table out;bad=0;int n=0;
    for(auto& s:split(text,L'\n')){
        ++n;auto k=s.find('=');S key=low(trim(s.substr(0,k))),val=trim(s.substr(k+1));
        if(k==S::npos||key.empty()||val.empty()||key.size()>size_t(maxKey)||val.size()>size_t(maxVal)||
           out.count(key)||out.size()>=3000){bad=n;return false;}
        out[key]=val;
    }
    t.swap(out);return true;
}
inline S optionsText(const Options&o){
    S t=L"[S-Keys]\r\nversion="+version()+L"\r\n";
#define SAVE(k) t+=wide(#k,sizeof(#k)-1)+L"="+numberText(o.k)+L"\r\n"
    SAVE(mode);SAVE(desktop);SAVE(modern);SAVE(restore);SAVE(detectEnglish);SAVE(spell);SAVE(predict);SAVE(complete);SAVE(accent);SAVE(domain);
    SAVE(macros);SAVE(learning);SAVE(autoFix);SAVE(shortcuts);SAVE(perApp);SAVE(switchKey);
    SAVE(dark);SAVE(excel);SAVE(cad);SAVE(unicodeClipboard);SAVE(microClipboard);SAVE(microAutomation);SAVE(outputMode);SAVE(rememberInput);
    SAVE(sentenceLanguage);SAVE(rememberLanguage);
    SAVE(checkUpdates);SAVE(lastUpdateCheck);
    if(o.remindMinute){SAVE(remindMinute);}
    if(!o.skippedRelease.empty())t+=L"skippedRelease="+o.skippedRelease+L"\r\n";
    if(!o.deferredRelease.empty())t+=L"deferredRelease="+o.deferredRelease+L"\r\n";
    t+=L"contextPrediction=1\r\n";
#undef SAVE
    t+=L"[Macros]\r\n"+lines(o.macrosMap)+L"[Preferences]\r\n"+lines(o.preferences)+L"[Automatic]\r\n"+lines(o.automatic);
    t+=L"[Apps]\r\n"+lines(o.apps)+L"[Protect]\r\n"+listLines(o.preserve)+L"[Ignore]\r\n"+listLines(o.ignore)+L"[Counts]\r\n";
    for(auto&kv:o.counts)t+=kv.first+L"="+numberText(kv.second)+L"\r\n";
    if(!o.inputMethods.empty())t+=L"[InputMethods]\r\n"+lines(o.inputMethods);
    if(!o.wordLanguages.empty())t+=L"[WordLanguages]\r\n"+lines(o.wordLanguages);
    if(!o.paused.empty())t+=L"[Paused]\r\n"+listLines(o.paused);
    return t;
}
inline bool parseOptions(const S&text,Options&target){
    Table sections;S key;int bad;bool start=false;
    for(auto&line:split(text,L'\n')){
        if(line[0]==L'['&&line.back()==L']'){
            if(sections.count(line))return false;
            key=line;sections[key]=L"";start=true;
        }else if(start)sections[key]+=line+L"\n";else return false;
    }
    if(sections.size()!=8+sections.count(L"[Paused]")+sections.count(L"[InputMethods]")+sections.count(L"[WordLanguages]"))return false;
    for(auto k:{L"[S-Keys]",L"[Macros]",L"[Preferences]",L"[Automatic]",L"[Apps]",L"[Protect]",L"[Ignore]",L"[Counts]"})
        if(!sections.count(k))return false;
    Options o;Table flags,counts;
    if(!parsePairs(sections[L"[S-Keys]"],flags,bad)||!flags.count(L"version")||
       !parsePairs(sections[L"[Macros]"],o.macrosMap,bad,33,1024)||
       !parsePairs(sections[L"[Preferences]"],o.preferences,bad)||
       !parsePairs(sections[L"[Automatic]"],o.automatic,bad)||
       !parsePairs(sections[L"[Apps]"],o.apps,bad,120)||
       !parsePairs(sections[L"[Counts]"],counts,bad))return false;
    if(sections.count(L"[InputMethods]")){
        if(!parsePairs(sections[L"[InputMethods]"],o.inputMethods,bad,128,8)||o.inputMethods.size()>256)return false;
        for(auto&kv:o.inputMethods)if(!validMethod(kv.first,kv.second))return false;
    }
    if(sections.count(L"[WordLanguages]")){
        if(!parsePairs(sections[L"[WordLanguages]"],o.wordLanguages,bad,32,1)||o.wordLanguages.size()>maxLanguageWords)return false;
        for(const auto&kv:o.wordLanguages)if(!validLanguageEntry(kv.first,kv.second))return false;
    }
    auto get=[&](S k,int max=1){S s=flags[low(k)];if(s.size()!=1||!number(s[0])||s[0]>L'0'+max){bad=1;return 0;}return int(s[0]-L'0');};
    o.mode=(Method)get(L"mode",3);o.switchKey=get(L"switchKey",2);
#define READFLAG(k) o.k=get(wide(#k,sizeof(#k)-1))
    READFLAG(desktop);READFLAG(modern);READFLAG(restore);READFLAG(spell);READFLAG(predict);READFLAG(complete);READFLAG(accent);READFLAG(domain);
    READFLAG(macros);READFLAG(learning);READFLAG(autoFix);READFLAG(shortcuts);READFLAG(perApp);
    if(!flags.count(L"contextprediction"))o.predict=true; // v1.6 introduces the new context panel.
    if(flags.count(L"detectenglish")){READFLAG(detectEnglish);}else o.detectEnglish=true;
    if(flags.count(L"sentencelanguage")){READFLAG(sentenceLanguage);}
    if(flags.count(L"rememberlanguage")){READFLAG(rememberLanguage);}
    if(flags.count(L"checkupdates")){READFLAG(checkUpdates);}
    auto releaseFlag=[&](const S& k){
        auto val=flags[k];
        return val.size()>=6&&val.size()<=15&&val.front()=='v'&&
            val.find_first_not_of(L"0123456789.",1)==S::npos?val:S{};
    };
    o.skippedRelease=releaseFlag(L"skippedrelease");
    o.deferredRelease=releaseFlag(L"deferredrelease");
    if(flags.count(L"remindminute")){
        const auto& value=flags.at(L"remindminute");
        if(value.size()<=9&&value.find_first_not_of(L"0123456789")==S::npos)
            o.remindMinute=wcstoul(value.c_str(),nullptr,10);
    }
    if(flags.count(L"lastupdatecheck")){
        const auto& value=flags.at(L"lastupdatecheck");
        if(value.size()<=8&&value.find_first_not_of(L"0123456789")==S::npos)
            o.lastUpdateCheck=wcstoul(value.c_str(),nullptr,10);
    }
    if(flags.count(L"dark")){READFLAG(dark);}
    if(flags.count(L"excel")){READFLAG(excel);}
    if(flags.count(L"cad")){READFLAG(cad);}
    if(flags.count(L"unicodeclipboard")){READFLAG(unicodeClipboard);}
    if(flags.count(L"microclipboard")){READFLAG(microClipboard);}
    if(flags.count(L"rememberinput")){READFLAG(rememberInput);}
    if(flags.count(L"microautomation")){READFLAG(microAutomation);}
    if(flags.count(L"outputmode"))o.outputMode=get(L"outputMode",3);
#undef READFLAG
    if(bad)return false;
    for(auto&s:split(sections[L"[Protect]"],L'\n'))o.preserve.insert(low(s));
    for(auto&s:split(sections[L"[Ignore]"],L'\n'))o.ignore.insert(low(s));
    for(auto&kv:counts)o.counts[kv.first]=std::clamp(_wtoi(kv.second.c_str()),0,1000);
    for(auto&k:split(sections[L"[Paused]"],L'\n')){
        S a,b;if(!o.counts.count(k)||!Lexicon::parseLesson(k,a,b))return false;
        o.paused.insert(k);
    }
    target=std::move(o);return true;
}
struct Store {
    fs::path dir=L"D:\\AppData\\S-Keys";
    static constexpr const wchar_t* root=L"Software\\S-Keys";
    void locate(){
        wchar_t data[1024]{};DWORD size=sizeof(data);
        if(RegGetValueW(HKEY_CURRENT_USER,root,L"DataFolder",RRF_RT_REG_SZ,nullptr,data,&size)==ERROR_SUCCESS&&allowedPath(data))dir=data;
    }
    fs::path config()const{return dir/L"S-Keys.ini";}
    bool load(Options&o)const{
        std::error_code ec;
        if(!allowedPath(dir))return false;
        if(!fs::exists(config(),ec)&&!ec)return true;
        S text;return readText(config(),text)&&parseOptions(text,o);
    }
    bool save(const Options&o,bool overwrite=true)const{
        if(!allowedPath(dir))return false;
        std::error_code ec;fs::create_directories(dir,ec);
        if(ec)return false;
        S text=optionsText(o);Options check;
        return utf8(text).size()<=2097152&&parseOptions(text,check)&&saveText(config(),text,overwrite);
    }
    bool relocate(const fs::path&dest,const Options&o){
        if(!allowedPath(dest))return false;
        Store alt;alt.dir=dest;
        if(!alt.save(o,false))return false;
        auto s=dest.wstring();
        if(RegSetKeyValueW(HKEY_CURRENT_USER,root,L"DataFolder",REG_SZ,s.c_str(),DWORD((s.size()+1)*sizeof(wchar_t)))!=ERROR_SUCCESS)return false;
        dir=dest;return true;
    }
};
} // sk
