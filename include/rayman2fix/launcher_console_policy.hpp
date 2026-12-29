#pragma once

namespace r2fix {

// A console-subsystem executable can get a new console from Explorer/Wine
// on a graphical launch. An existing terminal or redirected stream belongs
// to the caller, not to the launcher. Fail closed if ownership is uncertain.
constexpr bool should_hide_launcher_console(bool automatic,
    bool verbose, bool unattended, bool has_window,
    unsigned attached_processes, bool only_process_is_self,
    bool all_stdio_is_console) {
    return automatic && !verbose && !unattended && has_window &&
           attached_processes == 1 && only_process_is_self && all_stdio_is_console;
}

} // namespace r2fix
