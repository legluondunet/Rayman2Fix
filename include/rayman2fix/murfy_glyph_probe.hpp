#pragma once
#include <cstdint>
#include <string_view>

namespace r2fix {
// One existing tutorial, exact original byte fingerprints from the five
// owner-provided retail localization tables. No original text is embedded.
inline constexpr unsigned kMurfyProbeHandle = 514u;
// Six short, independently selected pages. Page 1 was visually validated
// on Wine. Page 6 is an opt-in artwork proof; pages 2-5 are retained for research.
inline constexpr const char* kMurfyProbePages[]{
    "/o400:GLYPH TEST 1/L:p: /o800:p/o400:  L: /o800:L/o400:/L:A: /o800:A/o400:  B: /o800:B/o400:",
    "/o400:GLYPH TEST 2/L:R: /o800:R/o400:  Z: /o800:Z/o400:/L:S: /o800:S/o400:  j: /o800:j/o400:",
    "/o400:GLYPH TEST 3/L:q: /o800:q/o400:  r: /o800:r/o400:/L:s: /o800:s/o400:  t: /o800:t/o400:",
    "/o400:GLYPH TEST 4/L:u: /o800:u/o400:  v: /o800:v/o400:/L:w: /o800:w/o400:  x: /o800:x/o400:",
    "/o400:GLYPH TEST 5/L:C: /o800:C/o400:  D: /o800:D/o400:/L:y: /o800:y/o400:  z: /o800:z/o400:",
    "/o400:PS GLYPH TEST/L:A: /o800:A/o400:  B: /o800:B/o400:/L:L: /o800:L/o400:  j: /o800:j/o400:"
};
inline constexpr const char* kMurfyProbeCandidates[]{
    "pLAB", "RZSj", "qrst", "uvwx", "CDyz", "ABLj"
};
constexpr unsigned murfy_probe_page_number(char value) noexcept {
    return value>='1' && value<='6' ? unsigned(value-'0') : 0u;
}
// Mode 8 is the normal-launch release candidate. An explicit 0 or invalid
// value disables adaptation; pages 1..7 remain opt-in research only.
constexpr unsigned murfy_session_mode(bool present,unsigned length,wchar_t first) noexcept {
    if(!present)return 8u;
    return length==1u && first>=L'1' && first<=L'7' ? unsigned(first-L'0') : 0u;
}
constexpr bool murfy_real_tutorial(unsigned mode) noexcept {return mode==7u || mode==8u;}
constexpr bool murfy_device_selection(unsigned mode) noexcept {return mode==6u || murfy_real_tutorial(mode);}
constexpr const char* murfy_probe_text(unsigned page) noexcept {
    return page>=1u && page<=6u ? kMurfyProbePages[page-1u] : nullptr;
}
inline constexpr unsigned kMurfyProbeBufferSize=116u;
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
