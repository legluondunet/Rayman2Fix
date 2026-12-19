#pragma once
#include "rayman2fix/gamepad_input_policy.hpp"
#include <cstdint>
#include <string_view>

namespace r2fix {
// Use the verified PC playable-scene catalog. The first playable
// map needs a special intro/story handover; ball is a cinematic.
constexpr std::string_view direct_level_name(std::string_view input) noexcept {
    for(auto scene:kPadPlayableScenes)
        if(scene!="learn_10" && scene!="ball" && pad_scene_equal(input,scene))return scene;
    return {};
}
class DirectLevelGate {
    bool waiting_=false,dispatched_=false;
    std::uint32_t since_=0;
public:
    // Only a stable, foreground, fully initialized native main menu is
    // eligible. No automatic retry after a request, even on failure.
    constexpr bool update(bool ready,std::uint32_t now) noexcept {
        if(dispatched_)return false;
        if(!ready){waiting_=false;return false;}
        if(!waiting_){waiting_=true;since_=now;return false;}
        if(std::uint32_t(now-since_)<500u)return false;
        dispatched_=true;return true;
    }
};
} // namespace r2fix
