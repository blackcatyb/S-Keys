#include "../storage.hpp"
#include "private_desktop.hpp"
#ifdef SK_OLD_FIXTURE
#undef SK_VERSION
#define SK_VERSION "0.0.1"
#endif
#include "../updates.hpp"
#include <iostream>

using namespace sk;
using namespace sk::updates;
namespace {
int passed=0;
void expect(bool ok,const char* msg){
    if(!ok){std::cerr<<"Update test failed: "<<msg<<"\n";exit(2);}
    ++passed;
}
std::string change(std::string text,View a,View b){
    auto pos=text.find(a);expect(pos!=std::string::npos,"fixture input");
    return text.replace(pos,a.size(),b);
}
void protocols(){
    auto bytes=Bytes{'a','b','c'};
    auto digest=sha256(bytes);
    expect(digest=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad","BCrypt SHA-256");
    std::string asset=R"({"name":"S-Keys.exe","size":3,"digest":"sha256:)"+digest+
        R"(","browser_download_url":"https://github.com/blackcatyb/S-Keys/releases/download/v1.8.10/S-Keys.exe","state":"uploaded"})";
    std::string data=R"({"body":"\"tag_name\":\"v9.9.9\" \u00fa","draft":false,"prerelease":false,"tag_name":"v1.8.10","assets":[{"name":"notes"},)"+asset+"]}";
    Release r;
    expect(parseRelease(data,r)&&r.newer("1.8.9")&&!r.newer("1.8.10")&&!r.newer("1.9.0"),"version order");
    expect(r.notes==L"\"tag_name\":\"v9.9.9\" ú","escaped Vietnamese notes");
    auto rich=change(data,R"(\u00fa)",R"(\u0110\u1ed5i m\u1edbi\n- G\u00f5 \ud83d\udcdd)");
    Release display;
    expect(parseRelease(rich,display)&&display.notes.find(L"Đổi mới\n- Gõ 📝")!=S::npos,"Unicode and surrogate pairs");
    expect(!parseRelease(change(rich,R"(\udcdd)","a"),display),"reject lone surrogate");
    expect(plainNotes(L"### Mới\n- **Gõ** [thử](https://example.invalid)") == L"Mới\r\n• Gõ thử\r\n","plain notes");
    expect(plainNotes(S(18000,L'a')).size()<16100,"bounded notes");
    expect(megabytes(1500000)==L"1,5","progress units");
    expect(verifyBytes(bytes,r),"matching bytes");
    expect(exactRange(L"bytes 1-2/3",1,3),"matching range");
    for(auto h:{L"bytes 0-2/3",L"bytes 2-2/3",L"bytes 1-2/4",L"bytes 1-1/3",L"bytes 1-2/*",L"bytes 1-2/3x",L""})
        expect(!exactRange(h,1,3),"mismatched range");
    expect(!exactRange(L"bytes 0-2/3",0,3)&&!exactRange(L"bytes 3-2/3",3,3),"invalid offsets");
    Transfer tx;
    Bytes prefix{'a','b'};
    tx.status=206;
    expect(!tx.acceptResponse(3,prefix,L"bytes 0-2/3")&&prefix.size()==2,"do not append stale range");
    expect(tx.acceptResponse(3,prefix,L"bytes 2-2/3")&&prefix.size()==2,"keep prefix");
    tx.status=200;tx.received=2;
    expect(tx.acceptResponse(3,prefix,L"")&&prefix.empty()&&tx.received==0,"server ignored range");
    tx.status=503;
    expect(!tx.acceptResponse(3,prefix,L"")&&tx.transient,"retry service unavailable");
    tx.status=403;
    expect(!tx.acceptResponse(3,prefix,L"")&&!tx.transient,"do not retry access denied");
    for(DWORD code:{ERROR_WINHTTP_TIMEOUT,ERROR_WINHTTP_CONNECTION_ERROR,ERROR_WINHTTP_CANNOT_CONNECT,ERROR_WINHTTP_NAME_NOT_RESOLVED})
        expect(!tx.networkError(code)&&tx.transient,"retry interrupted transport");
    expect(!tx.networkError(ERROR_WINHTTP_SECURE_FAILURE)&&!tx.transient,"stop after TLS failure");
    expect(retrySeconds(0)==5&&retrySeconds(1)==15&&retrySeconds(20)==120,"bounded retry interval");
    tx.paused=true;tx.retryAt=GetTickCount64()+30000;
    expect(tx.interrupted(),"manual pause");tx.resumeNow();
    expect(!tx.interrupted()&&tx.waitUntilReady()&&!tx.retryAt,"resume without delay");
    tx.cancel=true;tx.paused=true;
    expect(!tx.waitUntilReady(),"cancel during pause");
    auto dir=executable().parent_path()/(L"updates-test-"+nonce());
    expect(fs::create_directory(dir),"private test folder");
    PartialDownload partial{dir};Bytes kept;
    expect(!partial.load(r,kept)&&!partial.save(r,{})&&!partial.save(r,bytes),"no empty or full cache");
    expect(partial.save(r,Bytes{'a','b'})&&PartialDownload{dir}.load(r,kept)&&kept==Bytes{'a','b'},"resume from disk");
    auto stale=r;stale.tag="v9.9.9";
    expect(!partial.load(stale,kept)&&kept.empty(),"different version");
    stale=r;stale.size=4;expect(!partial.load(stale,kept),"different length");
    stale=r;stale.digest[0]='0';expect(!partial.load(stale,kept),"different digest");
    std::fstream changed(partial.file(),std::ios::in|std::ios::out|std::ios::binary);
    changed.seekp(-1,std::ios::end);changed.put('x');changed.close();
    expect(!partial.load(r,kept)&&kept.empty(),"changed partial payload");
    partial.clear();expect(!fs::exists(partial.file()),"clear partial cache");
    expect(localHistory(dir).empty()&&!recordUpdate(dir,L"line\nbreak"),"no history injection");
    bool allSaved=true;
    for(int i=0;i<52;i++)allSaved=allSaved&&recordUpdate(dir,L"Đã cập nhật   "+numberText(i));
    auto rows=split(localHistory(dir),L'\n');
    expect(allSaved&&rows.size()==50&&ends(rows.front(),L" 51")&&ends(rows.back(),L" 2"),"local history order, UTF-8 and limit");
    expect(fs::remove(historyPath(dir))&&fs::remove(dir/L"Updates")&&fs::remove(dir),"remove test data");
    expect(sk::asset(36).find(L"1.8.11")!=S::npos,"release history bundled");
    bytes[0]='A';expect(!verifyBytes(bytes,r),"tampering");
    bytes.pop_back();expect(!verifyBytes(bytes,r),"truncated bytes");
    for(auto bad:{"1.2","0.4.0.3","1.-2.3","1.2.3-rc","1.8.0001","1.8.10000","1.8.","1.2.3/../x",""}){
        Version v;expect(!parseVersion(bad,v),"invalid version");
    }
    for(auto invalid:{change(data,"false","true"),change(data,"prerelease\":false","prerelease\":true"),
        change(data,"v1.8.10","v1.8.10-beta"),change(data,"sha256:","md5:"),change(data,"size\":3","size\":0"),
        change(data,"size\":3","size\":9999999999"),change(data,"size\":3","size\":3.1"),
        change(data,"blackcatyb","other"),change(data,"uploaded","starter"),change(data,"S-Keys.exe","test.exe"),
        change(data,"digest","no_hash"),change(data,digest,"abc"),change(data,"https:","http:"),
        change(data,"\"draft\":false","\"draft\":true,\"draft\":false"),change(data,asset,asset+","+asset),
        change(data,"download/v1.8.10","download/v2.0.0"),data+"garbage",data.substr(0,data.size()-1),
        std::string(maxMetadata+1,'{')})expect(!parseRelease(invalid,r),"invalid release");
    S host,path;
    expect(splitEndpoint(latest,false,host,path)&&host==L"api.github.com","metadata endpoint");
    expect(splitEndpoint(L"https://release-assets.githubusercontent.com/a?b=c",true,host,path),"asset CDN");
    for(auto url:{L"http://github.com/test",L"https://github.com.other.com/x",L"https://github.com@evil.com/a",
        L"https://release-assets.githubusercontent.com:8080/a",L"https://github.com/a\r\nheader",L"file:///abc"})
        expect(!splitEndpoint(url,true,host,path)&&!splitEndpoint(url,false,host,path),"reject redirect");
    Signer absent{true,{}},untrusted{},key{false,{1}},other{false,{2}};
    expect(absent.accepts(absent)&&absent.accepts(key)&&!absent.accepts(untrusted),"unsigned upgrade");
    expect(key.accepts(key)&&!key.accepts(absent)&&!key.accepts(other)&&!untrusted.accepts(key),"signer continuity");
    Options options,read;
    auto old=optionsText(options);
    for(auto key:{L"checkUpdates=1\r\n",L"lastUpdateCheck=0\r\n"})old.erase(old.find(key),wcslen(key));
    expect(parseOptions(old,read)&&due(read,100),"upgrade old settings");
    options.lastUpdateCheck=80;options.checkUpdates=false;
    expect(parseOptions(optionsText(options),read)&&!due(read,120)&&read.lastUpdateCheck==80,"opt out");
    read.checkUpdates=true;
    Options mutedOptions,again;
    defer(mutedOptions,L"v1.8.12",false,3000);
    expect(parseOptions(optionsText(mutedOptions),again)&&muted(again,L"v1.8.12",false,4439)&&
        !muted(again,L"v1.8.12",false,4440)&&remindDue(again,4440)&&!remindDue(again,4439),"24h reminder");
    expect(!muted(again,L"v1.8.12",true,3040)&&!muted(again,L"v1.8.13",false,3040),"manual/newer bypass");
    defer(mutedOptions,L"v1.8.12",true,3000);
    expect(parseOptions(optionsText(mutedOptions),again)&&muted(again,L"v1.8.12",false,100000)&&
        !muted(again,L"v1.8.13",false,4000)&&!muted(again,L"v1.8.12",true,4000),"persist skip for one tag");
    Release pinned;pinned.tag="v1.8.10";pinned.value={1,8,10};
    pinned.digest="2e785e1e0935c2bdd1357347cc6dbb286b3f94c06c3b2f1f94f6e0641b94f03c";
    expect(approvedOlder(pinned,SK_VERSION)&&!approvedOlder(pinned,"1.8.10"),"only approved older builds");
    pinned.digest[0]='0';expect(!approvedOlder(pinned,SK_VERSION),"reject changed digest");
    expect(!due(read,103)&&due(read,104)&&due(read,10),"daily interval and clock reset");
    Manager probe;probe.task=std::make_unique<Task>();probe.task->http.cancel=true;
    expect(!probe.task->http.get(latest,maxMetadata,bytes),"cancellation");
    expect(!resume(L"--updated 1 invalid"),"invalid handover");
}
int integration(std::string action){
    auto dir=executable().parent_path();
    if(action=="--github"){
        Task t;t.run();
        if(!t.error.empty())std::cerr<<utf8(t.error)<<"\n";
        expect(t.available&&t.package.pinned(),"real release download, SHA, version, trust");
        std::cout<<t.package.release.tag<<" "<<t.package.release.size<<" "<<t.package.release.digest<<"\n";
        return 0;
    }
    // Only run in the dedicated test directory. Never start a network download in these tests.
    expect(dir.filename()==L"restart-test"&&executable().filename()==L"fixture.exe","disposable fixture");
    std::ifstream f(dir/L"next.exe",std::ios::binary);
    Bytes payload((std::istreambuf_iterator<char>(f)),{});
    Package p;auto& r=p.release;r.size=unsigned(payload.size());r.digest=sha256(payload);
    r.tag="v"+utf8(version());expect(parseVersion(utf8(version()),r.value),"target version");
    auto bad=r.value;bad[2]++;p.release.value=bad;
    expect(!p.stage(payload,executable()).empty(),"reject false product version");p.discard();
    expect(parseVersion(utf8(version()),r.value),"restore version");
    auto err=p.stage(payload,executable());
    if(!err.empty())std::cerr<<utf8(err)<<"\n";
    expect(err.empty()&&p.pinned(),"stage fixture");
    Restart flow;err=flow.start(p);
    if(!err.empty())std::cerr<<utf8(err)<<"\n";
    expect(err.empty(),"swap");
    while(flow.waiting()){
        if(flow.poll(err)){
            expect(action=="--success","unexpected restart");
            std::cout<<"New process ready\n";return 0;
        }
        Sleep(30);
    }
    expect(action=="--fail"&&!err.empty()&&product(executable(),Version{0,0,1}),"restore on early exit");
    std::cout<<"Rollback verified\n";return 0;
}
}
int main(int argc,char** argv){
    if(!sktest::privateDesktop())return 91;
    if(argc==4&&std::string(argv[1])=="--updated"){
        auto dir=executable().parent_path();
        if(dir.filename()!=L"restart-test"||fs::exists(dir/L"fail.flag"))return 3;
        S args=L"--updated "+wide(argv[2],int(strlen(argv[2])))+L" "+wide(argv[3],int(strlen(argv[3])));
        if(!resume(args))return 4;
        return saveText(dir/L"success.txt",L"OK")?0:5;
    }
    if(argc==2)return integration(argv[1]);
    protocols();std::cout<<"Update protocol: "<<passed<<" passed, 0 failed\n";return 0;
}
