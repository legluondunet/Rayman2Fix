#include "rayman2fix/pause_video_patch_policy.hpp"
#include <vector>
#include <cstdlib>
using namespace r2fix;
static void check(bool ok) {if(!ok)std::abort();}
static void run(unsigned k) {
    auto p=kPauseVideoPlans[k];
    std::vector<NativeMenuScriptNode> x(p.count);
    for(auto& n:x)n={0u,0u,2u,12u};
    x.back()={0u,0u,0u,8u};
    if(p.behavior==9u && p.script==1u) {
        x[141]={11u,0u,2u,2u};
        x[142]={17u,0u,3u,11u};
        x[143]={3u,0u,3u,12u};
        x[144]={11u,0u,2u,2u};
        x[145]={16u,0u,3u,11u};
        x[146]={0u,0u,3u,12u};
        for(unsigned k=0u;k<2u;++k) {
            const unsigned i=157u+k*12u;
            x[i]={503u,0u,2u,4u};
            x[i+1u]={k?120u:50u,0u,3u,12u};
            x[i+2u]={0u,0u,3u,16u};
            x[i+6u]={0u,0u,3u,16u};
            for(unsigned j:{3u,4u,5u,7u,8u,9u})
                x[i+j]={0u,0u,4u,13u};
            if(k==1u)x[i+5u]={41u,0u,4u,11u}; // original Fix.sna V41
            x[i+10u]={0x2175e80u+4u*k,0u,3u,32u};
            x[i+11u]={3u,0u,3u,12u};
        }
    } else if(p.behavior==9u && p.script==2u) {
        x[0]={0u,0u,1u,0u};
        x[1]={45u,0u,2u,1u};
        for(unsigned i:{40u,50u,60u})x[i]={356u,0u,3u,4u};
        x[71]={379u,0u,3u,27u};
        x[101]={371u,0u,3u,27u};
        x[422]={261u,0u,3u,3u};
    } else if(p.behavior==9u && p.script==3u) {
        x[0]={0u,0u,1u,0u};
        x[1]={4u,0u,2u,1u};
        x[2]={16u,0u,3u,11u};
        x[3]={5u,0u,3u,12u};
        x[29]={71u,0u,2u,4u};
    } else if(p.behavior==9u && p.script==4u) {
        x[0]={3u,0u,1u,0u};
        x[3]={503u,0u,2u,4u};
        x[15]={503u,0u,2u,4u};
        x[27]={11u,0u,2u,2u};
        x[34]={379u,0u,3u,27u};
    } else {
        x[0]={0u,0u,1u,0u};
        x[1]={45u,0u,2u,1u};
        x[6]={356u,0u,2u,4u};
    }
    p.shape=native_video_script_shape_hash(x.data(),p.count);
    auto changed=x;
    check(rewrite_pause_video_script(changed.data(),p));
    if(p.behavior==9u && p.script==1u) {
        // Preserve V17=3 and V16=0, whose original values control
        // return to parent Options. Only remove two complete SetAGO
        // subtrees and compact the remainder of the script.
        check(changed[143].parameter==3u && changed[146].parameter==0u);
        for(unsigned i=0;i<157u;++i)
            check(changed[i].parameter==x[i].parameter &&
                  changed[i].type==x[i].type);
        for(unsigned i=157u;i<280u;++i)
            check(changed[i].parameter==x[i+24u].parameter &&
                  changed[i].type==x[i+24u].type);
        check(changed[279].type==8u && changed[279].indent==0u);
        for(unsigned i=280u;i<changed.size();++i)
            check(changed[i].type==8u && changed[i].indent==0u);
    } else {
        const unsigned stop=p.behavior==9u && p.script==4u?27u:0u;
        check(changed[stop].type==8u && changed[stop].indent==0u);
        if(stop==27u)for(unsigned i=0;i<27u;++i)
            check(changed[i].parameter==x[i].parameter &&
                  changed[i].type==x[i].type);
    }
    auto bad=x;
    bad[0].padding=1u;
    check(!rewrite_pause_video_script(bad.data(),p));
    check(!rewrite_pause_video_script(nullptr,p));
    bad=x;p.shape^=1u;
    check(!rewrite_pause_video_script(bad.data(),p));
}
static void run_control(unsigned k) {
    auto p=kPauseVideoPlans[k];
    const bool entry=p.behavior==6u;
    const unsigned d=entry?3u:2u;
    const unsigned title=entry?844u:119u,label=entry?824u:99u,
        cursor=entry?864u:139u,selection=entry?883u:158u,
        target=entry?891u:166u,transfer=entry?999u:274u;
    constexpr unsigned normal17=0x22a3034u,reflex2=0x22c26a8u;
    std::vector<NativeMenuScriptNode> x(p.count,{0u,0u,2u,12u});
    const auto set=[&](unsigned i,unsigned v,unsigned depth,unsigned t) {
        x[i]={v,0u,static_cast<std::uint8_t>(depth),static_cast<std::uint8_t>(t)};
    };
    const auto array=[&](unsigned i,unsigned var,unsigned row,unsigned value,unsigned t=12u) {
        set(i-4,11,d,2);set(i-3,26,d+1,2);set(i-2,var,d+2,11);
        set(i-1,row,d+2,12);set(i,value,d+1,t);
    };
    if(entry){set(798,0,2,0);set(799,4,3,1);set(800,16,4,11);
        set(801,2,4,12);set(802,8,2,0);}
    array(label,9,0,373,27);array(title,11,0,150);
    array(title+5,11,1,500);
    array(cursor,14,0,150);array(cursor+5,14,1,500);
    set(selection-3,11,d,2);set(selection-2,17,d+1,11);set(selection-1,2,d+1,12);
    set(selection,11,d,2);set(selection+1,16,d+1,11);set(selection+2,1,d+1,12);
    set(target,11,d,2);set(target+1,47,d+1,11);set(target+2,26,d+1,2);
    set(target+3,14,d+2,11);set(target+4,16,d+2,11);
    set(transfer,71,d,4);set(transfer+1,normal17,d+1,28);set(transfer+2,reflex2,d+1,28);
    set(p.count-1,0,0,8);
    p.shape=pause_script_shape(x.data(),p);
    check(p.shape!=0);
    auto changed=x;
    check(rewrite_pause_control_heading(changed.data(),p,normal17,reflex2));
    for(unsigned i=0;i<p.count;++i) {
        auto expected=x[i];
        if(i==title||i==cursor||i==cursor+5)expected.parameter=200;
        check(changed[i].parameter==expected.parameter &&
              changed[i].padding==expected.padding && changed[i].indent==expected.indent &&
              changed[i].type==expected.type);
    }
    for(unsigned i:{label,title,cursor,cursor+5,selection+2,target+3,transfer+1,transfer+2}) {
        auto bad=x;bad[i].parameter^=1u;
        const auto before=bad;
        check(!rewrite_pause_control_heading(bad.data(),p,normal17,reflex2));
        for(unsigned j=0;j<p.count;++j)check(bad[j].parameter==before[j].parameter);
    }
    check(!rewrite_pause_control_heading(nullptr,p,normal17,reflex2));
    check(!rewrite_pause_control_heading(x.data(),p,normal17+12,reflex2));
}
int main() {
    for(unsigned k=0u;k<5u;++k)run(k); // preserve native V16 and ESC
    for(unsigned k=5u;k<kPauseVideoPlanCount;++k)run_control(k);
    return 0;
}
