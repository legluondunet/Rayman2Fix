#include "rayman2fix/auto_flow.hpp"
#include "rayman2fix/launcher_console_policy.hpp"
#include "rayman2fix/disc.hpp"
#include "rayman2fix/display.hpp"
#include "rayman2fix/game_launch.hpp"
#include "rayman2fix/startup.hpp"
#include "rayman2fix/wine_host_reexec.hpp"
#include "rayman2fix/direct_level_policy.hpp"

#include <filesystem>
#include <fstream>
#include <functional>
#include <cctype>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace fs = std::filesystem;

#ifndef RAYMAN2FIX_VERSION
#define RAYMAN2FIX_VERSION "unknown"
#endif

#ifdef RAYMAN2FIX_EXPERIMENTAL_CD_INSTALL
static constexpr auto installation_policy = r2fix::InstallEditionPolicy::experimental_cd_and_gog;
#else
static constexpr auto installation_policy = r2fix::InstallEditionPolicy::gog_only;
#endif

static void usage() {
    std::cout
        << "Rayman2Fix " RAYMAN2FIX_VERSION "\n"
        << (installation_policy == r2fix::InstallEditionPolicy::gog_only
            ? "Install, verify and launch the supported Rayman 2 GOG edition.\n\n"
            : "Experimental maintainer build: GOG and CD installation.\n\n")
        << "Usage:\n"
        << "  Rayman2Fix.exe                       automatic install/verify/launch\n"
        << "  Rayman2Fix.exe --install-only        install/verify/upgrade without launching\n"
        << "  Rayman2Fix.exe --launch-no-verify    launch directly; no checks or repairs\n"
        << "  Rayman2Fix.exe --level bast_22       experimental direct map launch (fresh session)\n"
        << "  Rayman2Fix.exe --list-levels         list direct map identifiers\n"
        << "  Rayman2Fix.exe --verify              verify installed game assets\n"
        << "  Rayman2Fix.exe --inspect image.iso  developer-only read-only media diagnostic\n"
        << "  Rayman2Fix.exe --inspect image.cue [track.bin|track.img]\n"
        << "  Rayman2Fix.exe --version             show installer version\n"
        << "  Rayman2Fix.exe --help                show this help (-h also accepted)\n"
        << "  Rayman2Fix.exe --verbose             verbose console diagnostics\n\n"
        << "--verbose may be combined with a command, in either order, and keeps the console visible.\n"
        << "Set RAYMAN2FIX_NO_DIALOG=1 for unattended automatic runs.\n"
        << (installation_policy == r2fix::InstallEditionPolicy::gog_only
            ? "Automatic install searches for one GOG offline setup EXE with its matching BIN files.\n"
            : "Experimental installation accepts an original disc image or GOG offline setup.\n")
        << "Installation directory: <launcher>/game/ (game assets and fix.dll)\n"
        << "Resources: <launcher>/game/glide2x.dll, mods/, docs/, state/\n"
        << "Unchecked launch does not verify executable presence, hashes, game files,\n"
        << "or modify/repair the installation; OS errors are returned as-is.\n"
        << "Options: <launcher>/Rayman2Fix.ini\n"
        << "Installer log: <launcher>/Rayman2Fix_installer.log\n"
        << "Game/runtime log: <launcher>/Rayman2Fix.log\n";
}

