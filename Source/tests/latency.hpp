// Executed in the isolated QA build only. Use the same render path as the desktop.
inline void measureUI(UI&ui,std::ostream&out){
    using Clock=std::chrono::steady_clock;
    auto report=[&](const char*name,std::vector<double>&v){
        std::sort(v.begin(),v.end());
        out<<"Timing "<<name<<" n="<<v.size()<<" median_us="<<v[v.size()/2]<<" p95_us="<<v[(v.size()*95-1)/100]<<"\n";
    };
    std::vector<double> tabs,typing;
    ui.opts=Options{};ui.enabled=true;ui.conflict.clear();
    for(int round=0;round<13;round++)for(int page:{0,1,4}){
        auto t=Clock::now();
        ui.show(page);
        RedrawWindow(ui.win,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
        GdiFlush();
        if(round)tabs.push_back(std::chrono::duration<double,std::micro>(Clock::now()-t).count());
    }
    report("tabs",tabs);
    ui.show(0);
    for(int round=0;round<21;round++){
        ui.command(ResetTest,0);
        auto h=ui.child(Trial);
        for(auto c:S(L"boor xung \b hoof sow ddiaj chinhs ")){
            auto t=Clock::now();
            SendMessageW(h,WM_CHAR,c,1);
            if(round)typing.push_back(std::chrono::duration<double,std::micro>(Clock::now()-t).count());
        }
    }
    report("trial",typing);
    // Diagnostic only. Same IME, caret checks and edit messages, but suspend
    // painting for a full run to isolate native edit drawing costs.
    typing.clear();
    auto edit=ui.child(Trial);
    SendMessageW(edit,WM_SETREDRAW,FALSE,0);
    for(int round=0;round<21;round++){
        ui.command(ResetTest,0);
        for(auto c:S(L"boor xung \b hoof sow ddiaj chinhs ")){
            auto t=Clock::now();
            SendMessageW(edit,WM_CHAR,c,1);
            if(round)typing.push_back(std::chrono::duration<double,std::micro>(Clock::now()-t).count());
        }
    }
    SendMessageW(edit,WM_SETREDRAW,TRUE,0);
    report("trial_no_paint",typing);
}
