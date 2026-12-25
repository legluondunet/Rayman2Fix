#pragma once
#include "rayman2fix/plank_trace_policy.hpp"

namespace r2fix {
// Owner retail PC ly_10, four instances of the same model. Match the
// complete rule shapes and declaration, independent of scene and personal IDs.
using PontoonIdleRule=std::array<DcPcScriptNode,36>;
using PontoonActivationRule=std::array<DcPcScriptNode,7>;
using PontoonMotionRule=std::array<DcPcScriptNode,60>;
using PontoonResetRule=std::array<DcPcScriptNode,20>;
constexpr bool authenticate_pontoon_rules(const PontoonIdleRule& idle,
        const PontoonActivationRule& activation,const PontoonMotionRule& motion,
        const PontoonResetRule& reset) noexcept {
    return authenticate_shell_rule(idle,0xdae4b818u,0xfd760358u) &&
           authenticate_shell_rule(activation,0x7277c336u,0x1020bc5cu) &&
           authenticate_shell_rule(motion,0x2503a217u,0xfaee6e26u) &&
           authenticate_shell_rule(reset,0x2ee60e24u,0x736f26ccu);
}
constexpr bool pontoon_model_shape(unsigned behaviours,const std::array<unsigned,3>& counts) noexcept {
    return behaviours==3u && counts[0]==2u && counts[1]==1u && counts[2]==1u;
}
constexpr bool pontoon_dsg_layout(unsigned bytes,unsigned count,unsigned offset,unsigned kind) noexcept {
    return bytes==1u && count==1u && offset==0u && kind==2u;
}
// Physically validated PC contact policy (owner logs 20261225-130857 and 20261225-132132).
// Both current support and both physical references must resolve to one
// authenticated actor. The observed contact spans behaviours 1 and 2;
// behaviour 1 alone is NOT evidence of an active ride. The precise
// Dreamcast animation-end edge remains to be verified.
constexpr bool pontoon_support_contact(bool grounded,std::uint32_t surface,int player_b,
        int ground,int obstacle,int character) noexcept {
    return grounded && (surface&0x80010011u)==0x00010001u &&
           plank_player_live(player_b) && ground>=0 && ground==obstacle && ground==character;
}
inline constexpr auto pontoon_contact_output=translate_dc_rumble({30,3,0});
struct PontoonMotorObservation {
    bool continuous=false;
    unsigned personal=0;
    int behaviour=-1;
};
constexpr PontoonMotorObservation select_pontoon_contact(bool supported,bool authenticated,
        unsigned personal,int b) noexcept {
    return supported && authenticated && (b==1 || b==2)
        ? PontoonMotorObservation{true,personal,b}:PontoonMotorObservation{};
}
} // namespace r2fix
