#pragma once
#include <cstdint>

namespace r2fix {
// Health-edge pilot, not a reconstruction of every Dreamcast script call.
// IDs are live, validated against the retail actor by the caller.
struct RumbleHealthSample {
    std::uint32_t scene=0, actor=0, model=0, device=0;
    int hp=-1, max_hp=-1, cap=-1, behaviour=-1;
    constexpr bool valid() const noexcept {
        return scene && actor && model && device && hp>=0 && hp<=255 &&
               max_hp>0 && max_hp<=255 && cap>=max_hp && cap<=255 &&
               hp<=max_hp && behaviour>=0 && behaviour<46;
    }
};
class RumbleDamageGate {
    RumbleHealthSample previous_{};
public:
    constexpr bool update(RumbleHealthSample next, bool include_death=false) noexcept {
        if(!next.valid()) { previous_={}; return false; }
        const auto old=previous_;
        previous_=next;
        // Never replay effects after a context/owner/actor transition or
        // changes to the health capacity. Only observed, ordinary losses.
        // Behaviour 2 and 3 HP edges were reproduced during piranha
        // attacks in the V2 and Xbox tests; an unchanged HP is silent.
        return old.valid() && old.scene==next.scene && old.actor==next.actor &&
            old.model==next.model && old.device==next.device &&
            old.max_hp==next.max_hp && old.cap==next.cap &&
            old.hp>next.hp &&
            ((next.hp>0 && (next.behaviour==2 || next.behaviour==3 ||
                            next.behaviour==14 || next.behaviour==18)) ||
             (include_death && next.hp==0 && next.behaviour==21));
    }
};
} // namespace r2fix
