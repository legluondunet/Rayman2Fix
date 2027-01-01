#include "rayman2fix/auto_flow.hpp"
#include "rayman2fix/installation_space.hpp"
#include "rayman2fix/game_config.hpp"
#include "rayman2fix/gameframe.hpp"
#include "rayman2fix/sha256.hpp"
#include "rayman2fix/startup.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>
#include <utility>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;

static void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
static void put32(std::uint8_t* p, std::uint32_t n) {
    for (int i = 0; i < 4; ++i) {
        p[i] = static_cast<std::uint8_t>(n >> (8 * i));
        p[i + 4] = static_cast<std::uint8_t>(n >> (8 * (3 - i)));
    }
}
static std::size_t record(std::uint8_t* p, std::uint32_t extent,
                          std::uint32_t bytes, bool dir,
                          const std::string& name) {
    const std::size_t n = name.size();
    const std::size_t length = 33 + n + (n % 2 == 0 ? 1 : 0);
    p[0] = static_cast<std::uint8_t>(length);
    put32(p + 2, extent);
    put32(p + 10, bytes);
    p[25] = dir ? 2 : 0;
    p[28] = p[31] = 1;
    p[32] = static_cast<std::uint8_t>(n);
    for (std::size_t i = 0; i < n; ++i) p[33 + i] = static_cast<std::uint8_t>(name[i]);
    return length;
}
static std::vector<std::uint8_t> test_disc() {
    std::vector<std::uint8_t> iso(38 * 2048, 0);
    auto* pvd = iso.data() + 16 * 2048;
    pvd[0] = 1; pvd[1] = 'C'; pvd[2] = 'D'; pvd[3] = '0';
    pvd[4] = '0'; pvd[5] = '1'; pvd[6] = 1;
    put32(pvd + 80, 38);
    const char* name = "RAYMAN2";
    std::copy(name, name + 7, pvd + 40);
    record(pvd + 156, 20, 2048, true, std::string(1, '\0'));

    auto* root = iso.data() + 20 * 2048;
    std::size_t p = record(root, 20, 2048, true, std::string(1, '\0'));
    p += record(root + p, 20, 2048, true, std::string(1, '\1'));
    p += record(root + p, 23, 4, false, "RAYMAN2.EXE;1");
    p += record(root + p, 21, 2048, true, "DLL");
    p += record(root + p, 22, 2048, true, "DATA");
    p += record(root + p, 26, 4, false, "00000001.TMP;1");
    p += record(root + p, 27, 4, false, "0000040C.016;1");
    p += record(root + p, 28, 4, false, "0000040C.256;1");
    p += record(root + p, 29, 4, false, "SECDRV.SYS;1");
    p += record(root + p, 30, 4, false, "RAYMAN2.ICD;1");
    p += record(root + p, 31, 4, false, "DXPLAYERX.DLL;1");
    p += record(root + p, 33, 4, false, "CLCD32.DLL;1");
    p += record(root + p, 34, 4, false, "CLOKSPL.EXE;1");
    p += record(root + p, 35, 4, false, "DPLAYERX.DLL;1");
    p += record(root + p, 36, 4, false, "DRVMGT.DLL;1");
    p += record(root + p, 37, 4, false, "LOADER.INI;1");
    const std::string original_ubi =
        "[Rayman2]\r\nLanguage=French\r\nGLI_Dll=DirectX6\r\n"
        "GLI_Mode=1 - 640 x 480 x 16\r\n[Other]\r\nKeep=present\r\n";
    p += record(root + p, 32, static_cast<std::uint32_t>(original_ubi.size()),
                false, "UBI.INI;1");

    auto* dll = iso.data() + 21 * 2048;
    p = record(dll, 21, 2048, true, std::string(1, '\0'));
    p += record(dll + p, 20, 2048, true, std::string(1, '\1'));
    p += record(dll + p, 24, 6, false, "SND_CPA_MMX.INI;1");

    auto* data = iso.data() + 22 * 2048;
    p = record(data, 22, 2048, true, std::string(1, '\0'));
    p += record(data + p, 20, 2048, true, std::string(1, '\1'));
    p += record(data + p, 25, 5, false, "GAME.DAT;1");

    std::copy_n("GAME", 4, iso.data() + 23 * 2048);
    std::copy_n("AUDIO\n", 6, iso.data() + 24 * 2048);
    std::copy_n("DATA\n", 5, iso.data() + 25 * 2048);
    std::copy_n("TEMP", 4, iso.data() + 26 * 2048);
    std::copy_n("ICON", 4, iso.data() + 27 * 2048);
    std::copy_n("LOGO", 4, iso.data() + 28 * 2048);
    std::copy_n("DRV!", 4, iso.data() + 29 * 2048);
    std::copy_n("ICD!", 4, iso.data() + 30 * 2048);
    std::copy_n("DXP!", 4, iso.data() + 31 * 2048);
    std::copy_n("CL32", 4, iso.data() + 33 * 2048);
    std::copy_n("CLOK", 4, iso.data() + 34 * 2048);
    std::copy_n("DPLY", 4, iso.data() + 35 * 2048);
    std::copy_n("DRVM", 4, iso.data() + 36 * 2048);
    std::copy_n("RAYM", 4, iso.data() + 37 * 2048);
    std::copy(original_ubi.begin(), original_ubi.end(), iso.begin() + 32 * 2048);
    return iso;
}
static void write(const fs::path& p, const std::string& data) {
    std::ofstream out(p, std::ios::binary);
    check(static_cast<bool>(out), "test output create");
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    check(static_cast<bool>(out), "test output write");
}
static std::string contents(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    check(static_cast<bool>(in), "cannot read test output");
    return std::string(std::istreambuf_iterator<char>(in), {});
}

