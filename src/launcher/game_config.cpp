#include "rayman2fix/game_config.hpp"
#include "rayman2fix/startup.hpp"
#include "rayman2fix/display.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace fs = std::filesystem;
namespace r2fix {
namespace {
std::string trim(std::string value) {
    auto start = value.find_first_not_of(" \r\n\t");
    if (start == std::string::npos) return {};
    return value.substr(start, value.find_last_not_of(" \r\n\t") - start + 1);
}
std::string upper(std::string v) {
    for (auto& c : v)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return v;
}
bool section(const std::string& line, std::string& value) {
    auto t = trim(line);
    if (t.size() >= 3 &&
        static_cast<unsigned char>(t[0]) == 0xef &&
        static_cast<unsigned char>(t[1]) == 0xbb &&
        static_cast<unsigned char>(t[2]) == 0xbf)
        t.erase(0, 3);
    if (t.size() < 2 || t.front() != '[' || t.back() != ']') return false;
    value = upper(trim(t.substr(1, t.size() - 2)));
    return true;
}
std::vector<std::string> lines_of(const fs::path& file) {
    if (!fs::is_regular_file(file) || fs::is_symlink(file) ||
        fs::file_size(file) > 1024u * 1024u)
        throw std::runtime_error("unsafe/oversize INI configuration file");
    std::ifstream in(file, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open INI configuration file");
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(std::move(line));
    }
    if (in.bad()) throw std::runtime_error("failed reading INI");
    return lines;
}
} // namespace

IniSettings::IniSettings(const fs::path& file) : IniSettings(lines_of(file)) {}

IniSettings::IniSettings(const std::vector<std::string>& lines) {
    std::string current;
    for (const auto& raw : lines) {
        if (section(raw, current)) continue;
        // Unknown sections stay in the file but are never queried here.
        if (current != "DEBUG" && current != "GRAPHICS" && current != "FEATURES") continue;
        const auto line = trim(raw);
        if (line.empty() || line.front() == ';' || line.front() == '#') continue;
        const auto equal = line.find('=');
        if (equal == std::string::npos) continue;
        const auto key = upper(trim(line.substr(0, equal)));
        const auto value = trim(line.substr(equal + 1));
        // Preserve the launcher's first Log decision. Other settings have
        // always honoured the last assignment, including across sections.
        if (current == "DEBUG" && key == "LOG")
            values_.try_emplace(std::make_pair(current, key), value);
        else
            values_[{current, key}] = value;
    }
}

std::string IniSettings::get(const char* group, const char* key, const char* fallback) const {
    const auto it = values_.find({upper(group), upper(key)});
    return it != values_.end() ? it->second : std::string(fallback);
}

namespace {
std::string read_ini_setting(const IniSettings& ini,
                             const char* section_name,
                             const char* key, const char* fallback) {
    const auto choice = ini.get(section_name, key, fallback);
    if(choice.empty())
        throw std::runtime_error(std::string("empty [")+section_name+
                                 "] "+key+" in Rayman2Fix.ini");
    return choice;
}
std::string read_graphics_setting(const IniSettings& ini,
                                  const char* key, const char* fallback) {
    return read_ini_setting(ini,"Graphics",key,fallback);
}
bool read_ini_flag(const IniSettings& ini,const char* section_name,
                   const char* key,const char* fallback="0") {
    const std::string value=read_ini_setting(ini,section_name,key,fallback);
    if(value!="0" && value!="1")
        throw std::runtime_error(std::string("invalid [")+
            section_name+"] "+key+"; use 0 or 1");
    return value=="1";
}
constexpr std::array<const char*, 5> kKeys = {{
    "GLI_DllFile", "GLI_Dll", "GLI_Driver", "GLI_Device", "GLI_Mode"
}};
bool controlled_key(const std::string& name) {
    const auto key = upper(trim(name));
    for (auto* item : kKeys) if (key == upper(item)) return true;
    return false;
}
std::string generated_ubi(const std::vector<std::string>& original) {
    const std::array<std::string, 5> forced = {{
        "GLI_DllFile=GliVd1",
        "GLI_Dll=Glide2",
        "GLI_Driver=",
        "GLI_Device=",
        // Rayman 2/Glide only supports the original 4:3 internal modes;
        // desktop dimensions are applied by GameFrame via GLIDE_SIZE.
        "GLI_Mode=1 - 1024 x 768 x 16"
    }};
    std::vector<std::string> out;
    std::string current;
    bool seen_rayman2 = false;
    const auto emit = [&]() {
        for (const auto& line : forced) out.push_back(line);
    };
    bool present = false;
    for (const auto& original_line : original) {
        std::string next;
        if (section(original_line, next)) {
            if (current == "RAYMAN2" && present) emit();
            current = next;
            present = current == "RAYMAN2";
            seen_rayman2 |= present;
            out.push_back(original_line);
            continue;
        }
        const auto t = trim(original_line);
        const auto equals = t.find('=');
        if (present && !t.empty() && t[0] != '#' && t[0] != ';' &&
            equals != std::string::npos &&
            controlled_key(t.substr(0, equals)))
            continue; // remove old conflicting settings, preserve all others
        out.push_back(original_line);
    }
    if (present) emit();
    if (!seen_rayman2) {
        if (!out.empty() && !out.back().empty()) out.emplace_back();
        out.emplace_back("[Rayman2]");
        emit();
    }
    std::string text;
    for (const auto& item : out) { text += item; text += "\r\n"; }
    return text;
}
bool atomically_install(const fs::path& output, const std::string& bytes) {
    fs::path pending = output;
    pending += ".rayman2fix-new";
    fs::path previous = output;
    previous += ".rayman2fix-previous";
    if (fs::exists(pending) || fs::is_symlink(pending) ||
        fs::exists(previous) || fs::is_symlink(previous))
        throw std::runtime_error("unresolved ubi.ini update staging files");
    if (fs::exists(output) &&
        (fs::is_symlink(output) || !fs::is_regular_file(output)))
        throw std::runtime_error("invalid game-facing ubi.ini path");
    // Avoid rewriting an already matching game-facing config on each launch.
    if (fs::exists(output)) {
        std::ifstream old(output, std::ios::binary);
        if (old && std::string(std::istreambuf_iterator<char>(old), {}) == bytes)
            return false;
    }
    try {
        std::ofstream out(pending, std::ios::binary | std::ios::trunc);
        if (!out) throw std::runtime_error("cannot stage ubi.ini");
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        out.close();
        if (!out) throw std::runtime_error("cannot write ubi.ini");
        bool saved = false;
        if (fs::exists(output)) {
            fs::rename(output, previous);
            saved = true;
        }
        try {
            fs::rename(pending, output);
        } catch (...) {
            std::error_code ignored;
            if (saved) fs::rename(previous, output, ignored);
            throw;
        }
        if (saved) fs::remove(previous);
        return true;
    } catch (...) {
        std::error_code ignored;
        fs::remove(pending, ignored);
        throw;
    }
}
} // namespace

// Desktop resolution is always detected, never read from user INI.
// The Linux target is a synthetic test harness; the shipping build is Win32.
std::pair<std::uint32_t,std::uint32_t> desktop_resolution() {
#ifdef _WIN32
    // The install/verify path may query dimensions before the game launch.
    // Ensure physical, not DPI-virtualized, primary monitor coordinates.
    configure_launcher_dpi_awareness();
    const auto display=primary_display_metrics();
    if(display.width<640u || display.height<480u)
        throw std::runtime_error("invalid primary display dimensions");
    return {display.width, display.height};
#else
    return {640u,480u};
#endif
}

std::string configured_aspect_ratio(const IniSettings& ini) {
    const auto value=upper(trim(read_graphics_setting(ini,"AspectRatio","Auto")));
    if(value=="AUTO")return "Auto";
    if(value=="4:3")return "4:3";
    throw std::runtime_error("invalid [Graphics] AspectRatio; use Auto or 4:3");
}
std::string configured_loading_image_filter(const IniSettings& ini) {
    const auto value=upper(trim(read_graphics_setting(ini,"LoadingImageFilter","Lanczos3")));
    if(value=="ORIGINAL")return "Original";
    if(value=="BICUBIC")return "Bicubic";
    if(value=="LANCZOS3")return "Lanczos3";
    throw std::runtime_error("invalid [Graphics] LoadingImageFilter; use Original, Bicubic or Lanczos3");
}
bool configured_aspect_ratio_is_4_3(const IniSettings& ini) {
    return configured_aspect_ratio(ini)=="4:3";
}
bool configured_skip_cinematics(const IniSettings& ini) {
    return read_ini_flag(ini,"Features","SkipCinematics","1");
}
bool configured_skip_learn10(const IniSettings& ini) {
    return !read_ini_flag(ini,"Debug","DisableLearn10Skip","0");
}
bool configured_remove_dialogue_backgrounds(const IniSettings& ini) {
    return read_ini_flag(ini,"Features","RemoveDialogueBackgrounds","1");
}
bool configured_remove_cinematic_bars(const IniSettings& ini) {
    return read_ini_flag(ini,"Features","RemoveCinematicBars","1");
}
std::uint32_t configured_loading_transition_duration(const IniSettings& ini) {
    const auto fallback=std::to_string(kDefaultLoadingTransitionDuration);
    const auto value=read_ini_setting(ini,"Features","LoadingTransitionDuration",fallback.c_str());
    if(value.size()>5 || !std::all_of(value.begin(),value.end(),[](unsigned char ch) {
        return ch>='0' && ch<='9';
    }))
        throw std::runtime_error("invalid [Features] LoadingTransitionDuration; use 0..10000 milliseconds");
    const auto ms=static_cast<std::uint32_t>(std::stoul(value));
    if(ms>kMaxLoadingTransitionDuration)
        throw std::runtime_error("invalid [Features] LoadingTransitionDuration; use 0..10000 milliseconds");
    return ms;
}
bool configured_music_in_pause_menu(const IniSettings& ini) {
    return read_ini_flag(ini,"Features","MusicInPauseMenu","1");
}
bool configured_gamepad_vibration(const IniSettings& ini) {
    return read_ini_flag(ini,"Features","GamepadVibration","1");
}
std::pair<std::uint32_t,std::uint32_t> render_resolution_for_display(
    std::uint32_t width,std::uint32_t height,bool classic_4_3) {
    if(width<640u || height<480u || width>16384u || height>8640u)
        throw std::runtime_error("invalid primary display geometry");
    if(!classic_4_3)return {width,height};
    // Largest exact 4:3 area inside the native physical monitor.
    const auto units=std::min(width/4u,height/3u);
    if(units<160u)
        throw std::runtime_error("unsupported 4:3 canvas on primary display");
    return {units*4u,units*3u};
}
std::pair<std::uint32_t,std::uint32_t> configured_render_resolution(
        const IniSettings& ini) {
    const auto physical=desktop_resolution();
    return render_resolution_for_display(
        physical.first,physical.second,configured_aspect_ratio_is_4_3(ini));
}

bool configured_vsync(const IniSettings& ini) {
    return read_ini_flag(ini,"Graphics","VSync","1");
}

// FPSLimit=60 by default; 0 = unlimited for troubleshooting, 15-240 =
// supported limits. Keep this in the single Rayman2Fix.ini user config.
std::uint32_t configured_fps_limit(const IniSettings& ini) {
    const auto value = read_graphics_setting(ini, "FPSLimit", "60");
    if (value.size() > 3 ||
        !std::all_of(value.begin(), value.end(), [](unsigned char ch) {
            return ch >= '0' && ch <= '9';
        }))
        throw std::runtime_error("invalid [Graphics] FPSLimit; use 0 or 15..240");
    const auto fps = static_cast<std::uint32_t>(std::stoul(value));
    if (fps != 0 && (fps < 15 || fps > 240))
        throw std::runtime_error("unsupported [Graphics] FPSLimit; use 0 or 15..240");
    return fps;
}

void ensure_rayman2fix_ini_options(const fs::path& ini) {
    const auto raw=lines_of(ini);
    std::string current;
    bool graphics=false,features=false,aspect=false,force=false,skip=false,vsync=false;
    bool dialogue=false,cinematic=false,legacy=false,music=false,old_early_theme=false,old_skip_learn10=false;
    bool vibration=false;
    bool obsolete_resolution=false,obsolete_skip_comments=false,loading_duration=false,loading_filter=false;
    for(const auto& text:raw) {
        std::string next;
        if(section(text,next)) {
            current=next;
            graphics|=current=="GRAPHICS";
            features|=current=="FEATURES";
            continue;
        }
        const auto t=trim(text);
        if(t=="; 1 = Space/Enter/Esc skip for jail_20 only" ||
           t=="; 1 = allow Space/Enter/Esc to skip jail_20 only" ||
           t=="; Learn_10 skipping remains disabled (unsafe)" ||
           t=="; Learn_10 skip remains disabled (unsafe)" ||
           t=="; 1 = native Learn_10 skip via guarded F248 (requires SkipCinematics=1; default 0)")
            obsolete_skip_comments=true;
        if(t.empty() || t.front()==';' || t.front()=='#')continue;
        const auto p=t.find('=');
        if(p==std::string::npos)continue;
        const auto key=upper(trim(t.substr(0,p)));
        if(current=="GRAPHICS" && key=="FORCE4X3")force=true;
        if(current=="GRAPHICS" && key=="RESOLUTION")obsolete_resolution=true;
        if(current=="GRAPHICS" && key=="ASPECTRATIO")aspect=true;
        if(current=="GRAPHICS" && key=="VSYNC")vsync=true;
        if(current=="GRAPHICS" && key=="LOADINGIMAGEFILTER")loading_filter=true;
        if(current=="FEATURES" && key=="SKIPCINEMATICS")skip=true;
        if(current=="FEATURES" && key=="SKIPLEARN10")old_skip_learn10=true;
        if(current=="FEATURES" && key=="REMOVEDIALOGUEBACKGROUNDS")dialogue=true;
        if(current=="FEATURES" && key=="REMOVECINEMATICBARS")cinematic=true;
        if(current=="FEATURES" && key=="MUSICINPAUSEMENU")music=true;
        if(current=="FEATURES" && key=="GAMEPADVIBRATION")vibration=true;
        if(current=="FEATURES" && key=="LOADINGTRANSITIONDURATION")loading_duration=true;
        if(current=="FEATURES" && key=="EARLYTHEMEMUSICEXPERIMENTAL")old_early_theme=true;
        if(current=="FEATURES" && key=="REMOVEBLACKFRAMES")legacy=true;
    }
    // Existing user settings, including explicit 0, always take precedence.
    // A retired combined flag supplies both missing values when present;
    // otherwise each feature defaults to 1.
    // Invalid legacy values are rejected before editing the user's INI.
    const IniSettings settings(raw);
    const bool inherited=legacy &&
        read_ini_flag(settings,"Features","RemoveBlackFrames");
    const bool default_visual=!legacy || inherited;
    // Respect an explicitly configured AspectRatio if both keys are present.
    // Reject invalid settings before changing the user's file.
    if(aspect)(void)configured_aspect_ratio(settings);
    if(vsync)(void)configured_vsync(settings);
    const std::string migrated_aspect=(!aspect && force &&
        read_ini_flag(settings,"Graphics","Force4x3")) ? "4:3" : "Auto";
    if(loading_duration)(void)configured_loading_transition_duration(settings);
    if(loading_filter)(void)configured_loading_image_filter(settings);
    if(vibration)(void)configured_gamepad_vibration(settings);
    if(aspect && vsync && loading_filter && !force && skip && dialogue && cinematic && music && vibration && loading_duration &&
       !old_early_theme && !old_skip_learn10 && !legacy &&
       !obsolete_resolution && !obsolete_skip_comments)return;
    std::vector<std::string> output;
    std::string active;
    bool added_aspect=false,added_skip=false,added_dialogue=false,added_cinematic=false,added_music=false;
    bool added_loading_duration=false,added_vsync=false,added_loading_filter=false,added_vibration=false;
    const auto inject=[&]() {
        if(active=="GRAPHICS" && !vsync && !added_vsync) {
            output.emplace_back("; 1 = synchronize presentation to monitor refresh; 0 = off");
            output.emplace_back("VSync=1");
            added_vsync=true;
        }
        if(active=="GRAPHICS" && !loading_filter && !added_loading_filter) {
            output.emplace_back("; Loading illustrations: Original, Bicubic or Lanczos3");
            output.emplace_back("LoadingImageFilter=Lanczos3");
            added_loading_filter=true;
        }
        if(active=="GRAPHICS" && !aspect && !force && !added_aspect) {
            output.emplace_back("; Auto = monitor aspect ratio; 4:3 = centered classic picture");
            output.emplace_back("AspectRatio=Auto");
            added_aspect=true;
        }
        if(active=="FEATURES" && !skip && !added_skip) {
            output.emplace_back("; 1 = Space/Enter/Esc skip for jail_20 and guarded F248 for learn_10");
            output.emplace_back("SkipCinematics=1");
            added_skip=true;
        }
        if(active=="FEATURES" && !dialogue && !added_dialogue) {
            output.emplace_back("; 1 = hide native backdrop rectangles behind in-game dialogue");
            output.emplace_back(std::string("RemoveDialogueBackgrounds=")+(default_visual?"1":"0"));
            added_dialogue=true;
        }
        if(active=="FEATURES" && !cinematic && !added_cinematic) {
            output.emplace_back("; 1 = experimental removal of game-drawn cinematic letterbox bars");
            output.emplace_back("; Does not affect GameFrame AspectRatio=4:3 sidebars");
            output.emplace_back(std::string("RemoveCinematicBars=")+(default_visual?"1":"0"));
            added_cinematic=true;
        }
        if(active=="FEATURES" && !music && !added_music) {
            output.emplace_back("; 1 = continue level music throughout ESC, including verified early Theme handoffs");
            output.emplace_back("; Default 1; set 0 to restore original ESC pause music behavior");
            output.emplace_back("MusicInPauseMenu=1");
            added_music=true;
        }
        if(active=="FEATURES" && !vibration && !added_vibration) {
            output.emplace_back("; 1 = enable gamepad vibrations; 0 = disable all motor feedback");
            output.emplace_back("GamepadVibration=1");
            added_vibration=true;
        }
        if(active=="FEATURES" && !loading_duration && !added_loading_duration) {
            output.emplace_back("; Nominal loading-screen duration in milliseconds (0 = no extra pacing, 0..10000)");
            output.emplace_back("LoadingTransitionDuration="+std::to_string(kDefaultLoadingTransitionDuration));
            added_loading_duration=true;
        }
    };
    for(const auto& text:raw) {
        std::string next;
        if(section(text,next)) {
            inject();
            active=next;
        }
        // Retire the obsolete combined flag after migrating its value.
        // All unrelated lines, comments and custom sections are preserved.
        const auto t=trim(text);
        const auto eq=t.find('=');
        const auto key=eq==std::string::npos ? std::string{} :
                       upper(trim(t.substr(0,eq)));
        if(active=="GRAPHICS") {
            if(key=="RESOLUTION")continue; // retired: always use physical monitor size
            if(t=="; 1 = centered 4:3 picture with black sidebars" ||
               t=="; 1 = centered 4:3 picture (black sidebars)")
                continue; // remove obsolete generated comments
            if(key=="FORCE4X3") {
                if(!aspect && !added_aspect) {
                    output.emplace_back("; Auto = monitor aspect ratio; 4:3 = centered classic picture");
                    output.emplace_back("AspectRatio="+migrated_aspect);
                    added_aspect=true;
                }
                continue; // retire old key; explicit AspectRatio always wins
            }
        }
        if(active=="FEATURES" && (key=="REMOVEBLACKFRAMES" ||
                                   key=="SKIPLEARN10" ||
                                   key=="EARLYTHEMEMUSICEXPERIMENTAL"))
            continue; // retired toggles; MusicInPauseMenu owns audio; F248 owns Learn_10
        // Update our old public-feature description when upgrading an INI.
        if(active=="FEATURES" &&
           (t=="; 1 = Space/Enter/Esc skip for jail_20 only" ||
            t=="; 1 = allow Space/Enter/Esc to skip jail_20 only")) {
            output.emplace_back("; 1 = Space/Enter/Esc skip for jail_20 and guarded F248 for learn_10");
            continue;
        }
        // Remove only our generated comments; retain custom user annotations.
        if(active=="FEATURES" &&
           (t=="; Learn_10 skipping remains disabled (unsafe)" ||
            t=="; Learn_10 skip remains disabled (unsafe)" ||
            t=="; 1 = native Learn_10 skip via guarded F248 (requires SkipCinematics=1; default 0)" ||
            t=="; Experimental: attempt ESC music while Theme handoff is pending" ||
            t=="; Default 0; requires MusicInPauseMenu=1 and Debug Log=1"))
            continue;
        if(t=="; GameFrame Force4x3 sidebars remain unchanged") {
            output.emplace_back("; GameFrame AspectRatio=4:3 sidebars remain unchanged");
            continue;
        }
        output.push_back(text);
    }
    inject();
    if(!graphics) {
        if(!output.empty() && !output.back().empty())
            output.emplace_back();
        output.emplace_back("[Graphics]");
        output.emplace_back("; 1 = synchronize presentation to monitor refresh; 0 = off");
        output.emplace_back("VSync=1");
        output.emplace_back("; Auto = monitor aspect ratio; 4:3 = centered classic picture");
        output.emplace_back("AspectRatio=Auto");
        output.emplace_back("; Loading illustrations: Original, Bicubic or Lanczos3");
        output.emplace_back("LoadingImageFilter=Lanczos3");
    }
    if(!features) {
        if(!output.empty() && !output.back().empty())
            output.emplace_back();
        output.emplace_back("[Features]");
        output.emplace_back("; 1 = Space/Enter/Esc skip for jail_20 and guarded F248 for learn_10");
        output.emplace_back("SkipCinematics=1");
        output.emplace_back("; 1 = hide native backdrop rectangles behind in-game dialogue");
        output.emplace_back("RemoveDialogueBackgrounds=1");
        output.emplace_back("; 1 = experimental removal of game-drawn cinematic letterbox bars");
        output.emplace_back("; Does not affect GameFrame AspectRatio=4:3 sidebars");
        output.emplace_back("RemoveCinematicBars=1");
        output.emplace_back("; 1 = continue level music throughout ESC, including verified early Theme handoffs");
        output.emplace_back("; Default 1; set 0 to restore original ESC pause music behavior");
        output.emplace_back("MusicInPauseMenu=1");
        output.emplace_back("; 1 = enable gamepad vibrations; 0 = disable all motor feedback");
        output.emplace_back("GamepadVibration=1");
        output.emplace_back("; Nominal loading-screen duration in milliseconds (0 = no extra pacing, 0..10000)");
        output.emplace_back("LoadingTransitionDuration="+std::to_string(kDefaultLoadingTransitionDuration));
    }
    // Retain original BOM, comments, unrelated keys and EOL type.
    std::ifstream old(ini,std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(old)),
                            std::istreambuf_iterator<char>());
    if(old.bad())throw std::runtime_error("cannot read Rayman2Fix.ini");
    old.close(); // Release file handle before atomic rename on Windows/Wine.
    const std::string eol=bytes.find("\r\n")!=std::string::npos ? "\r\n" : "\n";
    std::string updated;
    for(const auto& text:output){updated+=text;updated+=eol;}
    fs::path pending=ini;pending+=".rayman2fix-new";
    fs::path previous=ini;previous+=".rayman2fix-previous";
    if(fs::exists(pending)||fs::is_symlink(pending)||
       fs::exists(previous)||fs::is_symlink(previous))
        throw std::runtime_error("unresolved Rayman2Fix.ini staging");
    try {
        std::ofstream out(pending,std::ios::binary|std::ios::trunc);
        if(!out)throw std::runtime_error("cannot stage Rayman2Fix.ini");
        out.write(updated.data(),static_cast<std::streamsize>(updated.size()));
        out.close();
        if(!out)throw std::runtime_error("cannot write Rayman2Fix.ini");
        fs::rename(ini,previous);
        try{fs::rename(pending,ini);}
        catch(...){fs::rename(previous,ini);throw;}
        fs::remove(previous);
    }catch(...){
        std::error_code ignored;
        fs::remove(pending,ignored);
        throw;
    }
}


