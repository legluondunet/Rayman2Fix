#pragma once
// Approved shared Fix.sna 23/6 controller: exact original VIDEO scripts.
// Runtime uses these policies ONLY in a private copy, after matching the
// complete original script shape. No copyrighted data or source is shipped.
#include <cstdint>
#include <initializer_list>
#include "rayman2fix/native_video_disable_choices.hpp"
#include "rayman2fix/video_actor_motion_policy.hpp"
namespace r2fix {
struct PauseVideoScriptPlan {
    unsigned behavior,script,count;
    std::uint64_t shape;
};
constexpr PauseVideoScriptPlan kPauseVideoPlans[7]{
    {9u,1u,304u,0x3184f1d2bf00dd9dULL},
    {9u,2u,424u,0xb6a5f08ae8ef7914ULL},
    {9u,3u,33u,0x9902892c1e0da3c5ULL},
    {9u,4u,497u,0x3f613086ca03920bULL},
    {15u,2u,45u,0x9a1d153d13735006ULL},
    // CONTROL entry from Options and return from legacy calibration.
    {6u,2u,1303u,0xd201f1c8bc668803ULL},
    {19u,0u,278u,0xe6ae9c2e2a76c639ULL}
};
constexpr unsigned kPauseVideoPlanCount=sizeof(kPauseVideoPlans)/sizeof(kPauseVideoPlans[0]);
constexpr bool pause_control_plan(const PauseVideoScriptPlan& p) noexcept {
    return (p.behavior==6u && p.script==2u && p.count==1303u) ||
           (p.behavior==19u && p.script==0u && p.count==278u);
}
constexpr unsigned pause_plan_script_count(unsigned behavior) noexcept {
    return behavior==9u?5u:behavior==19u?1u:3u;
}
// The entry script is longer than the old VIDEO hash helper's 1024-node
// bound. Only the exact authenticated CONTROL plans may use this path.
inline std::uint64_t pause_script_shape(const NativeMenuScriptNode* nodes,
                                      const PauseVideoScriptPlan& p) noexcept {
    if(!pause_control_plan(p))return native_video_script_shape_hash(nodes,p.count);
    if(!nodes)return 0;
    std::uint64_t h=14695981039346656037ULL;
    for(unsigned i=0;i<p.count;++i) {
        const auto& n=nodes[i];
        for(unsigned v:{unsigned(n.padding&255u),unsigned(n.padding>>8),
                        unsigned(n.indent),unsigned(n.type)}) {
            h^=v;h*=1099511628211ULL;
        }
    }
    return h;
}
// Fix.sna uses V11 for text Y, V14 for companion Y and V47 for the
// native interpolation target. VIDEO's verified V11[0]/V14[0] = 200.
// Change the CONTROL title and both destination rows, not its selection
// index, interpolation, glyph size, calibration body or actor matrices.
inline bool rewrite_pause_control_heading(
    NativeMenuScriptNode* copy,const PauseVideoScriptPlan& p,
    std::uintptr_t normal17,std::uintptr_t reflex2) noexcept {
    if(!copy || !pause_control_plan(p) ||
       pause_script_shape(copy,p)!=p.shape ||
       normal17<0x10000u || normal17>0xffffffffu ||
       reflex2<0x10000u || reflex2>0xffffffffu)return false;
    const bool entry=p.behavior==6u;
    const unsigned depth=entry?3u:2u;
    const unsigned title=entry?844u:119u;
    const unsigned label=entry?824u:99u;
    const unsigned cursor=entry?864u:139u;
    const unsigned selection=entry?883u:158u;
    const unsigned target=entry?891u:166u;
    const unsigned transfer=entry?999u:274u;
    const auto match=[&](unsigned i,unsigned value,unsigned d,unsigned type) {
        const auto& n=copy[i];
        return n.parameter==value && n.padding==0u && n.indent==d && n.type==type;
    };
    const auto array=[&](unsigned literal,unsigned variable,unsigned row,
                         unsigned value,unsigned type=12u) {
        return match(literal-4,11,depth,2) && match(literal-3,26,depth+1,2) &&
               match(literal-2,variable,depth+2,11) && match(literal-1,row,depth+2,12) &&
               match(literal,value,depth+1,type);
    };
    if(entry && (!match(798,0,2,0)||!match(799,4,3,1)||
       !match(800,16,4,11)||!match(801,2,4,12)||!match(802,8,2,0)))return false;
    if(!array(label,9,0,373,27)||!array(title,11,0,150)||
       !array(cursor,14,0,150)||!array(cursor+5,14,1,500)||
       !match(selection-3,11,depth,2)||!match(selection-2,17,depth+1,11)||
       !match(selection-1,2,depth+1,12)||
       !match(selection,11,depth,2)||!match(selection+1,16,depth+1,11)||
       !match(selection+2,1,depth+1,12)||
       !match(target,11,depth,2)||!match(target+1,47,depth+1,11)||
       !match(target+2,26,depth+1,2)||!match(target+3,14,depth+2,11)||
       !match(target+4,16,depth+2,11)||
       !match(transfer,71,depth,4)||
       !match(transfer+1,static_cast<unsigned>(normal17),depth+1,28)||
       !match(transfer+2,static_cast<unsigned>(reflex2),depth+1,28)||
       !match(p.count-1,0,0,8))return false;
    copy[title].parameter=200u;
    copy[cursor].parameter=200u;
    copy[cursor+5].parameter=200u;
    return true;
}
inline bool rewrite_pause_video_script(
    NativeMenuScriptNode* copy,const PauseVideoScriptPlan& p) noexcept {
    if(!copy)return false;
    if(native_video_script_shape_hash(copy,p.count)!=p.shape ||
       copy[p.count-1u].type!=8u ||
       copy[p.count-1u].indent!=0u)return false;
    if(p.behavior==9u && p.script==1u) {
        // Keep the native V16/V17 initialization and ESC/Options
        // behavior, but remove the two verified actor position/face
        // SetAGO subtrees in THIS read-only VIDEO behavior only.
        // The old per-row motion otherwise moves the pause critter
        // behind the Glide information panel when arrows are pressed.
        if(copy[141].type!=2u || copy[141].parameter!=11u ||
           copy[142].type!=11u || copy[142].parameter!=17u ||
           copy[143].type!=12u || copy[143].parameter!=3u ||
           copy[144].type!=2u || copy[144].parameter!=11u ||
           copy[145].type!=11u || copy[145].parameter!=16u ||
           copy[146].type!=12u || copy[146].parameter!=0u)
            return false;
        return remove_video_only_actor_moves(copy,p.count,157u,p.shape);
    }
    if(p.behavior==9u && p.script==2u) {
        // Owns all 3 mutable VID_SelectResolution calls and save/labels.
        if(copy[0].type!=0u || copy[0].indent!=1u ||
           copy[1].type!=1u || copy[1].parameter!=45u ||
           copy[40].type!=4u || copy[40].parameter!=356u ||
           copy[50].type!=4u || copy[50].parameter!=356u ||
           copy[60].type!=4u || copy[60].parameter!=356u ||
           copy[71].type!=27u || copy[71].parameter!=379u ||
           copy[101].type!=27u || copy[101].parameter!=371u ||
           copy[422].type!=3u || copy[422].parameter!=261u)
            return false;
        copy[0]={0u,0u,0u,8u};
        return true;
    }
    if(p.behavior==9u && p.script==3u) {
        // Brightness page has been removed from the readonly VIDEO menu.
        if(copy[0].type!=0u || copy[0].indent!=1u ||
           copy[1].type!=1u || copy[1].parameter!=4u ||
           copy[2].type!=11u || copy[2].parameter!=16u ||
           copy[3].type!=12u || copy[3].parameter!=5u ||
           copy[29].type!=4u || copy[29].parameter!=71u)
            return false;
        copy[0]={0u,0u,0u,8u};
        return true;
    }
    if(p.behavior==9u && p.script==4u) {
        // Keep two source-position SetAGO calls to preserve original
        // animated menu actor, then terminate old resolution widgets.
        if(copy[0].type!=0u || copy[0].parameter!=3u ||
           copy[3].type!=4u || copy[3].parameter!=503u ||
           copy[15].type!=4u || copy[15].parameter!=503u ||
           copy[27].type!=2u || copy[27].parameter!=11u ||
           copy[34].type!=27u || copy[34].parameter!=379u)
            return false;
        copy[27]={0u,0u,0u,8u};
        return true;
    }
    if(p.behavior==15u && p.script==2u) {
        // Another original resolution procedure in this shared model.
        if(copy[0].type!=0u || copy[0].indent!=1u ||
           copy[1].type!=1u || copy[1].parameter!=45u ||
           copy[6].type!=4u || copy[6].parameter!=356u)
            return false;
        copy[0]={0u,0u,0u,8u};
        return true;
    }
    return false;
}
} // namespace r2fix
