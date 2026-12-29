#include "../storage.hpp"
#include "../session.hpp"
#include <iostream>
#include <algorithm>
using namespace sk;
// Read the final PE strictly as data, without starting the keyboard or registering TSF.
static bool packaged(const char* path){
    HMODULE image=LoadLibraryExA(path,nullptr,LOAD_LIBRARY_AS_DATAFILE|LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if(!image)return false;
    const std::pair<int,const char*> assets[]={
        {20,"Include/vocabulary.txt"},{21,"Include/phrases.txt"},{22,"Include/corrections.txt"},
        {23,"Include/NOTICE.txt"},{25,"Include/administration.txt"},{26,"Include/autocorrect.txt"},
        {27,"tmp/build/SKeysTSF64.dll"},{28,"tmp/build/SKeysTSF32.dll"},{29,"Include/context.txt"},
        {30,"Source/Icon/navigation-1.8.1.png"},{31,"Source/Icon/navigation-1.8.2.png"},
        {32,"Include/english.txt"},{33,"Include/CMUdict-LICENSE.txt"},
        {34,"Include/whats-new.txt"},{35,"tmp/build/rollback.txt"},{36,"Include/update-history.txt"}
    };
    bool ok=true;
    for(auto [id,source]:assets){
        auto entry=FindResourceW(image,MAKEINTRESOURCEW(id),RT_RCDATA);
        auto data=entry?LoadResource(image,entry):nullptr;
        auto bytes=data?static_cast<const char*>(LockResource(data)):nullptr;
        std::ifstream file(source,std::ios::binary);
        std::string expected((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
        if(!bytes||expected.empty()||SizeofResource(image,entry)!=expected.size()||
           !std::equal(expected.begin(),expected.end(),bytes)){
            std::cerr<<"Bundled resource mismatch: "<<source<<"\n";ok=false;
        }
    }
    FreeLibrary(image);
    if(ok)std::cout<<"Verified all "<<std::size(assets)<<" resources against the files in this build.\n";
    return ok;
}
int main(int argc,char**argv){
    if(argc==2&&!packaged(argv[1]))return 8;
    Lexicon lex;lex.build(asset(20),asset(21),asset(22),asset(25),asset(26),asset(29),asset(32));
    if(lex.autoPairs.size()!=approvedCount)return 2;
    Options opt;Session session;
    std::ofstream out("tmp/build/roundtrip.tsv",std::ios::binary);
    List all(lex.autoPairs.begin(),lex.autoPairs.end());std::sort(all.begin(),all.end());
    int errors=0;
    for(auto& source:all){
        session.reset();session.shown=last(source);
        session.context=source.substr(0,source.size()-session.shown.size());
        auto change=session.type(L' ',opt,lex);
        auto restore=session.type(L'\b',opt,lex);
        if(change.from!=source||change.to!=lex.replace.at(source)+L" "||restore.from!=change.to||restore.to!=source)return 3;
        // Verify the key sequences separately from the precomposed range test above.
        for(auto method:{VNI,Telex}){
            session.reset();opt.mode=method;S text;
            auto apply=[&](wchar_t c){
                auto change=session.type(c,opt,lex);
                if(!change.handle||!ends(text,change.from))return false;
                text.resize(text.size()-change.from.size());text+=change.to;return true;
            };
            for(auto&word:split(source)){
                if(!text.empty()&&!apply(' '))return 5;
                // A repeated Telex a must escape the circumflex.
                S keys=(method==Telex&&word==L"tảa")?L"taaar":encode(word,method);
                for(auto c:keys)if(!apply(c))return 6;
            }
            if(text!=source||!apply(' ')||!session.automatic||text!=change.to||!apply(8)||text!=source||session.undoReady){
                if(errors++<25)std::cerr<<"Mismatch "<<(method==VNI?"VNI ":"Telex ")<<utf8(source)<<" => "<<utf8(text)<<"\n";
            }
        }
        out<<utf8(source)<<"\t"<<utf8(change.to)<<"\t"<<utf8(restore.to)<<"\n";
    }
    std::cout<<all.size()<<" ranges, "<<all.size()*2<<" typed tests (Telex/VNI, Space and Backspace), "<<errors<<" failed.\n";
    return errors?7:out?0:4;
}
