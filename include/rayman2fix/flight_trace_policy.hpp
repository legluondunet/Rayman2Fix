#pragma once
#include "rayman2fix/dc_rumble_private_script.hpp"
#include "rayman2fix/gamepad_input_policy.hpp"

namespace r2fix {
// Owner-supplied PC Astro_00, Astro_10, Rhop_10 and Rodeo_10 share
// these three normal rules. Use counts and relocation-independent hashes,
// not actor names, personal IDs or the serialized addresses.
using DcShellPlaneOriginal=std::array<DcPcScriptNode,176>;
constexpr bool authenticate_dc_shell_plane(const DcShellPlaneOriginal& source) noexcept {
    return authenticate_shell_rule(source,0x9e337cffu,0x933eced4u);
}
inline constexpr std::array<unsigned,21> flight_shell_rule_counts{
    4,2,2,2,3,3,4,1,1,1,5,4,4,1,2,2,2,2,0,1,1
};
inline constexpr std::array<unsigned,25> rhop_normal_rule_counts{
    1,3,3,2,1,2,2,5,1,2,0,1,4,1,3,2,2,4,3,1,3,1,1,1,2
};
inline constexpr std::array<unsigned,4> rhop_reflex_rule_counts{3,0,2,1};
template<std::size_t N>
constexpr bool flight_rule_counts_match(const std::array<unsigned,N>& expected,
                                        const std::array<unsigned,N>& actual) noexcept {
    for(std::size_t i=0;i<N;++i)if(expected[i]!=actual[i])return false;
    return true;
}
constexpr bool flight_trace_map(std::uint32_t scene) noexcept {
    return scene==pad_playable_scene_id("astro_00") ||
           scene==pad_playable_scene_id("astro_10") ||
           scene==pad_playable_scene_id("rhop_10");
}
constexpr bool flight_trace_scope(bool requested,bool logged,bool foreground,PadContext context,
                                  std::uint32_t scene,bool connected,std::uint32_t device) noexcept {
    return requested && logged && foreground && context==PadContext::gameplay &&
           flight_trace_map(scene) && connected && device!=0u;
}
// Only the authenticated live boss in the final encounter, with a
// living local player and a usable foreground gameplay controller.
constexpr bool rhop_motor_scope(bool enabled,bool foreground,PadContext context,
                                 std::uint32_t scene,bool connected,std::uint32_t device,
                                 bool player_alive) noexcept {
    return enabled && foreground && context==PadContext::gameplay &&
           scene==pad_playable_scene_id("rhop_10") && connected && device!=0u && player_alive;
}
struct RhopMotorObservation {
    bool verified=false;
    int reflex=-1;
    unsigned personal=0;
};
// The pinned independent DC inventory reports a call at entry to
// shell normal behaviour 12 and Rhop reflex behaviour 2. Observable
// state alone is not proof of original command cadence; the separate
// motor policy additionally requires authenticated live identity.
struct FlightTraceState {
    int normal=-1,reflex=-1;
    bool owned=false;
    constexpr bool operator==(const FlightTraceState& b) const noexcept {
        return normal==b.normal && reflex==b.reflex && owned==b.owned;
    }
};
} // namespace r2fix
