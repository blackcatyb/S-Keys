#pragma once
#include <windows.h>
#include <vector>
#include "typing.hpp"
#include <cstring>
namespace sk {
// A temporary, opt-in plain-text paste. Never flatten an image, file list,
// OLE object or unknown private format to text. Keep the old data in RAM
// only, and yield to another application if the clipboard changes.
class UnicodeClipboard {
    struct Memory {
        HGLOBAL h=nullptr;
        Memory()=default;
        Memory(const Memory&)=delete;
        Memory(Memory&& other)noexcept:h(other.h){other.h=nullptr;}
        ~Memory(){clear();}
        void clear(){
            if(!h)return;
            auto data=GlobalLock(h);
            if(data){SecureZeroMemory(data,GlobalSize(h));GlobalUnlock(h);}
            GlobalFree(h);h=nullptr;
        }
        bool copy(const void* data,SIZE_T bytes){
            clear();h=GlobalAlloc(GMEM_MOVEABLE,bytes);
            auto dest=h?GlobalLock(h):nullptr;
            if(!dest)return false;
            std::memcpy(dest,data,bytes);GlobalUnlock(h);return true;
        }
        bool publish(UINT format){
            if(!h||!SetClipboardData(format,h))return false;
            h=nullptr;return true;
        }
    };
    struct Item {UINT format;Memory data;};
    struct Access {
        bool acquired;
        explicit Access(HWND owner):acquired(OpenClipboard(owner)!=FALSE){}
        void close(){if(acquired){CloseClipboard();acquired=false;}}
        ~Access(){close();}
    };
    static UINT exclude(){static UINT id=RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");return id;}
    std::vector<Item> saved;
    Memory text;
    HWND owner=nullptr;
    DWORD sequence=0;
    ULONGLONG expires=0;
    void release(){
        if(owner)KillTimer(owner,timer);
        owner=nullptr;expires=0;sequence=0;
        saved.clear();text.clear();
    }
    bool capture(){
        // Only materialized HGLOBAL formats whose ownership we understand.
        std::vector<UINT> ids;
        SetLastError(ERROR_SUCCESS);
        UINT f=0;
        while((f=EnumClipboardFormats(f))!=0){
            if(!supported(f)||ids.size()>=16)return false;
            ids.push_back(f);SetLastError(ERROR_SUCCESS);
        }
        if(GetLastError()!=ERROR_SUCCESS)return false;
        size_t remaining=1024*1024;
        for(auto id:ids){
            auto src=GetClipboardData(id);
            auto bytes=src?GlobalSize(src):0;
            if(!bytes||bytes>remaining)return false;
            remaining-=bytes;
            Item item{id,{}};
            auto data=GlobalLock(src);if(!data)return false;
            bool ok=item.data.copy(data,bytes);GlobalUnlock(src);
            if(!ok)return false;
            saved.push_back(std::move(item));
        }
        return true;
    }
    // Called only while we own the open clipboard.
    bool restoreOpen(){
        if(!EmptyClipboard()){expires=GetTickCount64()+20;return false;}
        bool ok=true;
        for(auto& item:saved)if(!item.data.publish(item.format))ok=false;
        release();return ok;
    }
public:
    static constexpr UINT_PTR timer=71;
    static bool supported(UINT id){
        if(id==CF_TEXT||id==CF_OEMTEXT||id==CF_UNICODETEXT||id==CF_LOCALE)return true;
        if(id<0xc000)return false;
        wchar_t name[128]={};
        if(!GetClipboardFormatNameW(id,name,128))return false;
        for(auto allowed:{L"HTML Format",L"Rich Text Format",L"Rich Text Format Without Objects",
            L"ExcludeClipboardContentFromMonitorProcessing",L"CanIncludeInClipboardHistory",
            L"CanUploadToCloudClipboard",L"UTF8_STRING"})
            if(!wcscmp(name,allowed))return true;
        return false;
    }
    // A diagnostic probe enumerates format identifiers only. It never reads,
    // empties or changes clipboard data. The full size check remains in begin().
    static bool compatibleFormats(){
        Access access(nullptr);if(!access.acquired)return false;
        SetLastError(ERROR_SUCCESS);UINT format=0;size_t count=0;
        while((format=EnumClipboardFormats(format))!=0){
            if(++count>16||!supported(format))return false;
            SetLastError(ERROR_SUCCESS);
        }
        return GetLastError()==ERROR_SUCCESS;
    }
    bool active()const{return owner!=nullptr;}
    bool current()const{return owner&&GetClipboardOwner()==owner&&sequence==GetClipboardSequenceNumber();}
    // Synchronous commands only. Never enqueue Ctrl+V against a temporary
    // clipboard: a slow application could otherwise paste the old content.
    bool begin(HWND window,const S&value){
        if(!window||value.empty()||value.size()>1025||value.find_first_of(L"\r\n\t")!=S::npos||
           value.find(L'\0')!=S::npos)return false;
        if(owner)return false;
        DWORD zero=0;Memory noHistory;
        if(!exclude()||!noHistory.copy(&zero,sizeof(zero)))return false;
        Access access(window);if(!access.acquired)return false;
        if(!capture()||!text.copy(value.c_str(),(value.size()+1)*sizeof(wchar_t))||
           !SetTimer(window,timer,20,nullptr)){release();return false;}
        owner=window;
        if(!EmptyClipboard()){release();return false;}
        bool ready=noHistory.publish(exclude())&&text.publish(CF_UNICODETEXT);
        // CloseClipboard synthesizes CF_TEXT, CF_LOCALE and CF_OEMTEXT.
        // Take the sequence only after that operation has completed.
        expires=0;
        if(!ready){restoreOpen();return false;}
        access.close();sequence=GetClipboardSequenceNumber();
        if(GetClipboardOwner()!=window){release();return false;}
        return true;
    }
    bool finish(){
        if(!owner)return true;
        if(!current()){release();return false;}
        Access access(owner);
        if(!access.acquired){expires=GetTickCount64()+20;return false;}
        if(!current()){release();return false;}
        return restoreOpen();
    }
    void tick(){if(owner&&expires&&GetTickCount64()>=expires)finish();}
    void close(){
        for(int n=0;owner&&n<10;n++)if(!finish()&&owner)Sleep(4);
        release();
    }
    ~UnicodeClipboard(){close();}
};
} // sk
