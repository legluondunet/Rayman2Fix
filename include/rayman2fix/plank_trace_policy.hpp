#pragma once
#include "rayman2fix/dc_rumble_private_script.hpp"

namespace r2fix {
// Owner retail Nave_15: three native normal rules; no Dreamcast nodes
// or proprietary script data are embedded here.
using PlankStartRule=std::array<DcPcScriptNode,9>;
using PlankBreakRule=std::array<DcPcScriptNode,19>;
using PlankActivationRule=std::array<DcPcScriptNode,15>;
constexpr bool authenticate_plank_rules(const PlankStartRule& start,
                                        const PlankBreakRule& rupture,
                                        const PlankActivationRule& activate) noexcept {
    return authenticate_shell_rule(start,0xfe0bad97u,0xae8d8c6du) &&
           authenticate_shell_rule(rupture,0xfb81362du,0x07a184b7u) &&
           authenticate_shell_rule(activate,0x080b83e9u,0x29c13a8au);
}
constexpr bool plank_model_shape(unsigned behaviours,unsigned start_rules,
                                 unsigned break_rules,unsigned activate_rules) noexcept {
    return behaviours==9u && start_rules==1u && break_rules==1u && activate_rules==1u;
}
constexpr bool plank_dsg_layout(unsigned bytes,unsigned count,unsigned off2,unsigned kind2,
                                unsigned off3,unsigned kind3) noexcept {
    return bytes==30u && count==9u && off2==29u && kind2==0u && off3==28u && kind3==0u;
}
// PC 32-bit report offsets independently checked against the owner's
// common Fix.sna and level SNA, with the collision-report flag set.
// This diagnostic merely reads the observed report, not a motor policy.
inline constexpr unsigned plank_report_word_count=42u;
struct PlankContactReport {
    bool valid=false;
    std::uint32_t surface=0,previous_surface=0,obstacle=0,ground=0,wall=0,character=0;
    constexpr bool grounded() const noexcept {
        return valid && (surface&0x80000001u)==1u && ground>=0x10000u;
    }
};
constexpr bool plank_report_flags(unsigned flags) noexcept {
    return (flags&0x4001u)==0x4001u;
}
constexpr PlankContactReport decode_plank_contact_report(
    const std::array<std::uint32_t,plank_report_word_count>& words) noexcept {
    return {(words[1]&0x80000000u)==0u,words[1],words[0],words[11],words[21],words[31],words[41]};
}
struct PlankTraceSample {
    int behaviour=-1;
    bool ground_contact=false;
    constexpr bool valid() const noexcept {return behaviour>=0 && behaviour<9;}
};
class PlankTraceGate {
    PlankTraceSample previous_{};
public:
    constexpr PlankTraceSample previous() const noexcept {return previous_;}
    constexpr bool update(PlankTraceSample next) noexcept {
        const auto old=previous_;
        previous_=next.valid()?next:PlankTraceSample{};
        return next.valid() && (!old.valid() || next.behaviour!=old.behaviour ||
                                next.ground_contact!=old.ground_contact);
    }
};
// Owner log 20261225-094304: native 1->5 and 6->5 activation,
// 0->3 cracking and 3->4 rupture; 2/7 are falling-board states.
// A stationary board (0/1/8), a wall contact or a stale ground pointer
// cannot produce the ongoing feedback. A rupture is a fresh same-board
// 3->4 edge with verified ground contact on both observations.
constexpr bool plank_active_behaviour(int b) noexcept {
    return b>=2 && b<=7;
}
constexpr bool plank_player_live(int b) noexcept {
    return b>=0 && b<46 && b!=0 && b!=10 && b!=21 && b!=43 && b!=44 && b!=45;
}
inline constexpr unsigned plank_contact_max_gap_ms=100u;
inline constexpr unsigned plank_rupture_ms=250u;
inline constexpr auto plank_contact_output=translate_dc_rumble({20,2,0});
inline constexpr auto plank_rupture_output=translate_dc_rumble({50,4,0});
struct PlankMotorObservation {
    bool continuous=false,rupture=false;
    unsigned personal=0;
    int behaviour=-1;
};
class PlankMotorGate {
    std::uint32_t actor_=0,tick_=0;
    int behaviour_=-1;
public:
    constexpr PlankMotorObservation update(bool supported,std::uint32_t actor,
        unsigned personal,int b,int player_b,std::uint32_t now) noexcept {
        if(!supported || actor<0x10000u || b<0 || b>=9 || !plank_player_live(player_b)) {
            actor_=tick_=0;behaviour_=-1;return {};
        }
        const bool same=actor_==actor && std::uint32_t(now-tick_)<=plank_contact_max_gap_ms;
        const bool rupture=same && behaviour_==3 && b==4;
        actor_=actor;tick_=now;behaviour_=b;
        return {plank_active_behaviour(b),rupture,personal,b};
    }
};
} // namespace r2fix
