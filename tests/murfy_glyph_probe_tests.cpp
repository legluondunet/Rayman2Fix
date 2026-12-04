#include "rayman2fix/murfy_glyph_probe.hpp"
#include <string_view>
using namespace r2fix;
static_assert(murfy_probe_hash("hello")==0xa430d84680aabd0bULL);
static_assert(murfy_probe_original_fingerprint(514,120,0x66c730c92f0cef55ULL));
static_assert(murfy_probe_original_fingerprint(514,121,0x03022fcc489cd251ULL));
static_assert(murfy_probe_original_fingerprint(514,116,0x06353a8f3aebed8dULL));
static_assert(murfy_probe_original_fingerprint(514,123,0x8331288f90f7c24aULL));
static_assert(murfy_probe_original_fingerprint(514,125,0x3dc4accd97388394ULL));
static_assert(!murfy_probe_original_fingerprint(513,120,0x66c730c92f0cef55ULL));
static_assert(!murfy_probe_original_fingerprint(514,121,0x66c730c92f0cef55ULL));
static_assert(!murfy_probe_original_fingerprint(514,120,0));
static_assert(!murfy_probe_original(""));
static_assert(!murfy_probe_original(kMurfyProbeText));
static_assert(std::string_view(kMurfyProbeText).size()<116);
int main() {
    const std::string_view probe(kMurfyProbeText);
    for(const auto glyph:{'p','L','A','B'}) {
        char token[]{'/','o','8','0','0',':',glyph,'/','o','4','0','0',':',0};
        if(probe.find(token)==std::string_view::npos)return 1;
    }
    return 0;
}
