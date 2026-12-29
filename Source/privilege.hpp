#pragma once
namespace sk {
enum class AccessLevel { Unknown, Same, Higher, Lower };
// Compare Windows integrity bands, without reading the user's identity or
// changing any permissions. An inaccessible token is not proof of elevation.
inline DWORD integrityBand(HANDLE process){
    HANDLE token=nullptr;
    if(!OpenProcessToken(process,TOKEN_QUERY,&token))return 0;
    alignas(TOKEN_MANDATORY_LABEL) unsigned char data[sizeof(TOKEN_MANDATORY_LABEL)+SECURITY_MAX_SID_SIZE]{};
    DWORD bytes=0,band=0;
    if(GetTokenInformation(token,TokenIntegrityLevel,data,sizeof(data),&bytes)){
        auto sid=reinterpret_cast<TOKEN_MANDATORY_LABEL*>(data)->Label.Sid;
        if(IsValidSid(sid)&&*GetSidSubAuthorityCount(sid)){
            DWORD level=*GetSidSubAuthority(sid,*GetSidSubAuthorityCount(sid)-1);
            band=level>=SECURITY_MANDATORY_SYSTEM_RID?4:level>=SECURITY_MANDATORY_HIGH_RID?3:
                 level>=SECURITY_MANDATORY_MEDIUM_RID?2:1;
        }
    }
    CloseHandle(token);return band;
}
inline AccessLevel compareAccess(DWORD self,DWORD other){
    return !self||!other?AccessLevel::Unknown:other>self?AccessLevel::Higher:
        other<self?AccessLevel::Lower:AccessLevel::Same;
}
inline AccessLevel windowAccess(HWND top){
    static DWORD self=integrityBand(GetCurrentProcess());
    DWORD pid=0;GetWindowThreadProcessId(top,&pid);
    HANDLE process=pid?OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid):nullptr;
    if(!process)return AccessLevel::Unknown;
    DWORD other=integrityBand(process);CloseHandle(process);
    return compareAccess(self,other);
}
inline constexpr wchar_t higherAccessNote[]=L"S-Keys tạm dừng gõ vì ứng dụng có quyền cao hơn. Hãy mở ứng dụng ở quyền thường.";
}
