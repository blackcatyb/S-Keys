// A deterministic diagnostic, not an independent measure of end-user accuracy.
// Ground truth and contexts come from the same vocabulary as the index.
#include "../storage.hpp"
#include "../session.hpp"
#include <iostream>
#include <random>
using namespace sk;
int main(){
    S dict=asset(20);Lexicon lex;lex.build(dict,asset(21),asset(22),asset(25),asset(26),asset(29),asset(32));
    List rows=split(dict,L'\n');Options opts;int good=0,falseHints=0;
    std::mt19937 rng(20261224);std::shuffle(rows.begin(),rows.end(),rng);
    const S neighbors=L"snvfrghjoklnmbipwteyicqzux";
    int tested[4]={},top[4]={},hits[4]={};Set seen;
    for(auto&term:rows){
        auto w=split(term);if(w.size()!=2)continue;
        S context=w[0]+L" ",target=w[1];
        S keys=encode(target,Telex);
        if(good<10000){good++;auto result=lex.suggest(opts,context,keys,target);if(!result.empty()){
             if(++falseHints<6)std::cout<<utf8(term)<<" -> "<<utf8(result.front().to)<<"\n";}}
        if(keys.size()<4||keys.size()>10||seen.count(target))continue;
        int g=(int)seen.size()%4;
        if(tested[g]>=250)continue;
        int j=rng()%(keys.size()-1);
        S bad=keys;
        if(g==0)bad[j]=neighbors[bad[j]-L'a'];
        if(g==1)bad.erase(j,1);
        if(g==2)bad.insert(j,1,bad[j]);
        if(g==3)std::swap(bad[j],bad[j+1]);
        S display=compose(bad,Telex);
        if(display==target||bad==keys)continue;
        seen.insert(target);
        auto choices=lex.suggest(opts,context,bad,display);
        tested[g]++;
        for(int k=0;k<(int)choices.size();k++)if(choices[k].to==target){hits[g]++;if(!k)top[g]++;break;}
    }
    for(int g=0;g<4;g++)std::cout<<g<<" N="<<tested[g]<<" top1="<<top[g]<<" top3="<<hits[g]<<"\n";
    std::cout<<"Unmodified pairs: "<<falseHints<<" suggestions on "<<good<<" cases\n";
    std::set<S> terms;
    for(auto&s:rows)for(auto&t:split(s))terms.insert(t);
    for(auto m:{Telex,VNI}){
        int n=0,errors=0;
        for(auto&s:terms){
            S k=encode(s,m);if(k==s)continue;n++;
            S value=compose(k,m);
            if(s!=value&&compose(k,m,true)!=s){
                if(++errors<=30)std::cout<<utf8(s)<<" -> "<<utf8(k)<<" -> "<<utf8(value)<<" | ";
            }
        }
        std::cout<<" \nmethod="<<m<<" mismatches="<<errors<<"/"<<n<<"\n";
    }
}


