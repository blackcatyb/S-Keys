#pragma once
#include "suggest.hpp"
namespace sk {
// Only executable basenames and a fixed editor family may cross the settings
// boundary. Never put window titles, web addresses, field labels or text here.
inline S methodKey(const S&name,const S&family){
    if(name.size()<5||name.size()>120||!ends(name,L".exe")||name.find_first_of(L"\\/:|=*?\"<>[]\r\n\t")!=S::npos)return {};
    if(family==L"v8i"&&name!=L"ustation.exe")return {};
    if(family!=L"v8i"&&family!=L"edit"&&family!=L"rich"&&family!=L"web"&&family!=L"text")return {};
    return low(name)+L"|"+family;
}
inline bool validMethod(const S&key,const S&method){
    auto split=key.rfind(L'|');
    if(split==S::npos)return false;
    auto family=key.substr(split+1);
    if(key!=methodKey(key.substr(0,split),family))return false;
    if(family==L"v8i")return method==L"uia"||method==L"html"||method==L"paste";
    if(family==L"edit"||family==L"rich")return method==L"native"||method==L"paste"||method==L"keys";
    return method==L"keys";
}
inline S methodLabel(const S&method){
    if(method==L"uia")return L"Windows UI Automation";
    if(method==L"html")return L"Word Processor";
    if(method==L"paste")return L"Clipboard Unicode";
    if(method==L"native")return L"Thay chữ trực tiếp";
    if(method==L"keys")return L"Phím Unicode";
    return L"Tự động";
}
inline S familyLabel(const S&key){
    if(ends(key,L"|v8i"))return L"Text Editor";
    if(ends(key,L"|rich"))return L"RichEdit";
    if(ends(key,L"|edit"))return L"Edit";
    if(ends(key,L"|web"))return L"Web";
    return L"Văn bản";
}
struct MethodMemory {
    struct Evidence { S method;int hits=0,misses=0;S avoid; };
    std::map<S,Evidence> trials;
    S preferred(const Options&o,const S&key)const{
        if(!o.rememberInput||key.empty())return {};
        auto t=trials.find(key);
        if(t!=trials.end()&&!t->second.avoid.empty()){
            auto bad=t->second.avoid;
            if(ends(key,L"|v8i"))return bad==L"uia"?L"html":L"uia";
            if(ends(key,L"|edit")||ends(key,L"|rich"))return bad==L"native"?L"keys":L"native";
        }
        auto saved=o.inputMethods.find(key);
        return saved!=o.inputMethods.end()&&validMethod(key,saved->second)?saved->second:S{};
    }
    bool preferWindows(const Options&o)const{
        return o.microAutomation||(!o.unicodeClipboard&&preferred(o,L"ustation.exe|v8i")==L"uia");
    }
    bool observe(Options&o,const S&key,const S&method,bool verified){
        if(!o.rememberInput||!validMethod(key,method))return false;
        if(!trials.count(key)&&trials.size()>=256)trials.clear();
        auto&v=trials[key];
        if(v.method!=method){v.method=method;v.hits=v.misses=0;}
        if(!verified){
            v.hits=0;
            if(++v.misses>=2){v.avoid=method;v.misses=0;}
            return false;
        }
        v.misses=0;v.hits=std::min(2,v.hits+1);
        if(v.hits<2)return false;
        v.avoid.clear();
        auto found=o.inputMethods.find(key);
        if(found!=o.inputMethods.end()&&found->second==method)return false;
        if(found==o.inputMethods.end()&&o.inputMethods.size()>=256)return false;
        o.inputMethods[key]=method;return true;
    }
};
} // namespace sk
