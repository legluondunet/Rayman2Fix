#pragma once
#include "rayman2fix/dc_rumble_private_script.hpp"

namespace r2fix {
// Independently measured from the owner's PC Nave_10. Hashes and layout
// only; no original script, name or asset data is embedded.
struct ContactRuleFingerprint {
    unsigned nodes=0;
    std::uint32_t shape=0,scalar=0,transitions=0;
};
struct ContactModelFingerprint {
    unsigned behaviours=0;
    std::array<unsigned,9> counts{};
    unsigned dsg_bytes=0,dsg_count=0;
    std::uint32_t dsg_layout=0;
    std::array<ContactRuleFingerprint,10> rules{};
};
inline constexpr unsigned remaining_contact_kinds=3;
inline constexpr std::array<ContactModelFingerprint,remaining_contact_kinds> remaining_contact_models{{
    // Climbing wall
    {6,{1,1,1,2,1,2},113,12,0x07e3fe5au,{{
        {38,0x0a290480u,0x66742a35u,0x825b99f0u},
        {18,0x0cebff29u,0xcc15cf06u,0x124fe197u},
        {85,0x019696a0u,0x4157fc89u,0x867c3d23u},
        {42,0xb0a89e81u,0x21ef2f84u,0x53c90d70u},
        {7,0x7277c336u,0x7388813fu,0x09ab9204u},
        {7,0x45f267f2u,0x45574c8du,0x811c9dc5u},
        {61,0x3e6787b7u,0xe04e0342u,0x7f2c8385u},
        {14,0xf303bb37u,0x8660cf7fu,0x811c9dc5u}
    }}},
    // Bastion
    {7,{1,1,1,1,1,2,1},40,6,0xc27195a7u,{{
        {37,0x0b8d4061u,0x322f7536u,0xf59af3b7u},
        {24,0xc924cf79u,0xa5adbe75u,0x16dc2711u},
        {35,0xc6503319u,0xf9fb2236u,0x743d8632u},
        {19,0xb5a5cf49u,0x9bdc0b61u,0xd3e50810u},
        {7,0x45f267f2u,0x45574c8du,0x811c9dc5u},
        {18,0xdaa4317fu,0x70209953u,0x31466731u},
        {16,0xb2cc06bbu,0xbd04ea7fu,0x811c9dc5u},
        {12,0x554db0a9u,0x23dc7c0cu,0xb0d1ed5au}
    }}},
    // Bridge
    {9,{1,1,0,2,1,1,2,1,1},89,17,0xe5e8fac3u,{{
        {41,0x207a5f08u,0xd3ce3ef7u,0xf59af3b7u},
        {115,0x4a844842u,0x7869287fu,0x6a849888u},
        {38,0x51d8e42du,0xc4aecc92u,0x811c9dc5u},
        {15,0x9dc93225u,0x7e22ad3eu,0x32a39640u},
        {7,0x45f267f2u,0x45574c8du,0x811c9dc5u},
        {32,0xfcb0a1d4u,0xc49219dau,0xe2f09a7fu},
        {41,0x3d28e143u,0xb03b2d61u,0xc0c67377u},
        {17,0x24d7e286u,0x91a8d8e2u,0x811c9dc5u},
        {12,0x5ca0ad7fu,0x76da27e6u,0x60a5ae49u},
        {20,0x3a6f067du,0x2293e1fbu,0xfb846840u}
    }}}
}};
constexpr std::uint32_t contact_hash_word(std::uint32_t hash,std::uint32_t word) noexcept {
    for(unsigned i=0;i<4;++i)hash=HelicopterRuleFingerprint::mix(hash,std::uint8_t(word>>(8u*i)));
    return hash;
}
constexpr bool remaining_model_shape(const ContactModelFingerprint& spec,unsigned count,
                                     const std::array<unsigned,9>& rules) noexcept {
    if(count!=spec.behaviours || count>rules.size())return false;
    for(unsigned i=0;i<rules.size();++i)if(rules[i]!=spec.counts[i])return false;
    return true;
}
constexpr bool remaining_dsg_layout(const ContactModelFingerprint& spec,unsigned bytes,
                                    unsigned count,std::uint32_t hash) noexcept {
    return bytes==spec.dsg_bytes && count==spec.dsg_count && hash==spec.dsg_layout;
}
constexpr std::uint32_t contact_transition_target(std::uint32_t value,std::uint32_t table,
                                                 unsigned count) noexcept {
    if(value<table)return 0xffffffffu;
    const auto delta=value-table;
    return delta%12u==0 && delta/12u<count?delta/12u:0xffffffffu;
}
// Include normalized internal transition targets independently of raw
// relocation pointers. External targets are only marked as external.
constexpr bool remaining_rule_matches(const ContactRuleFingerprint& spec,
        const DcPcScriptNode* nodes,unsigned count,std::uint32_t table,unsigned behaviours) noexcept {
    if(!nodes || !count || count!=spec.nodes || count>115u || !behaviours ||
       behaviours>9u || table<0x10000u || table>0xffffffffu-12u*behaviours)return false;
    HelicopterRuleFingerprint fp{};
    std::uint32_t transitions=2166136261u;
    for(unsigned i=0;i<count;++i) {
        const auto& n=nodes[i];
        if(!fp.add(n.value,n.depth,n.type))return false;
        if(n.type==28u) {
            transitions=contact_hash_word(transitions,i);
            transitions=contact_hash_word(transitions,contact_transition_target(n.value,table,behaviours));
        }
    }
    const auto& last=nodes[count-1u];
    return fp.complete && last.value==0u && last.depth==0 && last.type==8 &&
        fp.shape==spec.shape && fp.scalar==spec.scalar && transitions==spec.transitions;
}
// The PC owner trace identifies a current dynamic wall attachment and
// the moving wall's active behaviour (5). Do not use lingering obstacle
// pointers, proximity, or ordinary static climbing as motor evidence.
constexpr bool climbing_wall_attachment_contact(bool report,std::uint32_t surface,
        int player_b,int obstacle,int wall,int character) noexcept {
    return report && (surface&0x80010015u)==0x00010004u &&
        player_b==27 && obstacle>=0 && obstacle==wall && wall==character;
}
inline constexpr auto climbing_wall_contact_output=translate_dc_rumble({20,2,0});
struct ClimbingWallMotorObservation {
    bool continuous=false;
    unsigned personal=0;
    int behaviour=-1;
};
constexpr ClimbingWallMotorObservation select_climbing_wall_contact(bool current_attachment,
        bool authenticated,unsigned personal,int behaviour) noexcept {
    return current_attachment && authenticated && behaviour==5?
        ClimbingWallMotorObservation{true,personal,behaviour}:ClimbingWallMotorObservation{};
}
// Owner logs 20261225-193204 and 20261226-091209: both models
// require fresh dynamic support and matching ground/character references.
// Bastions can report simultaneous ground+wall collision (0x10005) on
// alternate samples; the generic obstacle may describe that other wall.
// Preserve exact pure-ground matching and the unchanged bridge policy.
// Never keep stale support alive using a timer or proximity.
enum class RemainingSupportModel : unsigned { none=0,bastion=1,bridge=2 };
constexpr bool remaining_support_contact(RemainingSupportModel model,bool grounded,std::uint32_t surface,
        int player_b,int ground,int obstacle,int character) noexcept {
    if(!grounded || (surface&0x80010011u)!=0x00010001u ||
        (player_b!=1 && player_b!=2 && player_b!=36) ||
        ground<0 || ground!=character)return false;
    if(model==RemainingSupportModel::bridge)
        return (surface&4u)==0 && ground==obstacle;
    if(model!=RemainingSupportModel::bastion)return false;
    return obstacle==ground || ((surface&4u)!=0 && obstacle==-1);
}
constexpr bool remaining_support_active(RemainingSupportModel model,int behaviour) noexcept {
    // Limit bastion pilot to the observed contact phase (2).
    // Bridge's authenticated start 8->7, observed 7->6->5 and
    // reported stop 5->4 bracket the active phase.
    return model==RemainingSupportModel::bastion?behaviour==2:
           model==RemainingSupportModel::bridge?(behaviour>=5 && behaviour<=7):false;
}
inline constexpr auto remaining_support_output=translate_dc_rumble({20,2,0});
struct RemainingSupportMotorObservation {
    bool continuous=false;
    RemainingSupportModel model=RemainingSupportModel::none;
    unsigned personal=0;
    int behaviour=-1;
};
constexpr RemainingSupportMotorObservation select_remaining_support(RemainingSupportModel model,
        bool supported,bool authenticated,unsigned personal,int behaviour) noexcept {
    return supported && authenticated && remaining_support_active(model,behaviour)?
        RemainingSupportMotorObservation{true,model,personal,behaviour}:RemainingSupportMotorObservation{};
}
} // namespace r2fix
