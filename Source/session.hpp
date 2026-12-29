#pragma once
#include "suggest.hpp"
namespace sk {
// A change is applied only if the requested text still precedes the caret.
struct Change{
    S from,to;
    bool handle=true;
};
struct Session {
    S keys,shown,context,undoOld,undoNew,beforePrediction,ambiguous;
    bool inserted=false,dismissed=false,afterSpace=false,automatic=false,pass=false,undoReady=false;
    bool english=false,afterEnglish=false;
    SentenceLanguage sentence;
    Picks items;
    Pick lastChoice{},edited{};
    S lesson;
    void reset(){*this=Session{};}
    void forgetUndo(){inserted=false;beforePrediction.clear();undoReady=false;undoOld.clear();undoNew.clear();automatic=false;lastChoice={};lesson.clear();}
    void dismiss(){dismissed=true;items.clear();}
    void update(const Lexicon&lex,const Options&o){
        if(dismissed||pass||english||(!afterSpace&&shown.empty())){items.clear();return;}
        if(afterSpace&&!items.empty())return;
        items=lex.suggest(o,context,keys,shown);
    }
    void push(const S& t){
        if(t.empty()){context.clear();return;}
        context+=t+L" ";
        while(std::count(context.begin(),context.end(),L' ')>4)context.erase(0,context.find(' ')+1);
    }
    Change select(int index,const Lexicon&lex,Options&o){
        if(index<0||index>=(int)items.size())return {{},{},false};
        auto p=items[index];
        if(p.from.empty()){
            if(!afterSpace||context.empty()||!o.predict||!shown.empty())return {{},{},false};
            forgetUndo();items.clear();
            lesson=lex.rememberPrediction(o,context,p.to);
            beforePrediction=context;
            push(p.to);undoNew=p.to+L" ";inserted=undoReady=true;
            return {L"",undoNew};
        }
        bool gap=afterSpace;
        S before=p.from+(gap?L" ":L""),after=p.to+(gap?L" ":L"");
        S prior=context;
        if(gap&&ends(prior,before))prior.resize(prior.size()-before.size());
        S all=context+shown;if(!ends(all,before))return {{},{},false};
        all=all.substr(0,all.size()-before.size())+after;
        reset();
        if(gap)context=all;
        else {shown=last(all);context=all.substr(0,all.size()-shown.size());keys=encode(shown,o.mode);}
        dismissed=true;undoOld=before;undoNew=after;undoReady=true;
        lex.learn(o,p);lastChoice=p;lesson=lex.train(o,prior,p);
        return {before,after};
    }
    Change undo(){
        if(!undoReady)return {{},{},false};
        Change ch{undoNew,undoOld};
        if(inserted){
            auto saved=beforePrediction;reset();context=std::move(saved);afterSpace=true;dismissed=true;
        }else{reset();dismissed=true;pass=true;}
        return ch;
    }
    Change restoreKeys(const Options&o){
        if(keys.empty())return {{},{},false};
        S result=keys;
        if(english&&shown==keys){
            auto alt=compose(keys,o.mode,o.modern);
            if(plausible(alt))result=alt;
        }
        Change ch{shown,result};auto history=sentence;reset();sentence=history;pass=true;return ch;
    }
    // A single explicit choice is enough. Ordinary typing, automatic
    // corrections and unrecognized sequences never become saved records.
    S learnableLanguage(const Options&o,const Lexicon&lex)const{
        if(!o.detectEnglish||!o.rememberLanguage||(o.mode!=Telex&&o.mode!=Simple)||pass||
           keys.empty()||caps(keys)==keys)return {};
        auto raw=low(keys);
        if(!validLanguageKey(raw)||o.preserve.count(raw)||o.preserve.count(low(shown))||
           o.preferences.count(raw)||o.automatic.count(raw))return {};
        auto pin=o.wordLanguages.find(raw);
        if(pin!=o.wordLanguages.end()&&(pin->second==L"E"||pin->second==L"V"))return {};
        if(pin==o.wordLanguages.end()&&o.wordLanguages.size()>=maxLanguageWords)return {};
        auto vi=compose(raw,o.mode,o.modern);
        if(vi==raw||(!lex.english.contains(raw)&&!SentenceLanguage::contextual(raw)&&!lex.known(vi)))return {};
        return raw;
    }
    Change erase(Method method,bool modern=false){
        if((automatic||inserted)&&undoReady)return undo();
        if(shown.empty()||pass){reset();return {{},{},false};}
        if(edited.from.empty()&&!dismissed&&!items.empty()&&items.front().from==shown&&items.front().score>=60)
            edited=items.front();
        forgetUndo();items.clear();afterSpace=false;
        S old=shown;shown.pop_back();
        // Keep the actual spelling whenever Backspace just removed an append.
        // A shortcut ư must not turn into synthetic 'uw' in the key history.
        if(!keys.empty())keys.pop_back();
        if(shown.empty())keys.clear();
        else if(keys!=shown&&compose(keys,method,modern)!=shown)keys=encode(shown,method);
        if(shown.empty())dismissed=false;
        return {old,shown};
    }
    // Only exact corrections, including repeated user-confirmed pairs,
    // may commit on Space. A prediction score alone is insufficient.
    Pick correction(const Options&o,const Lexicon&lex)const{
        if(!o.autoFix||pass||english||dismissed||confidentialToken(shown,o))return {};
        const S full=context+shown;
        S src=full;
        for(;;){
            S key=low(src);
            if(o.preserve.count(key))return {};
            size_t gap=src.find(' ');
            auto personal=o.automatic.find(key);
            bool own=personal!=o.automatic.end()&&(gap!=S::npos||!lex.known(key));
            auto learned=own||lex.autoPairs.count(key)?S{}:lex.learned(o,key);
            if(own||lex.autoPairs.count(key)||!learned.empty()){
                if(src.substr(1)!=key.substr(1))return {};
                auto to=own?personal->second:learned.empty()?lex.replace.at(key):learned;
                if(to.empty()||to.size()>60||to.find_first_of(L"\n\r\t")!=S::npos||low(to)==key)return {};
                if(!own&&(o.preferences.count(key)||o.preferences.count(low(shown))))return {};
                if(o.ignore.count(key+L"="+low(to)))return {};
                auto tail=key.rfind(L' ');
                if(tail!=S::npos&&starts(to,key.substr(0,tail+1))&&
                    o.ignore.count(key.substr(tail+1)+L"="+low(to.substr(tail+1))))return {};
                return {src,like(to,src),learned.empty()?0:1};
            }
            if(gap==S::npos)break;
            src.erase(0,gap+1);
        }
        return {};
    }
    Change delimiter(wchar_t key,const Options&o,const Lexicon&lex,bool smart=true){
        forgetUndo();edited={};S word=shown;
        if(key!=L' '||pass||word.empty()){
            bool technical=key==L'@'||key==L'\\'||key==L'_'||key==L'=';
            bool domain=key==L'.'&&(pass||english||(!word.empty()&&lower(word.front())==L'w'));
            bool protectedTail=domain||technical||key==L'/'||key==L':'||
                (pass&&std::wstring_view(L"-+?&%~").find(key)!=S::npos);
            // A mailbox or identifier may have started like a Vietnamese
            // syllable. Only replace our own active word, never prior text.
            if(technical&&o.detectEnglish&&!pass&&!keys.empty()&&word!=keys&&
               keys.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ")==S::npos){
                S raw=keys;reset();pass=true;return {word,raw+key};
            }
            reset();pass=protectedTail;
            return {{},S(1,key)};
        }
        if(english){
            auto history=sentence;
            if(o.sentenceLanguage&&o.detectEnglish)history.commit(word,true);
            reset();sentence=history;afterEnglish=true;return {L"",L" "};
        }
        afterEnglish=false;
        S value=word;
        bool expanded=false;
        if(smart&&o.macros&&starts(keys,L"#")){
            auto it=o.macrosMap.find(low(keys));
            if(it!=o.macrosMap.end()){value=it->second;expanded=true;}
        }
        bool safe=!confidentialToken(word,o)&&!o.preserve.count(low(trim(context+word)));
        if(smart&&safe&&!expanded){
            auto fix=correction(o,lex);
            if(!fix.from.empty()){
                S prefix=(context+word).substr(0,context.size()+word.size()-fix.from.size());
                auto history=sentence;reset();sentence=history;context=prefix;
                for(const auto&w:split(fix.to)){push(w);if(o.sentenceLanguage&&o.detectEnglish)sentence.commit(w,false);}
                if(fix.score==1)lesson=L"@"+low(fix.from)+L">"+low(fix.to);
                afterSpace=true;undoNew=fix.to+L" ";undoOld=fix.from;
                automatic=undoReady=true;
                return {undoOld,undoNew};
            }
        }
        if(smart&&!expanded&&safe&&o.restore&&word!=keys&&strip(word,true)!=word&&
           !plausible(word)&&!lex.known(word))value=keys;
        if(expanded||value!=word){
            reset();undoNew=value+L" ";undoOld=word;automatic=undoReady=true;
            return {word,undoNew};
        }
        // An explicit, uncommitted correction takes precedence over a prediction.
        if(!safe||dismissed||!smart||(o.predict&&!items.empty()&&items.front().score<400))items.clear();
        if(safe&&!dismissed&&smart)push(word);else context.clear();
        // Only these literal starters can participate in a two-word
        // exception. Never infer physical keys from a pasted or edited word.
        static const Set starters={L"this",L"is",L"has",L"his",L"as",L"of"};
        if(o.sentenceLanguage&&o.detectEnglish)sentence.commit(word,false);
        ambiguous=o.detectEnglish&&!context.empty()&&!o.wordLanguages.count(low(keys))&&starters.count(low(keys))?keys:S{};
        keys.clear();shown.clear();dismissed=false;afterSpace=true;
        return {L"",L" "};
    }
    bool matchesEnglish(const Options&o,const Lexicon&lex)const{
        if(!o.detectEnglish||o.mode==Plain||keys.size()<2||keys.front()==L'#')return false;
        const S raw=low(keys);
        if(o.automatic.count(raw)||o.preferences.count(raw)||o.preserve.count(raw))return false;
        auto preference=o.wordLanguages.find(raw);
        if(preference!=o.wordLanguages.end())return lower(preference->second[0])==L'e';
        if(o.sentenceLanguage){
            if(sentence.preferVietnamese(raw))return false;
            if(sentence.english()&&SentenceLanguage::contextual(raw))return true;
            return lex.english.contains(raw);
        }
        // Short function words can also be explicit Telex marks. Only
        // accept them immediately after another confirmed English word.
        static const Set links={L"of",L"is",L"as",L"if",L"or",L"to",L"in",L"on",L"it",L"an",L"at",L"by",L"we",L"do",L"be",L"my",L"us",
            L"this",L"has",L"his",L"been",L"its",L"the",L"down",L"meet",L"room",L"box"};
        return (afterEnglish&&links.count(raw))||lex.english.contains(raw);
    }
    Change type(wchar_t ch,const Options&o,const Lexicon&lex,bool smart=true){
        if(ch==L'\b'){
            auto edit=erase(o.mode,o.modern);
            english=keys==shown&&matchesEnglish(o,lex);
            return edit;
        }
        if(ch<32){reset();return {{},{},false};}
        bool letter=lower(ch)!=upper(ch);
        bool digit=number(ch);
        bool bracket=(ch==L'['||ch==L']'||ch==L'{'||ch==L'}')&&o.mode==Telex;
        if(!letter&&!digit&&!bracket&&ch!=L'#')return delimiter(ch,o,lex,smart);
        if(afterSpace)dismissed=false;
        forgetUndo();items.clear();afterSpace=false;
        if(pass)return {{},S(1,ch)};
        if((ch==L'#'&&!keys.empty())||keys.size()>=32||(digit&&(keys.empty()||(o.mode!=VNI&&keys[0]!=L'#')))){
            reset();pass=true;return {{},S(1,ch)};
        }
        S before=shown;keys+=ch;
        if(!ambiguous.empty()&&o.detectEnglish&&smart&&!dismissed&&!o.wordLanguages.count(low(keys))){
            static const Set pairs={L"this is",L"this file",L"this app",L"this computer",L"this page",L"this project",L"this test",
                L"is this",L"is it",L"has been",L"his name",L"as well",L"as soon",L"of the",L"of this"};
            S phrase=ambiguous+L" "+keys;
            if(pairs.count(low(phrase))&&!o.preserve.count(low(phrase))&&!o.automatic.count(low(phrase))){
                S previous=compose(ambiguous,o.mode,o.modern)+L" ";
                if(ends(context,previous)){
                    if(o.sentenceLanguage)sentence.commit(ambiguous,true);
                    context.clear();ambiguous.clear();english=true;shown=keys;edited={};
                    return {previous+before,phrase};
                }
            }
        }
        // Re-evaluate the full physical spelling on each edit. A match is
        // reversible when more letters complete a Vietnamese syllable.
        bool wasEnglish=english;
        english=matchesEnglish(o,lex);
        shown=english?keys:compose(keys,o.mode,o.modern);
        // Keep an extra suffix editable (test + est + three Backspaces).
        // Re-open Telex as soon as a Vietnamese syllable becomes possible.
        if(wasEnglish&&!english&&o.detectEnglish&&letter&&!plausible(shown)&&
           (shown==keys||low(encode(shown,o.mode))!=low(keys))&&
           !o.automatic.count(low(keys))&&!o.preferences.count(low(keys))&&!o.wordLanguages.count(low(keys))){
            english=true;shown=keys;
        }
        if(shown.find_first_of(L"0123456789")!=S::npos&&keys[0]!=L'#'){auto out=shown;reset();pass=true;return {before,out};}
        if(o.preserve.count(low(keys)))shown=keys;
        return {before,shown};
    }
};
} // sk