static int inspect_cd(const fs::path& executable, const std::vector<fs::path>& media,
                      bool verbose) {
    const fs::path base = r2fix::Startup::executable_path(executable).parent_path();
    const fs::path report = base / "Rayman2Fix_inspect.log";
    if (fs::exists(report) && (!fs::is_regular_file(report) || fs::is_symlink(report)))
        throw std::runtime_error("inspect report path is not a regular file");
    std::ofstream log(report, std::ios::binary | std::ios::trunc);
    if (!log) throw std::runtime_error("cannot write Rayman2Fix_inspect.log");
    log << "Rayman2Fix INSPECT v1\n";
    log << "Input=" << media[0].u8string() << "\n";
    if (media.size()==2) log << "DataTrack=" << media[1].u8string() << "\n";
    int result=0;
    try {
        const fs::path source=media[0].is_absolute()?media[0]:base/media[0];
        const fs::path track=media.size()==2?
            (media[1].is_absolute()?media[1]:base/media[1]):fs::path{};
        const auto image = r2fix::DiscImage::open(source, track);
        const auto& info=image.info();
        log << "Volume=" << info.volume_id << "\nFormat=" << info.format
            << "\nFilenameSource=" << info.filename_source
            << "\nImageBytes=" << info.image_bytes
            << "\nVolumeBytes=" << info.volume_bytes
            << "\nFiles=" << info.files.size()
            << "\nSkippedFiles=" << info.skipped_files
            << "\nSuspectFiles=" << info.suspect_files << "\n";
        log << "FILE\tSIZE\tLBA\tSTATUS\n";
        for (const auto& entry:info.files) {
            log << entry.relative_path.u8string() << '\t'
                << entry.size_bytes << '\t' << entry.extent_lba << '\t'
                << (entry.invalid_extent ? "SUSPECT: " + entry.invalid_reason :
                    entry.skipped_by_cd_recipe ? "KNOWN-EXCLUSION" : "OK") << '\n';
            if (verbose)
                std::cout << "INSPECT: " << entry.relative_path.u8string()
                          << " bytes=" << entry.size_bytes << '\n';
        }
        log << "INSPECT_RESULT=COMPLETE\n";
    } catch (const std::exception& error) {
        log << "INSPECT_RESULT=FAILED\nError=" << error.what() << '\n';
        std::cerr << "Rayman2Fix: inspection failed: " << error.what() << '\n';
        result=2;
    }
    log.flush();
    if (!log) throw std::runtime_error("failed to finish inspect report");
    std::cout << "Inspection report: " << report.u8string() << '\n';
    return result;
}

#ifdef _WIN32
static bool unattended_automatic_launch() {
    wchar_t suppress[2]{};
    return GetEnvironmentVariableW(L"RAYMAN2FIX_NO_DIALOG", suppress, 2) == 1 &&
           suppress[0] == L'1';
}

static bool is_console_handle(DWORD identifier) {
    const HANDLE handle = GetStdHandle(identifier);
    DWORD mode = 0;
    return handle && handle != INVALID_HANDLE_VALUE && GetConsoleMode(handle, &mode);
}
static bool owns_console(HWND console) {
    if (!console || GetConsoleWindow() != console) return false;
    DWORD pids[2]{};
    const DWORD count = GetConsoleProcessList(pids, 2);
    const bool own_console = count == 1 && pids[0] == GetCurrentProcessId();
    const bool console_stdio = is_console_handle(STD_INPUT_HANDLE) &&
                              is_console_handle(STD_OUTPUT_HANDLE) &&
                              is_console_handle(STD_ERROR_HANDLE);
    return r2fix::should_hide_launcher_console(true, false, false, true,
                                              count, own_console, console_stdio);
}
#endif

// Only ever restore a visible, private window hidden by this invocation.
// Caller-owned terminals, redirects and hidden pseudoconsole handles stay untouched.
static std::function<void(bool)> hide_private_launcher_console(bool automatic, bool verbose) {
#ifdef _WIN32
    if (!automatic || verbose || unattended_automatic_launch()) return {};
    const HWND console = GetConsoleWindow();
    if (!owns_console(console) || !IsWindowVisible(console) ||
        !ShowWindow(console, SW_HIDE)) return {};
    return [console](bool show) {
        if (owns_console(console)) ShowWindow(console, show ? SW_SHOWNOACTIVATE : SW_HIDE);
    };
#else
    (void)automatic;
    (void)verbose;
    return {};
#endif
}

static void show_automatic_failure(r2fix::AutomaticFailure failure) {
#ifdef _WIN32
    const auto* message = r2fix::automatic_failure_message(failure);
    if (!message || unattended_automatic_launch()) return;
    MessageBoxA(nullptr, message, "Rayman2Fix",
                MB_OK | MB_ICONERROR | MB_SETFOREGROUND | MB_TASKMODAL);
#else
    (void)failure;
#endif
}

