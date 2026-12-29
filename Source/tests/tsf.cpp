#include "../TSF/service.cpp"
#include "tsf-store.hpp"
#include <iostream>
using namespace sk;
using namespace sk::tsf;
static int test(HMODULE lib){
    auto factoryFn=reinterpret_cast<decltype(&DllGetClassObject)>(GetProcAddress(lib,"DllGetClassObject"));
    if(!factoryFn||!GetProcAddress(lib,"DllRegisterServer")||!GetProcAddress(lib,"DllUnregisterServer"))return 1;
    Local<IClassFactory> factory;Local<ITfTextInputProcessor> tip;Local<ITfKeyEventSink> sink;
    Local<ITfThreadMgr> mgr;TfClientId id{};
#define REQUIRE(x) do{auto hr_=(x);if(FAILED(hr_)){std::cout<<#x<<" failed "<<std::hex<<hr_<<std::endl;return __LINE__;}}while(false)
    REQUIRE(factoryFn(service,IID_PPV_ARGS(&factory.p)));
    REQUIRE(factory->CreateInstance(nullptr,IID_PPV_ARGS(&tip.p)));
    REQUIRE(tip->QueryInterface(IID_PPV_ARGS(&sink.p)));
    REQUIRE(CoCreateInstance(CLSID_TF_ThreadMgr,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&mgr.p)));
    REQUIRE(mgr->Activate(&id));
    Local<ITfClientId> ids;TfClientId serviceId=0;
    REQUIRE(mgr->QueryInterface(IID_PPV_ARGS(&ids.p)));
    REQUIRE(ids->GetClientId(service,&serviceId));
    std::cout<<"app id="<<id<<" TIP id="<<serviceId<<std::endl;
    auto activation=tip->Activate(mgr.p,serviceId);
    std::cout<<"DLL factory and key sink OK, unregistered activation="<<std::hex<<activation<<std::endl;
    if(activation!=E_INVALIDARG)REQUIRE(activation);
    if(SUCCEEDED(activation))REQUIRE(tip->Deactivate());
    Local<ITfDocumentMgr> dm;Local<ITfContext> ctx;Local<StoreACP> store;store.p=new StoreACP;
    TfEditCookie ec{};
    REQUIRE(mgr->CreateDocumentMgr(&dm.p));
    REQUIRE(dm->CreateContext(id,0,store.p,&ctx.p,&ec));
    REQUIRE(dm->Push(ctx.p));
    Lexicon lex;lex.build(L"",L"",resource(22),L"",resource(26),L"",resource(32));
    if(lex.autoPairs.size()!=approvedCount||lex.english.size()<110000||resource(33).empty())return 12;
    auto run=[&](S text,S before,wchar_t c,S expected,bool consumed,unsigned opts){
        LONG previousEnd=(LONG)store->value.size();
        store->value=text;store->a=store->b=(LONG)text.size();
        if(store->sink){
            TS_TEXTCHANGE delta{0,previousEnd,store->b};
            store->sink->OnTextChange(0,&delta);
            store->sink->OnSelectionChange();
        }
        Session state;Options o;o.mode=Method(opts&3);
        for(auto k:before)state.type(k,o,lex);
        Local<Edit> edit;edit.p=new Edit(ctx.p,opts,c,state,lex);
        HRESULT result=E_FAIL;
        auto hr=ctx->RequestEditSession(serviceId,edit.p,TF_ES_SYNC|TF_ES_READWRITE,&result);
        bool ok=SUCCEEDED(hr)&&edit->consumed==consumed&&store->value==expected;
        std::cout<<(ok?"OK ":"FAIL ")<<utf8(store->value)<<" hr="<<std::hex<<hr<<" session="<<result<<" changed="<<edit->consumed<<std::endl;
        return ok;
    };
    bool ok=run(L"tie",L"tie",'e',L"tiê",true,Enabled);
    ok&=run(L"tiêng",L"tieeng",'s',L"tiếng",true,Enabled);
    ok&=run(L"bổ xung",L"boor xung",' ',L"bổ sung ",true,Enabled|Correct);
    ok&=run(L"bổ sung ",L"boor xung ",8,L"bổ xung",true,Enabled|Correct);
    ok&=run(L"bổ xung",L"bo63 xung",' ',L"bổ sung ",true,Enabled|Correct|VNI);
    ok&=run(L"bổ sung ",L"bo63 xung ",8,L"bổ xung",true,Enabled|Correct|VNI);
    ok&=run(L"sử lý",L"su73 ly1",' ',L"xử lý ",true,Enabled|Correct|VNI);
    ok&=run(L"nội dung khác",L"boor xung",' ',L"nội dung khác",false,Enabled|Correct);
    ok&=run(L"tie",L"tie",'e',L"tie",false,Enabled|NeedScope);
    // Run the full key sequence in a real TSF context without registering
    // a keyboard or synthesizing input outside this in-memory text store.
    Processor keys;keys.tid=serviceId;keys.lex=lex;
    auto sequence=[&](S input,S expected,unsigned flags){
        auto notify=[&](LONG first,LONG end){
            TS_TEXTCHANGE change{first,end,(LONG)store->value.size()};
            store->a=store->b=change.acpNewEnd;
            if(store->sink){
                store->sink->OnTextChange(0,&change);
                store->sink->OnSelectionChange();
            }
        };
        keys.reset();LONG old=(LONG)store->value.size();store->value.clear();notify(0,old);
        for(auto ch:input){
            BOOL eaten=FALSE;
            if(FAILED(keys.process(ctx.p,flags,ch,&eaten)))return false;
            if(!eaten){
                if(ch==8&&!store->value.empty())store->value.pop_back();
                else store->value+=ch;
                notify(std::min(store->b,(LONG)store->value.size()),store->b);
            }
        }
        std::cout<<"processor "<<utf8(store->value)<<" disabled="<<disabled(ctx.p)<<std::endl;
        return store->value==expected;
    };
    ok&=sequence(L"tieengs vieetj",L"tiếng việt",Enabled);
    ok&=sequence(L"w",L"ư",Enabled);
    ok&=sequence(L"ww",L"w",Enabled);
    ok&=sequence(L"wngs dungj now test office excel",L"ứng dụng now test office excel",Enabled|Correct);
    ok&=sequence(L"now test w",L"nơ tét ư",Enabled|NoEnglish);
    ok&=sequence(L"cos_name test@example.org",L"cos_name test@example.org",Enabled);
    ok&=sequence(L"this is a test",L"this is a test",Enabled|Correct);
    ok&=sequence(L"please send me a car now thawts now banhs test",L"please send me a car now thắt nơ bánh tét",Enabled);
    ok&=sequence(L"please send me a car thawts now",L"please send me a cả thắt now",Enabled|NoSentence);
    ok&=sequence(L"web wweb Web WEB www website windows",L"web web Web WEB www website windows",Enabled|Correct);
    ok&=sequence(L"web\b\beb tieengs vieetj",L"web tiếng việt",Enabled);
    ok&=sequence(L"w ww uw aw ow uow wngs wowcs",L"ư w ư ă ơ ươ ứng ước",Enabled);
    ok&=sequence(L"web website word wweb",L"web website word wweb",Enabled|Simple);
    ok&=sequence(L"web123 tie6ng1 vie6t5",L"web123 tiếng việt",Enabled|VNI);
    ok&=sequence(L"web wweb Windows word aw uw test",L"web wweb Windows word aw uw test",0);
    ok&=sequence(L"tie6ng1 vie6t5",L"tiếng việt",Enabled|VNI);
    ok&=sequence(L"boor xung ",L"bổ sung ",Enabled|Correct);
    ok&=sequence(L"bo63 xung ",L"bổ sung ",Enabled|Correct|VNI);
    ok&=sequence(L"bo63 xung \b",L"bổ xung",Enabled|Correct|VNI);
    ok&=sequence(L"su73 ly1 ",L"xử lý ",Enabled|Correct|VNI);
    ok&=sequence(L"su73 ly1 \b",L"sử lý",Enabled|Correct|VNI);
    ok&=sequence(L"boor xung \b",L"bổ xung",Enabled|Correct);
    ok&=sequence(L"boor xung ",L"bổ xung ",Enabled);
    ok&=sequence(L"tieengs",L"tieengs",0);
    ok&=sequence(L"tieengs",L"tieengs",Enabled|NeedScope);
    keys.reset();
    REQUIRE(dm->Pop(TF_POPF_ALL));
    REQUIRE(mgr->Deactivate());
    return ok?0:10;
}
int main(int argc,char**argv){
    if(argc!=2)return 90;
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    auto file=fs::absolute(argv[1]);
    HMODULE h=LoadLibraryExW(file.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!h)return 91;
    sk::tsf::module=h;
    int result=test(h);
    auto unload=reinterpret_cast<decltype(&DllCanUnloadNow)>(GetProcAddress(h,"DllCanUnloadNow"));
    if(!result&&(!unload||unload()!=S_OK))result=92;
    FreeLibrary(h);CoUninitialize();return result;
}
