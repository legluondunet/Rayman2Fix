#include "rayman2fix/murfy_glyph_probe.hpp"
#include <string_view>
#include "rayman2fix/murfy_prompt_device.hpp"
#include "rayman2fix/murfy_tutorial_text.hpp"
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
static_assert(murfy_session_mode(false,0,L'\0')==8u);
static_assert(murfy_session_mode(true,0,L'\0')==0u);
static_assert(murfy_session_mode(true,1,L'0')==0u);
static_assert(murfy_session_mode(true,1,L'6')==6u);
static_assert(murfy_session_mode(true,1,L'7')==7u);
static_assert(murfy_session_mode(true,1,L'8')==0u);
static_assert(murfy_session_mode(true,2,L'7')==0u);
static_assert(murfy_real_tutorial(8) && murfy_real_tutorial(7));
static_assert(!murfy_real_tutorial(6) && !murfy_real_tutorial(0));
static_assert(murfy_device_selection(8) && murfy_device_selection(7) && murfy_device_selection(6));
static_assert(!murfy_device_selection(1) && !murfy_device_selection(0));
static_assert(murfy_probe_page_number('1')==1u);
static_assert(murfy_probe_page_number('5')==5u);
static_assert(murfy_probe_page_number('0')==0u);
static_assert(murfy_probe_page_number('6')==6u);
static_assert(murfy_probe_page_number('x')==0u);
static_assert(murfy_probe_text(0)==nullptr);
static_assert(murfy_probe_text(7)==nullptr);
constexpr bool device_policy_test() {
    using D=MurfyPromptDevice;
    MurfyPromptSelection s;
    if(s.update(true,true,1,D::playstation,false,false)!=D::keyboard)return false;
    if(s.update(true,true,1,D::playstation,true,false)!=D::playstation)return false;
    if(s.update(true,true,1,D::playstation,false,false)!=D::playstation)return false;
    if(s.update(true,true,2,D::xbox,true,false)!=D::xbox)return false;
    if(s.update(true,true,2,D::xbox,false,true)!=D::keyboard)return false;
    if(s.update(true,true,1,D::playstation,true,true)!=D::playstation)return false;
    if(s.update(true,true,1,D::playstation,true,false)!=D::playstation)return false;
    if(s.update(true,false,0,D::generic,false,false)!=D::keyboard)return false;
    if(s.update(true,true,1,D::playstation,true,false)!=D::playstation)return false;
    // Inactive/scene reload and transient loss of a sample must not
    // restore keyboard prompts while the player still uses the controller.
    if(s.update(false,true,1,D::playstation,true,false)!=D::playstation)return false;
    if(s.update(false,false,0,D::generic,false,false)!=D::playstation)return false;
    if(s.update(true,true,1,D::playstation,false,false)!=D::playstation)return false;
    if(s.update(true,true,1,D::playstation,false,true)!=D::keyboard)return false;
    if(s.update(false,true,1,D::playstation,false,false)!=D::keyboard)return false;
    if(s.update(true,true,1,D::playstation,true,false)!=D::playstation)return false;
    if(s.update(true,false,0,D::generic,false,false)!=D::keyboard)return false;
    return true;
}
static_assert(device_policy_test());
constexpr auto tutorial_demo=rewrite_murfy_key_spans(
    "/o400:Example /o200:Q/o400: /o200:Spazio/o400:/L:/o200:F1 /o400:end","ABD");
