#pragma once
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

namespace sk {
using S = std::wstring;
using List = std::vector<S>;
using Table = std::map<S,S>;
using Set = std::unordered_set<S>;
inline const S lo=L"aáàảãạăắằẳẵặâấầẩẫậeéèẻẽẹêếềểễệiíìỉĩịoóòỏõọôốồổỗộơớờởỡợuúùủũụưứừửữựyýỳỷỹỵ";
inline const S up=L"AÁÀẢÃẠĂẮẰẲẴẶÂẤẦẨẪẬEÉÈẺẼẸÊẾỀỂỄỆIÍÌỈĨỊOÓÒỎÕỌÔỐỒỔỖỘƠỚỜỞỠỢUÚÙỦŨỤƯỨỪỬỮỰYÝỲỶỸỴ";
inline const S bases=L"aaaeeiooouuy";
inline bool number(wchar_t c){return c>=L'0'&&c<=L'9';}
inline wchar_t lower(wchar_t c){
    if(c>=65&&c<=90) return c+32;
    if(c==L'Đ') return L'đ';
    auto i=up.find(c); return i==S::npos?c:lo[i];
}
inline wchar_t upper(wchar_t c){
    if(c>=97&&c<=122) return c-32;
    if(c==L'đ')return L'Đ';
    auto i=lo.find(c); return i==S::npos?c:up[i];
}
inline S low(S s){for(auto& c:s)c=lower(c);return s;}
inline S caps(S s){for(auto& c:s)c=upper(c);return s;}
inline S strip(S s,bool keepCase=false){
    for(auto& c:s){
        bool big=lower(c)!=c;c=lower(c);auto j=lo.find(c);
        if(j!=S::npos)c=bases[j/6];else if(c==L'đ')c=L'd';
        if(keepCase&&big)c=upper(c);
    }return s;
}
inline bool starts(const S&s,const S&k){return s.size()>=k.size()&&!s.compare(0,k.size(),k);}
inline bool ends(const S&s,const S&k){return s.size()>=k.size()&&!s.compare(s.size()-k.size(),k.size(),k);}
inline S trim(const S& s){
    auto k=s.find_first_not_of(L" \r\n\t\ufeff");
    return k==S::npos?L"":s.substr(k,s.find_last_not_of(L" \r\n\t")-k+1);
}
inline List split(const S&s,wchar_t c=L' '){
    List v;size_t start=0;
    while(start<s.size()){
        auto f=s.find(c,start);S part=trim(s.substr(start,f-start));
        if(!part.empty())v.push_back(part);
        if(f==S::npos)break;
        start=f+1;
    }return v;
}
inline S last(const S&s){auto at=s.rfind(' ');return at==S::npos?s:s.substr(at+1);}
inline S like(S s,const S& original){
    if(s.empty()||original.empty())return s;
    if(original.size()>1&&caps(original)==original)return caps(s);
    if(lower(original[0])!=original[0])s[0]=upper(s[0]);
    return s;
}
enum Method {Telex, Simple, VNI, Plain};
inline int vowel(wchar_t c){auto i=lo.find(lower(c));return i==S::npos?-1:int(i);}
inline wchar_t mark(wchar_t c,int t){
    int i=vowel(c);return i<0?c:(lower(c)==c?lo:up)[i/6*6+t];
}
inline bool vowelAt(const S& s,size_t i){return i<s.size()&&vowel(s[i])>=0;}
inline int toneIndex(const S&s,bool modern){
    std::vector<int> p;
    for(int i=0;i<(int)s.size();i++){
        if(!vowelAt(s,i))continue;
        if(i==1&&(starts(s,L"qu")||starts(s,L"gi"))&&vowelAt(s,2))continue;
        p.push_back(i);
    }
    if(p.empty())return -1;
    for(auto it=p.rbegin();it!=p.rend();++it)if(S(L"êơ").find(s[*it])!=S::npos)return *it;
    if(p.size()>=3)return p[p.size()-2];
    if(p.size()==1||p.back()+1<int(s.size()))return p.back();
    S vs=s.substr(p.front(),2);
    if(modern&&(vs==L"oa"||vs==L"oe"||vs==L"uy"))return p.back();
    return p.front();
}
// Rebuild just the active syllable. A tone is held apart until the vowel
// nucleus and coda are known, so typing the final consonant moves it safely.
inline S composeSyllable(const S&keys,Method method,bool modern){
    if(method==Plain||keys.size()>36||keys.empty()||keys[0]==L'#'||number(keys[0]))return keys;
    const bool vni=method==VNI;
    S out;int tone=0;bool escaped=false;
    auto change=[&](int i,wchar_t symbol){out[i]=(out[i]!=lower(out[i]))?upper(symbol):symbol;};
    for(auto key:keys){
        wchar_t k=lower(key);S l=low(out);
        if(escaped){out+=key;escaped=false;continue;}
        const auto ti=(vni?S(L"012345"):S(L"zsfrxj")).find(k);
        if(ti!=S::npos&&toneIndex(l,modern)>=0){
            if(ti==0){
                bool altered=tone!=0;tone=0;
                if(!vni)for(int j=0;j<(int)l.size();j++){
                    auto un=strip(S(1,l[j]))[0];if(un!=l[j]){change(j,un);altered=true;}
                }
                if(altered)continue;
            }else if(tone==(int)ti){tone=0;out+=key;continue;}
            else{tone=int(ti);continue;}
        }
        if((vni?k==L'9':k==L'd')&&!out.empty()&&(l[0]==L'd'||l[0]==L'đ')){
            if(l[0]==L'đ'){change(0,L'd');out+=key;}else change(0,L'đ');
            continue;
        }
        if(!vni&&method==Telex&&(k==L'['||k==L']'||k==L'{'||k==L'}')){
            out+=k==L'['?L'ơ':k==L']'?L'ư':k==L'{'?L'Ơ':L'Ư';continue;
        }
        const bool roof=vni?k==L'6':k==L'a'||k==L'e'||k==L'o';
        const bool horn=vni?k==L'7'||k==L'8':k==L'w';
        if(roof||horn){
            int pos=-1;wchar_t next=0;
            for(int j=(int)l.size()-1;j>=0;--j){
                if(vowel(l[j])<0)continue;
                const wchar_t base=bases[vowel(l[j])/6];
                if(roof&&(vni||k==base)){
                    if(base==L'a')next=L'â';
                    if(base==L'e')next=L'ê';
                    if(base==L'o')next=L'ô';
                }else if(horn){
                    if(base==L'a'&&(!vni||k==L'8'))next=L'ă';
                    if(base==L'o'&&(!vni||k==L'7'))next=L'ơ';
                    if(base==L'u'&&(!vni||k==L'7')&&!(j==1&&l[0]==L'q'&&vowelAt(l,2)))next=L'ư';
                }
                if(next){pos=j;break;}
                if(j>0&&vowel(l[j-1])<0)break;
            }
            if(pos!=-1){
                if(k==L'w'&&next==L'ă'&&pos>0&&l[pos-1]==L'u'&&!(pos==2&&l[0]==L'q')){
                    change(pos-1,L'ư');continue;
                }
                bool duo=next==L'ơ'&&pos>0&&(l[pos-1]==L'u'||l[pos-1]==L'ư')&&!(pos==2&&l[0]==L'q');
                if(l[pos]==next){
                    change(pos,bases[vowel(next)/6]);
                    if(duo)change(pos-1,L'u');
                    out+=key;
                }else{
                    change(pos,next);if(duo)change(pos-1,L'ư');
                }continue;
            }
            if(k==L'w'&&method==Telex&&out.empty()){out+=key==k?L'ư':L'Ư';continue;}
        }
        if(vni&&number(k))return keys;
        if(k==L'\\'&&!vni){escaped=true;continue;}
        out+=key;
    }
    if(escaped)out+=L'\\';
    S l=low(out);
    auto uo=l.find(L"ưo");
    if(uo!=S::npos&&uo+2<l.size()){change((int)uo+1,L'ơ');l=low(out);}
    if(tone){int i=toneIndex(l,modern);if(i>=0)out[i]=mark(out[i],tone);}
    return out;
}
// Canonical input for deleting a composed letter and comparing mistakes.
inline S encode(const S&text,Method m){
    if(m==Plain)return text;
    bool v=m==VNI;S result;int tone=0;
    for(wchar_t c:text){
        wchar_t x=lower(c);int n=vowel(c);
        if(n<0){if(x==L'đ'){result+=c==x?L'd':L'D';result+=v?L'9':L'd';}else result+=c;continue;}
        int i=n/6;if(n%6)tone=n%6;
        result+=x==c?bases[i]:upper(bases[i]);
        switch(i){
            case 1:result+=v?L'8':L'w';break;
            case 2:case 4:case 7:result+=v?L'6':bases[i];break;
            case 8:case 10:result+=v?L'7':L'w';break;
        }
    }
    if(tone)result+=(v?L"012345":L"zsfrxj")[tone];
    return result;
}
inline bool plausible(const S&s){
    S l=low(s);auto first=l.find_first_of(lo),end=l.find_last_of(lo);
    if(first==S::npos)return false;
    static const Set initials={L"",L"b",L"c",L"ch",L"d",L"đ",L"g",L"gh",L"h",L"k",L"kh",L"l",L"m",L"n",L"ng",L"ngh",L"nh",L"p",L"ph",L"q",L"r",L"s",L"t",L"th",L"tr",L"v",L"x"};
    static const Set finals={L"",L"c",L"ch",L"m",L"n",L"ng",L"nh",L"p",L"t"};
    if(!initials.count(l.substr(0,first))||!finals.count(l.substr(end+1)))return false;
    for(size_t j=first;j<=end;j++)if(!vowelAt(l,j))return false;
    return end-first<=3;
}
// Only a Vietnamese syllable can use a Telex horn. In particular, do not
// apply a later tone key to a rejected W sequence (e.g. the s in "windows").
inline bool hornSyllable(const S&text,bool shortcut){
    S plain=low(text);
    for(auto&c:plain)c=mark(c,0);
    // A doubled final is still editable by the existing spelling corrector.
    if(plain.size()>=2&&plain.back()==plain[plain.size()-2]&&!vowelAt(plain,plain.size()-1))
        plain.pop_back();
    auto start=plain.find_first_of(lo),end=plain.find_last_of(lo);
    if(start==S::npos)return false;
    // An explicit mark in the last syllable also occurs in loanwords
    // written without spaces (vectơ, nitơ). Never borrow a vowel across it.
    auto previous=plain.find_last_not_of(lo,end);
    if(!shortcut&&previous!=S::npos&&start<previous){
        plain.erase(0,previous+1);end-=previous+1;start=0;
    }
    if(!plausible(plain))return false;
    if(start==1&&end>1&&(starts(plain,L"qu")||starts(plain,L"gi")))++start;
    auto nucleus=plain.substr(start,end-start+1);
    if(nucleus==L"ưo")return !shortcut; // unfinished uw + o + w
    if(shortcut&&(nucleus==L"ưi"||(nucleus==L"ươ"&&end+1==plain.size())))return false;
    if(end+1<plain.size()&&nucleus.size()>1&&nucleus!=L"ươ"&&nucleus!=L"oă"&&nucleus!=L"uă")return false;
    static const Set nuclei={L"ă",L"oă",L"uă",L"ơ",L"ơi",L"uơ",L"ư",L"ưa",L"ưi",L"ưu",L"ươ",L"ươi",L"ươu"};
    return nuclei.count(nucleus)!=0;
}
inline S compose(const S&keys,Method method,bool modern=false){
    // A numeric suffix on a W identifier is literal. Still allow an
    // explicit VNI mark directly after the first vowel (wa1 -> wá).
    if(method==VNI&&!keys.empty()&&lower(keys.front())==L'w'&&
       !(keys.size()>2&&vowelAt(keys,1)&&number(keys[2])))return keys;
    if((method!=Telex&&method!=Simple)||keys.empty()||keys.front()==L'#'||
       keys.find_first_of(L"wW")==S::npos)return composeSyllable(keys,method,modern);
    const bool shortcut=lower(keys.front())==L'w';
    if(shortcut){
        if(method==Simple)return keys;
        // Two W keys escape the shortcut, not the vowel u + horn.
        // Keep runs of three or more W keys intact, including URL prefixes.
        if(keys.size()>1&&lower(keys[1])==L'w')
            return keys.size()>2&&lower(keys[2])==L'w'?keys:keys.substr(0,1)+keys.substr(2);
    }
    auto result=composeSyllable(keys,method,modern);
    if(result==keys||keys.size()==1)return result;
    // An explicit z may have removed the horn altogether.
    if(!shortcut&&keys.find_first_of(L"zZ")!=S::npos&&plausible(result))return result;
    // A second modifier removes the mark (aw + w -> aw, uw + w -> uw).
    if(result.find_first_of(L"wW")!=S::npos&&keys.size()>2&&
       lower(keys.back())==L'w'&&lower(keys[keys.size()-2])==L'w')return result;
    return hornSyllable(result,shortcut)?result:keys;
}
} // namespace sk
