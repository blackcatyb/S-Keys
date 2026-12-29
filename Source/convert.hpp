#pragma once
#include "typing.hpp"
namespace sk {
// These names identify the glyph layouts. A typing method (e.g. VNI) is independent.
enum class Encoding { Unicode, ABC, Vni };
inline const List outputModes={L"Tự động theo phông chữ",L"Unicode dựng sẵn",L"TCVN3 (ABC)",L"VNI Windows"};
inline S fontFamily(S name){
    if(name.size()>128||name.find_first_of(L"\r\n\t")!=S::npos||name.find(L'\0')!=S::npos)return {};
    name=trim(name.substr(0,name.find(L',')));
    if(name.size()>=2&&(name.front()==L'\''||name.front()==L'"')&&name.back()==name.front())
        name=trim(name.substr(1,name.size()-2));
    if(starts(name,L"@"))name.erase(0,1);
    return name;
}
inline Encoding encodingFor(const S&family,int mode=0){
    if(mode>=1&&mode<=3)return Encoding(mode-1);
    auto f=low(fontFamily(family));
    if(f.size()>3&&starts(f,L".vn")&&f[3]>=L'a'&&f[3]<=L'z')return Encoding::ABC;
    if(f.size()>4&&starts(f,L"vni-")&&((f[4]>=L'a'&&f[4]<=L'z')||number(f[4])))return Encoding::Vni;
    return Encoding::Unicode;
}
// Text as displayed in a Unicode edit control using a Western code page.
struct Converter {
    Table toABC,fromABC,toVni,fromVni;
    void pair(Table&encode,Table&decode,wchar_t u,const S&v){encode[S(1,u)]=v;decode[v]=S(1,u);}
    Converter(){
        const S abc=L"a¸µ¶·¹" L"¨¾»¼½Æ" L"©ÊÇÈÉË" L"eÐÌÎÏÑ" L"ªÕÒÓÔÖ" L"iÝ×ØÜÞ" L"oãßáâä" L"«èåæçé" L"¬íêëìî" L"uóïñòô" L"­øõö÷ù" L"yýúûüþ";
        const S abcUp=L"A¡¢E£IO¤¥U¦Y";
        for(size_t i=0;i<lo.size();i++){
            pair(toABC,fromABC,lo[i],S(1,abc.at(i)));
            if(i%6==0)pair(toABC,fromABC,up[i],S(1,abcUp[i/6]));
        }
        pair(toABC,fromABC,L'Đ',L"§");pair(toABC,fromABC,L'đ',L"®");
        const List small={L"a",L"aê",L"aâ",L"e",L"eâ",L"i",L"o",L"oâ",L"ô",L"u",L"ö",L"y"};
        const List big={L"A",L"AÊ",L"AÂ",L"E",L"EÂ",L"I",L"O",L"OÂ",L"Ô",L"U",L"Ö",L"Y"};
        for(int b=0;b<=1;b++)for(int n=0;n<12;n++)for(int t=0;t<6;t++){
            S v=(b?big:small)[n];
            if(t){
                if(n==1)v=v.substr(0,1)+(b?L" ÉÈÚÜË":L" éèúüë")[t];
                else if(n==2||n==4||n==7)v=v.substr(0,1)+(b?L" ÁÀÅÃÄ":L" áàåãä")[t];
                else if(n==5)v=S(1,(b?L" ÍÌÆÓÒ":L" íìæóò")[t]);
                else if(n==11&&t==5)v=b?L"Î":L"î";
                else v+=(b?L" ÙØÛÕÏ":L" ùøûõï")[t];
            }
            pair(toVni,fromVni,(b?up:lo)[n*6+t],v);
        }
        pair(toVni,fromVni,L'đ',L"ñ");pair(toVni,fromVni,L'Đ',L"Ñ");
    }
    S output(const S&text,Encoding code)const{
        if(code==Encoding::Unicode||text.empty())return text;
        int warn=0;
        return convert(text,0,int(code),warn);
    }
    S convert(const S&text,int in,int out,int&warn)const{
        warn=0;S u,result;
        if(!in)u=text;
        else {
            auto& m=in==1?fromABC:fromVni;
            for(size_t i=0;i<text.size();){
                auto it=in==2&&i+1<text.size()?m.find(text.substr(i,2)):m.end();
                if(it==m.end())it=m.find(text.substr(i,1));
                if(it==m.end()){if(text[i]>127)warn++;u+=text[i++];}
                else{u+=it->second;i+=it->first.size();}
            }
        }
        if(!out)return u;
        if(out==3)return strip(u,true);
        auto&m=out==1?toABC:toVni;
        for(auto c:u){
            auto it=m.find(S(1,c));if(it!=m.end()){result+=it->second;continue;}
            if(c>127)++warn;
            if(out==1&&vowel(c)>=0)result+=m.at(S(1,lower(c)));else result+=c;
        }return result;
    }
};
}
