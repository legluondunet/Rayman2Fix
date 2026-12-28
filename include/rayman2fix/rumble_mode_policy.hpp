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
    // The owner confirmed sustained crush feedback and strength in mode 14.
    // Preserve historical explicit probes, including the mode-23 control.
    constexpr bool crush_enabled() const noexcept {
        return (explicit_probe && mode>=14u && mode<=22u) ||
               (!explicit_probe && mode==22u) || seat_enabled();
    }
    // The owner confirmed sustained rocket-barrel feedback and strength
    // in mode 15; keep that same authenticated effect in default mode 22.
    constexpr bool rocket_enabled() const noexcept {
        return mode>=15u && mode<=24u;
    }
    // The owner confirmed the Russian seat in mode 24. Preserve
    // all historical explicit modes while adding it to standard gameplay.
    constexpr bool seat_enabled() const noexcept {
        return (explicit_probe && mode==24u) || (!explicit_probe && mode==22u);
    }
    // Owner log 20261225-081025 and physical gameplay validation:
    // keep the same contact feedback in normal mode. Discovery authenticates
    // the same native rule and declaration layout in every playable scene.
    constexpr bool trampoline_enabled() const noexcept {
        return !explicit_probe && mode==22u;
    }
    // Owner log 20261225-101750 and physical gameplay validation:
    // use authenticated current support and rupture feedback in normal mode.
    // Preserve all explicit comparison modes and the master INI opt-out.
    constexpr bool plank_enabled() const noexcept {
        return !explicit_probe && mode==22u;
    }
    // Owner log 20261225-112151 and physical gameplay validation:
    // authenticated net attachment feedback, preserving diagnostic modes.
    constexpr bool net_enabled() const noexcept {
        return !explicit_probe && mode==22u;
    }
    // Owner log 20261225-132132 and physical gameplay validation:
    // authenticated pontoon support feedback, preserving diagnostic modes.
    constexpr bool pontoon_enabled() const noexcept {
        return !explicit_probe && mode==22u;
    }
    // Owner log 20261225-193204 and physical gameplay validation:
    // authenticated moving climbing-wall feedback in normal mode only.
    constexpr bool climbing_wall_enabled() const noexcept {
        return !explicit_probe && mode==22u;
    }
    // Owner log 20261227-092356 and physical gameplay validation:
    // authenticated bastion/bridge support feedback in normal mode only.
    constexpr bool remaining_support_enabled() const noexcept {
        return !explicit_probe && mode==22u;
    }
    // Owner logs 20261228-002153 / 122404: validated owned Plane
    // feedback and shell handoff, preserving historical probe modes.
    constexpr bool flying_shell_enabled() const noexcept {
        return !explicit_probe && mode==22u;
    }
    // Owner log 20261228-135443, confirmed timing and intensity.
    constexpr bool rhop_enabled() const noexcept {
        return !explicit_probe && mode==22u;
    }
    // The owner confirmed both checkpoint and zero-HP death in mode 23.
    // Enable that same policy by default; keep explicit modes 1–22 historical.
    constexpr bool checkpoint_death_enabled() const noexcept {
        return (explicit_probe && mode==23u) || (!explicit_probe && mode==22u) || seat_enabled();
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
    if(value.size()==2u && value[0]==L'2' && value[1]>=L'0' && value[1]<=L'4')
        return {20u+unsigned(value[1]-L'0'),true};
    return {0u,true};
}

} // namespace r2fix
