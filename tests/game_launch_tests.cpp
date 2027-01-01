#include "rayman2fix/game_launch.hpp"
#include "rayman2fix/game_config.hpp"
#include "rayman2fix/display.hpp"
#include "rayman2fix/presentation.hpp"

#include <array>
#include <cstdint>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#endif

namespace fs = std::filesystem;
static void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
static void write(const fs::path& target, const std::string& content) {
    std::ofstream out(target, std::ios::binary | std::ios::trunc);
    out << content;
    if (!out) throw std::runtime_error("cannot write test file");
}

int main(int argc, char** argv) {
    const auto launcher_root = fs::temp_directory_path() /
        ("r2fix process with spaces " +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const auto root=launcher_root/"game";
    fs::create_directories(root);
    try {
        {
            const auto file = launcher_root / "settings.ini";
            write(file, "\xef\xbb\xbf[Debug]\r\nLog=0\r\nLog=1\r\n"
                        "[graphics]\r\nAspectRatio=Auto\r\nVSYNC=0\r\n"
                        "[Graphics]\r\n AspectRatio = 4:3 \r\nFPSLimit=120\r\n"
                        "[Features]\r\nGamepadVibration=0\r\n");
            const r2fix::IniSettings first(file);
            write(file, "[Graphics]\nFPSLimit=60\n");
            check(first.get("Debug","Log")=="0" &&
                  r2fix::configured_aspect_ratio_is_4_3(first) &&
                  !r2fix::configured_vsync(first) && !r2fix::configured_gamepad_vibration(first) &&
                  r2fix::configured_fps_limit(first)==120,
                  "one consistent INI snapshot, BOM, repeated keys and case-insensitive options");
            check(r2fix::configured_fps_limit(file)==60 && r2fix::configured_vsync(file) &&
                  !r2fix::configured_aspect_ratio_is_4_3(file),
                  "a new snapshot must pick up edits and restore defaults");
        }
        // The single public option enables both skips by default.
        {
            const auto ini=launcher_root/"Rayman2Fix.ini";
            write(ini,"[Features]\nSkipCinematics=1\n");
            check(r2fix::configured_loading_image_filter(ini)=="Lanczos3","missing filter defaults to Lanczos3");
            check(r2fix::configured_loading_transition_duration(ini)==1500,
                  "missing loading duration defaults to 1500 ms");
            r2fix::ensure_rayman2fix_ini_options(ini);
            {
                std::ifstream in(ini);
                const std::string contents(std::istreambuf_iterator<char>{in},std::istreambuf_iterator<char>{});
                check(contents.find("LoadingImageFilter=Lanczos3")!=std::string::npos,"migration adds Lanczos3 by default");
                check(contents.find("LoadingTransitionDuration=1500")!=std::string::npos,
                      "migration adds default loading duration");
            }
            for(const char* mode:{"Original","Bicubic","Lanczos3"}) {
                write(ini,std::string("[Graphics]\nLoadingImageFilter=")+mode+"\n");
                r2fix::ensure_rayman2fix_ini_options(ini);
                check(r2fix::configured_loading_image_filter(ini)==mode,"preserve configured loading filter");
            }
            write(ini,"[Graphics]\nLoadingImageFilter=unknown\n");
            bool bad_filter=false;
            try{r2fix::ensure_rayman2fix_ini_options(ini);}catch(const std::runtime_error&){bad_filter=true;}
            check(bad_filter,"reject invalid loading filter");
            for(unsigned ms:{0u,1200u,4000u,10000u}) {
                write(ini,"[Features]\nLoadingTransitionDuration="+std::to_string(ms)+"\n");
                r2fix::ensure_rayman2fix_ini_options(ini);
                check(r2fix::configured_loading_transition_duration(ini)==ms,
                      "migration preserves user loading duration");
            }
            for(const char* bad:{"-1","10001","1.5","abc",""}) {
                write(ini,std::string("[Features]\nLoadingTransitionDuration=")+bad+"\n");
                bool threw=false;
                try{(void)r2fix::configured_loading_transition_duration(ini);}catch(const std::runtime_error&){threw=true;}
                check(threw,"reject malformed loading duration");
            }
        }
        {
            const auto ini=launcher_root/"Rayman2Fix.ini";
            write(ini,"[Features]\nSkipCinematics=1\n");
            check(r2fix::configured_vsync(ini),"missing VSync defaults to on");
            r2fix::ensure_rayman2fix_ini_options(ini);
            {
                std::ifstream in(ini);
                const std::string contents(std::istreambuf_iterator<char>{in},std::istreambuf_iterator<char>{});
                check(contents.find("VSync=1")!=std::string::npos,"migration adds VSync");
            }
            write(ini,"[Graphics]\nVSync=0\n");
            r2fix::ensure_rayman2fix_ini_options(ini);
            check(!r2fix::configured_vsync(ini),"migration preserves VSync opt-out");
            write(ini,"[Graphics]\nVSync=2\n");
            bool threw=false;
            try{r2fix::ensure_rayman2fix_ini_options(ini);}catch(const std::runtime_error&){threw=true;}
            check(threw,"reject invalid VSync");
        }
        // The manual [Debug] opt-out disables only Learn_10.
        const auto ini=launcher_root/"Rayman2Fix.ini";
        write(ini,"[Debug]\nLog=0\n[Features]\nSkipCinematics=1\n");
        check(r2fix::configured_skip_cinematics(ini),
              "public cinematic skip defaults to enabled");
        check(r2fix::configured_skip_learn10(ini),
              "Learn_10 skip defaults to enabled without debug override");
        r2fix::ensure_rayman2fix_ini_options(ini);
        {
            std::ifstream stream(ini);
            const std::string contents(std::istreambuf_iterator<char>{stream},
                                       std::istreambuf_iterator<char>{});
            check(contents.find("DisableLearn10Skip")==std::string::npos,
                  "generated INI must never include hidden Learn_10 opt-out");
        }
        // Regression: upgrade the exact legacy comments seen in a 2026 Wine INI.
        // Keep the public setting and never expose the hidden debug override.
        write(ini,"[Debug]\nLog=1\n"
                  "[Graphics]\nFPSLimit=60\nAspectRatio=Auto\n"
                  "[Features]\n"
                  "; 1 = allow Space/Enter/Esc to skip jail_20 only\n"
                  "; Learn_10 skip remains disabled (unsafe)\n"
                  "SkipCinematics=1\n"
                  "RemoveDialogueBackgrounds=1\n"
                  "RemoveCinematicBars=1\n"
                  "MusicInPauseMenu=1\n");
        r2fix::ensure_rayman2fix_ini_options(ini);
        {
            std::ifstream stream(ini);
            const std::string contents(std::istreambuf_iterator<char>{stream},
                                       std::istreambuf_iterator<char>{});
            check(contents.find("jail_20 and guarded F248 for learn_10")!=std::string::npos,
                  "legacy cinematic comment must describe both skips");
            check(contents.find("Learn_10 skip remains disabled")==std::string::npos,
                  "obsolete Learn_10-disabled comment must be retired");
            check(contents.find("DisableLearn10Skip")==std::string::npos,
                  "upgrade must keep debug override invisible");
        }
        write(ini,"[Debug]\nLog=0\nDisableLearn10Skip=1\n"
                  "[Features]\nSkipCinematics=1\n");
        r2fix::ensure_rayman2fix_ini_options(ini);
        check(r2fix::configured_skip_cinematics(ini),
              "debug opt-out preserves jail_20 skip");
        check(!r2fix::configured_skip_learn10(ini),
              "hidden debug option disables only Learn_10");
        write(ini,"[Debug]\nDisableLearn10Skip=0\n"
                  "[Features]\nSkipCinematics=1\n");
        check(r2fix::configured_skip_learn10(ini),
              "explicit zero restores Learn_10 skip");
        write(ini,"[Debug]\nDisableLearn10Skip=0\n"
                  "[Features]\nSkipCinematics=0\n");
        check(!r2fix::configured_skip_cinematics(ini),
              "public opt-out disables both cinematic skips");
        const auto preflight = r2fix::check_game_launch(root);
        check(!preflight.allowed, "empty installation must be refused");
        write(root / "rayman2.exe", "untrusted executable");
        write(root / "rayman2.exe.bak", "untrusted backup");
        fs::create_directories(launcher_root/"state");
        write(launcher_root / "state" / ".rayman2fix-exe-patch.tsv",
              "invalid patch marker");
        write(root / "ubi.ini", "[Rayman2]\nGLI_Dll=Glide2\n");
        check(!r2fix::check_game_launch(root).allowed,
              "tampered executable/marker must not be allowed to launch");
        r2fix::ensure_rayman2_dpi_manifest(root);
        check(fs::is_regular_file(root / "rayman2.exe.manifest"),
              "external PMv2 manifest created without modifying game executable");
        const auto manifest_copy = [&]() {
            std::ifstream in(root / "rayman2.exe.manifest", std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(in), {});
        };
        check(manifest_copy().find("PerMonitorV2,PerMonitor") != std::string::npos,
              "manifest requests per-monitor DPI awareness");
        const auto first_manifest = manifest_copy();
        r2fix::ensure_rayman2_dpi_manifest(root);
        check(manifest_copy() == first_manifest, "manifest generation idempotent");

#ifdef _WIN32
        const auto child = fs::absolute(fs::path(argv[0])).parent_path() /
                           "test_child_process.exe";
        check(fs::exists(child), "test child executable not built");
        const auto result = r2fix::run_child_process(child, root);
        check(result.started && result.error_code == 0 &&
              result.exit_code == 17,
              "child process launched and nonzero exit status captured");
        check(fs::exists(root / "child-working-directory.txt"),
              "child inherited explicit game working directory");

        {
            std::wifstream probe(root/"child-dll-search-path.txt");
            check(static_cast<bool>(probe),"child PATH probe missing");
            std::wstring actual;
            std::getline(probe,actual);
            const DWORD bytes=GetEnvironmentVariableW(L"PATH",nullptr,0);
            std::wstring expected(bytes,L'\0');
            if(bytes) {
                const DWORD n=GetEnvironmentVariableW(L"PATH",expected.data(),bytes);
                check(n<bytes,"PATH capture before comparing child environment");
                expected.resize(n);
            }
            check(actual==expected,
                  "game child must inherit PATH unchanged; game-local Glide needs no override");
        }
        r2fix::configure_launcher_dpi_awareness();
        r2fix::ChildDisplayOptions options;
        options.borderless = true;
        options.monitor = r2fix::primary_display_metrics();
        options.output_width = options.monitor.width;
        options.output_height = options.monitor.height;
        // The fixture is deliberately not an approved Rayman 2 build.
        // Injection must load the local DLL but safely refuse to hook it.
        const auto local_runtime = fs::absolute(fs::path(argv[0])).parent_path() /
                                   "fix.dll";
        check(fs::exists(local_runtime), "native Hor+ runtime built beside tests");
        fs::copy_file(local_runtime, root / "fix.dll");
        options.enable_fov = true;
        options.fps_limit = 75;
        options.vsync = false;
        check(SetEnvironmentVariableW(L"RAYMAN2FIX_VSYNC",L"1")!=0,"set parent VSync for restoration check");
        options.log_enabled = false;
        check(SetEnvironmentVariableW(L"RAYMAN2FIX_FPS_LIMIT", L"99") != 0,
              "set existing parent FPS setting for restoration check");
        const DWORD orig_path_bytes=GetEnvironmentVariableW(L"PATH",nullptr,0);
        std::wstring orig_path(orig_path_bytes,L'\0');
        if(orig_path_bytes){
            const DWORD n=GetEnvironmentVariableW(L"PATH",orig_path.data(),orig_path_bytes);
            check(n<orig_path_bytes,"parent PATH capture valid");
            orig_path.resize(n);
        }
        unsigned live_presentation_reports=0;
        const auto fullscreen = r2fix::run_child_process(
            child, root, options,
            [&](const r2fix::PresentationResult& observed) {
                check(observed.window_found,
                      "live presentation callback only sees selected HWND");
                ++live_presentation_reports;
            });
        check(live_presentation_reports>0,
              "presentation diagnostic arrives while child process is running");
        const DWORD after_path_bytes=GetEnvironmentVariableW(L"PATH",nullptr,0);
        std::wstring after_path(after_path_bytes,L'\0');
        if(after_path_bytes){
            const DWORD n=GetEnvironmentVariableW(L"PATH",after_path.data(),after_path_bytes);
            check(n<after_path_bytes,"parent PATH restored value valid");
            after_path.resize(n);
        }
        check(orig_path==after_path,
              "launcher must restore PATH after game starts");
        wchar_t parent_fps[16]{};
        GetEnvironmentVariableW(L"RAYMAN2FIX_FPS_LIMIT", parent_fps, 16);
        check(std::wstring(parent_fps) == L"99",
              "launcher restores parent FPS variable after game creation");
        SetEnvironmentVariableW(L"RAYMAN2FIX_FPS_LIMIT", nullptr);
        wchar_t parent_vsync[16]{};
        GetEnvironmentVariableW(L"RAYMAN2FIX_VSYNC",parent_vsync,16);
        check(std::wstring(parent_vsync)==L"1","restore parent VSync");
        SetEnvironmentVariableW(L"RAYMAN2FIX_VSYNC",nullptr);
        check(fullscreen.started && fullscreen.error_code == 0 &&
              fullscreen.exit_code == 17,
              "borderless-window child launched and returned expected exit code");
        check(fullscreen.presentation.window_found &&
              fullscreen.presentation.borderless_applied &&
              fullscreen.presentation.changes > 0,
              "window supervisor found and applied borderless fullscreen");
        // Camera dispatch now supports the targeted intro skip even in 4:3.
        // An untrusted executable MUST be refused at ALL resolutions:
        // neither the camera nor the intro/2D hooks may be installed.
        if (!(fullscreen.fov_hook.attempted &&
              fullscreen.fov_hook.dll_loaded &&
              !fullscreen.fov_hook.active &&
              fullscreen.fov_hook.init_status == 3ul)) {
            std::cerr << "FOV test diagnostics: attempted=" << fullscreen.fov_hook.attempted
                      << " loaded=" << fullscreen.fov_hook.dll_loaded
                      << " active=" << fullscreen.fov_hook.active
                      << " init_status=" << fullscreen.fov_hook.init_status
                      << " win32_error=" << fullscreen.fov_hook.win32_error
                      << "\\n";
            throw std::runtime_error(
                "remote runtime must refuse unknown executable at every aspect ratio");
        }

        std::wifstream window(root / "child-window.txt");
        std::wstring inherited_size;
        unsigned long long style = 0;
        int left = 0, top = 0, width = 0, height = 0;
        std::wstring inherited_fps;
        window >> inherited_size >> style >> left >> top >> width >> height
               >> inherited_fps;
        std::wstring inherited_vsync;
        window >> inherited_vsync;
        check(inherited_vsync==L"0","child receives explicit VSync opt-out");
        check(static_cast<bool>(window), "child reported window and env values");
        check(inherited_fps == L"75",
              "child inherits configured FPSLimit, not parent's prior value");
        const auto requested_size =
            std::to_wstring(options.output_width) + L"x" +
            std::to_wstring(options.output_height);
        check(inherited_size == requested_size,
              "game child inherited exact physical GameFrame GLIDE_SIZE");
        check((style & 0x80000000ull) != 0 &&
              (style & 0x00c00000ull) == 0,
              "test child window is WS_POPUP without title bar");
        check(left == options.monitor.left && top == options.monitor.top &&
              width == static_cast<int>(options.monitor.width) &&
              height == static_cast<int>(options.monitor.height),
              "test child window covers physical primary monitor exactly");
        window.close(); // Release Windows sharing lock before temp tree cleanup.

        // Exercise EXE-icon assignment with a temporary 16x16 ICO file
        // generated by this test, NOT a shipped resource or game asset.
        // The installed product still supplies only rayman2.exe's path.
        // Do not rely on shell32.dll: current Windows CI images may
        // ship no extractible grouped icons in their system DLLs.
        {
            const fs::path source=root/"test-game-window-icon.ico";
            {
                // ICONDIR + ICONDIRENTRY: one 16x16 32-bit BMP-based icon.
                constexpr unsigned char header[22]={
                    0,0, 1,0, 1,0, 16,16,0,0, 1,0,32,0,
                    0x68,0x04,0,0, 22,0,0,0
                };
                // BITMAPINFOHEADER: biHeight is doubled for XOR+AND.
                constexpr unsigned char bitmap[40]={
                    40,0,0,0, 16,0,0,0, 32,0,0,0, 1,0,32,0,
                    0,0,0,0, 0,0,0,0, 0,0,0,0,
                    0,0,0,0, 0,0,0,0, 0,0,0,0
                };
                std::ofstream icon(source,std::ios::binary|std::ios::trunc);
                icon.write(reinterpret_cast<const char*>(header),sizeof(header));
                icon.write(reinterpret_cast<const char*>(bitmap),sizeof(bitmap));
                constexpr char bgra[4]={0,96,static_cast<char>(204),
                                         static_cast<char>(255)};
                for(unsigned i=0;i<16u*16u;++i)icon.write(bgra,4);
                const std::array<char,64> and_mask{};
                icon.write(and_mask.data(),and_mask.size());
                icon.close();
                check(static_cast<bool>(icon),"synthetic icon fixture created");
            }
            check(fs::file_size(source)==1150u,
                  "synthetic ICO file has exact 1150-byte layout");
            WNDCLASSW klass{};
            klass.lpfnWndProc = DefWindowProcW;
            klass.hInstance = GetModuleHandleW(nullptr);
            klass.lpszClassName = L"Rayman2FixIconWindowTest";
            check(RegisterClassW(&klass) != 0,
                  "synthetic icon test window class registered");
            HWND hwnd = CreateWindowExW(0, klass.lpszClassName,
                L"Rayman2Fix icon fixture", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                30, 30, 640, 480, nullptr, nullptr, klass.hInstance, nullptr);
            check(hwnd != nullptr, "synthetic icon test window created");
            {
                r2fix::WindowPresentation presentation(
                    GetCurrentProcessId(), r2fix::primary_display_metrics(),
                    source.wstring());
                presentation.update();
                const auto observed = presentation.result();
                if (!(observed.window_found && observed.game_icon_available &&
                      observed.game_icon_applied && observed.game_icon_updates == 1)) {
                    std::cerr << "Icon fixture diagnostics: found=" << observed.window_found
                              << " available=" << observed.game_icon_available
                              << " applied=" << observed.game_icon_applied
                              << " updates=" << observed.game_icon_updates
                              << " source=" << observed.game_icon_source
                              << " icon_error=" << observed.game_icon_error
                              << " last_error=" << observed.last_error << "\\n";
                    throw std::runtime_error(
                        "executable resource icons applied to actual HWND");
                }
                check(SendMessageW(hwnd, WM_GETICON, ICON_BIG, 0) != 0 &&
                      SendMessageW(hwnd, WM_GETICON, ICON_SMALL, 0) != 0,
                      "window's large and small icons visibly assigned by WM_SETICON");
                presentation.update();
                check(presentation.result().game_icon_updates == 1 &&
                      presentation.result().game_icon_readback,
                      "icon handles assigned once and Win32 WM_GETICON retained both");
                // Destroy before presentation's HICON destructor: the
                // launcher normally waits for game process termination.
                DestroyWindow(hwnd);
            }
            UnregisterClassW(klass.lpszClassName, klass.hInstance);

            // Verify the DIRECT PE-resource decoder, not just the shell32
            // path for a standalone .ico. Construct a harmless EXE with
            // RT_GROUP_ICON and RT_ICON directly in the test directory.
            const fs::path resource_exe=root/"test-native-icon-resource.exe";
            fs::copy_file(child,resource_exe);
            std::array<BYTE,1128> image_bits{};
            {
                std::ifstream icon(source,std::ios::binary);
                icon.seekg(22);
                icon.read(reinterpret_cast<char*>(image_bits.data()),
                          static_cast<std::streamsize>(image_bits.size()));
                check(static_cast<bool>(icon),
                      "synthetic icon BMP resource readable");
            }
            constexpr std::array<BYTE,20> icon_group={
                0,0, 1,0, 1,0, 16,16,0,0, 1,0,32,0,
                0x68,0x04,0,0, 42,0
            };
            const HANDLE edit=BeginUpdateResourceW(
                resource_exe.c_str(),FALSE);
            check(edit!=nullptr,"test PE resource updater opened");
            const WORD language=MAKELANGID(LANG_NEUTRAL,SUBLANG_NEUTRAL);
            check(UpdateResourceW(edit,MAKEINTRESOURCEW(3),MAKEINTRESOURCEW(42),
                        language,image_bits.data(),
                        static_cast<DWORD>(image_bits.size()))!=0,
                  "synthetic RT_ICON image inserted in test EXE");
            check(UpdateResourceW(edit,MAKEINTRESOURCEW(14),MAKEINTRESOURCEW(7),
                        language,const_cast<BYTE*>(icon_group.data()),
                        static_cast<DWORD>(icon_group.size()))!=0,
                  "synthetic RT_GROUP_ICON directory inserted in test EXE");
            check(EndUpdateResourceW(edit,FALSE)!=0,
                  "test EXE icon resources committed");
            check(ExtractIconExW(resource_exe.c_str(),-1,
                                 nullptr,nullptr,0)>=1,
                  "test PE contains at least one native icon group");

            // Production targets a DIFFERENT process. Confirm its WM_SETICON
            // and WM_GETICON round-trip, not just an in-process DefWindowProc.
            STARTUPINFOW icon_start{};
            icon_start.cb=sizeof(icon_start);
            PROCESS_INFORMATION icon_child{};
            const auto executable=child.wstring();
            const auto workdir=root.wstring();
            std::wstring command=L"\""+executable+L"\"";
            check(CreateProcessW(executable.c_str(),command.data(),
                nullptr,nullptr,FALSE,0,nullptr,workdir.c_str(),
                &icon_start,&icon_child)!=0,
                "cross-process icon fixture child launched");
            r2fix::WindowPresentation remote(
                icon_child.dwProcessId,r2fix::primary_display_metrics(),
                resource_exe.wstring());
            const DWORD started=GetTickCount();
            r2fix::PresentationResult remote_result{};
            do {
                remote.update();
                remote_result=remote.result();
                if(remote_result.game_icon_applied)break;
                Sleep(40);
            } while(DWORD(GetTickCount()-started)<2000u);
            WaitForSingleObject(icon_child.hProcess,4500);
            CloseHandle(icon_child.hThread);
            CloseHandle(icon_child.hProcess);
            if(!(remote_result.game_icon_available &&
                 remote_result.game_icon_applied &&
                 remote_result.game_icon_readback &&
                 remote_result.game_icon_method=="PE RT_GROUP_ICON")) {
                std::cerr << "Cross-process icon diagnostics: found="
                          << remote_result.window_found
                          << " available=" << remote_result.game_icon_available
                          << " applied=" << remote_result.game_icon_applied
                          << " readback=" << remote_result.game_icon_readback
                          << " class=" << remote_result.game_window_class
                          << " method=" << remote_result.game_icon_method
                          << " error=" << remote_result.game_icon_error << "\\n";
                throw std::runtime_error(
                    "cross-process WM_SETICON did not round-trip");
            }

            // Now exercise the NEW fix: the resource-owning game process
            // sets its OWN window icon, instead of receiving a foreign
            // HICON in a WM_SETICON sent from the launcher.
            check(SetEnvironmentVariableW(
                L"RAYMAN2FIX_TEST_SELF_ICON",L"1")!=0,
                "synthetic child icon opt-in set");
            PROCESS_INFORMATION self_child{};
            STARTUPINFOW self_start{};
            self_start.cb=sizeof(self_start);
            const auto self_path=resource_exe.wstring();
            std::wstring self_cmd=L"\"" + self_path + L"\"";
            const BOOL self_created=CreateProcessW(
                self_path.c_str(),self_cmd.data(),nullptr,nullptr,FALSE,0,
                nullptr,workdir.c_str(),&self_start,&self_child);
            SetEnvironmentVariableW(L"RAYMAN2FIX_TEST_SELF_ICON",nullptr);
            check(self_created!=0,
                "synthetic executable with icon starts normally");
            const DWORD self_wait=WaitForSingleObject(
                self_child.hProcess,6000);
            DWORD self_exit=0;
            const BOOL self_exit_known=GetExitCodeProcess(
                self_child.hProcess,&self_exit);
            CloseHandle(self_child.hThread);
            CloseHandle(self_child.hProcess);
            check(self_wait==WAIT_OBJECT_0 && self_exit_known &&
                  self_exit==17,
                "self-owned icon child terminates without graphics crash");
            std::ifstream self_report(root/"child-owned-window-icon.txt");
            int win_big=0,win_small=0,class_big=0,class_small=0;
            self_report>>win_big>>win_small>>class_big>>class_small;
            check(static_cast<bool>(self_report) &&
                  win_big && win_small && class_big && class_small,
                  "same-process icon install yields WM_GETICON and "
                  "window class icons from its own PE resources");
        }

        const auto nonexistent = root / "does-not-exist.exe";
        const auto failure = r2fix::run_child_process(nonexistent, root);
        check(!failure.started && failure.error_code != 0,
              "missing executable must fail with an OS error");
#else
        (void)argc;
        (void)argv;
        const auto failure = r2fix::run_child_process(root / "missing.exe", root);
        check(!failure.started, "non-Windows tests do not spawn Windows EXEs");
#endif
        fs::remove_all(launcher_root);
        std::cout << "Launch preflight / process tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::error_code ignored;
        fs::remove_all(launcher_root, ignored);
        std::cerr << "Launch tests failed: " << e.what() << '\n';
        return 1;
    }
}
