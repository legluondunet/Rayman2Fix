#pragma once

#include "rayman2fix/display.hpp"
#include "rayman2fix/presentation.hpp"
#include "rayman2fix/runtime_inject.hpp"

#include <filesystem>
#include <functional>
#include <string>

namespace r2fix {

class Startup;

struct GameLaunchPreflight {
    bool allowed = false;
    std::string reason;
};

// Only the exact user-supplied, SHA256-approved unprotected Rayman 2
// executable can be launched; the original protected CD EXE must remain
// verifiably saved under rayman2.exe.bak.
GameLaunchPreflight check_game_launch(const std::filesystem::path& game_dir);

struct ChildProcessResult {
    bool started = false;
    unsigned long exit_code = 0;
    unsigned long error_code = 0;
    PresentationResult presentation;
    FovHookResult fov_hook;
};

struct ChildDisplayOptions {
    bool borderless = false; // default false for unrelated test executables
    DisplayMetrics monitor;
    std::uint32_t output_width = 0;
    std::uint32_t output_height = 0;
    bool classic_4_3 = false; // launcher-approved policy, independent of output ratio
    bool enable_fov = false;
    bool skip_cinematics = false; // jail_20 key skip (INI default 1)
    bool skip_learn10 = false; // default enabled from INI; hidden debug opt-out
    bool remove_dialogue_backgrounds = false; // verified dialogue frame filter
    bool remove_cinematic_bars = false; // experimental GLI letterbox filter
    bool music_in_pause_menu = false; // opt-in native Theme/SXD ESC compensation
    bool gamepad_vibration = true; // [Features] GamepadVibration (default 1)
    bool dreamcast_butterflies = false; // [Features] DreamcastButterflies (default 0)
    std::uint32_t fps_limit = 60; // 0 = unlimited; applies to Glide grBufferSwap
    bool log_enabled = true;
    bool skip_executable_precheck = false; // only explicit --launch-no-verify
    std::uint32_t loading_transition_duration = 2400; // nominal ms; 0 disables extra pacing
    std::string loading_image_filter = "Lanczos3";
    bool vsync = true; // WGL swap interval 1; independent of FPS cap
    std::string direct_level; // opt-in, verified-launch-only map ID
};

// An external PMv2 activation manifest does not change the user's
// SHA256-approved executable, and requires no user-maintained INI options.
void ensure_rayman2_dpi_manifest(const std::filesystem::path& game_dir);

// Spawn a Windows process with an explicit working directory, using the
// executable path as lpApplicationName rather than going through a shell.
// Wait until it exits so Rayman2Fix.log can record the actual game result.
ChildProcessResult run_child_process(
    const std::filesystem::path& executable,
    const std::filesystem::path& working_directory,
    const ChildDisplayOptions& display = {},
    const std::function<void(const PresentationResult&)>& on_presentation = {});

// After a successful automatic installation/verification, try launching the
// supported game edition. Return 2 if blocked, 1 for OS/game error.
int launch_verified_game(Startup& startup, bool verify = true);

} // namespace r2fix
