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

// The script shape and declared vector layout are independent of the
// scene-local family/model/personal numbers. Never match on ID alone.
constexpr bool trampoline_model_shape(unsigned behaviours,unsigned rules) noexcept {
    return behaviours==1u && rules==1u;
}
constexpr bool trampoline_vector_layout(unsigned bytes,unsigned count,
    unsigned offset,unsigned kind) noexcept {
    return bytes==20u && count==3u && offset==8u && kind==11u;
}
constexpr bool trampoline_live_scope(bool enabled,bool foreground,
    PadContext context,unsigned scene,bool connected,unsigned device) noexcept {
    return enabled && foreground && context==PadContext::gameplay &&
        scene>0u && scene<=sizeof(kPadPlayableScenes)/sizeof(kPadPlayableScenes[0]) &&
        connected && device!=0u;
}
inline constexpr unsigned trampoline_max_candidates=64u;
inline constexpr unsigned trampoline_scan_retry_ms=1000u;
inline constexpr unsigned trampoline_scan_attempt_limit=3u;
struct TrampolineWorldKey {
    std::uint32_t scene=0,device=0,dynamic=0,inactive=0,ray=0,model=0;
    constexpr bool valid() const noexcept {
        return scene && device && dynamic>=0x10000u && inactive>=0x10000u &&
            dynamic!=inactive && ray>=0x10000u && model>=0x10000u;
    }
    constexpr bool same(const TrampolineWorldKey& k) const noexcept {
        return scene==k.scene && device==k.device && dynamic==k.dynamic &&
            inactive==k.inactive && ray==k.ray && model==k.model;
    }
};
// A complete scan with zero results is not a failure. Never retry it
// each second; change of scene/roots/player/device or context resets it.
// Incomplete scans or stale candidates get only bounded retries.
class TrampolineDiscoveryGate {
    TrampolineWorldKey key_{};
    unsigned attempts_=0;
    std::uint32_t last_=0;
    bool complete_=false;
public:
    constexpr bool bind(TrampolineWorldKey key) noexcept {
        if(!key.valid())key={};
        if(key_.same(key))return false;
        key_=key;attempts_=0;last_=0;complete_=false;return true;
    }
    constexpr bool due(std::uint32_t now) const noexcept {
        return key_.valid() && !complete_ && attempts_<trampoline_scan_attempt_limit &&
            (!attempts_ || std::uint32_t(now-last_)>=trampoline_scan_retry_ms);
    }
    constexpr void attempted(std::uint32_t now,bool complete) noexcept {
        if(!key_.valid() || attempts_>=trampoline_scan_attempt_limit)return;
        ++attempts_;last_=now;complete_=complete;
    }
    constexpr void stale(std::uint32_t now) noexcept {
        complete_=false;last_=now;
    }
};
struct TrampolineBounceObservation {
    bool requested=false;
    unsigned personal=0; // zero is a valid native ID; never use as a sentinel
};
// A deliberately broad trace window, never authorization for a motor pulse.
constexpr bool trampoline_trace_near(float horizontal_squared,float relative_z) noexcept {
    return horizontal_squared>=0.f && horizontal_squared<=40.f*40.f &&
        relative_z>=-45.f && relative_z<=45.f;
}

// Validated contact proxy: the authenticated web's vector changes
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
