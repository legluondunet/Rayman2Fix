#pragma once

#include "rayman2fix/disc.hpp"

#include <chrono>
#include <filesystem>
#include <iosfwd>
#include <string>
#include <string_view>

namespace r2fix {

// Each phase has a different file set. Extraction includes installer extras,
// copying excludes them and the receipt also excludes mutable settings.
class GogInstallConsole {
public:
    explicit GogInstallConsole(std::ostream& output, bool every_file = false);
    void step(unsigned number, const char* description);
    void detail(std::string_view message);
    void plan(std::size_t files, std::uintmax_t bytes, std::uintmax_t required,
              std::uintmax_t available);
    void begin(std::size_t files, std::uintmax_t bytes);
    void restart();
    void file(std::string_view path, std::uintmax_t bytes);
    void complete();
private:
    std::ostream& out_;
    const bool every_file_;
    const std::chrono::steady_clock::time_point start_;
    std::size_t files_ = 0, total_files_ = 0;
    std::uintmax_t bytes_ = 0, total_bytes_ = 0;
    unsigned next_percent_ = 10;
};

// Human-friendly, line-oriented output suitable for PowerShell, cmd, Wine,
// redirected logs and CI (no ANSI/terminal-only control characters).
class ExtractionConsole {
public:
    explicit ExtractionConsole(std::ostream& output);
    void step(unsigned number, unsigned total, const std::string& description);
    void plan(const DiscInfo& info);
    void progress(const ExtractionProgress& progress);
    void summary(const DiscInfo& info, const ExtractionResult& result,
                 const std::filesystem::path& destination);

private:
    std::ostream& out_;
    std::chrono::steady_clock::time_point start_;
    unsigned next_percent_ = 5;
    bool began_ = false;
};

}  // namespace r2fix
