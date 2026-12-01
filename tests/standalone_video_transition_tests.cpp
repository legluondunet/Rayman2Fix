#include "rayman2fix/standalone_video_transition.hpp"
#include <array>
#include <initializer_list>
#include <cstdlib>
#include <cstdint>
using namespace r2fix;
void require(bool value) {if(!value)std::abort();}
int main() {
    static_assert(kStandalonePreparationNewNodes==876u,
                  "VIDEO source branch should shrink to 876 nodes");
    std::array<NativeMenuScriptNode,kStandalonePreparationOriginalNodes> a{};
    for(auto& n:a)n={0u,0u,3u,12u};
    a[0]={0u,0u,1u,0u};
    a[1]={45u,0u,2u,1u};
    a[4]={0u,0u,2u,5u};
    a[7]={4u,0u,3u,1u};
    a[8]={17u,0u,4u,11u};
    a[9]={0u,0u,4u,12u};
    a[10]={8u,0u,2u,0u};
    a[518]={70u,0u,3u,4u};
    a[519]={0x07956E18u,0u,4u,28u};
    a[520]={69u,0u,3u,4u};
    a[521]={0x07921948u,0u,4u,28u};
    a[522]={0u,0u,2u,0u};
    a[523]={4u,0u,3u,1u};
    a[524]={17u,0u,4u,11u};
    a[525]={1u,0u,4u,12u};
    a.back()={0u,0u,0u,8u};
    const auto old=a;
    const auto hash=standalone_script_shape_hash(a.data(),unsigned(a.size()));
    require(hash!=0);
    require(standalone_skip_legacy_video_open(a.data(),unsigned(a.size()),
        hash));
    for(unsigned n=0;n<11u;++n) {
        require(a[n].parameter==old[n].parameter);
        require(a[n].type==old[n].type);
        require(a[n].indent==old[n].indent);
    }
    // Node 10 is the preserved VIDEO conditional delimiter. All
    // relocated instruction comparisons therefore start at node 11.
    for(unsigned n=kStandaloneVideoBranchBody;
        n<kStandalonePreparationNewNodes;++n) {
        const auto& before=old[n+518u-11u];
        require(a[n].parameter==before.parameter);
        require(a[n].type==before.type);
        require(a[n].indent==before.indent);
    }
    // The conditional VIDEO branch must still have its original
    // body delimiter. Without this, Video fails to open and choosing
    // Son/Contrôles/Langue can instead open the new page.
    require(a[10].parameter==8u && a[10].indent==2u &&
            a[10].type==0u);
    require(a[11].parameter==70u && a[11].indent==3u);
    require(a[13].parameter==69u && a[13].indent==3u);
    require(a[15].parameter==0u && a[15].indent==2u &&
            a[15].type==0u);
    require(a[kStandalonePreparationNewNodes-1u].type==8u);
    require(!standalone_skip_legacy_video_open(a.data(),1383u,
        hash)); // not valid twice
    for(unsigned changed : {7u,518u,520u,521u,522u}) {
        auto corrupt=old;
        corrupt[changed].parameter^=1u;
        require(!standalone_skip_legacy_video_open(corrupt.data(),
            unsigned(corrupt.size()),hash));
        require(corrupt[518].parameter==
                (changed==518u?71u:70u)); // no half-patch
    }
    require(!standalone_skip_legacy_video_open(nullptr,1383u,
        hash));
    auto unchanged=old;
    require(!standalone_skip_legacy_video_open(unchanged.data(),100u,
        hash));
    // Independently verify the CONTROL branch before VIDEO compaction.
    auto control=old;
    const auto set=[&](unsigned i,unsigned p,unsigned d,unsigned t) {
        control[i]={p,0u,static_cast<std::uint8_t>(d),static_cast<std::uint8_t>(t)};
    };
    set(838,0,2,0);set(839,4,3,1);set(840,17,4,11);
    set(841,2,4,12);set(842,8,2,0);
    set(860,11,3,2);set(861,26,4,2);set(862,11,5,11);
    set(863,0,5,12);set(864,373,4,27);
    set(880,11,3,2);set(881,26,4,2);set(882,13,5,11);
    set(883,0,5,12);set(884,150,4,12);
    // Native calibration body stays untouched.
    set(885,11,3,2);set(886,26,4,2);set(887,13,5,11);
    set(888,1,5,12);set(889,500,4,12);
    for(unsigned row=0;row<2;++row) {
        const unsigned at=900u+5u*row;
        set(at,11,3,2);set(at+1,26,4,2);set(at+2,16,5,11);
        set(at+3,row,5,12);set(at+4,row?500u:150u,4,12);
    }
    const unsigned vars[]{17u,19u,20u};
    for(unsigned k=0;k<3;++k) {
        const unsigned at=923u+3u*k;
        set(at,11,3,2);set(at+1,vars[k],4,11);set(at+2,1,4,12);
    }
    set(937,11,3,2);set(938,54,4,11);set(939,26,4,2);
    set(940,16,5,11);set(941,17,5,11);
    constexpr unsigned normal21=0x07921A08u,reflex0=0x07956E18u;
    set(1059,71,3,4);set(1060,normal21,4,28);set(1061,reflex0,4,28);
    const auto pristine=control;
    const auto shape=standalone_script_shape_hash(control.data(),1383u);
    require(standalone_control_cursor_to_heading(control.data(),1383u,normal21,reflex0,shape));
    for(unsigned i=0;i<control.size();++i) {
        const bool changed=i==884u||i==904u||i==909u;
        require(control[i].parameter==(changed?200u:pristine[i].parameter));
        require(control[i].type==pristine[i].type && control[i].indent==pristine[i].indent &&
                control[i].padding==pristine[i].padding);
    }
    require(standalone_skip_legacy_video_open(control.data(),1383u,shape));
    require(control[909u-518u+11u].parameter==200u);
    require(control[904u-518u+11u].parameter==200u);
    require(control[884u-518u+11u].parameter==200u);
    require(control[889u-518u+11u].parameter==500u);
    require(control[925u-518u+11u].parameter==1u);
    for(unsigned index:{841u,864u,882u,883u,884u,902u,904u,907u,908u,909u,925u,940u,1060u,1061u}) {
        auto wrong=pristine;
        wrong[index].parameter^=1u;
        const auto before=wrong;
        require(!standalone_control_cursor_to_heading(wrong.data(),1383u,normal21,reflex0,shape));
        require(std::memcmp(wrong.data(),before.data(),sizeof(wrong))==0);
    }
    require(!standalone_control_cursor_to_heading(nullptr,1383u,normal21,reflex0,shape));
    return 0;
}
