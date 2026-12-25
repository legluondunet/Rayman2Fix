#pragma once
#include "rayman2fix/dc_rumble_private_script.hpp"

namespace r2fix {
// Read-only fingerprints from the owner's PC HorsLimite model. These two
// native rules deactivate the common player, set a private pending flag,
// then clear it after 2000 ms and restore the player at the checkpoint.
using BoundaryDeactivateRule=std::array<DcPcScriptNode,79>;
using BoundaryRespawnRule=std::array<DcPcScriptNode,75>;
constexpr bool authenticate_boundary_rules(const BoundaryDeactivateRule& deactivate,
                                          const BoundaryRespawnRule& respawn) noexcept {
    return authenticate_shell_rule(deactivate,0xf003bca1u,0xcfc2ed40u) &&
           authenticate_shell_rule(respawn,0xc436178du,0xc3a651e8u);
}
constexpr bool boundary_model_shape(unsigned behaviours,unsigned deactivate_rules,
                                    unsigned respawn_rules) noexcept {
    return behaviours==6u && deactivate_rules==1u && respawn_rules==1u;
}
constexpr bool boundary_flag_layout(unsigned bytes,unsigned count,unsigned off,unsigned kind) noexcept {
    return bytes==57u && count==9u && off==56u && kind==0u;
}
constexpr bool boundary_death_active(int player_behaviour,int producer_behaviour,
                                     unsigned flag) noexcept {
    return player_behaviour==10 && producer_behaviour==4 && flag==1u;
}
} // namespace r2fix
