#pragma once
#include "suggest.hpp"
namespace sk {
struct Finding {
    int story,offset;
    S from,to;
};
using Findings=std::vector<Finding>;
// Retain only exact phrases for review. Completion and fuzzy keyboard matches
// make sense during typing, but not in an already edited document.
inline void scanText(const S&text,int story,Findings&out,const Lexicon&lex,const Options&o){
    std::vector<size_t> begin;
    auto letter=[](wchar_t c){return lower(c)!=upper(c);};
    auto code=[](wchar_t c){return number(c)||S(L"_#@\\/=-").find(c)!=S::npos;};
    size_t at=0;
    while(at<text.size()&&out.size()<2000){
        if(!letter(text[at])){if(text[at]!=' ')begin.clear();++at;continue;}
        size_t i=at;
        while(at<text.size()&&letter(text[at]))++at;
        if((i&&code(text[i-1]))||(at<text.size()&&code(text[at]))||at-i>25||
           confidentialToken(text.substr(i,at-i),o)){begin.clear();continue;}
        begin.push_back(i);if(begin.size()>5)begin.erase(begin.begin());
        bool consumed=false;
        for(auto pos:begin){
            auto phrase=text.substr(pos,at-pos),key=low(phrase);
            if(o.preserve.count(key))break;
            for(auto table:{&o.preferences,&lex.replace}){
                auto it=table->find(key);if(it==table->end())continue;
                auto target=like(it->second,phrase);
                size_t j=key.rfind(' ');
                if(!o.ignore.count(key+L"="+low(target))&&key!=low(target)&&
                   !(j!=S::npos&&starts(target,phrase.substr(0,j+1))&&o.ignore.count(key.substr(j+1)+L"="+low(target.substr(j+1))))&&
                   target.find_first_of(L"\t\r\n")==S::npos)
                    out.push_back({story,(int)pos,phrase,target});
                consumed=true;break;
            }
            if(consumed)break;
        }
        if(consumed)begin.clear();
    }
}
}
