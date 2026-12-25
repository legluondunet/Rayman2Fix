#pragma once
#include "rayman2fix/dc_rumble_policy.hpp"
#include "rayman2fix/rumble_helicopter_probe.hpp"
#include <array>
#include <cstddef>
#include <cstdint>

namespace r2fix {
// Native PC AI node layout; the cache is recalculated by the interpreter.
struct DcPcScriptNode {
    std::uint32_t value=0;
    std::uint16_t skip=0;
    std::uint8_t depth=0, type=0;
};
static_assert(sizeof(DcPcScriptNode)==8 && offsetof(DcPcScriptNode,depth)==6 &&
              offsetof(DcPcScriptNode,type)==7);
using DcHelicopterOriginal=std::array<DcPcScriptNode,254>;
using DcHelicopterCopy=std::array<DcPcScriptNode,270>;
inline constexpr std::uint32_t dc_rumble_procedure=527;

constexpr bool authenticate_dc_helicopter(const DcHelicopterOriginal& source) noexcept {
    HelicopterRuleFingerprint fp{};
    for(const auto& n:source)
        if(!fp.add(n.value,n.depth,n.type)) return false;
    return fp.matched();
}
// Independently measured from FIX.DAT and the owner's retail Fix.sna:
// electric behaviour 39, PC 112 nodes, DC 120 after two literal calls.
// Reuse the read-only hash algorithm, never publish another script.
using DcElectricOriginal=std::array<DcPcScriptNode,112>;
constexpr bool authenticate_dc_electric(const DcElectricOriginal& source) noexcept {
    HelicopterRuleFingerprint fp{};
    for(const auto& n:source)
        if(!fp.add(n.value,n.depth,n.type))return false;
    return fp.complete && fp.nodes==112u && fp.shape==0x5f36c85au && fp.scalar==0x5c342255u;
}
// Retail PC crush rule 17: 30 nodes. DC has 39 nodes, including
// two literal rumble calls and an additional Else keyword.
using DcCrushOriginal=std::array<DcPcScriptNode,30>;
constexpr bool authenticate_dc_crush(const DcCrushOriginal& source) noexcept {
    HelicopterRuleFingerprint fp{};
    for(const auto& n:source)
        if(!fp.add(n.value,n.depth,n.type))return false;
    return fp.complete && fp.nodes==30u && fp.shape==0xe288f94fu && fp.scalar==0xfdfad167u;
}
// Retail PC rocket-barrel rule 19, 87 nodes. DC 92 nodes:
// one extra Else followed by a four-node literal command.
using DcRocketOriginal=std::array<DcPcScriptNode,87>;
constexpr bool authenticate_dc_rocket(const DcRocketOriginal& source) noexcept {
    HelicopterRuleFingerprint fp{};
    for(const auto& n:source)
        if(!fp.add(n.value,n.depth,n.type))return false;
    return fp.complete && fp.nodes==87u && fp.shape==0x45707651u && fp.scalar==0xb73ac253u;
}
// Retail PC Russian seat rule 25, 50 nodes. DC has 54 nodes:
// one four-node literal command at the root of the rule.
using DcSeatOriginal=std::array<DcPcScriptNode,50>;
constexpr bool authenticate_dc_seat(const DcSeatOriginal& source) noexcept {
    HelicopterRuleFingerprint fp{};
    for(const auto& n:source)
        if(!fp.add(n.value,n.depth,n.type))return false;
    return fp.complete && fp.nodes==50u && fp.shape==0x98268cd7u && fp.scalar==0x17b75e5fu;
}
// Independently matched PC rodeo_10.sna rules: the DC counterparts
// each add a single four-node command, without altering the shape.
using DcShellRideOriginal=std::array<DcPcScriptNode,179>;
using DcShellDestroyOriginal=std::array<DcPcScriptNode,108>;
template<std::size_t N>
constexpr bool authenticate_shell_rule(const std::array<DcPcScriptNode,N>& source,
                                        std::uint32_t shape,std::uint32_t scalar) noexcept {
    HelicopterRuleFingerprint fp{};
    for(const auto& n:source)
        if(!fp.add(n.value,n.depth,n.type))return false;
    return fp.complete && fp.nodes==N && fp.shape==shape && fp.scalar==scalar;
}
constexpr bool authenticate_dc_shell_ride(const DcShellRideOriginal& source) noexcept {
    return authenticate_shell_rule(source,0x186381a7u,0x7d015becu);
}
constexpr bool authenticate_dc_shell_destroy(const DcShellDestroyOriginal& source) noexcept {
    return authenticate_shell_rule(source,0xc0317072u,0xe819fb56u);
}
namespace dc_rumble_detail {
// Only called for an authenticated source in production. Pure helper
// deliberately separate so tests need no proprietary script fixtures.
constexpr DcHelicopterCopy splice(const DcHelicopterOriginal& source) noexcept {
    DcHelicopterCopy out{};
    unsigned k=0, site=0;
    for(unsigned i=0;i<source.size();++i) {
        if(site<dc_helicopter_sites.size() && i==dc_helicopter_sites[site].pc_node) {
            const auto& s=dc_helicopter_sites[site++];
            out[k++]={dc_rumble_procedure,0,std::uint8_t(s.depth),4};
            const auto d=std::uint8_t(s.depth+1u);
            out[k++]={std::uint32_t(s.request.frequency),0,d,12};
            out[k++]={std::uint32_t(s.request.power),0,d,12};
            out[k++]={std::uint32_t(s.request.stop),0,d,12};
        }
        out[k]=source[i]; out[k++].skip=0;
    }
    return out;
}
} // namespace dc_rumble_detail
// The caller owns the buffer. This function never publishes a script
// pointer, changes a native table, or invokes the interpreter.
constexpr bool build_dc_helicopter_copy(const DcHelicopterOriginal& source,
                                         DcHelicopterCopy& out) noexcept {
    out={};
    if(!authenticate_dc_helicopter(source)) return false;
    out=dc_rumble_detail::splice(source);
    return true;
}
struct DcPrivateCommand {
    DcRumbleOutput output{};
    unsigned next=0;
};
// Called only after the runtime separately proves that the actor, owner
// thread, scene, rule pointer and allocation are the active private copy.
// Match an exact inserted index AND all four node fields (except cache).
// Never interpret other procedure nodes or arbitrary argument expressions.
constexpr DcPrivateCommand decode_dc_helicopter_command(const DcHelicopterCopy& copy,
                                                        unsigned index) noexcept {
    for(const auto& s:dc_helicopter_sites) {
        if(index!=s.dc_node) continue;
        const auto& call=copy[index];
        if(call.value!=dc_rumble_procedure || call.type!=4 || call.depth!=s.depth) return {};
        const std::uint32_t expected[]={std::uint32_t(s.request.frequency),
            std::uint32_t(s.request.power),std::uint32_t(s.request.stop)};
        for(unsigned j=0;j<3;++j) {
            const auto& n=copy[index+j+1];
            if(n.type!=12 || n.depth!=s.depth+1 || n.value!=expected[j]) return {};
        }
        return {translate_dc_rumble(s.request),index+4u};
    }
    return {};
}
} // namespace r2fix
