#pragma once

#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <utility>

namespace r2fix {

class Startup {
public:
    // The working tree is always relative to the *launcher executable*, never
    // a random shell working directory or the disc-image location.
    explicit Startup(const std::filesystem::path& executable);
    static std::filesystem::path executable_path(const std::filesystem::path& argv0);
    const std::filesystem::path& root() const noexcept { return root_; }
    const std::filesystem::path& game_dir() const noexcept { return game_dir_; }
    const std::filesystem::path& ini_path() const noexcept { return ini_path_; }
    const std::filesystem::path& log_path() const noexcept { return log_path_; }
    const std::filesystem::path& runtime_log_path() const noexcept { return runtime_log_path_; }

    // A direct unchecked launch must not deploy/repair DLLs or create config files.
    void initialize(bool provision_files = true);
    void set_verbose(bool enabled) noexcept { verbose_ = enabled; }
    bool verbose() const noexcept { return verbose_; }
    void set_install_console(std::function<void(bool)> toggle) {
        install_console_ = std::move(toggle);
    }
    void show_install_console(bool visible) const {
        if (install_console_) install_console_(visible);
    }
    void set_direct_level(const std::string& value) { direct_level_=value; }
    const std::string& direct_level() const noexcept { return direct_level_; }
    void log(const std::string& line);
    // Keep a copy of the launcher's system summary for the next game log.
    void log_system_info(const std::string& line);
    // Reset the dedicated DLL/game log just before an approved game launch.
    void prepare_runtime_log();
    bool has_runtime_dll() const;
    bool logging_enabled() const noexcept { return logging_enabled_; }
private:
    std::filesystem::path root_, game_dir_, ini_path_, log_path_, runtime_log_path_;
    std::ofstream log_stream_;
    std::function<void(bool)> install_console_;
    std::string runtime_system_info_;
    std::string direct_level_;
    bool logging_enabled_ = true;
    bool verbose_ = false;
};

void log_system_inventory(Startup& startup);

} // namespace r2fix
