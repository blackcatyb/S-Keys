#pragma once
#include "storage.hpp"
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

namespace sk {
// Only the UI thread submits changes. The writer owns immutable snapshots,
// never the live keyboard options. Only the latest queued snapshot is needed.
class PreferenceWriter {
    struct Job {
        Store store;
        Options options;
        HWND window;
        WPARAM version;
    };
    std::mutex lock;
    std::condition_variable changed;
    std::unique_ptr<Job> queued;
    bool busy=false,stop=false,ok=true;
    std::thread worker;
    WPARAM revision=0;
    void run(){
        std::unique_lock<std::mutex> guard(lock);
        for(;;){
            changed.wait(guard,[&]{return queued||stop;});
            if(!queued)break;
            auto job=std::move(queued);
            busy=true;
            guard.unlock();
            bool written=false;
            try{written=job->store.save(job->options);}catch(...){}
            if(!written&&job->window)PostMessageW(job->window,Failed,job->version,0);
            job.reset();
            guard.lock();
            ok=written;busy=false;
            changed.notify_all();
        }
    }
public:
    static constexpr UINT Failed=WM_APP+14;
    void submit(HWND window,const Store&store,const Options&opts){
        auto job=std::unique_ptr<Job>(new Job{store,opts,window,++revision});
        if(!worker.joinable())worker=std::thread([this]{run();});
        {std::lock_guard<std::mutex> guard(lock);queued.swap(job);}
        changed.notify_one();
    }
    bool latest(WPARAM value)const{return value==revision;}
    // Serialize explicit saves, folder changes and shutdown with the worker.
    bool drain(){
        std::unique_lock<std::mutex> guard(lock);
        changed.wait(guard,[&]{return !busy&&!queued;});
        ++revision;
        bool result=ok;ok=true;
        return result;
    }
    ~PreferenceWriter(){
        {std::lock_guard<std::mutex> guard(lock);stop=true;}
        changed.notify_one();
        if(worker.joinable())worker.join();
    }
};
}