bool finish_first_session_logging(const fs::path& ini) {
    // This marker appears only in INIs that *this launcher* created for
    // first-run diagnostics. Never switch a manually enabled Log=1 to 0.
    static const std::string marker =
        "; Rayman2Fix: auto-disable logs after first successful verified game run";
    const auto lines = lines_of(ini);
    std::string active;
    std::size_t log_line = lines.size(), marker_line = lines.size();
    std::size_t log_count = 0, marker_count = 0;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        std::string next;
        if (section(lines[i], next)) { active = next; continue; }
        const std::string t = trim(lines[i]);
        if (t == marker) {
            ++marker_count;
            marker_line = i;
        }
        if (active != "DEBUG" || t.empty() || t.front() == ';' ||
            t.front() == '#') continue;
        const auto eq = t.find('=');
        if (eq != std::string::npos && upper(trim(t.substr(0,eq))) == "LOG") {
            ++log_count;
            log_line = i;
        }
    }
    if (!marker_count) return false;
    // Only a single, untouched Log=1 immediately followed by the exact
    // installer marker is eligible. Any ambiguity leaves the INI unchanged.
    if (marker_count != 1 || log_count != 1 ||
        log_line == lines.size() || marker_line != log_line + 1 ||
        trim(lines[log_line]) != "Log=1") return false;

    std::ifstream in(ini, std::ios::binary);
    if (!in) throw std::runtime_error("cannot read first-session INI");
    const std::string bytes((std::istreambuf_iterator<char>(in)),
                             std::istreambuf_iterator<char>());
    if (in.bad()) throw std::runtime_error("cannot finish reading first-session INI");
    in.close();
    const std::string eol = bytes.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    const bool trailing_newline = !bytes.empty() && bytes.back() == '\n';
    std::string updated;
    bool first_line = true;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (i == marker_line) continue;
        if (!first_line) updated += eol;
        first_line = false;
        updated += i == log_line ? "Log=0" : lines[i];
    }
    if (trailing_newline) updated += eol;

    fs::path pending = ini; pending += ".rayman2fix-new";
    fs::path previous = ini; previous += ".rayman2fix-previous";
    if (fs::exists(pending) || fs::is_symlink(pending) ||
        fs::exists(previous) || fs::is_symlink(previous))
        throw std::runtime_error("unresolved first-session INI staging");
    try {
        std::ofstream out(pending, std::ios::binary | std::ios::trunc);
        if (!out) throw std::runtime_error("cannot stage first-session INI");
        out.write(updated.data(), static_cast<std::streamsize>(updated.size()));
        out.close();
        if (!out) throw std::runtime_error("cannot write first-session INI");
        fs::rename(ini, previous);
        try { fs::rename(pending, ini); }
        catch (...) { fs::rename(previous, ini); throw; }
        fs::remove(previous);
    } catch (...) {
        std::error_code ignored;
        fs::remove(pending, ignored);
        throw;
    }
    return true;
}

bool synchronize_rayman2_ubi_ini(const fs::path& game_dir, Startup& startup) {
    const auto [w,h] = desktop_resolution();
    const fs::path target = game_dir / "ubi.ini";
    const auto original = fs::exists(target) ? lines_of(target) :
                                               std::vector<std::string>{};
    const bool changed = atomically_install(target, generated_ubi(original));
    startup.log("CONFIG-UBI: renderer=Glide2"
                " adapter=GliVd1 internal=1024x768x16 desktop_output=" +
                std::to_string(w) + "x" + std::to_string(h) +
                " (GameFrame GLIDE_SIZE; no user resolution override)");
    return changed;
}
} // namespace r2fix
