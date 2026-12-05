#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace r2fix {
// Seventeen semantically reviewed tutorial handles. No game text is embedded.
// Each row contains exact owner-source fingerprints in EN, ES, IT, DE, FR order.
struct MurfyTextIdentity { unsigned length; std::uint64_t hash; };
struct MurfyTutorialPlan {
    unsigned handle;
    std::string_view glyphs;
    std::array<MurfyTextIdentity,5> identities;
};
inline constexpr MurfyTutorialPlan kMurfyTutorialPlans[]={
    {213,"A", {{{85,0x1febc92edae4023aULL},{80,0x266a0a307569c3ecULL},{70,0xbc2d24aa45737831ULL},{78,0xf6e2f8d4b068b036ULL},{82,0x436504ef3fa4a2afULL}}}},
    {467,"A", {{{39,0x63e8159b6850f99fULL},{40,0x42f313964f10d06dULL},{40,0x4570a35a040419bfULL},{40,0x87eb42439d50707aULL},{42,0x927f0e3cbd1121e3ULL}}}},
    {470,"A", {{{72,0xb0b6d67e241d844cULL},{81,0x1d552fed0617448dULL},{73,0xe73eea5882d45a83ULL},{72,0x7e4a21a0febaa827ULL},{79,0xefd467ea57aeb097ULL}}}},
    {475,"AB", {{{95,0x472a12352848757dULL},{98,0xe18bd80abb92b103ULL},{105,0x434521cdb1a04165ULL},{98,0xb063fc11ebe82159ULL},{102,0xe0134b57cb93ddb4ULL}}}},
    {478,"A", {{{84,0xd3cf525cc6757205ULL},{93,0x972cd3becd8d00c1ULL},{94,0xfea03312ae62d666ULL},{90,0x9a768969f58fd6ebULL},{96,0x0c0d51bb79cfe308ULL}}}},
    {492,"A", {{{60,0xebb69850ffd8f2fdULL},{62,0xc1edf64d05fd23e0ULL},{61,0x0afac59cbdf76971ULL},{63,0x5ed5ee8fbae13a0aULL},{66,0x06219a79f22d12e7ULL}}}},
    {512,"D", {{{64,0x387ec3d2d0e2c8ecULL},{68,0x4d472bfd3b7005cbULL},{64,0x7796277fe1892e83ULL},{61,0xe1ef0fad6f47a0d5ULL},{73,0x536c4f150da9f3dcULL}}}},
    {514,"ABD", {{{120,0x66c730c92f0cef55ULL},{121,0x03022fcc489cd251ULL},{116,0x06353a8f3aebed8dULL},{123,0x8331288f90f7c24aULL},{125,0x3dc4accd97388394ULL}}}},
    {523,"AA", {{{108,0x30e9bdf51a6b0771ULL},{107,0xbe7b6eff9382571dULL},{102,0xd7c3dc2a89004c72ULL},{115,0x864fdf087f36c321ULL},{105,0xa698c7b6bc26a361ULL}}}},
    {525,"AA", {{{97,0x0a10b0624a555ec8ULL},{90,0x6f671199804581d0ULL},{96,0xc63cd5c781bae12dULL},{103,0x6f190d6167a45c45ULL},{104,0x5f3f308097736051ULL}}}},
    {527,"A", {{{81,0x1b540277653bb890ULL},{84,0xd62464207b1c1783ULL},{81,0x05b076a9a98f64aaULL},{85,0xcf084cd4a36272f6ULL},{88,0x8356bff36cef06eeULL}}}},
    {530,"LA", {{{103,0xeb2265b24d844504ULL},{114,0x535c8fffd73aef43ULL},{114,0x6bdca80dbca23766ULL},{94,0xd50861b75b8885acULL},{118,0x6a7b9c1d007c1680ULL}}}},
    {554,"A", {{{63,0x9321409272f09138ULL},{56,0xc3cbf5cb9621b39cULL},{65,0x52d5201755936d7fULL},{68,0x6f7c26b173c6a0d5ULL},{60,0x12c27943af1bd672ULL}}}},
    {555,"B", {{{68,0x45d32d559b3bc5bfULL},{61,0xf9d0cc6a08f9ec12ULL},{70,0x657b2bc68757e3e6ULL},{70,0xa874b07934bbd305ULL},{62,0xd9a3b4ca15810397ULL}}}},
    {565,"A", {{{64,0x2c8a68a32de613a9ULL},{54,0x67e2a017caca6c68ULL},{56,0xb94aeaaddfaae2d8ULL},{64,0xa4ef58b5729b228eULL},{60,0x12c27943af1bd672ULL}}}},
    {566,"B", {{{61,0xa7d897d09133326cULL},{62,0x20f0b52c163253fcULL},{62,0xf0da753dcf7f1e76ULL},{68,0x7943765ab212b807ULL},{62,0x2a767618bd1b5277ULL}}}},
    {571,"B", {{{88,0x88166fe8e52f133bULL},{89,0x6076b9a80fdf723dULL},{81,0x1c5e05c33aeb246bULL},{87,0x209beb10ef2f1457ULL},{91,0xc7c88f1aa3cac5d8ULL}}}},
};
inline constexpr std::size_t kMurfyTutorialPlanCount=sizeof(kMurfyTutorialPlans)/sizeof(kMurfyTutorialPlans[0]);
constexpr unsigned murfy_tutorial_slot_count() noexcept {
    unsigned count=0;
    for(const auto& plan:kMurfyTutorialPlans)if(plan.handle>=count)count=plan.handle+1u;
    return count;
}
inline constexpr std::size_t kMurfyTutorialBufferSize=126;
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
    std::array<char,kMurfyTutorialBufferSize> bytes{};
    std::size_t size=0;
    bool valid=false;
    constexpr std::string_view view() const noexcept {return {bytes.data(),size};}
};
// Called only after exact handle+source identity validation. This pure helper
// independently enforces the expected key sequence and preserves all other
// bytes, including case, CP1252 accents, whitespace and explicit line breaks.
constexpr MurfyTutorialText rewrite_murfy_key_spans(std::string_view source,
                                                 std::string_view glyphs) noexcept {
    MurfyTutorialText result{};
    if(source.empty() || source.size()>=kMurfyTutorialBufferSize || glyphs.empty() ||
       source.find('\0')!=std::string_view::npos)return {};
    auto append=[&](std::string_view s) constexpr {
        if(s.size()>=result.bytes.size()-result.size)return false;
        for(char c:s)result.bytes[result.size++]=c;
        return true;
    };
    std::size_t cursor=0;
    // The verified swim source contains one direction glyph before
    // the two key spans. Use the already validated stick glyph instead.
    if(glyphs=="LA") {
        constexpr std::string_view direction="/o800:p/o400:";
        const auto at=source.find(direction);
        const auto key=source.find("/o200:");
        if(at==std::string_view::npos || key==std::string_view::npos || at>=key ||
           source.find(direction,at+1)!=std::string_view::npos ||
           !append(source.substr(0,at)) || !append("/o800:j/o400:"))return {};
        cursor=at+direction.size();
    }
    for(char glyph:glyphs) {
        const auto open=source.find("/o200:",cursor);
        if(open==std::string_view::npos)return {};
        const auto start=open+6;
        const auto end=source.find("/o400:",start);
        if(end==std::string_view::npos)return {};
        auto key=source.substr(start,end-start);
        const auto trimmed=key.find_last_not_of(' ');
        if(trimmed==std::string_view::npos)return {};
        const auto core=key.substr(0,trimmed+1);
        const bool expected=(glyph=='A'&&(core=="A"||core=="Q")) ||
            (glyph=='B'&&(core=="Space"||core=="Spazio")) || (glyph=='D'&&core=="F1") ||
            (glyph=='L'&&(core=="W"||core=="Z"||core=="Y"));
        if(!expected || !append(source.substr(cursor,open-cursor)) ||
           !append("/o800:") || !append(std::string_view(&glyph,1)) ||
           !append(key.substr(trimmed+1)))return {};
        cursor=end; // retain the original closing format tag
    }
    if(source.find("/o200:",cursor)!=std::string_view::npos || !append(source.substr(cursor)))return {};
    result.valid=true;
    return result;
}
constexpr MurfyTutorialText adapt_murfy_tutorial(const MurfyTutorialPlan& plan,
                                                std::string_view source) noexcept {
    return murfy_tutorial_locale(plan,source)>=0 ? rewrite_murfy_key_spans(source,plan.glyphs) : MurfyTutorialText{};
}
// One immutable pair per verified locale/handle. Pointers remain valid for
// the entire process even when the game reloads its localization resources.
struct MurfyTutorialVariant {
    MurfyTutorialText original{}, gamepad{};
    bool prepare(const MurfyTutorialPlan& plan,std::string_view source) noexcept {
        if(original.valid)return original.view()==source;
        auto adapted=adapt_murfy_tutorial(plan,source);
        if(!adapted.valid)return false;
        for(char c:source)original.bytes[original.size++]=c;
        gamepad=adapted;
        original.valid=true;
        return true;
    }
    bool owns(const char* ptr) const noexcept {
        return original.valid && (ptr==original.bytes.data() || ptr==gamepad.bytes.data());
    }
    const char* select(bool pad) const noexcept {
        if(!original.valid)return nullptr;
        return pad?gamepad.bytes.data():original.bytes.data();
    }
};
} // namespace r2fix
