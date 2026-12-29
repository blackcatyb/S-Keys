#pragma once
#include <msctf.h>
namespace sk::tsf {
inline constexpr GUID service={0x806ec820,0x5794,0x4fa7,{0x97,0x4e,0xee,0x41,0x17,0x8b,0xf8,0x14}};
inline constexpr GUID profile={0x4a00c2db,0xd79a,0x4501,{0x92,0x91,0x91,0x22,0xcf,0xe8,0x60,0x65}};
inline constexpr wchar_t className[]=L"{806EC820-5794-4FA7-974E-EE41178BF814}";
inline constexpr LANGID language=0x042a;
inline constexpr wchar_t active[]=L"SKeys.TSF.806EC820.Active";
inline constexpr wchar_t owner[]=L"SKeys.TSF.806EC820.Thread";
inline constexpr wchar_t field[]=L"SKeys.TSF.806EC820.Field";
inline constexpr wchar_t flags[]=L"SKeys.TSF.806EC820.Options";
enum ModeBits : unsigned { ModernAccent=4,Correct=8,Enabled=16,NeedScope=32,NoEnglish=64,NoSentence=128 };
inline DWORD threadOf(HWND h){return h?GetWindowThreadProcessId(h,nullptr):0;}
inline bool ownsFocus(HWND h){
    return h&&GetForegroundWindow()==h&&(ULONG_PTR)GetPropW(h,active)==threadOf(h);
}
}
