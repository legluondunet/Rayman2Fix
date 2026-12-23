#pragma once
#include "rayman2fix/dc_rumble_private_script.hpp"

namespace r2fix {
// Owner-retail Bonux script identities: hash shape and immediate scalars
// only, never relocate or embed an original script or native address.
using BonuxResultRule=std::array<DcPcScriptNode,37>;
using BonuxNativeExitRule=std::array<DcPcScriptNode,14>;
using BonuxPauseRule=std::array<DcPcScriptNode,30>;
using BonuxExitCommand=std::array<DcPcScriptNode,3>;
constexpr bool authenticate_bonux_result(const BonuxResultRule& r) noexcept {
    return authenticate_shell_rule(r,0x2c36139cu,0xbc7b61ddu) &&
           r[22].type==27u && r[22].value==489u;
}
constexpr bool authenticate_bonux_native_exit(const BonuxNativeExitRule& r) noexcept {
    return authenticate_shell_rule(r,0xf550e688u,0xe77ec013u);
}
constexpr bool authenticate_bonux_pause(const BonuxPauseRule& r) noexcept {
    return authenticate_shell_rule(r,0x035a7063u,0x4db40402u);
}
// Reuse the original ChangeMyComport call and its exact live destination.
// A standalone top-level procedure with one behavior reference and end
// node lets the native interpreter perform the transition, not our code.
constexpr bool build_bonux_exit_command(const DcPcScriptNode& call,
                                       const DcPcScriptNode& destination,
                                       std::uint32_t native_target,
                                       BonuxExitCommand& out) noexcept {
    out={};
    if(native_target<0x10000u || (native_target&3u) ||
       call.value!=69u || call.type!=4u || call.depth!=3u ||
       destination.type!=28u || destination.depth!=4u ||
       destination.value!=native_target)return false;
    out={DcPcScriptNode{call.value,0,1,call.type},
         DcPcScriptNode{destination.value,0,2,destination.type},
         DcPcScriptNode{0,0,0,8}};
    return true;
}
} // namespace r2fix
