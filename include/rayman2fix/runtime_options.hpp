#pragma once

#include <cstddef>
#include <cstdint>

namespace r2fix {

// Wire layout shared by the x86 launcher and runtime. API 3 added
// vibration (default on), API 4 adds Dreamcast butterflies (default off).
// Read a field only if the launcher supplied the corresponding prefix.
constexpr std::uint32_t kRuntimeConfigMagic=0x32584652u; // RFX2
constexpr unsigned kRuntimeApiVersion=4u;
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
    std::uint32_t dreamcast_butterflies;
};
constexpr std::uint32_t kLegacyRuntimeOptionsSize=44u;
constexpr std::uint32_t kRuntimeOptionsV3Size=48u;
static_assert(offsetof(RuntimeOptions,gamepad_vibration)==kLegacyRuntimeOptionsSize,
              "Rayman2Fix legacy runtime ABI prefix mismatch");
static_assert(offsetof(RuntimeOptions,dreamcast_butterflies)==kRuntimeOptionsV3Size,
              "Rayman2Fix API 3 runtime ABI prefix mismatch");
static_assert(sizeof(RuntimeOptions)==52u,"Rayman2Fix runtime ABI size mismatch");

constexpr bool runtime_options_size_supported(std::uint32_t size) noexcept {
    return size==kLegacyRuntimeOptionsSize || size==kRuntimeOptionsV3Size ||
           size==sizeof(RuntimeOptions);
}

constexpr bool runtime_vibration_flag_valid(const RuntimeOptions& settings) noexcept {
    return runtime_options_size_supported(settings.size) &&
           (settings.size==kLegacyRuntimeOptionsSize || settings.gamepad_vibration<=1u);
}

constexpr bool runtime_vibration_enabled(const RuntimeOptions& settings) noexcept {
    return runtime_options_size_supported(settings.size) &&
           (settings.size==kLegacyRuntimeOptionsSize || settings.gamepad_vibration==1u);
}

constexpr bool runtime_butterflies_flag_valid(const RuntimeOptions& settings) noexcept {
    return runtime_options_size_supported(settings.size) &&
           (settings.size!=sizeof(RuntimeOptions) || settings.dreamcast_butterflies<=1u);
}

constexpr bool runtime_butterflies_enabled(const RuntimeOptions& settings) noexcept {
    return settings.size==sizeof(RuntimeOptions) && settings.dreamcast_butterflies==1u;
}

} // namespace r2fix
