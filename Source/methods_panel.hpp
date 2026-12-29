#pragma once
namespace sk {
inline void UI::applyAccessPolicy(S& mode){
    // A lower-integrity target (e.g. Windows Search) does not block input.
    // Only notify when we actually have to suspend Vietnamese input.
    if(!enabled||mode==L"E"||access!=AccessLevel::Higher)return;
    mode=L"E";
    auto now=GetTickCount64();
    if(warningAt&&now-warningAt<(warningApp==app?300000u:30000u))return;
    warningApp=app;warningAt=now;
    if(testing||!ni.hWnd)return;
    NOTIFYICONDATAW notice{};
    notice.cbSize=sizeof(notice);notice.hWnd=win;notice.uID=ni.uID;
    notice.uFlags=NIF_INFO;notice.dwInfoFlags=NIIF_WARNING|NIIF_NOSOUND;
    lstrcpynW(notice.szInfoTitle,L"S-Keys · Khác mức quyền Windows",64);
    auto body=app.substr(0,64)+L" · "+higherAccessNote;
    lstrcpynW(notice.szInfo,body.c_str(),256);
    Shell_NotifyIconW(NIM_MODIFY,&notice);
}
inline void UI::recordMethod(const S&key,const S&route,bool verified){
    if(key.empty()||!opts.rememberInput||!validMethod(key,route))return;
    if(verified){
        lastMethod=L"Vừa xác minh "+methodLabel(route)+L" trong "+key.substr(0,key.rfind(L'|'))+L".";
        if(page==11)write(MethodStatus,lastMethod);
    }
    if(methods.observe(opts,key,route,verified)){
        // Use the existing asynchronous settings writer, never write from a hook.
        learningDirty=true;SetTimer(win,9,240,nullptr);
        if(page==11)refreshMethods();
    }
}
inline void UI::observeChange(const Change&ch,const S&key,const S&route,bool checkedBefore){
    if(key.empty()||!eligible(current)||!validMethod(key,route)){cancelAttempt();return;}
    auto now=GetTickCount64();
    // A subsequent composition already verified its input. Reuse that
    // evidence when it includes our previous output, without an extra COM call.
    if(checkedBefore&&attempt.target==current&&key==attempt.key&&now-attempt.stamp<1200&&
       !attempt.expected.empty()&&starts(encoded(ch.from),attempt.expected))
        recordMethod(attempt.key,attempt.route,true);
    cancelAttempt();
    if(ch.to.empty()||ch.to.size()>64||ch.from.empty()||ch.to==ch.from||starts(ch.to,ch.from))return;
    S expected=encoded(ch.to),original=encoded(ch.from);
    if(expected==original||expected.size()>64||original.size()>64)return;
    attempt={current,key,route,expected,original,now};
    SetTimer(win,8,95,nullptr);
}
inline void UI::checkAttempt(){
    KillTimer(win,8);
    if(attempt.key.empty()||!enabled||!external||local||!opts.rememberInput||
       profile==L"E"||!(current==attempt.target)||GetTickCount64()-attempt.stamp>1200||
       !eligible(current)||checker.status(current)!=FieldState::Plain){cancelAttempt();return;}
    if(!attempt.pending){
        attempt.pending=checker.startReceipt(current,attempt.expected,attempt.original);
        if(!attempt.pending){cancelAttempt();return;}
    }
    // Poll the background reader without blocking the keyboard message loop.
    auto result=checker.readReceipt();
    if(result==ProofResult::Pending){SetTimer(win,8,32,nullptr);return;}
    if(result==ProofResult::Delivered||result==ProofResult::Unchanged)
        recordMethod(attempt.key,attempt.route,result==ProofResult::Delivered);
    cancelAttempt();
}
inline void UI::refreshMethods(){
    if(page!=11)return;
    auto list=child(MethodList);int i=choice(MethodList);
    S selected=i>=0&&i<(int)methodList.size()?methodList[i]:S{};
    SendMessageW(list,CB_RESETCONTENT,0,0);methodList.clear();int next=0;
    for(auto&kv:opts.inputMethods){
        auto name=kv.first.substr(0,kv.first.rfind(L'|'));
        S item=name+L"  ·  "+familyLabel(kv.first)+L"  ·  "+methodLabel(kv.second);
        if(kv.first==selected)next=(int)methodList.size();
        methodList.push_back(kv.first);SendMessageW(list,CB_ADDSTRING,0,(LPARAM)item.c_str());
    }
    if(methodList.empty())SendMessageW(list,CB_ADDSTRING,0,(LPARAM)L"Chưa có phương thức đã lưu");
    SendMessageW(list,CB_SETCURSEL,next,0);
    EnableWindow(list,!methodList.empty());EnableWindow(child(ForgetMethod),!methodList.empty());
    write(MethodStatus,!opts.rememberInput?L"Đã tạm dừng ghi nhớ. Các mục đã lưu vẫn được giữ.":
          lastMethod.empty()?L"Chưa xác minh cách nhập nào trong phiên này.":lastMethod);
}
inline void UI::beginEditorCheck(){
    if(probeUntil){probeUntil=0;checker.requestProbe(false);editorStatus=L"Đã dừng kiểm tra.";}
    else if(!enabled||!external)editorStatus=L"Chọn chế độ V và bật Gõ trong ứng dụng khác trước khi kiểm tra.";
    else if(appMode(opts,L"ustation.exe")==L"E")editorStatus=L"Đang tắt gõ cho ustation.exe. Kiểm tra ngoại lệ ứng dụng.";
    else{
        probeUntil=GetTickCount64()+60000;checker.requestProbe(true);
        editorStatus=L"Trong 60 giây, đặt con trỏ vào Word Processor trong V8i, bỏ chọn chữ rồi quay lại đây. S-Keys không sửa bản vẽ.";
    }
    if(page==11){write(CheckEditor,probeUntil?L"Dừng kiểm tra":L"Kiểm tra Text Editor");write(CheckStatus,editorStatus);}
}
inline void UI::checkEditorResult(){
    auto sample=checker.probeResult();
    if(!probeUntil)return;
    if(sample.ready){
        S font=sample.face.empty()?L"Chưa rõ phông":sample.face.substr(0,35);
        auto flag=[](bool yes){return yes?L"sẵn sàng":L"chưa kết nối";};
        editorStatus=font+L"  ·  "+outputModes[1+int(encodingFor(font,opts.outputMode))]+L"\r\n";
        editorStatus+=S(L"Word Processor  ")+flag(sample.html)+L"    ·    UI Automation  "+flag(sample.automation)+L"\r\n";
        editorStatus+=S(L"Clipboard ")+(sample.formats?L"có định dạng tương thích":L"đang bận hoặc có định dạng không hỗ trợ");
    }else if(!enabled||!external)editorStatus=L"Đã ngừng kiểm tra vì đang tắt gõ tiếng Việt.";
    else if(app==L"ustation.exe"&&access==AccessLevel::Higher)editorStatus=higherAccessNote;
    else if(GetTickCount64()>=probeUntil)editorStatus=L"Chưa thấy ô Word Processor có thể sửa. Mở Place Text, đặt con trỏ vào vùng chữ rồi thử lại.";
    else return;
    probeUntil=0;checker.requestProbe(false);
    if(page==11){write(CheckEditor,L"Kiểm tra Text Editor");write(CheckStatus,editorStatus);}
}
inline void UI::methodsPage(){
    box(RememberInput,L"Tự chọn và ghi nhớ cách nhập theo ứng dụng",opts.rememberInput,224,119,590);
    label(L"Chỉ lưu sau hai lần xác minh. Không lưu nội dung kiểm tra.",224,155,590,26,14,MUTED);
    combo(MethodList,{},0,224,194,419);
    button(ForgetMethod,L"Quên mục này",655,194,160);
    add(MethodStatus,L"STATIC",L"",224,243,591,42,SS_LEFT|SS_NOPREFIX);
    label(L"MicroStation V8i",224,300,350,30,17,ACCENT,true);
    button(CheckEditor,probeUntil?L"Dừng kiểm tra":L"Kiểm tra Text Editor",594,295,221);
    add(CheckStatus,L"STATIC",editorStatus.empty()?L"Kiểm tra phông, bảng mã và các cách kết nối với Word Processor. Không chèn chữ vào bản vẽ.":editorStatus,
        224,342,591,66,SS_LEFT|SS_NOPREFIX);
    label(L"Ô trống có thể báo phông mặc định. Đặt con trỏ vào chữ để kiểm tra.",224,407,591,23,14,MUTED);
    label(L"Ứng dụng gần nhất",224,433,590,27,15,ACCENT,true);
    add(LastApp,L"STATIC",external?lastStatus:L"Đang tắt gõ trong ứng dụng khác.",224,462,591,51,SS_LEFT|SS_NOPREFIX);
    button(MethodsBack,L"Quay lại",224,525,140);
    refreshMethods();
}
}
