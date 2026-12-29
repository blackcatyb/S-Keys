#pragma once
// Included in sk::updates after the file helpers. Store no input data, URLs,
// access tokens or application paths in either of these local files.
inline bool usableDataFile(const fs::path& p){
    if(!allowedPath(p))return false;
    DWORD a=GetFileAttributesW(p.c_str());
    return a==INVALID_FILE_ATTRIBUTES?GetLastError()==ERROR_FILE_NOT_FOUND:
        !(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
}
struct PartialDownload {
    fs::path dir;
    fs::path file()const{return dir/L"Updates"/L"download.part";}
    bool usable(bool create)const{
        return !dir.empty()&&backupFolder(dir,create)&&usableDataFile(file());
    }
    static std::string header(const Release& r){
        return "SKD1 "+r.tag+" "+std::to_string(r.size)+" "+r.digest+" ";
    }
    void clear()const{if(usable(false)&&regular(file()))DeleteFileW(file().c_str());}
    bool save(const Release& r,const Bytes& bytes)const{
        if(bytes.empty()||bytes.size()>=r.size||r.size>maxPayload||!usable(true))return false;
        auto digest=sha256(bytes);auto id=nonce();
        if(digest.size()!=64||id.empty())return false;
        auto tmp=file().parent_path()/(id+L".part");
        Handle out;out.h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(out.h==INVALID_HANDLE_VALUE)return false;
        auto meta=header(r)+digest+"\n";DWORD n=0;
        bool ok=WriteFile(out.h,meta.data(),DWORD(meta.size()),&n,nullptr)&&n==meta.size()&&
            WriteFile(out.h,bytes.data(),DWORD(bytes.size()),&n,nullptr)&&n==bytes.size()&&FlushFileBuffers(out.h);
        out.close();
        if(ok&&MoveFileExW(tmp.c_str(),file().c_str(),MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING))return true;
        DeleteFileW(tmp.c_str());return false;
    }
    bool load(const Release& r,Bytes& bytes)const{
        bytes.clear();
        if(!usable(false)||!regular(file())||r.size>maxPayload)return false;
        auto prefix=header(r);
        std::string meta(prefix.size()+65,0);
        std::ifstream in(file(),std::ios::binary|std::ios::ate);
        if(!in||in.tellg()<0)return false;
        auto length=static_cast<size_t>(in.tellg());
        if(length<=meta.size()||length>=meta.size()+r.size)return false;
        in.seekg(0);
        if(!in.read(meta.data(),meta.size())||meta.compare(0,prefix.size(),prefix)||meta.back()!='\n')return false;
        Bytes payload(length-meta.size());
        if(!in.read(reinterpret_cast<char*>(payload.data()),payload.size())||
           sha256(payload)!=meta.substr(prefix.size(),64))return false;
        bytes.swap(payload);return true;
    }
};
inline fs::path historyPath(const fs::path& dir){return dir/L"Updates"/L"history.txt";}
inline S localHistory(const fs::path& dir){
    S rows;
    if(dir.empty()||!backupFolder(dir,false))return {};
    auto path=historyPath(dir);
    if(!usableDataFile(path)||!regular(path)||!readText(path,rows))return {};
    return rows;
}
inline bool recordUpdate(const fs::path& dir,const S& event){
    if(dir.empty()||event.empty()||event.size()>128||event.find_first_of(L"\r\n")!=S::npos||
       !backupFolder(dir,true)||!usableDataFile(historyPath(dir)))return false;
    SYSTEMTIME now{};GetLocalTime(&now);
    wchar_t stamp[32]{};
    swprintf(stamp,32,L"%02u/%02u/%04u  %02u:%02u",unsigned(now.wDay),unsigned(now.wMonth),
        unsigned(now.wYear),unsigned(now.wHour),unsigned(now.wMinute));
    S rows=S(stamp)+L"    "+event+L"\r\n";
    unsigned count=1;
    for(auto line:split(localHistory(dir),L'\n')){
        line=trim(line);if(line.empty()||line.size()>160)continue;
        rows+=line+L"\r\n";
        if(++count>=50)break;
    }
    return saveText(historyPath(dir),rows);
}
inline S priorVersion(const fs::path& file){
    DWORD unused=0,size=GetFileVersionInfoSizeW(file.c_str(),&unused);
    if(!size||size>1048576)return {};
    Bytes data(size);void* ptr=nullptr;UINT length=0;
    if(!GetFileVersionInfoW(file.c_str(),0,size,data.data())||!VerQueryValueW(data.data(),L"\\",&ptr,&length)||
       length<sizeof(VS_FIXEDFILEINFO))return {};
    auto info=static_cast<VS_FIXEDFILEINFO*>(ptr);
    Version v{HIWORD(info->dwFileVersionMS),LOWORD(info->dwFileVersionMS),HIWORD(info->dwFileVersionLS)};
    if(!product(file,v))return {};
    return numberText(v[0])+L"."+numberText(v[1])+L"."+numberText(v[2]);
}
