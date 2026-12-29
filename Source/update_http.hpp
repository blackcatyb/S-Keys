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
struct Transfer {
    std::atomic<bool> cancel{false};
    std::atomic<int> percent{0};
    std::atomic<unsigned> received{0};
    DWORD status=0;
    bool get(S url,size_t limit,Bytes& bytes){
        const bool api=url==latest;
        bytes.clear();status=0;
        auto deadline=GetTickCount64()+(api?20000:120000);
        Http session{WinHttpOpen((L"S-Keys/"+version()).c_str(),WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
            WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
        if(!session.h||!WinHttpSetTimeouts(session.h,4000,6000,6000,8000))return false;
        for(int hop=0;hop<3&&!cancel&&GetTickCount64()<deadline;++hop){
            S host,path;if(!splitEndpoint(url,hop>0,host,path))return false;
            Http conn{WinHttpConnect(session.h,host.c_str(),INTERNET_DEFAULT_HTTPS_PORT,0)};
            if(!conn.h)return false;
            Http request{WinHttpOpenRequest(conn.h,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,
                WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH|WINHTTP_FLAG_ESCAPE_DISABLE)};
            if(!request.h)return false;
            DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
            DWORD features=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
            auto headers=api?L"Accept: application/vnd.github+json\r\n":L"Accept: application/octet-stream\r\n";
            if(!WinHttpSetOption(request.h,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy))||
               !WinHttpSetOption(request.h,WINHTTP_OPTION_DISABLE_FEATURE,&features,sizeof(features))||
               !WinHttpSendRequest(request.h,headers,DWORD(-1),nullptr,0,0,0)||
               !WinHttpReceiveResponse(request.h,nullptr))return false;
            DWORD len=sizeof(status);
            if(!WinHttpQueryHeaders(request.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&len,nullptr))return false;
            if(!api&&(status==301||status==302||status==303||status==307||status==308)){
                wchar_t location[16385]{};len=sizeof(location);
                if(!WinHttpQueryHeaders(request.h,WINHTTP_QUERY_LOCATION,nullptr,location,&len,nullptr))return false;
                url=location;continue;
            }
            if(status!=200)return false;
            if(!api)bytes.reserve(limit);
            unsigned char chunk[32768];
            while(!cancel&&GetTickCount64()<deadline){
                DWORD n=0;
                if(!WinHttpReadData(request.h,chunk,sizeof(chunk),&n))return false;
                if(!n)return api?!bytes.empty():bytes.size()==limit;
                if(n>limit-bytes.size())return false;
                bytes.insert(bytes.end(),chunk,chunk+n);
                if(!api){received=unsigned(bytes.size());percent=int(bytes.size()*100/limit);}
            }
            return false;
        }
        return false;
    }
    S problem()const{
        if(status==403||status==429)return L"GitHub giới hạn lượt truy cập. Hãy thử lại sau.";
        if(status==404)return L"Không tìm thấy bản phát hành trên GitHub.";
        return L"Không kết nối được GitHub hoặc tải tệp bị gián đoạn. Hãy thử lại.";
    }
};
} // namespace sk::updates
