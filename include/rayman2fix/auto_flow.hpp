#pragma once

namespace r2fix {
class Startup;

// The standard 1.0.0 launcher supports GOG only. A maintainer-only build
// can explicitly re-enable the historical CD installation path.
enum class InstallEditionPolicy { gog_only, experimental_cd_and_gog };

// Status of the automatic installation phase, separate from the exit status
// of the original game. Only the interactive launcher presents dialogs.
enum class AutomaticFailure {
    none,
    startup,
    missing_source,
    ambiguous_source,
    unreadable_source,
    verification,
    gog_installation,
    installation
};

inline constexpr const char* automatic_failure_message(AutomaticFailure failure) {
    switch (failure) {
    case AutomaticFailure::missing_source:
        return "Rayman2Fix requires the GOG offline installer for Rayman 2: The Great Escape.\n\n"
               "Place the original setup EXE and all its matching BIN files in the same folder "
               "as Rayman2Fix.exe, then run Rayman2Fix again.";
    case AutomaticFailure::ambiguous_source:
        return "More than one installation source was found.\n\n"
               "Keep only one complete GOG offline installer set beside Rayman2Fix.exe. "
               "Move other installation sources to a separate folder and try again.";
    case AutomaticFailure::unreadable_source:
        return "Rayman2Fix could not identify the installation source.\n\n"
               "Make sure the original GOG offline setup EXE and all its matching BIN files "
               "are readable and in the same folder as Rayman2Fix.exe.";
    case AutomaticFailure::verification:
        return "Rayman2Fix could not verify the installed game.\n\n"
               "Do not delete your existing installation or saves. Try a fresh installation "
               "in a separate folder using the original GOG offline installer.";
    case AutomaticFailure::gog_installation:
        return "Rayman2Fix could not install the GOG edition.\n\n"
               "Make sure the setup EXE and all matching BIN files are intact, the destination "
               "folder is writable and there is enough free disk space. Then try again.\n\n"
               "If the problem persists, open an issue at github.com/legluondunet/Rayman2Fix.";
    case AutomaticFailure::startup:
    case AutomaticFailure::installation:
        return "Rayman2Fix could not prepare the installation.\n\n"
               "Check that the destination folder is writable and has enough free disk space. "
               "If the problem persists, open an issue at github.com/legluondunet/Rayman2Fix.";
    case AutomaticFailure::none:
        return nullptr;
    }
    return nullptr;
}

// Default launch path: verify existing assets, or discover original media.
// Never start an unverified retail executable or an inert bootstrap runtime.
// A reported failure describes the installer, not the game's exit code.
int run_automatic(Startup& startup, bool install_only = false,
                  AutomaticFailure* failure = nullptr,
                  InstallEditionPolicy policy = InstallEditionPolicy::gog_only);

// Explicit diagnostic verification of previously installed assets.
int verify_installation(Startup& startup,
                        InstallEditionPolicy policy = InstallEditionPolicy::gog_only);
}