static_assert(tutorial_demo.valid);
static_assert(tutorial_demo.view()=="/o400:Example /o800:A/o400: /o800:B/o400:/L:/o800:D /o400:end");
static_assert(!rewrite_murfy_key_spans("/o200:Ly/o400:","A").valid);
static_assert(!rewrite_murfy_key_spans("/o200:Q/o400:/o200:Q/o400:","A").valid);
static_assert(!rewrite_murfy_key_spans("/o200:Q","A").valid);
static_assert(!adapt_murfy_tutorial(kMurfyTutorialPlans[0],"/o200:Q/o400:").valid);
static_assert(kMurfyTutorialPlanCount==29);
// Reconstructed visible sentence from the owner screenshot; this is not
// a dump of the original localization bytes.
constexpr MurfyTutorialPlan shell_plan{561,"BA",{}};
constexpr std::string_view shell_demo="/o400:Presse /o200:Space/o400: pour accelerer/L:et /o200:Q/o400: pour quitter l'obus.:";
static_assert(murfy_tutorial_locale(shell_plan,shell_demo)==4);
constexpr auto shell_adapted=adapt_murfy_tutorial(shell_plan,shell_demo,2);
static_assert(shell_adapted.valid);
static_assert(shell_adapted.view().find("/o800:B/o400:")!=std::string_view::npos);
static_assert(shell_adapted.view().find("/o800:A/o400:")!=std::string_view::npos);
static_assert(!adapt_murfy_tutorial(MurfyTutorialPlan{560,"BA",{}},shell_demo,2).valid);
static_assert(!adapt_murfy_tutorial(shell_plan,"/o400:Presse /o200:Space/o400: pour accelerer et /o200:Q/o400: pour quitter le jeu.",2).valid);
static_assert(!adapt_murfy_tutorial(shell_plan,"/o400:Presse Space pour accelerer et Q pour quitter l'obus.",2).valid);

