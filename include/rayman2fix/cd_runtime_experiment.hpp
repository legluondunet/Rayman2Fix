#pragma once

#include "rayman2fix/gog_hook_diagnostics.hpp"
#include "rayman2fix/sha256.hpp"

#include <cstdlib>
#include <filesystem>
#include <string_view>

namespace r2fix::cd_experiment {
// Deliberately separate from the public CD/GOG approval policy. This is the
// owner-generated, CD-required WoW64 compatibility sample, not the GOG EXE.
inline constexpr std::uint64_t bytes = 676352;
inline constexpr const char* sha256 =
    "f32133d9add18b37adf47ce4b3e475b641b697e2b7db77cfe7b47063da468703";
inline constexpr const char* original_sha256 =
    "7927a106ac4f2244e304e57c196170f6cfb311af87ddf59eb6e6c48b9bb0d5e3";
inline constexpr const char* supplied_name = "Rayman2-PE32-test.exe";

inline bool requested_value(const char* value) {
    return value && std::string_view(value) == "1";
}
inline bool requested() {
    return requested_value(std::getenv("RAYMAN2FIX_EXPERIMENTAL_CD"));
}
inline bool matches_candidate(const std::filesystem::path& file) {
    return std::filesystem::is_regular_file(file) &&
           !std::filesystem::is_symlink(file) &&
           std::filesystem::file_size(file) == bytes &&
           sha256_file(file) == sha256;
}
inline bool static_layout(const gog::PeDiagnostic& pe) {
    if (pe.timestamp() != 0x3807B68Bu || pe.image_size() != 0x117000u ||
        pe.image_base() != 0x400000u || pe.entry_rva() != 0x5FCC0u ||
        pe.section_count() != 3) return false;
    for (const auto& site : gog::diagnostic_signatures())
        if (pe.check(site) != "match") return false;
    for (const auto& slot : gog::diagnostic_slots())
        if (pe.check(slot, false) != "match") return false;
    return true;
}
inline bool preflight(const std::filesystem::path& file) {
    return matches_candidate(file) && static_layout(gog::read_pe_diagnostic(file));
}
} // namespace r2fix::cd_experiment
