#pragma once
// UI methods for the learned-pair editor. Only exact personal pairs use @from>to.
namespace sk {
// Only compose the active edit box. Never autocorrect or train from the editor itself.
struct PairInput { S keys,shown; };
static LRESULT CALLBACK pairInput(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data){
    auto& state=*(PairInput*)data;
    if(m==WM_NCDESTROY){
        RemoveWindowSubclass(h,pairInput,id);delete &state;
        return DefSubclassProc(h,m,w,l);
    }
    if(m==WM_SETFOCUS||m==WM_KILLFOCUS||m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN||m==WM_SETTEXT||
       m==WM_PASTE||m==WM_CUT||m==WM_UNDO||m==WM_CLEAR||
       (m==WM_KEYDOWN&&(w==VK_CONTROL||w==VK_DELETE||w==VK_HOME||w==VK_END||(w>=VK_LEFT&&w<=VK_DOWN))))state={};
    if(m==WM_CHAR){
        wchar_t c=(wchar_t)w;
        if(u->enabled&&w<128&&((lower(c)!=upper(c))||(u->opts.mode==VNI&&number(c)))&&state.keys.size()<28){
            DWORD a=0,b=0;SendMessageW(h,EM_GETSEL,(WPARAM)&a,(LPARAM)&b);
            S text=u->get((int)id);
            if(a!=b||a<state.shown.size()||b>text.size()||text.compare(a-state.shown.size(),state.shown.size(),state.shown))state={};
            S keys=state.keys+c,shown=u->opts.detectEnglish&&u->lex.english.contains(low(keys))?keys:compose(keys,u->opts.mode,u->opts.modern);
            if(text.size()-(b-a)-state.shown.size()+shown.size()<=28){
                SendMessageW(h,EM_SETSEL,a-state.shown.size(),b);
                SendMessageW(h,EM_REPLACESEL,TRUE,(LPARAM)shown.c_str());
                state={keys,shown};return 0;
            }
        }
        state={};
    }
    return DefSubclassProc(h,m,w,l);
}
inline bool UI::lessonDirty(){
    return page==8&&!selectedLesson.empty()&&(get(LearnFrom)!=lessonFrom||get(LearnTo)!=lessonTo);
}
inline void UI::chooseLesson(int at){
    if(at<0||at>=(int)lessonRows.size())at=-1;
    selectedLesson=at<0?L"":lessonRows[at];lessonFrom.clear();lessonTo.clear();
    Lexicon::parseLesson(selectedLesson,lessonFrom,lessonTo);
    SendMessageW(child(LearnList),LB_SETCURSEL,at,0);
    write(LearnFrom,lessonFrom);write(LearnTo,lessonTo);
    EnableWindow(child(LearnList),TRUE);EnableWindow(child(LearnFilter),TRUE);
    for(int id:{LearnFrom,LearnTo,LearnDelete,LearnSave,LearnRevert})EnableWindow(child(id),at>=0);
    EnableWindow(child(LearnPause),at>=0);EnableWindow(child(LearnUndo),!deletedKey.empty());
    write(LearnPause,opts.paused.count(selectedLesson)?L"Bật lại":L"Tạm dừng");
    write(LearnStatus,at<0?L"Chưa có cặp phù hợp. Khi bạn xác nhận gợi ý, các lỗi đủ điều kiện sẽ xuất hiện ở đây.":
          L"Giữ nguyên số lần xác nhận khi lưu. Với cụm hai tiếng, giữ nguyên tiếng đầu ở cả hai ô.");
}
inline void UI::listLessons(S selectKey){
    S query=strip(low(trim(get(LearnFilter))));
    auto list=child(LearnList);
    SendMessageW(list,WM_SETREDRAW,FALSE,0);
    SendMessageW(list,LB_RESETCONTENT,0,0);lessonRows.clear();
    int at=0;
    for(const auto& [key,count]:opts.counts){
        S from,to;if(!Lexicon::parseLesson(key,from,to))continue;
        if(!query.empty()&&strip(from+L" "+to).find(query)==S::npos)continue;
        S label=L"  "+from+L"    →    "+to+L"      ·      "+numberText(count)+L" lần"+(opts.paused.count(key)?L"   ·   Tạm dừng":L"");
        if(SendMessageW(list,LB_ADDSTRING,0,(LPARAM)label.c_str())<0)continue;
        if(key==selectKey)at=(int)lessonRows.size();
        lessonRows.push_back(key);
    }
    SendMessageW(list,WM_SETREDRAW,TRUE,0);InvalidateRect(list,nullptr,TRUE);
    chooseLesson(at);
}
inline void UI::commitLesson(bool erase){
    if(selectedLesson.empty())return;
    if(erase&&!testing&&!ask(L"Xóa riêng cặp “"+lessonFrom+L" → "+lessonTo+L"” và số lần xác nhận của cặp này?"))return;
    Options candidate=opts;
    auto a=low(trim(get(LearnFrom))),b=low(trim(get(LearnTo)));
    if(!lex.revise(candidate,selectedLesson,a,b,erase)){
        write(LearnStatus,L"Không thể lưu. Chọn từ đúng có trong từ điển, gần với từ sai. Kiểm tra ngữ cảnh, cặp trùng hoặc từ được bảo vệ.");return;
    }
    if(!testing&&!saveNow(candidate)){
        write(LearnStatus,L"Không ghi được tệp cấu hình. Cặp cũ vẫn được giữ.");return;
    }
    if(erase){
        deletedKey=selectedLesson;deletedCount=opts.counts.at(selectedLesson);
        deletedPaused=opts.paused.count(selectedLesson)!=0;
    }
    opts=std::move(candidate);learningDirty=false;reset();
    editing=true;write(LearnFilter,L"");editing=false;
    listLessons(erase?S{}:L"@"+a+L">"+b);
    write(LearnStatus,erase?L"Đã xóa cặp đã chọn. Các cặp khác được giữ nguyên.":L"Đã lưu thay đổi và giữ nguyên số lần xác nhận.");
}
inline void UI::modifyLesson(bool undo){
    if(lessonDirty())return;
    S key=undo?deletedKey:selectedLesson;
    if(key.empty())return;
    Options next=opts;
    if(undo){
        if(next.counts.count(key)||next.counts.size()>=2000){
            write(LearnStatus,L"Không thể khôi phục vì cặp đã tồn tại hoặc danh sách đã đầy.");return;
        }
        next.counts[key]=deletedCount;
        if(deletedPaused)next.paused.insert(key);
    }else if(!next.paused.erase(key))next.paused.insert(key);
    if(!testing&&!saveNow(next)){write(LearnStatus,L"Không lưu được thay đổi. Cấu hình cũ vẫn được giữ.");return;}
    if(undo){deletedKey.clear();editing=true;write(LearnFilter,L"");editing=false;}
    opts=std::move(next);learningDirty=false;reset();listLessons(key);
    write(LearnStatus,undo?L"Đã khôi phục cặp vừa xóa, số lần xác nhận và trạng thái cũ.":
        opts.paused.count(key)?L"Đã tạm dừng tự học và tự sửa theo cặp cá nhân này.":L"Đã bật lại cặp cá nhân này.");
}
inline void UI::learnedPage(){
    label(L"Tìm cặp",224,123,82,30,15,INK,true);
    edit(LearnFilter,L"",305,121,223,29,false,false);
    button(LearnPause,L"Tạm dừng",540,118,124,36);button(LearnUndo,L"Hoàn tác xóa",676,118,139,36);
    add(LearnList,L"LISTBOX",L"",224,168,591,164,WS_TABSTOP|WS_VSCROLL|LBS_NOINTEGRALHEIGHT|LBS_NOTIFY,WS_EX_CLIENTEDGE);
    label(L"Gõ sai",224,351,260,26,15,INK,true);label(L"Sửa thành",534,351,260,26,15,INK,true);
    edit(LearnFrom,L"",224,381,280,30,false,false);edit(LearnTo,L"",534,381,281,30,false,false);
    for(int id:{LearnFrom,LearnTo}){
        SendMessageW(child(id),EM_SETLIMITTEXT,28,0);
        auto state=new PairInput;
        if(!SetWindowSubclass(child(id),pairInput,id,(DWORD_PTR)state))delete state;
    }
    add(LearnStatus,L"STATIC",L"",224,435,591,62,SS_LEFT);
    button(LearnBack,L"Quay lại",224,521,109);
    button(LearnRevert,L"Hoàn nguyên",345,521,137);
    button(LearnDelete,L"Xóa cặp",495,521,108);
    button(LearnSave,L"Lưu thay đổi",616,521,199);
    listLessons({});
}
}