constexpr auto charge_demo=rewrite_murfy_charged_shot("/o200:Ly/o400: /o200:Space/o400:/E5:/E4:/E1:",258);
static_assert(charge_demo.valid && charge_demo.view()=="/o200:Ly/o400: /o800:B/o400:/E5:/E4:/E1:");
constexpr auto charge_reply=rewrite_murfy_charged_shot("/o0:/o200:Spazio/o0:/p500: /d0:OK !/d1:/E1:",259);
static_assert(charge_reply.valid && charge_reply.view()=="/o0:/o800:B/o0:/p500: /d0:OK !/d1:/E1:");
static_assert(!rewrite_murfy_charged_shot("/o200:Space/o400:",259).valid);
static_assert(!rewrite_murfy_charged_shot("/o200:Space/o400:/o200:Spazio/o400:",258).valid);
static_assert(!rewrite_murfy_charged_shot("/o200:Space/o400:/o200:Space/o400:",258).valid);
static_assert(!rewrite_murfy_charged_shot("/o200:Ly/o400:",258).valid);
constexpr auto swim_demo=rewrite_murfy_key_spans("/o400:swim /o800:p/o400:/L:dive /o200:W/o400:/L:surface /o200:Q/o400:","jLA");
static_assert(swim_demo.valid);
static_assert(swim_demo.view()=="/o400:swim /o800:j/o400:/L:dive /o800:L/o400:/L:surface /o800:A/o400:");
static_assert(!rewrite_murfy_key_spans("/o200:W/o400:/o200:Q/o400:","jLA").valid);
static_assert(!rewrite_murfy_key_spans("/o800:p/o400:/o200:Q/o400:/o200:Q/o400:","jLA").valid);
constexpr auto movement_demo=rewrite_murfy_key_spans("/o400:Move /o800:p/o400:","j");
static_assert(movement_demo.valid && movement_demo.view()=="/o400:Move /o800:j/o400:");
static_assert(!rewrite_murfy_key_spans("/o800:p/o400:/o800:p/o400:","j").valid);
static_assert(!rewrite_murfy_key_spans("/o200:Q/o400:/o800:p/o400:","jA").valid);
constexpr auto target_demo=rewrite_murfy_key_spans("/o200:Ctrl/o400:","T");
static_assert(target_demo.valid && target_demo.view()=="/o800:L/o400:");
static_assert(!rewrite_murfy_key_spans("/o200:W/o400:","T").valid);
static_assert(!rewrite_murfy_key_spans("/o200:Ctrl/o400:","L").valid);
constexpr auto knowledge_demo=rewrite_murfy_key_spans("/o200:J/o400:","u");
static_assert(knowledge_demo.valid && knowledge_demo.view()=="/o800:u/o400:");
static_assert(rewrite_murfy_key_spans("/o200:F1/o400:","u").valid);
static_assert(!rewrite_murfy_key_spans("/o200:Q/o400:","u").valid);
constexpr std::string_view camera_demo="/o400:Camera /o200:Ctrl/o400:, /o200:0/o400:, /o200:A/o400:, /o200:End/o400: et /o200:Z/o400:.";
constexpr auto camera_adapted=rewrite_murfy_camera(camera_demo,4);
static_assert(camera_adapted.valid);
static_assert(camera_adapted.view()=="/o400:Tourne la camera avec/L:/o800:j/o400: stick droit ou /o200:LB/o400: ou /o200:RB/o400:./L:Recentre avec /o800:L/o400:.:");
constexpr auto camera_ps=rewrite_murfy_camera(camera_demo,4,2);
static_assert(camera_ps.valid);
static_assert(camera_ps.view()=="/o400:Tourne la camera avec/L:/o800:j/o400: stick droit ou /o200:L1/o400: ou /o200:R1/o400:./L:Recentre avec /o800:L/o400:.:");
static_assert(!rewrite_murfy_camera(camera_demo,4,3).valid);
static_assert(rewrite_murfy_key_spans("/o200:J/o400:","u",4).view()=="croix dir. /o800:u/o400:");
static_assert(rewrite_murfy_key_spans("/o200:F1/o400:","D",4).view()=="croix dir. /o800:D/o400:");
static_assert(!rewrite_murfy_key_spans("/o200:F1/o400:","D",5).valid);
static_assert(!rewrite_murfy_camera(camera_demo,0).valid);
static_assert(!rewrite_murfy_camera(camera_demo,5).valid);
static_assert(!rewrite_murfy_camera("/o200:Ctrl/o400:",4).valid);
static_assert(murfy_tutorial_slot_count()==572u);
static_assert(murfy_prompt_scope(true,PadContext::gameplay));
static_assert(murfy_prompt_scope(true,PadContext::world_map));
static_assert(!murfy_prompt_scope(false,PadContext::world_map));
static_assert(murfy_prompt_scope(true,PadContext::menu));
static_assert(murfy_prompt_scope(true,PadContext::pause_menu));
static_assert(!murfy_prompt_scope(true,PadContext::cinematic));
bool tutorial_storage_test() {
    constexpr std::string_view source="/o400:Example /o200:Q/o400:";
    const MurfyTutorialPlan plan{1,"A",{{{unsigned(source.size()),murfy_tutorial_hash(source)},{0,0},{0,0},{0,0},{0,0}}}};
    MurfyTutorialVariant pair;
    if(pair.select(false) || pair.prepare(plan,"bad"))return false;
    if(!pair.prepare(plan,source))return false;
    const auto* original=pair.select(false);
    const auto* adapted=pair.select(true);
    if(!pair.owns(original)||!pair.owns(adapted)||original==adapted)return false;
    if(std::string_view(original)!=source || std::string_view(adapted)!="/o400:Example /o800:A/o400:")return false;
    if(pair.prepare(plan,"bad")||!pair.prepare(plan,source))return false;
    return original==pair.select(0)&&adapted==pair.select(1)&&adapted==pair.select(2)&&original==pair.select(3);
}
bool camera_family_storage_test() {
    const MurfyTutorialPlan plan{528,"K",{{{0,0},{0,0},{0,0},{0,0},{unsigned(camera_demo.size()),murfy_tutorial_hash(camera_demo)}}}};
    MurfyTutorialVariant text;
    if(!text.prepare(plan,camera_demo))return false;
    const auto* xbox=text.select(1);
    const auto* ps=text.select(2);
    const auto* original=text.select(0);
    return xbox!=ps && text.owns(xbox) && text.owns(ps) && text.owns(original) &&
           std::string_view(xbox)==camera_adapted.view() && std::string_view(ps)==camera_ps.view() &&
           std::string_view(original)==camera_demo && text.select(3)==original;
}
int main() {
    if(!tutorial_storage_test() || !camera_family_storage_test())return 4;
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
