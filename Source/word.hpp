#pragma once
#include "review.hpp"
#include "dispatch.hpp"
namespace sk {
// Late binding keeps Word optional. Never use GetActiveObject, ActiveDocument
// or a global Selection. Resolve only the window explicitly chosen by the user.
struct WordWindows {
    List names;
    std::vector<HWND> handles;
    static BOOL CALLBACK collect(HWND h,LPARAM data){
        if(IsWindowVisible(h)&&classOf(h)==L"opusapp"&&processOf(h)==L"winword.exe"){
            wchar_t name[512]{};if(GetWindowTextW(h,name,512)>0){
                auto& w=*reinterpret_cast<WordWindows*>(data);
                w.names.push_back(name);w.handles.push_back(h);
            }
        }
        return TRUE;
    }
    void refresh(){names.clear();handles.clear();EnumWindows(collect,(LPARAM)this);}
};
struct WordReview {
    struct Story {Dispatch range;size_t stamp;int type;};
    std::vector<Story> stories;
    Findings findings;
    HWND top=nullptr;
    bool limited=false;
    static BOOL CALLBACK findView(HWND h,LPARAM data){
        if(classOf(h)==L"_wwg"&&IsWindowVisible(h)){*reinterpret_cast<HWND*>(data)=h;return FALSE;}return TRUE;
    }
    bool scan(HWND target,const Lexicon&lex,const Options&o){
        *this=WordReview{};
        if(!target||classOf(target)!=L"opusapp"||processOf(target)!=L"winword.exe")return false;
        HWND view=nullptr;EnumChildWindows(target,findView,(LPARAM)&view);
        IDispatch*p=nullptr;
        if(!view||FAILED(AccessibleObjectFromWindow(view,OBJID_NATIVEOM,IID_IDispatch,(void**)&p))||!p)return false;
        auto document=Dispatch(p).object(L"Document");
        auto all=document.object(L"StoryRanges");
        if(!document)return false;
        top=target;
        for(int type=1;type<=17;type++){
            auto range=type==1?document.object(L"Content"):all.object(L"Item",type);
            if(type==1&&!range)return false;
            while(range){
                if(stories.size()>=512||findings.size()>=2000){limited=true;return true;}
                S text;
                if(!range.read(text)){if(type==1)return false;limited=true;break;}
                scanText(text,(int)stories.size(),findings,lex,o);
                stories.push_back({range,std::hash<S>{}(text),type});
                if(type==1)break;
                range=range.object(L"NextStoryRange");
            }
        }
        limited|=findings.size()>=2000;
        return true;
    }
    S area(const Finding&f)const{
        int t=stories[f.story].type;
        if(t==1)return L"Văn bản";
        if(t==5)return L"Hộp chữ";
        if(t>=6&&t<=11)return t<=7||t==10?L"Đầu trang":L"Chân trang";
        return L"Chú thích";
    }
    bool action(int idx,bool replace){
        if(idx<0||idx>=(int)findings.size()||!IsWindow(top))return false;
        auto item=findings[idx];auto& story=stories[item.story];
        auto r=story.range.object(L"Duplicate");
        S check,text;
        int start=item.offset,end=start+(int)item.from.size();
        // Offsets can drift after field expansion or a manual edit.
        if(!r||!story.range.read(text)||story.stamp!=std::hash<S>{}(text)||
           !r.setRange(start,end)||!r.read(check)||check!=item.from)return false;
        if(!replace){
            if(!r.invoke(L"Select",DISPATCH_METHOD))return false;
            ShowWindow(top,SW_RESTORE);SetForegroundWindow(top);return true;
        }
        // Keep styles on unchanged words, punctuation and spacing.
        size_t prefix=0;
        for(size_t i=0;i<item.from.size()&&i<item.to.size()&&item.from[i]==item.to[i];i++)
            if(item.from[i]==' ')prefix=i+1;
        if(prefix&&(!r.setRange(start+(int)prefix,end)||!r.read(check)||check!=item.from.substr(prefix)))return false;
        if(!r.write(item.to.substr(prefix)))return false;
        text.replace(start,item.from.size(),item.to);
        story.stamp=std::hash<S>{}(text);
        for(auto&f:findings)if(f.story==item.story&&f.offset>start)f.offset+=int(item.to.size())-int(item.from.size());
        findings.erase(findings.begin()+idx);
        return true;
    }
};
}
