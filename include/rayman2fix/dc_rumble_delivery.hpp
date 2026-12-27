#pragma once
#include "rayman2fix/dc_rumble_policy.hpp"
#include <cstdint>

namespace r2fix {
// Owner-thread, one-poll mailbox. The last fresh start supersedes any
// earlier stop in this batch. Retain the stop as a fail-safe if the
// later start is stale. No new script event means no renewal.
struct DcRumbleBatch {
    bool stop=false;
    DcRumbleOutput start{};
    std::uint32_t at=0;
    constexpr void push(DcRumbleOutput v,std::uint32_t now) noexcept {
        if(!v.valid)return;
        if(v.stopped()) {stop=true;start={};}
        else {start=v;at=now;}
    }
    constexpr bool fresh(std::uint32_t now) const noexcept {
        return start.valid && !start.stopped() && std::uint32_t(now-at)<=100u;
    }
    constexpr bool should_stop(std::uint32_t now) const noexcept {
        return stop && !fresh(now);
    }
};
// A scene ID describes delivery, not the lifetime of the authenticated
// private rule. Re-arm only if the caller has verified the current actor,
// model and rule pointer; never carry commands across a boundary.
struct DcRumbleRoute {
    std::uint32_t scene=0, device=0;
    bool armed=false;
    // True means that queued requests and motor state must be discarded.
    constexpr bool update(bool verified,std::uint32_t next_scene,
                          std::uint32_t next_device) noexcept {
        const bool live=verified && next_scene && next_device;
        const bool boundary=!live || !armed || scene!=next_scene || device!=next_device;
        armed=live;
        scene=live?next_scene:0;
        device=live?next_device:0;
        return boundary;
    }
};
class DcRumbleRenewal {
    DcRumbleOutput previous_{};
    std::uint32_t at_=0;
    bool accepted_=false;
public:
    constexpr void reset() noexcept {previous_={};at_=0;accepted_=false;}
    constexpr bool due(DcRumbleOutput v,std::uint32_t now) const noexcept {
        if(!v.valid || v.stopped())return false;
        if(!previous_.valid)return true;
        const auto elapsed=std::uint32_t(now-at_);
        if(!accepted_)return elapsed>=100u;
        return previous_.low!=v.low || previous_.high!=v.high || elapsed>=600u;
    }
    constexpr void attempted(DcRumbleOutput v,std::uint32_t now,bool accepted) noexcept {
        previous_=v;at_=now;accepted_=accepted;
    }
};
// Diagnostic reference only: a verified native behaviour drives output,
// independently of the restored Dreamcast conditional command branches.
struct DcHelicopterReferenceDecision { bool stop=false, start=false; };
class DcHelicopterReference {
    DcRumbleRoute route_{};
    DcRumbleRenewal renewal_{};
    bool active_=false;
public:
    // A verified non-player contact can share the same single continuous
    // motor route without pretending its state is a Rayman behaviour.
    constexpr DcHelicopterReferenceDecision update_active(bool verified,std::uint32_t scene,
        std::uint32_t device,bool requested,DcRumbleOutput output,std::uint32_t now) noexcept {
        const bool boundary=route_.update(verified,scene,device);
        const bool active=route_.armed && requested && output.valid && !output.stopped();
        const bool stop=active_ && (boundary || !active);
        if(boundary || !active)renewal_.reset();
        active_=active;
        return {stop,active && renewal_.due(output,now)};
    }
    constexpr DcHelicopterReferenceDecision update(bool verified,std::uint32_t scene,
        std::uint32_t device,int behaviour,DcRumbleOutput output,std::uint32_t now,
        int target_behaviour=4) noexcept {
        return update_active(verified,scene,device,behaviour==target_behaviour &&
            (target_behaviour==5 || target_behaviour==4 || target_behaviour==39 ||
             target_behaviour==17 || target_behaviour==19 || target_behaviour==25 || target_behaviour==12),output,now);
    }
    constexpr void attempted(DcRumbleOutput output,std::uint32_t now,bool accepted) noexcept {
        renewal_.attempted(output,now,accepted);
    }
};
// Mode 19: correlate the last verified riding HP with an immediate
// return to the verified Rayman actor. The shell's own max-max byte is
// zero, so do not feed it into the general Rayman health gate.
struct DcShellExitImpact {
    int before=-1,after=-1;
    constexpr bool requested() const noexcept {return after>=0 && before>after;}
    constexpr bool death() const noexcept {return requested() && after==0;}
};
class DcShellExitGate {
    std::uint32_t scene_=0,device_=0,actor_=0,at_=0;
    int hp_=-1,max_=-1;
    bool plane_=false;
public:
    constexpr void reset() noexcept {scene_=device_=actor_=at_=0;hp_=max_=-1;plane_=false;}
    constexpr DcShellExitImpact update(bool eligible,std::uint32_t scene,std::uint32_t device,
        std::uint32_t actor,bool shell,bool rayman,int behaviour,int hp,int max,std::uint32_t now,bool include_death=false,bool plane=false) noexcept {
        if(!eligible || !scene || !device || !actor || max<=0 || hp<0 || hp>max) {reset();return {};}
        if(scene_!=scene || device_!=device || plane_!=plane)reset();
        if(shell && behaviour==(plane?12:5) && hp>0) {
            scene_=scene;device_=device;actor_=actor;at_=now;hp_=hp;max_=max;plane_=plane;return {};
        }
        if(hp_<0 || std::uint32_t(now-at_)>150u || max!=max_) {reset();return {};}
        if(shell && actor==actor_ && behaviour==19)return {};
        const bool damaged=behaviour==10 && hp>0 && hp<hp_;
        const bool fatal=include_death && behaviour==21 && hp==0 && hp_>0;
        const DcShellExitImpact impact=rayman && actor!=actor_ && (damaged || fatal)?
            DcShellExitImpact{hp_,hp}:DcShellExitImpact{};
        reset();return impact;
    }
};
// Finite impact priority window; never carry it across route boundaries.
class RumbleImpactPriority {
    std::uint32_t scene_=0,device_=0,at_=0,duration_=0;
public:
    constexpr void begin(std::uint32_t scene,std::uint32_t device,
                         std::uint32_t now,std::uint32_t duration) noexcept {
        scene_=scene;device_=device;at_=now;duration_=duration;
    }
    constexpr bool blocks(bool eligible,std::uint32_t scene,std::uint32_t device,
                          std::uint32_t now) noexcept {
        if(!eligible || !scene || !device || scene!=scene_ || device!=device_ ||
           std::uint32_t(now-at_)>=duration_)duration_=0;
        return duration_!=0;
    }
};
} // namespace r2fix