int main() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path root = fs::temp_directory_path() /
        ("r2fix-auto-tests-" + std::to_string(stamp));
    fs::create_directory(root);
    try {
        // No migration: previously installed trees are refused and untouched.
        {
            const auto oldroot=root/"legacy-refusal";
            fs::create_directories(oldroot/"rayman2");
            write(oldroot/"rayman2"/"rayman2.exe","OLD-GAME");
            bool refused=false;
            try {
                r2fix::Startup old(oldroot/"Rayman2Fix.exe");
                old.initialize();
            } catch(const std::exception&) {refused=true;}
            check(refused &&
                  contents(oldroot/"rayman2"/"rayman2.exe")=="OLD-GAME" &&
                  !fs::exists(oldroot/"game") &&
                  !fs::exists(oldroot/"Rayman2Fix.ini"),
                  "old installations are rejected without migration or mutation");
            fs::remove_all(oldroot);
        }
        // Interrupted settings edits must not recreate defaults or discard
        // either candidate. Exercise all nonempty combinations of the two
        // transaction files, with and without a published INI.
        for (unsigned mask=1; mask<=3; ++mask) {
            for (bool has_ini : {false,true}) {
                const auto dir=root/("interrupted-ini-"+std::to_string(mask)+
                                     (has_ini?"-published":"-missing"));
                fs::create_directories(dir);
                const auto ini=dir/"Rayman2Fix.ini";
                const auto pending=dir/"Rayman2Fix.ini.rayman2fix-new";
                const auto previous=dir/"Rayman2Fix.ini.rayman2fix-previous";
                const std::string original="[Debug]\r\nLog=0\r\n[Personal]\r\nKeep=original\r\n";
                const std::string staged="[Debug]\r\nLog=0\r\n[Personal]\r\nKeep=staged\r\n";
                if(has_ini) write(ini,original);
                if(mask&1) write(pending,staged);
                if(mask&2) write(previous,original);
                bool refused=false;
                try {
                    r2fix::Startup interrupted(dir/"Rayman2Fix.exe");
                    interrupted.initialize();
                } catch(const std::runtime_error& e) {
                    refused=std::string(e.what()).find("Interrupted Rayman2Fix.ini update")!=std::string::npos;
                }
                check(refused,"interrupted INI update must report recovery guidance");
                check(fs::exists(ini)==has_ini,"must not recreate missing INI");
                if(has_ini) check(contents(ini)==original,"published INI preserved");
                check(fs::exists(pending)==bool(mask&1),"pending INI presence preserved");
                check(fs::exists(previous)==bool(mask&2),"previous INI presence preserved");
                if(mask&1) check(contents(pending)==staged,"pending INI bytes preserved");
                if(mask&2) check(contents(previous)==original,"previous INI bytes preserved");
                check(!fs::exists(dir/"game") && !fs::exists(dir/"Rayman2Fix_installer.log"),
                      "must refuse before bootstrap deployment and logging");
            }
        }
        // A stopped extraction/publication must not mutate either an
        // existing installation or the temporary transaction directories.
        for (const char* name : {"game.installing", "game.installing.staging",
                                 "state.installing", "game.bootstrap-backup",
                                 "gog.installing"}) {
            for (bool existing : {false,true}) {
                const auto dir=root/(std::string("interrupted-game-")+name+
                                     (existing?"-existing":"-fresh"));
                const auto staging=dir/name;
                fs::create_directories(staging);
                write(staging/"keep.dat","STAGED-DATA");
                if(existing) {
                    fs::create_directories(dir/"game");
                    fs::create_directories(dir/"state");
                    write(dir/"game"/"personal.sav","SAVE");
                    write(dir/"state"/"keep.dat","STATE");
                    write(dir/"Rayman2Fix.ini","[Debug]\nLog=0\n");
                    write(dir/"Rayman2Fix_installer.log","PREVIOUS-LOG");
                }
                bool refused=false;
                try {
                    r2fix::Startup interrupted(dir/"Rayman2Fix.exe");
                    interrupted.initialize();
                } catch(const std::runtime_error& e) {
                    const std::string message=e.what();
                    refused=message.find("Interrupted game installation")!=std::string::npos &&
                            message.find(name)!=std::string::npos;
                }
                check(refused,"interrupted extraction must report recovery guidance");
                check(contents(staging/"keep.dat")=="STAGED-DATA","preserve staging bytes");
                check(!fs::exists(dir/"docs") && !fs::exists(dir/"mods"),
                      "must refuse before creating bootstrap directories");
                if(existing) {
                    check(contents(dir/"game"/"personal.sav")=="SAVE","preserve personal save");
                    check(contents(dir/"state"/"keep.dat")=="STATE","preserve state");
                    check(contents(dir/"Rayman2Fix.ini")=="[Debug]\nLog=0\n","preserve user settings");
                    check(contents(dir/"Rayman2Fix_installer.log")=="PREVIOUS-LOG","preserve log");
                } else {
                    check(!fs::exists(dir/"game") && !fs::exists(dir/"state") &&
                          !fs::exists(dir/"Rayman2Fix.ini") &&
                          !fs::exists(dir/"Rayman2Fix_installer.log"),
                          "must not create a fresh installation over staging");
                }
            }
        }
        // Every interrupted dependency path must be detected before
        // provisioning any other component or resetting the installer log.
        for (const char* name : {"game/fix.dll.installing",
                                 "game/glide2x.dll.installing",
                                 "game/glide2x.dll.bak.previous",
                                 "game/SDL3.dll.installing",
                                 "docs/GameFrame-LICENSE-APACHE.txt.installing",
                                 "docs/GameFrame-LICENSE-APACHE.txt.bak.previous",
                                 "docs/SDL3-LICENSE.txt.installing",
                                 "docs/innoextract-notices.txt.installing"}) {
            const auto dir=root/("interrupted-dependency-"+std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count()));
            const auto staged=dir/name;
            fs::create_directories(staged.parent_path());
            fs::create_directories(dir/"game");
            write(staged,"UNFINISHED");
            write(dir/"game"/"fix.dll","PREVIOUS-RUNTIME");
            write(dir/"Rayman2Fix.ini","[Debug]\nLog=0\n");
            write(dir/"Rayman2Fix_installer.log","PREVIOUS-LOG");
            bool refused=false;
            try {
                r2fix::Startup interrupted(dir/"Rayman2Fix.exe");
                interrupted.initialize();
            } catch(const std::runtime_error& e) {
                const std::string message=e.what();
                refused=message.find("Interrupted dependency update")!=std::string::npos &&
                        message.find(name)!=std::string::npos;
            }
            check(refused && contents(staged)=="UNFINISHED" &&
                  contents(dir/"game"/"fix.dll")=="PREVIOUS-RUNTIME" &&
                  contents(dir/"Rayman2Fix.ini")=="[Debug]\nLog=0\n" &&
                  contents(dir/"Rayman2Fix_installer.log")=="PREVIOUS-LOG" &&
                  !fs::exists(dir/"mods"),
                  "interrupted dependency transaction preserves prior files");
            fs::remove_all(dir);
        }
        // Deterministic disk-space policy tests: no need to fill a real disk.
        {
            constexpr std::uintmax_t mib = 1024ull * 1024;
            const auto cd = r2fix::installation_space_required(100*mib,1,3*mib);
            const auto gog = r2fix::installation_space_required(100*mib,2);
            check(cd==135*mib,"CD space includes bootstrap and staging margin");
            check(gog==232*mib,"GOG space includes both payload copies");
            r2fix::require_installation_space("CD extraction",cd,cd);
            r2fix::require_installation_space("GOG extraction",gog,gog+1);
            for (const auto required : {cd,gog}) {
                bool refused=false;
                try {
                    r2fix::require_installation_space("test",required,required-1);
                } catch(const std::runtime_error& e) {
                    const std::string message=e.what();
                    refused=message.find("Insufficient disk space")!=std::string::npos &&
                            message.find("required_bytes="+std::to_string(required))!=std::string::npos &&
                            message.find("available_bytes="+std::to_string(required-1))!=std::string::npos;
                }
                check(refused,"shortfall reports exact required and available bytes");
            }
            constexpr auto unknown=(std::numeric_limits<std::uintmax_t>::max)();
            bool unknown_refused=false, overflow_refused=false;
            try { r2fix::require_installation_space("test",cd,unknown); }
            catch(const std::runtime_error&) { unknown_refused=true; }
            try { (void)r2fix::installation_space_required(unknown,2); }
            catch(const std::runtime_error&) { overflow_refused=true; }
            check(unknown_refused && overflow_refused,"unknown capacity and estimate overflow refused");
        }
        // First install enables diagnostics and retains both session logs;
        // only successful verified game completion consumes this marker.
        {
            const auto test_root=root/"first-session-logging";
            fs::create_directories(test_root);
            const auto ini=test_root/"Rayman2Fix.ini";
            const auto install_log=test_root/"Rayman2Fix_installer.log";
            const auto runtime_log=test_root/"Rayman2Fix.log";
            {
                r2fix::Startup first(test_root/"Rayman2Fix.exe");
                first.initialize();
                r2fix::log_system_inventory(first);
                check(contents(ini).find("Log=1")!=std::string::npos &&
                      contents(ini).find("auto-disable logs after first successful verified game run")!=
                          std::string::npos,
                      "fresh installation starts with one-shot Log=1");
                check(fs::exists(install_log) && !fs::exists(runtime_log),
                      "installer-only stage writes installer log, not runtime log");
                // An installation attempt/--install-only must leave the marker
                // until the *first actual successful verified game session*.
                const auto before=contents(ini);
                first.log("INSTALL-ONLY: no game session yet");
                check(contents(ini)==before,
                      "installer-only work must not auto-disable first session logs");
                first.prepare_runtime_log();
                const auto installer_before=contents(install_log);
                const auto runtime_before=contents(runtime_log);
                const std::string banner = "RUNTIME-SESSION: fix.dll and GameFrame diagnostics; "
                                           "installer=Rayman2Fix_installer.log\n";
                check(runtime_before.find(banner + "SYS-OS: ") == 0 &&
                      runtime_before.find("INSTALL-ONLY:") == std::string::npos &&
                      runtime_before.find("SYS-CONTROLLER:") == std::string::npos,
                      "only the system summary follows the runtime banner");
                const auto summary = runtime_before.substr(banner.size());
                check(installer_before.find(summary) != std::string::npos,
                      "game log reuses the current installer inventory verbatim");
#ifdef _WIN32
                for (const char* key : {"SYS-OS: runtime=", "SYS-OS: Win32=", "SYS-WINE: ",
                                        "SYS-HOST: OS=", "SYS-CPU: model=", "SYS-RAM: ",
                                        "SYS-DISPLAYS: "}) {
                    check(summary.find(key) != std::string::npos,
                          "missing Windows system inventory field in game log");
                }
                // A headless adapter may not expose a driver via D3D9.
                for (const char* key : {"SYS-DISPLAY: ", "SYS-GPU: ", "SYS-GRAPHICS-DRIVER: "}) {
                    check(installer_before.find(key) == std::string::npos ||
                          summary.find(key) != std::string::npos,
                          "game log must include available display and graphics diagnostics");
                }
#else
                check(summary == "SYS-OS: non-Windows host test environment\n",
                      "host tests must not report a Windows or Wine session");
#endif
                first.prepare_runtime_log();
                check(contents(runtime_log) == runtime_before,
                      "resetting the game log writes exactly one copy of the inventory");
                check(r2fix::finish_first_session_logging(ini),
                      "successful verified session consumes one-shot logging marker");
                check(contents(ini).find("Log=0")!=std::string::npos &&
                      contents(ini).find("auto-disable logs after first successful verified game run")==
                          std::string::npos,
                      "first successful game session automatically stores Log=0");
                check(contents(install_log)==installer_before &&
                      contents(runtime_log)==runtime_before,
                      "the two first-session logs remain available after opt-out");
                const auto completed=contents(ini);
                check(!r2fix::finish_first_session_logging(ini) &&
                      contents(ini)==completed,
                      "automatic opt-out runs only once");
                // User-set Log=1 without the one-shot marker remains untouched.
                write(ini, "[Debug]\nLog=1\n[Personal]\nKeep=manual\n");
                const auto manual=contents(ini);
                check(!r2fix::finish_first_session_logging(ini) &&
                      contents(ini)==manual,
                      "manually reenabled logging is never auto-disabled");
                write(ini, "[Debug]\nLog=0\n");
            }
            // Later invocations must neither rewrite nor erase the original
            // two first-session diagnostics.
            const auto retained_installer = contents(install_log);
            const auto retained_runtime = contents(runtime_log);
            {
                r2fix::Startup next(test_root/"Rayman2Fix.exe");
                next.initialize();
                next.log_system_info("SYS-OS: must not replace the first session");
                next.prepare_runtime_log();
                next.log("MUST-NOT-APPEND-WHEN-SILENT");
                check(!next.logging_enabled() &&
                      contents(install_log)==retained_installer &&
                      contents(runtime_log)==retained_runtime,
                      "later Log=0 runs preserve both original logs byte for byte");
            }
            // Preserve BOM, CRLF and unrelated options on first-session edit.
            const std::string bom="\xef\xbb\xbf";
            write(ini,bom+"[Debug]\r\nLog=1\r\n"
                      "; Rayman2Fix: auto-disable logs after first successful verified game run\r\n"
                      "[Personal]\r\nKeep=present\r\n");
            check(r2fix::finish_first_session_logging(ini) &&
                  contents(ini)==bom+"[Debug]\r\nLog=0\r\n"
                                 "[Personal]\r\nKeep=present\r\n",
                  "first-session opt-out preserves Windows BOM, CRLF and user options");
            // Never rewrite ambiguous user INIs.
            const auto ambiguous=bom+"[Debug]\r\nLog=1\r\nLog=1\r\n"
                "; Rayman2Fix: auto-disable logs after first successful verified game run\r\n";
            write(ini,ambiguous);
            check(!r2fix::finish_first_session_logging(ini) &&
                  contents(ini)==ambiguous,
                  "duplicated Log keys are left untouched");
            fs::remove_all(test_root);
        }
        r2fix::Startup app(root / "Rayman2Fix.exe");
        app.initialize();
        app.log("LAUNCH-PRETEST: launcher active");
        check(!fs::exists(root / "Rayman2Fix.log"),
              "runtime log is not created during installer initialization");
        app.prepare_runtime_log();
        {
            std::ofstream child(root / "Rayman2Fix.log",
                                std::ios::binary | std::ios::app);
            check(static_cast<bool>(child), "DLL can append to runtime log");
            child << "RUNTIME-HUD: child log visible\n";
            check(static_cast<bool>(child), "runtime log write succeeds");
        }
        app.log("LAUNCH-POSTTEST: launcher resumed");
        const auto installer_log=contents(root / "Rayman2Fix_installer.log");
        const auto runtime_log=contents(root / "Rayman2Fix.log");
        check(installer_log.find("LAUNCH-PRETEST: launcher active") != std::string::npos &&
              installer_log.find("LAUNCH-POSTTEST: launcher resumed") != std::string::npos &&
              installer_log.find("RUNTIME-HUD:") == std::string::npos &&
              runtime_log.find("RUNTIME-HUD: child log visible") != std::string::npos &&
              runtime_log.find("LAUNCH-PRETEST:") == std::string::npos,
              "installer and runtime traces must not mix");
        app.prepare_runtime_log();
        check(contents(root / "Rayman2Fix.log") ==
                  "RUNTIME-SESSION: fix.dll and GameFrame diagnostics; "
                  "installer=Rayman2Fix_installer.log\n" &&
              contents(root / "Rayman2Fix_installer.log").find(
                  "LAUNCH-PRETEST:") != std::string::npos,
              "next game launch starts with exactly one runtime session header "
              "and no lines from an earlier game");
        check(fs::exists(root / "Rayman2Fix.ini"),
              "bootstrap initialization must create INI when absent");
        check(contents(root/"Rayman2Fix.ini").find(
                  "jail_20 and guarded F248 for learn_10") != std::string::npos &&
              contents(root/"Rayman2Fix.ini").find(
                  "Learn_10 skip remains disabled") == std::string::npos &&
              contents(root/"Rayman2Fix.ini").find(
                  "DisableLearn10Skip") == std::string::npos,
              "fresh default INI documents both skips without exposing debug override");
        check(fs::is_directory(root / "mods" / "textures"),
              "bootstrap creates a textures folder for replacement images");
        check(fs::is_directory(root / "docs"),
              "bootstrap creates a separate docs/ folder");
        check(!fs::exists(root / "third_party"),
              "new renderer layout must not create a third_party/ folder");
        check(fs::is_regular_file(root / "docs" / "build-info.txt") &&
              !fs::exists(root / "build-info.txt"),
              "installer writes build identity exclusively to docs/");
        check(!fs::exists(root / "state"),
              "state/ is reserved for verified installation receipts");
