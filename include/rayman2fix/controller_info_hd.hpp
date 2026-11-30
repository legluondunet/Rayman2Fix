#pragma once
#include "rayman2fix/controller_info_activity.hpp"
namespace r2fix {
// Two-times original logical geometry, retained as full precision RGBA.
// GPU scales the quad to the current output-size framebuffer.
constexpr unsigned kPadHdScale=2;
constexpr unsigned kPadHdWidth=kPadInfoWidth*kPadHdScale;
constexpr unsigned kPadHdHeight=kPadInfoHeight*kPadHdScale;
constexpr std::size_t kPadHdBytes=std::size_t(kPadHdWidth)*kPadHdHeight*4u;
struct PadHdPixel { std::uint8_t r,g,b,a; };
constexpr PadPanelCoverage pad_hd_coverage(unsigned x,unsigned y) noexcept {
    if(x>=kPadHdWidth||y>=kPadHdHeight)return {};
    if((x>=24 && x<kPadHdWidth-24)||(y>=24 && y<kPadHdHeight-24))
        return x<4||y<4||x>=kPadHdWidth-4||y>=kPadHdHeight-4 ?
            PadPanelCoverage{0,16}:PadPanelCoverage{16,0};
    PadPanelCoverage c{};
    for(int sy=0;sy<2;++sy)for(int sx=0;sx<2;++sx){
        const int px=int(x)*4+sx*2+1,py=int(y)*4+sy*2+1;
        if(pad_rounded_sample(px,py,2))c.fill+=4;
        else if(pad_rounded_sample(px,py,0))c.border+=4;
    }
    return c;
}
constexpr PadHdPixel pad_hd_pixel(PadOverlayPixel fg,PadPanelCoverage c,unsigned shade) noexcept {
    if(!c.fill&&!c.border)return {};
    const unsigned f=c.fill*140u,b=c.border*255u;
    const unsigned base_alpha=(f+b+8u)/16u;
    const unsigned alpha=std::max(fg.ar,std::max(fg.ag,fg.ab));
    const unsigned dim=std::min(shade,kPadTintShades-1u)/2u;
    const auto channel=[&](unsigned art,unsigned fill,unsigned border){
        const unsigned base=(f*fill+b*border+2040u)/4080u;
        return std::uint8_t(pad_over(base,art,alpha));
    };
    return {channel(fg.r,22u-dim,246),channel(fg.g,18u-dim,211),
        channel(fg.b,26u-dim,112),std::uint8_t(pad_over(base_alpha,alpha,alpha))};
}
struct PadHdLightRect {float x0,y0,x1,y1;};
static_assert(sizeof(PadHdLightRect)==4*sizeof(float),"private GPU ABI");
struct PadHdLights {std::array<PadHdLightRect,LightCount> rects{};unsigned count=0;};
inline PadHdLights pad_hd_lights(PadInfoPlacement placement,PadLabelFamily family,PadInfoActivity activity) noexcept {
    PadHdLights out{};
    if(!placement.width)return out;
    const float scale=float(placement.width)/float(kPadInfoWidth);
    for(unsigned i=0;i<LightCount;++i)if(activity.mask&(1u<<i)){
        const auto q=pad_light_shape(family,i);
        constexpr float extent=1.058300524f; // sqrt(1.12), same as legacy light mask
        const float cx=float(placement.x)+float(q.center.x)*scale,cy=float(kPadInfoY+q.center.y);
        const float rx=float(q.rx)*scale*extent,ry=float(q.ry)*extent;
        out.rects[out.count++]={cx-rx,cy-ry,cx+rx,cy+ry};
    }
    return out;
}
} // namespace r2fix
