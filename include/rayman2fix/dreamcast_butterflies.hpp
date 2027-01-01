#pragma once
#include "rayman2fix/intro_skip.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace r2fix::butterflies {
// GOG keeps the destination string after a world-map transfer. Take only
// the engine mode and current name, stopping before that stale field.
struct SceneSnapshot {
    static constexpr std::uint8_t playing=9;
    std::uint8_t mode;
    char current[30];
    bool active() const {
        return mode==playing && r2fix::is_first_playable_level(current);
    }
};

struct Vec {
    float x{},y{},z{};
    constexpr Vec operator+(Vec b) const { return {x+b.x,y+b.y,z+b.z}; }
    constexpr Vec operator*(float s) const { return {s*x,s*y,s*z}; }
};
inline bool finite(Vec v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
inline float dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }

struct Patch { Vec home; float radius; };
// Ten cave groups, in PC world units. The other butterflies in Learn_10
// belong to the native scene. The trigger compares horizontal distance.
inline constexpr std::array<Patch,10> cave{{
    {{ 1.05f,175.95f,-6.09f},10}, {{ 3.85f,172.66f,-6.38f},11},
    {{ 1.42f,168.83f,-5.88f},10}, {{11.92f,163.67f,-7.30f},10},
    {{ 5.82f,163.66f,-6.92f},11}, {{25.59f,170.82f,-7.18f}, 8},
    {{21.87f,163.95f,-7.41f},12}, {{15.93f,166.92f,-7.66f},11},
    {{15.42f,172.62f,-7.39f},10}, {{ 9.90f,171.27f,-7.03f},10}
}};
inline bool nearby(Vec p) {
    return finite(p) && p.x>=-26 && p.x<=52 && p.y>=132 && p.y<=211 &&
           p.z>=-18 && p.z<35;
}
inline bool approaches(const Patch& patch, Vec p) {
    const float x=p.x-patch.home.x,y=p.y-patch.home.y;
    return x*x+y*y<patch.radius*patch.radius;
}
struct Flight { bool started{}; float age{}; Vec away{}; };
struct Swarm {
    std::array<Flight,cave.size()> flights{};
    std::uint32_t last{};
    bool running{};
    float clock{};
    // Only advance time on gameplay frames. A pause, level load, lost
    // foreground or a clock gap must never finish a take-off in one frame.
    void suspend() { running=false; }
    unsigned step(Vec player, std::uint32_t now) {
        const std::uint32_t interval=now-last;
        float dt=running && interval<=250 ? float(interval)*.001f : 0.f;
        last=now; running=true;
        clock=std::fmod(clock+dt,1000.f);
        unsigned triggered=0;
        for(unsigned i=0;i<cave.size();++i) {
            auto& f=flights[i];
            const Patch& patch=cave[i];
            if(f.started) { f.age=std::min(5.f,f.age+dt); continue; }
            if(!approaches(patch,player))continue;
            const float dx=patch.home.x-player.x,dy=patch.home.y-player.y;
            const float d=std::sqrt(dx*dx+dy*dy);
            f.started=true;
            f.away=d>.01f ? Vec{dx/d,dy/d,0} : Vec{0,-1,0};
            triggered|=1u<<i;
        }
        return triggered;
    }
};
struct Pose { Vec centre; float yaw,fold,span; unsigned colour; };
inline Pose pose(const Swarm& swarm,unsigned i,unsigned mate) {
    const auto& f=swarm.flights[i];
    const float seed=float(i)*2.39996f+float(mate)*3.61f;
    const float delay=mate ? .105f+.035f*float(i%4) : 0.f;
    float t=std::max(0.f,f.age-delay);
    const float phase=seed+swarm.clock*(1.9f+.21f*float(i%4));
    const float cs=std::cos(seed),sn=std::sin(seed);
    Vec centre=cave[i].home+Vec{.30f*cs,.30f*sn,.05f*std::sin(phase)};
    float yaw=seed+.09f*std::sin(phase);
    float fold=.82f+.36f*std::sin(phase*1.6f);
    if(t>0.f) {
        const float turn=std::min(1.f,t*4.f);
        const float side=mate ? 1.f : -1.f;
        const float rise=t*(2.5f+.18f*float((3*i+mate)%5));
        centre=centre+f.away*(1.45f*t)+Vec{
            .66f*t*cs+.54f*turn*std::sin(3.2f*t+seed),
            .71f*t*sn+.46f*turn*std::cos(2.4f*t+seed),
            rise+turn*(.24f*std::sin(7*t+seed)+.26f*std::sin(2.9f*t))};
        yaw+=side*(.66f*t+turn*.42f*std::sin(t*3.f));
        const float wave=std::sin(t*(38.f+float(i%5))+seed);
        fold+=turn*(.46f+.88f*wave-fold);
    }
    const float fade=std::clamp((4.25f-t)*1.25f,0.f,1.f);
    return {centre,yaw,fold,(.355f+.027f*float((i+mate)%4))*fade,(i+mate*2u)%4u};
}