static int cli(int argc, const fs::path* args) {
    bool automatic_dialog = false;
    auto failure = r2fix::AutomaticFailure::none;
    try {
        std::string command, direct_level;
        bool verbose = false;
        bool wine_audio_host_ready = false;  // internal single-reexec guard
        std::vector<fs::path> media;
        for (int i=1; i<argc; ++i) {
            const std::string argument = args[i].string();
            if (argument == "--verbose" && !verbose) {
                verbose = true;
                continue;
            }
            if (argument == "--wine-audio-host-ready" &&
                !wine_audio_host_ready) {
                wine_audio_host_ready = true;
                continue;
            }
            if(command.empty() && argument=="--level" && i+1<argc) {
                const auto requested=args[++i].string();
                const auto canonical=r2fix::direct_level_name(requested);
                if(canonical.empty()) {
                    std::cerr << "Unknown or unsupported direct map; use --list-levels.\n";
                    return 2;
                }
                direct_level=std::string(canonical);
                command="--level";
                continue;
            }
            if (command.empty() &&
                (argument == "--help" || argument == "-h" ||
                 argument == "--version" || argument == "--verify" ||
                 argument == "--install-only" || argument == "--list-levels" ||
                 argument == "--launch-no-verify" || argument == "--inspect")) {
                command = argument;
                continue;
            }
            if (command == "--inspect" && !argument.empty() &&
                argument[0] != '-' && media.size()<2) {
                media.push_back(args[i]);
                continue;
            }
            usage();
            return 2;
        }
        if (command == "--inspect") {
            if (media.empty() || media.size()>2) {usage();return 2;}
            const auto extension=media.front().extension().string();
            auto lower=extension;
            for (auto& ch:lower) ch=static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            if (lower!=".iso" && lower!=".cue") {usage();return 2;}
            if (media.size()==2) {
                auto track_ext=media.back().extension().string();
                for (auto& ch:track_ext) ch=static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                if (lower!=".cue" || (track_ext!=".bin" && track_ext!=".img")) {
                    usage();return 2;
                }
            }
            return inspect_cd(args[0],media,verbose);
        }
        if (!media.empty()) {usage();return 2;}
        if (command == "--help" || command == "-h") {usage();return 0;}
        if(command=="--list-levels") {
            for(auto scene:r2fix::kPadPlayableScenes)
                if(!r2fix::direct_level_name(scene).empty())std::cout << scene << "\n";
            return 0;
        }
        if (command == "--version") {
            std::cout << "Rayman2Fix " RAYMAN2FIX_VERSION "\n";return 0;
        }

        // Hide only the launcher's private console before the Wine audio
        // parent prints/spawns, so it cannot remain visible behind the child
        // dialog. The guarded child independently checks its own console.
        const auto install_console = hide_private_launcher_console(command.empty(), verbose);

        // Only the ordinary no-argument flow needs Wine audio.
        // Reexec BEFORE Startup.initialize so no installer logs, receipts
        // or any of the game's files are touched by the parent instance.
        // The guarded child continues through the exact same normal flow.
        if (const auto child_exit = r2fix::maybe_reexec_with_wine_host_audio(
                r2fix::Startup::executable_path(args[0]),
                command.empty() || command=="--level",wine_audio_host_ready,verbose,direct_level)) {
            return *child_exit;
        }

        // The Wine parent returns the child's exit code without another dialog.
        automatic_dialog = command.empty();
        failure = r2fix::AutomaticFailure::startup;
        r2fix::configure_launcher_dpi_awareness();
        r2fix::Startup startup(r2fix::Startup::executable_path(args[0]));
        startup.set_install_console(install_console);
        startup.set_verbose(verbose);
        startup.set_direct_level(direct_level);
        const bool unchecked = command == "--launch-no-verify";
        startup.initialize(!unchecked);
        // The hardware inventory is diagnostic only. Avoid loading graphics
        // and input APIs on a silent run, but keep --verbose output.
        if (startup.logging_enabled() || verbose) r2fix::log_system_inventory(startup);
        startup.log("COMMAND: name=" + (command.empty() ? "automatic" : command) +
                    " verbose=" + (verbose ? "1" : "0") +
                    " edition_policy=" + (installation_policy == r2fix::InstallEditionPolicy::gog_only
                        ? "gog-only" : "experimental-cd-and-gog"));
        if (unchecked) return r2fix::launch_verified_game(startup, false);
        if (command == "--verify") return r2fix::verify_installation(startup, installation_policy);
        if (command == "--install-only") return r2fix::run_automatic(startup, true, nullptr, installation_policy);
        const int result = r2fix::run_automatic(startup, false, &failure, installation_policy);
        if (automatic_dialog && result != 0) show_automatic_failure(failure);
        return result;
    } catch (const std::exception& e) {
        std::cerr << "Rayman2Fix: ERROR: " << e.what() << '\n';
        if (automatic_dialog) show_automatic_failure(failure);
        return 1;
    }
}
#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
    std::vector<fs::path> args;
    for (int i = 0; i < argc; ++i) args.emplace_back(argv[i]);
    return cli(argc, args.data());
}
#else
int main(int argc, char** argv) {
    std::vector<fs::path> args;
    for (int i = 0; i < argc; ++i) args.emplace_back(argv[i]);
    return cli(argc, args.data());
}
#endif
