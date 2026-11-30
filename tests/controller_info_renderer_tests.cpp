#include "rayman2fix/controller_info_renderer.hpp"
#include <cstdlib>
#include <iostream>
#ifdef _WIN32
int main(){
    using namespace r2fix;
    HDC dc=CreateCompatibleDC(nullptr);
    if(!dc)return 1;
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth=kPadInfoWidth;bmi.bmiHeader.biHeight=-kPadInfoHeight;
    bmi.bmiHeader.biPlanes=1;bmi.bmiHeader.biBitCount=32;bmi.bmiHeader.biCompression=BI_RGB;
    void* bits=nullptr;
    HBITMAP bitmap=CreateDIBSection(dc,&bmi,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!bitmap || !bits){if(bitmap)DeleteObject(bitmap);DeleteDC(dc);return 2;}
    auto old=SelectObject(dc,bitmap);
    bool ok=old && old!=HGDI_ERROR;
    for(unsigned i=0;i<kPadInfoStrings.size() && ok;++i){
        for(auto family:{PadLabelFamily::generic,PadLabelFamily::xbox,PadLabelFamily::playstation}){
            const auto view=make_pad_info_view(static_cast<PadInfoLocale>(i),true,family);
            if(!draw_controller_info_preview(dc,view)){
                std::cerr<<"controller preview layout failed locale="<<i<<" family="<<unsigned(family)<<"\n";
                ok=false;break;
            }
            GdiFlush();
            if(GetPixel(dc,150,45)==GetPixel(dc,460,145)){ok=false;break;}
            // Golden shell and violet face buttons for all controller families.
            const auto grip=GetPixel(dc,607,321);
            const auto center=GetPixel(dc,460,185);
            const auto left_grip=GetPixel(dc,324,295);
            const auto right_grip=GetPixel(dc,596,295);
            if(GetRValue(left_grip)<=GetGValue(left_grip) ||
               GetRValue(right_grip)<=GetGValue(right_grip)){ok=false;break;}
            const auto face=pad_hardware_layout(family).face[0];
            const auto violet=GetPixel(dc,face.x+9,face.y);
            const auto dpad=pad_hardware_layout(family).dpad;
            const auto seat=GetPixel(dc,dpad.x+19,dpad.y+19);
            if(GetBValue(seat)<=GetRValue(seat)){ok=false;break;}
            if(GetRValue(grip)<=GetBValue(grip) || GetRValue(center)<=GetBValue(center) ||
               GetGValue(center)<=GetBValue(center) || GetBValue(violet)<=GetGValue(violet)){ok=false;break;}
        }
        if(ok)ok=draw_controller_info_preview(dc,make_pad_info_view(static_cast<PadInfoLocale>(i),false,PadLabelFamily::xbox));
    }
    if(ok){
        std::vector<PadOverlayPixel> overlay;
        ok=prepare_controller_info_overlay(make_pad_info_view(PadInfoLocale::fr,true,PadLabelFamily::playstation),overlay);
        if(ok){
            std::vector<std::uint16_t> scene(kPadInfoPixels,0xffffu);
            const auto body=overlay[145u*kPadInfoWidth+460u];
            const auto upper=overlay[150u*kPadInfoWidth+450u],lower=overlay[285u*kPadInfoWidth+460u];
            if(upper.r==lower.r&&upper.g==lower.g&&upper.b==lower.b)ok=false;
            // The approved minimal panel has no corner, header or footer art.
            const auto clear_region=[&](int x0,int y0,int x1,int y1){
                for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x){
                    const auto p=overlay[std::size_t(y)*kPadInfoWidth+x];
                    if(p.ar||p.ag||p.ab)return false;
                }
                return true;
            };
            ok=ok && clear_region(8,8,125,43) &&
                clear_region(795,8,912,43) &&
                clear_region(8,377,912,412) &&
                clear_region(345,44,575,78) &&
                overlay.size()==kPadInfoPixels && body.ar==255u && body.ag==255u && body.ab==255u &&
                !overlay[45u*kPadInfoWidth+150u].ar &&
                !overlay[15u*kPadInfoWidth+150u].ar &&
                !overlay[25u*kPadInfoWidth+355u].ar &&
                !overlay[398u*kPadInfoWidth+260u].ar &&
                overlay[321u*kPadInfoWidth+607u].ar==255u &&
                composite_controller_info(scene.data(),scene.size(),overlay.data(),overlay.size()) &&
                scene[0]==0xffffu && scene[45u*kPadInfoWidth+150u]!=0xffffu;
        }
    }
    if(ok){
        std::vector<std::uint8_t> hd;
        ok=prepare_controller_info_hd_overlay(make_pad_info_view(PadInfoLocale::fr,true,PadLabelFamily::xbox),hd);
        if(ok){
            const auto at=[&](unsigned x,unsigned y,unsigned c){return hd[(std::size_t(y)*kPadHdWidth+x)*4+c];};
            ok=hd.size()==kPadHdBytes && at(0,0,3)==0 &&
                at(300,40,3)==140 && at(920,370,3)==255 &&
                at(920,370,0)>at(920,370,2);
            for(std::size_t i=0;ok&&i<hd.size();i+=4)
                ok=hd[i]<=hd[i+3]&&hd[i+1]<=hd[i+3]&&hd[i+2]<=hd[i+3];
        }
    }
    if(old && old!=HGDI_ERROR)SelectObject(dc,old);
    DeleteObject(bitmap);DeleteDC(dc);
    if(ok)std::cout<<"24 localized controller diagram variants rendered without clipping\n";
    return ok?0:3;
}
#endif
