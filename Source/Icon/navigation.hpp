#pragma once
#include <initializer_list>

namespace sk {
// Rasterize the transparent sheets once per DPI and reuse the small
// premultiplied bitmaps for both the native popup and owner-drawn controls.
struct NavigationIcons {
    enum Icon { Keyboard, Sparks, Apps, Book, Convert, Review, Settings, Help, Erase, Panel, Exit, Count };
    enum Tone { Normal, Active, Dark, LightBlue, Popup, Pressed, Tones };
    HBITMAP bitmaps[Tones][Count]{};
    int edge[Tones]{};
    bool loaded=false;
    int layoutDpi=0,popupDpi=0;
    NavigationIcons()=default;
    NavigationIcons(const NavigationIcons&)=delete;
    NavigationIcons&operator=(const NavigationIcons&)=delete;
    ~NavigationIcons(){
        for(auto&row:bitmaps)for(auto image:row)if(image)DeleteObject(image);
    }
    struct Cell { Icon icon; Gdiplus::Rect box; };
    bool load(int dpi,int menuDpi){
        if(loaded&&dpi==layoutDpi&&menuDpi==popupDpi)return true;
        // Build a complete set before retiring the old DIBs.
        NavigationIcons next;
        next.layoutDpi=dpi;next.popupDpi=menuDpi;
        if(!next.loadSheet(30,1254,1254,{
            {Keyboard,{48,48,356,356}}, {Sparks,{465,55,330,330}}, {Apps,{876,64,320,320}},
            {Book,{42,460,355,355}}, {Convert,{464,470,326,326}}, {Review,{875,458,333,333}},
            {Settings,{39,872,357,357}}, {Help,{449,869,348,348}}, {Erase,{869,876,337,337}}
        })||!next.loadSheet(31,1774,887,{
            {Panel,{80,117,724,724}}, {Exit,{1019,148,662,662}}
        }))return false;
        std::swap(bitmaps,next.bitmaps);std::swap(edge,next.edge);
        layoutDpi=dpi;popupDpi=menuDpi;
        loaded=true;return true;
    }
    bool loadSheet(int id,UINT width,UINT height,std::initializer_list<Cell> cells){
        auto resource=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
        if(!resource)return false;
        auto data=LockResource(LoadResource(nullptr,resource));
        auto length=SizeofResource(nullptr,resource);
        if(!data||!length)return false;
        IStream* stream=nullptr;
        if(FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)))return false;
        auto release=std::unique_ptr<IStream,void(*)(IStream*)>(stream,[](IStream*p){p->Release();});
        ULONG written=0;
        if(FAILED(stream->Write(data,length,&written))||written!=length||FAILED(stream->Seek({},STREAM_SEEK_SET,nullptr)))return false;
        using namespace Gdiplus;
        Bitmap atlas(stream);
        if(atlas.GetLastStatus()!=Ok||atlas.GetWidth()!=width||atlas.GetHeight()!=height)return false;
        for(int tone=0;tone<Tones;tone++){
            const COLORREF colors[]={RGB(70,89,113),RGB(0,93,203),RGB(188,205,226),RGB(150,200,255),RGB(0,91,194),RGB(255,255,255)};
            auto color=colors[tone];
            int side=edge[tone]=MulDiv(tone==Popup?17:22,tone==Popup?popupDpi:layoutDpi,96);
            ColorMatrix ink{};
            ink.m[4][0]=GetRValue(color)/255.f;ink.m[4][1]=GetGValue(color)/255.f;
            ink.m[4][2]=GetBValue(color)/255.f;ink.m[3][3]=ink.m[4][4]=1;
            ImageAttributes attr;attr.SetColorMatrix(&ink);
            for(const auto&cell:cells){
                const Icon i=cell.icon;
                if(i==Panel){
                    if(tone!=Popup&&tone!=Active&&tone!=LightBlue&&tone!=Pressed)continue;
                }else if(i==Erase){
                    if(tone!=Active&&tone!=LightBlue)continue;
                }else if(i==Keyboard||i==Sparks||i==Apps){
                    if(tone==Popup||tone==Pressed)continue;
                }else if(tone!=Popup)continue;
                BITMAPINFO info{};auto&b=info.bmiHeader;
                b.biSize=sizeof(b);b.biWidth=side;b.biHeight=-side;b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;
                void* bits=nullptr;
                auto&icon=bitmaps[tone][i];
                icon=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&bits,nullptr,0);
                if(!icon||!bits)return false;
                Bitmap bitmap(side,side,side*4,PixelFormat32bppPARGB,(BYTE*)bits);
                Graphics g(&bitmap);
                g.SetCompositingMode(CompositingModeSourceCopy);
                g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
                g.SetPixelOffsetMode(PixelOffsetModeHalf);
                auto box=cell.box;
                if(g.DrawImage(&atlas,Rect(0,0,side,side),box.X,box.Y,box.Width,box.Height,UnitPixel,&attr)!=Ok)return false;
            }
        }
        return true;
    }
    bool draw(HDC dc,Icon icon,RECT rect,bool selected,bool dark,bool pressed=false)const{
        if(!loaded)return false;
        int tone=pressed?Pressed:dark?(selected?LightBlue:Dark):(selected?Active:Normal);
        if(!bitmaps[tone][icon])return false;
        int size=edge[tone];
        HDC temp=CreateCompatibleDC(dc);
        auto old=SelectObject(temp,bitmaps[tone][icon]);
        bool done=GdiAlphaBlend(dc,(rect.left+rect.right-size)/2,(rect.top+rect.bottom-size)/2,
                                size,size,temp,0,0,size,size,{AC_SRC_OVER,0,255,AC_SRC_ALPHA});
        SelectObject(temp,old);DeleteDC(temp);return done;
    }
    void attach(HMENU menu,int id,Icon icon)const{
        if(!loaded)return;
        MENUITEMINFOW item{};item.cbSize=sizeof(item);item.fMask=MIIM_BITMAP;
        item.hbmpItem=bitmaps[Popup][icon];
        SetMenuItemInfoW(menu,id,FALSE,&item);
    }
};
}
