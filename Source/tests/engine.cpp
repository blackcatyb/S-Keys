#include "../storage.hpp"
#include "../shortcuts.hpp"
#include "../session.hpp"
#include "../convert.hpp"
#include "../review.hpp"
#include <chrono>
#include <iostream>
using namespace sk;
int main(){
    int success=0,error=0;
    auto check=[&](bool ok,const S&msg){if(ok)++success;else{std::cerr<<"FAIL "<<utf8(msg)<<"\n";++error;}};
    auto eq=[&](S a,S b){check(a==b,a+L" != "+b);};
    Lexicon lex;lex.build(asset(20),asset(21),asset(22),asset(25),asset(26),asset(29),asset(32));
    check(lex.size()>6000,L"dictionary");
    check(split(asset(26),L'\n').size()==approvedCount,L"No duplicate auto pairs");
    check(split(asset(22),L'\n').size()==lex.replace.size(),L"No duplicate correction keys");
    auto contexts=split(asset(29),L'\n');
    check(contexts.size()==lex.contextCount()&&contexts.size()>=375,L"Bundled context count");
    for(auto&row:contexts){
        auto pair=split(row,L'=');
        if(pair.size()!=2){check(false,row);continue;}
        auto words=split(pair[1],L'|');
        auto hints=lex.suggest(Options{},pair[0]+L" ",L"",L"");
        bool ok=split(pair[0]).size()<=4&&words.size()==hints.size()&&words.size()<=3&&!words.empty();
        Set seen;
        for(size_t i=0;i<words.size()&&ok;++i)ok=words[i]==hints[i].to&&hints[i].from.empty()&&
            seen.insert(low(words[i])).second&&words[i].find(L' ')==S::npos;
        check(ok,L"Context: "+row);
    }
    for(auto &pair:Table{{L"Tieengs",L"Tiếng"},{L"Vieetj",L"Việt"},{L"ddaats",L"đất"},{L"hoaf",L"hòa"},{L"dduwowngf",L"đường"},{L"giaays",L"giấy"},{L"quyeefn",L"quyền"},{L"trieeur",L"triểu"},{L"thuawr",L"thửa"},{L"duwowng",L"dương"},{L"nghieeng",L"nghiêng"},{L"chinhS",L"chính"},{L"truowngf",L"trường"},{L"giufm",L"giùm"},{L"nguyeenx",L"nguyễn"}})
        eq(compose(pair.first,Telex),pair.second);
    eq(compose(L"hoaf",Telex,true),L"hoà");
    for(auto k:{L"w",L"[",L"]"})eq(compose(k,Simple),k);
    eq(compose(L"uw",Simple),L"ư");eq(compose(L"Tie6ng1",VNI),L"Tiếng");
    eq(compose(L"Vie6t5",VNI),L"Việt");eq(compose(L"d9a6t1",VNI),L"đất");eq(compose(L"1205",VNI),L"1205");
    // Check each edit against what precedes the caret, including the
    // immediate ư and the transition back to "we".
    {
        Options cfg;cfg.learning=true;
        auto enter=[&](S input,S expected,bool literal=false){
            Session state;S text;
            for(auto c:input){
                auto ch=state.type(c,cfg,lex);
                if(literal)check(ch.to==ch.from+c,L"Native append "+input);
                if(!ch.handle||!ends(text,ch.from)){check(false,L"Invalid replacement "+input);return;}
                text.resize(text.size()-ch.from.size());text+=ch.to;
            }
            eq(text,expected);
        };
        for(bool restore:{false,true}){
            cfg.restore=restore;
            for(auto mode:{Telex,Simple,VNI,Plain}){
                cfg.mode=mode;
                for(S word:{L"web",L"Web",L"WEB",L"wEb",L"website",L"WebSocket",L"windows",L"WIN",L"wifi",L"word",L"work",L"world",L"web123"})
                    enter(word+L" ",word+L" ",mode!=Telex);
                enter(L"web\b\beb ",L"web ");
                enter(L"web,web! Web? WEB.",L"web,web! Web? WEB.");
                enter(L"www.example.org web.example.com",L"www.example.org web.example.com");
                enter(L"abc@web.example.org",L"abc@web.example.org");
                enter(L"wweb ",mode==Telex?L"web ":L"wweb ");
            }
            cfg.mode=Telex;
            enter(L"w",L"ư");enter(L"W",L"Ư");enter(L"ww",L"w");enter(L"WW",L"W");
            enter(L"wngs dungj WNGS DUNGJ uwngs dungj",L"ứng dụng ỨNG DỤNG ứng dụng");
            enter(L"now test hello world Office Excel Chrome English",L"now test hello world Office Excel Chrome English");
            enter(L"test\btest\b\b\b now",L"test now");
            enter(L"hello is a test. NOW, tEsT!",L"hello is a test. NOW, tEsT!");
            enter(L"This is a test",L"This is a test");
            enter(L"this nghieemj",L"thí nghiệm");
            enter(L"this is a test wngs dungj",L"this is a test ứng dụng");
            enter(L"now nows n[ teest",L"now nớ nơ tết");
            enter(L"thawts now banhs test nois docs",L"thắt nơ bánh tét nói dóc");
            enter(L"please send me a car now",L"please send me a car now");
            enter(L"we need to go to a car",L"we need to go to a car");
            enter(L"xin chaof to go to a car",L"xin chào to go to a cả");
            enter(L"this is a red car and a blue box",L"this is a red car and a blue box");
            enter(L"we can meet in the room now",L"we can meet in the room now");
            enter(L"tooi ddang test software vaf vieets tieengs vieetj",L"tôi đang test software và viết tiếng việt");
            enter(L"tooi caanf guwri file cho banj please send me a car now thawts now",L"tôi cần gửi file cho bạn please send me a car now thắt nơ");
            enter(L"hello world camx own ",L"hello world cảm ơn ");
            enter(L"send me a car. car",L"send me a car. cả");
            enter(L"please send me a car xin chaof car",L"please send me a car xin chào cả");
            cfg.sentenceLanguage=false;
            enter(L"please send me a car thawts now",L"please send me a cả thắt now");
            cfg.sentenceLanguage=true;
            cfg.wordLanguages={{L"now",L"v"},{L"test",L"V"},{L"car",L"E"},{L"kefsoft",L"E"}};
            enter(L"hello now test CAR KefsOft",L"hello nơ tét CAR KefsOft");
            enter(L"test\bt",L"tét");
            enter(L"test\bts",L"tests");
            cfg.wordLanguages.clear();
            enter(L"web cos laf bans boor sung",L"web có là bán bổ sung");
            enter(L"now tieengs vieetj test wngs dungj",L"now tiếng việt test ứng dụng");
            enter(L"test@example.org C:\\news\\office www.example.org/path-name?q=test&k=uw",L"test@example.org C:\\news\\office www.example.org/path-name?q=test&k=uw");
            enter(L"cos_name cos@office.example.org tieengs.",L"cos_name cos@office.example.org tiếng.");
            enter(L"test boor xung \b",L"test bổ xung");
            cfg.detectEnglish=false;
            enter(L"now test w",L"nơ tét ư");
            cfg.detectEnglish=true;
            enter(L"wweb\b\beb ",L"web ");
            enter(L"wn\beb ",L"web ");
            enter(L"ww WW WwEB WWW ",L"w W WEB WWW ");
            enter(L"w W, uw UW ",L"ư Ư, ư Ư ");
            enter(L"web tieengs vieetj website nuowcs ",L"web tiếng việt website nước ");
            enter(L"tuwf web ddeens truwowngf",L"từ web đến trường");
            enter(L"web boor xung \b",L"web bổ xung");
            enter(L"web nghieeng ddawng kys",L"web nghiêng đăng ký");
            enter(L"web trowr veef web",L"web trở về web");
            enter(L"web dduwowngf nguwowif",L"web đường người");
            cfg.mode=VNI;
            enter(L"w ww now test u7ng1 dung5",L"w ww now test ứng dụng");
            enter(L"web tie6ng1 vie6t5 nu7o7c1",L"web tiếng việt nước");
            enter(L"web123 win10 wa1",L"web123 win10 wá");
        }
        for(auto &p:Table{{L"w",L"ư"},{L"W",L"Ư"},{L"ww",L"w"},{L"wwweb",L"wwweb"},
            {L"wweb",L"web"},{L"Wweb",L"Web"},{L"WWEB",L"WEB"},{L"wngs",L"ứng"},
            {L"wowcs",L"ước"},{L"wf",L"ừ"},{L"wx",L"ữ"},{L"aw",L"ă"},{L"ow",L"ơ"},
            {L"uow",L"ươ"},{L"uw",L"ư"},{L"UW",L"Ư"},{L"uww",L"uw"},{L"aww",L"aw"},
            {L"awz",L"a"},{L"owz",L"o"},{L"uwz",L"u"},{L"truowngz",L"truong"},
            {L"vectoW",L"vectơ"},{L"nitow",L"nitơ"},{L"luwowngg",L"lươngg"},{L"hoawcj",L"hoặc"},
            {L"ruwowuj",L"rượu"},{L"nguwowif",L"người"},{L"ddawng",L"đăng"},{L"UWNGS",L"ỨNG"}})
            eq(compose(p.first,Telex),p.second);
        for(S word:{L"web",L"www",L"wow",L"window",L"windowS",L"write",L"wifi",L"win",L"Wing",L"Windows",L"Word",
                    L"Power",L"browser",L"download",L"software",L"show",L"tower",L"webmaster",L"WordPress"})
            for(auto mode:{Telex,Simple,VNI,Plain})eq(compose(word,mode),word);
        cfg.mode=Telex;cfg.restore=false;cfg.preserve.insert(L"w");
        enter(L"w ",L"w ");
        cfg.preserve.clear();
        Session state;
        for(auto c:S(L"test"))state.type(c,cfg,lex);
        state.update(lex,cfg);
        check(state.english&&state.items.empty()&&state.correction(cfg,lex).from.empty(),L"English must not train or suggest");
        eq(state.restoreKeys(cfg).to,L"tét");
        cfg.detectEnglish=false;Options loaded;
        S data=optionsText(cfg);
        check(parseOptions(data,loaded)&&!loaded.detectEnglish,L"English preference persisted");
        data.erase(data.find(L"detectEnglish="),S(L"detectEnglish=0\r\n").size());
        check(parseOptions(data,loaded)&&loaded.detectEnglish,L"English enabled for upgrades");
        check(loaded.rememberLanguage&&loaded.sentenceLanguage,L"Language defaults");
        Options personal;personal.sentenceLanguage=false;personal.rememberLanguage=false;
        personal.wordLanguages={{L"now",L"v"},{L"car",L"e"},{L"other",L"E"},{L"test",L"V"}};
        check(parseOptions(optionsText(personal),loaded)&&loaded.wordLanguages==personal.wordLanguages&&
              !loaded.sentenceLanguage&&!loaded.rememberLanguage,L"Personal dictionary round trip");
        for(auto invalid:{L"x=V",L"my mail=E",L"www=V",L"xx=3",L"abc123=E",L"you=E\r\nYou=v",L"ow=E"}){
            check(!parseOptions(optionsText(Options{})+L"[WordLanguages]\r\n"+invalid,loaded),L"Reject bad language entry");
        }
        auto languageKey=[&](Options settings,S word){
            Session typing;
            for(auto c:word)typing.type(c,settings,lex);
            return typing.learnableLanguage(settings,lex);
        };
        eq(languageKey(Options{},L"now"),L"now");
        eq(languageKey(Options{},L"NOW"),L"");
        eq(languageKey(Options{},L"user@example.com"),L"");
        eq(languageKey(Options{},L"foo_bar"),L"");
        eq(languageKey(Options{},L"w"),L"");
        eq(languageKey(personal,L"now"),L"");
        personal.rememberLanguage=true;
        eq(languageKey(personal,L"test"),L"");
        eq(languageKey(personal,L"now"),L"now");
        personal.preserve.insert(L"now");
        eq(languageKey(personal,L"now"),L"");
        auto words=split(asset(32),L'\n');
        check(words.size()>110000&&words.size()==lex.english.size()&&!asset(33).empty(),L"English resources");
        check(std::is_sorted(words.begin(),words.end())&&std::adjacent_find(words.begin(),words.end())==words.end(),L"Sorted spellings");
        cfg.detectEnglish=true;
        for(const auto&word:words){
            state.reset();
            for(auto c:word)state.type(c,cfg,lex);
            check(state.english&&state.shown==word&&lex.english.contains(word)&&state.type(' ',cfg,lex).to==L" ",word);
        }
        Set vietnamese;
        for(auto&row:split(asset(20),L'\n'))for(auto&w:split(row))vietnamese.insert(w);
        for(auto&word:vietnamese){
            auto raw=encode(word,Telex);
            if(word==raw||word!=compose(raw,Telex))continue;
            state.reset();
            for(auto c:raw)state.type(c,cfg,lex);
            if(raw==L"now"||raw==L"how"||raw==L"docs"){
                eq(state.shown,raw);eq(state.restoreKeys(cfg).to,word);
            }else eq(state.shown,word);
        }
    }
    Options o;
    auto expect=[&](S ctx,S keys,S shown,S target,Method m=Telex){
        o.mode=m;auto items=lex.suggest(o,ctx,keys,shown);
        check(!items.empty()&&items.front().to==target,ctx+keys+L"=>"+(items.empty()?L"(empty)":items.front().to)+L", expected: "+target);
    };
    expect(L"trí ",L"yueej",compose(L"yueej",Telex),L"tuệ");
    expect(L"trí ",L"yue65",compose(L"yue65",VNI),L"tuệ",VNI);
    expect(L"hồ ",L"swo",compose(L"swo",Telex),L"sơ");
    for(auto s:{L"tuej",L"tuueej"})expect(L"trí ",s,compose(s,Telex),L"tuệ");
    expect(L"bổ ",L"xung",L"xung",L"sung");expect(L"chia ",L"sex",L"sẽ",L"sẻ");
    expect(L"thửa ",L"ddats",L"đát",L"đất");o.accent=true;
    expect(L"ho ",L"so",L"so",L"hồ sơ",Plain);
    o.accent=false;expect(L"ho so dia ",L"chinh",L"chinh",L"hồ sơ địa chính",Plain);
    o.predict=true;expect(L"quyền sử dụng ",L"",L"",L"đất");
    expect(L"xin chào ",L"",L"",L"bạn");
    expect(L"giấy chứng nhận quyền ",L"",L"",L"sử");
    expect(L"tôi bổ sung hồ ",L"",L"",L"sơ");
    expect(L"gõ tiếng ",L"",L"",L"Việt");
    o.predict=false;check(lex.suggest(o,L"xin ",L"",L"").empty(),L"prediction off");
    Options saved;check(parseOptions(optionsText(o),saved)&&!saved.predict,L"keep disabled prediction");
    S prior=optionsText(o);prior.erase(prior.find(L"contextPrediction="),S(L"contextPrediction=1\r\n").size());
    check(parseOptions(prior,saved)&&saved.predict,L"upgrade from classic prediction");
    o=Options{};
    check(lex.suggest(o,L"tài123 xin ",L"",L"").empty(),L"private context");
    check(lex.suggest(o,L"XXX xin ",L"",L"").empty(),L"uppercase context");
    o.preserve.insert(L"xin");check(lex.suggest(o,L"xin ",L"",L"").empty(),L"protected word");
    o.preserve.clear();
    check(lex.suggest(o,L"xung ",L"quanh",L"quanh").empty(),L"valid context");
    check(lex.suggest(o,L"thửa ",L"ddaats",L"đất").empty(),L"valid land term");
    eq(compose(L"nhieeuf",Telex),L"nhiều");eq(compose(L"baafng",Telex),L"bầng");
    eq(compose(L"huowngs",Telex),L"hướng");eq(compose(L"tieejn",Telex),L"tiện");
    eq(compose(L"nhuwngx",Telex),L"những");eq(compose(L"DDaats",Telex),L"Đất");
    for(auto t:{L"UBND",L"VN-2000",L"125,50",L"QĐ-UBND",L"12/3"})check(lex.suggest(o,L"",t,t).empty(),t);
    check(twoEdits(L"tueej",L"yuueej")==2,L"double typo");
    expect(L"trí ",L"yuueej",compose(L"yuueej",Telex),L"tuệ");
    expect(L"trích ",L"lutj",L"lụt",L"lục");
    expect(L"đấtt ",L"ddai",L"đai",L"đất đai");
    expect(L"đất nông ",L"ngieepj",L"ngiệp",L"nghiệp");
    check(lex.suggest(o,L"địa ",L"chinhs",L"chính").empty(),L"correct land term");
    check(lex.suggest(o,L"quyền sử dụng ",L"ddaats",L"đất").empty(),L"valid context");
    check(lex.suggest(o,L"đăng ",L"ky",L"KÝ").empty(),L"upper case");
    check(lex.replace.size()>=139,L"curated corrections");
    Options history;Pick sample{L"xung",L"sung",0};
    lex.learn(history,sample);check(history.counts.empty(),L"opt in");
    history.learning=true;lex.learn(history,sample);
    check(history.counts.at(L"~s/x")==1&&history.counts.at(L"sung")==1&&!history.counts.count(L"xung"),L"aggregate only");
    auto initial=lex.suggest(o,L"bổ ",L"xung",L"xung"),learned=lex.suggest(history,L"bổ ",L"xung",L"xung");
    check(!learned.empty()&&!initial.empty()&&learned[0].score>initial[0].score,L"learned boost");
    lex.learn(history,sample,-1);check(history.counts.empty(),L"remove choice");
    history.preserve.insert(L"sung");lex.learn(history,sample);check(history.counts.empty(),L"protected choice");
    history.preserve.clear();history.ignore.insert(L"xung=sung");
    auto skipped=lex.suggest(history,L"bổ ",L"xung",L"xung");
    check(std::none_of(skipped.begin(),skipped.end(),[](Pick p){return p.to==L"sung";}),L"honor ignore list");
    Findings hits;
    scanText(L"Xin bổ xung hồ sơ. Chia sẽ thông tin. 123/QĐ-UBND. https://a.vn/bổ xung",0,hits,lex,o);
    check(hits.size()==2&&hits[0].offset==4&&hits[0].to==L"bổ sung"&&hits[1].to==L"Chia sẻ",L"Word scan");
    hits.clear();history.preserve.insert(L"chia sẽ");
    scanText(L"bổ xung, chia sẽ. BỔ XUNG. bổ xung123",0,hits,lex,history);
    check(hits.empty(),L"review exclusions");
    history.preferences[L"văn bảnn"]=L"văn bản";
    scanText(L"Văn bảnn",2,hits,lex,history);check(hits.size()==1&&hits[0].to==L"Văn bản",L"personal review");
    S legacy=optionsText(o);legacy.erase(legacy.find(L"dark="),legacy.find(L"[Macros]")-legacy.find(L"dark="));
    Options old;check(parseOptions(legacy,old)&&!old.dark&&old.excel&&!old.cad,L"read v1.0.0");
    check(!old.unicodeClipboard&&!Options{}.unicodeClipboard,L"clipboard disabled by default and for legacy config");
    check(old.microClipboard&&old.pasteUnicode(true,false)&&!old.pasteUnicode(false,true),L"legacy automatic MicroStation only");
    {
        MethodMemory book;Options prefs,read;
        S wp=methodKey(L"ustation.exe",L"v8i"),find=methodKey(L"ustation.exe",L"edit");
        S other=methodKey(L"bản đồ.exe",L"edit");
        check(old.rememberInput&&old.inputMethods.empty(),L"Legacy settings enable automatic discovery");
        check(!wp.empty()&&wp!=find&&find!=other,L"Distinct application and control keys");
        check(!book.observe(prefs,wp,L"uia",true)&&prefs.inputMethods.empty(),L"One observation is insufficient");
        check(!book.observe(prefs,wp,L"uia",false)&&!book.observe(prefs,wp,L"uia",true),L"Failure clears vote");
        check(book.observe(prefs,wp,L"uia",true)&&book.preferWindows(prefs),L"Remember two verified deliveries");
        check(book.preferred(prefs,find).empty()&&book.preferred(prefs,other).empty(),L"Selection stays scoped");
        check(!book.observe(prefs,find,L"uia",true)&&!book.observe(prefs,other,L"html",true),L"Reject wrong bridge");
        book.observe(prefs,find,L"native",true);book.observe(prefs,find,L"native",true);
        book.observe(prefs,other,L"keys",true);book.observe(prefs,other,L"keys",true);
        check(parseOptions(optionsText(prefs),read)&&read.inputMethods==prefs.inputMethods,L"Input methods round trip");
        check(MethodMemory{}.preferWindows(read),L"Restart remembers last good editor");
        prefs.rememberInput=false;
        check(!book.preferWindows(prefs)&&!book.observe(prefs,wp,L"html",true),L"Pause discovery and use");
        prefs.microAutomation=true;check(book.preferWindows(prefs),L"Manual method overrides paused discovery");
        prefs.microAutomation=false;prefs.rememberInput=true;prefs.unicodeClipboard=true;
        check(!book.preferWindows(prefs),L"Explicit global clipboard overrides learned preference");
        prefs.unicodeClipboard=false;book.observe(prefs,wp,L"uia",false);book.observe(prefs,wp,L"uia",false);
        check(!book.preferWindows(prefs)&&prefs.inputMethods[wp]==L"uia",L"Route away temporarily without saving failures");
        book.observe(prefs,wp,L"html",true);
        check(!book.preferWindows(prefs),L"Keep validating alternative until second success");
        check(book.observe(prefs,wp,L"html",true)&&prefs.inputMethods[wp]==L"html",L"Verified alternative replaces stale preference");
        for(const auto&bad:{L"ustation.exe|v8i=invalid",L"cmd.exe|v8i=uia",L"c:\\app.exe|edit=native",L"app.exe|other=keys"})
            check(!parseOptions(optionsText(Options{})+L"[InputMethods]\r\n"+bad+L"\r\n",read),L"Invalid route rejected");
    }
    Options clipOpts;clipOpts.unicodeClipboard=true;
    Options round;check(parseOptions(optionsText(clipOpts),round)&&round.unicodeClipboard,L"clipboard persisted");
    check(!old.microAutomation&&!Options{}.microAutomation,L"Legacy V8i provider stays automatic");
    clipOpts.microAutomation=true;
    check(parseOptions(optionsText(clipOpts),round)&&round.microAutomation&&round.microClipboard,L"V8i direct preference independent of clipboard");
    clipOpts.microClipboard=false;
    check(parseOptions(optionsText(clipOpts),round)&&!round.microClipboard&&round.pasteUnicode(true,false),L"global clipboard still applies");
    clipOpts.unicodeClipboard=false;
    check(parseOptions(optionsText(clipOpts),round)&&!round.microClipboard&&!round.pasteUnicode(true,false),L"both clipboard preferences off");
    for(bool global:{true,false})for(bool cad:{true,false}){
        Options settings;settings.unicodeClipboard=global;settings.microClipboard=cad;
        check(settings.pasteUnicode(true,false)==(global||cad)&&!settings.pasteUnicode(false,false)&&
            settings.pasteUnicode(false,true)==global&&settings.unicodeClipboard==global,L"no clipboard setting leaks on app switch");
    }
    clipOpts.unicodeClipboard=true;
    S invalid=optionsText(clipOpts);
    invalid.replace(invalid.find(L"unicodeClipboard=1"),18,L"unicodeClipboard=9");
    check(!parseOptions(invalid,round),L"invalid clipboard flag");
    o.dark=o.cad=true;o.excel=false;
    LanguageSwitch hot;
    for(auto pair:{std::pair<int,int>{VK_LCONTROL,VK_RSHIFT},{VK_LSHIFT,VK_RCONTROL}}){
        hot.feed(0,pair.first,true);hot.feed(0,pair.second,true);
        check(hot.feed(0,pair.second,false)==LanguageSwitch::Toggle,L"Ctrl Shift order");
        check(hot.feed(0,pair.first,false)==LanguageSwitch::Pass,L"No duplicate");
    }
    hot.feed(0,VK_LCONTROL,true);hot.feed(0,VK_LSHIFT,true);hot.feed(0,'S',true);
    check(hot.feed(0,VK_LSHIFT,false)==LanguageSwitch::Pass,L"Ctrl Shift S");
    hot.clear();hot.feed(1,VK_LMENU,true);
    check(hot.feed(1,'Z',true)==LanguageSwitch::ToggleConsume&&hot.feed(1,'Z',true)==LanguageSwitch::Consume,L"Alt Z repeat");
    Options learn;learn.learning=true;
    S lesson;
    for(int i=1;i<=3;i++){
        lesson=lex.train(learn,L"",{L"nghiệpp",L"nghiệp",100});
        eq(lex.learned(learn,L"nghiệpp"),i<3?L"":L"nghiệp");
    }
    Session autoLearn;autoLearn.shown=L"nghiệpp";eq(autoLearn.type(' ',learn,lex).to,L"nghiệp ");
    Options readback;check(parseOptions(optionsText(learn),readback),L"learned persistence");
    eq(lex.learned(readback,L"nghiệpp"),L"nghiệp");
    Options changed=learn;
    changed.counts[L"~dấu"]=23;
    check(!lex.revise(changed,L"~dấu",L"",L"",true),L"Cannot remove stats with pair editor");
    check(!lex.revise(changed,lesson,L"~",L"123"),L"Reject invalid pair");
    check(!lex.revise(changed,lesson,L"nghiệpp",L"trời"),L"Reject unrelated target");
    check(!lex.revise(changed,lesson,L"nghiệpp",L"nghieppp"),L"Reject unknown target");
    check(lex.revise(changed,lesson,L"NGHIỆPPP",L"nghiệp"),L"Edit learned pair");
    eq(lex.learned(changed,L"nghiệppp"),L"nghiệp");eq(lex.learned(changed,L"nghiệpp"),L"");
    Options paused=changed;paused.paused.insert(L"@nghiệppp>nghiệp");
    check(parseOptions(optionsText(paused),readback)&&readback.paused==paused.paused,L"Paused set survives reload");
    eq(lex.learned(readback,L"nghiệppp"),L"");
    auto beforePause=readback.counts;
    check(lex.train(readback,L"",{L"nghiệppp",L"nghiệp",89}).empty()&&readback.counts==beforePause,L"Skip training paused pair");
    check(lex.revise(readback,L"@nghiệppp>nghiệp",L"nghiệpp",L"nghiệp")&&readback.paused.count(lesson),L"Keep pause on rename");
    check(lex.revise(readback,lesson,L"",L"",true)&&readback.paused.empty(),L"Remove pause on delete");
    check(!parseOptions(optionsText(changed)+L"[Paused]\r\n@invalid>entry\r\n",readback),L"Reject orphan paused entry");
    changed.counts[lesson]=2;
    check(!lex.revise(changed,lesson,L"nghiệppp",L"nghiệp"),L"Do not merge pairs");
    check(parseOptions(optionsText(changed),readback)&&readback.counts==changed.counts,L"Edited pair persistence");
    check(lex.revise(changed,lesson,L"",L"",true)&&!changed.counts.count(lesson),L"Delete single pair");
    check(changed.counts.at(L"~dấu")==23&&lex.learned(changed,L"nghiệppp")==L"nghiệp",L"Other counts remain");
    check(parseOptions(optionsText(changed),readback)&&readback.counts==changed.counts,L"Deleted pair persistence");
    lex.untrain(learn,lesson,true);eq(lex.learned(learn,L"nghiệpp"),L"");
    check(lex.train(learn,L"",{L"ABC123",L"đất",0}).empty(),L"private token");
    check(lex.train(learn,L"",{L"xung",L"sung",0}).empty(),L"known needs context");
    Session s;
    auto type=[&](S str){for(auto c:str){s.type(c,o,lex);s.update(lex,o);}};
    o.mode=VNI;type(L"tie6ng1 vie6t5 bo63 xung ");
    check(s.automatic&&s.undoReady&&!s.items.empty()&&s.items[0].to==L"hồ",L"VNI fix and predict");
    auto undoVni=s.type(8,o,lex);
    eq(undoVni.from,L"bổ sung ");eq(undoVni.to,L"bổ xung");check(!s.undoReady,L"one undo only");
    o=Options{};s.reset();type(L"Xin ");auto first=s.select(0,lex,o);
    eq(first.from,L"");eq(first.to,L"chào ");eq(s.context,L"Xin chào ");s.update(lex,o);
    eq(s.select(0,lex,o).to,L"bạn ");check(o.counts.empty(),L"prediction learning disabled");
    eq(s.erase(Telex).from,L"bạn ");eq(s.context,L"Xin chào ");type(L"banj");eq(s.shown,L"bạn");
    s.reset();type(L"xin ");s.dismiss();s.update(lex,o);check(s.items.empty(),L"dismiss next");
    s.reset();type(L"xin. ");check(s.items.empty(),L"sentence boundary");
    s.reset();type(L"xin  ");check(s.items.empty(),L"second space");
    s.reset();type(L"xin a\b");check(s.items.empty(),L"no stale prediction after deleting a letter");
    s.reset();type(L"giaays ");
    for(auto word:{L"chứng ",L"nhận ",L"quyền ",L"sử ",L"dụng ",L"đất "}){
        eq(s.select(0,lex,o).to,word);s.update(lex,o);
    }
    eq(s.context,L"quyền sử dụng đất ");eq(s.erase(Telex).from,L"đất ");eq(s.context,L"nhận quyền sử dụng ");
    s.reset();type(L"xin ");type(L"thuwr");eq(s.shown,L"thử");eq(s.context,L"xin ");
    Options rank;rank.learning=true;
    for(int i=0;i<2;++i)lex.rememberPrediction(rank,L"nội dung xin chào ",L"anh");
    check(rank.counts.size()==1&&rank.counts.count(L"^xin chào>anh"),L"Only curated context");
    auto ranked=lex.suggest(rank,L"xin chào ",L"",L"");
    check(!ranked.empty()&&ranked.front().to==L"anh",L"confirmed next-word preference");
    check(lex.rememberPrediction(rank,L"private123 ",L"khác").empty(),L"reject free text");
    check(parseOptions(optionsText(rank),saved)&&rank.counts==saved.counts,L"prediction persistence");
    s.reset();type(L"boor xung");auto pick=s.select(0,lex,o);eq(pick.from,L"xung");eq(pick.to,L"sung");eq(s.undo().to,L"xung");
    s.reset();o.autoFix=false;type(L"boor xung ");eq(s.select(0,lex,o).to,L"sung ");
    s.reset();type(L"boor xung");s.dismiss();type(L" ");check(s.items.empty(),L"Esc");
    o.autoFix=true;
    s.reset();type(L"boor xung");auto fixed=s.type(L' ',o,lex);
    eq(fixed.from,L"bổ xung");eq(fixed.to,L"bổ sung ");eq(s.context,L"bổ sung ");
    eq(s.erase(Telex).to,L"bổ xung");
    s.reset();type(L"tris yueej");eq(s.type(L' ',o,lex).to,L"trí tuệ ");eq(s.undo().to,L"trí yuệ");
    s.reset();type(L"tris yuueej");eq(s.type(L' ',o,lex).to,L"trí tuệ ");
    s.reset();type(L"Xin Boor xung");eq(s.type(L' ',o,lex).to,L"Bổ sung ");eq(s.context,L"Xin Bổ sung ");
    s.reset();type(L"boor xung");s.dismiss();eq(s.type(L' ',o,lex).to,L" ");
    s.reset();type(L"boor xung");eq(s.type(L' ',o,lex,false).to,L" ");
    o.ignore.insert(L"xung=sung");s.reset();type(L"boor xung");eq(s.type(L' ',o,lex).to,L" ");o.ignore.clear();
    o.preserve.insert(L"bổ xung");s.reset();type(L"boor xung");eq(s.type(L' ',o,lex).to,L" ");o.preserve.clear();
    s.reset();type(L"boor sung");eq(s.type(L' ',o,lex).to,L" ");
    s.reset();type(L"boor Xung");eq(s.type(L' ',o,lex).to,L" ");
    s.reset();type(L"xung quanh");eq(s.type(L' ',o,lex).to,L" ");
    check(lex.autoPairs.size()==approvedCount,L"approved list");
    for(auto& phrase:lex.autoPairs){
        check(!lex.autoPairs.count(lex.replace.at(phrase)),L"Automatic correction must not cascade");
        s.reset();s.shown=last(phrase);s.context=phrase.substr(0,phrase.size()-s.shown.size());
        eq(s.type(L' ',o,lex).to,lex.replace.at(phrase)+L" ");
    }
    for(auto& pair:lex.replace)if(!lex.autoPairs.count(pair.first)){
        s.reset();s.shown=last(pair.first);s.context=pair.first.substr(0,pair.first.size()-s.shown.size());
        // A shorter approved suffix may still match the end of a longer phrase.
        auto corrected=s.type(L' ',o,lex);
        if(corrected.to!=L" ")check(lex.autoPairs.count(corrected.from)&&ends(pair.first,corrected.from)&&corrected.to==lex.replace.at(corrected.from)+L" ",L"approved suffix");
        else eq(corrected.from,L"");
    }
    s.reset();type(L"aas");eq(s.erase(Telex).to,L"");
    s.reset();o.macros=true;o.macrosMap[L"#gcn"]=L"Giấy chứng nhận";type(L"#gcn");eq(s.type(L' ',o,lex).to,L"Giấy chứng nhận ");
    s.reset();o.autoFix=true;o.automatic[L"vbnn"]=L"văn bản";type(L"vbnn");eq(s.type(L' ',o,lex).to,L"văn bản ");eq(s.erase(Telex).to,L"vbnn");
    o.preserve.insert(L"lý");o.ignore.insert(L"đã=đá");o.preferences[L"ho so"]=L"hồ sơ";o.counts[L"đất"]=7;
    Options b;check(parseOptions(optionsText(o),b),L"parse");eq(optionsText(o),optionsText(b));
    check(!parseOptions(L"invalid",b),L"reject");
    check(!allowedPath(L"C:\\Users\\Test\\AppData\\Local\\S-Keys"),L"path");
    Converter convert;int warn=0;
    for(auto family:{L".VnTime",L".VnTimeH",L"   .vnArial  ",L"@.VNCOURier NEW",L"'.VnArial', Arial"})
        check(encodingFor(family)==Encoding::ABC,L"TCVN3 family");
    for(auto family:{L"VNI-Times",L" vni-helve ",L"VNI-01",L"\"VNI-Book\", serif"})
        check(encodingFor(family)==Encoding::Vni,L"VNI Windows family");
    for(auto family:{L"Arial",L"Tahoma",L"Times New Roman",L"",L"VNI",L"VN Arial",L"VNI-",L".vn",
                     L"My VNI-Times",L"Arial, VNI-Times",L".vn-x",L"VNTime",L"VNI-\nfoo"})
        check(encodingFor(family)==Encoding::Unicode,L"safe default");
    check(old.outputMode==0,L"automatic for older settings");
    for(int n=0;n<4;n++){
        Options cfg,loaded;cfg.outputMode=n;
        check(parseOptions(optionsText(cfg),loaded)&&loaded.outputMode==n,L"output mode saved");
        if(n)check(encodingFor(L"VNI-Times",n)==Encoding(n-1)&&encodingFor(L".VnArial",n)==Encoding(n-1),L"manual priority");
    }
    Options invalidMode;invalidMode.outputMode=4;
    check(!parseOptions(optionsText(invalidMode),old),L"reject bad output mode");
    eq(convert.output(L"bổ sung hồ sơ địa chính",Encoding::ABC),L"bæ sung hå s¬ ®Þa chÝnh");
    eq(convert.output(L"bổ sung hồ sơ địa chính",Encoding::Vni),L"boå sung hoà sô ñòa chính");
    eq(convert.output(L"tiếng Việt",Encoding::Vni),L"tieáng Vieät");
    eq(convert.output(L"đất",Encoding::ABC),L"®Êt");
    eq(convert.output(L"đất",Encoding::Vni),L"ñaát");
    eq(convert.output(L"đất",Encoding::Unicode),L"đất");
    for(int m:{1,2}){
        S word=lo+L"đĐ";if(m==2)word+=up;
        for(auto c:word){S in(1,c);auto out=convert.convert(in,0,m,warn);eq(convert.convert(out,m,0,warn),in);}
        S txt=L"bộ gõ tiếng việt";eq(convert.convert(convert.convert(txt,0,m,warn),m,0,warn),txt);
    }
    using clock=std::chrono::steady_clock;
    std::vector<double> times,typing;
    for(int j=0;j<10000;j++){
        S key=j%3==0?L"yueej":j%3==1?L"ddaats":L"nghieeng";
        auto t=clock::now();auto display=compose(key,Telex);auto start=clock::now();
        auto result=lex.suggest(o,j%3?L"thửa ":L"trí ",key,display);
        auto end=clock::now();
        times.push_back(std::chrono::duration<double,std::micro>(end-start).count());
        typing.push_back(std::chrono::duration<double,std::micro>(start-t).count());
    }
    std::sort(times.begin(),times.end());std::sort(typing.begin(),typing.end());
    std::cout<<success<<" passed, "<<error<<" failed. Vocabulary "<<lex.size()<<"; p95 engine (us) "<<typing[9500]<<", suggestion "<<times[9500]<<std::endl;
    return error?1:0;
}


