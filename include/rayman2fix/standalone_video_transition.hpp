#pragma once
// Source-owned replacement for the approved Rayman 2 MENU normal-3,
// script-2 VIDEO opening path. Does not edit original SNA/RTB resources.
#include "rayman2fix/native_graphics_static_text_policy.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace r2fix {
constexpr unsigned kStandalonePreparationOriginalNodes=1383u;
constexpr unsigned kStandaloneVideoBranchBody=11u;
constexpr unsigned kStandaloneVideoBranchTransfer=518u;
constexpr unsigned kStandalonePreparationNewNodes=
    kStandaloneVideoBranchBody+
    kStandalonePreparationOriginalNodes-kStandaloneVideoBranchTransfer;
constexpr std::uint64_t kStandaloneNormal3Script2Shape=
    0xa73cf7f2ab1a2b17ULL;

// Hash of the original, relocated PC MENU script-node *shape*.
// Pointers and scalar arguments are separately checked at known nodes.
// All 1,383 nodes must be present; no partial script is accepted.
inline std::uint64_t standalone_script_shape_hash(
    const NativeMenuScriptNode* nodes,unsigned count) noexcept {
    if(!nodes || count!=kStandalonePreparationOriginalNodes)return 0u;
    std::uint64_t hash=14695981039346656037ULL;
    for(unsigned i=0;i<count;++i) {
        const auto& n=nodes[i];
        const std::uint32_t fields[3]{n.padding,n.indent,n.type};
        const unsigned lengths[3]{2u,1u,1u};
        for(unsigned j=0;j<3;++j)
            for(unsigned k=0;k<lengths[j];++k) {
                hash^=(fields[j]>>(8u*k))&255u;
                hash*=1099511628211ULL;
            }
    }
    return hash;
}
// Restore the native CONTROL cursor destination to its heading row.
// The verified CONTROL entry branch (V17==2) keeps an inert selectable
// row 1 for the original calibration page. It initializes V16[0]=150
// (heading) and V16[1]=500 (old calibration body); then assigns V54
// from V16[V17] with V17=V19=V20=1. Reflex0 uses V15/V16 when
// calculating native navigation targets. Align the heading and both
// cursor destinations with VIDEO's original V13[0]=200 (normal5/script1
// node65), preserving native animation and the relative title/actor layout.
// No changes to selection, actor transforms or per-frame interpolation.
// Called on the authenticated private original clone BEFORE compaction.
constexpr unsigned kControlHeadingLiteral=884u;
constexpr unsigned kControlCursorHeadingLiteral=904u;
constexpr unsigned kControlCursorTargetLiteral=909u;
constexpr unsigned kVideoNativeHeadingY=200u;
inline bool standalone_control_cursor_to_heading(
    NativeMenuScriptNode* nodes,unsigned count,
    std::uintptr_t normal21,std::uintptr_t reflex0,
    std::uint64_t approved_shape=kStandaloneNormal3Script2Shape) noexcept {
    if(!nodes || count!=kStandalonePreparationOriginalNodes ||
       standalone_script_shape_hash(nodes,count)!=approved_shape ||
       normal21<0x10000u || normal21>0xFFFFFFFFu ||
       reflex0<0x10000u || reflex0>0xFFFFFFFFu)return false;
    const auto match=[&](unsigned i,unsigned value,unsigned depth,unsigned type) {
        const auto& n=nodes[i];
        return n.parameter==value && n.padding==0u &&
               n.indent==depth && n.type==type;
    };
    if(!match(838,0,2,0)||!match(839,4,3,1)||
       !match(840,17,4,11)||!match(841,2,4,12)||!match(842,8,2,0))
        return false;
    // Authenticate the CONTROL text handle and native heading assignment.
    if(!match(860,11,3,2)||!match(861,26,4,2)||
       !match(862,11,5,11)||!match(863,0,5,12)||
       !match(864,373,4,27)||
       !match(880,11,3,2)||!match(881,26,4,2)||
       !match(882,13,5,11)||!match(883,0,5,12)||
       !match(kControlHeadingLiteral,150,4,12))return false;
    // Two exact array assignment ASTs, including index and native literal.
    for(unsigned row=0;row<2;++row) {
        const unsigned at=900u+5u*row;
        if(!match(at,11,3,2)||!match(at+1,26,4,2)||
           !match(at+2,16,5,11)||!match(at+3,row,5,12)||
           !match(at+4,row?500u:150u,4,12))return false;
    }
    for(unsigned k=0;k<3;++k) {
        const unsigned at=923u+3u*k;
        const unsigned variables[]{17u,19u,20u};
        if(!match(at,11,3,2)||!match(at+1,variables[k],4,11)||
           !match(at+2,1,4,12))return false;
    }
    if(!match(937,11,3,2)||!match(938,54,4,11)||
       !match(939,26,4,2)||!match(940,16,5,11)||!match(941,17,5,11)||
       !match(1059,71,3,4)||
       !match(1060,static_cast<unsigned>(normal21),4,28)||
       !match(1061,static_cast<unsigned>(reflex0),4,28)||
       !match(count-1,0,0,8))return false;
    nodes[kControlHeadingLiteral].parameter=kVideoNativeHeadingY;
    nodes[kControlCursorHeadingLiteral].parameter=kVideoNativeHeadingY;
    nodes[kControlCursorTargetLiteral].parameter=kVideoNativeHeadingY;
    return true;
}
// Normal-3 script-2 contains a VIDEO branch (V17 == 0) whose first
// 508 nodes instantiate obsolete VIDEO choices and font animations.
// The *last* two native menu calls in the same branch (nodes 518-521)
// transition to the verified normal-5 behavior. Branches for SOUND,
// CONTROLS and LANGUAGE follow at original node 522 and are retained
// by this compaction. The separate CONTROL cursor target helper above
// may have changed its three validated heading/cursor scalars in the private copy.
// Critically PRESERVE node 10 (native type=0, value=8, indent=2):
// it is the conditional body delimiter for the V17==0 VIDEO branch.
// The previous experimental version overwrote this node and turned the
// branch into a malformed structure. As the maintainer's live log
// showed, VIDEO V17=0 then remained in normal-3 while choosing other
// entries V17=1..3 could incorrectly reach normal-5.
// Keep the predicate AND its body delimiter intact, and relocate only
// the two existing native transfer calls (518..521) to nodes 11..14.
// Preserve subsequent branches from original node 522 onward, including
// the independently validated CONTROL heading changes. The END moves to node 875. The interpreter uses END to
// delimit the script. None of the original bytes
// or game assets are written to disk.
inline bool standalone_skip_legacy_video_open(
    NativeMenuScriptNode* nodes,unsigned count,
    std::uint64_t approved_shape=kStandaloneNormal3Script2Shape) noexcept {
    if(!nodes || count!=kStandalonePreparationOriginalNodes ||
       standalone_script_shape_hash(nodes,count)!=approved_shape)
        return false;
    const auto matches=[&](unsigned i,std::uint8_t type,
                           std::uint8_t depth,std::uint32_t value) {
        const auto& n=nodes[i];
        return n.type==type && n.indent==depth &&
               n.padding==0u && n.parameter==value;
    };
    if(!matches(0,0u,1u,0u) ||
       !matches(1,1u,2u,45u) ||
       !matches(4,5u,2u,0u) ||
       !matches(7,1u,3u,4u) ||
       !matches(8,11u,4u,17u) ||
       !matches(9,12u,4u,0u) ||
       !matches(10,0u,2u,8u) ||
       !matches(518,4u,3u,70u) ||
       nodes[519].type!=28u || nodes[519].indent!=4u ||
       nodes[519].padding!=0u ||
       nodes[519].parameter<0x10000u ||
       !matches(520,4u,3u,69u) ||
       nodes[521].type!=28u || nodes[521].indent!=4u ||
       nodes[521].padding!=0u || nodes[521].parameter<0x10000u ||
       // Original scene nodes 519/521 both refer into module 13/1.
       // Check their relocation-INVARIANT relative offset, without
       // guessing runtime AIModel table layout or absolute pointers.
       nodes[519].parameter-nodes[521].parameter!=0x354D0u ||
       !matches(522,0u,2u,0u) ||
       !matches(count-1u,8u,0u,0u))
        return false;
    // All verification is completed before this single private write.
    // Node 10 is the VIDEO branch delimiter and is NOT overwritten.
    std::memmove(nodes+kStandaloneVideoBranchBody,
                 nodes+kStandaloneVideoBranchTransfer,
                 (count-kStandaloneVideoBranchTransfer)*
                    sizeof(NativeMenuScriptNode));
    return nodes[kStandalonePreparationNewNodes-1u].type==8u;
}
} // namespace r2fix
