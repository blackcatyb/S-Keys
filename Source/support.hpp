#pragma once
namespace sk {
inline void UI::supportPage(){
    auto info=[&](int y,S key,S value,int height=24){
        label(key,224,y,162,height,15,ACCENT,true);
        label(value,393,y,425,height,15,INK);
    };
    info(117,L"Phần mềm",L"S-Keys  ·  Bộ gõ tiếng Việt");
    info(145,L"Phiên bản",version()+L"  ·  Windows x64");
    button(UpdateCheck,L"Kiểm tra cập nhật",224,179,204);
    button(UpdateWeb,L"Xem trên GitHub",440,179,184);
    button(UpdateInstall,L"Cài và mở lại",636,179,176);
    box(UpdateAuto,L"Tự kiểm tra và tải bản mới mỗi ngày. Hỏi trước khi cài.",opts.checkUpdates,224,225,589);
    add(UpdateInfo,L"STATIC",L"",224,260,591,40,SS_LEFT|SS_NOPREFIX);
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
inline void UI::updateControls(){
    if(page!=6||!child(UpdateInfo))return;
    S text=updater.status;
    if(text.empty())text=!opts.checkUpdates?L"Đã tắt kiểm tra tự động. Bạn vẫn có thể kiểm tra thủ công.":
        updates::due(opts,updates::utcHour())?L"Nguồn cập nhật  ·  github.com/blackcatyb/S-Keys":
        L"Đã kiểm tra trong 24 giờ qua. Bạn có thể kiểm tra lại bất cứ lúc nào.";
    if(get(UpdateInfo)!=text)write(UpdateInfo,text);
    EnableWindow(child(UpdateCheck),!updater.busy());
    EnableWindow(child(UpdateAuto),!updater.restart.waiting());
    ShowWindow(child(UpdateInstall),updater.ready()?SW_SHOWNOACTIVATE:SW_HIDE);
    EnableWindow(child(UpdateInstall),updater.ready()&&!updater.busy());
    InvalidateRect(child(UpdateCheck),nullptr,FALSE);
}
inline void UI::checkUpdate(bool manual){
    if(testing||updater.busy())return;
    updater.begin(manual);updateControls();
    SetTimer(win,12,300,nullptr);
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
        if(success){
            opts.lastUpdateCheck=updates::utcHour();save();
            if(updater.ready()&&(page!=6||!IsWindowVisible(win))){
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
    if(!popupActive&&now-lastKey>=2500&&now>=updater.nextTry&&updates::due(opts,updates::utcHour()))checkUpdate(false);
}
inline void UI::installUpdate(){
    if(testing||updater.busy()||!updater.ready())return;
    if(setupProcess){msg(L"Hãy đợi thao tác TSF hoàn tất rồi thử lại.",true);return;}
    if(integrityBand(GetCurrentProcess())!=2){
        msg(L"Hãy mở S-Keys bằng quyền người dùng thông thường trước khi cài bản cập nhật.",true);return;
    }
    auto& package=updater.task->package;
    const auto& release=package.release;
    S prompt=L"Cài S-Keys "+release.name()+L" và mở lại bộ gõ?\n\nBản đang dùng  ·  "+version()+
        L"\nNguồn  ·  github.com/blackcatyb/S-Keys\n"+
        (package.signedFile?L"Đã xác minh chữ ký số.":L"Tệp chưa ký số. Chỉ tiếp tục nếu bạn tin cậy nguồn phát hành.")+
        L"\n\nSHA-256\n"+wide(release.digest.data(),int(release.digest.size()))+
        L"\n\nCấu hình và từ điển cá nhân được giữ nguyên.";
    updater.prompt=true;
    bool consent=ask(prompt);
    updater.prompt=false;
    if(!consent||!IsWindow(win))return;
    if(!saveNow(opts)){saveError();return;}
    auto error=updater.restart.start(package);
    if(!error.empty()){updater.task.reset();updater.status=error;updateControls();msg(error,true);return;}
    updater.status=L"Đang mở bản mới…";updateControls();SetTimer(win,12,100,nullptr);
}
} // namespace sk
