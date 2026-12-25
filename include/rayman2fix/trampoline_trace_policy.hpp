#pragma once
#include "rayman2fix/dc_rumble_private_script.hpp"
#include "rayman2fix/gamepad_input_policy.hpp"

namespace r2fix {

// Authenticated against the owner's retail ly_10.sna: seven named instances,
// one normal behaviour and a single 70-node native rule (including EndTree).
// This is an observation policy, not a contact or motor event detector.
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

} // namespace r2fix
