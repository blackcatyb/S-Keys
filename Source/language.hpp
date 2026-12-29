#pragma once
#include "typing.hpp"
#include <array>
namespace sk {
// Keep only scores for the sentence. Neutral words do not decide a switch,
// and earlier votes cannot outweigh two recent strong words of the other language.
class SentenceLanguage {
    std::array<int,4> recent{};
    int total=0;
    enum Cue {None,Bow,Cake,Lie,Warm} cue=None;
public:
    bool english()const{
        int recentScore=recent[0]*4+recent[1]*3+recent[2]*2+recent[3];
        return recent[0]>0||(recent[0]==0&&recentScore+std::clamp(total,-3,3)>0);
    }
    bool preferVietnamese(const S&raw)const{
        return (cue==Bow&&raw==L"now")||(cue==Cake&&raw==L"test")||
               (cue==Lie&&raw==L"docs")||(cue==Warm&&raw==L"how");
    }
    // Words deliberately excluded from an unconditional dictionary match.
    // In isolation many are valid Telex syllables, e.g. "car" -> "cả".
    static bool contextual(const S&raw){
        static const Set words=[]{
            auto v=split(L"of is as if or to in on it an at by we do be my us he me so am go no up ad for and the this has his been its down meet room box "
                L"air bar bats bee beef beer bets bits boom boots bots bow bus cans caps car cats chair chaos char chats chef chips choir cups cuts "
                L"dawn days deer door gas gets hair hats hits keeps kits lawn lens lets lips loops lots low max mix moon noon nor nuts own pins queen "
                L"roof roots row rows runs says see seen sets sir six songs sons soon tips too tops tree trees ups vans "
                L"can may new out set team ten man men long day loan sun pin map work book data game site add app");
            return Set(v.begin(),v.end());
        }();
        return words.count(raw)!=0;
    }
    void commit(const S&word,bool isEnglish){
        auto value=low(word);
        static const Set bow={L"thắt",L"chiếc",L"cái",L"buộc",L"đeo",L"nút"};
        static const Set warm={L"đem",L"để",L"đang"};
        cue=bow.count(value)?Bow:value==L"bánh"?Cake:value==L"nói"?Lie:warm.count(value)?Warm:None;
        static const Set vietnamese={L"xin",L"anh",L"em",L"con",L"cho",L"khi",L"trong",L"theo",L"sau",L"hay",L"cung",L"nhanh",L"tuy",L"chung",L"qua",L"vui",L"nay"};
        static const Set starters={L"i",L"we",L"he",L"she",L"you",L"they",L"the",L"my",L"it",L"please",L"can",L"your",L"our",L"from",L"here",L"there",L"that",L"what",L"let",L"hello",L"good"};
        static const Set weak={L"a",L"an",L"on",L"it",L"be",L"to",L"at",L"by",L"in",L"do",L"me",L"go",L"so",L"no"};
        int vote=0;
        if(strip(value)!=value)vote=-3;
        else if(starters.count(value))vote=2;
        else if(vietnamese.count(value))vote=-2;
        else if(isEnglish&&!weak.count(value))vote=2;
        for(size_t i=recent.size()-1;i>0;--i)recent[i]=recent[i-1];
        recent[0]=vote;
        total=std::clamp(total+vote,-60,60);
    }
};

inline constexpr size_t maxLanguageWords=2000;
inline bool validLanguageKey(const S&key){
    if(key.size()<2||key.size()>32||key.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz")!=S::npos)return false;
    // Never reinterpret a doubled w or the basic Telex modifier keys.
    return !starts(key,L"ww")&&key!=L"aw"&&key!=L"ow"&&key!=L"uw"&&key!=L"uow"&&key!=L"dd";
}
// Uppercase = manually pinned. Lowercase = chosen with Shift + Esc.
inline bool validLanguageEntry(const S&key,const S&choice){
    return validLanguageKey(key)&&(choice==L"E"||choice==L"V"||choice==L"e"||choice==L"v");
}
}
