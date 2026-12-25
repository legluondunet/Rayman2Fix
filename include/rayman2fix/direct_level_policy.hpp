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
// The native HANGON and GLOWFIST input actions set story V42 bits
// 1095 and 1143 respectively. They are permanent progression abilities,
// not the temporary Power Fist bonuses. Catalog order is NOT story order.
struct DirectLevelPowers {
    bool grapple=false, charge=false;
};
constexpr DirectLevelPowers direct_level_powers(std::string_view input) noexcept {
    const auto scene=direct_level_name(input);
    // First-visit state for the early Fairy Glade sections (Learn_31 is
    // also revisited later). Never deprive a player of a power already set.
    if(scene.empty() || scene=="learn_30" || scene=="learn_31" ||
       scene=="bast_20" || scene=="bast_22" || scene=="bonux")return {};
    if(scene=="learn_60" || scene=="ski_10" || scene=="ski_60" ||
       scene=="chase_10" || scene=="chase_22" || scene=="ly_10" ||
       scene=="water_10" || scene=="water_20" || scene=="rodeo_10" ||
       scene=="rodeo_40" || scene=="rodeo_60" || scene=="vulca_10" ||
       scene=="vulca_20" || scene=="glob_30" || scene=="glob_10")return {true,false};
    // Explicit late maps, including the out-of-order Learn_40 and Bast_10.
    if(scene=="glob_20" || scene=="whale_00" || scene=="whale_05" ||
       scene=="whale_10" || scene=="plum_00" || scene=="plum_10" ||
       scene=="plum_20" || scene=="bast_10" || scene=="cask_10" ||
       scene=="cask_30" || scene=="nave_10" || scene=="nave_15" ||
       scene=="nave_20" || scene=="seat_10" || scene=="seat_11" ||
       scene=="earth_10" || scene=="earth_20" || scene=="earth_30" ||
       scene=="ly_20" || scene=="helic_10" || scene=="helic_20" ||
       scene=="helic_30" || scene=="morb_00" || scene=="morb_10" ||
       scene=="morb_20" || scene=="learn_40" || scene=="ile_10" ||
       scene=="mine_10" || scene=="boat01" || scene=="boat02" ||
       scene=="astro_00" || scene=="astro_10" || scene=="rhop_10")return {true,true};
    return {}; // fail closed for newly added/unclassified scenes
}
inline constexpr unsigned kDirectGrappleBit=1095u, kDirectChargeBit=1143u;
constexpr unsigned direct_power_word(unsigned bit) noexcept { return (bit-1u)/32u; }
constexpr std::uint32_t direct_power_mask(unsigned bit) noexcept { return 1u<<((bit-1u)%32u); }
constexpr std::uint32_t direct_power_grant(std::uint32_t old,unsigned bit,bool needed) noexcept {
    return needed ? old|direct_power_mask(bit) : old;
}
static_assert(direct_power_word(kDirectGrappleBit)==34u && direct_power_mask(kDirectGrappleBit)==0x40u);
static_assert(direct_power_word(kDirectChargeBit)==35u && direct_power_mask(kDirectChargeBit)==0x400000u);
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
