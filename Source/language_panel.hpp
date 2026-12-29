#pragma once
namespace sk {
inline bool UI::chooseReading(){
    // apply(..., true) verifies the original text and target before writing.
    // Never learn from a rejected edit or a field limited to composition.
    const S key=smart()?session.learnableLanguage(opts,lex):S{};
    auto change=session.restoreKeys(opts);
    bool changed=change.handle&&change.from!=change.to;
    if(!apply(change,true))return false;
    if(changed&&!key.empty()&&session.pass){
        opts.wordLanguages[key]=low(change.to)==key?L"e":L"v";
        learningDirty=true;
        if(!testing)SetTimer(win,9,300,nullptr);
    }
    return true;
}
inline bool UI::languageDirty(){
    return page==12&&(low(trim(get(LanguageKey)))!=selectedLanguage||choice(LanguageChoice)!=selectedChoice);
}
inline void UI::chooseLanguage(int index){
    if(index<0||index>=(int)languageRows.size())index=-1;
    selectedLanguage=index<0?L"":languageRows[index];
    auto found=opts.wordLanguages.find(selectedLanguage);
    selectedChoice=found!=opts.wordLanguages.end()&&lower(found->second[0])==L'v'?1:0;
    bool prior=editing;editing=true;
    SendMessageW(child(LanguageList),LB_SETCURSEL,index,0);
    write(LanguageKey,selectedLanguage);
    SendMessageW(child(LanguageChoice),CB_SETCURSEL,selectedChoice,0);
    EnableWindow(child(LanguageSearch),TRUE);
    EnableWindow(child(LanguageList),TRUE);
    EnableWindow(child(LanguageRemove),index>=0);
    write(LanguageSave,index>=0?L"Lưu thay đổi":L"Thêm từ");
    write(LanguageStatus,index>=0?L"Lưu để ghim cách gõ. Shift + Esc sẽ không thay đổi từ đã ghim.":
        L"Nhập từ bằng phím gốc, ví dụ now. Chọn giữ nguyên hoặc ghép dấu tiếng Việt.");
    editing=prior;
}
inline void UI::listLanguages(const S&key){
    S query=low(trim(get(LanguageSearch)));
    HWND list=child(LanguageList);
    SendMessageW(list,WM_SETREDRAW,FALSE,0);SendMessageW(list,LB_RESETCONTENT,0,0);
    languageRows.clear();
    int index=-1;
    for(const auto&[raw,mode]:opts.wordLanguages){
        bool vietnamese=lower(mode[0])==L'v';
        S display=vietnamese?compose(raw,Telex,opts.modern):raw;
        if(!query.empty()&&raw.find(query)==S::npos&&display.find(query)==S::npos)continue;
        S text=L"  "+raw+L"   →   "+display+(vietnamese?L"     ·     Tiếng Việt":L"     ·     Tiếng Anh")+
            (mode==caps(mode)?L"     ·     Đã ghim":L"     ·     Đã nhớ");
        if(SendMessageW(list,LB_ADDSTRING,0,(LPARAM)text.c_str())<0)continue;
        if(raw==key)index=(int)languageRows.size();
        languageRows.push_back(raw);
    }
    SendMessageW(list,WM_SETREDRAW,TRUE,0);InvalidateRect(list,nullptr,TRUE);
    chooseLanguage(index);
}
inline void UI::commitLanguage(bool remove){
    S raw=low(trim(get(LanguageKey)));
    Options next=opts;
    if(remove){
        if(selectedLanguage.empty()||languageDirty())return;
        if(!testing&&!ask(L"Xóa lựa chọn cho “"+selectedLanguage+L"” và trở về nhận diện tự động?"))return;
        next.wordLanguages.erase(selectedLanguage);
    }else{
        if(!validLanguageKey(raw)){
            write(LanguageStatus,L"Dùng 2–32 chữ cái A–Z. Giữ riêng ww và các phím ghép dấu cơ bản.");return;
        }
        if(raw!=selectedLanguage&&opts.wordLanguages.count(raw)){
            write(LanguageStatus,L"Từ này đã có trong danh sách. Chọn Làm mới rồi chọn đúng dòng để sửa.");return;
        }
        if(!selectedLanguage.empty())next.wordLanguages.erase(selectedLanguage);
        if(next.wordLanguages.size()>=maxLanguageWords){
            write(LanguageStatus,L"Đã đủ 2.000 từ. Xóa một lựa chọn trước khi thêm.");return;
        }
        next.wordLanguages[raw]=choice(LanguageChoice)==1?L"V":L"E";
    }
    if(!testing&&!saveNow(next)){
        write(LanguageStatus,L"Không lưu được cấu hình. Danh sách cũ vẫn được giữ.");return;
    }
    opts=std::move(next);reset();
    editing=true;write(LanguageSearch,L"");editing=false;
    listLanguages(remove?S{}:raw);
    write(LanguageStatus,remove?L"Đã xóa lựa chọn. Từ này sẽ được nhận diện tự động.":
        opts.detectEnglish?L"Đã lưu và ghim cách gõ cho “"+raw+L"”.":
        L"Đã lưu. Bật Tự nhận diện tiếng Anh trong Gợi ý để áp dụng.");
}
inline void UI::languagePage(){
    box(SentenceMode,L"Nhận diện Anh – Việt theo ngữ cảnh cả câu",opts.sentenceLanguage,224,116);
    box(RememberWord,L"Ghi nhớ lựa chọn khi nhấn Shift + Esc trước dấu cách",opts.rememberLanguage,224,151);
    label(L"Chỉ lưu từ đã chọn và ngôn ngữ. Tắt ghi nhớ vẫn giữ các từ đã lưu.",224,186,591,27,14,MUTED);
    label(L"Tìm từ",224,224,74,29,15,INK,true);
    edit(LanguageSearch,L"",300,220,348,30,false,false);
    button(LanguageNew,L"Làm mới",663,217,152,36);
    add(LanguageList,L"LISTBOX",L"",224,266,591,113,WS_TABSTOP|WS_VSCROLL|LBS_NOINTEGRALHEIGHT|LBS_NOTIFY,WS_EX_CLIENTEDGE);
    label(L"Chuỗi phím",224,392,273,24,15,INK,true);
    label(L"Cách gõ ưu tiên",526,392,289,24,15,INK,true);
    edit(LanguageKey,L"",224,421,282,30,false,false);
    combo(LanguageChoice,{L"Tiếng Anh  ·  Giữ nguyên",L"Tiếng Việt  ·  Ghép dấu"},0,526,420,289);
    add(LanguageStatus,L"STATIC",L"",224,463,591,48,SS_LEFT|SS_NOPREFIX);
    button(LanguageBack,L"Quay lại",224,521,150);
    button(LanguageRemove,L"Xóa từ",426,521,160);
    button(LanguageSave,L"Thêm từ",601,521,214);
    listLanguages();
}
}
