#pragma once
#include <cstdint>
#include <cmath>

namespace r2fix {
// A normal launch honors the master vibration switch / standard rumble
// mode and never changes the user's skip settings. Explicit trace modes
// retain their previous per-process natural-scene behavior with Log=1.
struct IntroLandingPolicy {
    bool motor=false, trace=false;
    constexpr bool observe() const noexcept { return motor || trace; }
    constexpr bool force_natural_scene() const noexcept { return trace; }
};
constexpr IntroLandingPolicy select_intro_landing_policy(
    bool standard_motors, bool logging, unsigned probe) noexcept {
    return {standard_motors && probe!=1u,
            logging && (probe==1u || probe==2u)};
}

// Validated PC first-visit cinematic event, not a reconstruction of
// the Dreamcast command. The phase edge was correlated with a 20-unit fall.
struct IntroLandingSample {
    std::uint32_t director=0, standin=0, tick=0;
    int phase=-1;
    float x=0, y=0, z=0;
    bool valid() const noexcept {
        return director && standin && director!=standin &&
               std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
    }
};
class IntroLandingGate {
    IntroLandingSample prior_{};
    bool armed_=false, fired_=false;
    float start_x_=0, start_y_=0, start_z_=0;
public:
    // Losing the authenticated route discards partial falls. A completed
    // request cannot be repeated within this visit, even after focus loss.
    void invalidate() noexcept { prior_={}; armed_=false; }
    bool update(IntroLandingSample s) noexcept {
        if(!s.valid()) {invalidate();return false;}
        if(fired_)return false;
        const auto old=prior_;
        prior_=s;
        if(!old.valid() || s.director!=old.director || s.standin!=old.standin ||
           std::uint32_t(s.tick-old.tick)>150u) {
            armed_=false;return false;
        }
        // Require the observed initial waiting phase and entry into fall.
        // Never arm from a baseline already midway through the animation.
        if(old.phase==2000 && s.phase==1200) {
            armed_=true;start_x_=old.x;start_y_=old.y;start_z_=old.z;
        }
        if(!armed_)return false;
        // The known fall is vertical. Reject unrelated cinematic movement,
        // ascending, interrupted or unverified phase transitions.
        if(std::fabs(s.x-start_x_)>0.25f || std::fabs(s.y-start_y_)>0.25f ||
           s.z>old.z+0.1f) {armed_=false;return false;}
        if(s.phase==1200)return false;
        const bool impact=old.phase==1200 && s.phase==2000 &&
                          start_z_-s.z>=10.f;
        armed_=false;
        if(impact)fired_=true;
        return impact;
    }
};
} // namespace r2fix
