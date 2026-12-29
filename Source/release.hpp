#pragma once
#include "storage.hpp"
#include <array>
#include <charconv>
#include <string_view>
#include <stdexcept>

namespace sk::updates {
using Bytes=std::vector<unsigned char>;
using Version=std::array<unsigned,3>;
using View=std::string_view;
inline constexpr size_t maxPayload=64*1024*1024;
inline constexpr size_t maxMetadata=1024*1024;
inline constexpr auto latest=L"https://api.github.com/repos/blackcatyb/S-Keys/releases/latest";
inline constexpr auto releases=L"https://github.com/blackcatyb/S-Keys/releases";
inline bool parseVersion(View text,Version& v){
    for(int i=0;i<3;++i){
        auto pos=text.find('.');
        if((pos==View::npos)!=(i==2))return false;
        auto part=text.substr(0,pos);
        if(part.empty()||part.size()>4||(part.size()>1&&part.front()=='0'))return false;
        unsigned n=0;
        for(char c:part){if(c<'0'||c>'9')return false;n=n*10+c-'0';}
        v[i]=n;
        if(i!=2)text.remove_prefix(pos+1);
    }
    return true;
}
struct Release {
    Version value{};
    std::string tag,digest;
    S notes;
    unsigned size=0;
    S name()const{return wide(tag.c_str(),int(tag.size()));}
    S url()const{return S(releases)+L"/download/"+name()+L"/S-Keys.exe";}
    bool newer(View current=SK_VERSION)const{
        Version installed{};
        return parseVersion(current,installed)&&value>installed;
    }
};

// Parse the bounded response as structured JSON. In particular, text in the
// release notes and unrelated assets must never override the selected fields.
class Json {
    View s;
    size_t i=0;
    static void need(bool ok){if(!ok)throw std::invalid_argument("release metadata");}
    char head()const{return i<s.size()?s[i]:0;}
    void ws(){while(head()==' '||head()=='\r'||head()=='\n'||head()=='\t')++i;}
    bool take(char c){if(head()!=c)return false;++i;return true;}
    bool digit(){if(head()<'0'||head()>'9')return false;++i;return true;}
    void digits(){need(digit());while(digit()){}}
    unsigned codeUnit(){
        unsigned val=0;
        for(int n=0;n<4;n++){
            char a=head();need(a!=0);++i;
            auto x=View("0123456789abcdefABCDEF").find(a);
            need(x!=View::npos);val=16*val+(x>=16?x-6:x);
        }
        return val;
    }
    std::string str(){
        need(take('"'));std::string result;
        while(!take('"')){
            need((unsigned char)head()>=32);
            if(!take('\\')){result+=s[i++];continue;}
            char c=head();need(c!=0);++i;
            if(c=='u'){
                auto val=codeUnit();
                S decoded(1,wchar_t(val));
                if(val>=0xd800&&val<=0xdbff){
                    need(take('\\')&&take('u'));
                    auto trail=codeUnit();need(trail>=0xdc00&&trail<=0xdfff);
                    decoded+=wchar_t(trail);
                }else{
                    need(val<0xdc00||val>0xdfff);
                }
                result+=utf8(decoded);
            }else{
                auto index=View("\"\\/bfnrt").find(c);
                need(index!=View::npos);
                result+="\"\\/\b\f\n\r\t"[index];
            }
        }
        return result;
    }
    void skip(int depth){
        need(depth<32);ws();
        if(head()=='"'){str();return;}
        if(head()=='{'||head()=='['){
            bool object=take('{');if(!object)++i;
            char close=object?'}':']';ws();if(take(close))return;
            do{
                ws();if(object){str();ws();need(take(':'));}
                skip(depth+1);ws();
            }while(take(','));
            need(take(close));return;
        }
        for(auto token:{"true","false","null"}){
            if(s.substr(i,strlen(token))==token){i+=strlen(token);return;}
        }
        take('-');if(!take('0'))digits();
        if(take('.'))digits();
        if(take('E')||take('e')){if(!take('+'))take('-');digits();}
    }
    View slice(){ws();auto start=i;skip(0);return s.substr(start,i-start);}
    void end(){ws();need(i==s.size());}
public:
    explicit Json(View text):s(text){}
    std::map<std::string,View> object(){
        ws();need(take('{'));ws();std::map<std::string,View> fields;
        if(!take('}')){
            do{
                ws();auto key=str();ws();need(take(':'));
                need(fields.size()<256&&fields.emplace(key,slice()).second);ws();
            }while(take(','));
            need(take('}'));
        }
        end();return fields;
    }
    std::vector<View> array(){
        ws();need(take('['));ws();std::vector<View> items;
        if(!take(']')){
            do{need(items.size()<256);items.push_back(slice());ws();}while(take(','));
            need(take(']'));
        }
        end();return items;
    }
    std::string text(){auto t=str();end();return t;}
};
inline bool parseRelease(View json,Release& out){
    if(json.empty()||json.size()>maxMetadata)return false;
    try{
        auto root=Json(json).object();
        if(root.at("draft")!="false"||root.at("prerelease")!="false")return false;
        Release r;r.tag=Json(root.at("tag_name")).text();
        if(root.count("body")&&root.at("body")!="null"){
            auto body=Json(root.at("body")).text();
            r.notes=wide(body.data(),int(body.size()));
        }
        if(r.tag.empty()||r.tag[0]!='v'||!parseVersion(View(r.tag).substr(1),r.value))return false;
        for(auto item:Json(root.at("assets")).array()){
            auto asset=Json(item).object();
            if(Json(asset.at("name")).text()!="S-Keys.exe")continue;
            if(r.size||Json(asset.at("state")).text()!="uploaded"||
               Json(asset.at("browser_download_url")).text()!=utf8(r.url()))return false;
            auto size=asset.at("size");
            auto last=size.data()+size.size();
            auto parsed=std::from_chars(size.data(),last,r.size);
            if(parsed.ec!=std::errc{}||parsed.ptr!=last||!r.size||r.size>maxPayload)return false;
            auto hash=Json(asset.at("digest")).text();
            if(hash.size()!=71||hash.substr(0,7)!="sha256:"||
               hash.find_first_not_of("0123456789abcdef",7)!=std::string::npos)return false;
            r.digest=hash.substr(7);
        }
        if(!r.size)return false;
        out=std::move(r);return true;
    }catch(const std::exception&){return false;}
}
} // namespace sk::updates
