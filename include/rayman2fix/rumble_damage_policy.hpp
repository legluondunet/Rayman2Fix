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
    bool fatal_hit_pending_=false;
    bool checkpoint_death_sent_=false;
    bool native_death_sent_=false;
    static constexpr bool native_death_chain(int b) noexcept {
        return b==10 || b==21 || b==43 || b==44 || b==0 || b==45;
    }
public:
    constexpr bool update(RumbleHealthSample next, bool include_death=false,
                          bool include_checkpoint_death=false,
                          bool include_state_death=false,
                          bool boundary_death=false) noexcept {
        if(!next.valid()) { previous_={}; fatal_hit_pending_=checkpoint_death_sent_=native_death_sent_=false; return false; }
        const auto old=previous_;
        previous_=next;
        // Never replay effects after a context/owner/actor transition or
        // changes to the health capacity.
        const bool same=old.valid() && old.scene==next.scene && old.actor==next.actor &&
            old.model==next.model && old.device==next.device &&
            old.max_hp==next.max_hp && old.cap==next.cap;
        if(!same) {
            fatal_hit_pending_=checkpoint_death_sent_=false;
            native_death_sent_=include_death && include_state_death &&
                (next.behaviour==10 || next.behaviour==21 || next.behaviour==43 || next.behaviour==44);
            return false;
        }
        const bool loss=old.hp>next.hp;
        // A single native death episode can pass through disabled, death
        // fade and checkpoint initialization states. A plain disabled state
        // is not a death: require an independently authenticated producer.
        // Its confirmation may arrive after the initial behaviour edge.
        if(include_death && include_state_death) {
            if(!native_death_chain(next.behaviour))native_death_sent_=false;
            if(next.behaviour==21 || (next.behaviour==10 && boundary_death)) {
                const bool entered=!native_death_sent_ && old.behaviour!=43 && old.behaviour!=44;
                native_death_sent_=checkpoint_death_sent_=true;
                fatal_hit_pending_=false;
                return entered;
            }
        } else native_death_sent_=false;
        // A lethal environmental hazard may take HP but return Rayman to
        // a checkpoint without exhausting his health. Only an observed
        // HP loss on entry into the native death state is eligible.
        if(!include_checkpoint_death || !include_death || next.behaviour!=21)
            checkpoint_death_sent_=false;
        if(include_death && include_checkpoint_death && next.hp>0 &&
           loss && next.behaviour==21 && old.behaviour!=21) {
            fatal_hit_pending_=false;
            checkpoint_death_sent_=true;
            return true;
        }
        // Build 2250: the lethal HP edge occurred in behaviour 14;
        // behaviour 21 followed one poll later with HP already zero.
        // Retain only the observed lethal hit while it remains in that
        // same behaviour, until the native death state confirms it.
        // Never arm from a zero-HP baseline or replay on retry/respawn.
        if(include_death && next.hp==0) {
            const bool death=next.behaviour==21 && !checkpoint_death_sent_ &&
                (loss || (fatal_hit_pending_ && old.hp==0 && old.behaviour==14));
            fatal_hit_pending_=next.behaviour==14 && (loss || fatal_hit_pending_);
            return death;
        }
        fatal_hit_pending_=false;
        // Ordinary losses retain the previously verified behaviour list.
        return loss && next.hp>0 && (next.behaviour==2 || next.behaviour==3 ||
                                    next.behaviour==14 || next.behaviour==18);
    }
};
} // namespace r2fix
