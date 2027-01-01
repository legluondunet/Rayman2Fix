#include "rayman2fix/direct_level_policy.hpp"
#include "rayman2fix/gamepad_input_policy.hpp"
#include "rayman2fix/rumble_damage_policy.hpp"
#include "rayman2fix/rumble_mode_policy.hpp"
#include "rayman2fix/trampoline_trace_policy.hpp"
#include "rayman2fix/boundary_death_policy.hpp"
#include "rayman2fix/plank_trace_policy.hpp"
#include "rayman2fix/net_trace_policy.hpp"
#include "rayman2fix/pontoon_trace_policy.hpp"
#include "rayman2fix/remaining_contact_trace_policy.hpp"
#include "rayman2fix/intro_landing_policy.hpp"
#include "rayman2fix/runtime_options.hpp"
#include "rayman2fix/rumble_helicopter_probe.hpp"
#include "rayman2fix/dc_rumble_policy.hpp"
#include "rayman2fix/dc_rumble_private_script.hpp"
#include "rayman2fix/flight_trace_policy.hpp"
#include "rayman2fix/dc_rumble_delivery.hpp"
#include "rayman2fix/targeted_pad_trace.hpp"
#include "rayman2fix/gamepad_control_info.hpp"
#include "rayman2fix/controller_info_layout.hpp"
#include "rayman2fix/controller_info_composite.hpp"
#include "rayman2fix/controller_info_activity.hpp"
#include "rayman2fix/controller_info_hd.hpp"
#include <vector>
#include "rayman2fix/black_frame_filter.hpp"
#include "rayman2fix/gamepad_menu_bridge.hpp"
#include "rayman2fix/native_ipt_probe.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace r2fix;
void check(bool v, const char* msg) { if (!v) throw std::runtime_error(msg); }
bool has(std::uint32_t actions, PadAction a) { return (actions & pad_action_bit(a)) != 0; }
PadSample active(PadContext context = PadContext::gameplay) {
    PadSample s{};
    s.device_id = 7; s.connected = true; s.foreground = true; s.context = context;
    return s;
}
void check_pad_input_filters() {
    constexpr auto jump=pad_action_bit(PadAction::jump);
    constexpr auto skip=pad_action_bit(PadAction::skip);
    constexpr auto pause=pad_action_bit(PadAction::pause);
    constexpr auto left=pad_action_bit(PadAction::left);
    constexpr auto cancel=pad_action_bit(PadAction::cancel);
    constexpr auto confirm=pad_action_bit(PadAction::confirm);
    for(unsigned i=0;i<138;++i) {
        for(const auto& binding:kPadGameplayIptBindings) {
            check(pad_ipt_candidate(PadContext::gameplay,i,binding.actions)==
                  bool(pad_gameplay_ipt_binding(i,binding.actions)),"IPT gameplay filter");
        }
        check(pad_ipt_candidate(PadContext::world_map,i,jump)==(i==10 || i==21),"map IPT filter");
        for(auto context:{PadContext::learn_cinematic,PadContext::first_cinematic}) {
            check(pad_ipt_candidate(context,i,skip)==(i==20 || i==21),"cinematic IPT filter");
            check(!pad_ipt_candidate(context,i,jump),"jump cannot skip cinematics");
        }
        check(!pad_ipt_candidate(PadContext::cinematic,i,skip),"Jail_20 has a separate route");
        check(!pad_ipt_candidate(PadContext::gameplay,i,pause),"pause uses the keyboard route");
    }
    constexpr auto keys=left|pause|confirm;
    constexpr auto race=pad_playable_scene_id("bonux");
    static_assert(pad_keyboard_bridge_actions(PadContext::menu,0,keys)==keys);
    static_assert(pad_keyboard_bridge_actions(PadContext::pause_menu,1,keys)==(keys|cancel));
    static_assert(pad_keyboard_bridge_actions(PadContext::world_map,0,keys)==(left|confirm));
    static_assert(pad_keyboard_bridge_actions(PadContext::gameplay,1,keys)==cancel);
    static_assert(pad_keyboard_bridge_actions(PadContext::gameplay,race,keys)==
                  (left|cancel|pad_action_bit(PadAction::bonus_start)));
    for(auto context:{PadContext::video,PadContext::controller_info,PadContext::inactive,
                      PadContext::first_cinematic,PadContext::learn_cinematic,PadContext::cinematic})
        check(!pad_keyboard_bridge_actions(context,1,keys),"no generic keyboard leakage");
}
int main() {
    check_pad_input_filters();
    {
        static_assert(pad_intro_impact_hold(true,PadContext::learn_cinematic,true));
        static_assert(pad_intro_impact_hold(true,PadContext::inactive,true));
        static_assert(pad_intro_impact_hold(true,PadContext::gameplay,true));
        static_assert(!pad_intro_impact_hold(false,PadContext::learn_cinematic,true));
        static_assert(!pad_intro_impact_hold(true,PadContext::learn_cinematic,false));
        static_assert(!pad_intro_impact_hold(true,PadContext::pause_menu,true));
        static_assert(!pad_intro_impact_hold(true,PadContext::menu,true));
        static_assert(!pad_intro_impact_hold(true,PadContext::cinematic,true));
        static_assert(pad_intro_impact_context(PadContext::inactive));
        static_assert(pad_intro_impact_context(PadContext::learn_cinematic));
        static_assert(!pad_intro_impact_context(PadContext::gameplay));
        static_assert(!pad_intro_impact_context(PadContext::menu));
        static_assert(!pad_intro_impact_context(PadContext::pause_menu));
        static_assert(!pad_intro_impact_context(PadContext::first_cinematic));
        static_assert(!pad_intro_impact_context(PadContext::cinematic));
        static_assert(!pad_intro_impact_context(PadContext::world_map));
        static_assert(!pad_intro_impact_context(PadContext::video));
        static_assert(!pad_intro_impact_context(PadContext::controller_info));
        constexpr auto normal=select_rumble_mode(true,false,L"");
        constexpr auto disabled=select_rumble_mode(false,false,L"");
        constexpr auto override=select_rumble_mode(true,true,L"22");
        constexpr auto standard=[](RumbleModeSelection mode) {
            return mode.mode==22u && !mode.explicit_probe;
        };
        constexpr auto release=select_intro_landing_policy(standard(normal),false,0);
        static_assert(release.motor && release.observe() && !release.trace &&
                      !release.force_natural_scene(),"landing default works at Log=0 without changing skips");
        constexpr auto logged=select_intro_landing_policy(standard(normal),true,0);
        static_assert(logged.motor && !logged.trace && !logged.force_natural_scene(),
                      "normal logging never changes skip settings");
        static_assert(!select_intro_landing_policy(standard(disabled),true,0).observe(),
                      "master switch disables landing observer and motors");
        static_assert(!select_intro_landing_policy(standard(override),true,0).observe(),
                      "explicit gameplay override isolates historical probe");
        constexpr auto diagnostic=select_intro_landing_policy(standard(normal),true,1);
        static_assert(!diagnostic.motor && diagnostic.trace && diagnostic.force_natural_scene(),
                      "mode 1 stays read-only and can observe the natural scene");
        static_assert(!select_intro_landing_policy(standard(normal),false,1).observe(),
                      "mode 1 cannot emit motors even without logging");
        constexpr auto trial=select_intro_landing_policy(standard(normal),true,2);
        static_assert(trial.motor && trial.trace && trial.force_natural_scene(),
                      "mode 2 retains the confirmed diagnostic path");
        static_assert(!select_intro_landing_policy(standard(disabled),true,2).motor,
                      "master switch overrides explicit landing trial");
        static_assert(!select_intro_landing_policy(standard(override),true,2).motor,
                      "explicit gameplay override disables intro motors");
    }
    {
        const auto initial=[] {return IntroLandingSample{1,2,3985,2000,64.382f,248.707f,32.682f};};
        const auto falling=[] {return IntroLandingSample{1,2,4047,1200,64.382f,248.707f,32.675f};};
        IntroLandingGate gate{};
        auto s=initial();
        check(!gate.update(s),"intro initial phase silent");
        s=falling();
        check(!gate.update(s),"intro fall entry silent");
        // Replay the actual measured decline with bounded adjacent steps.
        for(int i=1;i<=19;++i) {
            s.tick=4047u+unsigned(i)*62u;
            s.z=32.675f-float(i)*(32.675f-14.432f)/19.f;
            check(!gate.update(s),"intro descending silently");
        }
        s={1,2,5297,2000,64.382f,248.707f,12.363f};
        check(gate.update(s),"intro observed landing phase edge emits one pulse");
        s.tick=5360;s.z=12.128f;
        check(!gate.update(s),"intro settled position no duplicate");
        gate.invalidate();
        check(!gate.update(initial()) && !gate.update(falling()),"intro no re-arm within completed visit");
        IntroLandingGate mid{};
        check(!mid.update(falling()),"intro midfall baseline not armed");
        s=falling();s.tick+=62;s.phase=2000;s.z=12.3f;
        check(!mid.update(s),"intro midfall phase edge silent");
        IntroLandingGate short_fall{};
        check(!short_fall.update(initial()) && !short_fall.update(falling()),"intro short fall baseline");
        s=falling();s.tick+=62;s.phase=2000;s.z=30.f;
        check(!short_fall.update(s),"intro rejects short fall");
        IntroLandingGate discontinuity{};
        check(!discontinuity.update(initial()) && !discontinuity.update(falling()),"intro continuity baseline");
        s=falling();s.tick+=62;s.phase=2000;s.z=12.3f;s.standin=3;
        check(!discontinuity.update(s),"intro stand-in change rejects landing");
        IntroLandingGate stale{};
        check(!stale.update(initial()) && !stale.update(falling()),"intro stale baseline");
        s=falling();s.tick+=151;s.phase=2000;s.z=12.3f;
        check(!stale.update(s),"intro stale sample rejects landing");
        IntroLandingGate focus{};
        check(!focus.update(initial()) && !focus.update(falling()),"intro focus baseline");
        focus.invalidate();
        s=falling();s.tick+=62;s.phase=2000;s.z=12.3f;
        check(!focus.update(s),"intro focus loss discards partial fall");
        IntroLandingGate horizontal{};
        check(!horizontal.update(initial()) && !horizontal.update(falling()),"intro horizontal baseline");
        s=falling();s.tick+=62;s.phase=2000;s.z=12.3f;s.x+=0.5f;
        check(!horizontal.update(s),"intro lateral motion rejects landing");
    }

    {
        constexpr auto bonus=pad_playable_scene_id("bonux");
        static_assert(bonus==55u && pad_bonus_race_scene(bonus));
        static_assert(pad_bonus_keyboard_scope(PadContext::gameplay,bonus,true));
        static_assert(!pad_bonus_keyboard_scope(PadContext::pause_menu,bonus,true));
        static_assert(!pad_bonus_keyboard_scope(PadContext::gameplay,bonus,false));
        static_assert(!pad_bonus_keyboard_scope(PadContext::gameplay,1,true));
        static_assert(!pad_bonus_keyboard_recent(false,10,9));
        static_assert(pad_bonus_keyboard_recent(true,100,100));
        static_assert(pad_bonus_keyboard_recent(true,200,100));
        static_assert(!pad_bonus_keyboard_recent(true,201,100));
        static_assert(pad_bonus_keyboard_recent(true,3,0xfffffffdu));
        auto s=active();
        s.scene_id=bonus;
        PadTransitionGate gate;
        gate.update(s); // enter scene neutrally
        std::uint8_t keys[256]{};
        auto apply=[&](std::uint32_t actions) {
            for(auto& k:keys)k=0;
            keys[0x1D]=0x80; // unrelated physical Ctrl remains untouched
            return merge_pad_menu_keys(PadContext::menu,true,0,256,keys,
                pad_gameplay_keyboard_actions(s.scene_id,actions));
        };
        s.left_x=-32768;
        auto left=gate.update(s);
        check(has(left.pressed,PadAction::left)&&left.movement.x==0.f,"bonus stick left discrete");
        check(apply(left.held)==1 && keys[0xCB]==0x80 && !keys[0xCD] && keys[0x1D]==0x80 && !keys[0x39],"bonus native left");
        check(gate.update(s).pressed==0,"bonus held stick not repeated");
        s.left_x=32767;
        auto right=gate.update(s);
        check(has(right.pressed,PadAction::right)&&has(right.released,PadAction::left),"bonus direct reversal");
        check(apply(right.held)==1 && !keys[0xCB] && keys[0xCD]==0x80,"bonus native right");
        s.left_x=0;s.dpad_left=true;
        check(apply(gate.update(s).held)==1 && keys[0xCB]==0x80,"bonus dpad left");
        s.dpad_right=true;
        check(apply(gate.update(s).held)==2 && keys[0xCB]==0x80 && keys[0xCD]==0x80,"bonus simultaneous D-pad keys preserved");
        s.dpad_left=false;s.dpad_right=false;s.left_shoulder=true;
        check(apply(gate.update(s).held)==1 && keys[0xCB]==0x80 && !keys[0xCD],"bonus L1/LB left");
        check(gate.update(s).pressed==0,"bonus held shoulder not repeated");
        // A fast right press before releasing left must reach the native
        // composite race action, not erase both key states.
        s.right_shoulder=true;
        const auto overlap=gate.update(s);
        check(has(overlap.pressed,PadAction::right)&&!overlap.released &&
              apply(overlap.held)==2 && keys[0xCB]==0x80 && keys[0xCD]==0x80,"bonus shoulder overlap preserves both keys");
        check(gate.update(s).pressed==0,"bonus held overlap not repeated");
        s.left_shoulder=false;
        check(apply(gate.update(s).held)==1 && keys[0xCD]==0x80 && !keys[0xCB],"bonus R1/RB right after overlap");
        s.left_shoulder=true;
        const auto reverse_overlap=gate.update(s);
        check(has(reverse_overlap.pressed,PadAction::left)&&!reverse_overlap.released &&
              apply(reverse_overlap.held)==2 && keys[0xCB]==0x80 && keys[0xCD]==0x80,"bonus reverse overlap preserves both keys");
        s.left_shoulder=false;s.right_shoulder=false;s.south=true;
        check(apply(gate.update(s).held)==1 && keys[0x39]==0x80 && !keys[0x1C] && !keys[0x01],"bonus start and retry Space");
        s.south=false;s.east=true;
        const auto circle=gate.update(s);
        check(has(circle.pressed,PadAction::pause) &&
              apply(circle.held)==1 && keys[0x01]==0x80 && !keys[0x1C] && !keys[0x39],
              "bonus Circle opens native Pause, not an instant exit");
        check(gate.update(s).pressed==0,"bonus held Circle not repeated");
        s.east=false;
        check(has(gate.update(s).released,PadAction::pause),"bonus Circle releases Escape");
        s.start=true;
        const auto start=gate.update(s);
        check(has(start.pressed,PadAction::pause) &&
              apply(start.held)==1 && keys[0x01]==0x80,"bonus Start opens native Pause independently");
        s.start=false;s.dpad_left=true;s.foreground=false;
        check(apply(gate.update(s).held)==0,"bonus focus loss releases");
        s.foreground=true;
        check(apply(gate.update(s).held)==0,"bonus held input on focus restoration blocked");
        s.dpad_left=false;gate.update(s);s.dpad_right=true;
        check(apply(gate.update(s).held)==1 && keys[0xCD]==0x80,"bonus fresh edge after focus return");
        s.scene_id=pad_playable_scene_id("learn_30");
        check(apply(gate.update(s).held)==0,"no bonus delivery across scene boundary");
        s.dpad_right=false;gate.update(s);s.south=true;
        check(has(gate.update(s).held,PadAction::jump),"normal gameplay jump preserved");
        s.south=false;s.east=true;
        const auto normal_circle=gate.update(s);
        check(has(normal_circle.held,PadAction::fire) && !has(normal_circle.held,PadAction::pause),
              "normal gameplay Circle remains fire");
        s.east=false;
        check(pad_gameplay_keyboard_actions(s.scene_id,pad_action_bit(PadAction::left)|pad_action_bit(PadAction::confirm))==0,"no bonus arrows or Space leakage");
        check(pad_gameplay_keyboard_actions(s.scene_id,pad_action_bit(PadAction::pause))==pad_action_bit(PadAction::cancel),"normal pause preserved");
        s.scene_id=bonus;s.context=PadContext::pause_menu;s.south=false;s.dpad_up=true;
        check(has(pad_actions(s),PadAction::up),"bonus pause retains menu navigation");
        s.dpad_up=false;s.south=true;
        for(auto& k:keys)k=0;
        check(merge_pad_menu_keys(PadContext::pause_menu,true,0,256,keys,pad_actions(s))==1 &&
              keys[0x1C]==0x80 && !keys[0x39],"bonus pause Cross still selects with Return");
        for(auto& k:keys)k=0;
        keys[0x39]=0x81;
        check(merge_pad_menu_keys(PadContext::menu,true,0,256,keys,
              pad_gameplay_keyboard_actions(bonus,pad_action_bit(PadAction::confirm)))==0 &&
              keys[0x39]==0x81 && !keys[0x1C],"physical Space preserved without duplicate Return");
        check(merge_pad_menu_keys(PadContext::pause_menu,true,0,256,keys,
              pad_action_bit(PadAction::bonus_start))==0,"bonus alias not delivered to pause menu");
        check(merge_pad_menu_keys(PadContext::menu,false,0,256,keys,pad_action_bit(PadAction::left))==0,"unfocused native buffer untouched");
    }
    {
        constexpr auto disabled=select_rumble_mode(false,false,L"");
        static_assert(disabled.mode==0u && !disabled.shell_scan() && !disabled.crush_enabled() &&
                      !disabled.rocket_enabled() && !disabled.checkpoint_death_enabled() && !disabled.trampoline_enabled() && !disabled.plank_enabled() && !disabled.net_enabled() && !disabled.pontoon_enabled() && !disabled.climbing_wall_enabled() && !disabled.remaining_support_enabled() && !disabled.flying_shell_enabled() && !disabled.rhop_enabled(), "disabled INI blocks normal vibration");
        constexpr auto normal=select_rumble_mode(true,false,L"");
        static_assert(normal.mode==22u && !normal.explicit_probe &&
                      !normal.shell_scan() && normal.crush_enabled() &&
                      normal.rocket_enabled() && normal.checkpoint_death_enabled() && normal.trampoline_enabled() && normal.plank_enabled() && normal.net_enabled() && normal.pontoon_enabled() && normal.climbing_wall_enabled() && normal.remaining_support_enabled() && normal.flying_shell_enabled() && normal.rhop_enabled(),
                      "normal mode includes validated crush, rocket, checkpoint death, trampoline, planks, nets, pontoons, climbing walls, bastions, bridges, flying shell and Rhop, no research scan");
        for(unsigned mode=1;mode<=22;++mode) {
            const auto selected=select_rumble_mode(true,true,std::to_wstring(mode));
            check(selected.mode==mode && selected.explicit_probe, "explicit rumble modes retained");
            check(selected.shell_scan()==(mode>=16u), "shell trace remains explicit");
            check(selected.crush_enabled()==(mode>=14u) && selected.rocket_enabled()==(mode>=15u) &&
                  !selected.checkpoint_death_enabled() && !selected.seat_enabled() && !selected.trampoline_enabled() && !selected.plank_enabled() && !selected.net_enabled() && !selected.pontoon_enabled() && !selected.climbing_wall_enabled() && !selected.remaining_support_enabled() && !selected.flying_shell_enabled() && !selected.rhop_enabled(),
                  "historical explicit reference mode behavior retained");
            const auto disabled=select_rumble_mode(false,true,std::to_wstring(mode));
            check(disabled.mode==0u && !disabled.shell_scan() && !disabled.crush_enabled() &&
                  !disabled.rocket_enabled() && !disabled.checkpoint_death_enabled() && !disabled.trampoline_enabled() && !disabled.plank_enabled() && !disabled.net_enabled() && !disabled.pontoon_enabled() && !disabled.climbing_wall_enabled() && !disabled.remaining_support_enabled() && !disabled.flying_shell_enabled() && !disabled.rhop_enabled(), "INI opt-out blocks all explicit probes");
        }
        constexpr auto trial=select_rumble_mode(true,true,L"23");
        static_assert(trial.mode==23u && trial.checkpoint_death_enabled() &&
                      trial.rocket_enabled() && !trial.crush_enabled() &&
                      !trial.shell_scan() && !trial.trampoline_enabled() && !trial.plank_enabled() && !trial.net_enabled() && !trial.pontoon_enabled() && !trial.climbing_wall_enabled() && !trial.remaining_support_enabled() && !trial.flying_shell_enabled() && !trial.rhop_enabled() && normal.checkpoint_death_enabled(),
                      "checkpoint death probe uses standard effects without crush");
        static_assert(!select_rumble_mode(false,true,L"23").checkpoint_death_enabled() &&
                      !select_rumble_mode(false,true,L"23").crush_enabled() &&
                      !select_rumble_mode(false,true,L"23").plank_enabled() &&
                      !select_rumble_mode(false,true,L"23").net_enabled() && !select_rumble_mode(false,true,L"23").pontoon_enabled() && !select_rumble_mode(false,true,L"23").climbing_wall_enabled() && !select_rumble_mode(false,true,L"23").remaining_support_enabled() && !select_rumble_mode(false,true,L"23").flying_shell_enabled() && !select_rumble_mode(false,true,L"23").rhop_enabled(),
                      "INI opt-out blocks checkpoint-death probe");
        constexpr auto seat=select_rumble_mode(true,true,L"24");
        static_assert(seat.mode==24u && seat.seat_enabled() && seat.crush_enabled() &&
                      seat.rocket_enabled() && seat.checkpoint_death_enabled() &&
                      !seat.shell_scan() && !seat.trampoline_enabled() && !seat.plank_enabled() && !seat.net_enabled() && !seat.pontoon_enabled() && !seat.climbing_wall_enabled() && !seat.remaining_support_enabled() && !seat.flying_shell_enabled() && !seat.rhop_enabled(),"chair trial preserves normal gameplay effects");
        static_assert(normal.seat_enabled() && !trial.seat_enabled() &&
                      !disabled.seat_enabled() && !select_rumble_mode(false,true,L"24").seat_enabled() &&
                      !select_rumble_mode(false,true,L"24").plank_enabled() &&
                      !select_rumble_mode(false,true,L"24").net_enabled() && !select_rumble_mode(false,true,L"24").pontoon_enabled() && !select_rumble_mode(false,true,L"24").climbing_wall_enabled() && !select_rumble_mode(false,true,L"24").remaining_support_enabled() && !select_rumble_mode(false,true,L"24").flying_shell_enabled() && !select_rumble_mode(false,true,L"24").rhop_enabled(),
                      "validated chair is enabled normally and respects master INI");
        for(const auto invalid:{L"",L"0",L"00",L"25",L"99",L"222",L" 22",L"22x",L"abc"}) {
            const auto selected=select_rumble_mode(true,true,invalid);
            check(selected.mode==0u && selected.explicit_probe && !selected.rocket_enabled() &&
                  !selected.crush_enabled() && !selected.shell_scan() &&
                  !selected.checkpoint_death_enabled() && !selected.trampoline_enabled() && !selected.plank_enabled() && !selected.net_enabled() && !selected.pontoon_enabled() && !selected.climbing_wall_enabled() && !selected.remaining_support_enabled() && !selected.flying_shell_enabled() && !selected.rhop_enabled(), "invalid and disabled overrides fail closed");
        }
    }
    {
        RuntimeOptions options{};
        options.size=kLegacyRuntimeOptionsSize;
        options.gamepad_vibration=2u; // not part of the old payload, must not be used
        check(runtime_options_size_supported(options.size) && runtime_vibration_flag_valid(options) &&
              runtime_vibration_enabled(options), "legacy launcher payload defaults to enabled");
        options.size=sizeof(RuntimeOptions);
        check(runtime_options_size_supported(options.size) && !runtime_vibration_flag_valid(options) &&
              !runtime_vibration_enabled(options), "new payload rejects invalid vibration flag");
        options.gamepad_vibration=0u;
        check(runtime_vibration_flag_valid(options) && !runtime_vibration_enabled(options), "new payload disables motors");
        options.gamepad_vibration=1u;
        check(runtime_vibration_flag_valid(options) && runtime_vibration_enabled(options), "new payload enables motors");
        options.size=40u;
        check(!runtime_options_size_supported(options.size) && !runtime_vibration_flag_valid(options) &&
              !runtime_vibration_enabled(options), "unsupported payload fails closed");
    }
    {
        static_assert([] {
            r2fix::DcShellExitGate gate{};
            if(gate.update(true,18,3,111,true,false,5,12,30,100).requested())return false;
            if(gate.update(true,18,3,111,true,false,19,12,30,117).requested())return false;
            const auto hit=gate.update(true,18,3,222,false,true,10,9,30,133);
            if(!hit.requested() || hit.before!=12 || hit.after!=9)return false;
            if(gate.update(true,18,3,222,false,true,10,9,30,150).requested())return false;
            gate.update(true,18,3,111,true,false,5,12,30,200);
            if(gate.update(true,18,3,222,false,true,10,12,30,217).requested())return false;
            gate.update(true,18,3,111,true,false,5,12,30,300);
            if(gate.update(true,18,4,222,false,true,10,9,30,317).requested())return false;
            gate.update(true,18,3,111,true,false,5,12,30,400);
            if(gate.update(true,18,3,222,false,true,10,9,30,551).requested())return false;
            gate.update(true,18,3,111,true,false,5,12,30,600);
            gate.update(false,18,3,111,true,false,5,12,30,617);
            if(gate.update(true,18,3,222,false,true,10,9,30,633).requested())return false;
            gate.update(true,18,3,111,true,false,5,12,30,700);
            if(gate.update(true,18,3,222,false,true,0,9,30,717).requested())return false;
            return true;
        }());
        static_assert([] {
            r2fix::DcShellExitGate gate{};
            gate.update(true,18,3,111,true,false,5,2,30,100,true);
            if(gate.update(true,18,3,111,true,false,19,2,30,117,true).requested())return false;
            const auto fatal=gate.update(true,18,3,222,false,true,21,0,30,133,true);
            if(!fatal.death() || fatal.before!=2 || fatal.after!=0)return false;
            if(gate.update(true,18,3,222,false,true,21,0,30,150,true).requested())return false;
            gate.update(true,18,3,111,true,false,5,2,30,200);
            if(gate.update(true,18,3,222,false,true,21,0,30,217).requested())return false;
            gate.update(true,18,3,111,true,false,5,2,30,300,true);
            if(gate.update(true,18,4,222,false,true,21,0,30,317,true).requested())return false;
            gate.update(true,18,3,111,true,false,5,2,30,400,true);
            if(gate.update(true,18,3,222,false,true,21,0,30,551,true).requested())return false;
            gate.update(true,18,3,111,true,false,5,2,30,600,true);
            if(gate.update(true,18,3,222,false,true,10,0,30,617,true).requested())return false;
            gate.update(true,18,3,111,true,false,5,2,30,700,true);
            if(gate.update(true,18,3,222,false,true,21,1,30,717,true).requested())return false;
            gate.update(true,18,3,111,true,false,5,2,30,800,true);
            gate.update(false,18,3,111,true,false,5,2,30,817,true);
            return !gate.update(true,18,3,222,false,true,21,0,30,833,true).requested();
        }());
        // Flying shell only in the explicitly selected Plane path.
        static_assert([] {
            DcShellExitGate gate{};
            gate.update(true,53,3,111,true,false,12,12,30,100,true,true);
            if(gate.update(true,53,3,111,true,false,19,12,30,117,true,true).requested())return false;
            const auto hit=gate.update(true,53,3,222,false,true,10,9,30,133,true,true);
            if(!hit.requested() || hit.before!=12 || hit.after!=9)return false;
            if(gate.update(true,53,3,222,false,true,10,9,30,150,true,true).requested())return false;
            gate.update(true,53,3,111,true,false,12,2,30,200,true,true);
            const auto fatal=gate.update(true,53,3,222,false,true,21,0,30,217,true,true);
            if(!fatal.death() || fatal.before!=2)return false;
            gate.update(true,53,3,111,true,false,12,12,30,300,true);
            if(gate.update(true,53,3,222,false,true,10,9,30,317,true).requested())return false;
            gate.update(true,53,3,111,true,false,5,12,30,400,true,true);
            if(gate.update(true,53,3,222,false,true,10,9,30,417,true,true).requested())return false;
            gate.update(true,53,3,111,true,false,12,12,30,500,true,true);
            if(gate.update(true,53,3,222,false,true,10,9,30,517,true,false).requested())return false;
            gate.update(true,53,3,111,true,false,12,12,30,600,true,true);
            if(gate.update(true,53,3,222,false,true,10,12,30,617,true,true).requested())return false;
            gate.update(true,53,3,111,true,false,12,12,30,700,true,true);
            if(gate.update(true,53,4,222,false,true,10,9,30,717,true,true).requested())return false;
            gate.update(true,53,3,111,true,false,12,12,30,800,true,true);
            if(gate.update(true,53,3,222,false,true,10,9,30,951,true,true).requested())return false;
            gate.update(true,53,3,111,true,false,12,12,30,1000,true,true);
            gate.update(false,53,3,111,true,false,12,12,30,1017,true,true);
            return !gate.update(true,53,3,222,false,true,10,9,30,1033,true,true).requested();
        }());
        constexpr auto plane=select_dc_flying_shell(12,true,false);
        static_assert(plane.behaviour==12 && plane.output.valid && plane.output.duration_ms==750);
        static_assert(plane.output.low==3478 && plane.output.high==5884);
        static_assert(!select_dc_flying_shell(12,false,false).output.valid &&
                      !select_dc_flying_shell(12,true,true).output.valid &&
                      !select_dc_flying_shell(5,true,false).output.valid &&
                      !select_dc_flying_shell(19,true,false).output.valid &&
                      !select_dc_shell_reference(12,true,false).output.valid);
        static_assert([] {
            DcHelicopterReference ref{};
            const auto o=select_dc_flying_shell(12,true,false).output;
            if(!ref.update(true,53,2,12,o,100,12).start)return false;
            ref.attempted(o,100,true);
            if(ref.update(true,53,2,12,o,699,12).start)return false;
            if(!ref.update(true,53,2,12,o,700,12).start)return false;
            ref.attempted(o,700,true);
            return ref.update(false,53,2,19,{},733,12).stop;
        }());
        // Rhop: three observed sub-600 ms shake episodes; no guessed
        // fixed-duration pulse, and finite impacts retain precedence.
        constexpr auto shake=select_dc_rhop_shake(2,true,false);
        static_assert(shake.valid && shake.low==65535 && shake.high==0 && shake.duration_ms==750);
        static_assert(!select_dc_rhop_shake(1,true,false).valid &&
                      !select_dc_rhop_shake(3,true,false).valid &&
                      !select_dc_rhop_shake(-1,true,false).valid &&
                      !select_dc_rhop_shake(2,false,false).valid &&
                      !select_dc_rhop_shake(2,true,true).valid);
        static_assert([] {
            DcHelicopterReference ref{};
            RumbleImpactPriority priority{};
            for(const auto duration:{534u,567u,566u}) {
                const auto o=select_dc_rhop_shake(2,true,false);
                if(!ref.update_active(true,54,2,true,o,100).start)return false;
                ref.attempted(o,100,true);
                if(ref.update_active(true,54,2,true,o,100+duration-1).start)return false;
                const auto stop=ref.update_active(true,54,2,false,{},100+duration);
                if(!stop.stop || stop.start)return false;
            }
            const auto o=select_dc_rhop_shake(2,true,false);
            if(!ref.update_active(true,54,2,true,o,1000).start)return false;
            ref.attempted(o,1000,true);
            priority.begin(54,2,1100,500);
            const auto suppressed=select_dc_rhop_shake(2,true,priority.blocks(true,54,2,1100));
            if(!ref.update_active(true,54,2,suppressed.valid,suppressed,1100).stop)return false;
            if(ref.update_active(true,54,2,false,{},1150).start)return false;
            if(!ref.update_active(true,54,2,true,o,1700).start)return false;
            ref.attempted(o,1700,true);
            return ref.update_active(false,54,2,false,{},1733).stop;
        }());
        constexpr auto boost=r2fix::select_dc_shell_reference(5,true,false,true);
        static_assert(boost.behaviour==5 && boost.output.low==20062 && boost.output.high==8024 && boost.output.duration_ms==750);
        static_assert(!r2fix::select_dc_shell_reference(5,false,false,true).output.valid);
        static_assert(!r2fix::select_dc_shell_reference(5,true,true,true).output.valid);
        static_assert(!r2fix::select_dc_shell_reference(19,true,false,true).output.valid);
        static_assert([] {
            r2fix::DcHelicopterReference ref{};
            const auto normal=r2fix::select_dc_shell_reference(5,true,false).output;
            const auto fast=r2fix::select_dc_shell_reference(5,true,false,true).output;
            if(!ref.update(true,18,3,5,normal,100,5).start)return false;
            ref.attempted(normal,100,true);
            if(!ref.update(true,18,3,5,fast,117,5).start)return false;
            ref.attempted(fast,117,true);
            if(!ref.update(true,18,3,5,normal,134,5).start)return false;
            ref.attempted(normal,134,true);
            return ref.update(true,18,3,5,{},151,5).stop;
        }());
        constexpr auto shell=r2fix::select_dc_shell_reference(5,true,false);
        static_assert(shell.behaviour==5 && shell.output.low==17120 && shell.output.high==1604 && shell.output.duration_ms==750);
        static_assert(!r2fix::select_dc_shell_reference(5,false,false).output.valid);
        static_assert(!r2fix::select_dc_shell_reference(5,true,true).output.valid);
        static_assert(!r2fix::select_dc_shell_reference(17,true,false).output.valid);
        static_assert(!r2fix::select_dc_shell_reference(19,true,false).output.valid);
        static_assert(!r2fix::select_dc_shell_reference(11,true,false).output.valid);
        static_assert([] {
            r2fix::DcHelicopterReference ref{};
            const auto o=r2fix::select_dc_shell_reference(5,true,false).output;
            if(!ref.update(true,18,2,5,o,100,5).start)return false;
            ref.attempted(o,100,true);
            if(ref.update(true,18,2,5,o,699,5).start)return false;
            if(!ref.update(true,18,2,5,o,700,5).start)return false;
            ref.attempted(o,700,true);
            return ref.update(false,18,2,19,{},733,5).stop;
        }());
        constexpr auto softer=r2fix::select_dc_reference(4,true,true,true,false,true,true,true);
        static_assert(softer.behaviour==4 && softer.output.low==10165 && softer.output.high==8559 &&
                      softer.output.duration_ms==750);
        static_assert(r2fix::select_dc_reference(4,true,true,true,false,true,true).output.low==15247);
        static_assert(!r2fix::select_dc_reference(4,false,true,true,false,true,true,true).output.valid);
        static_assert(!r2fix::select_dc_reference(4,true,true,true,true,true,true,true).output.valid);
        static_assert(r2fix::select_dc_reference(19,true,true,true,false,true,true,true).output.low==11770);
        static_assert(r2fix::select_dc_reference(39,true,true,true,false,true,true,true).output.high==65535);
        static_assert(r2fix::select_dc_reference(17,true,true,true,false,true,true,true).output.low==35577);
    }
    {
        static_assert(!authenticate_dc_trampoline(DcTrampolineOriginal{}));
        static_assert(trampoline_model_shape(1,1) && !trampoline_model_shape(2,1) &&
                      !trampoline_model_shape(1,0) && !trampoline_model_shape(1,2));
        static_assert(trampoline_vector_layout(20,3,8,11) &&
                      !trampoline_vector_layout(20,4,8,11) &&
                      !trampoline_vector_layout(20,3,4,11) &&
                      !trampoline_vector_layout(20,3,8,12) &&
                      !trampoline_vector_layout(24,3,8,11));
        constexpr auto ly=pad_playable_scene_id("ly_10");
        static_assert(trampoline_live_scope(true,true,PadContext::gameplay,ly,true,1));
        static_assert(trampoline_live_scope(true,true,PadContext::gameplay,
                      pad_playable_scene_id("ly_20"),true,1));
        static_assert(trampoline_live_scope(true,true,PadContext::gameplay,
                      pad_playable_scene_id("learn_10"),true,1));
        static_assert(!trampoline_live_scope(false,true,PadContext::gameplay,ly,true,1) &&
                      !trampoline_live_scope(true,false,PadContext::gameplay,ly,true,1) &&
                      !trampoline_live_scope(true,true,PadContext::pause_menu,ly,true,1) &&
                      !trampoline_live_scope(true,true,PadContext::gameplay,0,true,1) &&
                      !trampoline_live_scope(true,true,PadContext::gameplay,999u,true,1) &&
                      !trampoline_live_scope(true,true,PadContext::gameplay,ly,false,1) &&
                      !trampoline_live_scope(true,true,PadContext::gameplay,ly,true,0));
        static_assert(TrampolineBounceObservation{true,0}.requested,
                      "personal ID zero is not a request sentinel");
        static_assert(trampoline_trace_near(1600.f,45.f) && trampoline_trace_near(0.f,-45.f) &&
                      !trampoline_trace_near(1601.f,0.f) && !trampoline_trace_near(0.f,46.f) &&
                      !trampoline_trace_near(-1.f,0.f));
        static_assert(!r2fix::authenticate_dc_shell_ride(r2fix::DcShellRideOriginal{}));
        static_assert(!r2fix::authenticate_dc_shell_destroy(r2fix::DcShellDestroyOriginal{}));
        static_assert(!r2fix::authenticate_dc_shell_plane(r2fix::DcShellPlaneOriginal{}));
        static_assert(r2fix::flight_rule_counts_match(r2fix::flight_shell_rule_counts,r2fix::flight_shell_rule_counts));
        static_assert(!r2fix::flight_rule_counts_match(r2fix::rhop_reflex_rule_counts,std::array<unsigned,4>{3,1,2,1}));
        constexpr auto astro=r2fix::pad_playable_scene_id("astro_10");
        static_assert(r2fix::flight_trace_map(r2fix::pad_playable_scene_id("astro_00")) &&
                      r2fix::flight_trace_map(astro) &&
                      r2fix::flight_trace_map(r2fix::pad_playable_scene_id("rhop_10")) &&
                      !r2fix::flight_trace_map(r2fix::pad_playable_scene_id("rodeo_10")) &&
                      !r2fix::flight_trace_map(0u));
        static_assert(r2fix::flight_trace_scope(true,true,true,PadContext::gameplay,astro,true,1) &&
                      !r2fix::flight_trace_scope(false,true,true,PadContext::gameplay,astro,true,1) &&
                      !r2fix::flight_trace_scope(true,false,true,PadContext::gameplay,astro,true,1) &&
                      !r2fix::flight_trace_scope(true,true,false,PadContext::gameplay,astro,true,1) &&
                      !r2fix::flight_trace_scope(true,true,true,PadContext::pause_menu,astro,true,1) &&
                      !r2fix::flight_trace_scope(true,true,true,PadContext::gameplay,astro,false,1) &&
                      !r2fix::flight_trace_scope(true,true,true,PadContext::gameplay,astro,true,0));
        constexpr auto rhop=r2fix::pad_playable_scene_id("rhop_10");
        static_assert(rhop_motor_scope(true,true,PadContext::gameplay,rhop,true,1,true) &&
                      !rhop_motor_scope(false,true,PadContext::gameplay,rhop,true,1,true) &&
                      !rhop_motor_scope(true,false,PadContext::gameplay,rhop,true,1,true) &&
                      !rhop_motor_scope(true,true,PadContext::pause_menu,rhop,true,1,true) &&
                      !rhop_motor_scope(true,true,PadContext::gameplay,astro,true,1,true) &&
                      !rhop_motor_scope(true,true,PadContext::gameplay,rhop,false,1,true) &&
                      !rhop_motor_scope(true,true,PadContext::gameplay,rhop,true,0,true) &&
                      !rhop_motor_scope(true,true,PadContext::gameplay,rhop,true,1,false));
        static_assert(r2fix::FlightTraceState{12,-1,true}==r2fix::FlightTraceState{12,-1,true});
        static_assert(!(r2fix::FlightTraceState{12,-1,false}==r2fix::FlightTraceState{12,-1,true}));
        static_assert(!(r2fix::FlightTraceState{2,1,false}==r2fix::FlightTraceState{2,2,false}));

        constexpr std::array<r2fix::DcPcScriptNode,2> synthetic{{{11,0,1,4},{0,0,0,8}}};
        constexpr auto fingerprint=[] {
            r2fix::HelicopterRuleFingerprint fp{};
            fp.add(11,1,4);fp.add(0,0,8);return fp;
        }();
        static_assert(r2fix::authenticate_shell_rule(synthetic,fingerprint.shape,fingerprint.scalar));
        static_assert(!r2fix::authenticate_shell_rule(synthetic,fingerprint.shape,fingerprint.scalar^1u));
    }
    {
        TrampolineDiscoveryGate scan{};
        TrampolineWorldKey key{13,1,0x10000,0x20000,0x30000,0x40000};
        check(!scan.due(0),"no valid world");
        check(scan.bind(key) && scan.due(0),"new world scans immediately");
        scan.attempted(0,true);
        check(!scan.due(10000) && !scan.bind(key),"complete empty scan is stable");
        key.scene=14;
        check(scan.bind(key) && scan.due(10000),"different scene without context loss");
        scan.attempted(10000,false);
        check(!scan.due(10999) && scan.due(11000),"incomplete scan throttled");
        scan.attempted(11000,false);
        check(scan.due(12000),"third attempt");
        scan.attempted(12000,false);
        check(!scan.due(100000),"bounded failures do not rescan forever");
        key.dynamic=0x50000;
        check(scan.bind(key) && scan.due(100000),"different roots reset budget");
        scan.attempted(100000,true);
        scan.stale(100010);
        check(!scan.due(101009) && scan.due(101010),"stale actor invalidation throttled");
        scan.attempted(101010,true);
        key.ray=0x60000;
        check(scan.bind(key) && scan.due(101011),"new player resets world");
        scan.attempted(101011,true);
        key.device=2;
        check(scan.bind(key) && scan.due(101012),"new owner resets world");
        scan.attempted(101012,true);
        check(scan.bind({}) && !scan.due(101013),"context loss invalidates world");
        check(scan.bind(key) && scan.due(101014),"resume starts fresh scan");
        scan.attempted(0xfffffff0u,false);
        check(!scan.due(0x20u) && scan.due(0x400u),"unsigned scan timer wrap");
        key.inactive=key.dynamic;
        check(scan.bind(key) && !scan.due(0x500u),"aliased roots rejected");
    }
    {
        TrampolineBounceGate gate{};
        auto sample=[&](unsigned tick,int b,float z,std::array<float,3> v) {
            return gate.update({true,tick,b,z,v});
        };
        // Observed Ly_10 sample transitions, including a one-frame delay
        // between a vector change in state 3 and the upward state 26.
        const std::array<float,3> zero{},a{.024f,-1.52f,0.f},b{2.125f,-8.489f,.035f};
        check(!sample(0,2,-8275.0f,zero),"web baseline silent");
        check(!sample(46,2,-8276.668f,zero),"descending next to web silent");
        check(sample(93,26,-8275.635f,a),"bounce with changed web vector");
        check(!sample(139,26,-8274.6f,a),"no repeated bounce during ascent");
        check(!sample(185,2,-8275.0f,a),"new descent");
        check(!sample(231,3,-8276.368f,b),"web vector change while still descending");
        check(sample(277,26,-8275.352f,b),"upward confirmation emits one pulse");
        check(!sample(323,26,-8274.0f,b),"held vector silent");
        check(!sample(369,2,-8275.0f,b),"fall without contact");
        check(!sample(415,3,-8274.0f,b),"ordinary jump silent");
        check(!sample(461,21,-8280.0f,b),"death beside web is not bounce");
        check(!gate.update({}),"context resets web gate");
        check(!sample(507,26,-8274.0f,a),"resume with retained vector is silent");
        check(!sample(553,2,-8275.0f,a),"armed before long gap");
        check(!sample(1000,26,-8274.0f,b),"stale vector transition silent");
        check(!sample(1046,2,-8275.0f,b),"new descent");
        check(!sample(1092,26,-8274.0f,zero),"vector clearing not contact");
    }
    {
        constexpr auto normal=select_rumble_mode(true,false,L"");
        constexpr auto rocket=r2fix::select_dc_reference(19,false,false,true,false,
            normal.crush_enabled(),normal.rocket_enabled(),true);
        constexpr auto disabled=select_rumble_mode(false,false,L"");
        static_assert(!r2fix::select_dc_reference(19,true,true,true,false,
            disabled.crush_enabled(),disabled.rocket_enabled(),true).output.valid);
        static_assert(rocket.behaviour==19 && rocket.output.valid &&
            rocket.output.low==11770 && rocket.output.high==6954 && rocket.output.duration_ms==750);
        static_assert(!r2fix::select_dc_reference(19,true,true,true,false,true).output.valid);
        static_assert(!r2fix::select_dc_reference(19,true,true,true,true,true,true).output.valid);
        static_assert(!r2fix::authenticate_dc_rocket(r2fix::DcRocketOriginal{}));
        r2fix::DcHelicopterReference ref{};
        auto decision=ref.update(true,31,1,19,rocket.output,100,19);
        check(decision.start && !decision.stop,"rocket entry");
        ref.attempted(rocket.output,100,true);
        check(!ref.update(true,31,1,19,rocket.output,699,19).start,"rocket renewal bounded");
        check(ref.update(true,31,1,19,rocket.output,700,19).start,"rocket renewal");
        check(ref.update(true,31,1,0,{},701,-1).stop,"rocket exit stops");
        check(!ref.update(false,31,1,19,rocket.output,702,19).start,"rocket unauthenticated");
    }
    {
        constexpr auto seat=select_dc_reference(25,false,false,true,false,false,false,true,true);
        static_assert(seat.behaviour==25 && seat.output.valid &&
                      seat.output.low==6688 && seat.output.high==2674 && seat.output.duration_ms==750);
        static_assert(!select_dc_reference(25,true,true,true,false,true,true,true,false).output.valid);
        static_assert(!select_dc_reference(25,true,true,true,true,true,true,true,true).output.valid);
        static_assert(!select_dc_reference(0,false,false,true,false,false,false,true,true).output.valid);
        static_assert(!authenticate_dc_seat(DcSeatOriginal{}));
        DcHelicopterReference ref{};
        const auto scene=pad_playable_scene_id("seat_10");
        auto decision=ref.update(true,scene,1,25,seat.output,100,25);
        check(decision.start && !decision.stop,"seat entry");
        ref.attempted(seat.output,100,true);
        check(!ref.update(true,scene,1,25,seat.output,699,25).start,"seat bounded renewal");
        check(ref.update(true,scene,1,25,seat.output,700,25).start,"seat renewal");
        ref.attempted(seat.output,700,true);
        check(ref.update(true,scene,1,0,{},701,-1).stop,"seat exit stops");
        check(!ref.update(false,scene,1,25,seat.output,702,25).start,"seat unauthenticated");
        check(ref.update(true,scene,1,25,seat.output,703,25).start,"seat reentry");
        ref.attempted(seat.output,703,true);
        check(ref.update(false,scene,1,25,seat.output,704,25).stop,"seat loss of eligibility stops");
        check(ref.update(true,scene,1,25,seat.output,705,25).start,"seat restart");
        ref.attempted(seat.output,705,true);
        const auto switched=ref.update(true,scene,2,25,seat.output,706,25);
        check(switched.stop && switched.start,"seat device change discards previous output");
    }
    {
        constexpr auto normal=select_rumble_mode(true,false,L"");
        constexpr auto historical=select_rumble_mode(true,true,L"14");
        constexpr auto disabled=select_rumble_mode(false,false,L"");
        constexpr auto control=select_rumble_mode(true,true,L"23");
        constexpr auto crush=r2fix::select_dc_reference(17,false,false,true,false,
            normal.crush_enabled(),normal.rocket_enabled(),true);
        constexpr auto previous=r2fix::select_dc_reference(17,false,false,true,false,historical.crush_enabled());
        static_assert(crush.output.low==previous.output.low && crush.output.high==previous.output.high &&
            crush.output.duration_ms==previous.output.duration_ms);
        static_assert(!r2fix::select_dc_reference(17,true,true,true,false,
            disabled.crush_enabled(),disabled.rocket_enabled(),true).output.valid);
        static_assert(!r2fix::select_dc_reference(17,true,true,true,false,
            control.crush_enabled(),control.rocket_enabled(),true).output.valid);
        static_assert(!r2fix::select_dc_reference(17,true,true,true,true,
            normal.crush_enabled(),normal.rocket_enabled(),true).output.valid);
        static_assert(!r2fix::select_dc_reference(17,true,true,true,false,false,
            normal.rocket_enabled(),true).output.valid);
        static_assert(crush.behaviour==17 && crush.output.valid &&
            crush.output.low==35577 && crush.output.high==29958 && crush.output.duration_ms==750);
        static_assert(r2fix::select_dc_reference(17,true,true,true,false).behaviour==-1);
        static_assert(r2fix::select_dc_reference(17,true,true,true,true,true).behaviour==-1);
        static_assert(r2fix::select_dc_reference(39,false,true,true,false,true).output.high==65535);
        static_assert(r2fix::select_dc_reference(4,true,true,true,false,true).output.low==15247);
        static_assert(!r2fix::authenticate_dc_crush(r2fix::DcCrushOriginal{}));
        r2fix::DcHelicopterReference ref{};
        auto decision=ref.update(true,8,1,17,crush.output,100,17);
        check(decision.start && !decision.stop,"crush entry");
        ref.attempted(crush.output,100,true);
        check(!ref.update(true,8,1,17,crush.output,699,17).start,"crush renewal bounded");
        check(ref.update(true,8,1,17,crush.output,700,17).start,"crush renewal");
        check(ref.update(true,8,1,0,{},701,-1).stop,"crush exit stops");
        check(!ref.update(false,8,1,17,crush.output,702,17).start,"crush unauthenticated");
    }
    {
        check(direct_level_name("Bast_22")=="bast_22","direct map canonicalization");
        check(direct_level_name("bast_20")=="bast_20","direct map section 3");
        check(direct_level_name("../bast_22").empty(),"path rejected");
        check(direct_level_name("unknown").empty(),"unknown map rejected");
        check(direct_level_name("learn_10").empty() && direct_level_name("ball").empty(),"special maps excluded");
        const auto early=direct_level_powers("learn_31");
        check(!early.grapple && !early.charge && !direct_level_powers("bast_22").grapple,"first-visit Fairy Glade powers unchanged");
        const auto after_ly=direct_level_powers("Learn_60");
        check(after_ly.grapple && !after_ly.charge,"grapple acquired before Fairy Glade phase five");
        for(auto map:{"ski_10","ly_10","glob_30","glob_10"}) {
            const auto v=direct_level_powers(map);
            check(v.grapple && !v.charge,"first power only before Canopy gift");
        }
        for(auto map:{"Glob_20","nave_10","bast_10","learn_40","ly_20","rhop_10"}) {
            const auto v=direct_level_powers(map);
            check(v.grapple && v.charge,"late-map powers follow story order, not file-name order");
        }
        check(!direct_level_powers("bonux").grapple && !direct_level_powers("ball").charge &&
              !direct_level_powers("not-a-map").grapple,"bonus/excluded/unknown not modified");
        check(direct_power_grant(0x80000004u,kDirectGrappleBit,true)==0x80000044u &&
              direct_power_grant(0x80400000u,kDirectChargeBit,true)==0x80400000u &&
              direct_power_grant(0x80400000u,kDirectChargeBit,false)==0x80400000u,
              "power grants preserve unrelated and already-set bits, never clear");
        DirectLevelGate gate{};
        check(!gate.update(false,0) && !gate.update(true,10) && !gate.update(true,509),"wait stable menu");
        check(!gate.update(false,510) && !gate.update(true,520),"lost eligibility resets timer");
        check(!gate.update(true,1019) && gate.update(true,1020),"one verified dispatch");
        check(!gate.update(false,1021) && !gate.update(true,2021),"never replay direct launch");
        DirectLevelGate wrap{};
        check(!wrap.update(true,0xffffff00u) && wrap.update(true,244u),"stable tick wrap");
    }
    {
        check(!authenticate_dc_electric(DcElectricOriginal{}),"empty electric rule refused");
        auto e=select_dc_reference(39,true,false,true,false);
        check(!e.output.valid && e.behaviour==-1,"electric requires own fingerprint");
        e=select_dc_reference(39,false,true,true,false);
        check(e.behaviour==39 && e.output.valid && e.output.low==0 &&
              e.output.high==65535 && e.output.duration_ms==750,"original electric strength");
        check(!select_dc_reference(39,true,true,true,true).output.valid,"impact suppresses electric");
        check(!select_dc_reference(17,true,true,true,false).output.valid,"crush requires its own verified rule");
        check(!select_dc_reference(21,true,true,true,false).output.valid,"death not a sustained effect");
        auto h=select_dc_reference(4,true,true,true,false);
        check(h.behaviour==4 && h.output.low==15247 && h.output.high==12839,"helicopter unchanged");
        DcHelicopterReference ref{};
        auto a=ref.update(true,2,1,39,e.output,100,39);
        check(a.start && !a.stop,"electric entry");
        ref.attempted(e.output,100,true);
        a=ref.update(true,2,1,39,e.output,699,39);
        check(!a.start && !a.stop,"electric no redundant renewal");
        a=ref.update(true,2,1,39,e.output,700,39);
        check(a.start,"electric renewal");
        ref.attempted(e.output,700,true);
        a=ref.update(true,2,1,4,h.output,710,4);
        check(a.start,"continuous effect change replaces motor strength");
        ref.attempted(h.output,710,true);
        a=ref.update(true,2,1,21,{},720,-1);
        check(a.stop && !a.start,"continuous effect stops before death");
        a=ref.update(true,2,1,21,{},730,-1);
        check(!a.stop && !a.start,"no stop during impact");
    }
    {
        RumbleDamageGate gate{};
        RumbleHealthSample h{2,100,200,1,1,30,110,2};
        check(!gate.update(h,true),"fatal hit baseline");
        h.hp=0;h.behaviour=14;
        check(!gate.update(h,true),"fatal hit awaits death confirmation");
        check(!gate.update(h,true),"continued fatal hit awaits confirmation");
        h.behaviour=21;
        check(gate.update(h,true) && !gate.update(h,true),"one death pulse on 14 to 21");
        h.behaviour=43;
        check(!gate.update(h,true),"retry silent");
        h.hp=15;h.behaviour=0;
        check(!gate.update(h,true),"respawn silent");
        h.hp=12;h.behaviour=18;
        check(gate.update(h,true),"damage after respawn");
        h.hp=0;h.behaviour=14;
        check(!gate.update(h,true),"second fatal hit");
        h.device=2;h.behaviour=21;
        check(!gate.update(h,true),"pending fatal hit cannot cross controller");
        h.hp=1;h.behaviour=2;
        check(!gate.update(h,true),"heal baseline");
        h.hp=0;h.behaviour=14;
        check(!gate.update(h,true),"fatal hit before context loss");
        check(!gate.update({},true),"context loss clears pending death");
        h.behaviour=21;
        check(!gate.update(h,true),"no replay after context loss");
        RumbleDamageGate zero{};
        h.behaviour=14;
        check(!zero.update(h,true),"zero HP initial baseline");
        h.behaviour=21;
        check(!zero.update(h,true),"zero HP baseline cannot arm death");
        RumbleDamageGate unrelated{};
        h.hp=1;h.behaviour=2;
        check(!unrelated.update(h,true),"unrelated baseline");
        h.hp=0;h.behaviour=14;
        check(!unrelated.update(h,true),"pending fatal hit");
        h.behaviour=43;
        check(!unrelated.update(h,true),"unexpected behaviour clears pending");
        h.behaviour=21;
        check(!unrelated.update(h,true),"no late replay after unrelated state");
    }
    {
        // Owner log 20261224-120101: 12->7 in 1->21, then
        // 7->2 in 2->21. Neither loss exhausts remaining HP.
        RumbleDamageGate gate{}, control{}, standard{};
        constexpr auto enabled=select_rumble_mode(true,false,L"");
        RumbleHealthSample h{5,100,200,1,12,30,110,1};
        check(!standard.update(h,true,enabled.checkpoint_death_enabled()),"standard mode baseline");
        auto water=h;water.hp=7;water.behaviour=21;
        check(standard.update(water,true,enabled.checkpoint_death_enabled()) &&
              !standard.update(water,true,enabled.checkpoint_death_enabled()),
              "standard mode reproduces the validated single checkpoint death pulse");
        check(!gate.update(h,true,true) && !control.update(h,true),"checkpoint death baseline");
        h.hp=7;h.behaviour=21;
        check(gate.update(h,true,true) && !control.update(h,true),"first hazard death only in trial");
        check(!gate.update(h,true,true),"no repeat on death frame");
        h.behaviour=0;
        check(!gate.update(h,true,true),"respawn silent");
        h.behaviour=2;
        check(!gate.update(h,true,true),"resume gameplay silent");
        h.hp=2;h.behaviour=21;
        check(gate.update(h,true,true),"second hazard death with HP remaining");
        h.hp=0;
        check(!gate.update(h,true,true),"no duplicate if same death state reaches zero");
        h.hp=15;h.behaviour=0;
        check(!gate.update(h,true,true),"new life silent");
        h.hp=12;h.behaviour=18;
        check(gate.update(h,true,true),"ordinary damage retained");
        h.behaviour=21;
        check(!gate.update(h,true,true),"death state without new loss silent");
        h.hp=10;
        check(!gate.update(h,true,true),"already in death state: no positive-HP replay");
        h.behaviour=1;
        check(!gate.update(h,true,true),"return to gameplay silent");
        h.hp=0;h.behaviour=21;
        check(gate.update(h,true,true) && !gate.update(h,true,true),"normal fatal edge retained");
        h.hp=15;h.behaviour=1;
        check(!gate.update(h,true,true),"reset after true death");
        h.hp=10;h.behaviour=21;h.device=2;
        check(!gate.update(h,true,true),"new controller cannot inherit environmental death");
        h.hp=15;h.behaviour=1;
        check(!gate.update(h,true,true),"new controller baseline");
        h.hp=10;h.behaviour=21;h.scene=6;
        check(!gate.update(h,true,true),"scene transition cannot trigger environmental death");
        check(!gate.update({},true,true),"context loss clears history");
        h.hp=5;
        check(!gate.update(h,true,true),"no replay on resume");
        RumbleDamageGate zero_only{};
        h.hp=10;h.behaviour=1;
        check(!zero_only.update(h,false,true),"checkpoint flag alone baseline");
        h.hp=5;h.behaviour=21;
        check(!zero_only.update(h,false,true),"checkpoint flag requires death policy");
    }
    {
        // Ly_10 log 20261225-075547: three deaths in native state 21,
        // with health remaining 12/30. No scene-specific exception.
        RumbleDamageGate gate{}, historical{};
        for(unsigned scene : {1u, 13u, 27u}) {
            RumbleHealthSample h{scene,100,200,1,12,30,110,2};
            check(!gate.update(h,true,true,true) && !historical.update(h,true,true),"native-state death baseline");
            h.behaviour=21;
            check(gate.update(h,true,true,true) && !historical.update(h,true,true),"death without HP loss");
            check(!gate.update(h,true,true,true),"held death state silent");
            h.hp=0;
            check(!gate.update(h,true,true,true),"HP loss later in the same death silent");
            h.behaviour=43;
            check(!gate.update(h,true,true,true),"death fade silent");
            h.behaviour=44;
            check(!gate.update(h,true,true,true),"death fade bis silent");
            h.behaviour=21;
            check(!gate.update(h,true,true,true),"fade re-entry silent");
            h.behaviour=0;h.hp=12;
            check(!gate.update(h,true,true,true),"respawn silent");
            h.behaviour=2;
            check(!gate.update(h,true,true,true),"normal jump silent");
            h.behaviour=21;
            check(gate.update(h,true,true,true),"second death without HP loss");
            check(!gate.update({},true,true,true),"context loss silent");
            check(!gate.update(h,true,true,true),"no replay on resuming in death");
            h.behaviour=1;
            check(!gate.update(h,true,true,true),"new life");
            h.behaviour=21;h.device=2;
            check(!gate.update(h,true,true,true),"no replay for new controller");
            h.behaviour=1;
            check(!gate.update(h,true,true,true),"new owner gameplay");
            h.behaviour=21;h.scene=scene+100;
            check(!gate.update(h,true,true,true),"no replay on scene change");
        }
        RumbleDamageGate disabled{};
        RumbleHealthSample h{13,100,200,1,12,30,110,2};
        check(!disabled.update(h,false,true,true),"death disabled baseline");
        h.behaviour=21;
        check(!disabled.update(h,false,true,true),"native-state detection obeys disabled death");
    }
    {
        static_assert(boundary_model_shape(6,1,1));
        static_assert(!boundary_model_shape(5,1,1) && !boundary_model_shape(6,2,1));
        static_assert(boundary_flag_layout(57,9,56,0));
        static_assert(!boundary_flag_layout(57,9,55,0) && !boundary_flag_layout(57,9,56,1));
        static_assert(!authenticate_boundary_rules(BoundaryDeactivateRule{},BoundaryRespawnRule{}));
        static_assert(boundary_death_active(10,4,1));
        static_assert(!boundary_death_active(10,3,1) && !boundary_death_active(10,4,0) &&
                      !boundary_death_active(2,4,1) && !boundary_death_active(10,4,2));
        // Reproduce the observed normal jump -> disabled -> init -> init
        // suite -> control sequence, including delayed producer confirmation.
        for(unsigned scene : {1u,13u,27u}) {
            RumbleDamageGate gate{},historical{};
            RumbleHealthSample h{scene,100,200,1,12,30,110,2};
            check(!gate.update(h,true,true,true) && !historical.update(h,true,true),"boundary baseline");
            h.behaviour=10;
            check(!gate.update(h,true,true,true),"plain disabled state silent");
            check(!historical.update(h,true,true,false,true),"historical mode unchanged");
            check(gate.update(h,true,true,true,true),"authenticated delayed boundary death");
            check(!gate.update(h,true,true,true),"sample gap silent");
            check(!gate.update(h,true,true,true,true),"pending native flag silent");
            h.behaviour=21;
            check(!gate.update(h,true,true,true),"death state in same episode silent");
            h.behaviour=0;
            check(!gate.update(h,true,true,true),"checkpoint init silent");
            h.behaviour=45;
            check(!gate.update(h,true,true,true),"checkpoint init suite silent");
            h.behaviour=2;
            check(!gate.update(h,true,true,true),"new life silent");
            h.behaviour=10;
            check(gate.update(h,true,true,true,true),"second boundary death");
            check(!gate.update({},true,true,true),"context loss silent");
            check(!gate.update(h,true,true,true,true),"no replay on return in boundary death");
            h.behaviour=2;
            check(!gate.update(h,true,true,true),"ordinary gameplay silent");
            h.behaviour=10;h.device=2;
            check(!gate.update(h,true,true,true,true),"no replay on controller change");
            check(!gate.update(h,true,true,true,true),"no delayed replay for new controller");
            h.behaviour=2;
            check(!gate.update(h,true,true,true),"control restored");
            h.behaviour=10;
            check(!gate.update(h,true,true,true),"ordinary disabled transition");
            h.behaviour=2;
            check(!gate.update(h,true,true,true),"ordinary disabled exit");
            h.behaviour=10;
            check(gate.update(h,true,true,true,true),"ordinary disabled transition does not prevent real death");
        }
        RumbleDamageGate disabled{};
        RumbleHealthSample h{13,100,200,1,12,30,110,2};
        check(!disabled.update(h,false,true,true),"boundary death disabled baseline");
        h.behaviour=10;
        check(!disabled.update(h,false,true,true,true),"disabled boundary death silent");
    }
    {
        static_assert(remaining_model_shape(remaining_contact_models[0],6,{1,1,1,2,1,2}) &&
                      remaining_model_shape(remaining_contact_models[1],7,{1,1,1,1,1,2,1}) &&
                      remaining_model_shape(remaining_contact_models[2],9,{1,1,0,2,1,1,2,1,1}));
        static_assert(!remaining_model_shape(remaining_contact_models[0],6,{1,1,1,1,1,2}) &&
                      !remaining_model_shape(remaining_contact_models[2],9,{1,1,1,2,1,1,2,1,1}));
        static_assert(remaining_dsg_layout(remaining_contact_models[0],113,12,0x07e3fe5au) &&
                      !remaining_dsg_layout(remaining_contact_models[0],113,12,0u) &&
                      !remaining_dsg_layout(remaining_contact_models[0],112,12,0x07e3fe5au) &&
                      !remaining_dsg_layout(remaining_contact_models[0],113,11,0x07e3fe5au));
        static_assert(contact_transition_target(0x10018u,0x10000u,6)==2u &&
                      contact_transition_target(0x10019u,0x10000u,6)==0xffffffffu &&
                      contact_transition_target(0x10048u,0x10000u,6)==0xffffffffu &&
                      contact_transition_target(0xffffu,0x10000u,6)==0xffffffffu);
        {
            // Synthetic rule, not game data. Relocated local target retains
            // fingerprint, changed behaviour/shape/scalar/terminator fails.
            std::array<DcPcScriptNode,3> nodes{{{7,0,1,4},{0x10018u,0,2,28},{0,0,0,8}}};
            HelicopterRuleFingerprint fp{};
            for(auto n:nodes)check(fp.add(n.value,n.depth,n.type),"synthetic contact fingerprint");
            auto hash=contact_hash_word(contact_hash_word(2166136261u,1),2);
            const ContactRuleFingerprint spec{3,fp.shape,fp.scalar,hash};
            check(remaining_rule_matches(spec,nodes.data(),3,0x10000,6),"contact model rule accepted");
            nodes[1].value=0x20018u;
            check(remaining_rule_matches(spec,nodes.data(),3,0x20000,6),"contact rule relocation stable");
            nodes[1].value=0x20024u;
            check(!remaining_rule_matches(spec,nodes.data(),3,0x20000,6),"wrong transition rejected");
            nodes[1].value=0x20018u;nodes[0].value=8;
            check(!remaining_rule_matches(spec,nodes.data(),3,0x20000,6),"scalar mismatch rejected");
            nodes[0].value=7;nodes[2].value=1;
            check(!remaining_rule_matches(spec,nodes.data(),3,0x20000,6),"bad terminator rejected");
            nodes[2].value=0;
            check(!remaining_rule_matches(spec,nodes.data(),2,0x20000,6),"short rule rejected");
        }
        static_assert(climbing_wall_attachment_contact(true,0x00010004u,27,0,0,0) &&
                      !climbing_wall_attachment_contact(false,0x00010004u,27,0,0,0) &&
                      !climbing_wall_attachment_contact(true,0x00000004u,27,0,0,0) &&
                      !climbing_wall_attachment_contact(true,0x00010000u,27,0,0,0) &&
                      !climbing_wall_attachment_contact(true,0x00010005u,27,0,0,0) &&
                      !climbing_wall_attachment_contact(true,0x00010014u,27,0,0,0) &&
                      !climbing_wall_attachment_contact(true,0x80010004u,27,0,0,0) &&
                      !climbing_wall_attachment_contact(true,0x00010004u,24,0,0,0) &&
                      !climbing_wall_attachment_contact(true,0x00010004u,27,-1,-1,-1) &&
                      !climbing_wall_attachment_contact(true,0x00010004u,27,0,1,0) &&
                      !climbing_wall_attachment_contact(true,0x00010004u,27,0,0,1));
        static_assert(select_climbing_wall_contact(true,true,26,5).continuous &&
                      select_climbing_wall_contact(true,true,26,5).personal==26 &&
                      !select_climbing_wall_contact(true,true,26,1).continuous &&
                      !select_climbing_wall_contact(true,true,26,2).continuous &&
                      !select_climbing_wall_contact(true,true,26,3).continuous &&
                      !select_climbing_wall_contact(true,true,26,4).continuous &&
                      !select_climbing_wall_contact(false,true,26,5).continuous &&
                      !select_climbing_wall_contact(true,false,26,5).continuous);
        static_assert(climbing_wall_contact_output.low==18724 && climbing_wall_contact_output.high==0 &&
                      climbing_wall_contact_output.duration_ms==750);
        {
            DcHelicopterReference wall_delivery{};
            const auto update=[&](bool attached,int behaviour,unsigned now) {
                const auto observation=select_climbing_wall_contact(attached,true,26,behaviour);
                return wall_delivery.update_active(true,13,1,observation.continuous,
                                                   climbing_wall_contact_output,now);
            };
            auto action=update(true,2,100);
            check(!action.start && !action.stop,"climbing wall before motion is silent");
            action=update(true,5,334);
            check(action.start && !action.stop,"climbing wall movement starts");
            wall_delivery.attempted(climbing_wall_contact_output,334,true);
            action=update(true,5,934);
            check(action.start && !action.stop,"climbing wall watchdog renewal");
            wall_delivery.attempted(climbing_wall_contact_output,934,true);
            action=update(false,5,950);
            check(action.stop && !action.start,"climbing wall detachment stops during movement");
            action=update(true,5,966);
            check(action.start && !action.stop,"climbing wall reattachment restarts");
            wall_delivery.attempted(climbing_wall_contact_output,966,true);
            action=update(true,4,982);
            check(action.stop && !action.start,"climbing wall motion end stops");
        }
        constexpr auto bastion=RemainingSupportModel::bastion,bridge=RemainingSupportModel::bridge;
        static_assert(remaining_support_contact(bastion,true,0x00010001u,2,0,0,0) &&
                      remaining_support_contact(bastion,true,0x00010001u,36,1,1,1) &&
                      remaining_support_contact(bastion,true,0x00010001u,1,0,0,0) &&
                      remaining_support_contact(bastion,true,0x00010005u,36,0,0,0) &&
                      remaining_support_contact(bastion,true,0x00010005u,36,0,-1,0) &&
                      remaining_support_contact(bridge,true,0x00010001u,36,0,0,0));
        static_assert(!remaining_support_contact(bastion,false,0x00010001u,2,0,0,0) &&
                      !remaining_support_contact(bastion,true,0x00000001u,2,0,0,0) &&
                      !remaining_support_contact(bastion,true,0x00010000u,2,0,0,0) &&
                      !remaining_support_contact(bastion,true,0x00010004u,2,0,0,0) &&
                      !remaining_support_contact(bastion,true,0x00010011u,2,0,0,0) &&
                      !remaining_support_contact(bastion,true,0x80010005u,2,0,0,0) &&
                      !remaining_support_contact(bastion,true,0x00010005u,24,0,0,0) &&
                      !remaining_support_contact(bastion,true,0x00010005u,26,0,0,0) &&
                      !remaining_support_contact(bastion,true,0x00010005u,10,0,0,0) &&
                      !remaining_support_contact(bastion,true,0x00010005u,2,-1,-1,-1) &&
                      !remaining_support_contact(bastion,true,0x00010005u,2,0,1,0) &&
                      !remaining_support_contact(bastion,true,0x00010005u,2,0,0,1) &&
                      !remaining_support_contact(bastion,true,0x00010005u,2,0,-1,-1) &&
                      !remaining_support_contact(bastion,true,0x00010001u,2,0,-1,0) &&
                      !remaining_support_contact(bridge,true,0x00010005u,2,0,0,0) &&
                      !remaining_support_contact(bridge,true,0x00010001u,2,0,-1,0) &&
                      !remaining_support_contact(RemainingSupportModel::none,true,0x00010001u,2,0,0,0));
        static_assert(remaining_support_active(bastion,2) &&
                      !remaining_support_active(bastion,0) && !remaining_support_active(bastion,1) &&
                      !remaining_support_active(bastion,3) && !remaining_support_active(bastion,4) &&
                      !remaining_support_active(bastion,5) && !remaining_support_active(bastion,6));
        static_assert(remaining_support_active(bridge,5) && remaining_support_active(bridge,6) &&
                      remaining_support_active(bridge,7) && !remaining_support_active(bridge,8) &&
                      !remaining_support_active(bridge,4) && !remaining_support_active(bridge,3) &&
                      !remaining_support_active(bridge,2) && !remaining_support_active(bridge,1) &&
                      !remaining_support_active(bridge,0) && !remaining_support_active(RemainingSupportModel::none,2));
        static_assert(select_remaining_support(bastion,true,true,74,2).continuous &&
                      select_remaining_support(bridge,true,true,43,6).personal==43 &&
                      select_remaining_support(bridge,true,true,43,6).model==bridge &&
                      !select_remaining_support(bastion,false,true,74,2).continuous &&
                      !select_remaining_support(bridge,true,false,43,6).continuous &&
                      !select_remaining_support(bridge,true,true,43,4).continuous);
        static_assert(remaining_support_output.low==18724 && remaining_support_output.high==0 &&
                      remaining_support_output.duration_ms==750);
        {
            DcHelicopterReference delivery{};
            const auto update=[&](RemainingSupportModel model,bool attached,int behaviour,unsigned now) {
                const auto observation=select_remaining_support(model,attached,true,43,behaviour);
                return delivery.update_active(true,13,1,observation.continuous,
                                             remaining_support_output,now);
            };
            auto action=update(bastion,false,2,100);
            check(!action.start && !action.stop,"remote bastion activation is silent");
            action=update(bastion,true,2,200);
            check(action.start && !action.stop,"current bastion support starts");
            delivery.attempted(remaining_support_output,200,true);
            action=update(bastion,true,2,800);
            check(action.start && !action.stop,"bastion support renews");
            delivery.attempted(remaining_support_output,800,true);
            action=update(bastion,false,2,816);
            check(action.stop && !action.start,"bastion jump stops");
            action=update(bridge,false,7,900);
            check(!action.start && !action.stop,"remote bridge activation stays silent");
            action=update(bridge,true,6,1000);
            check(action.start && !action.stop,"crossing moving bridge starts");
            delivery.attempted(remaining_support_output,1000,true);
            action=update(bridge,true,5,1600);
            check(action.start && !action.stop,"bridge final motion phase renews");
            delivery.attempted(remaining_support_output,1600,true);
            action=update(bridge,true,4,1616);
            check(action.stop && !action.start,"bridge motion end stops even on support");
        }
        {
            // Alternating native ground/ground+wall reports from the
            // owner's bastion contact. No motor stop/restart on wall bits.
            DcHelicopterReference delivery{};
            const auto update=[&](bool grounded,std::uint32_t surface,int player_b,int obstacle,unsigned now) {
                const bool supported=remaining_support_contact(bastion,grounded,surface,player_b,0,obstacle,0);
                const auto observation=select_remaining_support(bastion,supported,true,74,2);
                return delivery.update_active(true,13,1,observation.continuous,remaining_support_output,now);
            };
            auto action=update(true,0x00010001u,36,0,100);
            check(action.start && !action.stop,"bastion initial support");
            delivery.attempted(remaining_support_output,100,true);
            for(unsigned i=1;i<=16;++i) {
                const auto surface=i%2?0x00010005u:0x00010001u;
                const int obstacle=i%2?-1:0;
                action=update(true,surface,36,obstacle,100+31*i);
                check(!action.stop && !action.start,"simultaneous wall contact preserves continuous bastion support");
            }
            action=update(true,0x00010005u,36,-1,716);
            check(action.start && !action.stop,"mixed-contact bastion renews normally");
            delivery.attempted(remaining_support_output,716,true);
            action=update(false,0,24,0,732);
            check(action.stop && !action.start,"actual bastion departure stops without grace period");
        }
        static_assert(pontoon_model_shape(3,{2,1,1}) && !pontoon_model_shape(4,{2,1,1}) &&
                      !pontoon_model_shape(3,{1,2,1}));
        static_assert(pontoon_dsg_layout(1,1,0,2) && !pontoon_dsg_layout(4,1,0,2) &&
                      !pontoon_dsg_layout(1,2,0,2) && !pontoon_dsg_layout(1,1,1,2) &&
                      !pontoon_dsg_layout(1,1,0,5));
        static_assert(!authenticate_pontoon_rules(PontoonIdleRule{},PontoonActivationRule{},
                                                PontoonMotionRule{},PontoonResetRule{}));
        static_assert(select_rumble_mode(true,false,L"").pontoon_enabled() &&
                      !select_rumble_mode(false,false,L"").pontoon_enabled() &&
                      !select_rumble_mode(true,true,L"22").pontoon_enabled());
        static_assert(pontoon_support_contact(true,0x00010001u,36,0,0,0) &&
                      pontoon_support_contact(true,0x00010001u,2,1,1,1) &&
                      pontoon_support_contact(true,0x00010001u,1,1,1,1));
        static_assert(!pontoon_support_contact(false,0x00010001u,2,0,0,0) &&
                      !pontoon_support_contact(true,0x00010000u,2,0,0,0) &&
                      !pontoon_support_contact(true,0x00000001u,2,0,0,0) &&
                      !pontoon_support_contact(true,0x80010001u,2,0,0,0) &&
                      !pontoon_support_contact(true,0x00010011u,2,0,0,0) &&
                      !pontoon_support_contact(true,0x00010001u,21,0,0,0) &&
                      !pontoon_support_contact(true,0x00010001u,10,0,0,0) &&
                      !pontoon_support_contact(true,0x00010001u,2,-1,-1,-1) &&
                      !pontoon_support_contact(true,0x00010001u,2,0,1,0) &&
                      !pontoon_support_contact(true,0x00010001u,2,0,0,1));
        static_assert(select_pontoon_contact(true,true,37,1).continuous &&
                      select_pontoon_contact(true,true,37,2).continuous &&
                      select_pontoon_contact(true,true,37,2).personal==37 &&
                      !select_pontoon_contact(true,true,37,0).continuous &&
                      !select_pontoon_contact(true,true,37,3).continuous &&
                      !select_pontoon_contact(false,true,37,2).continuous &&
                      !select_pontoon_contact(true,false,37,2).continuous);
        static_assert(pontoon_contact_output.low==25679 && pontoon_contact_output.high==2407 &&
                      pontoon_contact_output.duration_ms==750);
        {
            DcHelicopterReference pontoon_delivery{};
            auto action=pontoon_delivery.update_active(true,13,1,true,pontoon_contact_output,100);
            check(action.start && !action.stop,"pontoon contact starts");
            pontoon_delivery.attempted(pontoon_contact_output,100,true);
            action=pontoon_delivery.update_active(true,13,1,true,pontoon_contact_output,700);
            check(action.start && !action.stop,"pontoon continuous watchdog renewal");
            pontoon_delivery.attempted(pontoon_contact_output,700,true);
            action=pontoon_delivery.update_active(true,13,1,false,pontoon_contact_output,716);
            check(action.stop && !action.start,"pontoon release stops immediately");
        }
        static_assert(net_model_shape(4,{1,1,1,2}) && !net_model_shape(9,{1,1,1,2}) &&
                      !net_model_shape(4,{1,1,1,1}));
        static_assert(net_dsg_layout(32,4,{0,5,4,5,8,11,20,11}) &&
                      !net_dsg_layout(32,4,{0,5,4,5,8,11,20,5}) &&
                      !net_dsg_layout(30,4,{0,5,4,5,8,11,20,11}) &&
                      !net_dsg_layout(32,9,{0,5,4,5,8,11,20,11}));
        static_assert(!authenticate_net_rules(NetIdleRule{},NetActivationRule{},NetInactiveRule{},
                                               NetMovingRule{},NetAuxiliaryRule{}));
        static_assert(net_attachment_contact(true,0x00010010u,31,0,0));
        static_assert(!net_attachment_contact(true,0x00010000u,31,0,0) &&
                      !net_attachment_contact(true,0x00010011u,31,0,0) &&
                      !net_attachment_contact(true,0x80010010u,31,0,0) &&
                      !net_attachment_contact(false,0x00010010u,31,0,0));
        static_assert(!net_attachment_contact(true,0x00010010u,26,0,0) &&
                      !net_attachment_contact(true,0x00010010u,2,0,0) &&
                      !net_attachment_contact(true,0x00010010u,31,-1,-1) &&
                      !net_attachment_contact(true,0x00010010u,31,0,1));
        static_assert(select_net_contact(true,true,47,3).continuous &&
                      select_net_contact(true,true,47,3).personal==47 &&
                      !select_net_contact(true,true,47,1).continuous &&
                      !select_net_contact(true,true,47,2).continuous &&
                      !select_net_contact(false,true,47,3).continuous &&
                      !select_net_contact(true,false,47,3).continuous);
        static_assert(net_contact_output.low==18724 && net_contact_output.high==0 &&
                      net_contact_output.duration_ms==750);
        // Crossing adjacent active nets keeps one continuous motor route;
        // a genuinely lost contact cancels, including a stale obstacle.
        DcHelicopterReference delivery{};
        auto attached=select_net_contact(true,true,47,3);
        auto action=delivery.update_active(true,33,1,attached.continuous,net_contact_output,100);
        check(action.start && !action.stop,"net adhesion starts shared continuous route");
        delivery.attempted(net_contact_output,100,true);
        attached=select_net_contact(true,true,48,3);
        action=delivery.update_active(true,33,1,attached.continuous,net_contact_output,200);
        check(!action.stop && !action.start,"adjacent active net does not restart before refresh");
        action=delivery.update_active(true,33,1,attached.continuous,net_contact_output,700);
        check(action.start && !action.stop,"active net renews after 600 ms");
        delivery.attempted(net_contact_output,700,true);
        action=delivery.update_active(true,33,1,false,net_contact_output,720);
        check(action.stop && !action.start,"attachment loss stops immediately");
    }
    {
        static_assert(plank_model_shape(9,1,1,1));
        static_assert(!plank_model_shape(8,1,1,1) && !plank_model_shape(9,2,1,1));
        static_assert(plank_dsg_layout(30,9,29,0,28,0));
        static_assert(!plank_dsg_layout(30,9,28,0,29,0) && !plank_dsg_layout(30,9,29,1,28,0));
        static_assert(!authenticate_plank_rules(PlankStartRule{},PlankBreakRule{},PlankActivationRule{}));
        static_assert(plank_report_flags(0x4087u) && !plank_report_flags(0x87u) &&
                      !plank_report_flags(0x4000u));
        std::array<std::uint32_t,plank_report_word_count> words{};
        words[0]=4;words[1]=0x10001;words[11]=0x10000;words[21]=0x20000;
        words[31]=0x30000;words[41]=0x40000;
        const auto report=decode_plank_contact_report(words);
        check(report.valid && report.grounded() && report.surface==0x10001 &&
              report.previous_surface==4 && report.ground==0x20000 && report.obstacle==0x10000 &&
              report.wall==0x30000 && report.character==0x40000,"physics report pointer fields");
        words[1]=4;
        check(!decode_plank_contact_report(words).grounded(),"stale ground pointer without ground bit");
        words[1]=0x80000001u;
        check(!decode_plank_contact_report(words).valid && !decode_plank_contact_report(words).grounded(),
              "collision error bit invalidates report");
        words[1]=1;words[21]=0;
        check(!decode_plank_contact_report(words).grounded(),"missing support pointer");
        PlankTraceGate gate{};
        check(gate.update({1,false}),"plank baseline");
        check(!gate.update({1,false}),"quiet actor silent");
        check(gate.update({6,true}) && gate.previous().ground_contact,"contact and activation");
        check(gate.update({5,true}),"new behavior with retained contact");
        check(!gate.update({5,true}),"stable standing silent");
        check(gate.update({5,false}),"contact exit");
        check(gate.update({3,false}),"remote break still logged, not a motor request");
        check(!gate.update({-1,false}),"invalid state clears baseline");
        check(gate.update({0,false}),"new baseline after invalid data");
    }
    {
        static_assert(plank_contact_output.low==18724 && plank_contact_output.high==0 &&
                      plank_contact_output.duration_ms==750);
        static_assert(plank_rupture_output.low>plank_contact_output.low &&
                      plank_rupture_output.high>0 && plank_rupture_ms==250);
        static_assert(!plank_active_behaviour(0) && !plank_active_behaviour(1) &&
                      !plank_active_behaviour(8) && plank_active_behaviour(3) &&
                      plank_active_behaviour(5) && plank_active_behaviour(7));
        constexpr std::uint32_t a=0x10000,b=0x20000;
        PlankMotorGate gate{};
        auto poll=[&](unsigned tick,bool contact,std::uint32_t actor,int state,int ray=36) {
            return gate.update(contact,actor,0u,state,ray,tick);
        };
        check(!poll(100,true,a,0).continuous,"stationary plank quiet");
        check(!poll(120,true,a,1).continuous,"waiting plank quiet");
        check(poll(140,true,a,5).continuous,"verified active plank standing feedback");
        check(!poll(160,false,a,5).continuous,"jump or wall-only contact stops");
        check(poll(180,true,a,3).continuous,"standing on cracking plank");
        const auto rupture=poll(195,true,a,4);
        check(rupture.rupture && rupture.continuous && rupture.personal==0u,
              "native 3 to 4 on same support produces one stronger event");
        check(!poll(212,true,a,4).rupture,"no duplicate on held state");
        check(poll(230,true,a,7).continuous,"falling plank still supporting Rayman");
        poll(250,true,a,3);
        check(!poll(265,false,a,4).rupture,"jumped away before rupture");
        check(!poll(282,true,a,4).rupture,"no replay on re-entry");
        poll(300,true,a,3);
        check(!poll(316,true,b,4).rupture,"different adjacent plank cannot break from old observation");
        poll(330,true,a,3);
        check(!poll(450,true,a,4).rupture,"stale 3 to 4 edge rejected");
        poll(470,true,a,3);
        check(!poll(485,true,a,4,21).continuous && !poll(500,true,a,4,21).rupture,
              "death state suppresses all plank feedback");
        check(!poll(520,true,a,4,45).continuous,"respawn state silent");
        check(!poll(536,true,a,4).rupture,"no replay on returning to gameplay");
        poll(550,true,a,3);
        gate={};
        check(!poll(565,true,a,4).rupture,"world reset suppresses rupture replay");
        // Shared continuous route: cancel before the finite rupture; no
        // repeated stops while it owns the motor; renew after its window.
        DcHelicopterReference ref{};
        const auto low=plank_contact_output;
        check(ref.update_active(true,1,7,true,low,100).start,"plank starts in shared route");
        ref.attempted(low,100,true);
        check(!ref.update_active(true,1,7,true,low,699).start,"plank no redundant refresh");
        check(ref.update_active(true,1,7,true,low,700).start,"plank 600ms refresh");
        ref.attempted(low,700,true);
        check(ref.update_active(true,1,7,false,{},710).stop,"stop before rupture priority");
        check(!ref.update_active(true,1,7,false,{},750).stop,"no stop during finite pulse");
        check(ref.update_active(true,1,7,true,low,960).start,"resume if still standing");
        ref.attempted(low,960,true);
        check(ref.update_active(false,1,7,false,{},970).stop,"invalidated support stops");
    }
    {
        RumbleImpactPriority priority{};
        check(!priority.blocks(true,2,1,100),"idle priority");
        priority.begin(2,1,100,250);
        check(priority.blocks(true,2,1,349),"damage owns motors");
        check(!priority.blocks(true,2,1,350),"damage expires");
        priority.begin(2,1,400,500);
        check(priority.blocks(true,2,1,899),"death owns motors");
        check(!priority.blocks(true,2,1,900),"death expires");
        priority.begin(2,1,1000,500);
        check(!priority.blocks(true,2,2,1001),"controller switch cancels priority");
        priority.begin(2,1,1000,500);
        check(!priority.blocks(true,3,1,1001),"scene switch cancels priority");
        priority.begin(2,1,1000,500);
        check(!priority.blocks(false,2,1,1001),"context loss cancels priority");
        priority.begin(2,1,0xfffffff0u,250);
        check(priority.blocks(true,2,1,0x10u),"priority tick wrap");
        check(!priority.blocks(true,2,1,0xeau),"priority expiry after wrap");
        DcHelicopterReference ref{};
        const auto strong=translate_dc_rumble({50,3,0});
        auto a=ref.update(true,2,1,4,strong,100);
        check(a.start,"helicopter starts");
        ref.attempted(strong,100,true);
        a=ref.update(true,2,1,-1,strong,110);
        check(a.stop && !a.start,"impact preempts helicopter before motor pulse");
        a=ref.update(true,2,1,-1,strong,120);
        check(!a.stop && !a.start,"no cancellation during impact");
        a=ref.update(true,2,1,4,strong,360);
        check(a.start && !a.stop,"helicopter resumes after impact");
    }
    {
        const auto weak=translate_dc_rumble({50,1,0});
        const auto strong=translate_dc_rumble({50,3,0});
        DcHelicopterReference ref{};
        auto a=ref.update(true,2,1,2,weak,100);
        check(!a.start && !a.stop,"reference ignores non-helicopter");
        a=ref.update(true,2,1,4,weak,120);
        check(a.start && !a.stop,"reference starts on helicopter entry");
        ref.attempted(weak,120,true);
        a=ref.update(true,2,1,4,weak,719);
        check(!a.start && !a.stop,"reference sustains without repeated requests");
        a=ref.update(true,2,1,4,weak,720);
        check(a.start && !a.stop,"reference renews during helicopter");
        ref.attempted(weak,720,true);
        a=ref.update(true,2,1,2,weak,730);
        check(a.stop && !a.start,"reference stops on exit");
        a=ref.update(true,2,1,4,strong,740);
        check(a.start && !a.stop,"reference starts next flight without input condition");
        ref.attempted(strong,740,true);
        a=ref.update(false,2,1,4,strong,750);
        check(a.stop && !a.start,"reference cancels on context loss");
        a=ref.update(true,2,1,4,strong,760);
        check(a.start && !a.stop,"reference rearms verified context");
        ref.attempted(strong,760,false);
        a=ref.update(true,2,1,4,strong,859);
        check(!a.start,"reference failure retry bounded");
        a=ref.update(true,2,1,4,strong,860);
        check(a.start,"reference failure retry");
        ref.attempted(strong,860,true);
        a=ref.update(true,2,2,4,strong,870);
        check(a.stop && a.start,"reference device change resets delivery");
        ref.attempted(strong,870,true);
        a=ref.update(true,3,2,4,strong,880);
        check(a.stop && a.start,"reference scene change resets delivery");
        a=ref.update(false,3,2,-1,strong,890);
        check(a.stop && !a.start,"reference authentication loss stops");
        a=ref.update(false,3,2,-1,strong,900);
        check(!a.start && !a.stop,"reference idle after cancellation");
    }
    {
        DcRumbleRoute route{};
        check(route.update(true,1,2) && route.armed,"initial route arms with reset");
        check(!route.update(true,1,2),"stable route retains fresh commands");
        check(route.update(false,0,2) && !route.armed,"loading cancels route");
        check(route.update(true,2,2) && route.armed && route.scene==2,
              "persistent authenticated script rearms in next scene");
        check(!route.update(true,2,2),"next scene stable");
        check(route.update(true,3,2) && route.scene==3,"direct scene change resets");
        check(route.update(true,3,1) && route.device==1,"controller switch resets");
        check(route.update(false,3,1) && !route.armed,"changed actor/model/rule refuses output");
        check(route.update(true,0,1) && !route.armed,"invalid scene refused");
        check(route.update(true,3,0) && !route.armed,"invalid device refused");
        check(route.update(true,3,1) && route.armed,"verified route can rearm");
    }
    {
        constexpr auto weak=translate_dc_rumble({50,1,0});
        constexpr auto strong=translate_dc_rumble({50,3,0});
        constexpr auto stop=translate_dc_rumble({40,2,1});
        DcRumbleBatch batch{};
        batch.push(weak,100);
        batch.push(stop,101);
        check(batch.should_stop(102) && !batch.fresh(102),"stop overrides prior start");
        batch.push(strong,102);
        check(!batch.should_stop(103) && batch.fresh(103) && batch.start.low==strong.low,"fresh start supersedes stop");
        check(!batch.fresh(203) && batch.should_stop(203),"stale restart retains safety stop");
        batch={};batch.push(weak,0xfffffff0u);
        check(batch.fresh(0x10u),"mailbox tick wrap");
        DcRumbleRenewal gate;
        check(gate.due(weak,100),"first start");
        gate.attempted(weak,100,true);
        // Reproduce repeated native stop/start pairs reported in build 2245.
        for(std::uint32_t now=116;now<700;now+=16) {
            DcRumbleBatch repeat{};
            repeat.push(stop,now);
            repeat.push(weak,now);
            check(!repeat.should_stop(now) && repeat.fresh(now) &&
                  !gate.due(repeat.start,now),"same-cycle stop/start must not interrupt motor");
        }
        check(!gate.due(weak,699) && gate.due(weak,700),"renew only after 600 ms");
        DcRumbleBatch final{};
        final.push(weak,701); final.push(stop,701);
        check(final.should_stop(701) && !final.fresh(701),"terminal stop cancels");
        DcRumbleBatch empty{};
        check(!empty.should_stop(701) && !empty.fresh(701),"empty batch no action");
        DcRumbleBatch stale{};
        stale.push(weak,100);
        check(!stale.should_stop(201) && !stale.fresh(201),"stale start alone no renewal");
        check(gate.due(strong,101),"intensity changes immediately");
        gate.attempted(strong,101,false);
        check(!gate.due(strong,200) && gate.due(strong,201),"failed request retry bounded");
        gate.reset();check(gate.due(weak,201),"context reset");
        gate.attempted(weak,0xfffffff0u,true);
        check(!gate.due(weak,0x10u) && gate.due(weak,0x248u),"renewal tick wrap");
    }
    {
        DcHelicopterOriginal synthetic{};
        for(unsigned i=0;i<synthetic.size();++i)
            synthetic[i]={i,73,1,12};
        synthetic.back()={0,42,0,8};
        DcHelicopterCopy rejected{};
        rejected[0].value=123;
        check(!build_dc_helicopter_copy(synthetic,rejected) && !rejected[0].value,
              "unknown source refused and destination cleared");
        auto copy=dc_rumble_detail::splice(synthetic);
        unsigned k=0,site=0;
        for(unsigned i=0;i<synthetic.size();++i) {
            if(site<dc_helicopter_sites.size() && i==dc_helicopter_sites[site].pc_node) {
                const auto& s=dc_helicopter_sites[site++];
                check(k==s.dc_node,"exact insertion position");
                const auto command=decode_dc_helicopter_command(copy,k);
                check(command.output.valid && command.next==k+4,"four-node command consumed");
                check(command.output.stopped()==(s.request.stop==1),"native stop preserved");
                for(unsigned j=0;j<4;++j) {
                    auto corrupt=copy;
                    corrupt[k+j].value^=1u;
                    check(!decode_dc_helicopter_command(corrupt,k).output.valid,"altered command refused");
                    corrupt=copy; ++corrupt[k+j].depth;
                    check(!decode_dc_helicopter_command(corrupt,k).output.valid,"altered depth refused");
                    corrupt=copy; ++corrupt[k+j].type;
                    check(!decode_dc_helicopter_command(corrupt,k).output.valid,"altered type refused");
                    check(copy[k+j].skip==0,"inserted cache cleared");
                }
                k+=4;
            }
            check(copy[k].value==synthetic[i].value && copy[k].depth==synthetic[i].depth &&
                  copy[k].type==synthetic[i].type && !copy[k].skip,"all original nodes preserved");
            check(!decode_dc_helicopter_command(copy,k).output.valid,"native node not intercepted");
            ++k;
        }
        check(k==270 && site==4 && copy.back().type==8,"complete private rule");
        check(synthetic.front().skip==73 && synthetic.back().skip==42,"source unchanged");
        check(!decode_dc_helicopter_command(copy,270).output.valid &&
              !decode_dc_helicopter_command(copy,0xffffffffu).output.valid,"out of range refused");
    }
    {
        constexpr auto strong=translate_dc_rumble(dc_helicopter_sites[2].request);
        constexpr auto weak=translate_dc_rumble(dc_helicopter_sites[3].request);
        static_assert(strong.valid && weak.valid && strong.duration_ms==750u);
        check(strong.low>weak.low && strong.high>weak.high,"helicopter two power levels");
        check(unsigned(strong.low)+strong.high==65535u*3u/7u,"power 3 strength");
        check(unsigned(weak.low)+weak.high==65535u/7u,"power 1 strength");
        check(translate_dc_rumble(dc_helicopter_sites[0].request).stopped() &&
              translate_dc_rumble(dc_helicopter_sites[1].request).stopped(),"both native stop sites");
        check(translate_dc_rumble({79,0,0}).stopped(),"zero power is stop");
        check(!translate_dc_rumble({-1,3,0}).valid &&
              !translate_dc_rumble({50,-1,0}).valid &&
              !translate_dc_rumble({50,3,2}).valid,"invalid signed arguments rejected");
        const auto min=translate_dc_rumble({0,7,0});
        const auto max=translate_dc_rumble({79,7,0});
        const auto clamp=translate_dc_rumble({100,100,0});
        check(min.low==65535u && min.high==0 && max.low==0 && max.high==65535u,
              "frequency endpoints");
        check(max.low==clamp.low && max.high==clamp.high,"console upper clamp");
        for(int f=0;f<=79;++f) for(int p=1;p<=7;++p) {
            const auto o=translate_dc_rumble({f,p,0});
            check(o.valid && o.duration_ms==750u &&
                unsigned(o.low)+o.high==65535u*unsigned(p)/7u,"bounded conversion");
        }
    }
    {
        HelicopterRuleFingerprint a{},b{},c{};
        check(a.add(42,1,39) && b.add(99,1,39), "relocatable macro operands");
        check(a.add(4,1,4) && b.add(4,1,4), "scalar procedure");
        check(a.add(0,0,8) && b.add(0,0,8), "script terminator");
        check(a.shape==b.shape && a.scalar==b.scalar && !a.matched(), "relocation ignored; short rule refused");
        check(!a.add(1,1,4) && !c.add(0,0,8), "reject trailing or empty rule");
        HelicopterRuleFingerprint x{},y{};
        check(x.add(4,1,4) && y.add(5,1,4) && x.shape==y.shape && x.scalar!=y.scalar, "changed opcode detected");
        check(!x.add(0,1,8), "invalid end marker");
    }
    {
        RumbleDamageGate gate;
        RumbleHealthSample h{2,100,200,1,15,30,110,1};
        check(!gate.update(h),"rumble initial baseline");
        h.hp=12;h.behaviour=18;
        check(gate.update(h) && !gate.update(h),"one pulse per damage edge");
        h.hp=15;
        check(!gate.update(h),"healing silent");
        h.hp=12;h.behaviour=1;
        check(!gate.update(h),"unverified behaviour silent");
        h.hp=9;h.behaviour=14;
        check(gate.update(h),"observed hit branch");
        h.device=2;h.hp=6;
        check(!gate.update(h),"new controller baseline");
        h.scene=3;h.hp=3;
        check(!gate.update(h),"new scene baseline");
        check(!gate.update({}),"context loss");
        h.hp=2;
        check(!gate.update(h),"resume baseline");
        h.hp=1;h.max_hp=31;
        check(!gate.update(h),"capacity change silent");
        h.hp=0;
        check(!gate.update(h),"death reserved for separate effect");
        h.hp=30;
        check(!gate.update(h),"respawn silent");
        h.hp=27;
        check(gate.update(h),"subsequent damage");
        h.actor=101;h.hp=24;
        check(!gate.update(h),"new actor baseline");
        h.model=201;h.hp=21;
        check(!gate.update(h),"new model baseline");
        h.hp=32;
        check(!gate.update(h),"invalid HP rejected");
        h.hp=18;
        check(!gate.update(h),"invalid sample clears baseline");
    }
    {
        RumbleDamageGate gate;
        RumbleHealthSample h{2,100,200,1,7,30,110,2};
        check(!gate.update(h),"behaviour 2 baseline");
        h.hp=4;
        check(gate.update(h) && !gate.update(h),"observed behaviour 2 damage edge, no repeat");
        h.behaviour=3;
        check(!gate.update(h),"behaviour change without damage silent");
        h.hp=1;
        check(gate.update(h) && !gate.update(h),"observed behaviour 3 damage edge, no repeat");
        h.hp=0;
        check(!gate.update(h),"fatal edge remains excluded");
        h.hp=15;
        check(!gate.update(h),"respawn silent in expanded gate");
        h.hp=12;h.scene=3;
        check(!gate.update(h),"new scene silent in expanded gate");
    }
    {
        RumbleDamageGate gate;
        RumbleHealthSample h{2,100,200,1,3,30,110,18};
        check(!gate.update(h,true),"death pilot initial baseline");
        h.hp=0;h.behaviour=21;
        check(gate.update(h,true) && !gate.update(h,true),"one fatal pulse per verified HP edge");
        h.behaviour=43;
        check(!gate.update(h,true),"retry frame silent");
        h.behaviour=44;
        check(!gate.update(h,true),"retry continuation silent");
        h.hp=15;h.behaviour=0;
        check(!gate.update(h,true),"death pilot respawn silent");
        h.hp=12;h.behaviour=18;
        check(gate.update(h,true),"ordinary damage retained in death pilot");
        h.hp=0;h.behaviour=21;h.device=2;
        check(!gate.update(h,true),"owner change cannot trigger death");
        h.hp=3;h.behaviour=3;
        check(!gate.update(h,true),"healing silent");
        h.hp=0;h.behaviour=2;
        check(!gate.update(h,true),"unverified lethal state silent");
        h.hp=3;
        check(!gate.update(h,true),"new life silent");
        check(!gate.update({},true),"context reset");
        h.hp=0;h.behaviour=21;
        check(!gate.update(h,true),"no death replay after context reset");
        h.hp=3;h.behaviour=3;
        check(!gate.update(h),"ordinary mode healing silent");
        h.hp=0;h.behaviour=21;
        check(!gate.update(h),"ordinary mode fatal state excluded");
    }
    {
        const auto empty=pad_hd_pixel({},pad_hd_coverage(0,0),0);
        const auto tint=pad_hd_pixel({},pad_hd_coverage(200,200),0);
        const auto edge=pad_hd_pixel({},pad_hd_coverage(100,0),0);
        const auto opaque=pad_hd_pixel({255,0,0,255,255,255},{16,0},0);
        check(!empty.a && tint.a==140 && edge.a==255 && edge.r==246 &&
              opaque.r==255 && !opaque.b && opaque.a==255,"HD premultiplied panel alpha and palette");
        const auto placement=pad_info_placement(.75f);
        const auto lights=pad_hd_lights(placement,PadLabelFamily::xbox,{(1u<<LightEast)|(1u<<LightLS)});
        check(lights.count==2 && lights.rects[0].x0<lights.rects[0].x1 &&
              lights.rects[0].x0>placement.x && lights.rects[0].y0>kPadInfoY,
              "HD dynamic light rectangles stay inside the centered panel");
        check(pad_hd_lights(placement,PadLabelFamily::xbox,{}).count==0,"no stale lights");
    }
    {
        TargetedPadTrace trace;
        PadTransitionGate input;
        auto sample=active(); sample.scene_id=2;
        unsigned changes[4]{};
        PadTraceState latest[4]{};
        const auto report=[&](PadAction action,const PadTraceState& state,bool) {
            for(unsigned i=0;i<kTargetedPadActions.size();++i)
                if(kTargetedPadActions[i]==action){++changes[i];latest[i]=state;}
        };
        auto poll=[&]{trace.observe(sample,input.update(sample),report);};
        sample.south=true; poll();
        check(changes[0]==1 && latest[0].physical && !latest[0].accepted,
              "held on attach reported but cannot claim delivery");
        check(!trace.note_route(PadAction::jump,PadTraceRoute::surface),"gated route refused");
        sample.south=false;poll();sample.south=true;poll();
        check(latest[0].accepted && trace.note_route(PadAction::jump,PadTraceRoute::surface),
              "fresh jump native surface evidence");
        check(!trace.note_route(PadAction::jump,PadTraceRoute::surface) &&
              trace.note_route(PadAction::jump,PadTraceRoute::jump),"distinct native route once per activation");
        poll();check(!trace.note_route(PadAction::jump,PadTraceRoute::jump),"holding does not repeat evidence");
        sample.scene_id=3;poll();
        check(!latest[0].accepted && !trace.note_route(PadAction::jump,PadTraceRoute::surface),
              "held jump cannot cross scene boundary");
        sample.south=false;poll();
        for(unsigned i=0;i<80;++i){sample.south=true;poll();sample.south=false;poll();}
        check(changes[0]==TargetedPadTrace::max_changes,"jump audit capped");
        sample.dpad_up=true;sample.left_trigger=32767;poll();
        check(latest[1].accepted && latest[2].accepted &&
              trace.note_route(PadAction::target,PadTraceRoute::dive) &&
              trace.note_route(PadAction::world_knowledge,PadTraceRoute::f1),
              "independent dive and knowledge budgets");
        check(!trace.note_route(PadAction::murphy,PadTraceRoute::f1),"no false down delivery");
        sample.dpad_up=false;sample.dpad_down=true;poll();
        check(!trace.note_route(PadAction::world_knowledge,PadTraceRoute::f1) &&
              trace.note_route(PadAction::murphy,PadTraceRoute::f1),"distinct F1 source");
        sample.foreground=false;poll();
        check(!latest[1].accepted && !latest[3].accepted &&
              !trace.note_route(PadAction::murphy,PadTraceRoute::f1),"focus loss invalidates evidence");
        sample.foreground=true;poll();
        check(!trace.note_route(PadAction::murphy,PadTraceRoute::f1),"held input after focus remains gated");
    }
    std::uint32_t native_pad[9]{0xabcdef03u,0x1234u,0xdeadbeefu,1,2,3,4,5,6};
    check(!neutralize_native_joystick(false,native_pad,9) &&
          !neutralize_native_joystick(true,native_pad,8) &&
          !neutralize_native_joystick(true,nullptr,9) && native_pad[1]==0x1234u,
          "neutralizer requires successful poll and exact verified layout");
    // No SDL device, focus, freshness or context argument: native joystick
    // output remains neutral even before the SDL controller is available.
    check(neutralize_native_joystick(true,native_pad,9)&&native_pad[0]==0xabcdef03u&&native_pad[2]==0xdeadbeefu&&!native_pad[1],"buttons cleared, flags and direction preserved");
    for(unsigned i=3;i<9;++i)check(!native_pad[i],"native calibrated axes neutral");
    PadTransitionGate gate;
    auto a = active();
    a.south = true;
    auto e = gate.update({});
    check(!e.eligible && !e.held && !e.pressed, "no pad neutral");
    check(!gate.update(a).held, "initial held button suppressed");
    a.south = false; check(!gate.update(a).held, "initial neutral rearms");
    a.south = true;
    e = gate.update(a);
    check(e.eligible && has(e.pressed, PadAction::jump), "south jumps");
    e = gate.update(a);
    check(!e.pressed && !e.released && has(e.held, PadAction::jump), "no repeat");
    a.foreground = false;
    e = gate.update(a);
    check(!e.eligible && has(e.released, PadAction::jump) && !e.held, "focus release");
    check(!gate.update(a).released, "no duplicate release");
    a.foreground = true;
    check(!gate.update(a).held, "focus restored with held button suppressed");
    a.south = false; gate.update(a);
    a.south = true; check(has(gate.update(a).pressed, PadAction::jump), "fresh focus press");
    a.connected = false;
    check(has(gate.update(a).released, PadAction::jump), "unplug release");
    check(!gate.update(a).released, "unplug once");
    a.connected = true; a.device_id = 8;
    check(!gate.update(a).held, "reconnected held button suppressed");
    a.south = false; gate.update(a);
    a.south = true; check(has(gate.update(a).pressed, PadAction::jump), "fresh reconnect press");
    a.device_id = 9;
    e = gate.update(a);
    check(e.eligible && !e.held && has(e.released, PadAction::jump), "switch releases");
    check(!gate.update(a).held, "new owner held suppressed");
    a.south = false; gate.update(a);
    a.south = true; check(has(gate.update(a).pressed, PadAction::jump), "fresh owner press");
    a.device_id = 0;
    check(!gate.update(a).eligible, "invalid device");

    a = active();
    a.east = a.start = a.dpad_up = a.dpad_down = true;
    a.left_trigger = a.right_trigger = 32767;
    check(pad_actions(a) == (pad_action_bit(PadAction::fire) |
        pad_action_bit(PadAction::pause) | pad_action_bit(PadAction::target) |
        pad_action_bit(PadAction::statistics) | pad_action_bit(PadAction::world_knowledge) |
        pad_action_bit(PadAction::murphy)), "Dreamcast independent actions");
    a = active();
    a.west = true;
    check(pad_actions(a) == pad_action_bit(PadAction::camera_left), "west camera left");
    a.west = false; a.north = true;
    check(pad_actions(a) == pad_action_bit(PadAction::camera_right), "north camera right");
    a.north = false; a.left_shoulder = true;
    check(pad_actions(a) == pad_action_bit(PadAction::camera_left), "LB camera left");
    a.left_shoulder = false; a.right_shoulder = true;
    check(pad_actions(a) == pad_action_bit(PadAction::camera_right), "RB camera right");
    a.right_shoulder = false; a.right_x = -32768;
    check(pad_actions(a) == pad_action_bit(PadAction::camera_left), "right stick left");
    a.right_x = 32767;
    check(pad_actions(a) == pad_action_bit(PadAction::camera_right), "right stick right");
    a.west = true;
    check(!pad_actions(a), "opposing camera inputs neutral");
    a = active();
    a.left_trigger = a.right_trigger = kPadTriggerThreshold;
    check(!pad_actions(a), "trigger drift ignored");

    a = active();
    a.left_x = -8192;
    check(pad_movement(a).x == 0, "deadzone");
    a.left_x = 16384;
    const auto half = pad_movement(a);
    check(half.x > .30f && half.x < .35f, "proportional walking");
    a.left_x = -32768;
    check(pad_movement(a).x == -1.0f, "full negative");
    a.left_x = 32767; a.left_y = 32767;
    const auto diagonal = pad_movement(a);
    check(std::abs(std::hypot(diagonal.x, diagonal.y) - 1.0f) < .0001f,
        "diagonal normalized");
    a.foreground = false;
    check(!pad_movement(a).x && !pad_movement(a).y, "unfocused neutral axes");

    a = active(PadContext::menu);
    a.dpad_up = a.south = true;
    check(pad_actions(a) == (pad_action_bit(PadAction::up) | pad_action_bit(PadAction::confirm)),
        "menu navigation and confirm distinct from gameplay");
    a.left_y = 32767;
    check(!has(pad_actions(a), PadAction::up) && !has(pad_actions(a), PadAction::down),
        "contradictory menu directions neutral");
    check(!pad_movement(a).y, "menu no analog motion");
    a.context = PadContext::video; a.east = true;
    check(pad_actions(a) == pad_action_bit(PadAction::cancel), "video only back");
    a.context = PadContext::cinematic;
    check(pad_actions(a) == pad_action_bit(PadAction::skip), "cinematic south skip");
    a.context = PadContext::inactive;
    check(!pad_actions(a), "unknown context fail closed");

    PadTransitionGate contexts;
    a = active(PadContext::menu); contexts.update(a); a.south = true;
    check(has(contexts.update(a).pressed, PadAction::confirm), "menu confirm");
    a.context = PadContext::cinematic;
    e = contexts.update(a);
    check(has(e.released, PadAction::confirm) && !e.held, "context releases");
    a.context = PadContext::gameplay;
    check(!contexts.update(a).held, "second context cannot bypass release");
    check(!contexts.update(a).held, "held confirm cannot jump");
    a.south = false; check(!contexts.update(a).held, "neutral rearms");
    a.south = true;
    check(has(contexts.update(a).pressed, PadAction::jump), "fresh gameplay press");
    a = active(PadContext::controller_info);
    a.south = a.west = a.north = a.start = a.dpad_up = a.dpad_down = true;
    a.left_x = a.right_x = 32767;
    a.left_trigger = a.right_trigger = 32767;
    check(!pad_actions(a) && !pad_movement(a).x,
        "controller info ignores all non-return input");
    a.east = true;
    check(pad_actions(a) == pad_action_bit(PadAction::cancel),
        "controller info only back");
    a.foreground = false;
    check(!pad_actions(a), "controller info background ignores back");

    // Held input ignored by an info screen must not become a jump later.
    PadTransitionGate info;
    a = active(PadContext::controller_info); info.update(a);
    a.south = true; check(!info.update(a).held, "info ignores held south");
    a.context = PadContext::gameplay;
    check(!info.update(a).held && !info.update(a).held, "ignored button cannot leak");
    a.south = false; a.left_x = a.left_y = 7000;
    check(!info.update(a).movement.x, "diagonal still outside radial deadzone");
    a.left_x = a.left_y = 0; info.update(a);
    a.left_x = 16000;
    check(info.update(a).movement.x > 0, "fresh movement accepted");
    a.foreground = false;
    check(!info.update(a).movement.x, "unfocused analog neutral");
    a.foreground = true;
    check(!info.update(a).movement.x && !info.update(a).movement.x,
          "held analog cannot cross focus boundary");

    check(pad_info_layout_valid() && pad_info_layout_valid(PadLabelFamily::xbox) &&
        pad_info_layout_valid(PadLabelFamily::playstation), "all controller callouts fit the 4:3 panel");
    check(pad_callouts_disjoint(PadLabelFamily::xbox) &&
          pad_callouts_disjoint(PadLabelFamily::playstation) &&
          pad_callouts_disjoint(PadLabelFamily::generic),"no intersecting leader lines");
    check(pad_segments_intersect({0,0},{10,10},{0,10},{10,0}) &&
          !pad_segments_intersect({0,0},{10,0},{0,1},{10,1}),
          "intersection detector rejects crossed lines");
    const auto xbox_hw=pad_hardware_layout(PadLabelFamily::xbox);
    const auto ps_hw=pad_hardware_layout(PadLabelFamily::playstation);
    check(xbox_hw.left_stick.y<xbox_hw.dpad.y && ps_hw.left_stick.y>ps_hw.dpad.y,
          "physical stick/dpad positions reflect controller family");
    check(xbox_hw.dpad.y+33<290 && xbox_hw.right_stick.y+28<290 &&
          ps_hw.left_stick.y+28<290,"controls remain inside shell lower edge");
    check(xbox_hw.start.x>460 && xbox_hw.back.x<460 && ps_hw.start.x>460 &&
          ps_hw.back.x<460,"separate top right Start and top left Back");
    PadTransitionGate handover;
    PadSample idle{};idle.connected=true;idle.foreground=true;idle.device_id=1;idle.context=PadContext::gameplay;
    handover.update(idle);handover.update(idle);
    idle.device_id=2;idle.south=true;idle.fresh_owner_activity=true;
    check(has(handover.update(idle).pressed,PadAction::jump),"first fresh secondary action delivered without Start");
    idle.device_id=1;idle.context=PadContext::menu;
    check(!handover.update(idle).held,"fresh owner cannot bypass context boundary");
    const auto classic=pad_info_placement(1.f),wide=pad_info_placement(.75f);
    check(classic.x==52u&&classic.width==920u&&wide.x==167u&&wide.width==690u,
          "controller LFB preserves physical 4:3 geometry");
    check(kPadInfoY==kVideoInfoY && !pad_info_placement(0.f).width,"shared VIDEO origin and invalid scale refused");
    float tx0=19.3f,ty0=24.97f,tx1=23.5f,ty1=30.03f;
    check(pad_info_native_title(false,tx0,ty0,tx1,ty1)&&ty0==24.97f&&ty1==30.03f,
          "native CONTROL title positions preserved exactly");
    ty0=15.f;ty1=20.f;
    check(pad_info_native_title(false,tx0,ty0,tx1,ty1)&&ty0==15.f&&ty1==20.f,"native MENU title band unchanged");
    ty0=20.f;ty1=25.f;
    check(pad_info_native_title(true,tx0,ty0,tx1,ty1)&&ty0==20.f&&ty1==25.f,
          "PAUSE CONTROL native VIDEO-aligned title coordinates unchanged");
    ty0=47.5f;ty1=52.5f;
    check(!pad_info_native_title(false,tx0,ty0,tx1,ty1),"calibration body glyph remains hidden");
    // Shared layout center; the perspective projection uses the actual
    // composed camera depth, so previous native placement and depth
    // variations cannot determine final vertical placement.
    check(std::fabs(pad_info_companion_visual_center()-
          (.17f+284.f/768.f)*.5f)<.00001f,"companion visual gap midpoint");
    check(std::fabs(pad_info_companion_visual_center()+kPauseCompanionMeshOffset-.295f)<.00001f,
          "validated PAUSE source position preserved");
    for(unsigned mode:{100u,101u,102u,103u}) {
        for(unsigned width:{1024u,1280u,1920u,3440u}) {
            for(float z:{5.f,20.f,100.f}) {
                const PadCompanionCamera camera{mode,width,768,1.f,-float(width)*.5f,-384.f,float(width)*.5f,384.f};
                const float f=mode>=102?1.f/z:1.f;
                for(float native_y:{.15f,.282f,.5f,.8f}) {
                    const PadCompanionVec p{0.f,(native_y*768.f-384.f)/(-384.f*f),z};
                    PadCompanionProjection projected{};
                    check(pad_info_companion_camera_project(camera,p,projected)&&
                        std::fabs(projected.x-.5f)<.00001f&&std::fabs(projected.y-native_y)<.00001f&&
                        projected.translation[0]==p[0]&&projected.translation[2]==p[2]&&
                        std::fabs((-384.f*f*projected.translation[1]+384.f)/768.f-
                                  pad_info_companion_render_anchor())<.00001f,
                          "camera-space render centering stable across depth and viewport changes");
                }
            }
        }
    }
    PadCompanionProjection refused{};
    const PadCompanionCamera camera{102,1024,768,1,-512,-384,512,384};
    check(!pad_info_companion_camera_project(camera,{0,0,0},refused)&&
          !pad_info_companion_camera_project({99,1024,768,1,-512,-384,512,384},{0,0,10},refused)&&
          !pad_info_companion_camera_project({102,1024,768,1,-512,0,512,384},{0,0,10},refused),
          "camera projection refuses invalid depth, mode and degenerate scale");
    // A real model center can be in front of the camera even when the
    // actor's pivot is at Z=0, as recorded on the MENU butterfly.
    const std::array<float,18> identity_basis{
        1,0,0,0,1,0,0,0,1, 1,0,0,0,1,0,0,0,1};
    const PadCompanionVec zero_root{0.f,.1f,0.f},local_center{0.f,1.f,5.f};
    PadCompanionVec bound_camera{};
    PadCompanionProjection bound_projection{};
    for(unsigned type:{2u,3u,4u}) {
        check(pad_info_companion_bound_project(camera,type,zero_root,identity_basis,
            local_center,1.f,bound_projection,bound_camera)&&
            std::fabs(bound_camera[1]-1.1f)<.00001f&&bound_camera[2]==5.f&&
            bound_projection.translation[0]==zero_root[0]&&bound_projection.translation[2]==0.f&&
            std::fabs((-384.f*(bound_camera[1]+bound_projection.translation[1]-zero_root[1])/5.f+384.f)/768.f-
                pad_info_companion_visual_center())<.00001f,
            "sphere-center projection preserves root depth and aligns true model center");
    }
    auto scaled_basis=identity_basis;scaled_basis[13]=2.f;
    check(pad_info_companion_bound_project(camera,4,zero_root,scaled_basis,
          local_center,1.f,bound_projection,bound_camera)&&std::fabs(bound_camera[1]-2.1f)<.00001f,
          "complete matrix uses transform columns, not rotation columns");
    check(!pad_info_companion_bound_project(camera,4,zero_root,identity_basis,{0,0,0},1.f,bound_projection,bound_camera)&&
          !pad_info_companion_bound_project(camera,4,zero_root,identity_basis,local_center,0.f,bound_projection,bound_camera)&&
          !pad_info_companion_camera_project(camera,{0,0,.1f},refused),
          "no fabricated depth, invalid sphere or below-near-plane projection");
    PadCompanionGeometryBounds submitted{};
    submitted.add(.3f,.6f,.4f,.5f,.5f,.7f);
    submitted.add(.2f,.4f,.6f,.8f,.3f,.5f);
    submitted.add(9.f,0.f,0.f,0.f,0.f,0.f);
    check(submitted.triangles==2&&submitted.invalid==1&&
        std::fabs(submitted.min_x-.2f)<.00001f&&std::fabs(submitted.max_x-.6f)<.00001f&&
        std::fabs(submitted.min_y-.4f)<.00001f&&std::fabs(submitted.max_y-.8f)<.00001f,
        "read-only normalized geometry census merges triangle bounds and rejects invalid points");
    check(pad_may_take_owner(true,false,true,true)&&!pad_may_take_owner(true,true,true,true)&&
          !pad_may_take_owner(true,false,false,true)&&!pad_may_take_owner(false,false,true,true),
          "neutral-to-active secondary controller ownership, no focus or held-owner steal");
    check(map_transition_full_width(true,true,0,0,100,100)&&
          !map_transition_full_width(false,true,0,0,100,100)&&
          !map_transition_full_width(true,false,0,0,100,100)&&
          !map_transition_full_width(true,true,14,61.6f,94,73.4f),
          "only full Mapmonde frame exempt from HUD centering");
    check(world_transition_full_width(true,true,0,0,100,100)&&
          world_transition_full_width(true,true,0.01f,-0.01f,99.99f,100.01f)&&
          !world_transition_full_width(false,true,0,0,100,100)&&
          !world_transition_full_width(true,false,0,0,100,100)&&
          !world_transition_full_width(true,true,0.1f,0,100,100)&&
          !world_transition_full_width(true,true,0,0,100,99.9f)&&
          !world_transition_full_width(true,true,0,0,100,20)&&
          !world_transition_full_width(true,true,14,81,94,94)&&
          !world_transition_full_width(true,true,std::nanf(""),0,100,100)&&
          black_frame_kind(0,0,100,100)==BlackFrameKind::Preserve&&
          !remove_black_frame(true,true,true,0,0,100,100),
          "world fades preserve full viewport; menus, unknown scenes, non-frame producers, bars, dialogue and invalid geometry remain unchanged");
    const auto transparent=pad_overlay_from_dib(0,0xffffffu);
    check(!transparent.ar&&!transparent.ag&&!transparent.ab,"black/white empty overlay");
    const auto red=pad_overlay_from_dib(0xff0000u,0xff0000u);
    check(red.r==255u && red.ar==255u && red.ag==255u && red.ab==255u,"opaque red overlay");
    const auto partial=pad_overlay_from_dib(0x808080u,0xffffffu);
    check(partial.ar==128u && partial.r==128u,"recover antialias coverage");
    for(int y=0;y<kPadInfoHeight;++y)for(int x=0;x<kPadInfoWidth;++x){
        unsigned fill=0,border=0;
        for(int sy=0;sy<4;++sy)for(int sx=0;sx<4;++sx){
            const int px=x*8+sx*2+1,py=y*8+sy*2+1;
            if(pad_rounded_sample(px,py,2))++fill;
            else if(pad_rounded_sample(px,py,0))++border;
        }
        const auto fast=pad_panel_coverage(x,y);
        check(fast.fill==fill && fast.border==border,"optimized panel matches exact coverage");
    }
    check(!pad_panel_coverage(-1,0).fill && !pad_panel_coverage(kPadInfoWidth,0).border,
          "outside coverage refused");
    check(pad_panel_coverage(0,0).fill==0 && pad_panel_coverage(0,0).border==0,
          "rounded corner preserves original scene");
    check(pad_composite565(0xffffu,red,pad_panel_coverage(0,0))==0xffffu,
          "outside panel untouched");
    check(pad_composite565(0,red,{16,0})==0x001fu,"Glide LFB red channel swap");
    check(pad_scene_read_to_write565(0xf800u)==0x001fu &&
          pad_scene_read_to_write565(0x001fu)==0xf800u &&
          pad_scene_read_to_write565(0x07e0u)==0x07e0u,"GameFrame RGB read to ABGR write");
    for(unsigned i=0;i<65536u;++i){
        const auto native=std::uint16_t(i);
        const auto write=pad_scene_read_to_write565(native);
        const auto preserved=pad_composite565(write,transparent,{0,0});
        check(pad_scene_read_to_write565(preserved)==native,"transparent corner round-trips the native color");
    }
    const auto blue_water=pad_scene_read_to_write565(
        pad_composite565(pad_scene_read_to_write565(0x001fu),transparent,{16,0}));
    check((blue_water&31u)>((blue_water>>11)&31u),"blue water stays blue after overlay write");
    check(pad_composite565(0xffffu,transparent,{16,0})!=0xffffu &&
          pad_composite565(0,transparent,{16,0})!=0,"translucent tint on distinct scenes");
    check(!composite_controller_info(nullptr,0,nullptr,0),"invalid overlay refuses");
    // Restrained violet tint, 55% opacity, monotone subtle gradient.
    check(pad_tint_shade(0)==0 && pad_tint_shade(kPadInfoHeight-1)==kPadTintShades-1,
          "panel gradient spans all shades");
    for(unsigned shade=0;shade<kPadTintShades;++shade){
        const auto dst=pad_composite565(0xffffu,transparent,{16,0},shade);
        // A white scene retains 45% of its original contribution, plus
        // the violet fill. Verify exact RGB565 rounding at every shade.
        const unsigned dim=shade/2u;
        const auto channel=[](unsigned fill,unsigned max){
            return (((255u*115u+fill*140u+127u)/255u)*max+127u)/255u;
        };
        const auto expected=std::uint16_t((channel(26u-dim,31u)<<11) |
            (channel(18u-dim,63u)<<5) | channel(22u-dim,31u));
        check(dst==expected,"55 percent translucent panel preserves bright scene");
        check((dst&31u)>=14 && ((dst>>11)&31u)>=14 && ((dst>>5)&63u)>=29,
              "panel keeps more of the native animated backdrop");
        if(shade) {
            const auto prev=pad_composite565(0xffffu,transparent,{16,0},shade-1);
            check((dst&31u)<=(prev&31u) && ((dst>>5)&63u)<=((prev>>5)&63u) &&
                  ((dst>>11)&31u)<=((prev>>11)&31u),"gradient darkens monotonically");
        }
    }
    // Exhaustively check each fast path against every possible RGB565 scene color.
    {
        const PadOverlayPixel colors[]{{},{12,77,151,255,255,255},{9,22,17,40,90,35}};
        const PadPanelCoverage coverage[]{{0,0},{16,0},{0,16},{6,5},{0,3}};
        for(unsigned shade=0;shade<kPadTintShades;++shade)for(auto fg:colors)for(auto cov:coverage) {
            const auto& lut=pad_background_tint_table(shade);
            const auto prepared=pad_prepare_pixel(fg,cov,shade);
            bool exact=true;
            for(unsigned i=0;i<65536u;++i)
                if(pad_composite_prepared_pixel(std::uint16_t(i),prepared,lut,shade)!=
                   pad_composite565(std::uint16_t(i),fg,cov,shade)){exact=false;break;}
            check(exact,"prepared pixel path exactly matches all 65536 destination colors");
        }
    }
    // Compare every pixel against the original algorithm for both aspect
    // ratios, with mixed alpha and a changing synthetic native scene.
    {
        std::vector<PadOverlayPixel> art(kPadInfoPixels);
        for(std::size_t i=0;i<art.size();++i) {
            const unsigned a=unsigned((i*37u)%256u);
            const unsigned g=unsigned((i*17u)%256u),b=unsigned((i*73u)%256u);
            if(i%11u<4u)art[i]={};
            else if(i%11u<7u)art[i]={std::uint8_t(a),std::uint8_t(g),std::uint8_t(b),255,255,255};
            else art[i]={std::uint8_t(a/2),std::uint8_t(g/3),std::uint8_t(b/4),
                    std::uint8_t(a),std::uint8_t(g),std::uint8_t(b)};
        }
        std::vector<PadPreparedPixel> prepared;
        for(unsigned width:{unsigned(kPadInfoWidth),unsigned(kPadInfoWidth*3/4)}) {
            check(prepare_controller_composite(art.data(),art.size(),width,prepared),"prepare static controller samples");
            for(unsigned frame=0;frame<2;++frame){
                std::vector<std::uint16_t> reference(std::size_t(width)*kPadInfoHeight);
                for(std::size_t i=0;i<reference.size();++i)reference[i]=std::uint16_t(i*1237u+frame*197u);
                auto actual=reference;
                check(composite_controller_info(reference.data(),reference.size(),art.data(),art.size(),width) &&
                      composite_prepared_controller(actual.data(),actual.size(),prepared.data(),prepared.size(),width) &&
                      actual==reference,"cached composite is pixel-exact across live scenes");
            }
        }
        const auto old_size=prepared.size();
        check(!prepare_controller_composite(nullptr,0,0,prepared) && prepared.size()==old_size,
              "invalid preparation preserves last cache");
        check(!composite_prepared_controller(nullptr,0,nullptr,0,1),"invalid cached render refuses");
    }
    PadSample visual{};visual.connected=true;visual.device_id=1;visual.foreground=true;
    visual.context=PadContext::controller_info;visual.south=true;visual.right_y_display=-20000;
    visual.back_display=true;visual.left_trigger=20000;
    const auto lights=pad_info_activity(visual);
    check(lights.mask==((1u<<LightSouth)|(1u<<LightRS)|(1u<<LightBack)|(1u<<LightLT)),
          "physical controls independent of menu action mask");
    visual.foreground=false;check(!pad_info_activity(visual).mask,"focus loss clears highlights");
    visual.foreground=true;visual.context=PadContext::gameplay;
    check(!pad_info_activity(visual).mask,"no highlights outside controller page");
    visual.context=PadContext::controller_info;visual.connected=false;
    check(!pad_info_activity(visual).mask,"disconnect clears highlights");
    for(unsigned width:{690u,920u}){
        std::vector<std::uint16_t> scene(std::size_t(width)*kPadInfoHeight,0);
        check(apply_pad_info_lights(scene.data(),scene.size(),width,PadLabelFamily::xbox,{1u<<LightSouth}),
              "bounded highlight composition");
        const auto center=pad_light_shape(PadLabelFamily::xbox,LightSouth).center;
        check(scene[std::size_t(center.y)*width+unsigned(center.x)*width/kPadInfoWidth]!=0&&scene[0]==0,
              "only physical control region lit in either aspect");
    }
    check(kPadControlRows.size() == 11, "all approved controls presented");
    for (const auto& row : kPadControlRows) {
        check(!row.action_key.empty() && !row.generic.empty() &&
            !row.xbox.empty() && !row.playstation.empty(), "complete label rows");
    }
    check(pad_display_family(false, PadLabelFamily::xbox) == PadLabelFamily::generic,
        "disconnected never claims Xbox");
    check(pad_display_family(true, PadLabelFamily::playstation) == PadLabelFamily::playstation,
        "verified connected family");
    check(pad_control_label(kPadControlRows[1], PadLabelFamily::xbox) == "A" &&
        pad_control_label(kPadControlRows[1], PadLabelFamily::playstation) == "Cross" &&
        pad_control_label(kPadControlRows[1], PadLabelFamily::generic) == "South",
        "physical south labeling");
    check(pad_control_label(kPadControlRows[2], PadLabelFamily::playstation) == "Circle" &&
        pad_back_label(PadLabelFamily::playstation) == "Circle" &&
        pad_back_label(PadLabelFamily::xbox) == "B" &&
        pad_back_label(PadLabelFamily::generic) == "East",
        "physical east labeling");
    for(unsigned l=0;l<kPadInfoStrings.size();++l) {
        const auto locale=static_cast<PadInfoLocale>(l);
        for(auto family:{PadLabelFamily::generic,PadLabelFamily::xbox,PadLabelFamily::playstation}) {
            const auto view=make_pad_info_view(locale,true,family);
            const auto unplugged=make_pad_info_view(locale,false,family);
            check(!view.status.empty() && !view.back.empty() && !view.back_control.empty(),
                  "localized connected presentation");
            check(unplugged.family==PadLabelFamily::generic &&
                  unplugged.status==pad_info_strings(locale).no_pad &&
                  unplugged.back_control==pad_info_strings(locale).generic_back,
                  "disconnected view immediately returns to generic controls");
            for(unsigned i=0;i<view.rows.size();++i) {
                check(!view.rows[i].action.empty() && !view.rows[i].control.empty(),
                      "localized row completeness");
                check(view.rows[i].pending==(i==8),"unverified knowledge route marked pending");
            }
            check(view.swim_pending && !view.pending_label.empty(),"swimming pending notice");
        }
    }
    const auto fr=make_pad_info_view(PadInfoLocale::fr,true,PadLabelFamily::playstation);
    check(fr.rows[2].action=="Tirer / retour menu" && fr.rows[2].control=="Rond",
        "French PlayStation fire/back share one physical callout");
    const auto fr_xbox=make_pad_info_view(PadInfoLocale::fr,true,PadLabelFamily::xbox);
    check(fr_xbox.rows[2].action=="Tirer / retour menu" && fr_xbox.rows[2].control=="B",
        "French Xbox fire/back share one physical callout");
    for(unsigned i=0;i<kPadInfoStrings.size();++i)
        check(pad_info_strings(static_cast<PadInfoLocale>(i)).actions[2].find(" / ")!=std::string_view::npos,
            "all locales include contextual return in fire callout");
    check(fr.status=="PlayStation" && fr.rows[0].control=="Stick gauche" &&
          fr.rows[1].control=="Croix" && fr.back_control=="Rond",
          "French PlayStation labels follow detected family");
    const auto pl=make_pad_info_view(PadInfoLocale::pl,true,PadLabelFamily::playstation);
    check(pl.rows[0].action=="Ruch" && pl.rows[1].control==u8"Krzy\u017cyk" &&
          pl.back_control==u8"K\u00f3\u0142ko","Polish PlayStation labels");
    check(pad_info_locale_from_label("/C:J\xe4ZYK")==PadInfoLocale::pl &&
          pad_info_locale_from_label("/C:JEZYK")==PadInfoLocale::pl &&
          pad_info_locale_from_label("/C:J\xcaZYK")==PadInfoLocale::pl &&
          pad_info_locale_from_label(u8"/C:J\u0118ZYK")==PadInfoLocale::pl,
          "Polish native label encodings");
    check(pad_polish_caption_set(pad_polish_caption_marker("/C:Sterowanie")|
          pad_polish_caption_marker("/C:Nowa gra")), "Polish independent native captions");
    check(pad_polish_caption_set(pad_polish_caption_marker("STEROWANIE")|
          pad_polish_caption_marker("/C:OPCJE")), "Polish controls and options");
    check(!pad_polish_caption_set(pad_polish_caption_marker("/C:OPCJE")) &&
          !pad_polish_caption_set(pad_polish_caption_marker("/C:STEROWANIE")) &&
          !pad_polish_caption_marker("/C:STEROWANIE TEST"), "single or unrelated caption refused");
    check(make_pad_info_view(static_cast<PadInfoLocale>(999),false,
          PadLabelFamily::xbox).status=="No controller connected","unknown locale fallback");
    // Native DirectInput keyboard merge never replaces physical keyboard
    // state or changes failed reads, unauthenticated contexts or background.
    std::uint8_t keys[256]{};
    keys[0x39] = 0x80; // unrelated physical Space
    keys[0xC8] = 0x80; // physical Up
    const auto menu_actions = pad_action_bit(PadAction::up) |
        pad_action_bit(PadAction::down) | pad_action_bit(PadAction::confirm) |
        pad_action_bit(PadAction::cancel) | pad_action_bit(PadAction::jump);
    check(!merge_pad_menu_keys(PadContext::inactive, true, 0, 256, keys, menu_actions),
          "unknown scene cannot inject");
    check(!merge_pad_menu_keys(PadContext::gameplay, true, 0, 256, keys, menu_actions),
          "gameplay not routed through menu bridge");
    check(!merge_pad_menu_keys(PadContext::menu, false, 0, 256, keys, menu_actions),
          "background cannot inject");
    check(!merge_pad_menu_keys(PadContext::menu, true, -1, 256, keys, menu_actions) &&
          !merge_pad_menu_keys(PadContext::menu, true, 0, 255, keys, menu_actions),
          "invalid native keyboard read cannot inject");
    check(!keys[0x1C] && !keys[0x01] && !keys[0xD0] && keys[0x39] == 0x80,
          "refused buffers untouched");
    check(merge_pad_menu_keys(PadContext::menu, true, 0, 256, keys, menu_actions) == 3 &&
          keys[0xC8] == 0x80 && keys[0xD0] == 0x80 &&
          keys[0x1C] == 0x80 && keys[0x01] == 0x80 && keys[0x39] == 0x80,
          "merge preserves existing physical state and adds menu-only keys");
    std::uint8_t video_keys[256]{};
    check(merge_pad_menu_keys(PadContext::video, true, 0, 256, video_keys, menu_actions) == 1 &&
          video_keys[0x01] == 0x80 && !video_keys[0x1C] &&
          !video_keys[0xC8] && !video_keys[0xD0], "VIDEO receives only back");
    std::uint8_t info_keys[256]{};
    info_keys[0x39]=0x80;
    check(merge_pad_menu_keys(PadContext::controller_info,true,0,256,info_keys,
          menu_actions)==1 && info_keys[0x01]==0x80 && info_keys[0x39]==0x80 &&
          !info_keys[0x1C] && !info_keys[0xC8] && !info_keys[0xD0],
          "authenticated controller page receives only back, preserves keyboard");
    // Separate scoped suppression, never part of the general merge.
    info_keys[0x1C]=0x81;info_keys[0x9C]=0x80;
    info_keys[0xC8]=0x80;info_keys[0x1E]=0x80;
    check(!suppress_controller_info_keys(false,true,0,256,info_keys) &&
          !suppress_controller_info_keys(true,false,0,256,info_keys) &&
          !suppress_controller_info_keys(true,true,-1,256,info_keys) &&
          !suppress_controller_info_keys(true,true,0,255,info_keys) &&
          info_keys[0x1C]==0x81,"unowned/failed/background keyboard untouched");
    check(suppress_controller_info_keys(true,true,0,256,info_keys)==4 &&
          info_keys[0x1C]==1 && !info_keys[0x9C] && !info_keys[0x39] &&
          !info_keys[0xC8] && info_keys[0x01]==0x80 && info_keys[0x1E]==0x80,
          "controller page suppresses calibration keys only");
    for(unsigned i=0;i<138;++i)
        check(suppress_controller_info_ipt(true,true,true,i,{})==(i==9),
              "only native menu confirm is blocked");
    check(!suppress_controller_info_ipt(false,true,true,9,{}) &&
          !suppress_controller_info_ipt(true,false,true,9,{}) &&
          !suppress_controller_info_ipt(true,true,false,9,{}) &&
          !suppress_controller_info_ipt(true,true,true,9,"Menu_Annuler") &&
          suppress_controller_info_ipt(true,true,true,9,"Action_Menu_Valider"),
          "IPT suppression refuses unknown state, name or table");

    // Candidate retail IPT inspection rejects implausible addresses/layouts.
    check(!ipt_header_plausible({0,0}) &&
          !ipt_header_plausible({513,0x10000}) &&
          !ipt_header_plausible({28,0xfffffffcu}) &&
          !ipt_header_plausible({28,0x10001}) &&
          ipt_header_plausible({128,0x10000}), "bounded candidate table");
    check(!ipt_entry_plausible({1,0,0x10000,0,0,1}) &&
          !ipt_entry_plausible({1,0x10000,0x10000,0,0,2}) &&
          ipt_entry_plausible({1,0x10000,0x10000,1,0,1}), "candidate entry bounds");
    IptNames native_names{};
    for(auto& n:native_names) std::strcpy(n.data(),"candidate");
    std::strcpy(native_names[0].data(),"Pad_AxeX");
    std::strcpy(native_names[1].data(),"Pad_AxeY");
    std::strcpy(native_names[10].data(),"Action_Sauter");
    std::strcpy(native_names[11].data(),"Action_Tirer");
    check(ipt_reference_anchors(native_names)==15u,"four distinct name anchors");
    native_names[11].fill('x');
    check(!ipt_name_plausible(native_names[11]) && !ipt_reference_anchors(native_names),
          "unterminated name refuses candidate");
    check(!ipt_entry_changed({0,0,0,1,0,1},{0,0,0,12,0,1}) &&
           ipt_entry_changed({0,0,0,1,0,1},{0,0,0,-1,0,1}) &&
           ipt_entry_changed({0,0,0,1,0,1},{0,0,0,1,0x3f000000,1}),
           "probe ignores age counters, records sign or analog changes");

    IptActionReadback byte_active{1,0x10000,0x10000,1,0,1,{0xff,0xaa,0x55}};
    check(ipt_entry_plausible(byte_active),"native active is a byte; padding is not BOOL");
    check(ipt_entry_plausible({0,0,0,0,0,0}),"unused native entry allowed");
    check(ipt_calibrated_axis(-1.f,-50,2,50)==-50.f &&
          ipt_calibrated_axis(1.f,-50,2,50)==50.f &&
          ipt_calibrated_axis(0.f,-50,2,50)==2.f &&
          ipt_calibrated_axis(.5f,-50,2,50)==26.f,"signed native calibration");
    a=active(PadContext::pause_menu);a.south=true;a.dpad_up=true;
    check(has(pad_actions(a),PadAction::confirm) && has(pad_actions(a),PadAction::up),
          "verified in-game pause has menu semantics");
    IptReadbacks retail{};
    for(unsigned i=0;i<retail.size();++i) {
        retail[i].keyword_count=kRetailIptCounts[i];
        retail[i].keywords=0x10000u+i*0x100u;
        retail[i].active=1;
    }
    check(ipt_retail_structure({138,0x20000},retail),"CD stripped-name fingerprint");
    check(!ipt_retail_structure({137,0x20000},retail),"wrong table length");
    retail[10].keyword_count++;
    check(!ipt_retail_structure({138,0x20000},retail),"wrong action layout");
    retail[10].keyword_count--;
    retail[0].keywords=0;
    check(!ipt_retail_structure({138,0x20000},retail),"missing keyword buffer");
    PadTransitionGate movie_gate;
    a=active(PadContext::first_cinematic); movie_gate.update(a);
    a.south=true;
    check(has(movie_gate.update(a).held,PadAction::skip),"first native movie skip");
    a.context=PadContext::cinematic;
    check(!movie_gate.update(a).held,"held skip cannot cross movie boundary");
    a.context=PadContext::learn_cinematic;
    check(!movie_gate.update(a).held,"held skip cannot cross Learn10 boundary");
    a.south=false;movie_gate.update(a);a.south=true;
    check(has(movie_gate.update(a).held,PadAction::skip),"fresh Learn10 skip");
    PadTransitionGate map_gate;
    a=active(PadContext::world_map);map_gate.update(a);
    a.left_x=32767;a.south=true;
    const auto map=map_gate.update(a);
    check(has(map.held,PadAction::right) && has(map.held,PadAction::confirm) &&
          has(map.held,PadAction::jump) && map.movement.x==0.f &&
          !has(map.held,PadAction::fire),
          "world map uses directions and confirm plus native jump, not general gameplay");
    a.south=false;
    check(!has(map_gate.update(a).held,PadAction::jump),"map jump release");
    a.south=true;
    check(has(map_gate.update(a).pressed,PadAction::jump),"fresh map jump");
    a=active(PadContext::menu);a.south=true;
    check(!has(pad_actions(a),PadAction::jump),"ordinary menu has no native jump");
    a=active(PadContext::world_map);a.south=true;a.foreground=false;
    check(!pad_actions(a),"background map jump refused");
    a.foreground=true;
    a.context=PadContext::gameplay;
    check(!map_gate.update(a).held,"map confirm cannot leak into gameplay");
    check(pad_playable_scene_id("Learn_10")==1, "Learn_10 has special handover");
    const auto first=pad_playable_scene_id("LEARN_30");
    const auto next=pad_playable_scene_id("learn_31");
    check(first && next && first!=next, "distinct consecutive gameplay scenes");
    for(auto name:kPadPlayableScenes) {
        const auto id=pad_playable_scene_id(name);
        check(id && pad_gameplay_scene_ready(id,true,true,true), "catalog scene available");
        check(!pad_gameplay_scene_ready(id,false,true,true), "loading refuses gameplay");
        check(!pad_gameplay_scene_ready(id,true,false,true), "pause refuses gameplay");
    }
    for(auto name:{"", "menu", "mapmonde", "jail_10", "jail_20", "bast_09",
                   "batam_10", "batam_20", "nego_10", "poloc_10", "poloc_20",
                   "poloc_30", "poloc_40", "raycap", "end_10", "staff_10",
                   "learn_20", "learn_30_extra", "unrecognized"}) {
        check(!pad_playable_scene_id(name), "non-gameplay map excluded");
    }
    check(!pad_gameplay_scene_ready(1,true,true,false), "Learn10 intro protected");
    check(pad_gameplay_scene_ready(first,true,true,false), "other levels independent of story");
    check(!pad_gameplay_scene_ready(0,true,true,true), "unknown refuses gameplay");
    check(!pad_gameplay_scene_ready(999,true,true,true), "out of range refuses gameplay");
    PadTransitionGate scene_gate;
    a=active();a.scene_id=first;scene_gate.update(a);
    a.south=true;a.left_x=32767;
    check(has(scene_gate.update(a).held,PadAction::jump), "first scene input");
    a.scene_id=next;
    const auto boundary=scene_gate.update(a);
    check(!boundary.held && has(boundary.released,PadAction::jump) &&
          boundary.movement.x==0.f, "same-context level transition releases all");
    check(!scene_gate.update(a).held, "held input across new level blocked");
    a.south=false;a.left_x=0;scene_gate.update(a);
    a.south=true;a.left_x=32767;
    const auto fresh=scene_gate.update(a);
    check(has(fresh.pressed,PadAction::jump) && fresh.movement.x>0.f, "fresh input in next level");
    const auto jump=pad_action_bit(PadAction::jump);
    const auto target=pad_action_bit(PadAction::target);
    const auto knowledge=pad_action_bit(PadAction::world_knowledge);
    const auto murphy=pad_action_bit(PadAction::murphy);
    for (const unsigned index : {10u, 15u, 21u}) {
        const auto* binding = pad_gameplay_ipt_binding(index,jump);
        check(binding && binding->index == index, "South jumps, resurfaces and advances dialogue");
    }
    for(unsigned index=0;index<138;++index) {
        const auto* map_binding=pad_world_map_ipt_binding(index,jump);
        check(bool(map_binding)==(index==10 || index==21),
              "map South permits only jump and next dialogue");
        check(!pad_world_map_ipt_binding(index,0) &&
              !pad_world_map_ipt_binding(index,target) &&
              !pad_world_map_ipt_binding(index,pad_action_bit(PadAction::confirm)),
              "map action requires fresh South jump semantic");
    }
    check(pad_world_map_ipt_binding(21,jump)->name_fragment=="textesuivant",
          "map dialogue uses named native action");
    for (const unsigned index : {13u, 14u}) {
        const auto* binding = pad_gameplay_ipt_binding(index,target);
        check(binding && binding->index == index, "left trigger targets or dives");
    }
    check(!pad_gameplay_ipt_binding(22,knowledge) && !pad_gameplay_ipt_binding(22,murphy),
          "F1 uses native keyboard only, no duplicate predicate");
    std::uint8_t f1keys[256]{};
    f1keys[0x39]=0x80;
    check(merge_pad_f1_key(PadContext::gameplay,true,0,256,f1keys,knowledge) &&
          f1keys[0x3B]==0x80 && f1keys[0x39]==0x80,"knowledge reaches native F1");
    f1keys[0x3B]=0;
    check(merge_pad_f1_key(PadContext::gameplay,true,0,256,f1keys,murphy) &&
          f1keys[0x3B]==0x80,"Murfy shares native F1");
    f1keys[0x3B]=0;
    check(!merge_pad_f1_key(PadContext::gameplay,true,0,256,f1keys,jump) &&
          !merge_pad_f1_key(PadContext::gameplay,false,0,256,f1keys,knowledge) &&
          !merge_pad_f1_key(PadContext::gameplay,true,-1,256,f1keys,knowledge) &&
          !merge_pad_f1_key(PadContext::gameplay,true,0,255,f1keys,knowledge) &&
          !merge_pad_f1_key(PadContext::pause_menu,true,0,256,f1keys,knowledge) &&
          !f1keys[0x3B],"F1 refuses invalid or unrelated input");
    f1keys[0x3B]=0x80;
    check(!merge_pad_f1_key(PadContext::gameplay,true,0,256,f1keys,0) &&
          f1keys[0x3B]==0x80,"physical F1 survives controller release");
    check(!pad_gameplay_ipt_binding(14,jump) && !pad_gameplay_ipt_binding(15,target),
          "swimming routes not reversed");
    check(!pad_gameplay_ipt_binding(22,jump) && !pad_gameplay_ipt_binding(22,0),
          "knowledge cannot leak from unrelated buttons");
    for(unsigned index=0;index<138;++index) {
        const auto* b=pad_gameplay_ipt_binding(index,0xffffffffu);
        const bool known=index==10 || index==11 || index==13 || index==14 ||
            index==15 || index==16 || index==17 || index==21 || index==24;
        check(bool(b)==known,"only explicit gameplay action indices");
        if(b) check(!b->name_fragment.empty(),"every binding names its reference action");
    }
    std::cout << "SDL3 Dreamcast mapping / focus / hotplug policy: OK\n";
}
