#pragma once
#include "rayman2fix/dc_rumble_private_script.hpp"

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
} // namespace r2fix
