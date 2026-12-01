#pragma once
#include <algorithm>
// Pure geometry for the original controller diagram. All positions are
// in the 1024x768 native 4:3 canvas, relative to this panel.
#include <array>
#include <cmath>
#include "rayman2fix/standalone_video_layout_policy.hpp"
#include "rayman2fix/gamepad_control_info.hpp"
namespace r2fix {
struct PadInfoPoint { int x,y; };
struct PadInfoRect { int left,top,right,bottom; };
constexpr int kPadInfoWidth=920, kPadInfoHeight=420;
constexpr int kPadInfoX=52, kPadInfoY=int(kVideoInfoY);
// Same vertical origin as VIDEO; correct the physical aspect at LFB write.
struct PadInfoPlacement {unsigned x=0,width=0;};
inline PadInfoPlacement pad_info_placement(float scale) noexcept {
    if(!std::isfinite(scale)||scale<=0.25f||scale>1.f)return {};
    const auto width=unsigned(float(kPadInfoWidth)*scale+0.5f);
    return {(kVideoCanvasWidth-width)/2u,width};
}
// CONTROL has a longer native heading than VIDEO. In the original MENU
// log the first glyph is at x=19.30..23.50, y=24.97..30.03.
inline bool pad_info_native_title(bool pause,float& x0,float& y0,float& x1,float& y1) noexcept {
    if(!std::isfinite(x0)||!std::isfinite(x1)||!std::isfinite(y0)||!std::isfinite(y1)||
       x0<12.f||x1>88.f||y0<7.f||y1>32.f||
       x1<=x0||x1-x0>10.f||y1<=y0||y1-y0>9.f)return false;
    // MENU keeps the original title band and all glyph animation.
    // The independently validated PAUSE layout remains unchanged.
    if(pause){y0=12.f;y1=17.f;}
    return true;
}
// Both companions share the same visual-center target. Their native
// meshes have different origin-to-visible-center offsets. Preserve the
// validated PAUSE source placement exactly; MENU uses the render stage.
constexpr float kPadInfoTitleBottom=17.f/100.f;
constexpr float pad_info_companion_visual_center() noexcept {
    return (kPadInfoTitleBottom+float(kPadInfoY)/float(kVideoCanvasHeight))*0.5f;
}
constexpr float kPauseCompanionMeshOffset=0.295f-pad_info_companion_visual_center();
constexpr float kMenuCompanionMeshOffset=0.065f; // provisional visual calibration
constexpr float pad_info_companion_render_anchor() noexcept {
    return pad_info_companion_visual_center()+kMenuCompanionMeshOffset;
}
inline bool align_pad_info_companion(bool page,bool viewport,unsigned route,float x,float& y,float depth,
                                     bool pause=false) noexcept {
    if(!pause||!page||!viewport||route>1u||!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(depth)||
       x<0.40f||x>0.64f||depth<0.f||depth>0.25f)return false;
    if(y<0.34f||y>0.84f)return false;
    // PAUSE only. MENU's native position is never changed.
    y=pad_info_companion_visual_center()+kPauseCompanionMeshOffset
        +(y-0.5f)*0.014f;
    return true;
}
using PadCompanionVec=std::array<float,3>;
struct PadCompanionCamera {
    unsigned mode=0,width=0,height=0;
    float screen=0,sx=0,sy=0,tx=0,ty=0,near_z=0.25f;
};
struct PadCompanionProjection {float x=0,y=0,target_y=0;PadCompanionVec translation{};};
// Camera-space projection (GLI_xSerialProjection): the native stack
// already contains the composed camera/actor matrix. Use its actual Z,
// not an assumed inverse-projection plane or the local matrix origin.
// Only Y changes; preserve depth and X, rotation, scale and animation.
inline bool pad_info_companion_camera_project(const PadCompanionCamera& c,
    const PadCompanionVec& current,PadCompanionProjection& out,
    float target_y=pad_info_companion_render_anchor()) noexcept {
    if(c.mode<100||c.mode>103||c.width==0||c.height==0||
       c.width>16384||c.height>16384)return false;
    for(float v:{c.screen,c.sx,c.sy,c.tx,c.ty,c.near_z,target_y,current[0],current[1],current[2]})
        if(!std::isfinite(v))return false;
    if(c.near_z<=0.f||current[2]<c.near_z||target_y<0.f||target_y>1.f||
       std::fabs(c.sx)<1.e-6f||std::fabs(c.sy)<1.e-6f)return false;
    double factor=1.0;
    if(c.mode>=102) {
        if(current[2]<=1.e-6f||std::fabs(c.screen)<1.e-6f)return false;
        factor=double(c.screen)/current[2];
    }
    const double fx=double(c.sx)*factor,fy=double(c.sy)*factor;
    if(std::fabs(fx)<1.e-9||std::fabs(fy)<1.e-9)return false;
    const double x=(fx*current[0]+c.tx)/c.width,
                 y=(fy*current[1]+c.ty)/c.height;
    // Actor identity is independently verified. Broad bounds protect
    // invalid camera state without imposing the old fixed-depth gate.
    if(!std::isfinite(x)||!std::isfinite(y)||x<-.25||x>1.25||
       y<-.25||y>1.25)return false;
    PadCompanionProjection p{};
    p.x=float(x);p.y=float(y);p.target_y=target_y;
    p.translation=current;
    p.translation[1]=float((double(p.target_y)*c.height-c.ty)/fy);
    if(!std::isfinite(p.translation[1])||std::fabs(p.translation[1])>1.e6f)return false;
    out=p;return true;
}
// The root pivot can be outside the camera frustum although a child mesh
// is visible. Project the actor's real local bounding-sphere center when
// available, then transfer only its camera-Y delta back to the root.
// Matrix columns match POS_fn_vMulMatrixVertex (type 4 uses transform,
// type 3 rotation, type 2 translation). No invented depth or model size.
inline bool pad_info_companion_bound_project(const PadCompanionCamera& camera,
    unsigned type,const PadCompanionVec& root,const std::array<float,18>& basis,
    const PadCompanionVec& center,float radius,PadCompanionProjection& out,
    PadCompanionVec& bound_camera) noexcept {
    if(type<2||type>4||!std::isfinite(radius)||radius<=0.f||radius>1.e6f)return false;
    for(float v:center)if(!std::isfinite(v)||std::fabs(v)>1.e6f)return false;
    bound_camera=root;
    if(type==2) {
        for(unsigned j=0;j<3;++j)bound_camera[j]+=center[j];
    } else {
        const unsigned offset=type==4?9u:0u;
        for(unsigned j=0;j<3;++j) {
            double v=root[j];
            for(unsigned k=0;k<3;++k) {
                const float a=basis[offset+k*3+j];
                if(!std::isfinite(a)||std::fabs(a)>1.e6f)return false;
                v+=double(a)*center[k];
            }
            if(!std::isfinite(v)||std::fabs(v)>1.e6)return false;
            bound_camera[j]=float(v);
        }
    }
    PadCompanionProjection p{};
    // This anchor is a model center, not an origin with an empirical offset.
    if(!pad_info_companion_camera_project(camera,bound_camera,p,
                                         pad_info_companion_visual_center()))return false;
    const double new_y=double(root[1])+double(p.translation[1])-bound_camera[1];
    if(!std::isfinite(new_y)||std::fabs(new_y)>1.e6||std::fabs(p.target_y-p.y)>.75f)return false;
    p.translation=root;p.translation[1]=float(new_y);
    out=p;return true;
}
// Read-only submitted triangle census. Coordinates are normalized in the
// native Glide viewport after origin conversion, not the physical desktop.
struct PadCompanionGeometryBounds {
    unsigned triangles=0,invalid=0;
    float min_x=0,max_x=0,min_y=0,max_y=0;
    void add(float ax,float ay,float bx,float by,float cx,float cy) noexcept {
        for(float v:{ax,ay,bx,by,cx,cy}) {
            if(!std::isfinite(v)||std::fabs(v)>8.f) {++invalid;return;}
        }
        const float xlo=std::min({ax,bx,cx}),xhi=std::max({ax,bx,cx});
        const float ylo=std::min({ay,by,cy}),yhi=std::max({ay,by,cy});
        if(!triangles) {min_x=xlo;max_x=xhi;min_y=ylo;max_y=yhi;}
        else {
            min_x=std::min(min_x,xlo);max_x=std::max(max_x,xhi);
            min_y=std::min(min_y,ylo);max_y=std::max(max_y,yhi);
        }
        ++triangles;
    }
};
constexpr PadInfoRect kPadInfoStatus{12,8,908,42};
constexpr PadInfoRect kPadInfoBack{675,380,852,412};
constexpr PadInfoRect kPadInfoPending{12,380,245,412};
constexpr PadInfoRect kPadInfoBody{277,80,643,350};
struct PadInfoCallout { unsigned row; PadInfoRect box; PadInfoPoint anchor; bool left; };
struct PadHardwareLayout {
    PadInfoPoint left_stick,right_stick,dpad,start,back;
    std::array<PadInfoPoint,4> face; // South, East, West, North
};
constexpr PadHardwareLayout pad_hardware_layout(PadLabelFamily family) noexcept {
    return {{family==PadLabelFamily::xbox?366:409,family==PadLabelFamily::xbox?184:253},
        {512,253},{family==PadLabelFamily::xbox?408:366,family==PadLabelFamily::xbox?245:197},
        {507,155},{413,155},{{{554,227},{587,197},{521,197},{554,167}}}};
}
constexpr std::array<PadInfoCallout,11> pad_info_callouts(PadLabelFamily family) noexcept {
    const auto hw=pad_hardware_layout(family);
    const PadInfoPoint move{hw.left_stick.x-23,hw.left_stick.y};
    const PadInfoPoint up{hw.dpad.x-10,hw.dpad.y-22};
    const PadInfoPoint down{hw.dpad.x-10,hw.dpad.y+22};
    const bool xbox=family==PadLabelFamily::xbox;
    return {{
        {6,{12,52,252,104},{315,94},true},
        {3,{12,116,252,168},{307,125},true},
        {xbox?0u:8u,{12,180,252,232},xbox?move:up,true},
        {xbox?8u:9u,{12,244,252,296},xbox?up:down,true},
        {xbox?9u:0u,{12,308,252,360},xbox?down:move,true},
        {7,{668,52,908,101},{605,94},false},
        {10,{668,104,908,153},{hw.start.x+19,hw.start.y},false},
        {4,{668,156,908,205},{hw.face[3].x+13,hw.face[3].y},false},
        {2,{668,208,908,257},{hw.face[1].x+13,hw.face[1].y},false},
        {1,{668,260,908,309},{hw.face[0].x+13,hw.face[0].y},false},
        {5,{668,312,908,361},{hw.right_stick.x+23,hw.right_stick.y},false},
    }};
}
constexpr PadInfoPoint pad_callout_end(PadInfoCallout a) noexcept {
    return {a.left?a.box.right+4:a.box.left-4,(a.box.top+a.box.bottom)/2};
}
constexpr int pad_turn(PadInfoPoint a,PadInfoPoint b,PadInfoPoint c) noexcept {
    return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
}
constexpr bool pad_between(int a,int b,int c) noexcept {
    return (a<=c&&c<=b)||(b<=c&&c<=a);
}
constexpr bool pad_on_segment(PadInfoPoint a,PadInfoPoint b,PadInfoPoint c) noexcept {
    return !pad_turn(a,b,c)&&pad_between(a.x,b.x,c.x)&&pad_between(a.y,b.y,c.y);
}
constexpr bool pad_segments_intersect(PadInfoPoint a,PadInfoPoint b,
                                      PadInfoPoint c,PadInfoPoint d) noexcept {
    const int p=pad_turn(a,b,c),q=pad_turn(a,b,d),r=pad_turn(c,d,a),s=pad_turn(c,d,b);
    return ((p<0&&q>0)||(p>0&&q<0))&&((r<0&&s>0)||(r>0&&s<0)) ||
        pad_on_segment(a,b,c)||pad_on_segment(a,b,d)||pad_on_segment(c,d,a)||pad_on_segment(c,d,b);
}
constexpr bool pad_callouts_disjoint(PadLabelFamily family) noexcept {
    const auto all=pad_info_callouts(family);
    for(unsigned i=0;i<all.size();++i)for(unsigned j=0;j<i;++j)
        if(pad_segments_intersect(all[i].anchor,pad_callout_end(all[i]),
                                  all[j].anchor,pad_callout_end(all[j])))return false;
    return true;
}
constexpr bool pad_info_inside(PadInfoRect r) noexcept {
    return r.left>=0 && r.top>=0 && r.right<=kPadInfoWidth &&
        r.bottom<=kPadInfoHeight && r.left<r.right && r.top<r.bottom;
}
constexpr bool pad_info_overlap(PadInfoRect a,PadInfoRect b) noexcept {
    return a.left<b.right && b.left<a.right && a.top<b.bottom && b.top<a.bottom;
}
constexpr bool pad_info_layout_valid(PadLabelFamily family=PadLabelFamily::generic) noexcept {
    const auto callouts=pad_info_callouts(family);
    if(kPadInfoX<0 || kPadInfoY<0 || kPadInfoX+kPadInfoWidth>1024 ||
       kPadInfoY+kPadInfoHeight>768 || !pad_info_inside(kPadInfoBody))return false;
    const PadInfoRect fixed[]{kPadInfoStatus,kPadInfoBack,kPadInfoPending};
    for(unsigned i=0;i<3;++i) {
        if(!pad_info_inside(fixed[i]) || pad_info_overlap(fixed[i],kPadInfoBody))return false;
        for(unsigned j=0;j<i;++j)if(pad_info_overlap(fixed[i],fixed[j]))return false;
    }
    unsigned seen=0;
    for(unsigned i=0;i<callouts.size();++i) {
        const auto& a=callouts[i];
        if(a.row>=11 || (seen&(1u<<a.row)) || !pad_info_inside(a.box) ||
           pad_info_overlap(a.box,kPadInfoBody) || a.anchor.x<kPadInfoBody.left ||
           a.anchor.x>=kPadInfoBody.right || a.anchor.y<kPadInfoBody.top ||
           a.anchor.y>=kPadInfoBody.bottom)return false;
        seen|=1u<<a.row;
        for(auto r:fixed)if(pad_info_overlap(a.box,r))return false;
        for(unsigned j=0;j<i;++j)if(pad_info_overlap(a.box,callouts[j].box))return false;
    }
    return seen==0x7ffu && pad_callouts_disjoint(family);
}
static_assert(pad_info_layout_valid() && pad_info_layout_valid(PadLabelFamily::xbox) &&
    pad_info_layout_valid(PadLabelFamily::playstation),"all controller diagrams fit 4:3");
} // namespace r2fix
