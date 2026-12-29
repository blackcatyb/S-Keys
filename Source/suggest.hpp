#pragma once
#include "english.hpp"
#include "language.hpp"
namespace sk {
inline constexpr size_t approvedCount=5000;
struct Options{
    Method mode=Telex;
    int outputMode=0; // 0 follows the caret font, 1..3 force Unicode, TCVN3 or VNI Windows.
    bool desktop=true,dark=false,excel=true,cad=false,unicodeClipboard=false,microClipboard=true,microAutomation=false;
    bool modern=false,restore=false,spell=true,predict=true,complete=true,accent=false,domain=true;
    bool macros=false,learning=false,autoFix=true,shortcuts=true,perApp=true;
    int switchKey=0;
    bool rememberInput=true,detectEnglish=true;
    bool sentenceLanguage=true,rememberLanguage=true;
    bool checkUpdates=true;
    unsigned lastUpdateCheck=0; // UTC hours. Never includes any input or application data.
    S skippedRelease,deferredRelease;
    unsigned remindMinute=0;
    Table wordLanguages;
    Table inputMethods;
    // Per-editor decision. Entering or leaving a CAD window never mutates
    // the general preference, including in configurations predating v1.7.
    bool pasteUnicode(bool wordProcessor,bool plainNative)const{
        return wordProcessor?(microClipboard||unicodeClipboard):(unicodeClipboard&&plainNative);
    }
    Table macrosMap,preferences,automatic,apps;
    Set preserve,ignore,paused;
    std::map<S,int> counts;
};
struct Pick { S from,to;int score; };
using Picks=std::vector<Pick>;
// Learn a recurring kind of mistake without retaining the original input.
inline S habit(const S&from,const S&to){
    S a=low(from),b=low(to);
    if(a.empty()||b.empty()||a.find(' ')!=S::npos||b.find(' ')!=S::npos)return {};
    if(strip(a)==strip(b))return L"~dấu";
    for(auto p:{L"s/x",L"tr/ch",L"d/gi",L"r/gi",L"l/n",L"v/d",L"c/k"}){
        auto pair=split(p,L'/');
        for(int i:{0,1})if(starts(a,pair[i])&&starts(b,pair[1-i])&&a.substr(pair[i].size())==b.substr(pair[1-i].size()))return S(L"~")+p;
    }
    if(a.size()==b.size()+1)return L"~thừa phím";
    if(a.size()+1==b.size())return L"~thiếu phím";
    return L"~nhầm phím";
}
inline int twoEdits(const S&a,const S&b){
    if(a.size()>18||b.size()>18||a.size()>b.size()+2||b.size()>a.size()+2)return 3;
    int d[19][19]{};
    for(int i=0;i<=(int)a.size();i++)d[i][0]=i;
    for(int j=0;j<=(int)b.size();j++)d[0][j]=j;
    for(int i=1;i<=(int)a.size();++i)for(int j=1;j<=(int)b.size();++j){
        d[i][j]=std::min({d[i-1][j]+1,d[i][j-1]+1,d[i-1][j-1]+(a[i-1]!=b[j-1])});
        if(i>1&&j>1&&a[i-1]==b[j-2]&&a[i-2]==b[j-1])d[i][j]=std::min(d[i][j],d[i-2][j-2]+1);
    }
    return d[a.size()][b.size()];
}
inline int edits(const S&a,const S&b){
    if(a==b)return 0;
    if(a.size()>b.size()+1||b.size()>a.size()+1||a.size()>30||b.size()>30)return 5;
    if(a.size()>b.size())return edits(b,a);
    size_t j=0;
    while(j<a.size()&&a[j]==b[j])++j;
    if(a.size()!=b.size())return !a.compare(j,S::npos,b,j+1,S::npos)?2:5;
    if(j+1<a.size()&&a[j]==b[j+1]&&a[j+1]==b[j]&&!a.compare(j+2,S::npos,b,j+2,S::npos))return 1;
    if(a.compare(j+1,S::npos,b,j+1,S::npos))return 5;
    static const S layout=L"qwertyuiop asdfghjkl  zxcvbnm";
    auto p=layout.find(a[j]),q=layout.find(b[j]);
    if(p==S::npos||q==S::npos)return 3;
    int dx=int(p%11)*2+int(p/11)-int(q%11)*2-int(q/11);
    return abs(dx)<=2&&abs(int(p/11)-int(q/11))<=1?1:3;
}
inline bool confidentialToken(const S&t,const Options&o){
    if(t.empty()||t.size()>25||o.preserve.count(low(t)))return true;
    for(auto c:t)if(lower(c)==upper(c))return true;
    return (t.size()>1&&caps(t)==t);
}
class Lexicon {
    using Index=std::unordered_map<S,List>;
    Index next,accents,prefix,keyIndex,previous,ordered;
    // Only keys from shipped contexts are allowed in personalization.
    static S preference(const S&prefix,const S&word){return L"^"+prefix+L">"+low(word);}
    S matchContext(const S&context,const Options&o)const{
        S key=low(trim(context));
        while(!key.empty()){
            if(o.preserve.count(key))return {};
            if(ordered.count(key))return key;
            auto i=next.find(key);
            if(i!=next.end()&&std::any_of(i->second.begin(),i->second.end(),[&](const S&w){
                return priority.count(key+L" "+w);
            }))return key;
            auto gap=key.find(' ');if(gap==S::npos)break;
            key.erase(0,gap+1);
        }
        return {};
    }
    Picks predict(const Options&o,const S&context)const{
        if(!o.predict||context.empty())return {};
        for(auto&w:split(context))if(confidentialToken(w,o))return {};
        S key=matchContext(context,o);
        if(key.empty())return {};
        Picks found;
        auto addWord=[&](const S&word,int score){
            S k=low(word);
            if(o.preserve.count(k)||o.preserve.count(key+L" "+k)||o.ignore.count(L"="+k)||
               o.ignore.count(key+L"="+k))return;
            if(o.learning){
                auto p=o.counts.find(preference(key,k));
                if(p!=o.counts.end())score+=std::min(24,p->second*4);
            }
            found.push_back({L"",word,score});
        };
        auto custom=ordered.find(key);
        if(custom!=ordered.end()){
            int rank=90;
            for(auto&w:custom->second){addWord(w,rank);rank-=5;}
        }else{
            // Only use reviewed phrases as fallbacks, not arbitrary dictionary neighbours.
            for(auto&w:next.at(key))if(priority.count(key+L" "+w))
                addWord(w,40+std::min(15,freq.at(w)/5));
        }
        std::stable_sort(found.begin(),found.end(),[](const Pick&a,const Pick&b){return a.score>b.score;});
        if(found.size()>3)found.resize(3);
        return found;
    }
    std::unordered_map<S,int> freq;
    Set terms,priority;
    static void add(Index&idx,const S&key,const S&v){idx[key].push_back(v);}
    static List fragments(const S& key){
        List f{key};
        for(size_t j=0;j<key.size();++j)if(!j||key[j]!=key[j-1])f.push_back(key.substr(0,j)+key.substr(j+1));
        return f;
    }
    void ingest(const S&line,bool boost){
        if(line.empty())return;
        auto words=split(line);
        if(words.empty())return;
        S prior;
        for(size_t n=0;n<words.size();n++){
            S w=words[n];terms.insert(w);freq[w]+=boost?3:1;
            if(boost)priority.insert(w);
            for(int j=(int)n-1;j>=0&&j>=(int)n-4;j--){
                S phrase;
                for(int i=j;i<(int)n;i++)phrase+=words[i]+L" ";
                add(next,trim(phrase),w);
                if(j==(int)n-1&&boost)add(previous,w,words[j]);
                S group=trim(phrase)+L" "+w;
                if(boost)priority.insert(group);
                add(accents,strip(group),group);
            }
        }
    }
public:
    Table replace;
    Set autoPairs;
    EnglishDictionary english;
    void build(const S&dict,const S&phrases,const S&rules,const S&specialty=L"",const S&approved=L"",const S&contexts=L"",const S&englishText=L""){
        english.build(englishText);
        for(auto&line:split(contexts,L'\n')){
            auto at=line.find('=');
            if(at!=S::npos)ordered[low(trim(line.substr(0,at)))]=split(line.substr(at+1),L'|');
        }
        for(auto&s:split(dict,L'\n'))ingest(s,false);
        for(auto&s:split(phrases,L'\n'))ingest(s,true);
        for(auto&s:split(specialty,L'\n'))ingest(s,true);
        for(auto&s:split(rules,L'\n')){
            auto k=s.find('=');if(k==S::npos)continue;
            replace[trim(s.substr(0,k))]=trim(s.substr(k+1));
        }
        for(const auto&key:split(approved,L'\n'))if(replace.count(key))autoPairs.insert(key);
        for(auto&w:terms){
            auto base=strip(w);
            add(accents,base,w);
            for(size_t i=2;i<base.size();i++)add(prefix,base.substr(0,i),w);
            for(auto m:{Telex,VNI}){
                S keys=encode(w,m);
                for(auto& fragment:fragments(keys))add(keyIndex,(m==VNI?L"v":L"t")+fragment,w);
            }
        }
        for(auto ptr:{&next,&accents,&prefix,&keyIndex,&previous})for(auto& kv:*ptr){
            auto& v=kv.second;
            std::sort(v.begin(),v.end());v.erase(std::unique(v.begin(),v.end()),v.end());
        }
    }
    size_t contextCount()const{return ordered.size();}
    S rememberPrediction(Options&o,const S&context,const S&word)const{
        if(!o.learning||!o.predict)return {};
        S key=matchContext(context,o);
        auto list=ordered.find(key);
        if(list==ordered.end()||std::find(list->second.begin(),list->second.end(),word)==list->second.end())return {};
        auto id=preference(key,word);
        if(id.size()>63||(!o.counts.count(id)&&o.counts.size()>=2000)||o.counts[id]>=1000)return {};
        ++o.counts[id];return id;
    }
    bool known(const S&s)const{return terms.count(low(s));}
    bool canLearn(const S&s)const{return known(s)||priority.count(low(s));}
    void learn(Options&o,const Pick&p,int delta=1)const{
        if(!o.learning||!canLearn(p.to)||o.preserve.count(low(p.to)))return;
        for(auto key:{low(p.to),habit(p.from,p.to)}){
            if(key.empty()||(!o.counts.count(key)&&(delta<0||o.counts.size()>=2000)))continue;
            int value=std::clamp(o.counts[key]+delta,0,1000);
            if(value>0)o.counts[key]=value;else o.counts.erase(key);
        }
    }
    // Learn only confirmed, short dictionary corrections. Real words need
    // an adjoining known syllable to avoid changing them in other contexts.
    S lessonKey(const Options&o,const S&context,const Pick&pick)const{
        if(!o.learning||pick.from.size()<3||pick.from.size()>12||pick.to.size()>12||
           confidentialToken(pick.from,o)||confidentialToken(pick.to,o)||
           !known(pick.to)||pick.from!=low(pick.from)||pick.to!=low(pick.to)||
           pick.from==pick.to||twoEdits(strip(pick.from),strip(pick.to))>2)return {};
        S a=pick.from,b=pick.to;
        if(known(a)){
            auto head=last(trim(context));
            if(head.empty()||!known(head)||head!=low(head)||confidentialToken(head,o))return {};
            a=head+L" "+a;b=head+L" "+b;
        }
        if(autoPairs.count(a)||autoPairs.count(low(last(trim(context)))+L" "+pick.from)||
           o.preserve.count(a)||o.preferences.count(a)||o.ignore.count(a+L"="+b))return {};
        S key=L"@"+a+L">"+b;
        return key.size()>63?S{}:key;
    }
    S train(Options&o,const S&context,const Pick&pick)const{
        S key=lessonKey(o,context,pick);
        if(key.empty()||o.paused.count(key)||(!o.counts.count(key)&&o.counts.size()>=2000))return {};
        o.counts[key]=std::min(1000,o.counts[key]+1);return key;
    }
    static bool parseLesson(const S&key,S&from,S&to){
        auto at=key.find(L'>');
        if(!starts(key,L"@")||at==S::npos||at<2||at+1>=key.size())return false;
        from=key.substr(1,at-1);to=key.substr(at+1);return true;
    }
    // An explicit edit preserves the count of this pair only. Never silently merge entries.
    bool revise(Options&o,const S&key,S from,S to,bool remove=false)const{
        S prior,target;
        if(!parseLesson(key,prior,target)||!o.counts.count(key))return false;
        if(remove){o.paused.erase(key);o.counts.erase(key);return true;}
        from=low(trim(from));to=low(trim(to));
        if(from.empty()||to.empty()||from.size()>28||to.size()>28||o.automatic.count(from))return false;
        S context=from.substr(0,from.size()-last(from).size());
        S next=L"@"+from+L">"+to;
        Options check=o;check.learning=true;
        if(lessonKey(check,context,{last(from),last(to),0})!=next)return false;
        if(key==next)return true;
        if(o.counts.count(next))return false;
        if(o.paused.erase(key))o.paused.insert(next);
        o.counts.emplace(next,o.counts.at(key));o.counts.erase(key);return true;
    }
    static void untrain(Options&o,const S&key,bool demote=false){
        auto it=o.counts.find(key);
        if(key.empty()||it==o.counts.end())return;
        if(demote)it->second=std::min(it->second,3);
        if(--it->second<=0){o.paused.erase(key);o.counts.erase(it);}
    }
    S learned(const Options&o,const S&src)const{
        if(!o.learning||o.counts.empty()||src.size()>28)return {};
        S start=L"@"+src+L">",best;
        int first=0,second=0;
        for(auto it=o.counts.lower_bound(start);it!=o.counts.end()&&starts(it->first,start);++it){
            if(o.paused.count(it->first))continue;
            S target=it->first.substr(start.size());
            auto tail=last(target);
            if(target.empty()||!known(tail)||confidentialToken(tail,o)||
               target.substr(0,target.size()-tail.size())!=src.substr(0,src.size()-last(src).size())||
               (known(src)&&src.find(L' ')==S::npos)||o.preserve.count(target))continue;
            if(it->second>first){second=first;first=it->second;best=target;}
            else second=std::max(second,it->second);
        }
        return first>=3&&first>=second+2?best:S{};
    }
    size_t size()const{return terms.size();}
    Picks suggest(const Options&o,const S&context,const S&keys,const S&shown)const{
        Picks output;
        if(shown.empty())return predict(o,context);
        S current=low(shown),base=strip(shown),raw=low(keys);
        const S normalized=encode(current,o.mode);
        if(!o.spell||confidentialToken(shown,o)||base.size()>12)return {};
        if(shown.size()>1&&std::any_of(shown.begin()+1,shown.end(),[](auto c){return lower(c)!=c;}))return {};
        S full=context+shown;Set offered;
        auto offer=[&](const S&from,const S&to,int score){
            if(to.empty()||low(from)==to||o.ignore.count(low(from)+L"="+low(to))||o.preserve.count(low(from)))return;
            if(o.learning)for(auto k:{low(to),habit(from,to)}){
                auto it=o.counts.find(k);if(it!=o.counts.end())score+=std::min(starts(k,L"~")?12:34,it->second*4);
            }
            auto f=freq.find(to);if(f!=freq.end())score+=std::min(8,f->second/7);
            if(o.domain&&priority.count(to))score+=4;
            S text=like(to,from);
            for(auto& a:output)if(a.to==text&&a.from==from){a.score=std::max(a.score,score);return;}
            output.push_back({from,text,score});
        };
        auto listOf=[](const Index&idx,const S&k)->const List&{
            static const List empty;
            auto it=idx.find(k);return it==idx.end()?empty:it->second;
        };
        auto suffixList=[](const S&in){
            List result;S s=trim(in);
            while(!s.empty()){result.push_back(s);auto i=s.find(' ');if(i==S::npos)break;s.erase(0,i+1);}
            return result;
        };
        {
            for(auto& part:suffixList(full)){
                S key=low(part);
                if(o.preserve.count(key))return {};
                if(!autoPairs.count(key)&&!o.preferences.count(key)){
                    auto personal=learned(o,key);
                    if(!personal.empty())offer(shown,last(personal),465);
                }
                for(auto ptr:{&o.preferences,&o.automatic,&replace}){
                    auto it=ptr->find(key);
                    if(it!=ptr->end()){
                        auto off=key.find_last_of(L' ');
                        if(off!=S::npos&&starts(it->second,key.substr(0,off+1)))offer(shown,it->second.substr(off+1),ptr==&replace?400:510);
                        else offer(part,it->second,ptr==&replace?400:510);
                    }
                }
                if((o.accent||o.mode==Plain)&&key.find(' ')!=S::npos&&strip(key)==key){
                    for(auto&w:listOf(accents,key))if(priority.count(w)||w.size()==key.size())offer(part,w,180+int(key.size())+(priority.count(w)?70:0));
                }
            }
        }
        bool valid=known(current),match=false;
        if(o.domain&&!context.empty()&&current.size()>=2){
            auto head=last(trim(context)),prev=low(head);
            if(!known(prev)&&!confidentialToken(head,o)&&prev.size()>=3){
                for(auto&expected:listOf(previous,current)){
                    if(strip(prev)==strip(expected)||edits(prev,expected)<=2)
                        offer(head+L" "+shown,expected+L" "+current,278);
                }
            }
        }
        for(auto& pre:suffixList(context)){
            S prev=low(pre);
            for(auto&w:listOf(next,prev)){
                int weight=(o.domain&&priority.count(prev+L" "+w)?12:0)+int(prev.size());
                if(w==current){match=true;continue;}
                if(current.size()<2)continue;
                auto expected=encode(w,o.mode);int d=std::min(edits(raw,expected),edits(normalized,expected));
                // A single key slip is stronger evidence than a popular
                // administrative term with a different key sequence.
                if(strip(w)==base)offer(shown,w,154+weight-(d>3&&o.mode!=Plain?16:0));
                else if(d<5||edits(base,strip(w))<=2)offer(shown,w,162+weight-d*11);
                else if(o.complete&&starts(w,current))offer(shown,w,79+weight);
                else if(!valid&&current.size()>=3&&raw.size()>=4&&twoEdits(raw,encode(w,o.mode))==2)
                    offer(shown,w,101+weight);
            }
        }
        {
            const bool explicitPair=std::any_of(output.begin(),output.end(),[](const Pick&p){return p.score>=400;});
            if(match||explicitPair){
                const int threshold=explicitPair?400:((o.accent||o.mode==Plain)?180:400);
                output.erase(std::remove_if(output.begin(),output.end(),[&](const Pick&p){return p.score<threshold;}),output.end());
                if(output.empty())return {};
            }
        }
        if(current.size()>=2){
            if(!valid||o.accent||o.mode==Plain)
                for(auto&w:listOf(accents,base))offer(shown,w,88);
            if(!valid&&raw.size()>=3&&raw.size()<=14){
                // Telex permits entering the tone before or after final consonants.
                auto candidates=fragments(raw);
                if(normalized!=raw){auto more=fragments(normalized);candidates.insert(candidates.end(),more.begin(),more.end());}
                for(auto&f:candidates)for(auto&w:listOf(keyIndex,(o.mode==VNI?L"v":L"t")+f)){
                    if(!offered.insert(w).second)continue;
                    auto expected=encode(w,o.mode);int d=std::min(edits(raw,expected),edits(normalized,expected));
                    if(d<=3)offer(shown,w,82-9*d);
                }
            }
            if(o.complete&&!valid)for(auto&w:listOf(prefix,base))if(starts(w,current))offer(shown,w,37-int(w.size()));
        }
        std::sort(output.begin(),output.end(),[](const Pick&a,const Pick&b){return a.score==b.score?a.to<b.to:a.score>b.score;});
        if(output.size()>3)output.resize(3);
        return output;
    }
};
} // sk
