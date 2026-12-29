#pragma once
// Included in sk::updates after the PE and SHA-256 helpers.
// The offline trust list is compiled into the application, never read from the backup.
inline bool approvedOlder(const Release& r,View running){
    Version v{},candidate{};
    if(!parseVersion(running,v)||r.tag.size()<2||r.tag[0]!='v'||
       !parseVersion(View(r.tag).substr(1),candidate)||candidate!=r.value||candidate>=v||r.digest.size()!=64)return false;
    auto row=r.name().substr(1)+L" "+wide(r.digest.data(),int(r.digest.size()));
    for(const auto& line:split(asset(35),L'\n'))if(trim(line)==row)return true;
    return false;
}
inline fs::path snapshotPath(const fs::path& dir){return dir/L"Updates"/L"previous.bin";}
inline bool backupFolder(const fs::path& dir,bool create){
    auto folder=dir/L"Updates";
    if(!allowedPath(snapshotPath(dir)))return false;
    if(create&&!CreateDirectoryW(folder.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    DWORD a=GetFileAttributesW(folder.c_str());
    return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)&&!(a&FILE_ATTRIBUTE_REPARSE_POINT);
}
inline bool backupHeader(std::ifstream& input,Release& r){
    std::string line;
    for(int i=0;i<110;i++){
        char c;if(!input.get(c))return false;
        if(c=='\n'){
            auto prefix="SK1 "+utf8(version())+" v";
            if(line.compare(0,prefix.size(),prefix)!=0)return false;
            auto splitAt=line.find(' ',prefix.size());if(splitAt==std::string::npos)return false;
            r.tag=line.substr(prefix.size()-1,splitAt-prefix.size()+1);
            r.digest=line.substr(splitAt+1);
            return parseVersion(View(r.tag).substr(1),r.value)&&approvedOlder(r,SK_VERSION);
        }
        line+=c;
    }
    return false;
}
inline S previousVersion(const fs::path& dir){
    if(!backupFolder(dir,false)||!regular(snapshotPath(dir)))return {};
    std::ifstream input(snapshotPath(dir),std::ios::binary);Release r;
    return backupHeader(input,r)?r.name():S{};
}
inline bool readPrevious(const fs::path& dir,Release& r,Bytes& payload){
    if(!backupFolder(dir,false)||!regular(snapshotPath(dir)))return false;
    std::ifstream input(snapshotPath(dir),std::ios::binary);
    if(!backupHeader(input,r))return false;
    auto offset=input.tellg();input.seekg(0,std::ios::end);auto size=input.tellg()-offset;
    if(offset<0||size<=0||size>std::streamoff(maxPayload))return false;
    r.size=unsigned(size);payload.resize(r.size);input.seekg(offset);
    return input.read(reinterpret_cast<char*>(payload.data()),size)&&verifyBytes(payload,r);
}
enum class Saved { Ok, Error, Unknown, Newer };
inline Saved keepPrevious(const fs::path& old,const fs::path& dir){
    if(!regular(old))return Saved::Error;
    std::ifstream file(old,std::ios::binary|std::ios::ate);
    if(!file||file.tellg()<=0||file.tellg()>std::streamoff(maxPayload))return Saved::Error;
    Bytes payload(size_t(file.tellg()));file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(payload.data()),std::streamsize(payload.size())))return Saved::Error;
    file.close();
    Release r;r.digest=sha256(payload);
    for(const auto& line:split(asset(35),L'\n')){
        auto space=line.find(L' ');
        if(space==S::npos||utf8(trim(line.substr(space+1)))!=r.digest)continue;
        r.tag="v"+utf8(line.substr(0,space));break;
    }
    if(r.tag.empty()){
        DWORD unused=0,size=GetFileVersionInfoSizeW(old.c_str(),&unused);
        if(!size||size>1048576)return Saved::Unknown;
        Bytes info(size);void* ptr=nullptr;UINT length=0;Version current{};
        if(GetFileVersionInfoW(old.c_str(),0,size,info.data())&&VerQueryValueW(info.data(),L"\\",&ptr,&length)&&
            length>=sizeof(VS_FIXEDFILEINFO)&&parseVersion(SK_VERSION,current)){
            auto f=static_cast<VS_FIXEDFILEINFO*>(ptr);
            Version before{HIWORD(f->dwFileVersionMS),LOWORD(f->dwFileVersionMS),HIWORD(f->dwFileVersionLS)};
            if(before>current&&product(old,before))return Saved::Newer;
        }
        return Saved::Unknown;
    }
    if(!parseVersion(View(r.tag).substr(1),r.value)||!approvedOlder(r,SK_VERSION)||!product(old,r.value))return Saved::Unknown;
    if(!backupFolder(dir,true))return Saved::Error;
    auto target=snapshotPath(dir);auto id=nonce();if(id.empty())return Saved::Error;
    auto tmp=target.parent_path()/(id+L".tmp");
    Handle out;out.h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(out.h==INVALID_HANDLE_VALUE)return Saved::Error;
    auto header="SK1 "+utf8(version())+" "+r.tag+" "+r.digest+"\n";
    DWORD n=0;
    bool ok=WriteFile(out.h,header.data(),DWORD(header.size()),&n,nullptr)&&n==header.size()&&
        WriteFile(out.h,payload.data(),DWORD(payload.size()),&n,nullptr)&&n==payload.size()&&FlushFileBuffers(out.h);
    out.close();
    if(!ok||!MoveFileExW(tmp.c_str(),target.c_str(),MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING)){
        DeleteFileW(tmp.c_str());return Saved::Error;
    }
    return Saved::Ok;
}
