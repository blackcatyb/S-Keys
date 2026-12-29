// Draw the real HICONs on both taskbar backgrounds at native sizes.
#include "../desktop.hpp"
#include "../tray.hpp"
#include <iostream>
using namespace sk;
int main(){
    PaintRuntime graphics;
    HDC dc=CreateCompatibleDC(nullptr);
    BITMAPINFO info{};auto& b=info.bmiHeader;b.biSize=sizeof(b);b.biWidth=520;b.biHeight=-200;
    b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;b.biSizeImage=520*200*4;
    void* pixels=nullptr;
    auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    auto prev=SelectObject(dc,bmp);
    bool ok=true;
    for(int row=0;row<2;row++){
        RECT area={0,row*100,520,row*100+100};
        SetDCBrushColor(dc,row?RGB(25,34,49):RGB(241,245,250));
        FillRect(dc,&area,(HBRUSH)GetStockObject(DC_BRUSH));
        int x=17;
        for(int dim:{16,24,64}){
            for(int i:{1,0,2}){
                auto icon=makeTray(i,dim);
                int y=row*100+(100-dim)/2;
                ok=ok&&icon&&DrawIconEx(dc,x,y,icon,dim,dim,0,nullptr,DI_NORMAL);
                DestroyIcon(icon);x+=dim+16;
            }
            x+=12;
        }
    }
    GdiFlush();BITMAPFILEHEADER head{};head.bfType=0x4d42;head.bfOffBits=sizeof(head)+sizeof(b);head.bfSize=head.bfOffBits+b.biSizeImage;
    std::ofstream out("tmp/build/tray.bmp",std::ios::binary);
    out.write((const char*)&head,sizeof(head));out.write((const char*)&b,sizeof(b));out.write((const char*)pixels,b.biSizeImage);
    SelectObject(dc,prev);DeleteObject(bmp);DeleteDC(dc);
    std::cout<<"Tray renders = "<<(ok?18:0)<<std::endl;
    return ok&&out?0:1;
}
