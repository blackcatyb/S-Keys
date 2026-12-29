// Live, read-only GitHub test. No installer, input hooks or network settings.
#define SK_TRANSFER_TEST
#include "../updates.hpp"
#include "private_desktop.hpp"
#include <iostream>
using namespace sk;
using namespace sk::updates;

static void require(bool ok,const char* what){
    if(!ok){std::cerr<<"FAILED: "<<what<<"\n";exit(2);}
}
template<class F> static void waitFor(F condition,const char* what,unsigned ms=30000){
    auto end=GetTickCount64()+ms;
    while(!condition()){require(GetTickCount64()<end,what);Sleep(20);}
}
static void breakRequest(Transfer& tx){
    // First interrupt by manual pause, then fail only the next WinHTTP request.
    if(!tx.rangedResponses&&tx.received>=262144)tx.paused=true;
    if(tx.rangedResponses==1&&tx.received>=1048576)tx.networkError(ERROR_WINHTTP_CONNECTION_ERROR);
}
int main(int argc,char** argv){
    std::cout<<std::unitbuf;
    require(argc==3&&sktest::privateDesktop(),"hidden desktop and expected release required");
    Task job;Bytes metadata,body,stored;
    auto& tx=job.http;auto& r=job.package.release;
    require(tx.get(latest,maxMetadata,metadata)&&
        parseRelease({reinterpret_cast<const char*>(metadata.data()),metadata.size()},r)&&
        r.tag==argv[1]&&r.digest==argv[2]&&r.size>1048576,"expected official GitHub release");
    auto dir=executable().parent_path()/(L"range-check-"+nonce());
    require(fs::create_directory(dir),"fresh working directory");
    job.partial.dir=dir;
    tx.onChunk=breakRequest;
    std::atomic<bool> done{false};bool ok=false;
    std::thread worker([&]{ok=job.download(body);done=true;});
    waitFor([&]{return tx.paused||done;},"pause");
    unsigned first=tx.received;
    waitFor([&]{return done||job.partial.load(r,stored);},"pause cache");
    require(!done&&stored.size()==first&&first>=262144,"checkpoint while paused");
    Sleep(300);require(tx.received==first,"progress frozen while paused");
    std::cout<<"PAUSE PASS byte "<<first<<", SHA-256 of partial file matched\n";
    tx.resumeNow();
    waitFor([&]{return tx.retryAt||done;},"simulated request failure");
    unsigned second=tx.received;
    require(!done&&second>first&&tx.retryAt>GetTickCount64(),"backoff after interrupted request");
    waitFor([&]{return job.partial.load(r,stored)&&stored.size()==second;},"retry cache",4000);
    std::cout<<"INTERRUPTION byte "<<second<<", waiting for automatic retry\n";
    waitFor([&]{return done.load();},"automatic continuation",90000);
    worker.join();
    require(ok&&tx.rangedResponses==2&&verifyBytes(body,r),"two valid 206 responses and identical EXE digest");
    require(!fs::exists(job.partial.file())&&fs::remove(dir/L"Updates")&&fs::remove(dir),"automatic cache cleanup");
    require(sktest::privateDesktop(),"test desktop stayed private");
    std::cout<<"RESUME PASS "<<r.tag<<" 206 x2, "<<body.size()<<" bytes, SHA-256 "<<sha256(body)<<"\n";
}
