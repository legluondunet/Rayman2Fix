#pragma once

#include <cstddef>
#include <cstdint>

namespace r2fix {

// Wire layout shared by the x86 launcher and runtime. API 3 appends
// the gamepad vibration flag; the previous 44-byte payload is accepted
// by the new runtime and defaults the feature to enabled.
constexpr std::uint32_t kRuntimeConfigMagic=0x32584652u; // RFX2
constexpr unsigned kRuntimeApiVersion=3u;
struct RuntimeOptions {
    std::uint32_t size;
    std::uint32_t magic;
    std::uint32_t output_width;
    std::uint32_t output_height;
    std::uint32_t logging;
    std::uint32_t skip_cinematics;
    std::uint32_t remove_dialogue_backgrounds;
    std::uint32_t remove_cinematic_bars;
    std::uint32_t music_in_pause_menu;
    std::uint32_t skip_learn10;
    std::uint32_t classic_4_3;
    std::uint32_t gamepad_vibration;
};
constexpr std::uint32_t kLegacyRuntimeOptionsSize=44u;
static_assert(offsetof(RuntimeOptions,gamepad_vibration)==kLegacyRuntimeOptionsSize,
              "Rayman2Fix legacy runtime ABI prefix mismatch");
static_assert(sizeof(RuntimeOptions)==48u,"Rayman2Fix runtime ABI size mismatch");

constexpr bool runtime_options_size_supported(std::uint32_t size) noexcept {
    return size==kLegacyRuntimeOptionsSize || size==sizeof(RuntimeOptions);
}

constexpr bool runtime_vibration_flag_valid(const RuntimeOptions& settings) noexcept {
    return settings.size==kLegacyRuntimeOptionsSize ||
           (settings.size==sizeof(RuntimeOptions) && settings.gamepad_vibration<=1u);
}

constexpr bool runtime_vibration_enabled(const RuntimeOptions& settings) noexcept {
    return settings.size==kLegacyRuntimeOptionsSize ||
           (settings.size==sizeof(RuntimeOptions) && settings.gamepad_vibration==1u);
}

} // namespace r2fix
