#pragma once
#include <string_view>

namespace r2fix {

// Keep the historical probes for explicit comparisons. Without an override,
// use the validated combined motor policy, not the read-only research scan.
struct RumbleModeSelection {
    unsigned mode=0;
    bool explicit_probe=false;

    constexpr bool shell_scan() const noexcept {
        return explicit_probe && mode>=16u && mode<=22u;
    }
    // Physical validation of the crush and rocket references is still pending.
    constexpr bool crush_enabled() const noexcept {
        return explicit_probe && mode>=14u && mode<=22u;
    }
    constexpr bool rocket_enabled() const noexcept {
        return explicit_probe && mode>=15u && mode<=22u;
    }
};

constexpr RumbleModeSelection select_rumble_mode(bool enabled,bool present,std::wstring_view value) noexcept {
    // The user's INI opt-out is authoritative, including explicit hardware probes.
    if(!enabled)return {0u,present};
    if(!present)return {22u,false};
    // An explicit zero, empty or malformed override keeps the motors disabled.
    if(value.size()==1u && value[0]>=L'1' && value[0]<=L'9')
        return {unsigned(value[0]-L'0'),true};
    if(value.size()==2u && value[0]==L'1' && value[1]>=L'0' && value[1]<=L'9')
        return {10u+unsigned(value[1]-L'0'),true};
    if(value.size()==2u && value[0]==L'2' && value[1]>=L'0' && value[1]<=L'2')
        return {20u+unsigned(value[1]-L'0'),true};
    return {0u,true};
}

} // namespace r2fix
