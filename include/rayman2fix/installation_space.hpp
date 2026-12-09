#pragma once
#include <cstdint>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <string>

namespace r2fix {
// Advisory preflight: reserve payload copies, known extra files and a
// staging margin. Filesystem allocation overhead and concurrent writes
// can still cause extraction to fail; normal error handling remains needed.
inline std::uintmax_t installation_space_required(
    std::uintmax_t payload, unsigned copies, std::uintmax_t extra = 0) {
    constexpr std::uintmax_t margin = 32ull * 1024 * 1024;
    constexpr auto max = (std::numeric_limits<std::uintmax_t>::max)();
    if (!copies || extra > max - margin ||
        payload > (max - margin - extra) / copies)
        throw std::runtime_error("installation space estimate exceeds supported range");
    return payload * copies + extra + margin;
}

inline std::string installation_space_report(
    const char* phase, std::uintmax_t required, std::uintmax_t available) {
    return std::string(phase) + ": required_bytes=" + std::to_string(required) +
        " available_bytes=" + std::to_string(available);
}

inline void require_installation_space(
    const char* phase, std::uintmax_t required, std::uintmax_t available) {
    if (available == (std::numeric_limits<std::uintmax_t>::max)())
        throw std::runtime_error(std::string(phase) + ": cannot determine available disk space");
    if (available < required)
        throw std::runtime_error("Insufficient disk space. " +
            installation_space_report(phase, required, available) +
            ". Free additional space and retry. Original installation media are unchanged.");
}
} // namespace r2fix
