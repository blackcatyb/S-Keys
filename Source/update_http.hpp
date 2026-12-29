#pragma once
#include "release.hpp"
#include <winhttp.h>
#include <bcrypt.h>
#include <atomic>

namespace sk::updates {
inline std::string sha256(const Bytes& bytes){
    BCRYPT_ALG_HANDLE alg=nullptr;
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return {};
    BCRYPT_HASH_HANDLE hash=nullptr;
    unsigned char digest[32]{};
    bool ok=BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)>=0&&
        BCryptHashData(hash,const_cast<PUCHAR>(bytes.data()),ULONG(bytes.size()),0)>=0&&
        BCryptFinishHash(hash,digest,sizeof(digest),0)>=0;
    if(hash)BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg,0);
    if(!ok)return {};
    constexpr char hex[]="0123456789abcdef";
    std::string text;
    for(auto c:digest){text+=hex[c>>4];text+=hex[c&15];}
    return text;
}
struct Http {
    HINTERNET h;
    ~Http(){if(h)WinHttpCloseHandle(h);}
};
inline bool splitEndpoint(const S& url,bool redirect,S& host,S& path){
    if(url.size()>16384||url.compare(0,8,L"https://")!=0||
       url.find_first_of(L"\\#")!=S::npos||
       std::any_of(url.begin(),url.end(),[](wchar_t c){return c<=32||c>126;}))return false;
    auto slash=url.find(L'/',8);
    if(slash==S::npos)return false;
    host=url.substr(8,slash-8);path=url.substr(slash);
    if(redirect)return host==L"release-assets.githubusercontent.com"||host==L"objects.githubusercontent.com";
    return url==latest||host==L"github.com";
}
// An open-ended Range must start at the retained prefix and end at the
// expected final byte. Never append a full (200) response to a partial file.
inline bool exactRange(const S& header,size_t offset,size_t total){
    return offset&&offset<total&&low(trim(header))==L"bytes "+std::to_wstring(offset)+
        L"-"+std::to_wstring(total-1)+L"/"+std::to_wstring(total);
}
inline unsigned retrySeconds(unsigned attempt){
    constexpr unsigned delays[]={5,15,30,60,120};
    return delays[std::min(attempt,4u)];
}
struct Transfer {
    std::atomic<bool> cancel{false},paused{false},discard{false};
    std::atomic<ULONGLONG> retryAt{0};
    std::atomic<unsigned> received{0};
    DWORD status=0;
    bool transient=false,suspended=false;
#ifdef SK_TRANSFER_TEST
    // Test-only seam. Closing this one request never affects other connections.
    void (*onChunk)(Transfer&)=nullptr;
    unsigned rangedResponses=0;
#endif
    bool interrupted()const{return cancel||paused;}
    bool stopRequest(){
        if(!interrupted())return false;
        suspended=true;return true;
    }
    void resumeNow(){retryAt=0;paused=false;}
    bool waitUntilReady()const{
        while(!cancel&&(paused||retryAt.load()>GetTickCount64()))Sleep(80);
        return !cancel;
    }
    bool networkError(DWORD code=GetLastError()){
        transient=code==ERROR_WINHTTP_TIMEOUT||code==ERROR_WINHTTP_NAME_NOT_RESOLVED||
            code==ERROR_WINHTTP_CANNOT_CONNECT||code==ERROR_WINHTTP_CONNECTION_ERROR||
            code==ERROR_WINHTTP_RESEND_REQUEST||code==ERROR_WINHTTP_RESPONSE_DRAIN_OVERFLOW||
            code==ERROR_CONNECTION_ABORTED||code==ERROR_NETWORK_UNREACHABLE||code==ERROR_NO_NETWORK;
        return false;
    }
    bool acceptResponse(size_t limit,Bytes& bytes,const S& range){
        if(status==200){bytes.clear();received=0;return true;}
        if(status==206)return exactRange(range,bytes.size(),limit);
        transient=status==408||status==500||status==502||status==503||status==504;
        return false;
    }
    bool get(S url,size_t limit,Bytes& bytes){
        const bool api=url==latest;
        if(api)bytes.clear();
        status=0;transient=false;suspended=false;
        if(stopRequest()||!limit||bytes.size()>=limit)return false;
        const size_t offset=bytes.size();
        auto deadline=GetTickCount64()+(api?20000:120000);
        Http session{WinHttpOpen((L"S-Keys/"+version()).c_str(),WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
            WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
        if(!session.h||!WinHttpSetTimeouts(session.h,4000,6000,6000,8000))return false;
        for(int hop=0;hop<3&&!stopRequest()&&GetTickCount64()<deadline;++hop){
            S host,path;if(!splitEndpoint(url,hop>0,host,path))return false;
            Http conn{WinHttpConnect(session.h,host.c_str(),INTERNET_DEFAULT_HTTPS_PORT,0)};
            if(!conn.h)return networkError();
            Http request{WinHttpOpenRequest(conn.h,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,
                WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH|WINHTTP_FLAG_ESCAPE_DISABLE)};
            if(!request.h)return false;
            DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
            DWORD features=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
            S headers=api?L"Accept: application/vnd.github+json\r\n":L"Accept: application/octet-stream\r\nAccept-Encoding: identity\r\n";
            if(offset)headers+=L"Range: bytes="+std::to_wstring(offset)+L"-\r\n";
            if(!WinHttpSetOption(request.h,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy))||
               !WinHttpSetOption(request.h,WINHTTP_OPTION_DISABLE_FEATURE,&features,sizeof(features))||
               !WinHttpSendRequest(request.h,headers.c_str(),DWORD(-1),nullptr,0,0,0)||
               !WinHttpReceiveResponse(request.h,nullptr))return networkError();
            if(stopRequest())return false;
            DWORD len=sizeof(status);
            if(!WinHttpQueryHeaders(request.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&len,nullptr))return false;
            if(!api&&(status==301||status==302||status==303||status==307||status==308)){
                wchar_t location[16385]{};len=sizeof(location);
                if(!WinHttpQueryHeaders(request.h,WINHTTP_QUERY_LOCATION,nullptr,location,&len,nullptr))return false;
                url=location;continue;
            }
            S range;
            if(status==206){
                wchar_t value[128]{};len=sizeof(value);
                if(api||!WinHttpQueryHeaders(request.h,WINHTTP_QUERY_CONTENT_RANGE,nullptr,value,&len,nullptr))return false;
                range=value;
            }
            if(!acceptResponse(limit,bytes,range))return false;
            if(!api){
                DWORD length=0;len=sizeof(length);
                if(WinHttpQueryHeaders(request.h,WINHTTP_QUERY_CONTENT_LENGTH|WINHTTP_QUERY_FLAG_NUMBER,
                    nullptr,&length,&len,nullptr)&&length!=limit-bytes.size())return false;
            }
#ifdef SK_TRANSFER_TEST
            if(status==206)++rangedResponses;
#endif
            if(!api)bytes.reserve(limit);
            unsigned char chunk[32768];
            while(!stopRequest()&&GetTickCount64()<deadline){
                DWORD n=0;
                if(!WinHttpReadData(request.h,chunk,sizeof(chunk),&n))return networkError();
                if(!n){
                    if(api)return !bytes.empty();
                    transient=bytes.size()!=limit;
                    return !transient;
                }
                if(stopRequest())return false;
                if(n>limit-bytes.size())return false;
                bytes.insert(bytes.end(),chunk,chunk+n);
                if(!api){
                    received=unsigned(bytes.size());
                    if(bytes.size()==limit)return true; // the complete SHA-256 is still required
#ifdef SK_TRANSFER_TEST
                    if(onChunk)onChunk(*this);
                    if(transient)return false;
#endif
                }
            }
            transient=!cancel;return false;
        }
        transient=GetTickCount64()>=deadline;
        return false;
    }
    S problem()const{
        if(status==403||status==429)return L"GitHub giới hạn lượt truy cập. Hãy thử lại sau.";
        if(status==404)return L"Không tìm thấy bản phát hành trên GitHub.";
        if(status==206||status==416)return L"Phần tải tiếp không khớp. Hãy kiểm tra lại để tải từ đầu.";
        return L"Không kết nối được GitHub hoặc tải tệp bị gián đoạn. Hãy thử lại.";
    }
};
} // namespace sk::updates
