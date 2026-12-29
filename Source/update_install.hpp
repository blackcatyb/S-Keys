#pragma once
#include "update_http.hpp"
#include <wintrust.h>
#include <softpub.h>
#include <wincrypt.h>
#include <winver.h>

namespace sk::updates {
inline fs::path executable(){
    wchar_t path[32768]{};
    auto n=GetModuleFileNameW(nullptr,path,32768);
    return n&&n<32768?fs::path(path):fs::path();
}
inline S nonce(){
    GUID g{};wchar_t name[40]{};
    if(FAILED(CoCreateGuid(&g))||!StringFromGUID2(g,name,40))return {};
    return name;
}
inline bool regular(const fs::path& p){
    DWORD a=GetFileAttributesW(p.c_str());
    return a!=INVALID_FILE_ATTRIBUTES&&!(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
}
inline bool product(const fs::path& file,const Version& expected){
    DWORD ignored=0,n=GetFileVersionInfoSizeW(file.c_str(),&ignored);
    if(!n||n>1024*1024)return false;
    Bytes data(n);
    if(!GetFileVersionInfoW(file.c_str(),0,n,data.data()))return false;
    auto matches=[&](S key,const wchar_t* value){
        void* ptr=nullptr;UINT len=0;
        S field=L"\\StringFileInfo\\040904B0\\"+key;
        return VerQueryValueW(data.data(),field.c_str(),&ptr,&len)&&ptr&&len&&
            wcsncmp((wchar_t*)ptr,value,len)==0&&wcslen(value)+1==len;
    };
    void* ptr=nullptr;UINT len=0;
    if(!VerQueryValueW(data.data(),L"\\",&ptr,&len)||!ptr||len<sizeof(VS_FIXEDFILEINFO))return false;
    auto info=static_cast<const VS_FIXEDFILEINFO*>(ptr);
    return info->dwSignature==VS_FFI_SIGNATURE&&info->dwFileType==VFT_APP&&
        info->dwFileVersionMS==DWORD(MAKELONG(expected[1],expected[0]))&&
        info->dwFileVersionLS==DWORD(MAKELONG(0,expected[2]))&&
        matches(L"CompanyName",L"Vũ Hà Sơn")&&matches(L"ProductName",L"S-Keys")&&
        matches(L"OriginalFilename",L"S-Keys.exe");
}
struct Signer {
    bool absent=false;
    Bytes certificate;
    bool accepts(const Signer& next)const{
        if(absent)return next.absent||!next.certificate.empty();
        return !certificate.empty()&&certificate==next.certificate;
    }
};
inline Signer signer(const fs::path& path){
    WINTRUST_FILE_INFO file{};file.cbStruct=sizeof(file);file.pcwszFilePath=path.c_str();
    GUID action=WINTRUST_ACTION_GENERIC_VERIFY_V2;
    WINTRUST_DATA data{};data.cbStruct=sizeof(data);data.dwUIChoice=WTD_UI_NONE;
    data.fdwRevocationChecks=WTD_REVOKE_WHOLECHAIN;
    data.dwUnionChoice=WTD_CHOICE_FILE;data.pFile=&file;
    data.dwStateAction=WTD_STATEACTION_VERIFY;
    data.dwProvFlags=WTD_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT;
    LONG result=WinVerifyTrust((HWND)INVALID_HANDLE_VALUE,&action,&data);
    Signer id;id.absent=result==TRUST_E_NOSIGNATURE;
    if(result==ERROR_SUCCESS){
        auto provider=WTHelperProvDataFromStateData(data.hWVTStateData);
        auto signature=provider?WTHelperGetProvSignerFromChain(provider,0,FALSE,0):nullptr;
        auto cert=signature?WTHelperGetProvCertFromChain(signature,0):nullptr;
        if(cert&&cert->pCert){
            auto c=cert->pCert;id.certificate.assign(c->pbCertEncoded,c->pbCertEncoded+c->cbCertEncoded);
        }
    }
    data.dwStateAction=WTD_STATEACTION_CLOSE;WinVerifyTrust((HWND)INVALID_HANDLE_VALUE,&action,&data);
    return id;
}
inline bool verifyBytes(const Bytes& bytes,const Release& r){
    return bytes.size()==r.size&&r.size>0&&r.size<=maxPayload&&sha256(bytes)==r.digest;
}
struct Handle {
    HANDLE h=nullptr;
    Handle()=default;
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
    void close(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=nullptr;}
    ~Handle(){close();}
};
#include "rollback.hpp"
#include "update_data.hpp"
// Staging always uses an exclusive, new, same-directory temporary name.
// Keep a read handle denying writes until the verified image has started.
struct Package {
    Release release;
    fs::path target,staged;
    Handle lock;
    bool signedFile=false,rollback=false;
    ~Package(){discard();}
    void discard(){
        lock.close();
        if(!staged.empty()){DeleteFileW(staged.c_str());staged.clear();}
    }
    S stage(const Bytes& payload,const fs::path& installed,View current=SK_VERSION,bool restore=false){
        discard();
        rollback=restore;
        Version previous{};
        if(!parseVersion(current,previous)||!verifyBytes(payload,release)||
           !(restore?approvedOlder(release,current):release.newer(current)))
            return L"Gói cập nhật không đúng phiên bản, kích thước hoặc SHA-256.";
        if(!allowedPath(installed)||!regular(installed)||!product(installed,previous))
            return L"Không xác định được bản đang chạy. Hãy tải bản mới từ GitHub.";
        target=installed;
        auto id=nonce();if(id.empty())return L"Không tạo được tên tệp tạm.";
        auto temp=target.parent_path()/(L".S-Keys-"+id+L".tmp");
        Handle writer;
        writer.h=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(writer.h==INVALID_HANDLE_VALUE)return L"Thư mục chứa S-Keys không cho ghi. Hãy tải bản mới từ GitHub.";
        staged=temp;
        DWORD n=0;bool saved=WriteFile(writer.h,payload.data(),release.size,&n,nullptr)&&n==release.size&&FlushFileBuffers(writer.h);
        writer.close();
        if(!saved)return L"Không lưu được bản cập nhật. Hãy kiểm tra dung lượng đĩa.";
        lock.h=CreateFileW(staged.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(!pinned()||!product(staged,release.value))return L"Tệp tải về không phải phiên bản S-Keys cần cài.";
        auto next=signer(staged);
        if(!signer(target).accepts(next))return L"Không xác minh được chữ ký nhà phát triển. Đã dừng cập nhật.";
        signedFile=!next.absent;
        return {};
    }
    bool pinned()const{
        if(staged.empty()||!regular(staged)||!lock.h||lock.h==INVALID_HANDLE_VALUE)return false;
        LARGE_INTEGER zero{},size{};
        if(!GetFileSizeEx(lock.h,&size)||size.QuadPart!=release.size||
           !SetFilePointerEx(lock.h,zero,nullptr,FILE_BEGIN))return false;
        Bytes read(release.size);DWORD n=0;
        return ReadFile(lock.h,read.data(),release.size,&n,nullptr)&&n==release.size&&verifyBytes(read,release);
    }
    bool sameFile(const fs::path& path)const{
        Handle other;other.h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        BY_HANDLE_FILE_INFORMATION a{},b{};
        return regular(path)&&GetFileInformationByHandle(lock.h,&a)&&GetFileInformationByHandle(other.h,&b)&&
            a.dwVolumeSerialNumber==b.dwVolumeSerialNumber&&a.nFileIndexHigh==b.nFileIndexHigh&&a.nFileIndexLow==b.nFileIndexLow;
    }
};
inline fs::path backupFor(const fs::path& path,const S& id){
    return path.parent_path()/(L".S-Keys-"+id+L".previous");
}
inline S eventName(const S& id){return L"Local\\SKeys.Ready."+id;}
struct Restart {
    Handle event,process;
    fs::path backup,target;
    ULONGLONG deadline=0;
    bool waiting()const{return process.h!=nullptr;}
    S restore(){
        process.close();event.close();
        if(!MoveFileExW(backup.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            return L"Không thể khôi phục tự động. Bản cũ còn ở "+backup.wstring();
        return L"Không khởi động được bản mới. Đã khôi phục bản cũ.";
    }
    S start(Package& p){
        Version installed{};
        if(!parseVersion(SK_VERSION,installed)||!(p.rollback?approvedOlder(p.release,SK_VERSION):p.release.newer())||p.target!=executable()||
           !product(p.target,installed)||!p.sameFile(p.staged)||!p.pinned())
            return L"Tệp đã thay đổi. Hãy kiểm tra cập nhật lại.";
        const S id=nonce();if(id.empty())return L"Không tạo được mã phiên cập nhật.";
        target=p.target;backup=backupFor(target,id);
        event.close();event.h=CreateEventW(nullptr,TRUE,FALSE,eventName(id).c_str());
        if(!event.h||GetLastError()==ERROR_ALREADY_EXISTS)return L"Không tạo được phiên cập nhật.";
        S command=L"\""+target.wstring()+L"\" --updated "+std::to_wstring(GetCurrentProcessId())+L" "+id;
        auto cwd=target.parent_path();
        if(!MoveFileExW(target.c_str(),backup.c_str(),MOVEFILE_WRITE_THROUGH))
            return L"Không thể thay tệp đang dùng. Hãy tải và cài thủ công từ GitHub.";
        if(!MoveFileExW(p.staged.c_str(),target.c_str(),MOVEFILE_WRITE_THROUGH)){
            if(!MoveFileExW(backup.c_str(),target.c_str(),MOVEFILE_WRITE_THROUGH))return L"Bản cũ được giữ tại "+backup.wstring();
            return L"Không thể thay tệp. Đã khôi phục bản cũ.";
        }
        p.staged.clear();
        STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION child{};
        if(!p.sameFile(target)||!CreateProcessW(target.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,cwd.c_str(),&startup,&child)){
            p.lock.close();return restore();
        }
        CloseHandle(child.hThread);process.h=child.hProcess;deadline=GetTickCount64()+20000;
        p.lock.close();return {};
    }
    // Called from the message loop. Never wait for a new process in a keyboard callback.
    bool poll(S& error){
        if(!waiting())return false;
        if(WaitForSingleObject(process.h,0)==WAIT_TIMEOUT){
            if(WaitForSingleObject(event.h,0)==WAIT_OBJECT_0){event.close();process.close();return true;}
            if(GetTickCount64()<deadline)return false;
        }
        error=restore();return false;
    }
};
// Only a live parent holding the one-off event can request a handover.
// No file path or executable to run is taken from the command line.
inline bool resume(const S& args,const fs::path& dataDir={},S* result=nullptr){
    auto pos=args.find(L' ',10);
    if(pos==S::npos||pos<=10||pos>20)return false;
    auto pid=args.substr(10,pos-10),id=args.substr(pos+1);
    GUID guid{};
    if(id.size()!=38||FAILED(CLSIDFromString(id.c_str(),&guid))||pid.find_first_not_of(L"0123456789")!=S::npos)return false;
    wchar_t canonical[40]{};if(!StringFromGUID2(guid,canonical,40)||id!=canonical)return false;
    Handle parent,event;
    parent.h=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,wcstoul(pid.c_str(),nullptr,10));
    event.h=OpenEventW(EVENT_MODIFY_STATE,FALSE,eventName(id).c_str());
    if(!parent.h||!event.h)return false;
    auto here=executable(),old=backupFor(here,id);
    wchar_t origin[32768]{};DWORD length=32768;
    if(!QueryFullProcessImageNameW(parent.h,0,origin,&length)||
       (_wcsicmp(origin,here.c_str())&&_wcsicmp(origin,old.c_str()))||!regular(old))return false;
    if(!SetEvent(event.h)||WaitForSingleObject(parent.h,30000)!=WAIT_OBJECT_0)return false;
    // Import the previous image only after the handover. Never trust a filename
    // or a writable sidecar to authorize a downgrade.
    if(!dataDir.empty()&&result){
        *result=L"Đã cập nhật lên "+version()+L".";
        try{
            auto saved=keepPrevious(old,dataDir);
            if(saved==Saved::Newer)*result=L"Đã khôi phục phiên bản "+version()+L".";
            auto from=priorVersion(old);
            if(!recordUpdate(dataDir,S(saved==Saved::Newer?L"Đã khôi phục   ":L"Đã cập nhật   ")+
                (from.empty()?S{}:from+L" → ")+version()))*result+=L" Không lưu được lịch sử.";
            if(saved==Saved::Unknown)*result+=L" Bản trước không nằm trong danh sách đã xác minh.";
            if(saved==Saved::Error){
                *result+=L" Không lưu được bản sao. Tệp cũ còn tại "+old.wstring();
                return true;
            }
        }catch(...){*result+=L" Không lưu được bản sao. Tệp cũ còn tại "+old.wstring();return true;}
    }
    if(regular(old))DeleteFileW(old.c_str());
    return true;
}
} // namespace sk::updates
