// Exercise the actual gamepad acquisition implementation in isolated x86 CI.
// No game binary, video, audio or controller hardware is required.
#include "rayman2fix/sdl_gamepads.hpp"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <windows.h>

static_assert(sizeof(void*) == 4, "SDL3 smoke test requires x86");
static_assert(r2fix::SdlGamepads::valid_rumble_duration(250u));
static_assert(!r2fix::SdlGamepads::valid_rumble_duration(251u));
static_assert(r2fix::SdlGamepads::valid_rumble_duration(500u,true));
static_assert(!r2fix::SdlGamepads::valid_rumble_duration(501u,true));
static_assert(!r2fix::SdlGamepads::valid_rumble_duration(0u,true));
namespace {
void report(const char* line) { std::puts(line); }
}
int wmain(int argc, wchar_t** argv) {
    namespace fs = std::filesystem;
    using namespace r2fix;
    if (argc != 2 || !fs::path(argv[1]).is_absolute()) return 2;
    const fs::path dll(argv[1]);
    SdlGamepads pads;
    if (pads.initialize(dll.parent_path() / "missing-SDL3.dll", &report) ||
        pads.initialize(fs::path(L"SDL3.dll"), &report)) return 1;
    if (!pads.initialize(dll, &report)) return 1;
    // Never drive motors on an unattended runner. Test refusal paths only.
    if (pads.rumble(16384u,24576u,150u)) return 1; // no sample yet
    const auto active = pads.poll(true, PadContext::gameplay);
    if (pads.rumble(16384u,24576u,0u) || pads.rumble(16384u,24576u,251u) ||
        pads.rumble(16384u,24576u,501u,true) ||
        pads.rumble(0u,0u,150u)) return 1;
    if (!active.connected && pads.rumble(16384u,24576u,150u)) return 1;
    const auto background = pads.poll(false, PadContext::gameplay);
    const bool neutral = !background.foreground && !pad_actions(background) &&
        pad_movement(background).x == 0 && pad_movement(background).y == 0;
    if (pads.rumble(16384u,24576u,150u) ||
        pads.rumble(65535u,32768u,500u,true)) return 1; // background
    pads.shutdown();
    if (pads.rumble(16384u,24576u,150u)) return 1;
    if (!neutral || pads.poll(true, PadContext::gameplay).connected ||
        pads.family() != PadLabelFamily::generic) return 1;
    if (!pads.initialize(dll, &report)) return 1;
    (void)pads.poll(true, PadContext::menu);
    if (pads.rumble(16384u,24576u,150u)) return 1;
    pads.shutdown();
    std::printf("SDL3 3.4.20 x86 acquisition: PASS, controller=%u\n", unsigned(active.connected));
    return 0;
}
