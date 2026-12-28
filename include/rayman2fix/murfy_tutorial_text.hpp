#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace r2fix {
// Semantically reviewed tutorial handles. No game text is embedded.
// Each row contains exact owner-source fingerprints in EN, ES, IT, DE, FR order.
// Action codes: A jump, B fire, D recall, u knowledge, j movement,
// T targeting/strafe, L dive, K camera (one verified key list),
// U/V left-stick up/down, S slowdown (native direction or down key),
// R bonus race alternation, C retry/exit.
struct MurfyTextIdentity { unsigned length; std::uint64_t hash; };
struct MurfyTutorialPlan {
    unsigned handle;
    std::string_view glyphs;
    std::array<MurfyTextIdentity,5> identities;
};
inline constexpr MurfyTutorialPlan kMurfyTutorialPlans[]={
    {178,"AT", {{{86,0x1dc87e3c9ec84e5fULL}, {94,0x3121e2ddaa0a2057ULL}, {90,0x0896970e51fd4153ULL}, {98,0xec65ef76a3bf9a1fULL}, {98,0x4009897ef9d3cdcaULL}}}},
    {213,"A", {{{85,0x1febc92edae4023aULL},{80,0x266a0a307569c3ecULL},{70,0xbc2d24aa45737831ULL},{78,0xf6e2f8d4b068b036ULL},{82,0x436504ef3fa4a2afULL}}}},
    {214,"T", {{{80,0x5851953a683c2495ULL},{74,0x3e2b4322b9223d16ULL},{80,0xd35e84566b8653c0ULL},{85,0xda51a22b5744b0e2ULL},{91,0x1981d45fbc06d558ULL}}}},
    {258,"H", {{{94,0x6c43c08dcfc414bbULL},{92,0xbf4306a0eb13e65bULL},{94,0x97475b305e4e2b51ULL},{96,0xd4352b3562973012ULL},{95,0x4ddec7331182b47fULL}}}},
    {259,"H", {{{71,0xe3f9b60f3d92a30dULL},{77,0x163c0f3f5542a9b2ULL},{73,0xf035b300cac77df9ULL},{79,0x286b1a9c876acea1ULL},{86,0x809188868d58c66eULL}}}},
    {466,"j", {{{71,0x93b57bb036869ac1ULL},{72,0x4dfad432f5841462ULL},{69,0x59413811f76b0726ULL},{68,0x6fb9a39ef90cd64fULL},{69,0x593e3def56f55f95ULL}}}},
    {467,"A", {{{39,0x63e8159b6850f99fULL},{40,0x42f313964f10d06dULL},{40,0x4570a35a040419bfULL},{40,0x87eb42439d50707aULL},{42,0x927f0e3cbd1121e3ULL}}}},
    {470,"jA", {{{72,0xb0b6d67e241d844cULL},{81,0x1d552fed0617448dULL},{73,0xe73eea5882d45a83ULL},{72,0x7e4a21a0febaa827ULL},{79,0xefd467ea57aeb097ULL}}}},
    {471,"jT", {{{99,0x26f92e31093a567fULL}, {89,0x21f92476613bf2b6ULL}, {100,0x7a7c1e9e27458b53ULL}, {113,0x2936a37dd25fd7e5ULL}, {110,0x65500fd1482f7d2aULL}}}},
    {474,"j", {{{92,0xb48ef1eb7b2ac321ULL},{87,0x0e837ec72762b38fULL},{88,0xeb9c7ab3e953d575ULL},{88,0xcf260e386b6d588dULL},{89,0x6d51247968fb17daULL}}}},
    {475,"AB", {{{95,0x472a12352848757dULL},{98,0xe18bd80abb92b103ULL},{105,0x434521cdb1a04165ULL},{98,0xb063fc11ebe82159ULL},{102,0xe0134b57cb93ddb4ULL}}}},
    {478,"A", {{{84,0xd3cf525cc6757205ULL},{93,0x972cd3becd8d00c1ULL},{94,0xfea03312ae62d666ULL},{90,0x9a768969f58fd6ebULL},{96,0x0c0d51bb79cfe308ULL}}}},
    {482,"T", {{{60,0x95c764d120def330ULL},{56,0xd43aa03bd0a3da1bULL},{72,0xa2a04cd0d5210d92ULL},{64,0xa7eda8050252c827ULL},{61,0xce3eff647494d7abULL}}}},
    {488,"R", {{{124,0x1d17928be2bb4429ULL},{122,0x182f614e69aefa9dULL},{120,0x4dd6ccb9cf934a98ULL},{121,0x19276c13c40ce0deULL},{113,0x86cea8581087693dULL}}}},
    {489,"C", {{{102,0x2a4eed42fc980d5eULL},{98,0x2bde63b61b9ea0bfULL},{94,0x0ddee07bbb313991ULL},{94,0x8d770f1105d8e2a8ULL},{96,0xee4bc4edff852db9ULL}}}},
    {492,"A", {{{60,0xebb69850ffd8f2fdULL},{62,0xc1edf64d05fd23e0ULL},{61,0x0afac59cbdf76971ULL},{63,0x5ed5ee8fbae13a0aULL},{66,0x06219a79f22d12e7ULL}}}},
    {499,"AT", {{{112,0x9730030c37ba99bcULL},{105,0x085d617d50515131ULL},{103,0x096d62de3f67295eULL},{111,0x0d8594a0e762cc3cULL},{113,0xbf0b9c7daee71786ULL}}}},
    {512,"D", {{{64,0x387ec3d2d0e2c8ecULL},{68,0x4d472bfd3b7005cbULL},{64,0x7796277fe1892e83ULL},{61,0xe1ef0fad6f47a0d5ULL},{73,0x536c4f150da9f3dcULL}}}},
    {514,"ABD", {{{120,0x66c730c92f0cef55ULL},{121,0x03022fcc489cd251ULL},{116,0x06353a8f3aebed8dULL},{123,0x8331288f90f7c24aULL},{125,0x3dc4accd97388394ULL}}}},
    {521,"u", {{{64,0x5ffcd6c3e9248d01ULL},{68,0x964031c360d3f31dULL},{62,0xbd5d1cd6b0c8dc64ULL},{57,0xca3a7c761ab21f1cULL},{71,0xa056dd4c4fe9619fULL}}}},
    {522,"u", {{{88,0xcac86a0a6fd2616bULL},{97,0xca6b801302e48f47ULL},{92,0xadae3212dbfa4ca1ULL},{91,0xbeac50db18ac1e35ULL},{99,0xf21b4dd7b6d7c11aULL}}}},
    {523,"AA", {{{108,0x30e9bdf51a6b0771ULL},{107,0xbe7b6eff9382571dULL},{102,0xd7c3dc2a89004c72ULL},{115,0x864fdf087f36c321ULL},{105,0xa698c7b6bc26a361ULL}}}},
    {525,"AA", {{{97,0x0a10b0624a555ec8ULL},{90,0x6f671199804581d0ULL},{96,0xc63cd5c781bae12dULL},{103,0x6f190d6167a45c45ULL},{104,0x5f3f308097736051ULL}}}},
    {527,"A", {{{81,0x1b540277653bb890ULL},{84,0xd62464207b1c1783ULL},{81,0x05b076a9a98f64aaULL},{85,0xcf084cd4a36272f6ULL},{88,0x8356bff36cef06eeULL}}}},
    {528,"K", {{{121,0xd4e0ffe8a9c9ebdeULL},{118,0xc6ac08a928ecc8c7ULL},{122,0x86e99e90df609ffcULL},{115,0xc6b8f3c4790e3031ULL},{121,0x1662c46b96c58c6eULL}}}},
    {530,"jLA", {{{103,0xeb2265b24d844504ULL},{114,0x535c8fffd73aef43ULL},{114,0x6bdca80dbca23766ULL},{94,0xd50861b75b8885acULL},{118,0x6a7b9c1d007c1680ULL}}}},
    {554,"A", {{{63,0x9321409272f09138ULL},{56,0xc3cbf5cb9621b39cULL},{65,0x52d5201755936d7fULL},{68,0x6f7c26b173c6a0d5ULL},{60,0x12c27943af1bd672ULL}}}},
    {555,"B", {{{68,0x45d32d559b3bc5bfULL},{61,0xf9d0cc6a08f9ec12ULL},{70,0x657b2bc68757e3e6ULL},{70,0xa874b07934bbd305ULL},{62,0xd9a3b4ca15810397ULL}}}},
    {561,"BA", {{{78,0xd8481e54d86ce445ULL}, {88,0x1302690327ae4d6aULL}, {83,0x8a8c5907e62c53adULL}, {79,0x3f6af5eca0a324adULL}, {86,0x3d791f4ce0ad4eaeULL}}}},
    {565,"A", {{{64,0x2c8a68a32de613a9ULL},{54,0x67e2a017caca6c68ULL},{56,0xb94aeaaddfaae2d8ULL},{64,0xa4ef58b5729b228eULL},{60,0x12c27943af1bd672ULL}}}},
    {566,"B", {{{61,0xa7d897d09133326cULL},{62,0x20f0b52c163253fcULL},{62,0xf0da753dcf7f1e76ULL},{68,0x7943765ab212b807ULL},{62,0x2a767618bd1b5277ULL}}}},
    {571,"B", {{{88,0x88166fe8e52f133bULL},{89,0x6076b9a80fdf723dULL},{81,0x1c5e05c33aeb246bULL},{87,0x209beb10ef2f1457ULL},{91,0xc7c88f1aa3cac5d8ULL}}}},
    {575,"UV", {{{83,0x3dc1712022c480fbULL}, {89,0x1f2cea130e708e42ULL}, {81,0x5e35faae7cc24236ULL}, {86,0xc695efcd7fd49b92ULL}, {98,0x549ce77fd6b13aa6ULL}}}},
    {594,"S", {{{58,0x9be070616481dfd5ULL}, {63,0x8e50ca1153a76629ULL}, {57,0xcf98e501b0fd7669ULL}, {69,0x127dc396f07f8674ULL}, {63,0xed16813ed33336d5ULL}}}},
};
inline constexpr std::size_t kMurfyTutorialPlanCount=sizeof(kMurfyTutorialPlans)/sizeof(kMurfyTutorialPlans[0]);
constexpr unsigned murfy_tutorial_slot_count() noexcept {
    unsigned count=0;
    for(const auto& plan:kMurfyTutorialPlans)if(plan.handle>=count)count=plan.handle+1u;
    return count;
}
inline constexpr std::size_t kMurfyTutorialBufferSize=126; // original source read cap
inline constexpr std::size_t kMurfyTutorialOutputSize=160;
constexpr std::uint64_t murfy_tutorial_hash(std::string_view source) noexcept {
    std::uint64_t hash=14695981039346656037ULL;
    for(char c:source) {hash^=static_cast<unsigned char>(c);hash*=1099511628211ULL;}
    return hash;
}
constexpr int murfy_tutorial_locale(const MurfyTutorialPlan& plan,std::string_view source) noexcept {
    if(source.empty() || source.size()>=kMurfyTutorialBufferSize)return -1;
    const auto hash=murfy_tutorial_hash(source);
    for(std::size_t i=0;i<plan.identities.size();++i)
        if(plan.identities[i].length==source.size() && plan.identities[i].hash==hash)return int(i);
    return -1;
}
struct MurfyTutorialText {
    std::array<char,kMurfyTutorialOutputSize> bytes{};
    std::size_t size=0;
    bool valid=false;
    constexpr std::string_view view() const noexcept {return {bytes.data(),size};}
    constexpr bool append(std::string_view s) noexcept {
        if(s.size()>=bytes.size()-size)return false;
        for(char c:s)bytes[size++]=c;
        return true;
    }
};
// Called only after exact handle+source identity validation. Each action
// independently checks its original key; other text bytes remain unchanged.
constexpr MurfyTutorialText rewrite_murfy_key_spans(std::string_view source,
                                                 std::string_view glyphs,int locale=-1) noexcept {
    MurfyTutorialText result{};
    if(source.empty() || source.size()>=kMurfyTutorialBufferSize || glyphs.empty() ||
       source.find('\0')!=std::string_view::npos)return {};
    constexpr std::string_view dpad_labels[5]={"D-pad ","cruceta ","croce dir. ","Steuerkreuz ","croix dir. "};
    if(locale < -1 || locale>=5)return {};
    // Retain the directional meaning when the source explicitly names an
    // individual arrow key; a generic stick glyph alone is ambiguous.
    constexpr std::string_view up_keys[5]={"Up","Arriba","Su","Hoch","Haut"};
    constexpr std::string_view down_keys[5]={"Down","Abajo","Gi\xf9","Runter","Bas"};
    constexpr std::string_view up_labels[5]={" up"," hacia arriba"," in su"," nach oben"," vers le haut"};
    constexpr std::string_view down_labels[5]={" down"," hacia abajo"," in gi\xf9"," nach unten"," vers le bas"};
    std::size_t cursor=0;
    if(glyphs.front()=='j') {
        constexpr std::string_view direction="/o800:p/o400:";
        const auto at=source.find(direction);
        const auto key=source.find("/o200:");
        if(at==std::string_view::npos || (key!=std::string_view::npos && at>=key) ||
           source.find(direction,at+1)!=std::string_view::npos ||
           !result.append(source.substr(0,at)) || !result.append("/o800:j/o400:"))return {};
        cursor=at+direction.size();
        glyphs.remove_prefix(1);
    }
    for(char action:glyphs) {
        const auto open=source.find("/o200:",cursor);
        if(open==std::string_view::npos)return {};
        const auto start=open+6;
        const auto end=source.find("/o400:",start);
        if(end==std::string_view::npos)return {};
        auto key=source.substr(start,end-start);
        const auto trimmed=key.find_last_not_of(' ');
        if(trimmed==std::string_view::npos)return {};
        const auto core=key.substr(0,trimmed+1);
        const bool expected=(action=='A'&&(core=="A"||core=="Q")) ||
            (action=='B'&&(core=="Space"||core=="SPACE"||core=="Spazio")) || (action=='D'&&core=="F1") ||
            (action=='L'&&(core=="W"||core=="Z"||core=="Y")) ||
            (action=='T'&&core=="Ctrl") || (action=='u'&&(core=="J"||core=="F1"));
        if(action=='U' || action=='V') {
            if(locale<0 || core!=(action=='U'?up_keys[locale]:down_keys[locale]) ||
               !result.append(source.substr(cursor,open-cursor)) ||
               !result.append("/o800:j/o400:") ||
               !result.append(action=='U'?up_labels[locale]:down_labels[locale]) ||
               !result.append(key.substr(trimmed+1)))return {};
            cursor=end+6; // closing format already emitted with the glyph
            continue;
        }
        const char glyph=action=='T'?'L':action;
        if(!expected || !result.append(source.substr(cursor,open-cursor)) ||
           ((action=='D'||action=='u') && locale>=0 && !result.append(dpad_labels[locale])) ||
           !result.append("/o800:") || !result.append(std::string_view(&glyph,1)) ||
           !result.append(key.substr(trimmed+1)))return {};
        cursor=end; // retain the original closing format tag
    }
    if(source.find("/o200:",cursor)!=std::string_view::npos || !result.append(source.substr(cursor)))return {};
    result.valid=true;
    return result;
}
// The five original camera keys do not map one-to-one to our horizontal
// rotation and target routes. After checking the complete original key list,
// replace this instructional sentence with three concise localized lines.
constexpr MurfyTutorialText rewrite_murfy_camera(std::string_view source,int locale,unsigned device=1) noexcept {
    MurfyTutorialText result{};
    constexpr std::string_view keys[5][5]={
        {"Ctrl","Q","0","End","W"}, {"Ctrl","0","Q","End","W"},
        {"Ctrl","0","Q","fine","W"}, {"STRG","0","Q","Ende","W"},
        {"Ctrl","0","A","End","Z"}
    };
    constexpr std::string_view rotate[5]={"Turn the camera with", "Gira la camara con", "Ruota la telecamera con", "Drehe die Kamera mit", "Tourne la camera avec"};
    constexpr std::string_view labels[5]={"right stick or ","stick derecho o ","stick destro o ","rechter Stick oder ","stick droit ou "};
    constexpr std::string_view alternative[5]={" or "," o "," o "," oder "," ou "};
    constexpr std::string_view recenter[5]={"Recenter with ","Centra con ","Centra con ","Zentriere mit ","Recentre avec "};
    if((device!=1 && device!=2) || locale<0 || locale>=5 || source.empty() || source.size()>=kMurfyTutorialBufferSize ||
       source.find('\0')!=std::string_view::npos)return {};
    const auto first=source.find("/o200:");
    if(first==std::string_view::npos)return {};
    auto cursor=first;
    for(auto key:keys[locale]) {
        const auto open=source.find("/o200:",cursor);
        if(open==std::string_view::npos)return {};
        const auto end=source.find("/o400:",open+6);
        if(end==std::string_view::npos || source.substr(open+6,end-open-6)!=key)return {};
        cursor=end+6;
    }
    if(source.find("/o200:",cursor)!=std::string_view::npos ||
       !result.append("/o400:") || !result.append(rotate[locale]) ||
       !result.append("/L:/o800:j/o400: ") || !result.append(labels[locale]) ||
       !result.append(device==2?"/o200:L1/o400:":"/o200:LB/o400:") ||
       !result.append(alternative[locale]) ||
       !result.append(device==2?"/o200:R1/o400:":"/o200:RB/o400:") ||
       !result.append("./L:") || !result.append(recenter[locale]) ||
       !result.append("/o800:L/o400:.:") )return {};
    result.valid=true;
    return result;
}
// Charged shot reminders include a highlighted proper name and a second
// formatting dialect. Only the exact fire token may change; keep all
// cinematic controls and the original closing color tag byte-for-byte.
constexpr MurfyTutorialText rewrite_murfy_charged_shot(std::string_view source,unsigned handle) noexcept {
    MurfyTutorialText result{};
    if((handle!=258u && handle!=259u) || source.empty() || source.size()>=kMurfyTutorialBufferSize ||
       source.find('\0')!=std::string_view::npos)return {};
    const std::string_view close=handle==258u?"/o400:":"/o0:";
    const std::string_view space="/o200:Space",spazio="/o200:Spazio";
    const auto a=source.find(space),b=source.find(spazio);
    if((a==std::string_view::npos)==(b==std::string_view::npos))return {};
    const auto token=a==std::string_view::npos?spazio:space;
    const auto at=a==std::string_view::npos?b:a;
    const auto end=at+token.size();
    if(source.substr(end,close.size())!=close || source.find(token,end)!=std::string_view::npos ||
       !result.append(source.substr(0,at)) || !result.append("/o800:B") ||
       !result.append(source.substr(end)))return {};
    result.valid=true;
    return result;
}
// Bonus race uses alternate real directional key presses. Verify both
// original spans before describing the shoulder aliases; some translations
// imply holding a key, so use concise unambiguous localized instructions.
constexpr MurfyTutorialText rewrite_murfy_race(std::string_view source,int locale,unsigned device) noexcept {
    MurfyTutorialText result{};
    if(locale<0 || locale>=5 || (device!=1 && device!=2) ||
       source.empty() || source.size()>=kMurfyTutorialBufferSize ||
       source.find('\0')!=std::string_view::npos)return {};
    constexpr std::string_view keys[5][2]={
        {"Left","Right"},{"Izquierda ","Derecha  "},{"Sinistra ","Destra "},
        {"Links","Rechts "},{"Gauche","Droite"}
    };
    std::size_t cursor=0;
    for(auto key:keys[locale]) {
        const auto open=source.find("/o200:",cursor);
        if(open==std::string_view::npos)return {};
        const auto end=source.find("/o400:",open+6);
        if(end==std::string_view::npos || source.substr(open+6,end-open-6)!=key)return {};
        cursor=end+6;
    }
    if(source.find("/o200:",cursor)!=std::string_view::npos)return {};
    constexpr std::string_view start[5]={
        "Start with ", "Empieza con ", "Inizia con ", "Starte mit ", "Pour d""\xe9""marrer : "
    };
    constexpr std::string_view prefix[5]={
        "Alternate ", "Alterna ", "Alterna ", "Wechsle zwischen ", "Alterne "
    };
    constexpr std::string_view conjunction[5]={" and "," y "," e "," und "," et "};
    constexpr std::string_view suffix[5]={
        "as fast as you can", "lo m\xe1s r\xe1pido posible", "il pi\xf9 rapidamente possibile",
        "so schnell wie m\xf6glich", "le plus vite possible"
    };
    if(!result.append("/o400:") || !result.append(start[locale]) || !result.append("/o800:A/o400:/L:") ||
       !result.append(prefix[locale]) ||
       !result.append(device==2?"/o200:L1/o400:":"/o200:LB/o400:") ||
       !result.append(conjunction[locale]) ||
       !result.append(device==2?"/o200:R1/o400:":"/o200:RB/o400:") ||
       !result.append("/L:") || !result.append(suffix[locale]) || !result.append(".:"))return {};
    result.valid=true;
    return result;
}
// South retries. East, Start and physical Escape open the native Pause menu.
// Explain the menu route instead of implying a direct exit from the race.
constexpr MurfyTutorialText rewrite_murfy_race_result(std::string_view source,int locale) noexcept {
    MurfyTutorialText result{};
    if(locale<0 || locale>=5 || source.empty() || source.size()>=kMurfyTutorialBufferSize ||
       source.find('\0')!=std::string_view::npos)return {};
    constexpr std::string_view enter[5]={"Enter","Enter","invio","Enter","Entree"};
    constexpr std::string_view escape[5]={"ESC/o400:.:","ESC.:","Esc.:","ESC.:","ESC.:"};
    const auto first=source.find("/o200:");
    if(first==std::string_view::npos)return {};
    const auto end=source.find("/o400:",first+6);
    if(end==std::string_view::npos || source.substr(first+6,end-first-6)!=enter[locale])return {};
    const auto second=source.find("/o200:",end+6);
    if(second==std::string_view::npos || source.substr(second+6)!=escape[locale])return {};
    constexpr std::string_view retry[5]={
        "To retry, press ", "Para repetir, pulsa ", "Per riprovare, premi ",
        "Neustart mit ", "Pour recommencer : "
    };
    constexpr std::string_view exit[5]={
        "To quit, open the pause menu/L:with ", "Para salir, abre el men\xfa/L:de pausa con ",
        "Per uscire, apri il menu/L:di pausa con ", "Zum Beenden, Pause-Men\xfc/L:\xf6""ffnen mit ",
        "Pour quitter, ouvre le menu/L:Pause avec "
    };
    if(!result.append("/o400:") || !result.append(retry[locale]) ||
       !result.append("/o800:A/o400:/L:") || !result.append(exit[locale]) ||
       !result.append("/o800:B/o400:.:"))return {};
    result.valid=true;
    return result;
}
constexpr MurfyTutorialText adapt_murfy_tutorial(const MurfyTutorialPlan& plan,
                                                std::string_view source,unsigned device=1) noexcept {
    const int locale=murfy_tutorial_locale(plan,source);
    if(locale<0 || (device!=1 && device!=2))return {};
    if(plan.handle==488u && plan.glyphs=="R")return rewrite_murfy_race(source,locale,device);
    if(plan.handle==489u && plan.glyphs=="C")return rewrite_murfy_race_result(source,locale);
    if(plan.handle==528u && plan.glyphs=="K")return rewrite_murfy_camera(source,locale,device);
    if(plan.glyphs=="H")return rewrite_murfy_charged_shot(source,plan.handle);
    // Slowdown has an explicit down key in EN/FR, but the other three
    // original localizations already specify direction around native p.
    if(plan.handle==594u && plan.glyphs=="S")
        return rewrite_murfy_key_spans(source,locale==0 || locale==4?"V":"j",locale);
    return rewrite_murfy_key_spans(source,plan.glyphs,locale);
}
// Immutable original and family-specific variants per locale/handle. Pointers remain valid for
// the entire process even when the game reloads its localization resources.
struct MurfyTutorialVariant {
    MurfyTutorialText original{}, gamepad{}, playstation{};
    bool prepare(const MurfyTutorialPlan& plan,std::string_view source) noexcept {
        if(original.valid)return original.view()==source;
        auto adapted=adapt_murfy_tutorial(plan,source,1);
        auto ps=adapt_murfy_tutorial(plan,source,2);
        if(!adapted.valid || !ps.valid)return false;
        for(char c:source)original.bytes[original.size++]=c;
        gamepad=adapted;
        playstation=ps;
        original.valid=true;
        return true;
    }
    bool owns(const char* ptr) const noexcept {
        return original.valid && (ptr==original.bytes.data() || ptr==gamepad.bytes.data() || ptr==playstation.bytes.data());
    }
    const char* select(unsigned device) const noexcept {
        if(!original.valid)return nullptr;
        if(device==2 && playstation.view()!=gamepad.view())return playstation.bytes.data();
        if(device==1 || device==2)return gamepad.bytes.data();
        return original.bytes.data();
    }
};
// Production live refresh is on, independent of the runtime logger.
// Explicit 0 is an emergency rollback to the previous table-only behavior;
// invalid overrides fail closed rather than silently opting in.
constexpr bool murfy_live_refresh_enabled(bool override_present,unsigned length,wchar_t value) noexcept {
    return !override_present || (length==1u && value==L'1');
}
// The live refresh deliberately excludes delayed/event text, dynamic substitutions,
// alignment/scale changes and other native formatter instructions. Only the
// static colour/object-bank and line-break syntax already used by the tutorials.
constexpr bool murfy_static_refresh_text(std::string_view text) noexcept {
    if(text.empty() || text.size()>=kMurfyTutorialOutputSize)return false;
    for(std::size_t n=0;n<text.size();++n) {
        const auto ch=static_cast<unsigned char>(text[n]);
        if(ch<32u)return false;
        if(ch!='/')continue;
        if(text.substr(n,3)=="/L:") {n+=2;continue;}
        if(text.substr(n,6)=="/o200:" || text.substr(n,6)=="/o400:" ||
           text.substr(n,6)=="/o800:") {n+=5;continue;}
        return false;
    }
    return true;
}
constexpr bool murfy_static_refresh_completed(unsigned first,unsigned delay,unsigned event,
                                               int cursor,unsigned encoded_bytes) noexcept {
    return first==0 && delay==0 && event==0 && encoded_bytes>0 &&
           encoded_bytes<kMurfyTutorialOutputSize && cursor==int(encoded_bytes);
}
// TextAffiche clones may retain the native animation lookup allocation
// even while animation is stopped. The allocation has six-byte records;
// the active cross-channel link count is a separate 16-bit field.
constexpr bool murfy_dormant_animation_cache(
    unsigned links,std::uint32_t cache,unsigned capacity,
    std::uint32_t channels,unsigned channel_capacity,std::uint32_t pool) noexcept {
    if(links || capacity>255u || bool(cache)!=bool(capacity))return false;
    if(!cache)return true;
    const auto begin=std::uint64_t(cache),end=begin+6u*capacity;
    const auto ch=std::uint64_t(channels),ch_end=ch+20u*channel_capacity;
    const auto p=std::uint64_t(pool),p_end=p+512u*72u;
    return begin>=0x10000u && end<=0x100000000ull &&
           (end<=ch || begin>=ch_end) && (end<=p || begin>=p_end);
}
constexpr std::uint32_t murfy_native_code_hash(const std::uint8_t* bytes,std::size_t size) noexcept {
    std::uint32_t hash=2166136261u;
    for(std::size_t i=0;i<size;++i)hash=(hash^bytes[i])*16777619u;
    return hash;
}
} // namespace r2fix
