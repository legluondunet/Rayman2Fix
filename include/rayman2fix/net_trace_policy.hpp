#pragma once
#include "rayman2fix/dc_rumble_private_script.hpp"

namespace r2fix {
// Independently measured on the owner's retail PC Nave_15 level.
// Authenticate the entire four-behaviour model by rule fingerprints,
// declaration layout and live transition targets, not by scene/actor IDs.
using NetIdleRule=std::array<DcPcScriptNode,34>;
using NetActivationRule=std::array<DcPcScriptNode,19>;
using NetInactiveRule=std::array<DcPcScriptNode,7>;
using NetMovingRule=std::array<DcPcScriptNode,89>;
using NetAuxiliaryRule=std::array<DcPcScriptNode,16>;
constexpr bool authenticate_net_rules(const NetIdleRule& idle,const NetActivationRule& activation,
        const NetInactiveRule& inactive,const NetMovingRule& moving,const NetAuxiliaryRule& auxiliary) noexcept {
    return authenticate_shell_rule(idle,0x93d325afu,0x3df303f3u) &&
           authenticate_shell_rule(activation,0x44dfd327u,0x0806d3efu) &&
           authenticate_shell_rule(inactive,0x45f267f2u,0x45574c8du) &&
           authenticate_shell_rule(moving,0xc9a71ec4u,0x9ccc2ddbu) &&
           authenticate_shell_rule(auxiliary,0xb2cc06bbu,0xbc50daa1u);
}
constexpr bool net_model_shape(unsigned behaviours,const std::array<unsigned,4>& counts) noexcept {
    return behaviours==4u && counts[0]==1u && counts[1]==1u && counts[2]==1u && counts[3]==2u;
}
constexpr bool net_dsg_layout(unsigned bytes,unsigned count,const std::array<std::uint32_t,8>& layout) noexcept {
    return bytes==32u && count==4u &&
           layout[0]==0u && layout[1]==5u && layout[2]==4u && layout[3]==5u &&
           layout[4]==8u && layout[5]==11u && layout[6]==20u && layout[7]==11u;
}
// Owner log 20261225-110103: attached Rayman behaviour 31, surface
// 0x00010010, obstacle and character both identify the same active net.
// This is an observed PC contact signature, not a decoded condition name.
// No motor on mere proximity, approach/activation alone or stale pointers.
constexpr bool net_attachment_contact(bool report,std::uint32_t surface,int player_b,
                                    int obstacle,int character) noexcept {
    return report && (surface&0x80000011u)==0x10u && player_b==31 &&
           obstacle>=0 && obstacle==character;
}
inline constexpr auto net_contact_output=translate_dc_rumble({20,2,0});
struct NetMotorObservation {
    bool continuous=false;
    unsigned personal=0;
    int behaviour=-1;
};
constexpr NetMotorObservation select_net_contact(bool current_attachment,bool authenticated,
                                              unsigned personal,int net_b) noexcept {
    return current_attachment && authenticated && net_b==3
        ? NetMotorObservation{true,personal,net_b}:NetMotorObservation{};
}
} // namespace r2fix
