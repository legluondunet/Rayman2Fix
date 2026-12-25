#pragma once
#include "rayman2fix/dc_rumble_private_script.hpp"
#include "rayman2fix/gamepad_input_policy.hpp"

namespace r2fix {

// Authenticated against the owner's retail ly_10.sna: seven named instances,
// one normal behaviour and a single 70-node native rule (including EndTree).
// Authenticating the model alone is not proof of contact.
using DcTrampolineOriginal=std::array<DcPcScriptNode,70>;
constexpr bool authenticate_dc_trampoline(const DcTrampolineOriginal& source) noexcept {
    return authenticate_shell_rule(source,0x0dabd8d1u,0xbf7826fbu);
}

constexpr int trampoline_slot(unsigned family,unsigned model,unsigned personal,
                              unsigned behaviours) noexcept {
    if(family!=14u || model!=20u || behaviours!=1u)return -1;
    constexpr unsigned ids[]={24,25,26,27,28,44,54};
    for(unsigned i=0;i<7u;++i)if(ids[i]==personal)return int(i);
    return -1;
}
constexpr bool trampoline_trace_scope(bool enabled,bool log,bool foreground,
    PadContext context,unsigned scene,bool connected,unsigned device) noexcept {
    return enabled && log && foreground && context==PadContext::gameplay &&
        scene==pad_playable_scene_id("ly_10") && connected && device!=0u;
}
// A deliberately broad trace window, never authorization for a motor pulse.
constexpr bool trampoline_trace_near(float horizontal_squared,float relative_z) noexcept {
    return horizontal_squared>=0.f && horizontal_squared<=40.f*40.f &&
        relative_z>=-45.f && relative_z<=45.f;
}

// Experimental contact proxy: the authenticated web's vector changes
// while Rayman falls onto it, then his native jump state moves upward.
// The same unchanged vector must never repeatedly trigger the motor.
struct TrampolineBounceSample {
    bool valid=false;
    std::uint32_t tick=0;
    int behaviour=-1;
    float z=0.f;
    std::array<float,3> vector{};
};
class TrampolineBounceGate {
    TrampolineBounceSample previous_{};
    bool armed_=false,pending_=false;
    std::uint32_t pending_tick_=0,armed_tick_=0;
public:
    bool update(const TrampolineBounceSample& next) noexcept {
        const auto old=previous_;
        previous_=next;
        if(!next.valid || !old.valid || std::uint32_t(next.tick-old.tick)>160u) {
            armed_=pending_=false;return false;
        }
        const int b=next.behaviour;
        if(b!=2 && b!=3 && b!=4 && b!=26) {
            armed_=pending_=false;return false;
        }
        const bool descending=(b==2 || b==4) && next.z<old.z-.01f;
        if(descending && !pending_){armed_=true;armed_tick_=next.tick;}
        if(armed_ && std::uint32_t(next.tick-armed_tick_)>160u)armed_=false;
        float delta=0.f,magnitude=0.f;
        for(unsigned i=0;i<3u;++i) {
            const float d=next.vector[i]-old.vector[i];
            delta+=d*d;magnitude+=next.vector[i]*next.vector[i];
        }
        if(armed_ && delta>.000001f && magnitude>.000001f) {
            pending_=true;armed_=false;pending_tick_=next.tick;
        }
        if(!pending_)return false;
        if(std::uint32_t(next.tick-pending_tick_)>160u) {pending_=false;return false;}
        if((b==3 || b==26) && next.z>old.z+.01f) {
            pending_=false;return true;
        }
        return false;
    }
};

} // namespace r2fix
