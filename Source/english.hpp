#pragma once
#include "typing.hpp"
#include <cstdint>
#include <string_view>
namespace sk {
// Sorted, lowercase ASCII headwords. Offsets keep copies of the lexicon
// valid and avoid a separate heap allocation for each word in every host.
class EnglishDictionary {
    S data;
    std::vector<uint32_t> offsets;
    std::wstring_view word(uint32_t pos) const {return data.c_str()+pos;}
public:
    void build(const S&text){
        data=text;
        offsets.clear();
        offsets.reserve(std::count(data.begin(),data.end(),L'\n')+1);
        for(size_t i=0;i<data.size();++i){
            if(data[i]==L'\n'||data[i]==L'\r')data[i]=0;
            else if(!i||!data[i-1])offsets.push_back(static_cast<uint32_t>(i));
        }
    }
    size_t size()const{return offsets.size();}
    bool contains(const S&key)const{
        if(key.size()<3||key.size()>32)return false;
        auto it=std::lower_bound(offsets.begin(),offsets.end(),std::wstring_view(key),
            [this](uint32_t pos,std::wstring_view target){return word(pos)<target;});
        return it!=offsets.end()&&word(*it)==std::wstring_view(key);
    }
};
}
