#pragma once
#include "rayman2fix/gamepad_input_policy.hpp"
#include "rayman2fix/gamepad_control_info.hpp"
#include <filesystem>
#include <array>

namespace r2fix {
using SdlPadLogger = void (*)(const char*);
// Single-thread owner. No SDL headers/import library or native keyboard writes.
// Explicit shutdown is available for standalone smoke tests; the in-game
// instance has process lifetime and is never destroyed under loader lock.
class SdlGamepads {
public:
    SdlGamepads() noexcept = default;
    SdlGamepads(const SdlGamepads&) = delete;
    SdlGamepads& operator=(const SdlGamepads&) = delete;
    bool initialize(const std::filesystem::path& dll, SdlPadLogger logger) noexcept;
    // The optional route is granted only by the authenticated first-visit
    // intro observer. It permits ONLY the dedicated finite landing pulse.
    PadSample poll(bool foreground, PadContext context, bool intro_impact=false,
                   bool intro_hold=false) noexcept;
    static constexpr std::uint16_t intro_impact_low=49152u, intro_impact_high=49152u;
    static constexpr std::uint32_t intro_impact_ms=250u;
    bool rumble_intro_impact() noexcept;
    // Short, bounded pulse on the current foreground gameplay owner only.
    static constexpr std::uint32_t max_rumble_ms = 250u;
    static constexpr std::uint32_t death_rumble_ms = 500u;
    static constexpr bool valid_rumble_duration(std::uint32_t ms,bool death=false) noexcept {
        return ms != 0u && ms <= (death ? death_rumble_ms : max_rumble_ms);
    }
    bool rumble(std::uint16_t low,std::uint16_t high,std::uint32_t ms,bool death=false) noexcept;
    // Dedicated bounded Dreamcast command. By default SDL may extend
    // an identical request's deadline without resending the motor values.
    // The opt-in shell refresh comparison explicitly resets before renewal.
    bool rumble_dc(std::uint16_t low,std::uint16_t high,bool force_refresh=false) noexcept;
    // Only continuous gameplay observers call this. Never interrupt the
    // independently authorized finite intro pulse; poll owns its boundaries.
    void cancel_rumble() noexcept { if(!rumble_is_intro_)stop_rumble(); }
    bool has_intro_rumble() const noexcept { return rumble_is_intro_; }
    void shutdown() noexcept;
    PadLabelFamily family() const noexcept { return family_; }
private:
    void stop_rumble(const char* reason="replacement") noexcept;
    struct Api;
    Api* api_ = nullptr;
    struct Slot { void* pad=nullptr; bool armed=false; };
    std::array<Slot,8> slots_{};
    void* pad_ = nullptr;
    void* rumble_pad_ = nullptr;
    bool rumble_eligible_ = false, intro_impact_eligible_ = false, rumble_is_intro_ = false;
    unsigned long rumble_started_ = 0;
    std::uint32_t rumble_duration_ = 0;
    unsigned rumble_stop_reports_ = 0;
    unsigned long owner_ = 0;
    unsigned long next_scan_ = 0;
    bool scan_due_ = true;
    SdlPadLogger logger_ = nullptr;
    PadLabelFamily family_ = PadLabelFamily::generic;
};
} // namespace r2fix
