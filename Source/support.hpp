#pragma once
namespace sk {
inline void configureProgress(HWND progress){
    // The default theme animates PBM_SETPOS and may show 0% until after a
    // short transfer has finished. Draw the actual position immediately.
    SetWindowTheme(progress,L"",L"");
    SendMessageW(progress,PBM_SETBARCOLOR,0,ACCENT);
    SendMessageW(progress,PBM_SETBKCOLOR,0,MINT);
}
inline void UI::supportPage(){
    auto info=[&](int y,S key,S value,int height=24){
        label(key,224,y,162,height,15,ACCENT,true);
        label(value,393,y,425,height,15,INK);
    };
    info(117,L"Phần mềm",L"S-Keys  ·  Bộ gõ tiếng Việt");
    info(145,L"Phiên bản",version()+L"  ·  Windows x64");
    button(UpdateCheck,L"Kiểm tra cập nhật",224,179,184);
    button(UpdateDetails,L"Thay đổi và khôi phục",420,179,216);
    button(UpdateWeb,L"Xem GitHub",648,179,164);
    button(UpdateInstall,L"Cài và mở lại",648,179,164);
    box(UpdateAuto,L"Tự kiểm tra và tải bản mới mỗi ngày. Hỏi trước khi cài.",opts.checkUpdates,224,225,589);
    add(UpdateInfo,L"STATIC",L"",224,260,591,40,SS_LEFT|SS_NOPREFIX);
    configureProgress(add(UpdateProgress,PROGRESS_CLASSW,L"",224,299,589,7,PBS_SMOOTH));
    info(309,L"Nhà phát triển",L"Vũ Hà Sơn");
    info(337,L"Thông tin liên hệ",L"vuhason91@gmail.com");
    info(365,L"Tính năng chính",L"Telex, VNI, nhận diện Anh – Việt, tự sửa chính tả, gợi ý, gõ tắt, rà soát Word và chuyển mã.",45);
    info(414,L"Yêu cầu hệ thống",L"Windows 10/11 x64, CPU 2 nhân, RAM 4 GB, trống 30 MB.",45);
    info(463,L"Loại bản quyền",L"Bản miễn phí");
    button(Email,L"Gửi email hỗ trợ",224,504,187);button(Website,L"Nguồn từ điển",429,504,173);
    button(EnglishLicense,L"Giấy phép CMUdict",612,504,200);
    label(L"Tiếng Việt từ Wiktionary qua Kaikki.org  ·  Tiếng Anh từ CMUdict",224,551,590,29,14,MUTED);
    updateControls();
}
inline void UI::updatesPage(){
    if(!testing)updater.previous=updates::previousVersion(store.dir);
    button(UpdateBack,L"‹  Hỗ trợ",224,117,112,34);
    button(UpdateWeb,L"Xem GitHub",454,117,148,34);
    button(UpdateCheck,L"Kiểm tra cập nhật",614,117,198,34);
    add(UpdateInfo,L"STATIC",L"",224,167,590,39,SS_LEFT|SS_NOPREFIX);
    configureProgress(add(UpdateProgress,PROGRESS_CLASSW,L"",224,207,590,11,PBS_SMOOTH));
    add(UpdateLabel,L"STATIC",L"",224,229,342,24,SS_LEFT|SS_NOPREFIX,0,bold);
    add(UpdateCount,L"STATIC",L"",566,229,248,24,SS_RIGHT|SS_NOPREFIX);
    edit(UpdateNotes,L"",227,261,584,149,true);
    button(UpdateLater,L"Nhắc lại sau 24 giờ",224,427,183);
    button(UpdateSkip,L"Bỏ qua bản này",417,427,177);
    button(UpdateInstall,L"Cài và mở lại",604,427,208);
    label(L"Khôi phục phiên bản trước",224,484,585,24,16,ACCENT,true);
    label(updater.previous.empty()?L"Chưa có bản sao phù hợp. Bản sao được lưu khi nâng cấp trong S-Keys.":
          L"Giữ nguyên thư mục dữ liệu và từ điển cá nhân. S-Keys sẽ kiểm tra lại bản sao trước khi cài.",
          224,517,updater.previous.empty()?590:366,62,14,MUTED);
    if(!updater.previous.empty())button(UpdateRestore,L"Khôi phục "+updater.previous,604,519,208);
    updateControls();
}
inline void UI::updateControls(){
    if((page!=6&&page!=13)||!child(UpdateInfo))return;
    S text=updater.status;
    if(text.empty())text=!opts.checkUpdates?L"Đã tắt kiểm tra tự động. Bạn vẫn có thể kiểm tra thủ công.":
        updates::due(opts,updates::utcHour())?L"Nguồn cập nhật  ·  github.com/blackcatyb/S-Keys":
        L"Đã kiểm tra trong 24 giờ qua. Bạn có thể kiểm tra lại bất cứ lúc nào.";
    if(updater.status.empty()&&!opts.skippedRelease.empty())text=L"Đã bỏ qua "+opts.skippedRelease+L". Kiểm tra thủ công để tải lại.";
    if(updater.status.empty()&&!opts.deferredRelease.empty()&&opts.checkUpdates)text=L"Đã hẹn nhắc lại "+opts.deferredRelease+L". Kiểm tra thủ công để tải ngay.";
    if(get(UpdateInfo)!=text)write(UpdateInfo,text);
    EnableWindow(child(UpdateCheck),!updater.busy());
    if(page==6){
        EnableWindow(child(UpdateAuto),!updater.restart.waiting());
        ShowWindow(child(UpdateWeb),updater.ready()?SW_HIDE:SW_SHOWNOACTIVATE);
    }else{
        auto set=[&](int id,const S& v){if(get(id)!=v)write(id,v);};
        set(UpdateCount,updater.count);
        set(UpdateLabel,updater.restoring?L"Khôi phục từ bản sao":
            L"Thay đổi trong "+(updater.tag.empty()?L"v"+version():updater.tag));
        set(UpdateNotes,updater.restoring?L"Kiểm tra phiên bản và mã SHA-256 của bản sao đã lưu trên máy.\r\n\r\nSau khi khôi phục, các chức năng được bổ sung ở bản hiện tại sẽ không còn khả dụng.":
            updater.notes.empty()?updates::plainNotes(asset(34)):updater.notes);
        for(int id:{UpdateLater,UpdateSkip})ShowWindow(child(id),updater.ready()&&!updater.restoring?SW_SHOWNOACTIVATE:SW_HIDE);
        if(child(UpdateRestore))EnableWindow(child(UpdateRestore),!updater.busy()&&!(updater.restoring&&updater.ready()));
    }
    ShowWindow(child(UpdateProgress),updater.progress||updater.worker.joinable()?SW_SHOWNOACTIVATE:SW_HIDE);
    SendMessageW(child(UpdateProgress),PBM_SETPOS,updater.progress,0);
    if(updater.ready())write(UpdateInstall,updater.restoring?L"Xác nhận khôi phục":L"Cài và mở lại");
    ShowWindow(child(UpdateInstall),updater.ready()?SW_SHOWNOACTIVATE:SW_HIDE);
    EnableWindow(child(UpdateInstall),updater.ready()&&!updater.busy());
    InvalidateRect(child(UpdateCheck),nullptr,FALSE);
}
inline void UI::checkUpdate(bool manual){
    if(testing||updater.busy())return;
    updater.begin(manual,opts);updateControls();
    SetTimer(win,12,100,nullptr);
}
inline void UI::updateTimer(){
    if(updater.prompt)return;
    if(updater.restart.waiting()){
        S error;
        if(updater.restart.poll(error)){KillTimer(win,12);DestroyWindow(win);return;}
        if(!error.empty()){
            updater.status=error;updater.task.reset();updateControls();
            SetTimer(win,12,60000,nullptr);msg(error,true);
        }
        return;
    }
    if(updater.worker.joinable()){
        bool success=updater.poll();
        if(success&&!updater.restoring){
            if(updater.tag!=opts.skippedRelease)opts.skippedRelease.clear();
            if(updater.tag!=opts.deferredRelease||updates::remindDue(opts,updates::utcMinute())){
                opts.remindMinute=0;opts.deferredRelease.clear();
            }
            opts.lastUpdateCheck=updates::utcHour();save();
            if(updater.ready()&&((page!=6&&page!=13)||!IsWindowVisible(win))){
                auto notice=ni;notice.uFlags=NIF_INFO;notice.dwInfoFlags=NIIF_INFO|NIIF_RESPECT_QUIET_TIME;
                lstrcpynW(notice.szInfoTitle,L"S-Keys  ·  Có bản cập nhật",64);
                S message=L"Đã tải "+updater.task->package.release.name()+L". Mở Hỗ trợ để xem và xác nhận cài đặt.";
                lstrcpynW(notice.szInfo,message.c_str(),256);Shell_NotifyIconW(NIM_MODIFY,&notice);
            }
        }
        updateControls();if(updater.worker.joinable())return;
    }
    SetTimer(win,12,60000,nullptr);
    auto now=GetTickCount64();
    if(!popupActive&&now-lastKey>=2500&&now>=updater.nextTry&&!updater.ready()&&
       (updates::due(opts,updates::utcHour())||updates::remindDue(opts,updates::utcMinute())))checkUpdate(false);
}
inline void UI::installUpdate(){
    if(testing||updater.busy()||!updater.ready())return;
    if(setupProcess){msg(L"Hãy đợi thao tác TSF hoàn tất rồi thử lại.",true);return;}
    if(integrityBand(GetCurrentProcess())!=2){
        msg(L"Hãy mở S-Keys bằng quyền người dùng thông thường trước khi cài bản cập nhật.",true);return;
    }
    auto& package=updater.task->package;
    const auto& release=package.release;
    S prompt=(package.rollback?L"Khôi phục S-Keys ":L"Cài S-Keys ")+release.name()+L" và mở lại bộ gõ?\n\nBản đang dùng  ·  "+version()+
        (package.rollback?L"\nNguồn  ·  Bản sao trên máy đã đối chiếu SHA-256\n":L"\nNguồn  ·  github.com/blackcatyb/S-Keys\n")+
        (package.signedFile?L"Đã xác minh chữ ký số.":L"Tệp chưa ký số. Chỉ tiếp tục nếu bạn tin cậy nguồn phát hành.")+
        L"\n\nSHA-256\n"+wide(release.digest.data(),int(release.digest.size()))+
        L"\n\nCấu hình và từ điển cá nhân được giữ nguyên.";
    updater.prompt=true;
    bool consent=ask(prompt);
    updater.prompt=false;
    if(!consent||!IsWindow(win))return;
    opts.lastUpdateCheck=updates::utcHour();opts.skippedRelease.clear();opts.deferredRelease.clear();opts.remindMinute=0;
    if(!saveNow(opts)){saveError();return;}
    auto error=updater.restart.start(package);
    if(!error.empty()){updater.task.reset();updater.status=error;updateControls();msg(error,true);return;}
    updater.status=L"Đang mở bản mới…";updateControls();SetTimer(win,12,100,nullptr);
}
} // namespace sk
