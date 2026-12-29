#pragma once
#include "update_install.hpp"
#include <chrono>
#include <thread>
#include <memory>

namespace sk::updates {
inline unsigned utcMinute(){
    using namespace std::chrono;
    return unsigned(duration_cast<minutes>(system_clock::now().time_since_epoch()).count());
}
inline unsigned utcHour(){return utcMinute()/60;}
inline bool due(const Options& options,unsigned hour){
    return options.checkUpdates&&(!options.lastUpdateCheck||hour<options.lastUpdateCheck||hour-options.lastUpdateCheck>=24);
}
inline bool remindDue(const Options& o,unsigned minute){
    return o.checkUpdates&&!o.deferredRelease.empty()&&o.remindMinute&&minute>=o.remindMinute;
}
inline void defer(Options& o,const S& tag,bool skip,unsigned minute){
    o.skippedRelease=skip?tag:S{};
    o.deferredRelease=skip?S{}:tag;
    o.remindMinute=skip?0:minute+1440;
}
inline bool muted(const Options& o,const S& tag,bool manual,unsigned minute){
    return !manual&&(o.skippedRelease==tag||(o.deferredRelease==tag&&o.remindMinute>minute));
}
inline S plainNotes(const S& body){
    // Plain read-only text only. Do not interpret HTML, load remote images or follow URLs.
    S text;const size_t limit=16000;
    for(auto line:split(body.substr(0,limit),L'\n')){
        line=trim(line);
        if(line.empty())continue;
        if(starts(line,L"SHA-256 "))continue;
        if(line.front()==L'#'){
            size_t start=line.find_first_not_of(L"# ");
            if(start==S::npos)continue;
            if(!text.empty())text+=L"\r\n";
            line.erase(0,start);
        }
        if(starts(line,L"- ")||starts(line,L"* "))line.replace(0,2,L"• ");
        for(size_t i=0;i<line.size();++i){
            wchar_t c=line[i];
            if(c==L'*'&&i+1<line.size()&&line[i+1]==L'*'){++i;continue;}
            if(c==L'['){auto end=line.find(L"](",i+1);
                if(end!=S::npos){
                    auto tail=line.find(L')',end+2);
                    if(tail!=S::npos){line.erase(end,tail-end+1);continue;}
                }
            }
            if(c>=32&&c!=96&&!(c>=0x202a&&c<=0x202e)&&!(c>=0x2066&&c<=0x2069))text+=c;
        }
        text+=L"\r\n";
    }
    if(body.size()>limit)text+=L"\r\n… Xem phần còn lại trên GitHub.";
    return text.empty()?L"Phiên bản này chưa có ghi chú thay đổi.":text;
}
inline S megabytes(unsigned bytes){
    auto tenths=(uint64_t(bytes)*10+500000)/1000000;
    return numberText(int(tenths/10))+L","+numberText(int(tenths%10));
}
enum class Phase { Checking, Downloading, Verifying, Complete };
struct Task {
    Transfer http;
    std::atomic<Phase> phase{Phase::Checking};
    S error;
    Package package;
    bool available=false,suppressed=false,manual=false;
    S skip,later;
    unsigned until=0;
    fs::path restoreFrom;
    PartialDownload partial;
    std::atomic<bool> memoryOnly{false};
    // All bytes stay on the worker. UI requests and byte counters are atomic.
    bool download(Bytes& bytes){
        auto& r=package.release;
        if(!partial.load(r,bytes))partial.clear();
        http.received=unsigned(bytes.size());
        phase=Phase::Downloading;
        unsigned attempt=0;
        size_t saved=bytes.size();
        bool restarted=false;
        while(!http.cancel){
            if(saved!=bytes.size()&&!bytes.empty()){
                memoryOnly=!partial.save(r,bytes);saved=bytes.size();
            }
            if(!http.waitUntilReady())break;
            http.retryAt=0;
            auto start=bytes.size();
            if(http.get(r.url(),r.size,bytes)){
                partial.clear();
                return !http.cancel;
            }
            if(http.cancel)break;
            if(http.paused||http.suspended)continue;
            if(start&&(http.status==416||(http.status==206&&!http.transient))&&!restarted){
                // The range is stale or malformed. Never mix representations.
                restarted=true;partial.clear();bytes.clear();saved=0;http.received=0;
                continue;
            }
            if(!http.transient){
                if(http.status==206||http.status==416)partial.clear();
                error=http.problem();return false;
            }
            if(bytes.size()>start)attempt=0;
            http.retryAt=GetTickCount64()+1000ULL*retrySeconds(attempt++);
        }
        if(http.discard)partial.clear();
        else if(!bytes.empty()&&bytes.size()!=saved)partial.save(r,bytes);
        return false;
    }
    void run(){
        Bytes bytes;
        auto& r=package.release;
        if(!restoreFrom.empty()){
            phase=Phase::Verifying;
            if(!readPrevious(restoreFrom,r,bytes)){
                error=L"Bản sao không còn hoặc SHA-256 không khớp. Đã dừng khôi phục.";return;
            }
            error=package.stage(bytes,executable(),SK_VERSION,true);
            available=error.empty();return;
        }
        for(unsigned attempt=0;!http.get(latest,maxMetadata,bytes);++attempt){
            if(http.cancel)return;
            if(!http.transient||attempt>=3){error=http.problem();return;}
            http.retryAt=GetTickCount64()+1000ULL*retrySeconds(attempt);
            if(!http.waitUntilReady())return;
            http.retryAt=0;
        }
        if(!parseRelease({reinterpret_cast<const char*>(bytes.data()),bytes.size()},r)){
            error=L"Thông tin phát hành thiếu hoặc không hợp lệ. Hãy xem trên GitHub.";return;
        }
        if(http.cancel)return;
        if(!r.newer()){partial.clear();return;}
        Options policy;policy.skippedRelease=skip;policy.deferredRelease=later;policy.remindMinute=until;
        if(muted(policy,r.name(),manual,utcMinute())){suppressed=true;return;}
        if(!download(bytes))return;
        phase=Phase::Verifying;
        if(http.cancel)return;
        error=package.stage(bytes,executable());
        available=error.empty();
    }
};
struct Manager {
    std::unique_ptr<Task> task;
    std::thread worker;
    Restart restart;
    S status,notes,tag,count,previous;
    ULONGLONG nextTry=0;
    int progress=0;
    bool prompt=false,manual=false,restoring=false;
    bool busy()const{return worker.joinable()||restart.waiting()||prompt||downloading();}
    bool ready()const{return task&&!worker.joinable()&&task->available&&!restart.waiting();}
    bool downloading()const{return task&&task->phase==Phase::Downloading&&!task->http.cancel;}
    bool paused()const{return downloading()&&task->http.paused;}
    bool waiting()const{return task&&!task->http.cancel&&task->http.retryAt>GetTickCount64()&&!task->http.paused;}
    bool canCancel()const{return downloading()||(task&&worker.joinable()&&task->phase==Phase::Checking&&!task->http.cancel);}
    void togglePause(){
        if(!downloading())return;
        if(paused())task->http.resumeNow();else task->http.paused=true;
    }
    void cancelDownload(){
        if(!canCancel())return;
        task->http.discard=true;task->http.cancel=true;
    }
    void stop(){
        if(worker.joinable()){task->http.cancel=true;worker.join();}
        task.reset();
    }
    ~Manager(){stop();}
    void begin(bool explicitCheck,const Options& options,const fs::path& dir,bool restore=false){
        if(busy())return;
        manual=explicitCheck;restoring=restore;
        nextTry=GetTickCount64()+3600000;
        status=restoring?L"Đang xác minh bản sao trên máy…":L"Đang kiểm tra phiên bản trên GitHub…";
        progress=0;count.clear();notes.clear();tag.clear();
        try{
            task=std::make_unique<Task>();
            if(restore)task->restoreFrom=dir;
            else task->partial.dir=dir;
            task->manual=manual;
            task->skip=options.skippedRelease;task->later=options.deferredRelease;task->until=options.remindMinute;
            worker=std::thread([job=task.get()]{
                try{job->run();}catch(...){job->error=L"Không hoàn tất được kiểm tra. Hãy thử lại sau.";}
                if(job->http.cancel||!job->error.empty())job->package.discard();
                if(job->http.discard)job->partial.clear();
                job->phase=Phase::Complete;
            });
        }catch(...){task.reset();status=L"Không thể bắt đầu kiểm tra. Hãy thử lại.";}
    }
    void details(const Release& r){
        if(tag.empty()&&!r.tag.empty()){
            tag=r.name();
            if(!restoring)notes=plainNotes(r.notes);
        }
    }
    void transferStatus(Phase phase){
        if(task->http.cancel){status=L"Đang dừng…";return;}
        if(phase==Phase::Downloading){
            auto bytes=task->http.received.load(),total=task->package.release.size;
            progress=total?int(100ULL*bytes/total):0;
            count=megabytes(bytes)+L" / "+megabytes(total)+L" MB  ·  "+numberText(progress)+L"%";
        }
        auto retry=task->http.retryAt.load(),now=GetTickCount64();
        if(task->http.paused)status=L"Đã tạm dừng tải "+tag+L". Chọn Tiếp tục khi bạn sẵn sàng.";
        else if(retry>now)status=L"Kết nối bị gián đoạn. Tự thử lại sau "+numberText(int((retry-now+999)/1000))+L" giây.";
        else status=phase==Phase::Checking?L"Đang kiểm tra phiên bản trên GitHub…":L"Đang tải S-Keys "+tag+L" từ GitHub…";
        if((task->http.paused||retry>now)&&task->memoryOnly)status+=L" Chỉ giữ phần đã tải trong lần mở này.";
    }
    bool poll(){
        if(!worker.joinable())return false;
        auto phase=task->phase.load();
        if(phase==Phase::Checking){transferStatus(phase);return false;}
        // The network worker publishes immutable release metadata before Downloading.
        // A restore reads its local header while Verifying, so wait for the join there.
        if(!restoring)details(task->package.release);
        if(phase==Phase::Downloading){transferStatus(phase);return false;}
        if(phase==Phase::Verifying){
            if(!restoring){progress=100;count=L"100%";}
            status=L"Đang kiểm tra SHA-256, phiên bản và chữ ký…";return false;
        }
        worker.join();details(task->package.release);
        if(task->http.cancel){
            status=task->http.discard?L"Đã hủy. Bạn có thể kiểm tra lại bất cứ lúc nào.":L"Đã dừng kiểm tra tự động.";
            task.reset();progress=0;count.clear();return false;
        }
        if(!task->error.empty()){status=task->error;task.reset();return false;}
        if(ready()){
            auto size=task->package.release.size;
            progress=100;count=megabytes(size)+L" / "+megabytes(size)+L" MB  ·  100%";
            status=(restoring?L"Bản sao ":L"Đã tải ")+tag+L"  ·  SHA-256 khớp  ·  "+
                (task->package.signedFile?L"Đã xác minh chữ ký":L"Chưa ký số");
        }else{
            status=task->suppressed?L"Đã hoãn hoặc bỏ qua bản "+tag+L". Kiểm tra thủ công để tải lại.":
                tag==L"v"+version()?L"Bạn đang dùng bản mới nhất  ·  "+version():
                    L"Bản đang dùng mới hơn bản phát hành trên GitHub.";
            task.reset();
        }
        return true;
    }
};
} // namespace sk::updates