#ifdef _WIN32
        check(fs::is_regular_file(root / "game" / "glide2x.dll") &&
              !fs::exists(root / "third_party"),
              "single EXE installs Glide into game/ beside rayman2.exe");
        check(fs::is_regular_file(root / "docs" / "README.md") &&
              !fs::exists(root / "README.md"),
              "single EXE deploys documentation only inside docs/");
        check(fs::is_regular_file(root / "docs" / "GameFrame-LICENSE-APACHE.txt") &&
              !fs::exists(root / "third_party" / "gameframe" /
                          "GameFrame-LICENSE-APACHE.txt"),
              "GameFrame Apache license remains deployed, under docs/ only");
        check(fs::is_regular_file(root / "docs" / "LICENSE") &&
              !fs::exists(root / "LICENSE") &&
              contents(root / "docs" / "LICENSE").find("GNU GENERAL PUBLIC LICENSE") !=
                  std::string::npos &&
              contents(root / "docs" / "LICENSE").find("Version 3, 29 June 2007") !=
                  std::string::npos,
              "single EXE deploys full GPLv3 license in docs/ only, separate from GameFrame");
#ifdef RAYMAN2FIX_BUNDLED_SDL3
        const auto sdl = root / "game" / "SDL3.dll";
        const auto notice = root / "docs" / "SDL3-LICENSE.txt";
        check(fs::is_regular_file(sdl) && fs::is_regular_file(notice) &&
              !fs::exists(root / "mods" / "SDL3.dll"),
              "SDL3 beside game runtime; notice under docs");
        const auto sdl_bytes = contents(sdl);
        const auto notice_bytes = contents(notice);
        check(r2fix::sha256_file(sdl) == "6d7e653aa9c762ceda4fffc054a504dcce273e016eb9f1fe079b6409a058a9f7" &&
              r2fix::sha256_file(notice) == "1c040b8271b37e5076359f8fd54240e371114112924d2df81ef87c7d6a1dfdfd",
              "embedded PE and zlib notice deployed");
        // A new launcher invocation owns a fresh log stream. Do not
        // reopen the original Startup's stream while it is still open.
        const auto repair_root = root / "sdl-repair-test";
        fs::create_directory(repair_root);
        const auto repair_sdl = repair_root / "game" / "SDL3.dll";
        const auto repair_notice = repair_root / "docs" / "SDL3-LICENSE.txt";
        const auto repair_log = repair_root / "Rayman2Fix_installer.log";
        const auto provision = [&] {
            r2fix::Startup invocation(repair_root / "Rayman2Fix.exe");
            invocation.initialize();
        };
        provision();
        // Synthetic user files, deliberately not assumptions about Rayman 2's
        // real save filenames. Exercise preservation during normal provisioning
        // and replacement of a damaged bundled dependency.
        const auto profile=repair_root/"game"/"test-player-profile";
        fs::create_directory(profile);
        const std::string save_bytes("SAVE\0DATA\x01\xff",11);
        write(profile/"slot.test",save_bytes);
        write(repair_root/"mods"/"textures"/"custom.rgba","USER-TEXTURE");
        write(repair_root/"docs"/"README.md","USER-EDITED-GUIDE");
        const auto save_time=fs::last_write_time(profile/"slot.test");
        const auto user_files_preserved=[&] {
            check(contents(profile/"slot.test")==save_bytes &&
                  fs::last_write_time(profile/"slot.test")==save_time &&
                  contents(repair_root/"mods"/"textures"/"custom.rgba")=="USER-TEXTURE" &&
                  contents(repair_root/"docs"/"README.md")=="USER-EDITED-GUIDE",
                  "dependency provisioning preserves unrelated user files and save timestamp");
        };
        const auto unchanged_time = fs::last_write_time(repair_sdl);
        provision();
        check(contents(repair_sdl) == sdl_bytes && contents(repair_notice) == notice_bytes &&
              fs::last_write_time(repair_sdl) == unchanged_time &&
              contents(repair_log).find("status=unchanged runtime-active=0") != std::string::npos,
              "identical SDL3 payload remains unchanged");
        user_files_preserved();
        write(repair_sdl, "CORRUPTED-SDL3");
        write(repair_notice, "CORRUPTED-NOTICE");
        provision();
        check(contents(repair_sdl) == sdl_bytes && contents(repair_notice) == notice_bytes &&
              !fs::exists(repair_root / "game" / "SDL3.dll.installing") &&
              !fs::exists(repair_root / "game" / "SDL3.dll.bak"),
              "corrupt SDL3 and notice restored without permanent backups");
        check(contents(repair_log).find("status=replaced runtime-active=0") != std::string::npos,
              "replacement is logged without claiming runtime activation");
        user_files_preserved();
        // Windows file sharing: keep the old bytes readable but deny
        // replacement/deletion until this test releases its handle.
        for (const char* name : {"fix.dll","glide2x.dll","SDL3.dll"}) {
            const auto dll=repair_root/"game"/name;
            const auto embedded=contents(dll);
            const auto backup=repair_root/"game"/"glide2x.dll.bak";
            const bool glide=std::string(name)=="glide2x.dll";
            if(glide) {
                write(backup,"PREVIOUS-GLIDE-BACKUP");
                write(repair_root/"game"/"glide2x.dll.bak.1","OLD-NUMBERED");
                write(repair_root/"game"/"glide2x.dll.bak.personal","USER-FILE");
            }
            write(dll,"OLD-DLL");
            HANDLE locked=CreateFileW(dll.c_str(),GENERIC_READ,FILE_SHARE_READ,
                                      nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
            check(locked!=INVALID_HANDLE_VALUE,"open DLL with delete sharing denied");
            bool refused=false;
            try { provision(); }
            catch(const std::exception&) { refused=true; }
            catch(...) { CloseHandle(locked); throw; }
            CloseHandle(locked);
            check(refused && contents(dll)=="OLD-DLL",
                  "locked dependency replacement preserves the previous DLL");
            auto stage=dll; stage+=".installing";
            check(!fs::exists(stage),"failed replacement cleans its own staging file");
            if(glide) {
                check(contents(backup)=="PREVIOUS-GLIDE-BACKUP" &&
                      !fs::exists(repair_root/"game"/"glide2x.dll.bak.previous"),
                      "failed renderer replacement retains earlier backup");
            }
            provision();
            check(contents(dll)==embedded,"replacement succeeds after releasing handle");
            auto obsolete=dll; obsolete+=".bak";
            check(!fs::exists(obsolete),"successful dependency replacement leaves no backup");
            if(glide) {
                check(!fs::exists(repair_root/"game"/"glide2x.dll.bak.1") &&
                      contents(repair_root/"game"/"glide2x.dll.bak.personal")=="USER-FILE",
                      "verified renderer removes only recognized legacy backups");
            }
            user_files_preserved();
        }
        fs::remove_all(repair_root);
#endif
        const auto installed_guide=contents(root / "docs" / "README.md");
        check(installed_guide.find("Installation neuve uniquement") !=
                    std::string::npos &&
              installed_guide.find("state/") != std::string::npos,
              "bundled guide describes clean installs and receipt separation");
#endif
        check(contents(root / "Rayman2Fix.ini").find("AspectRatio=Auto") != std::string::npos &&
              contents(root / "Rayman2Fix.ini").find("SkipCinematics=1") != std::string::npos &&
              contents(root / "Rayman2Fix.ini").find("RemoveDialogueBackgrounds=1") != std::string::npos &&
              contents(root / "Rayman2Fix.ini").find("RemoveCinematicBars=1") != std::string::npos &&
              contents(root / "Rayman2Fix.ini").find("MusicInPauseMenu=1") != std::string::npos &&
              contents(root / "Rayman2Fix.ini").find("GamepadVibration=1") != std::string::npos &&
              contents(root / "Rayman2Fix.ini").find("Resolution=") == std::string::npos,
              "bootstrap has no Resolution setting and five enabled-by-default feature flags");
        write(root / "game" / "fix.dll", "BOOTSTRAP");
        write(root / "Rayman2Fix.ini",
              "[Debug]\nLog=1\n\n[Graphics]\n");
        const auto user_ini = root / "Rayman2Fix.ini";
        check(r2fix::configured_fps_limit(user_ini) == 60,
              "older INI without FPSLimit uses default 60");
        write(user_ini, "[Graphics]\nFPSLimit=120\n");
        check(r2fix::configured_fps_limit(user_ini) == 120,
              "custom FPSLimit=120 read from user INI");
        write(user_ini, "[Graphics]\nFPSLimit=0\n");
        check(r2fix::configured_fps_limit(user_ini) == 0,
              "FPSLimit=0 disables frame pacing");
        write(user_ini, "[Graphics]\nFPSLimit=240\n");
        check(r2fix::configured_fps_limit(user_ini) == 240,
              "maximum FPSLimit=240 accepted");
        for (const auto* invalid : {"-1", "5", "241", "abc", "99999999999", ""}) {
            write(user_ini, std::string("[Graphics]\nFPSLimit=") + invalid + "\n");
            bool refused = false;
            try { (void)r2fix::configured_fps_limit(user_ini); }
            catch (const std::exception&) { refused = true; }
            check(refused, "invalid or unsupported FPSLimit rejected");
        }
        write(user_ini,
              "[Debug]\nLog=1\n\n[Graphics]\nFPSLimit=60\n");
        write(user_ini, "[Graphics]\nAspectRatio=4:3\n"
                        "[Features]\nSkipCinematics=1\n");
        check(r2fix::configured_aspect_ratio_is_4_3(user_ini) &&
              r2fix::configured_skip_cinematics(user_ini),
              "4:3 and cinematic skip opt-in recognized");
        check(r2fix::configured_remove_dialogue_backgrounds(user_ini) &&
              r2fix::configured_remove_cinematic_bars(user_ini),
              "both visual filters default to enabled when absent");
        check(r2fix::configured_music_in_pause_menu(user_ini),
              "ESC menu music defaults to enabled when absent");
        check(r2fix::configured_gamepad_vibration(user_ini),
              "gamepad vibration defaults to enabled when absent");
        write(user_ini,"[Features]\nGamepadVibration=1\n");
        check(r2fix::configured_gamepad_vibration(user_ini),"explicit vibration enable works");
        write(user_ini,"[Features]\ngamepadvibration=0\n[Personal]\nName=kept\n");
        check(!r2fix::configured_gamepad_vibration(user_ini),"case-insensitive vibration opt-out works");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        const auto vibration_opt_out=contents(user_ini);
        check(vibration_opt_out.find("gamepadvibration=0")!=std::string::npos &&
              vibration_opt_out.find("GamepadVibration=1")==std::string::npos &&
              vibration_opt_out.find("Name=kept")!=std::string::npos,
              "upgrade preserves explicit vibration opt-out and unrelated settings");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        check(contents(user_ini)==vibration_opt_out,"vibration opt-out migration is idempotent");
        write(user_ini,"[Features]\nMusicInPauseMenu=1\n");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        const auto vibration_migrated=contents(user_ini);
        check(vibration_migrated.find("GamepadVibration=1")!=std::string::npos &&
              r2fix::configured_gamepad_vibration(user_ini),"missing vibration option is migrated to default 1");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        check(contents(user_ini)==vibration_migrated,"vibration default migration is idempotent");
        write(user_ini,"[Features]\nMusicInPauseMenu=1\nRemoveDialogueBackgrounds=1\nRemoveCinematicBars=1\n");
        check(r2fix::configured_music_in_pause_menu(user_ini) &&
              r2fix::configured_remove_dialogue_backgrounds(user_ini) &&
              r2fix::configured_remove_cinematic_bars(user_ini),
              "opt-in ESC music coexists with visual filters");
        // The feature flag and graphics aspect ratio must remain
        // independent. This validates configuration wiring, NOT in-game
        // first-ESC Theme availability or a Wine rendering callback.
        for (const char* aspect : {"Auto", "4:3"}) {
            write(user_ini,std::string("[Graphics]\nAspectRatio=")
                + aspect + "\n[Features]\nMusicInPauseMenu=1\n"
                "SkipCinematics=1\n");
            check(r2fix::configured_music_in_pause_menu(user_ini) &&
                  r2fix::configured_skip_cinematics(user_ini),
                  "ESC music and intro skip enabled at any selected aspect");
            const auto canvas=r2fix::render_resolution_for_display(
                1920u,1080u,r2fix::configured_aspect_ratio_is_4_3(user_ini));
            check(canvas==(std::string(aspect)=="4:3" ?
                  std::make_pair(1440u,1080u) :
                  std::make_pair(1920u,1080u)),
                  "native output aspect independently controls canvas");
        }
        write(user_ini,"[Features]\nMusicInPauseMenu=0\n");
        check(!r2fix::configured_music_in_pause_menu(user_ini),
              "explicit ESC music opt-out works");
        write(user_ini,"[Graphics]\nAspectRatio=4:3\n"
                       "[Features]\nSkipCinematics=1\nRemoveDialogueBackgrounds=1\n"
                       "RemoveCinematicBars=0\n");
        check(r2fix::configured_remove_dialogue_backgrounds(user_ini) &&
              !r2fix::configured_remove_cinematic_bars(user_ini),
              "dialogue-only opt-in does not enable cinematic filter");
        write(user_ini,"[Features]\nRemoveDialogueBackgrounds=0\nRemoveCinematicBars=1\n");
        check(!r2fix::configured_remove_dialogue_backgrounds(user_ini) &&
              r2fix::configured_remove_cinematic_bars(user_ini),
              "cinematic-only opt-in does not enable dialogue filter");
        write(user_ini,"[Graphics]\nAspectRatio=4:3\n"
                       "[Features]\nSkipCinematics=1\nRemoveDialogueBackgrounds=1\n"
                       "RemoveCinematicBars=1\n");
        check(r2fix::render_resolution_for_display(1920u,1080u,true) ==
              std::make_pair(1440u,1080u),"1920x1080: 4:3 content area 1440x1080");
        write(user_ini, "[Graphics]\nAspectRatio=4:3\n");
        check(r2fix::render_resolution_for_display(1280u,800u,true) ==
              std::make_pair(1064u,798u),"1280x800 exact 4:3");
        write(user_ini, "[Graphics]\nAspectRatio=Auto\n");
        check(r2fix::render_resolution_for_display(1920u,1080u,false) ==
              std::make_pair(1920u,1080u),"default wide unchanged");
        const auto desktop=r2fix::desktop_resolution();
        check(desktop.first>=640u && desktop.second>=480u &&
              r2fix::configured_render_resolution(user_ini)==desktop,
              "Auto mode uses detected desktop resolution without an INI override");
        for(const auto* bad:{"2","yes",""}) {
            write(user_ini,std::string("[Graphics]\nAspectRatio=")+bad+"\n");
            bool refused=false;
            try{(void)r2fix::configured_aspect_ratio_is_4_3(user_ini);}
            catch(const std::exception&){refused=true;}
            check(refused,"invalid AspectRatio rejected");
            write(user_ini,std::string("[Features]\nSkipCinematics=")+bad+"\n");
            refused=false;
            try{(void)r2fix::configured_skip_cinematics(user_ini);}
            catch(const std::exception&){refused=true;}
            check(refused,"invalid cinematic flag rejected");
            write(user_ini,std::string("[Features]\nRemoveDialogueBackgrounds=")+bad+"\n");
            refused=false;
            try{(void)r2fix::configured_remove_dialogue_backgrounds(user_ini);}
            catch(const std::exception&){refused=true;}
            check(refused,"invalid dialogue flag rejected");
            write(user_ini,std::string("[Features]\nRemoveCinematicBars=")+bad+"\n");
            refused=false;
            try{(void)r2fix::configured_remove_cinematic_bars(user_ini);}
            catch(const std::exception&){refused=true;}
            check(refused,"invalid cinematic bars flag rejected");
            write(user_ini,std::string("[Features]\nMusicInPauseMenu=")+bad+"\n");
            refused=false;
            try{(void)r2fix::configured_music_in_pause_menu(user_ini);}
            catch(const std::exception&){refused=true;}
            check(refused,"invalid ESC music flag rejected");
            const auto invalid_vibration=std::string("[Features]\nGamepadVibration=")+bad+"\n";
            write(user_ini,invalid_vibration);
            refused=false;
            try{(void)r2fix::configured_gamepad_vibration(user_ini);}
            catch(const std::exception&){refused=true;}
            check(refused,"invalid vibration flag rejected");
            refused=false;
            try{r2fix::ensure_rayman2fix_ini_options(user_ini);}
            catch(const std::exception&){refused=true;}
            check(refused && contents(user_ini)==invalid_vibration,
                  "invalid vibration flag is rejected before rewriting the INI");
        }
        const std::string bom="\xef\xbb\xbf";
        write(user_ini,bom+"[Debug]\r\nLog=0\r\n"
              "[Graphics]\r\nFPSLimit=60\r\n"
              "; comment\r\n[Personal]\r\nSetting=keep\r\n");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        const auto migrated=contents(user_ini);
        check(migrated.find(bom)==0 &&
              migrated.find("Log=0\r\n")!=std::string::npos &&
              migrated.find("Setting=keep\r\n")!=std::string::npos &&
              migrated.find("; comment\r\n")!=std::string::npos &&
              migrated.find("AspectRatio=Auto\r\n")!=std::string::npos &&
              migrated.find("[Features]\r\n")!=std::string::npos &&
              migrated.find("SkipCinematics=1\r\n")!=std::string::npos &&
              migrated.find("RemoveDialogueBackgrounds=1\r\n")!=std::string::npos &&
              migrated.find("RemoveCinematicBars=1\r\n")!=std::string::npos &&
              migrated.find("MusicInPauseMenu=1\r\n")!=std::string::npos &&
              migrated.find("GamepadVibration=1\r\n")!=std::string::npos,
              "existing INI migration retains BOM, CRLF, custom values");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        check(contents(user_ini)==migrated,"migration is idempotent");

        // User opt-outs must remain respected: new defaults are not forced on
        // previously explicit 0 values or rewritten on repeat launches.
        write(user_ini,"[Features]\nSkipCinematics=0\n"
                       "RemoveDialogueBackgrounds=0\n"
                       "RemoveCinematicBars=0\n"
                       "MusicInPauseMenu=0\n[Personal]\nName=kept\n");
        check(!r2fix::configured_skip_cinematics(user_ini) &&
              !r2fix::configured_remove_dialogue_backgrounds(user_ini) &&
              !r2fix::configured_remove_cinematic_bars(user_ini) &&
              !r2fix::configured_music_in_pause_menu(user_ini),
              "explicit 0 opt-outs override every new default");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        const auto opted_out=contents(user_ini);
        check(opted_out.find("SkipCinematics=0")!=std::string::npos &&
              opted_out.find("RemoveDialogueBackgrounds=0")!=std::string::npos &&
              opted_out.find("RemoveCinematicBars=0")!=std::string::npos &&
              opted_out.find("MusicInPauseMenu=0")!=std::string::npos &&
              opted_out.find("Name=kept")!=std::string::npos,
              "INI normalization preserves existing disabled options and custom keys");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        check(contents(user_ini)==opted_out,"explicit opt-out normalization is idempotent");

        write(user_ini,"[Features]\nRemoveCinematicBars=0\n");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        check(r2fix::configured_skip_cinematics(user_ini) &&
              r2fix::configured_remove_dialogue_backgrounds(user_ini) &&
              !r2fix::configured_remove_cinematic_bars(user_ini) &&
              r2fix::configured_music_in_pause_menu(user_ini),
              "missing features default to 1 while explicitly disabled bars stay at 0");
        // Retire the former experimental switch regardless of its value;
        // the explicit single MusicInPauseMenu option always wins.
        for (const char* old_early : {"0","1"}) {
            write(user_ini,bom+std::string("[Debug]\r\nLog=0\r\n")+
                  "[Features]\r\nMusicInPauseMenu=1\r\n"
                  "; Experimental: attempt ESC music while Theme handoff is pending\r\n"
                  "; Default 0; requires MusicInPauseMenu=1 and Debug Log=1\r\n"
                  "EarlyThemeMusicExperimental="+old_early+"\r\n"
                  "[Personal]\r\nSetting=keep\r\n");
            r2fix::ensure_rayman2fix_ini_options(user_ini);
            const auto cleaned=contents(user_ini);
            check(cleaned.find(bom)==0 &&
                  cleaned.find("Log=0\r\n")!=std::string::npos &&
                  cleaned.find("MusicInPauseMenu=1\r\n")!=std::string::npos &&
                  cleaned.find("Setting=keep\r\n")!=std::string::npos &&
                  cleaned.find("EarlyThemeMusicExperimental")==std::string::npos &&
                  cleaned.find("; Experimental: attempt ESC music")==std::string::npos &&
                  r2fix::configured_music_in_pause_menu(user_ini),
                  "legacy Theme setting removed while one music toggle survives");
            r2fix::ensure_rayman2fix_ini_options(user_ini);
            check(contents(user_ini)==cleaned,
                  "retired experimental-key migration is idempotent");
        }
        write(user_ini,"[Features]\nMusicInPauseMenu=0\n"
                       "EarlyThemeMusicExperimental=1\n");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        check(!r2fix::configured_music_in_pause_menu(user_ini) &&
              contents(user_ini).find("EarlyThemeMusicExperimental")==std::string::npos,
              "legacy experiment cannot override an explicit disabled music option");
        // Existing boolean settings migrate without losing the chosen geometry.
        write(user_ini,"[Graphics]\nForce4x3=1\n"
                       "[Personal]\nSetting=keep\n");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        const auto old_enabled=contents(user_ini);
        check(old_enabled.find("AspectRatio=4:3")!=std::string::npos &&
              old_enabled.find("Force4x3=")==std::string::npos &&
              old_enabled.find("Setting=keep")!=std::string::npos &&
              r2fix::render_resolution_for_display(
                  1920u,1080u,r2fix::configured_aspect_ratio_is_4_3(user_ini))==
                  std::make_pair(1440u,1080u),
              "Force4x3=1 migrates to 4:3 with identical geometry");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        check(contents(user_ini)==old_enabled,"aspect migration is idempotent");
        write(user_ini,"[Graphics]\nForce4x3=0\n");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        check(r2fix::configured_aspect_ratio(user_ini)=="Auto" &&
              contents(user_ini).find("Force4x3=")==std::string::npos,
              "Force4x3=0 migrates to Auto");
        write(user_ini,"[Graphics]\nForce4x3=1\nAspectRatio=auto\n");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        check(r2fix::configured_aspect_ratio(user_ini)=="Auto" &&
              contents(user_ini).find("Force4x3=")==std::string::npos,
              "explicit AspectRatio wins over the obsolete flag");
        write(user_ini,"[Graphics]\nForce4x3=2\n");
        bool invalid_legacy_aspect=false;
        try{r2fix::ensure_rayman2fix_ini_options(user_ini);}
        catch(const std::exception&){invalid_legacy_aspect=true;}
        check(invalid_legacy_aspect &&
              contents(user_ini).find("Force4x3=2")!=std::string::npos,
              "invalid old flag fails without altering INI");
        write(user_ini,"[Features]\nRemoveBlackFrames=1\n"
                       "RemoveCinematicBars=0\n; user setting retained\n");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        const auto legacy_migrated=contents(user_ini);
        check(legacy_migrated.find("RemoveBlackFrames=")==std::string::npos &&
              legacy_migrated.find("RemoveDialogueBackgrounds=1")!=std::string::npos &&
              legacy_migrated.find("RemoveCinematicBars=0")!=std::string::npos &&
              legacy_migrated.find("; user setting retained")!=std::string::npos &&
              r2fix::configured_remove_dialogue_backgrounds(user_ini) &&
              !r2fix::configured_remove_cinematic_bars(user_ini),
              "legacy combined opt-in migrated, explicit cinematic override kept");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        check(contents(user_ini)==legacy_migrated,"legacy migration is idempotent");
        write(user_ini,"[Features]\nRemoveBlackFrames=1\n");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        check(r2fix::configured_remove_dialogue_backgrounds(user_ini) &&
              r2fix::configured_remove_cinematic_bars(user_ini),
              "legacy enabled setting migrates to both enabled");
        write(user_ini,"[Features]\nRemoveBlackFrames=0\n");
        r2fix::ensure_rayman2fix_ini_options(user_ini);
        check(!r2fix::configured_remove_dialogue_backgrounds(user_ini) &&
              !r2fix::configured_remove_cinematic_bars(user_ini),
              "explicit legacy disabled setting retains disabled visual filters");
        write(user_ini,"[Features]\nRemoveBlackFrames=bogus\n");
        bool legacy_refused=false;
        try{r2fix::ensure_rayman2fix_ini_options(user_ini);}
        catch(const std::exception&){legacy_refused=true;}
        check(legacy_refused && contents(user_ini).find("RemoveBlackFrames=bogus")!=std::string::npos,
              "invalid legacy setting rejected without altering INI");
        write(user_ini,
              "[Debug]\nLog=1\n\n[Graphics]\nFPSLimit=60\n");
        write(root / "mods" / "textures" / "logo.rgba", "NEW-HD-LOGO");
        write(root / "mods" / "textures" / "custom.rgba", "USER-IMAGE");
        auto automatic_failure = r2fix::AutomaticFailure::none;
        std::vector<bool> visibility;
        app.set_install_console([&](bool show) { visibility.push_back(show); });
        check(r2fix::run_automatic(app, false, &automatic_failure) == 2,
              "no game or image must report missing media, not success");
        check(visibility == std::vector<bool>{true},
              "first-install diagnostics stay visible on missing media");
        app.set_install_console({});
        check(automatic_failure == r2fix::AutomaticFailure::missing_source,
              "missing-media dialog reason is distinct from other failures");
        check(std::string(r2fix::automatic_failure_message(automatic_failure)).find("GOG") != std::string::npos &&
              std::string(r2fix::automatic_failure_message(automatic_failure)).find("BIN") != std::string::npos &&
              r2fix::automatic_failure_message(r2fix::AutomaticFailure::none) == nullptr,
              "missing media message explains the required setup files; no failure has no dialog");
        check(!fs::exists(root / "game" / "rayman2.exe"),
              "missing media must not mark game installed");

        // A bad GOG receipt must stop the automatic path before config
        // repair or starting a child, even if a game executable is present.
        {
            const auto temp = root / "failed-gog-check";
            const auto installed = temp / "game";
            fs::create_directories(installed);
            fs::create_directories(temp / "state");
            r2fix::Startup instance(temp / "Rayman2Fix.exe");
            visibility.clear();
            instance.set_install_console([&](bool show) { visibility.push_back(show); });
            write(installed / "rayman2.exe", "invalid game");
            write(installed / "ubi.ini", "[Rayman2]\r\nLanguage=French\r\n");
            write(temp / "state" / ".rayman2fix-gog-files.tsv",
                  "RAYMAN2FIX-GOG-FILES\t1\nPRODUCT\t1207658940\n");
            const auto original = contents(installed / "ubi.ini");
            for (const bool install_only : {false, true}) {
                check(r2fix::run_automatic(instance, install_only, &automatic_failure) == 2 &&
                      automatic_failure == r2fix::AutomaticFailure::verification &&
                      contents(installed / "ubi.ini") == original,
                      "invalid GOG receipt stops before configuration and launch");
            }
            check(visibility.empty(), "existing installations never show first-install progress");
            check(r2fix::synchronize_rayman2_ubi_ini(installed,instance),
                  "first synchronization reports a config write");
            check(!r2fix::synchronize_rayman2_ubi_ini(installed,instance) &&
                  contents(installed / "ubi.ini").find("Language=French") != std::string::npos,
                  "identical configuration needs no second integrity pass");
            write(installed / "ubi.ini", original);
            check(r2fix::synchronize_rayman2_ubi_ini(installed,instance),
                  "subsequent config repair requests another integrity check");
        }

        const auto bytes = test_disc();
        {
            std::ofstream out(root / "Rayman2.iso", std::ios::binary);
            out.write(reinterpret_cast<const char*>(bytes.data()),
                      static_cast<std::streamsize>(bytes.size()));
            check(static_cast<bool>(out), "write sample ISO");
        }

        // The standard launcher ignores CD media; the original file must remain intact.
        check(r2fix::run_automatic(app, false, &automatic_failure) == 2 &&
              automatic_failure == r2fix::AutomaticFailure::missing_source &&
              fs::is_regular_file(root / "Rayman2.iso") &&
              fs::file_size(root / "Rayman2.iso") == bytes.size() &&
              !fs::exists(root / "game" / "rayman2.exe") &&
              !fs::exists(root / "state" / ".rayman2fix-cd-files.tsv"),
              "standard GOG-only policy must not install from an adjacent CD image");
        constexpr auto research = r2fix::InstallEditionPolicy::experimental_cd_and_gog;
        fs::copy_file(root / "Rayman2.iso", root / "second.iso");
        check(r2fix::run_automatic(app, false, &automatic_failure, research) == 2 &&
              automatic_failure == r2fix::AutomaticFailure::ambiguous_source,
              "multiple media sources get an explicit ambiguity classification");
        fs::remove(root / "second.iso");

        // A file named Rayman2.exe beside the launcher must be SHA256
        // allowlisted; arbitrary local EXEs may never replace CD content.
        write(root / "Rayman2.exe", "NOT_THE_APPROVED_DECRYPTED_EXECUTABLE");
        bool rejected_local_exe = false;
        try { (void)r2fix::run_automatic(app,false,nullptr,research); }
        catch(const std::exception&) { rejected_local_exe = true; }
        check(rejected_local_exe &&
              !fs::exists(root / "game" / "rayman2.exe") &&
              !fs::exists(root / "game.installing"),
              "invalid local executable rejected before publishing original CD files");
        fs::remove(root / "Rayman2.exe");
        check(r2fix::run_automatic(app, false, &automatic_failure, research) == 2,
              "CD assets install but nonfunctional game runtime must not launch");
        check(automatic_failure == r2fix::AutomaticFailure::none,
              "runtime preflight failure is not an installer failure");
        const auto game = root / "game";
        check(fs::exists(game / "rayman2.exe"), "auto mode installs game in rayman2");
#ifdef _WIN32
        check(r2fix::gameframe_glide_ready(game),
              "published ISO game contains the verified local GameFrame DLL");
#ifdef RAYMAN2FIX_BUNDLED_SDL3
        check(contents(game / "SDL3.dll") == sdl_bytes &&
              !fs::exists(root / "mods" / "SDL3.dll"),
              "atomic CD installation preserves the exact bundled SDL3");
        check(contents(root / "state" / ".rayman2fix-cd-files.tsv").find("SDL3.dll") == std::string::npos,
              "SDL3 must not be recorded as original CD content");
#endif
        check(!fs::exists(game/"glide2x.dll.bak"),
              "atomic CD installation leaves no renderer backup");
#endif
        check(!fs::exists(game / "DiscContent"), "no intermediate DiscContent layout");
        check(contents(game / "rayman2.exe") == "GAME", "retail exe copied unchanged");
        check(!fs::exists(game / "winmm.dll"),
              "fresh install never deploys a project WinMM proxy");
        check(contents(root / "mods" / "textures" / "logo.rgba") == "NEW-HD-LOGO" &&
              contents(root / "mods" / "textures" / "custom.rgba") == "USER-IMAGE",
              "external mod textures are unchanged by disc installation");
        check(contents(game / "fix.dll") == "BOOTSTRAP",
              "injected runtime is deployed beside the game executable");
        check(contents(game / "dll" / "snd_cpa_mmx.ini") == "AUDIO\n",
              "MMX sound settings copied from disc");
        check(contents(game / "dll" / "snd_cpa.ini") == "AUDIO\n",
              "snd_cpa.ini initialized from MMX variant");
        check(contents(game / "data" / "game.dat") == "DATA\n",
              "original game data copied in lowercase");
        check(contents(game / "fix.dll") == "BOOTSTRAP",
              "launcher runtime payload remains available");
        check(contents(root / "Rayman2Fix.ini") ==
              "[Debug]\nLog=1\n\n[Graphics]\nFPSLimit=60\n",
              "user ini retained across staging commit");
        auto ubi = contents(game / "ubi.ini");
        check(ubi.find("Language=French") != std::string::npos &&
              ubi.find("[Other]") != std::string::npos &&
              ubi.find("Keep=present") != std::string::npos,
              "CD ubi.ini custom/unknown values preserved");
        check(ubi.find("GLI_DllFile=GliVd1") != std::string::npos &&
              ubi.find("GLI_Dll=Glide2") != std::string::npos &&
              ubi.find("GLI_Mode=1 - 1024 x 768 x 16") != std::string::npos &&
              ubi.find("GLI_Dll=DirectX6") == std::string::npos,
              "Glide 2 selected by single Rayman2Fix.ini at 1024x768");
        check(contents(root / "state" / ".rayman2fix-cd-files.tsv").find("\tubi.ini") ==
                  std::string::npos,
              "managed ubi.ini must not be recorded as an immutable CD asset");
        check(fs::exists(root / "state" / ".rayman2fix-cd-files.tsv"),
              "local installation receipt created");
        check(!fs::exists(root / "docs" / ".rayman2fix-cd-files.tsv") &&
              !fs::exists(root / "docs" / ".rayman2fix-exe-patch.tsv"),
              "installation receipts must never be published under docs/");
        check(fs::is_directory(root / "docs"),
              "docs/ survives CD publication without being replaced");
        // All ten root-only exclusions are absent from a fresh installation
        // and its SHA256 receipt. Unrelated similarly named files survive.
        for (const auto* filename : {"00000001.tmp", "0000040c.016",
                                     "0000040c.256", "secdrv.sys",
                                     "rayman2.icd", "clcd32.dll",
                                     "clokspl.exe", "drvmgt.dll",
                                     "loader.ini", "dplayerx.dll"}) {
            check(!fs::exists(game / filename), "obsolete protection file not extracted");
            check(contents(root / "state" / ".rayman2fix-cd-files.tsv").find(filename) ==
                      std::string::npos,
                  "obsolete protection file omitted from receipt");
        }
        check(fs::exists(game / "dxplayerx.dll"),
              "unrelated DXPLAYERX root file must survive installation");
        check(contents(root / "state" / ".rayman2fix-cd-files.tsv").find(
                  "\tdxplayerx.dll") != std::string::npos,
              "unrelated DXPLAYERX remains in the SHA256 receipt");
        check(!fs::exists(root / "game.installing"),
              "staging directory removed after publishing");
        check(r2fix::verify_installation(app,research) == 0,
              "installed game resources verify from local receipt");
        // A pre-existing CD installation is not eligible for the public launch path.
        const auto original_cd_exe = contents(game / "rayman2.exe");
        const auto original_cd_receipt = contents(root / "state" / ".rayman2fix-cd-files.tsv");
        check(r2fix::verify_installation(app) == 2 &&
              r2fix::run_automatic(app, true, &automatic_failure) == 2 &&
              automatic_failure == r2fix::AutomaticFailure::verification &&
              contents(game / "rayman2.exe") == original_cd_exe &&
              contents(root / "state" / ".rayman2fix-cd-files.tsv") == original_cd_receipt,
              "public GOG-only policy refuses existing CD receipts without patching original assets");

        // User-created data after installation is not an immutable CD asset.
        const auto installed_profile=game/"test-player-profile";
        fs::create_directory(installed_profile);
        const std::string installed_save_bytes("SAVE\0DATA\x01\xff",11);
        write(installed_profile/"slot.test",installed_save_bytes);
        write(game/"user-note.txt","USER-NOTE");
        const auto installed_save_time=fs::last_write_time(installed_profile/"slot.test");
        const auto verify_personal_files=[&] {
            check(contents(installed_profile/"slot.test")==installed_save_bytes &&
                  fs::last_write_time(installed_profile/"slot.test")==installed_save_time &&
                  contents(game/"user-note.txt")=="USER-NOTE" &&
                  contents(root/"mods"/"textures"/"logo.rgba")=="NEW-HD-LOGO" &&
                  contents(root/"mods"/"textures"/"custom.rgba")=="USER-IMAGE",
                  "verification and update preserve unrelated personal files");
        };
        check(r2fix::verify_installation(app,research)==0,
              "user-created files do not invalidate installed assets");
        check(r2fix::run_automatic(app,true,&automatic_failure,research)==0 &&
              automatic_failure == r2fix::AutomaticFailure::none,
              "existing installation can be verified without launching or reporting failure");
        verify_personal_files();
        // A fresh install must not synthesize obsolete files or repair them.
        check(fs::is_regular_file(root / "state" / ".rayman2fix-cd-files.tsv"),
              "new receipt is independent of the game directory");
        // Treat the original CD-sourced ubi.ini as a mutable game config.
        // The immutable local receipt must never track mutable ubi.ini.
        write(root / "Rayman2Fix.ini",
              "[Debug]\nLog=1\n\n[Graphics]\nFPSLimit=60\n");
        check(r2fix::run_automatic(app,false,nullptr,research) == 2,
              "reconfigure graphics from one INI with no CD present");
        ubi = contents(game / "ubi.ini");
        check(ubi.find("GLI_Mode=1 - 1024 x 768 x 16") != std::string::npos &&
              ubi.find("GLI_Mode=1 - 1280 x 720 x 16") == std::string::npos,
              "game-facing config retains supported internal Glide 1024x768 regardless of monitor output");
        const auto selected = r2fix::desktop_resolution();
        check(selected.first >= 640u && selected.second >= 480u &&
              r2fix::configured_render_resolution(app.ini_path()) == selected,
              "output always follows desktop size, independent of the INI");
        check(ubi.find("Language=French") != std::string::npos &&
              ubi.find("Keep=present") != std::string::npos,
              "regenerated config retains other original CD options");
        check(contents(root / "state" / ".rayman2fix-cd-files.tsv").find("\tubi.ini") ==
                  std::string::npos,
              "legacy receipt no longer tracks the mutable ubi.ini");
        check(r2fix::verify_installation(app,research) == 0,
              "modified generated ubi.ini must not break immutable asset verification");

        fs::remove(game / "ubi.ini");
        check(r2fix::run_automatic(app,false,nullptr,research) == 2,
              "missing managed ubi.ini is automatically recreated");
        check(contents(game / "ubi.ini").find("GLI_Mode=1 - 1024 x 768 x 16") !=
                  std::string::npos,
              "missing ubi.ini rebuilt in safe internal Glide 4:3 mode");
        check(r2fix::verify_installation(app,research) == 0,
              "recreated game config passes CD asset verification");

        // Retired Resolution keys never control output or block startup.
        // Normalization strips them without changing the game-facing mode.
        const auto good_ubi=contents(game / "ubi.ini");
        write(root / "Rayman2Fix.ini",
              "[Debug]\nLog=1\n\n[Graphics]\nResolution=invalid\nFPSLimit=60\n");
        check(r2fix::run_automatic(app,false,nullptr,research)==2 &&
              contents(game / "ubi.ini")==good_ubi,
              "obsolete invalid Resolution is ignored without modifying Glide mode");
        r2fix::ensure_rayman2fix_ini_options(root / "Rayman2Fix.ini");
        check(contents(root / "Rayman2Fix.ini").find("Resolution=")==std::string::npos,
              "obsolete Resolution line removed from existing user INI");
        write(root / "Rayman2Fix.ini",
              "[Debug]\nLog=1\n\n[Graphics]\nFPSLimit=60\n");

        // Same-size corruption: size-only verification would have missed it.
        write(game / "data" / "game.dat", "OTHER");
        check(r2fix::verify_installation(app,research) == 2,
              "same-size changed game file must fail SHA256 verification");
        check(r2fix::run_automatic(app, false, &automatic_failure, research) == 2 &&
              automatic_failure == r2fix::AutomaticFailure::verification,
              "tampered installation reports a verification failure and is not repaired or launched silently");
        check(contents(game / "data" / "game.dat") == "OTHER",
              "existing modified file preserved");
        verify_personal_files();

        std::error_code ignored;
        fs::remove_all(root, ignored);
        std::cout << "Automatic CD installer workflow tests passed\n";
        return 0;
    } catch (const std::exception& err) {
        std::cerr << "Automatic installer test failed: " << err.what() << '\n';
        std::error_code ignored;
        fs::remove_all(root, ignored);
        return 1;
    }
}
