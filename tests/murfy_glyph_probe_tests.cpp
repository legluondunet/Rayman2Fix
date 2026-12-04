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
static_assert(!murfy_probe_original(murfy_probe_text(1)));
static_assert(murfy_probe_page_number('1')==1u);
static_assert(murfy_probe_page_number('5')==5u);
static_assert(murfy_probe_page_number('0')==0u);
static_assert(murfy_probe_page_number('6')==6u);
static_assert(murfy_probe_page_number('x')==0u);
static_assert(murfy_probe_text(0)==nullptr);
static_assert(murfy_probe_text(7)==nullptr);
int main() {
    for(unsigned page=1;page<=6;++page) {
        const std::string_view probe(murfy_probe_text(page));
        if(probe.size()>=kMurfyProbeBufferSize ||
           murfy_probe_original(probe))return 1;
        const std::string_view glyphs(kMurfyProbeCandidates[page-1]);
        if(glyphs.size()!=4)return 2;
        for(char glyph:glyphs) {
            char token[]{'/','o','8','0','0',':',glyph,'/','o','4','0','0',':',0};
            const auto first=probe.find(token);
            if(first==std::string_view::npos ||
               probe.find(token,first+1)!=std::string_view::npos)return 3;
        }
    }
    return 0;
}
