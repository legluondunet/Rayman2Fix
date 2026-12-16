#pragma once
#include <cstdint>
#include "rayman2fix/gamepad_input_policy.hpp"
namespace r2fix {
constexpr bool murfy_prompt_scope(bool foreground,PadContext context) noexcept {
    return foreground && (context==PadContext::gameplay || context==PadContext::world_map ||
                          context==PadContext::menu || context==PadContext::pause_menu);
}
// Diagnostic input-family selection only. Neutral/connected is not activity.
// No control mapping or input delivery is modified.
enum class MurfyPromptDevice : unsigned { keyboard=0, xbox=1, playstation=2, generic=3 };
struct MurfyPromptSelection {
    MurfyPromptDevice device=MurfyPromptDevice::keyboard;
    std::uint32_t owner=0;
    bool pad_was_active=false;
    bool keyboard_was_active=false;
    constexpr MurfyPromptDevice update(bool scope,bool connected,std::uint32_t id,
        MurfyPromptDevice family,bool pad_active,bool keyboard_active) noexcept {
        if(!scope) {
            // Loading, respawn, menus and focus loss are not keyboard input.
            // Retain the last selected family; rearm activity edges for the
            // next authenticated gameplay/world-map sample.
            pad_was_active=false;keyboard_was_active=false;
            return device;
        }
        const bool keyboard_edge=keyboard_active&&!keyboard_was_active;
        const bool pad_edge=connected&&id&&pad_active&&(!pad_was_active||owner!=id);
        if(!connected||!id) device=MurfyPromptDevice::keyboard;
        if(keyboard_edge)device=MurfyPromptDevice::keyboard;
        else if(pad_edge)device=family;
        owner=connected?id:0;
        pad_was_active=connected&&id&&pad_active;
        keyboard_was_active=keyboard_active;
        return device;
    }
};
}
