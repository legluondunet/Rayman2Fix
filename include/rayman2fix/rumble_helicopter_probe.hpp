#pragma once
#include <cstdint>

namespace r2fix {
// Read-only fingerprint of the owner-supplied retail PC helicopter rule.
// Exclude relocation-dependent operands and the interpreter's skip cache.
// Hashes identify a candidate rule; they do not prove execution of a branch.
struct HelicopterRuleFingerprint {
    std::uint32_t shape=2166136261u, scalar=2166136261u;
    unsigned nodes=0;
    bool complete=false;
    static constexpr std::uint32_t mix(std::uint32_t h,std::uint8_t b) noexcept {
        return (h^b)*16777619u;
    }
    constexpr bool add(std::uint32_t value,std::uint8_t depth,std::uint8_t type) noexcept {
        if(complete || nodes>=254 || type>40 || depth>63 ||
           (!nodes && depth!=1) || (!depth && type!=8) || (depth && type==8)) return false;
        shape=mix(mix(shape,depth),type);
        scalar=mix(mix(scalar,depth),type);
        if(type<=4 || type==11 || type==12)
            for(unsigned k=0;k<4;++k) scalar=mix(scalar,std::uint8_t(value>>(8*k)));
        ++nodes;
        complete=(depth==0);
        return true;
    }
    constexpr bool matched() const noexcept {
        return complete && nodes==254 && shape==0xfbe7ece0u && scalar==0x6f7b3d3au;
    }
};
} // namespace r2fix
