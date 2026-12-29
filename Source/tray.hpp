#pragma once
#include "visual.hpp"
namespace sk {
// Read the original transparent logo from the same Windows icon group as the title bar.
inline IStream* trayArtwork(HINSTANCE module){
    auto group=FindResourceW(module,MAKEINTRESOURCEW(10),RT_GROUP_ICON);
    if(!group)return nullptr;
    auto bytes=(BYTE*)LockResource(LoadResource(module,group));
    if(!bytes)return nullptr;
    int id=LookupIconIdFromDirectoryEx(bytes,TRUE,96,96,LR_DEFAULTCOLOR);
    auto res=FindResourceW(module,MAKEINTRESOURCEW(id),RT_ICON);
    if(!res)return nullptr;
    auto png=LockResource(LoadResource(module,res));
    IStream* stream=nullptr;ULONG used=0,n=SizeofResource(module,res);
    if(!png||FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)))return nullptr;
    if(FAILED(stream->Write(png,n,&used))||used!=n||FAILED(stream->Seek({},STREAM_SEEK_SET,nullptr))){
        stream->Release();return nullptr;
    }
    return stream;
}
inline HICON makeTray(int mode,int size){
    using namespace Gdiplus;
    HICON icon=nullptr;
    Bitmap bitmap(size,size,PixelFormat32bppPARGB);
    {
        Graphics g(&bitmap);
        g.Clear(Color(0,0,0,0));
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.ScaleTransform(size/64.f,size/64.f);
        SolidBrush white(Color(255,255,255));
        SolidBrush badge(mode==1?Color(13,84,194):mode==0?Color(177,61,9):Color(75,82,99));
        auto tile=[&](int x,int y,int w,int h,int d,SolidBrush& fill){
            GraphicsPath p;
            p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);
            p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);
            p.CloseFigure();g.FillPath(&fill,&p);
        };
        tile(0,0,41,41,14,white);
        Com<IStream> source;source.ptr=trayArtwork(GetModuleHandleW(nullptr));
        if(source.ptr){
            Bitmap png(source.ptr);
            if(png.GetLastStatus()==Ok)g.DrawImage(&png,1,1,38,38);
        }
        tile(19,16,45,48,13,badge);
        // Grid-aligned strokes stay distinct at 16 px, including without color.
        if(mode==1){
            PointF path[]={{23,24},{33,24},{41.5f,47},{50,24},{60,24},{47,56},{36,56}};
            g.FillPolygon(&white,path,7);
        }else if(mode==0){
            g.FillRectangle(&white,28,24,9,32);
            for(int y:{24,36,48})g.FillRectangle(&white,36,y,y==36?17:20,8);
        }else{
            g.FillRectangle(&white,26,24,32,8);
            g.FillRectangle(&white,37,32,10,24);
        }
    }
    if(bitmap.GetHICON(&icon)!=Ok||!icon)
        return (HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(10),IMAGE_ICON,size,size,0);
    return icon;
}
}
