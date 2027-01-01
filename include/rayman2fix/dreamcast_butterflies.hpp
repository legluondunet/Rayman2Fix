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

struct Patch { Vec home; float radius; bool blue; };
// Each actor plays both channels of a paired animation. The positions
// use the PC world origin. Distance to the player is measured in XY.
inline constexpr std::array<Patch,10> cave{{
    {{ 1.053f,175.950f,-6.085f},10,false}, {{ 3.853f,172.664f,-6.382f},11,false},
    {{ 1.419f,168.827f,-5.879f},10,false}, {{11.920f,163.672f,-7.295f},10,false},
    {{ 5.822f,163.664f,-6.924f},11,true }, {{25.589f,170.815f,-7.184f}, 8,false},
    {{21.869f,163.945f,-7.409f},12,true }, {{15.925f,166.923f,-7.661f},11,false},
    {{15.422f,172.618f,-7.385f},10,true }, {{ 9.898f,171.269f,-7.025f},10,false}
}};
inline bool nearby(Vec p) {
    return finite(p) && p.x>=-26 && p.x<=52 && p.y>=132 && p.y<=211 &&
           p.z>=-18 && p.z<35;
}
inline bool approaches(const Patch& patch, Vec p) {
    const float x=p.x-patch.home.x,y=p.y-patch.home.y;
    return x*x+y*y<patch.radius*patch.radius;
}
struct Flight {
    bool started{};
    std::uint64_t at{};
};
struct Swarm {
    std::array<Flight,cave.size()> flights{};
    std::uint32_t last{};
    bool running{};
    std::uint64_t clock_ms{};
    // Only advance time on gameplay frames. A pause, level load, lost
    // foreground or a long gap must never finish a take-off in one frame.
    void suspend() { running=false; }
    double seconds(unsigned i) const {
        return double(clock_ms-flights[i].at)*.001;
    }
    unsigned step(Vec player, std::uint32_t now) {
        const std::uint32_t interval=now-last;
        if(running && interval<=250)clock_ms+=interval;
        last=now; running=true;
        unsigned triggered=0;
        if(!nearby(player))return triggered;
        for(unsigned i=0;i<cave.size();++i) {
            if(flights[i].started || !approaches(cave[i],player))continue;
            flights[i]={true,clock_ms};
            triggered|=1u<<i;
        }
        return triggered;
    }
};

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
struct Point { Vec p; Colour colour; float u{},v{}; };
} // namespace r2fix::butterflies