// GLI stores the world-to-view transform by columns. Use the actual
// adjusted camera coefficients, including the native Hor+ / 4:3 choice.
struct Camera {
    Vec translation,axis[3];
    float scale_x{},scale_y{},cx{},cy{},near_z{};
    bool valid() const {
        if(!finite(translation) || !(near_z>=0.f && near_z<8.f) ||
           !(cx>=100 && cx<8192 && cy>=100 && cy<8192) ||
           !(std::abs(scale_x)>10 && std::abs(scale_x)<65536 &&
             std::abs(scale_y)>10 && std::abs(scale_y)<65536))return false;
        for(unsigned i=0;i<3;i++) {
            if(!finite(axis[i]) || std::abs(dot(axis[i],axis[i])-1.f)>.04f ||
               std::abs(dot(axis[i],axis[(i+1)%3]))>.04f)return false;
        }
        return true;
    }
    Vec view(Vec p) const {
        return translation+axis[0]*p.x+axis[1]*p.y+axis[2]*p.z;
    }
    bool project(Vec p, Vec& out) const {
        Vec v=view(p);
        if(!finite(v) || !(v.z>std::max(.25f,near_z) && v.z<100.f))return false;
        out={cx+scale_x*v.x/v.z,cy+scale_y*v.y/v.z,.25f/v.z};
        return finite(out) && out.x>=-cx && out.x<=3*cx && out.y>=-cy && out.y<=3*cy;
    }
};
using Colour=std::uint32_t;
struct Point { Vec p; Colour colour; };
// Original paired, hinged wings. All positions are in world space.
// Draw two separate lobes on each side, with a bright patch and dark tips.
template<class Emit>
void mesh(const Pose& b,Emit&& emit) {
    if(b.span<.014f)return;
    const float c=std::cos(b.yaw),s=std::sin(b.yaw);
    const Vec forward{c,s,0};
    const Vec left{-s,c,0};
    const Vec up{0,0,1};
    const Vec along=forward*b.span;
    const Vec across=left*b.span;
    const Vec root=b.centre;
    constexpr Colour body=0x392745,tip=0x382050;
    constexpr Colour base[]={0xff932d,0x1daeff,0xfd668f,0x8658ee};
    constexpr Colour shine[]={0xffef87,0x86fff9,0xffdac0,0xe4c3ff};
    const auto colour=base[b.colour],light=shine[b.colour];
    for(float side:{-1.f,1.f}) {
        const Vec wing=across*(std::cos(b.fold)*side)+up*(b.span*std::sin(b.fold));
        const auto v=[&](float a,float w,Colour rgb) { return Point{root+along*a+wing*w,rgb}; };
        const auto hinge=v(0,0,body),ridge=v(.23f,.58f,light);
        const auto front=v(.37f,.09f,colour),top=v(.79f,.84f,light);
        const auto edge=v(.52f,1.04f,tip),notch=v(-.02f,.75f,colour);
        emit(hinge,front,ridge);emit(front,top,ridge);
        emit(top,edge,ridge);emit(edge,notch,ridge);emit(notch,hinge,ridge);
        const auto tail=v(-.64f,.43f,tip),lower=v(-.41f,.78f,light);
        emit(hinge,notch,lower);emit(hinge,lower,tail);emit(hinge,tail,v(-.32f,0,colour));
        emit(v(-.53f,0,body),v(.41f,0,body),v(.20f,.094f,body));
    }
}
} // namespace r2fix::butterflies
