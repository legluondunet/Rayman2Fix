#pragma once
#include <array>
#include <cstdint>

namespace r2fix {
// Original Dreamcast request arguments, not SDL motor values.
// Scope: independent, pure translation; no native script dispatch or SDL calls.
struct DcRumbleRequest {
    int frequency=0, power=0, stop=0;
};
struct DcRumbleOutput {
    bool valid=false;
    std::uint16_t low=0, high=0;
    std::uint32_t duration_ms=0;
    constexpr bool stopped() const noexcept { return valid && !low && !high; }
};
inline constexpr unsigned dc_rumble_watchdog_ms=750u;
constexpr DcRumbleOutput translate_dc_rumble(DcRumbleRequest r) noexcept {
    if(r.frequency<0 || r.power<0 || (r.stop!=0 && r.stop!=1)) return {};
    if(r.stop==1 || r.power==0) return {true,0,0,0};
    // Original console request clamps the raw frequency and power.
    const unsigned f=unsigned(r.frequency>79?79:r.frequency);
    const unsigned p=unsigned(r.power>7?7:r.power);
    const unsigned scaled=50u*f/79u;
    const unsigned frequency=scaled<15u?15u:scaled;
    // SDL dual-motor approximation, not physical frequency synthesis.
    // Linear power scale; split total strength across the two motors.
    const unsigned strength=65535u*p/7u;
    const unsigned high=strength*(frequency-15u)/35u;
    return {true,std::uint16_t(strength-high),std::uint16_t(high),dc_rumble_watchdog_ms};
}
struct DcHelicopterSite {
    unsigned pc_node, dc_node, depth;
    DcRumbleRequest request;
};
// Independently measured from the owner's FIX.DAT and Fix.sna.
// PC rule 4 has 254 nodes; DC has 270. All 254 remaining depth/type
// pairs match in order after removing the four 4-node call subtrees.
inline constexpr std::array<DcHelicopterSite,4> dc_helicopter_sites{{
    {35,35,2,{45,2,1}},
    {73,77,5,{40,2,1}},
    {104,112,4,{50,3,0}},
    {121,133,2,{50,1,0}}
}};
// Mode 13 reference: one continuous effect is selected by the native
// behaviour, with independent rule authentication. The original electric
// start command is (79,7,0); the stop command is (79,7,1).
struct DcReferenceSelection {
    int behaviour=-1;
    DcRumbleOutput output{};
};
constexpr DcReferenceSelection select_dc_reference(int behaviour,bool helicopter_verified,
        bool electric_verified,bool strong,bool suppressed,bool crush_verified=false,bool rocket_verified=false,bool softer_helicopter=false,bool seat_verified=false) noexcept {
    if(suppressed)return {};
    // Native BNT_DansLeSiegeRusse (25): original root-level (40,1,0).
    if(behaviour==25 && seat_verified)
        return {25,translate_dc_rumble({40,1,0})};
    if(behaviour==19 && rocket_verified)
        return {19,translate_dc_rumble({45,2,0})};
    if(behaviour==17 && crush_verified)
        return {17,translate_dc_rumble({50,7,0})};
    if(behaviour==39 && electric_verified)
        return {39,translate_dc_rumble({79,7,0})};
    if(behaviour==4 && helicopter_verified)
        return {4,translate_dc_rumble({50,softer_helicopter?2:strong?3:1,0})};
    return {};
}
// Mode 18: authenticated active shell actor, native LeRodeo behaviour.
// Reuse the original DC request; no guessed collision or acceleration rule.
constexpr DcReferenceSelection select_dc_shell_reference(int behaviour,bool verified,bool suppressed,bool acceleration=false) noexcept {
    if(!verified || suppressed || behaviour!=5)return {};
    // Mode 20 comparison: the authenticated Rodeo macro has a (40,3,0)
    // request. The input-based condition is a pilot, not script parity.
    return {5,translate_dc_rumble(acceleration?DcRumbleRequest{40,3,0}:DcRumbleRequest{30,2,0})};
}
// Flying shell: native normal behaviour 12. The DC reference request
// is (60,1,0); owner trace confirms that the active player slot changes
// to this authenticated model only while the player is flying it.
constexpr DcReferenceSelection select_dc_flying_shell(int behaviour,bool verified,bool suppressed) noexcept {
    return verified && !suppressed && behaviour==12?
        DcReferenceSelection{12,translate_dc_rumble({60,1,0})}:DcReferenceSelection{};
}
// Rhop's short shake reflex (observed ~0.55 s). Use the DC reference
// amplitude, with duration governed by the real reflex state.
constexpr DcRumbleOutput select_dc_rhop_shake(int reflex,bool verified,bool suppressed) noexcept {
    return reflex==2 && verified && !suppressed?
        translate_dc_rumble({15,7,0}):DcRumbleOutput{};
}
} // namespace r2fix
