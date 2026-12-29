#pragma once
#include "update_install.hpp"
#include <chrono>
#include <thread>
#include <memory>

namespace sk::updates {
inline unsigned utcHour(){
    using namespace std::chrono;
    return unsigned(duration_cast<hours>(system_clock::now().time_since_epoch()).count());
}
inline bool due(const Options& options,unsigned hour){
    return options.checkUpdates&&(!options.lastUpdateCheck||hour<options.lastUpdateCheck||hour-options.lastUpdateCheck>=24);
}
enum class Phase { Checking, Downloading, Verifying, Complete };
struct Task {
    Transfer http;
    std::atomic<Phase> phase{Phase::Checking};
    S error;
    Package package;
    bool available=false;
    void run(){
        Bytes bytes;
        if(!http.get(latest,maxMetadata,bytes)){error=http.problem();return;}
        auto& r=package.release;
        if(!parseRelease({reinterpret_cast<const char*>(bytes.data()),bytes.size()},r)){
            error=L"Thông tin phát hành thiếu hoặc không hợp lệ. Hãy xem trên GitHub.";return;
        }
        if(!r.newer()||http.cancel)return;
        phase=Phase::Downloading;
        if(!http.get(r.url(),r.size,bytes)){error=http.problem();return;}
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
    S status;
    ULONGLONG nextTry=0;
    bool prompt=false,manual=false;
    bool busy()const{return worker.joinable()||restart.waiting()||prompt;}
    bool ready()const{return task&&!worker.joinable()&&task->available&&!restart.waiting();}
    void stop(){
        if(worker.joinable()){task->http.cancel=true;worker.join();}
        task.reset();
    }
    ~Manager(){stop();}
    void begin(bool explicitCheck){
        if(busy())return;
        manual=explicitCheck;
        nextTry=GetTickCount64()+3600000;
        status=L"Đang kiểm tra phiên bản trên GitHub…";
        try{
            task=std::make_unique<Task>();
            worker=std::thread([job=task.get()]{
                try{job->run();}catch(...){job->error=L"Không hoàn tất được kiểm tra. Hãy thử lại sau.";}
                if(job->http.cancel||!job->error.empty())job->package.discard();
                job->phase=Phase::Complete;
            });
        }catch(...){task.reset();status=L"Không thể bắt đầu kiểm tra. Hãy thử lại.";}
    }
    bool poll(){
        if(!worker.joinable())return false;
        switch(task->phase.load()){
            case Phase::Checking:return false;
            case Phase::Downloading:
                status=L"Đang tải S-Keys từ GitHub  ·  "+numberText(task->http.percent.load())+L"%";return false;
            case Phase::Verifying:status=L"Đang kiểm tra SHA-256, phiên bản và chữ ký…";return false;
            case Phase::Complete:worker.join();break;
        }
        if(task->http.cancel){task.reset();status=L"Đã dừng kiểm tra tự động.";return false;}
        if(!task->error.empty()){status=task->error;task.reset();return false;}
        if(ready()){
            status=L"Đã tải "+task->package.release.name()+L"  ·  SHA-256 khớp  ·  "+
                (task->package.signedFile?L"Đã xác minh chữ ký":L"Chưa ký số");
        }else{
            status=task->package.release.name()==L"v"+version()?L"Bạn đang dùng bản mới nhất  ·  "+version():
                    L"Bản đang dùng mới hơn bản phát hành trên GitHub.";
            task.reset();
        }
        return true;
    }
};
} // namespace sk::updates
