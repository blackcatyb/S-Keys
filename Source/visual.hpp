#pragma once
#include <objidl.h>
#include <gdiplus.h>
namespace sk {
struct PaintRuntime{
    ULONG_PTR token=0;
    PaintRuntime(){Gdiplus::GdiplusStartupInput input;Gdiplus::GdiplusStartup(&token,&input,nullptr);}
    ~PaintRuntime(){if(token)Gdiplus::GdiplusShutdown(token);}
};
inline COLORREF mix(COLORREF a,COLORREF b,int p){
    auto f=[p](int x,int y){return (x*(100-p)+y*p)/100;};
    return RGB(f(GetRValue(a),GetRValue(b)),f(GetGValue(a),GetGValue(b)),f(GetBValue(a),GetBValue(b)));
}
inline void rounded(HDC dc,RECT r,int radius,COLORREF fill,COLORREF stroke=CLR_INVALID){
    using namespace Gdiplus;
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    int x=r.left,y=r.top,w=r.right-x-1,h=r.bottom-y-1;
    if(w<=1||h<=1)return;
    int a=std::min({w,h,2*radius});
    GraphicsPath path;
    path.AddArc(x,y,a,a,180,90);path.AddArc(x+w-a,y,a,a,270,90);
    path.AddArc(x+w-a,y+h-a,a,a,0,90);path.AddArc(x,y+h-a,a,a,90,90);
    path.CloseFigure();
    Color color;color.SetFromCOLORREF(fill);SolidBrush brush(color);g.FillPath(&brush,&path);
    if(stroke!=CLR_INVALID){color.SetFromCOLORREF(stroke);Pen pen(color,1);g.DrawPath(&pen,&path);}
}
inline void glyph(HDC dc,RECT r,wchar_t symbol,int height,COLORREF color){
    HFONT f=CreateFontW(-height,0,0,0,400,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe MDL2 Assets");
    auto prev=SelectObject(dc,f);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
    DrawTextW(dc,&symbol,1,&r,DT_SINGLELINE|DT_VCENTER|DT_CENTER|DT_NOPREFIX);
    SelectObject(dc,prev);DeleteObject(f);
}
struct ControlMotion {int amount;bool over=false;};

}
