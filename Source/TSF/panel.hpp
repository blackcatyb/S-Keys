#pragma once
namespace sk {
inline void UI::clearTip(){
    if(tipThread){
        RemovePropW(win,tsf::owner);RemovePropW(win,tsf::field);RemovePropW(win,tsf::flags);
        tipThread=tipFlags=0;tipField=nullptr;
        reset();
    }
}
inline bool UI::syncTip(){
    auto state=checker.status(current);
    if(outputCode!=Encoding::Unicode||!enabled||local||!external||profile==L"E"||app==L"excel.exe"||isCad(app)||checker.surface(current)==Editor::Docs||
        !tsf::ownsFocus(current.top)||!eligible(current)||state==FieldState::Protected||
        state==FieldState::ReadOnly||state==FieldState::Selection){
        clearTip();return false;
    }
    unsigned cfg=tsf::Enabled|(unsigned)opts.mode;
    if(opts.modern)cfg|=tsf::ModernAccent;
    if(!opts.detectEnglish)cfg|=tsf::NoEnglish;
    if(!opts.sentenceLanguage)cfg|=tsf::NoSentence;
    if(state!=FieldState::Plain&&state!=FieldState::Typing)cfg|=tsf::NeedScope;
    if(state==FieldState::Plain&&profile==L"V"&&opts.autoFix&&opts.automatic.empty()&&opts.ignore.empty()
       &&opts.preserve.empty()&&opts.preferences.empty()&&opts.paused.empty())cfg|=tsf::Correct;
    DWORD thread=tsf::threadOf(current.top);
    if(thread==tipThread&&cfg==tipFlags&&current.field==tipField)return true;
    clearTip();reset();
    // Publish only mode bits and the identity of the foreground editor, with
    // owner set last. No strings, history, or personal pairs cross processes.
    tipThread=thread;tipFlags=cfg;tipField=current.field;
    if(!SetPropW(win,tsf::field,tipField)||!SetPropW(win,tsf::flags,(HANDLE)(ULONG_PTR)cfg)||
       !SetPropW(win,tsf::owner,(HANDLE)(ULONG_PTR)thread)){clearTip();return false;}
    return true;
}
inline void UI::diagnose(bool usingTip){
    if(app.empty()||app==L"explorer.exe"||app==L"searchapp.exe"||app==L"startmenuexperiencehost.exe"||
        app==L"s-keys.exe"||app==L"shellexperiencehost.exe"||app==L"applicationframehost.exe")return;
    S reason;
    if(!enabled)reason=L"Chế độ tiếng Anh đang bật.";
    else if(access==AccessLevel::Higher)reason=higherAccessNote;
    else if(profile==L"E")reason=isCad(app)?L"Bỏ qua vùng lệnh, bản vẽ hoặc vùng bị tắt.":L"Đã tắt theo ứng dụng hoặc vùng nhập.";
    else if(!keyboard)reason=L"Chưa nhận được kết nối bàn phím.";
    else if(app==L"excel.exe")reason=cell()?L"Excel đang nhập chữ vào ô mới.":L"Chờ nhập mới bằng chữ cái. Bỏ qua công thức và F2.";
    else if(usingTip)reason=(tipFlags&tsf::NeedScope)?L"TSF chờ ứng dụng xác nhận loại ô nhập.":L"TSF được chọn cho ô văn bản.";
    else switch(checker.status(current)){
        case FieldState::Protected:reason=L"Bỏ qua trường được bảo vệ.";break;
        case FieldState::ReadOnly:reason=L"Trường chỉ đọc hoặc chưa xác nhận được quyền sửa.";break;
        case FieldState::Selection:reason=app==L"ustation.exe"?L"Đã chọn chữ trong V8i. Gõ để thay phần đã chọn.":L"Tạm dừng khi văn bản đang được chọn.";break;
        case FieldState::Plain:{
            auto kind=checker.surface(current);
            S site=kind==Editor::Docs?L"Google Docs":kind==Editor::Zalo?L"Zalo Web":kind==Editor::ChatGPT?L"ChatGPT":L"";
            if(microText(current,app)||microNative(current,app)||microCandidate(current,app)){
                if(kind==Editor::MicroAutomation)reason=L"MicroStation V8i · Đang nhập Unicode qua Windows UI Automation.";
                else if(microDirect||!opts.pasteUnicode(true,false))reason=L"MicroStation V8i · Đang nhập trực tiếp.";
                else if(clipboardUsed)reason=L"MicroStation V8i · Đã dán chữ Unicode qua clipboard.";
                else reason=opts.unicodeClipboard?L"MicroStation V8i · Clipboard Unicode chung.":L"MicroStation V8i · Tự bật clipboard Unicode cho ô soạn chữ.";
            }
            else if(!site.empty())reason=site+(profile==L"G"?L" · Chỉ gõ tiếng Việt.":opts.autoFix?L" · Gõ tiếng Việt và tự sửa khi nhấn Space.":L" · Đang tắt tự sửa.");
            else reason=profile==L"G"?L"Chỉ gõ tiếng Việt theo cài đặt ứng dụng.":L"Sẵn sàng gõ tiếng Việt bằng bộ gõ thường.";
            break;
        }
        case FieldState::Typing:reason=L"Chỉ gõ tiếng Việt. Đã tắt tự sửa ở ô địa chỉ.";break;
        case FieldState::Waiting:return;
        default:reason=microText(current,app)?L"Chưa đọc được Word Processor. Đặt con trỏ trong vùng chữ và kiểm tra quyền của hai ứng dụng.":L"Chưa nhận diện được ô có thể nhập văn bản.";
    }
    S status=app.substr(0,42)+L"   ·   "+reason;
    if(lastStatus!=status){lastStatus=status;if(page==10||page==11)write(LastApp,status);}
}
inline void UI::tipPage(){
    label(L"Ứng dụng gần nhất",224,122,310,27,17,ACCENT,true);
    button(Reconnect,L"Kết nối lại bàn phím",596,114,219);
    add(LastApp,L"STATIC",external?lastStatus:L"Đang tắt gõ trong ứng dụng khác.",224,161,588,50,SS_LEFT|SS_NOPREFIX);
    label(L"Xem cách nhập đã lưu trong Phương thức nhập. Không lưu nội dung kiểm tra.",224,213,590,27,14,MUTED);
    label(L"Text Services Framework   ·   Thử nghiệm",224,266,588,27,17,ACCENT,true);
    label(tsf::statusText(64)+L"          "+tsf::statusText(32),224,305,588,26,15,INK,true);
    label(L"TSF giúp S-Keys sửa chữ trực tiếp trong ô tương thích. Cần quyền quản trị để cài hoặc gỡ. Bản thử chưa ký số. Sau khi cài, chọn S-Keys bằng Win + Space và giữ S-Keys chạy ở khay.",224,346,590,78,15,INK);
    add(TSFInfo,L"STATIC",setupProcess?L"Đang chờ Windows…":tipNote,224,435,591,68,SS_LEFT);
    button(TSFBack,L"Quay lại",224,521,131);
    button(TSFRemove,L"Gỡ TSF",506,521,140);
    button(TSFInstall,L"Cài TSF",658,521,157);
    EnableWindow(child(TSFRemove),!setupProcess);EnableWindow(child(TSFInstall),!setupProcess);
}
inline void UI::requestTip(bool install){
    if(testing||setupProcess)return;
    if(!ask(install?L"Cài TSF thử nghiệm 32 và 64 bit cho máy này? Windows sẽ yêu cầu quyền quản trị. Bản thử chưa ký số.":
        L"Gỡ đăng ký TSF của S-Keys cho máy này? Từ điển và cấu hình cá nhân vẫn được giữ."))return;
    installing=install;setupProcess=tsf::request(win,install);
    if(!setupProcess)tipNote=L"Chưa chạy được trình cài đặt hoặc bạn đã hủy yêu cầu.";
    else SetTimer(win,6,250,nullptr);
    show(10);
}
inline void UI::checkTip(){
    if(!setupProcess||WaitForSingleObject(setupProcess,0)!=WAIT_OBJECT_0)return;
    KillTimer(win,6);DWORD code=1;GetExitCodeProcess(setupProcess,&code);
    CloseHandle(setupProcess);setupProcess=nullptr;
    if(!code)tipNote=installing?L"Đã cài. Hãy mở lại ứng dụng và chọn bàn phím S-Keys của tiếng Việt.":L"Đã gỡ TSF. Hãy mở lại ứng dụng đang dùng.";
    else if(code==ERROR_SHARING_VIOLATION)tipNote=L"Đã gỡ đăng ký. Hãy đóng ứng dụng đang dùng thư viện rồi chọn Gỡ TSF lần nữa.";
    else if(code==ERROR_ALREADY_EXISTS)tipNote=L"Đã có bản khác. Hãy gỡ bằng đúng EXE đã cài bản đó trước.";
    else tipNote=L"Chưa hoàn tất. Mã lỗi "+numberText((int)code)+L". Kiểm tra quyền quản trị và trạng thái hai thư viện.";
    if(page==10)show(10);
}
}
