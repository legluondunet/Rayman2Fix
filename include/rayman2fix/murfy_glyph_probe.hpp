#pragma once
#include <cstdint>
#include <string_view>

namespace r2fix {
// One existing tutorial, exact original byte fingerprints from the five
// owner-provided retail localization tables. No original text is embedded.
inline constexpr unsigned kMurfyProbeHandle = 514u;
inline constexpr char kMurfyProbeText[] =
    "/o400:GLYPH TEST/L:p: /o800:p/o400:  L: /o800:L/o400:"
    "/L:A: /o800:A/o400:  B: /o800:B/o400:";
constexpr std::uint64_t murfy_probe_hash(std::string_view text) noexcept {
    std::uint64_t h=14695981039346656037ULL;
    for(char ch:text) {
        h^=static_cast<unsigned char>(ch);
        h*=1099511628211ULL;
    }
    return h;
}
constexpr bool murfy_probe_original_fingerprint(
    unsigned handle,std::size_t len,std::uint64_t hash) noexcept {
    if(handle!=kMurfyProbeHandle)return false;
    return (len==120u && hash==0x66c730c92f0cef55ULL) ||
           (len==121u && hash==0x03022fcc489cd251ULL) ||
           (len==116u && hash==0x06353a8f3aebed8dULL) ||
           (len==123u && hash==0x8331288f90f7c24aULL) ||
           (len==125u && hash==0x3dc4accd97388394ULL);
}
constexpr bool murfy_probe_original(std::string_view text) noexcept {
    return murfy_probe_original_fingerprint(kMurfyProbeHandle,
        text.size(),murfy_probe_hash(text));
}
} // namespace r2fix
