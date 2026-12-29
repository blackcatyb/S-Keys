#pragma once
#include "storage.hpp"
namespace sk {
// Track only shortcut modifiers. The keyboard layout and the editor state do
// not affect this state machine. Any additional key cancels Ctrl+Shift.
struct LanguageSwitch {
    unsigned held=0;
    bool armed=false,blocked=false,zDown=false;
    void clear(){*this={};}
    static unsigned flag(int vk){
        switch(vk){
            case VK_CONTROL:case VK_LCONTROL:return 1;
            case VK_RCONTROL:return 2;
            case VK_SHIFT:case VK_LSHIFT:return 4;
            case VK_RSHIFT:return 8;
            case VK_MENU:case VK_LMENU:return 16;
            case VK_RMENU:return 32;
            case VK_LWIN:return 64;
            case VK_RWIN:return 128;
        }
        return 0;
    }
    enum Action { Pass, Toggle, Consume, ToggleConsume };
    Action feed(int mode,int vk,bool down){
        auto bit=flag(vk);
        if(mode==2){clear();return Pass;}
        if(vk=='Z'&&zDown){if(!down)zDown=false;return Consume;}
        if(!bit){
            if(down){
                if(mode==1&&(held==16||held==32)){if(vk=='Z'){zDown=true;return ToggleConsume;}}
                armed=false;if(held)blocked=true;
            }
            return Pass;
        }
        if(down){
            if(held&bit)return Pass;
            held|=bit;
            if(held&~15u){blocked=true;armed=false;}
            if(mode==0&&!blocked&&(held&3)&&(held&12))armed=true;
            return Pass;
        }
        if(!(held&bit))return Pass;
        held&=~bit;
        bool fire=mode==0&&armed&&!blocked&&(!(held&3)||!(held&12));
        if(fire)armed=false;
        if(!held)blocked=false;
        return fire?Toggle:Pass;
    }
};
// Windows login launch is explicitly opt-in, per user. Never touch another
// entry or write a startup shortcut under the profile's AppData folder.
struct LoginLaunch {
#ifdef SK_QA
    static constexpr auto key=L"Software\\S-Keys\\LoginTestOnly";
#else
    static constexpr auto key=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
#endif
    static S command(){
        wchar_t path[4096]{};
        DWORD n=GetModuleFileNameW(nullptr,path,4096);
        if(!n||n>=4096)return {};
        return S(L"\"")+path+L"\" --tray";
    }
    static bool on(){
        wchar_t text[4096]{};DWORD bytes=sizeof(text);
        return RegGetValueW(HKEY_CURRENT_USER,key,L"S-Keys",RRF_RT_REG_SZ,nullptr,text,&bytes)==ERROR_SUCCESS&&
            low(text)==low(command());
    }
    static bool set(bool enabled){
        S target=command();
        if(target.empty()||target.size()>259)return false;
        if(enabled){
            auto result=RegSetKeyValueW(HKEY_CURRENT_USER,key,L"S-Keys",REG_SZ,target.c_str(),DWORD((target.size()+1)*sizeof(wchar_t)));
            return result==ERROR_SUCCESS&&on();
        }
        if(!on())return false;
        HKEY run=nullptr;
        if(RegOpenKeyExW(HKEY_CURRENT_USER,key,0,KEY_SET_VALUE,&run)!=ERROR_SUCCESS)return false;
        auto result=RegDeleteValueW(run,L"S-Keys");RegCloseKey(run);
        return result==ERROR_SUCCESS&&!on();
    }
};
}
