#include "rayman2fix/launcher_console_policy.hpp"

#include <iostream>

using r2fix::should_hide_launcher_console;

static_assert(should_hide_launcher_console(true, false, false, true, 1, true, true),
              "ordinary graphical launch with a private console may hide it");
static_assert(!should_hide_launcher_console(false, false, false, true, 1, true, true),
              "explicit CLI commands keep the console");
static_assert(!should_hide_launcher_console(true, true, false, true, 1, true, true),
              "verbose diagnostics keep the console");
static_assert(!should_hide_launcher_console(true, false, true, true, 1, true, true),
              "unattended automation keeps its console");
static_assert(!should_hide_launcher_console(true, false, false, false, 1, true, true),
              "no console window to hide");
static_assert(!should_hide_launcher_console(true, false, false, true, 2, false, true),
              "shared terminal must not be hidden");
static_assert(!should_hide_launcher_console(true, false, false, true, 0, false, true),
              "failed process enumeration must not hide a console");
static_assert(!should_hide_launcher_console(true, false, false, true, 1, false, true),
              "unknown console ownership must not hide it");
static_assert(!should_hide_launcher_console(true, false, false, true, 1, true, false),
              "stdio redirection or unknown handles must not hide a console");

int main() {
    std::cout << "Launcher console visibility policy: OK\n";
    return 0;
}
