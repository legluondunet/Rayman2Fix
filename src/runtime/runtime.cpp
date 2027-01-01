// Clean-room Rayman2Fix x86 runtime. Only the single approved retail
// executable build is eligible for a Hor+ camera hook. The launcher checks
// both full-file SHA256 hashes first. This runtime independently checks the
// loaded PE timestamp, image layout and exact original hook bytes.
// Do not perform any patching under the Windows loader lock.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <intrin.h>
#include "rayman2fix/fov_math.hpp"
#include "dreamcast_butterflies.hpp"
#include "rayman2fix/runtime_options.hpp"
#include "rayman2fix/options_parser_policy.hpp"
#include "rayman2fix/sha256.hpp"
#include "rayman2fix/hud_math.hpp"
#include "rayman2fix/black_frame_filter.hpp"
#include "rayman2fix/cinematic_black_polygon.hpp"
#include "rayman2fix/cinematic_viewport_fill.hpp"
#include "rayman2fix/screen_camera.hpp"
#include "rayman2fix/superimposed_math.hpp"
#include "rayman2fix/intro_skip.hpp"
#include "rayman2fix/story_lookup.hpp"
#include "rayman2fix/scene_intro.hpp"
#include "rayman2fix/scene_script_probe.hpp"
#include "rayman2fix/intro_gate_timeline.hpp"
#include "rayman2fix/intro_integer_reader.hpp"
#include "rayman2fix/intro_landing_policy.hpp"
#if RAYMAN2FIX_LEARN10_F248_FEATURE
#include "rayman2fix/learn10_f248_result_scope.hpp"
#endif
#include "rayman2fix/game_window_icon.hpp"
#include "rayman2fix/render_poll_gate.hpp"
#include "rayman2fix/direct_level_policy.hpp"
#ifdef RAYMAN2FIX_BUNDLED_SDL3
#include "rayman2fix/sdl_gamepads.hpp"
#include "rayman2fix/murfy_prompt_device.hpp"
#include "rayman2fix/murfy_glyph_probe.hpp"
#include "rayman2fix/rumble_damage_policy.hpp"
#include "rayman2fix/rumble_mode_policy.hpp"
#include "rayman2fix/rumble_helicopter_probe.hpp"
#include "rayman2fix/dc_rumble_private_script.hpp"
#include "rayman2fix/flight_trace_policy.hpp"
#include "rayman2fix/dc_rumble_delivery.hpp"
#include "rayman2fix/trampoline_trace_policy.hpp"
#include "rayman2fix/boundary_death_policy.hpp"
#include "rayman2fix/plank_trace_policy.hpp"
#include "rayman2fix/net_trace_policy.hpp"
#include "rayman2fix/pontoon_trace_policy.hpp"
#include "rayman2fix/remaining_contact_trace_policy.hpp"
#include "rayman2fix/targeted_pad_trace.hpp"
#include "rayman2fix/controller_info_renderer.hpp"
#include "rayman2fix/native_ipt_probe.hpp"
#include "rayman2fix/gamepad_menu_bridge.hpp"
#include "rayman2fix/pause_video_observer.hpp"
#endif
#if defined(RAYMAN2FIX_GRAPHICS_MENU_TRACE) && RAYMAN2FIX_GRAPHICS_MENU_TRACE
#include "rayman2fix/graphics_menu_trace.hpp"
#include "rayman2fix/graphics_menu_controller_trace.hpp"
#include "rayman2fix/graphics_menu_controller_vars.hpp"
#include "rayman2fix/graphics_menu_start_policy.hpp"
#if defined(RAYMAN2FIX_GRAPHICS_INFO_PROTO) && RAYMAN2FIX_GRAPHICS_INFO_PROTO
#include "rayman2fix/native_graphics_info_proto.hpp"
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE
#include "rayman2fix/standalone_video_page.hpp"
#include "rayman2fix/pause_video_text_filter_policy.hpp"
#include "rayman2fix/post_pause_ui_bar_probe_policy.hpp"
#include "rayman2fix/pause_video_companion_layout_policy.hpp"
#endif
#include "rayman2fix/graphics_menu_glyph_layout.hpp"
#include "rayman2fix/native_graphics_info_color.hpp"
#endif
#endif
#include <mutex>
#if RAYMAN2FIX_ESC_MUSIC_PROTO || RAYMAN2FIX_ESC_MUSIC_FEATURE
#include "rayman2fix/esc_music_wine_prototype.hpp"
#include "rayman2fix/esc_source_alias.hpp"
#include "rayman2fix/esc_early_theme.hpp"
#endif
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <climits>
#include <cstdio>
#include <unordered_set>
#include <string>
#include <vector>

#if !defined(_M_IX86)
#error Rayman2Fix camera runtime requires Windows x86
#endif

#ifndef RAYMAN2FIX_ESC_MUSIC_PROTO
#define RAYMAN2FIX_ESC_MUSIC_PROTO 0
#endif
#if RAYMAN2FIX_ESC_MUSIC_PROTO && !RAYMAN2FIX_AUDIO_TRACE
#error ESC music experimental runtime requires the separate audio trace build
#endif
#ifndef RAYMAN2FIX_RESEARCH_PROBES
#define RAYMAN2FIX_RESEARCH_PROBES 0
#endif
#ifndef RAYMAN2FIX_LEARN10_F248_FEATURE
#define RAYMAN2FIX_LEARN10_F248_FEATURE 0
#endif
#ifndef RAYMAN2FIX_AUDIO_TRACE
#define RAYMAN2FIX_AUDIO_TRACE 0
#endif
#ifndef RAYMAN2FIX_ESC_MUSIC_FEATURE
#define RAYMAN2FIX_ESC_MUSIC_FEATURE 0
#endif
#if RAYMAN2FIX_ESC_MUSIC_PROTO || RAYMAN2FIX_ESC_MUSIC_FEATURE
#define RAYMAN2FIX_ESC_MUSIC_ACTIVE 1
#else
#define RAYMAN2FIX_ESC_MUSIC_ACTIVE 0
#endif
#if RAYMAN2FIX_AUDIO_TRACE || RAYMAN2FIX_ESC_MUSIC_ACTIVE
#define RAYMAN2FIX_AUDIO_HOOKS 1
#else
#define RAYMAN2FIX_AUDIO_HOOKS 0
#endif
#if RAYMAN2FIX_AUDIO_TRACE != 0 && RAYMAN2FIX_AUDIO_TRACE != 1
#error RAYMAN2FIX_AUDIO_TRACE must be 0 or 1
#endif
#if RAYMAN2FIX_RESEARCH_PROBES != 0 && RAYMAN2FIX_RESEARCH_PROBES != 1
#error RAYMAN2FIX_RESEARCH_PROBES must be 0 or 1
#endif

namespace {
constexpr bool kResearchProbes=RAYMAN2FIX_RESEARCH_PROBES != 0;
constexpr DWORD kOriginalTimestamp = 0x3807B68B;
// Verified by the owner's CD runtime byte fingerprint (12 November 2026):
// 0x4710C0 starts with two complete x86 instructions (3+4 bytes);
// its jump table checks (procedureId-0x199) <= 4 (409..413).
// This optional hook only COUNTS native script procedure calls.
constexpr uintptr_t kSuperimposedProcRva=0x710C0;
constexpr BYTE kSuperimposedProcExpected[7]={
    0x83,0xEC,0x28,0x8D,0x44,0x24,0x30
};
using SuperimposedProc = void* (__cdecl*)(void*,void*);
SuperimposedProc g_original_superimposed_proc=nullptr;
std::atomic<unsigned> g_superimposed_proc_calls[6]{};
std::atomic<unsigned> g_superimposed_proc_after_frame[6]{};
std::atomic<unsigned> g_superimposed_proc_samples[6]{};

// Exact image-base-0x400000 retail CD instructions verified directly
// against the original executable SHA-256 7927a106...d5e3.
// All four native screen-position caller sites pass 0x5004D4;
// the source-to-3D conversion must be corrected at its common entry.
constexpr uintptr_t kNativeScreenToVertexRva=0x22940; // VA 0x422940
constexpr uintptr_t kNativeUiViewportRva=0x1004D4;   // VA 0x5004D4
constexpr BYTE kNativeScreenToVertexExpected[6]={
    0x81,0xEC,0xD4,0x00,0x00,0x00
};
using NativeScreenToVertex=void (__cdecl*)(
    void*,void*,float,float,float);
NativeScreenToVertex g_original_screen_to_vertex=nullptr;
std::atomic<bool> g_overlay_source_patch_enabled{false};
std::atomic<unsigned> g_overlay_source_corrected_calls{0};
// Runtime evidence for the source-stage fix. Installation success alone
// does not tell us whether game text/actors reach this entry point.
std::atomic<unsigned> g_overlay_source_entry_calls{0};
std::atomic<unsigned> g_overlay_source_ui_calls{0};
std::atomic<unsigned> g_overlay_source_after_frame{0};
std::atomic<unsigned> g_overlay_source_after_glyph{0};
std::atomic<unsigned> g_overlay_source_samples_before{0};
std::atomic<unsigned> g_overlay_source_samples_after{0};
// Four verified approved-CD call RETURN RVAs to 0x422940, plus other.
// This classifies source conversion origins without inspecting text,
// game actors or level-specific data.
std::atomic<unsigned> g_overlay_source_routes[5]{};
std::atomic<unsigned> g_overlay_source_routes_after_frame[5]{};
const void* g_approved_overlay_viewport=nullptr;
// The original PE stores coefficients at VA 0x49CC58 / 0x49CCA4
// (1/640) and 0x49CCA8 (1/480). Redirect FOUR verified
// FMUL operands to DLL-owned values; never overwrite shared constants.
// Two actor-matrix FST/FSTP sites also require separate horizontal and
// vertical extents: widening text alone did NOT correct the Ubisoft logo.

// TextSuperImposed's x extent uses WIDTH/640, and the z extent uses
// HEIGHT/480 (native 0x475BC6..0x475BF7): squeeze WIDTH only.
// Squeezing HEIGHT also made the cinematic text 25% too short in 16:9.
float g_superimposed_actor_extent_coefficient=1.0f/640.0f;
float g_superimposed_actor_vertical_restoration=1.0f;
float g_superimposed_text_x_coefficient=1.0f/640.0f;
float g_superimposed_text_z_coefficient=1.0f/480.0f;
constexpr uintptr_t kCameraRva = 0x22AB0; // verified VA=0x422AB0 for image base 0x400000
// Shared screen-world UI camera pointer owned by the original engine.
// Constructed by 0x4052C0 with FOV (1.5,0.75), displayed through
// secondary 4:3 viewport 0x5004D4. It persists across game levels.
constexpr uintptr_t kScreenCameraSlotRva=0x10054C; // VA 0x50054C
// Original game's native scene names and deferred level-change API.
// These addresses apply ONLY to the single hash-verified retail executable.
constexpr uintptr_t kLevelNameRva = 0x100381; // VA 0x500381, char[30]
constexpr uintptr_t kRequestLevelRva = 0x54D0; // VA 0x4054D0
// Original ACP GAM_tdstEngineStructure: engine mode precedes the current
// level name at 0x500381, followed by the 30-byte next-level name.
// ModePlaying=9. Use ONLY with the existing hash-approved retail executable.
constexpr uintptr_t kIntroEngineModeRva = kLevelNameRva - 1u; // VA 0x500380
constexpr uintptr_t kIntroNextLevelRva = kLevelNameRva + 30u; // VA 0x50039F
constexpr std::uint8_t kIntroEnginePlaying = 9u;
constexpr char kAfterIntroLevel[] = "learn_10";
// GOG/retail Rayman 2 engine: Fix actor 6 owns the progress-bit array
// (designer variable 42). Read dynamically; do NOT assume heap pointers.
constexpr uintptr_t kFixActorListRva = 0x0B7300; // VA 0x4B7300: count, then direct actor pointers
constexpr unsigned kLearnHandoverBit = 1091;
constexpr unsigned kNoMoviesCheatBit = 1188; // Rayman 2's NOMOVIES flag
// Read-only diagnostics for natural Learn_10 handover.
constexpr uintptr_t kRaymanSuperObjectRva = 0x100578; // VA 0x500578
constexpr uintptr_t kFixCameraActorRva = 0x0B7308; // VA 0x4B7308
constexpr DWORD kNaturalHandoverFollowupMillis = 1000;
// Checkpoints are elapsed wall time, not cutscene progress: the native
// handover has been observed at both 25s and 40s. Skipped deadlines are
// discarded, never replayed in a burst. Never force a scene exit.
constexpr DWORD kNaturalTraceTimes[] = {
    250, 1000, 2500, 5000, 10000, 20000,
    21000, 22000, 23000, 24000, 24500, 25000, 25500,
    27000, 35000, 50000
};
constexpr std::size_t kHookLength = 7;
constexpr BYTE kExpected[kHookLength] = {0x83, 0xEC, 0x0C, 0x8B, 0x4C, 0x24, 0x14};
// Rayman 2's GLI_tdstCamera (owner's approved Win32 executable).
// 3 longs + POS_tdstCompletePosition (88 bytes) => alphaX at 100, alphaY at 104.
constexpr std::size_t kAlphaXOffset = 100;
constexpr std::size_t kAlphaYOffset = 104;
using CameraAdjust = void (__cdecl*)(void*, void*, void*);
CameraAdjust g_original = nullptr;
std::uintptr_t g_screen_camera_slot = 0;
std::atomic<bool> g_native_ui_camera_seen{false};
std::atomic<bool> g_world_camera_seen{false};
std::atomic<bool> g_ui_viewport_adjusted{false};
std::atomic<bool> g_ui_viewport_rejected{false};
using RequestLevel = void (__cdecl*)(const char*, unsigned char);
std::atomic<RequestLevel> g_request_intro_level{nullptr};
const char* g_current_level = nullptr;
r2fix::IntroSkipGuard g_intro_guard;
r2fix::ReplayOwnerWait g_replay_owner_wait;
r2fix::ReplayIntroRoute g_replay_intro_route;
bool g_intro_level_logged = false;
// Diagnostic-only timestamp of render sources. These do not authorize
// audio compensation, skip inputs, or changes in foreground policy.
std::atomic<DWORD> g_last_camera_tick{0};
std::atomic<DWORD> g_last_native_2d_tick{0};
// All three callbacks are native game GLI paths. Only the trusted camera
// identifies the game's main/render thread; fallback callbacks from any
// other thread must NEVER change a native level or authorize music.
std::atomic<DWORD> g_game_camera_thread_id{0};
std::atomic_flag g_render_poll_busy = ATOMIC_FLAG_INIT;
r2fix::RenderPollGate g_render_poll_gate;
std::atomic<unsigned> g_render_poll_fallback_reported{0};
std::atomic<bool> g_render_poll_foreign_thread_reported{false};
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
// Diagnostic is printed only AFTER the original frame flip and any
// authorized native audio compensation. No log I/O inside the audio
// callback or ahead of the critical early-menu resume path.
std::atomic<DWORD> g_last_esc_flip_reported_pending_at{0};
#endif
// Source-callback telemetry only, transferred to the ordinary render-thread
// report. No disk I/O, native audio queries or allocation in Resume wrapper.
std::atomic<DWORD> g_esc_resume_camera_age{0xffffffffu};
std::atomic<DWORD> g_esc_resume_native2d_age{0xffffffffu};
std::atomic<bool> g_esc_resume_cadence_ready{false};
bool g_learn_logged = false;
bool g_learn_intro_seen = false;
bool g_learn_handover = false;
DWORD g_learn_handover_start = 0;
DWORD g_learn_intro_start = 0;
unsigned g_learn_trace_index = 0;
bool g_learn_first_valid_seen = false;
bool g_learn_script_probe_done = false;
bool g_learn_nomovies_conditions_logged = false;
// Cached *read-only* pointers are sampled only during Learn_10 and
// validated with ReadProcessMemory before every use.
std::uintptr_t g_observed_director_intelligence = 0;
std::uintptr_t g_observed_director_behaviours = 0;
#if RAYMAN2FIX_LEARN10_F248_FEATURE
std::uintptr_t g_observed_director_superobject = 0;
#endif
int g_observed_director_index = -1;
bool g_have_ray_state = false;
std::uint32_t g_last_ray_custom = 0;
std::uint8_t g_last_ray_flags = 0;
unsigned g_learn_change_snapshots = 0;
constexpr unsigned kMaxLearnChangeSnapshots = 8;
// Cached read-only byte locations from the *verified* director's integer
// variables. A failed ReadProcessMemory simply stops sampling.
struct ObservedDirectorByte {
    std::uintptr_t location = 0;
    unsigned type = 0;
    unsigned previous = 0;
};
ObservedDirectorByte g_director_var50{};
ObservedDirectorByte g_director_var110{};
ObservedDirectorByte g_director_var83{};
ObservedDirectorByte g_director_var14{};
ObservedDirectorByte g_director_var16{};
ObservedDirectorByte g_director_var95{};
ObservedDirectorByte g_director_var96{};
r2fix::IntroGateTimeline<48> g_director_gate_history{};
bool g_director_gate_history_reported = false;
#if RAYMAN2FIX_LEARN10_F248_FEATURE
// Explicitly separate experimental F248 return-value interception. The ONLY
// shared native change is one atomic function-table slot; no story/script data
// is modified. All script-scoped data is published before armed=true.
using F248Function = void* (__cdecl*)(void*,void*,void*);
std::atomic<F248Function> g_f248_original{nullptr};
std::atomic<bool> g_f248_slot_installed{false};
std::atomic<bool> g_f248_enabled{false};
std::atomic<bool> g_f248_armed{false};
std::atomic<bool> g_f248_ever_armed{false};
r2fix::Learn10ReplayVisit g_learn_replay_visit;
bool g_learn_replay_saw_suspended=false;
bool g_learn_replay_sample_logged=false;
int g_learn_replay_last_ray=-2;
int g_learn_replay_last_story=-2;

std::atomic<std::uintptr_t> g_f248_so{0};
std::atomic<std::uintptr_t> g_f248_intel{0};
std::atomic<std::uintptr_t> g_f248_b3{0};
std::atomic<std::uintptr_t> g_f248_rules{0};
std::atomic<std::uintptr_t> g_f248_root{0};
std::atomic<std::uintptr_t> g_f248_words{0};
std::atomic<DWORD> g_f248_armed_at{0};
std::atomic<unsigned> g_f248_calls{0};
std::atomic<unsigned> g_f248_matches{0};
std::atomic<unsigned> g_f248_overrides{0};
std::atomic<unsigned> g_f248_foreign_thread{0};
bool g_f248_attempted=false;
bool g_f248_enter_was_down=false;
unsigned g_f248_enter_edges=0;
#endif
std::uintptr_t g_progress_words = 0;
float g_aspect = 4.0f / 3.0f;
bool g_installed = false;
bool g_log = false;
float g_hud_scale = 1.0f;
bool g_skip_cinematics = false;
bool g_remove_dialogue_backgrounds = false;
bool g_remove_cinematic_bars = false;
bool g_dreamcast_butterflies=false;
bool g_gamepad_vibration = false; // initialized from the verified launcher payload
std::atomic<unsigned> g_hidden_dialogue_frames{0};
std::atomic<unsigned> g_hidden_cinematic_bars{0};
// Native GLI viewport masks are a separate producer from 2D percent quads.
// Hook only when RemoveCinematicBars=1, at the validated 32-bit driver slot.
std::atomic<void*> g_black_polygon_original{nullptr};
std::atomic<unsigned> g_black_polygon_source_samples[4]{};
// Source-based fix: rebuild normal GLI viewport bounds BEFORE draw.
// BlackPolygon callback remains a read-only route diagnostic, never hides
// colored clear pixels in place of rendering real scene content.
std::atomic<bool> g_cinematic_viewport_fill_installed{false};
std::atomic<unsigned> g_cinematic_viewport_fill_samples{0};
std::atomic<unsigned> g_cinematic_viewport_input_samples[2]{};
std::atomic<unsigned> g_cinematic_viewport_fill_calls{0};


// Two passive samples per route/edge/time phase; no change to render output.
std::atomic<unsigned> g_cinematic_edge_counts[4][2]{};
std::atomic<unsigned> g_cinematic_edge_examples[16]{};
// Diagnostic only: bounded full-width, vertically inset UV submissions.
// These are NOT identified as the source of black bars.
std::atomic<unsigned> g_cinematic_uv_phase_samples[4]{};
std::atomic<void*> g_plain_sprite_original{nullptr};
std::atomic<void*> g_uv_sprite_original{nullptr};
std::atomic<void*> g_color_sprite_original{nullptr};
// Native GLI 2D is the single layer shared by character quads,
// screen images and frame quads. The source percent coords are
// corrected here, not in each individual text/arrow/panel branch.
constexpr uintptr_t kNative2DSpriteRva=0x29670; // VA 0x429670
constexpr BYTE kNative2DExpected[7]={
    0x83,0xEC,0x50,0x8B,0x44,0x24,0x54
};
using Native2DSprite=void (__cdecl*)(void*,float,float,float,float,void*);
Native2DSprite g_original_2d_sprite=nullptr;
// Native GLI viewport setup at VA 0x420660; arguments are
// (screen_dimensions, GLI viewport) in approved retail CD executable.
using NativeViewportCalc=void (__cdecl*)(void*,void*);
NativeViewportCalc g_original_cinematic_viewport_calc=nullptr;
// A separate verified original retail-CD frame-flip wrapper (VA
// 0x420F50) remains active when a full-screen jail_20 movie does
// not invoke camera / native UI / viewport drawing for ~75 seconds.
// We forward its entire original operation before polling input.
// This is NOT a timer, foreign-thread callback, or Glide proxy.
using NativeFrameFlip=int (__cdecl*)(int,int);
NativeFrameFlip g_original_native_frame_flip=nullptr;
constexpr uintptr_t kNativeFrameFlipRva=0x20F50u;
constexpr BYTE kNativeFrameFlipExpected[6]={
    0x8B,0x0D,0x08,0x72,0x4A,0x00
};
constexpr uintptr_t kCinematicViewportCalcRva=0x20660u;
constexpr BYTE kCinematicViewportCalcExpected[6]={
    0x83,0xEC,0x08,0x53,0x55,0x56
};

thread_local unsigned g_native_2d_call_depth=0;
std::atomic<unsigned> g_native_2d_calls{0};
std::atomic<unsigned> g_native_2d_passthrough_plain{0};
std::atomic<unsigned> g_native_2d_passthrough_uv{0};
std::atomic<unsigned> g_native_2d_passthrough_color{0};
std::atomic<bool> g_native_2d_logged{false};
std::atomic<bool> g_native_2d_invalid_logged{false};
// From the exact SHA-locked retail EXE, the 2D function is called by
// three distinct engine producers. Compare ONLY call-site *identity*
// to understand their viewport and coordinate spaces; not for scaling
// or scene-specific logic. Counter values are bounded and read-only.
enum class Native2DProducer : unsigned { Glyph=0, ScreenImage=1, Frame=2, Other=3 };
std::atomic<unsigned> g_native_2d_producers[4]{};
std::atomic<unsigned> g_native_2d_geometry_samples_mask{0};
std::atomic<DWORD> g_native_2d_probe_start_ms{0};
// Bounded, render-only measurements of NATIVE (before any 4:3 map)
// bottom-of-screen 2D geometry, independently per source route.
// This does not modify a single rendered vertex or font.
struct Bottom2DStats {
    std::atomic<unsigned> calls{0};
    std::atomic<int> left_min{INT_MAX};
    std::atomic<int> right_max{INT_MIN};
    std::atomic<unsigned> examples{0};
};
Bottom2DStats g_native_bottom_2d[4];
// Associate the native percent inputs with the *same call's* GLI
// driver vertices, without changing the existing thread-local
// double-correction bypass. Native 2D callbacks are synchronous.
thread_local unsigned g_current_native_route=3;
// Diagnostic tag is captured on the calling thread, before Glide queues a triangle.
thread_local bool g_murfy_native_glyph_draw=false;
#if defined(RAYMAN2FIX_GRAPHICS_INFO_PROTO) && RAYMAN2FIX_GRAPHICS_INFO_PROTO
// The original native glyph percent-call and the colored driver call are
// synchronous on the same render thread. Do not infer target glyphs from
// color, position or arbitrary global screens outside this verified scope.
thread_local bool g_native_info_remapped_glyph=false;
thread_local unsigned g_native_info_source_row=0;
std::atomic<std::uint32_t> g_native_info_material_pairs_seen{0};
std::atomic<unsigned> g_native_info_tinted_quads{0};
std::atomic<unsigned> g_native_info_static_palette_quads{0};
#endif
thread_local float g_native_input_left=0.0f;
thread_local float g_native_input_right=0.0f;
thread_local float g_native_mapped_left=0.0f;
thread_local float g_native_mapped_right=0.0f;
std::atomic<unsigned> g_bottom_driver_samples[4]{};
// Unrouted sprite submissions may include screen-world dialogue actors
// and the blue arrow. Probe only, NEVER use screen bounds or reciprocal-Z
// to decide whether to scale world geometry.
std::atomic<unsigned> g_unrouted_sprite_totals[3]{};
std::atomic<unsigned> g_unrouted_lower_counts[3][3]{};
std::atomic<unsigned> g_unrouted_lower_examples[3][3]{};
// UV sprites have not entered the tested lower-screen pixel region.
// Sample their real geometric ranges on each side of the first native
// bottom-frame submission, without making any rendering decisions.
std::atomic<unsigned> g_uv_phase_calls[2]{};
std::atomic<unsigned> g_uv_phase_valid[2]{};
std::atomic<unsigned> g_uv_phase_near_canvas[2]{};
std::atomic<unsigned> g_uv_phase_samples[2]{};
// Render-thread hint only: remembers the last camera passed to the
// game's own camera-adjust hook. Cannot identify sprite ownership alone.
thread_local r2fix::RenderCameraRole g_last_adjusted_camera_role=
    r2fix::RenderCameraRole::Unknown;
std::atomic<unsigned> g_camera_adjust_calls[3]{};
std::atomic<unsigned> g_postframe_plain_by_camera[3]{};
std::atomic<unsigned> g_postframe_lower_by_camera[3][3]{};
std::atomic<unsigned> g_postframe_lower_camera_examples[3][3]{};
// Native font glyphs can be drawn outside the narrow bottom-screen
// sample window; distinguish that from taking another geometry path.
std::atomic<unsigned> g_postframe_glyph_y_counts[4]{};
std::atomic<unsigned> g_postframe_glyph_y_examples[4]{};
// The owner's 94s Wine trace first draws its lower frame AFTER the
// hardcoded 40/60s snapshots. Start a frame-relative clock and measure
// glyphs whose original percent-Y actually overlaps that frame.
// This is diagnostic, not a dialogue/level identifier.
std::atomic<DWORD> g_first_lower_frame_tick{0};
std::atomic<int> g_first_lower_frame_xmin100{0};
std::atomic<int> g_first_lower_frame_xmax100{0};
std::atomic<int> g_first_lower_frame_ymin100{0};
std::atomic<int> g_first_lower_frame_ymax100{0};
std::atomic<unsigned> g_frame_overlap_glyphs{0};
std::atomic<unsigned> g_frame_overlap_outside_x{0};
std::atomic<int> g_frame_overlap_min_x100{INT_MAX};
std::atomic<int> g_frame_overlap_max_x100{INT_MIN};
std::atomic<unsigned> g_frame_overlap_examples{0};
// The first *overlapping glyph* can appear much later than the first
// lower frame. Start a separate read-only clock at that actual event.
std::atomic<DWORD> g_first_frame_overlap_glyph_tick{0};
std::atomic<unsigned> g_frame_overlap_outside_examples{0};
// Record bounded engine code callsites for unnested plain sprites, not
// the last adjusted camera. Fingerprints are return RVAs (no pointers).
std::atomic<std::uintptr_t> g_approved_exe_base{0};
std::atomic<std::uint32_t> g_approved_exe_size{0};
struct PlainCallerStats {
    std::atomic<std::uint32_t> code_key{0}; // RVA+1; zero=empty
    std::atomic<unsigned> count{0};
    std::atomic<unsigned> lower{0};
    std::atomic<unsigned> samples{0};
};
PlainCallerStats g_postframe_plain_callers[8]{};
std::atomic<unsigned> g_postframe_plain_external{0};
std::atomic<unsigned> g_postframe_plain_overflow{0};



std::atomic<bool> g_plain_seen{false};
std::atomic<bool> g_uv_seen{false};
std::atomic<bool> g_color_seen{false};
std::atomic<bool> g_plain_corrected{false};
std::atomic<bool> g_uv_corrected{false};
std::atomic<bool> g_color_corrected{false};
volatile LONG g_hud_worker_started = 0;


bool valid_angle(float v) {
    return std::isfinite(v) && v > 0.05f && v < 3.0f;
}
void log_line(const char* message) {
    if (!g_log) return;
    wchar_t path[MAX_PATH]{};
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!n || n >= MAX_PATH) return;
    // The loaded game is ...\Rayman2Fix\rayman2.exe; its dedicated
    // runtime log sits one level up beside the launcher (append-only).
    wchar_t* last = wcsrchr(path, L'\\');
    if (!last) return;
    *last = L'\0'; // Remove rayman2.exe
    last = wcsrchr(path, L'\\');
    if (!last) return;
    // Direct parent path instead of ..\\ so Win32/Wine resolve identically.
    wcscpy_s(last + 1, MAX_PATH - static_cast<std::size_t>(last + 1 - path),
             L"Rayman2Fix.log");
    HANDLE file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    // One append operation per entry: separate writes for text and CRLF
    // allowed different debug threads to interleave two log records.
    // Preserve the entire original message, including long diagnostic
    // summaries, and append its line ending in the SAME WriteFile.
    const std::size_t length=std::strlen(message);
    if (length <= static_cast<std::size_t>(MAXDWORD)-2u) {
        std::string entry(message,length);
        entry.append("\r\n");
        DWORD written=0;
        WriteFile(file,entry.data(),static_cast<DWORD>(entry.size()),
                  &written,nullptr);
    }
    CloseHandle(file);
}
// Read-only audit of the ORIGINAL CPA sound configuration, not a fix
// configuration and never a driver selection override. The key is spelled
// "Unconditionnal" by the 1999 engine. This runs once on explicit runtime
// initialization, not from a native audio callback, with no config changes.
#if RAYMAN2FIX_AUDIO_HOOKS
void log_cpa_sound_configuration() {
    if(!g_log)return;
    wchar_t path[MAX_PATH]{};
    const DWORD length=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(!length || length>=MAX_PATH)return;
    wchar_t* end=wcsrchr(path,L'\\');
    if(!end)return;
    const wchar_t filename[]=L"dll\\snd_cpa.ini";
    if(static_cast<std::size_t>(end+1-path)+
       (sizeof(filename)/sizeof(filename[0]))>MAX_PATH)return;
    wcscpy_s(end+1,MAX_PATH-static_cast<std::size_t>(end+1-path),filename);
    const DWORD attributes=GetFileAttributesW(path);
    if(attributes==INVALID_FILE_ATTRIBUTES ||
       (attributes&FILE_ATTRIBUTE_DIRECTORY)!=0u ||
       (attributes&FILE_ATTRIBUTE_REPARSE_POINT)!=0u) {
        // Unavailable is deliberately broader than missing: permissions,
        // junctions and links are not automatically trusted or followed.
        log_line("RUNTIME-AUDIO-CONFIG: status=unavailable (no audio settings changed)");
        return;
    }
    // Strict ASCII field normalization: no path, quoted line, or injected
    // line break from a user-editable legacy INI ever enters the log.
    const auto field=[&](const wchar_t* section,const wchar_t* key,
                         char (&out)[48]) {
        wchar_t wide[96]{};
        const DWORD n=GetPrivateProfileStringW(
            section,key,L"unset",wide,
            static_cast<DWORD>(sizeof(wide)/sizeof(wide[0])),path);
        unsigned k=0;
        for(DWORD i=0;i<n && k+1<sizeof(out);++i) {
            const wchar_t c=wide[i];
            if((c>=L'A' && c<=L'Z') ||
               (c>=L'a' && c<=L'z') ||
               (c>=L'0' && c<=L'9') ||
               c==L'_' || c==L'-' || c==L'.')
                out[k++]=static_cast<char>(c);
            else
                out[k++]='?';
        }
        out[k]='\0';
    };
    char unconditional[48]{},default_sxd[48]{},file0[48]{},file1[48]{},
         default_adpcm[48]{};
    field(L"DLL_Sxd",L"Unconditionnal",unconditional);
    field(L"DLL_Sxd",L"Default",default_sxd);
    field(L"DLL_Sxd",L"File0",file0);
    field(L"DLL_Sxd",L"File1",file1);
    field(L"DLL_Adpcm",L"Default",default_adpcm);
    char line[400]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-AUDIO-CONFIG: status=present "
        "sxd_unconditional=%s sxd_default=%s sxd_file0=%s sxd_file1=%s "
        "adpcm_default=%s "
        "(configuration candidates only; original DLL unchanged)",
        unconditional,default_sxd,file0,file1,default_adpcm);
    log_line(line);
}
#endif

bool game_window_is_foreground() {
    HWND foreground = GetForegroundWindow();
    DWORD pid = 0;
    return foreground && GetWindowThreadProcessId(foreground, &pid) &&
           pid == GetCurrentProcessId();
}

// Dedicated native SXD hook infrastructure for the approved 1999 CD build.
// Production hooks only the four required Theme/SXD pause/resume/stop
// functions; the legacy research tracer is separately gated at build time.
// Driver pointers are captured after native audio initialization.
#if RAYMAN2FIX_AUDIO_HOOKS
using AudioPauseFn=void (__stdcall*)(DWORD);
constexpr unsigned kAudioSlotCount=14;
struct AudioSlot {
    const char* name;
    std::uintptr_t rva;
};
constexpr AudioSlot kAudioSlots[kAudioSlotCount]={
    {"PauseSxd",0xB8664}, {"ResumeSxd",0xB8668},
    {"PauseTransitionSxd",0xB8708}, {"ResumeTransitionSxd",0xB870C},
    {"PauseMidi",0xB87B8}, {"ResumeMidi",0xB87BC},
    {"PauseTransitionMidi",0xB87F4}, {"ResumeTransitionMidi",0xB87F0},
    {"PauseCD",0xB8834}, {"ResumeCD",0xB883C},
    {"StopSxd",0xB8660}, {"StopTransitionSxd",0xB8704},
    {"SetSoundVolumeSxd",0xB866C}, {"StopCD",0xB8840}
};
// PlayTransitionExSxd is a separate five-argument stdcall entry
// (_SND_fn_lPlayTransitionExSxd@20). Track its last returned handle as
// evidence for a later PauseTransitionSxd call. No call is modified.
constexpr std::uintptr_t kTransitionPlayExRva=0xB86F0;
using AudioPlayTransitionExFn=DWORD (__stdcall*)(DWORD,DWORD,DWORD,DWORD,DWORD);
std::atomic<void*> g_transition_play_original{nullptr};
std::atomic<DWORD> g_last_transition_play_handle{0};
std::atomic<DWORD> g_last_transition_play_descriptor{0};
// Four original descriptor DWORDs, snapshotted at native play time.
// Only equality bits are logged. Never publish raw addresses or contents.
std::atomic<DWORD> g_last_transition_desc_words[4]{};
std::atomic<unsigned> g_last_transition_desc_readable{0};
std::atomic<unsigned> g_transition_play_calls{0};
std::atomic<void*> g_audio_original[kAudioSlotCount]{};
std::atomic<unsigned> g_audio_event_counts[kAudioSlotCount]{};
std::atomic<unsigned> g_audio_hooks_installed{0};
std::atomic<DWORD> g_audio_last_poll{0};
std::atomic<DWORD> g_audio_origin{0};
std::atomic<int> g_audio_last_depth{-1};
// Optional, read-only UI research: do NOT interpret the generic menu flag
// as ESC-only, and do NOT treat the engine clock pause as a menu flag.
std::atomic<int> g_audio_last_ingame_menu{-1};
std::atomic<int> g_audio_last_engine_pause{-1};
volatile LONG g_audio_poll_guard=0;
bool executable_page(const void* addr) {
    MEMORY_BASIC_INFORMATION m{};
    if(!addr || VirtualQuery(addr,&m,sizeof(m))!=sizeof(m) ||
       m.State!=MEM_COMMIT || (m.Protect&PAGE_GUARD) ||
       (m.Protect&PAGE_NOACCESS))return false;
    switch(m.Protect&0xffu) {
        case PAGE_EXECUTE:
        case PAGE_EXECUTE_READ:
        case PAGE_EXECUTE_READWRITE:
        case PAGE_EXECUTE_WRITECOPY:return true;
        default:return false;
    }
}
bool writable_audio_slot(const void* addr) {
    MEMORY_BASIC_INFORMATION m{};
    if(!addr || VirtualQuery(addr,&m,sizeof(m))!=sizeof(m) ||
       m.State!=MEM_COMMIT || (m.Protect&PAGE_GUARD))return false;
    switch(m.Protect&0xffu) {
        case PAGE_READWRITE:
        case PAGE_WRITECOPY:
        case PAGE_EXECUTE_READWRITE:
        case PAGE_EXECUTE_WRITECOPY:return true;
        default:return false;
    }
}
// Identify which original sound-driver module owns each callback in the
// research build. Module basename and RVA only: no user/game paths or raw
// process addresses, no DLL loading, no GetProcAddress, no game writes.
// An APMmxSVR/APMP5SVR distinction matters before we can prove the
// physical pause/resume callback cardinality.
void log_audio_driver_module(unsigned slot,const void* current) {
    if(!g_log || slot>=kAudioSlotCount || !current)return;
    HMODULE h=nullptr;
    if(!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(current),&h) || !h) {
        char msg[170]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-AUDIO-DRIVER: channel=%s module=unknown callback_rva=unknown (original forwarded; read-only)",
            kAudioSlots[slot].name);
        log_line(msg);
        return;
    }
    wchar_t wide[MAX_PATH]{};
    const DWORD length=GetModuleFileNameW(h,wide,MAX_PATH);
    char basename[80]{};
    const wchar_t* beginning=wide;
    if(length>0 && length<MAX_PATH) {
        for(DWORD i=0;i<length;++i)
            if(wide[i]==L'\\' || wide[i]==L'/')beginning=wide+i+1;
        unsigned index=0;
        for(const wchar_t* p=beginning;*p && index+1<sizeof(basename);++p)
            basename[index++]=(*p>=33 && *p<=126)
                                ? char(*p) : '?';
        basename[index]='\0';
    }
    if(!basename[0])std::snprintf(basename,sizeof(basename),"unknown");
    const auto address=reinterpret_cast<std::uintptr_t>(current);
    const auto module_base=reinterpret_cast<std::uintptr_t>(h);
    const unsigned rva=address>=module_base ?
        unsigned(address-module_base) : 0xffffffffu;
    char msg[240]{};
    std::snprintf(msg,sizeof(msg),
        "RUNTIME-AUDIO-DRIVER: channel=%s module=%s callback_rva=0x%08X (module basename only; original forwarded; read-only)",
        kAudioSlots[slot].name,basename,rva);
    log_line(msg);
}

// Original owner's hash-pinned WAVMWbvr.dll contains dynamically resolved
// type-4 ADPCM Stop/Pause/Resume transition thunks, plus separate
// TestIsPlaying and GetPos query thunks in the same PE data region.
// Read them at most ONCE for each original Theme-ref class (3 pending,
// 1 synchronized), after a source-confirmed ESC menu, on
// the normal render thread AFTER the existing audio compensation. Never
// call these delegates, read them in a native callback or log raw pointers.
// A basename/timestamp/entry-opcode guard prevents applying original-DLL
// offsets to unrelated versions. This is a *version fingerprint*, not
// a full SHA-256 proof of the image bytes.
void log_adpcm_delegate_origins_readonly() {
    if(!g_log)return;
    const auto original=g_audio_original[2u].load(std::memory_order_acquire);
    if(!original) {
        log_line("RUNTIME-AUDIO-ADPCM-DELEGATE: status=no-original-pause (read-only)");
        return;
    }
    HMODULE h=nullptr;
    if(!GetModuleHandleExW(
         GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
         GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
         reinterpret_cast<LPCWSTR>(original),&h) || !h) {
        log_line("RUNTIME-AUDIO-ADPCM-DELEGATE: status=unknown-origin (read-only)");
        return;
    }
    wchar_t path[MAX_PATH]{};
    const DWORD len=GetModuleFileNameW(h,path,MAX_PATH);
    if(!len || len>=MAX_PATH) {
        log_line("RUNTIME-AUDIO-ADPCM-DELEGATE: status=unknown-module (read-only)");
        return;
    }
    const wchar_t* name=path;
    for(DWORD i=0;i<len;++i)
        if(path[i]==L'\\' || path[i]==L'/')name=path+i+1;
    const BYTE* base=reinterpret_cast<const BYTE*>(h);
    const auto origin=reinterpret_cast<std::uintptr_t>(original);
    if(CompareStringOrdinal(name,-1,L"WAVMWbvr.dll",-1,TRUE)!=CSTR_EQUAL ||
       origin!=reinterpret_cast<std::uintptr_t>(base)+0xC7E0u) {
        log_line("RUNTIME-AUDIO-ADPCM-DELEGATE: status=other-pause-owner (read-only)");
        return;
    }
    const HANDLE proc=GetCurrentProcess();
    const auto read=[&](const void* address,void* out,SIZE_T size) {
        SIZE_T copied=0;
        return ReadProcessMemory(proc,address,out,size,&copied)!=0 &&
            copied==size;
    };
    IMAGE_DOS_HEADER dos{};
    if(!read(base,&dos,sizeof(dos)) ||
       dos.e_magic!=IMAGE_DOS_SIGNATURE ||
       dos.e_lfanew<=0 || dos.e_lfanew>=0x1000) {
        log_line("RUNTIME-AUDIO-ADPCM-DELEGATE: status=invalid-dos (read-only)");
        return;
    }
    IMAGE_NT_HEADERS32 nt{};
    if(!read(base+dos.e_lfanew,&nt,sizeof(nt)) ||
       nt.Signature!=IMAGE_NT_SIGNATURE ||
       nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
       nt.FileHeader.TimeDateStamp!=0x38076FB4u ||
       nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR32_MAGIC ||
       nt.OptionalHeader.SizeOfImage!=0x87000u) {
        log_line("RUNTIME-AUDIO-ADPCM-DELEGATE: status=unverified-image (read-only)");
        return;
    }
    constexpr BYTE expected_pause[7]{0x8B,0x4C,0x24,0x04,0x8B,0x01,0x48};
    BYTE actual_pause[sizeof(expected_pause)]{};
    if(!read(base+0xC7E0u,actual_pause,sizeof(actual_pause)) ||
       std::memcmp(actual_pause,expected_pause,sizeof(actual_pause))!=0) {
        log_line("RUNTIME-AUDIO-ADPCM-DELEGATE: status=entry-mismatch (read-only)");
        return;
    }
    // This exact disk DLL dispatches the original ADPCM type-4 thunks:
    // StopTransition -> [module+0x26A98], Pause -> +0x26A9C,
    // Resume -> +0x26AA0, TestIsPlaying -> +0x26A00,
    // GetPos -> +0x26A14, SetParam -> +0x269FC,
    // SetParamTransition -> +0x26A88. The latter four operations may
    // have hidden native lifetime effects when ACTUALLY CALLED by
    // the game, so we only READ their dynamically bound pointers.
    // Pointer resolution is not proof of any live query invocation.
    // SetParamSxd and SetParamTransitionSxd can also reach original
    // APMMX 0x1C30, which may retire an inactive record internally.
    // Original WAVMW resolver: +0x269FC / fallback 0x3410 and
    // +0x26A88 / fallback 0x3B60. This observer ONLY reads pointers.
    constexpr unsigned slot_rvas[7]{
        0x26A98u,0x26A9Cu,0x26AA0u,0x26A00u,0x26A14u,
        0x269FCu,0x26A88u
    };
    constexpr unsigned fallback_rvas[7]{
        0x3C50u,0x3C80u,0x3CB0u,0x3440u,0x3530u,
        0x3410u,0x3B60u
    };
    const char* labels[7]{
        "stop","pause","resume","test-is-playing","get-pos",
        "set-param","set-param-transition"
    };
    // Exact original APMMX export RVAs and first 16 opcode bytes, checked
    // offline against the owner's original 1999 DLL. No Windows export
    // resolution or driver invocation is permitted by this readout.
    constexpr unsigned owner_rvas[7]{
        0x54C0u,0x54D0u,0x54E0u,0x5150u,0x51A0u,
        0x5120u,0x5430u
    };
    constexpr BYTE owner_entry[7][16]{
        {0x8B,0x44,0x24,0x04,0x50,0xE8,0x76,0xDE,0xFF,0xFF,0x83,0xC4,0x04,0xC2,0x04,0x00},
        {0x8B,0x44,0x24,0x04,0x50,0xE8,0xA6,0xDE,0xFF,0xFF,0x83,0xC4,0x04,0xC2,0x04,0x00},
        {0x8B,0x44,0x24,0x04,0x50,0xE8,0xD6,0xDE,0xFF,0xFF,0x83,0xC4,0x04,0xC2,0x04,0x00},
        {0x8B,0x44,0x24,0x04,0x50,0xE8,0xA6,0xD7,0xFF,0xFF,0x83,0xC4,0x04,0xC2,0x04,0x00},
        {0x8B,0x44,0x24,0x04,0x50,0xE8,0x56,0xD8,0xFF,0xFF,0x83,0xC4,0x04,0xC2,0x04,0x00},
        {0x8B,0x4C,0x24,0x08,0x83,0xEC,0x08,0x8D,0x44,0x24,0x00,0x50,0x51,0xE8,0x8E,0xE9},
        {0x8B,0x4C,0x24,0x08,0x83,0xEC,0x08,0x8D,0x44,0x24,0x00,0x50,0x51,0xE8,0x7E,0xE6}
    };
    for(unsigned i=0;i<7u;++i) {
        DWORD target=0;
        if(!read(base+slot_rvas[i],&target,sizeof(target)) ||
           !target || target==0xFFFFFFFFu) {
            char msg[170]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-AUDIO-ADPCM-DELEGATE: op=%s status=unresolved "
                "(read-only; no call)",labels[i]);
            log_line(msg);
            continue;
        }
        const auto address=std::uintptr_t(target);
        if(address==std::uintptr_t(base)+fallback_rvas[i]) {
            char msg[170]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-AUDIO-ADPCM-DELEGATE: op=%s status=fallback "
                "(original DLL no-op; no call)",labels[i]);
            log_line(msg);
            continue;
        }
        HMODULE target_module=nullptr;
        if(!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(address),&target_module) ||
           !target_module ||
           !executable_page(reinterpret_cast<const void*>(address))) {
            char msg[180]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-AUDIO-ADPCM-DELEGATE: op=%s status=unknown "
                "(read-only; no call)",labels[i]);
            log_line(msg);
            continue;
        }
        wchar_t target_path[MAX_PATH]{};
        const DWORD n=GetModuleFileNameW(
            target_module,target_path,MAX_PATH);
        const wchar_t* target_name=target_path;
        if(!n || n>=MAX_PATH) {
            char msg[180]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-AUDIO-ADPCM-DELEGATE: op=%s status=unknown-name "
                "(read-only; no call)",labels[i]);
            log_line(msg);
            continue;
        }
        for(DWORD j=0;j<n;++j)
            if(target_path[j]==L'\\' || target_path[j]==L'/')
                target_name=target_path+j+1;
        char safe_basename[64]{};
        unsigned k=0;
        for(const wchar_t* p=target_name;*p && k+1<sizeof(safe_basename);++p)
            safe_basename[k++]=(*p>=33 && *p<=126)
                ? static_cast<char>(*p) : '?';
        const auto* owner_base=reinterpret_cast<const BYTE*>(target_module);
        const auto target_rva=address-
            reinterpret_cast<std::uintptr_t>(target_module);
        // A DLL basename alone could identify an unexpected replacement.
        // Treat the owner's PE timestamp, image size, exact expected RVA
        // and original entry opcode as a BOUNDED fingerprint, not a
        // cryptographic verification of every loaded code/data byte.
        bool owner_fingerprint=false;
        if(CompareStringOrdinal(target_name,-1,L"APMMXbvr.dll",-1,TRUE)==CSTR_EQUAL &&
           target_rva==owner_rvas[i]) {
            IMAGE_DOS_HEADER original_dos{};
            IMAGE_NT_HEADERS32 original_nt{};
            BYTE actual_entry[16]{};
            if(read(owner_base,&original_dos,sizeof(original_dos)) &&
               original_dos.e_magic==IMAGE_DOS_SIGNATURE &&
               original_dos.e_lfanew>0 && original_dos.e_lfanew<0x1000 &&
               read(owner_base+original_dos.e_lfanew,
                    &original_nt,sizeof(original_nt)) &&
               original_nt.Signature==IMAGE_NT_SIGNATURE &&
               original_nt.FileHeader.Machine==IMAGE_FILE_MACHINE_I386 &&
               original_nt.FileHeader.TimeDateStamp==0x38076F98u &&
               original_nt.OptionalHeader.Magic==IMAGE_NT_OPTIONAL_HDR32_MAGIC &&
               original_nt.OptionalHeader.SizeOfImage==0xEE000u &&
               read(owner_base+owner_rvas[i],actual_entry,sizeof(actual_entry)) &&
               std::memcmp(actual_entry,owner_entry[i],sizeof(actual_entry))==0)
                owner_fingerprint=true;
        }
        char msg[300]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-AUDIO-ADPCM-DELEGATE: op=%s status=resolved "
            "module=%s callback_rva=0x%08X "
            "original_entry_fingerprint=%u "
            "(PE/opcode only, NOT full SHA; pointer is not invocation; no call)",
            labels[i],safe_basename,static_cast<unsigned>(target_rva),
            unsigned(owner_fingerprint));
        log_line(msg);
    }
}

// Owner's exact CD executable, source RVA=0x4580B0: the *global*
// pause/resume dispatcher walks 64 sound records, 0x20 bytes each,
// starting at 0x4B8C98. This maps an opaque driver argument back to a
// SOUND TABLE INDEX, not a song ID. The same dispatcher is called by
// Win32 activation code at 0x401C9C and by native script dispatcher
// at 0x471E70; a key press alone cannot distinguish those sources.
// This native subsystem has its own single-handle sound sequencer, distinct
// from the 64-entry sound table. The original x86 code at 0x459AEC stores
// the table slot returned by 0x458220 at 0x4B95E8, and 0x4597E0 clears
// its active flag at 0x4B95B8. Its role (music or other sequenced sound)
// is NOT established: observe whether the sequencer handle is the one
// paused during the Escape menu, without changing driver calls.
// Native 0x4574E0 returns the ADDRESS of a 32-byte sound record,
// not its ordinal. Native 0x459AF4 stores that address at 0x4B95E8.
// Code 0x459C49 passes the pointer directly to 0x4584A0.
// Never interpret this DWORD as a numeric slot or dereference it blindly.
struct AudioNestedRecordRef {
    int table_index=-1;
    // 0=unreadable/undetermined, 1=null, 2=minus-one sentinel,
    // 3=aligned pointer into native 64-record table, 4=invalid pointer.
    unsigned pointer_class=0;
};
AudioNestedRecordRef decode_audio_nested_record_ref(
    DWORD value, const BYTE* module) {
    AudioNestedRecordRef out{};
    if(value==0u) {out.pointer_class=1u;return out;}
    if(value==0xFFFFFFFFu) {out.pointer_class=2u;return out;}
    if(!module)return out;
    constexpr std::uintptr_t kSoundTableRva=0xB8C98;
    constexpr std::uintptr_t kRecordSize=0x20;
    constexpr std::uintptr_t kRecordCount=64;
    const auto base=reinterpret_cast<std::uintptr_t>(module)+kSoundTableRva;
    const auto address=static_cast<std::uintptr_t>(value);
    if(address<base || address>=base+kRecordCount*kRecordSize ||
       (address-base)%kRecordSize!=0u) {
        out.pointer_class=4u;
        return out;
    }
    out.pointer_class=3u;
    out.table_index=static_cast<int>((address-base)/kRecordSize);
    return out;
}
struct AudioSequenceContext {
    int table_index=-1;
    unsigned active=0;
    unsigned same_handle=0;
    // 0=unreadable, 1=zero, 2=one, 3=other nonzero.
    // The native type-11 callback at 0x459C40 accepts any nonzero state.
    unsigned state_class=0;
    unsigned nested_ref_class=0;
};
AudioSequenceContext inspect_audio_sequence_context(DWORD argument) {
    AudioSequenceContext out{};
    const auto* module=reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if(!module)return out;
    const HANDLE process=GetCurrentProcess();
    const auto read_word=[&](std::uintptr_t rva,DWORD* value) {
        SIZE_T got=0;
        return ReadProcessMemory(process,module+rva,value,sizeof(*value),
                                 &got)!=0 && got==sizeof(*value);
    };
    constexpr std::uintptr_t kSequenceActiveRva=0xB95B8; // 0x4B95B8
    constexpr std::uintptr_t kSequenceSlotRva=0xB95E8;   // 0x4B95E8
    constexpr std::uintptr_t kSoundTableRva=0xB8C98;    // 0x4B8C98
    DWORD active=0,nested_ptr=0,handle=0;
    if(!read_word(kSequenceActiveRva,&active))return out;
    out.state_class=active==0u ? 1u : (active==1u ? 2u : 3u);
    if(active==0u || !read_word(kSequenceSlotRva,&nested_ptr))return out;
    const auto ref=decode_audio_nested_record_ref(nested_ptr,module);
    out.nested_ref_class=ref.pointer_class;
    if(ref.table_index<0 ||
       !read_word(kSoundTableRva+
                  std::uintptr_t(ref.table_index)*32u,&handle) ||
       !handle || handle==0xFFFFFFFFu)return out;
    out.table_index=ref.table_index;
    out.active=1;
    out.same_handle=unsigned(argument!=0u && argument==handle);
    return out;
}
// The original-CD 0x453F90 resolver does NOT compare a loaded resource
// record's Id (+0) with its bank/index lookup key. Recover its provenance
// instead by finding the exact record address inside the loaded 92-byte
// resource table of a descriptor on the native bank registry linked list.
// This is a *bounded*, *read-only*, research-build-only snapshot. A failure,
// cycle, ambiguous overlap or traversal cap yields UNKNOWN, never a bank ID.
struct AudioNativeBankOrigin {
    int bank_id=-1;
    int resource_index=-1;
    unsigned candidates=0;
    unsigned list_complete=0;
    unsigned nodes_scanned=0;
};
AudioNativeBankOrigin inspect_audio_native_bank_origin(
    std::uintptr_t resource_address) {
    AudioNativeBankOrigin out{};
    // Every early return must clear a provisional bank identity;
    // only exhaustive unique traversal may publish an actual bank ID.
    const auto fail_closed=[&]() {
        out.bank_id=-1;
        out.resource_index=-1;
        return out;
    };
    auto* module=reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if(!module || resource_address<0x10000u)return fail_closed();
    const auto safe_read=[&](std::uintptr_t address,void* buffer,SIZE_T bytes) {
        SIZE_T read=0;
        return address>=0x10000u &&
            ReadProcessMemory(GetCurrentProcess(),
                reinterpret_cast<const void*>(address),buffer,bytes,&read)!=0 &&
            read==bytes;
    };
    // Native 0x4538C0 reads first node at [0x514D50], compares [node+4]
    // with bank ID, then follows [node+0x3C]. Each node is 0x48 bytes
    // (0x4538E2). The bank-head pointer is at [node+0x24].
    constexpr std::uintptr_t kBankListRva=0x114D50; // VA 0x514D50
    constexpr unsigned kMaxBankNodes=512;
    constexpr std::uintptr_t kNativeResourceStride=92;
    DWORD node=0;
    if(!safe_read(reinterpret_cast<std::uintptr_t>(module)+kBankListRva,
                  &node,sizeof(node)))return fail_closed();
    DWORD visited[kMaxBankNodes]{};
    for(unsigned i=0;i<kMaxBankNodes;++i) {
        if(node==0u) {
            out.list_complete=1u;
            break;
        }
        if(node<0x10000u)return fail_closed();
        for(unsigned k=0;k<i;++k)
            if(visited[k]==node)return fail_closed(); // cycle: fail closed
        visited[i]=node;
        DWORD descriptor[16]{};
        if(!safe_read(node,descriptor,sizeof(descriptor)))return fail_closed();
        ++out.nodes_scanned;
        // ACP_Ray2 SND_BANK_Loaded=1. Ignore incomplete/transitioning
        // banks: no claim about the presence of their resources.
        const DWORD state=descriptor[8];
        const DWORD head_ptr=descriptor[9];
        if(state==1u) {
            // An invalid loaded bank invalidates the entire scan. We
            // must not assert unique bank provenance if another loaded
            // node could have contained a matching resource record.
            if(head_ptr<0x10000u)return fail_closed();
            DWORD head[5]{};
            if(!safe_read(head_ptr,head,sizeof(head)))return fail_closed();
            // Native 0x453F90 checks [bank_head+0x10] count and uses
            // [bank_head+0x0C] first resource pointer + index*92.
            const std::uintptr_t first=head[3];
            const DWORD count=head[4];
            if(count>0x10000u || (count!=0u && first<0x10000u))
                return fail_closed();
            if(count!=0u && resource_address>=first) {
                const std::uintptr_t difference=resource_address-first;
                if(difference%kNativeResourceStride==0u &&
                   difference/kNativeResourceStride<count) {
                    ++out.candidates;
                    if(out.candidates==1u && descriptor[1]<=0xFFFFu) {
                        out.bank_id=static_cast<int>(descriptor[1]);
                        out.resource_index=static_cast<int>(
                            difference/kNativeResourceStride);
                    }
                }
            }
        }
        node=descriptor[15];
    }
    // Complete traversal and exactly one matching loaded bank are both
    // required; no provenance is asserted from an unbounded/cyclic list.
    if(out.list_complete==0u || out.candidates!=1u) {
        out.bank_id=-1;
        out.resource_index=-1;
    }
    return out;
}

// Read-only, source-backed link: a SND_E_TR_Theme=11 outer sound
// record's driver handle is the singleton controller address 0x4B95B8.
// Its +0x30 field is an *inner RECORD POINTER*; that record owns the
// native SXD driver handle. Neither an isolated SXD handle nor a fixed
// sound-table slot is sufficient to prove Theme ownership.
// Resource.Id upper/lower halves are *not* authenticated bank/index keys.
struct AudioThemeOwnerContext {
    unsigned outer_candidates=0;
    int outer_slot=-1;
    int theme_bank=-1;
    int theme_resource=-1;
    int inner_slot=-1;
    unsigned inner_ref_class=0;
    int inner_bank=-1;
    int inner_resource=-1;
    unsigned inner_driver_matches=0;
    unsigned inner_active=0;
    unsigned inner_transition=0;
    unsigned theme_owned_driver=0;
    // Native 0x459760 reads active Theme player at 0x4B95B8, and
    // 0x45997B compares the current Theme lookup key at 0x4B95CC.
    // -1 unknown; 0 player key differs; 1 exact native bank/index key.
    int native_theme_player_key_matches_outer=-1;
    // Native 0x45997B compares controller+0x14 to a Theme descriptor
    // POINTER, not to the origin-bank/index of the serialized resource.
    // -1=unknown, 0=other descriptor, 1=matching current Theme pointer.
    int native_theme_player_ref_matches_outer=-1;
    // Optional diagnostic classification for the first ESC: -1 not sampled,
    // 0 native controller ref null, 1 equals current Theme descriptor,
    // 2 another active Theme record, 3 other readable Theme descriptor,
    // 4 readable non-Theme data, 5 unreadable/unmapped reference.
    // These values never authorize audio and contain no raw pointers.
    int native_theme_player_ref_class=-1;
    // Original approved-CD code establishes a two-stage Theme switch:
    // 0x4595F6 sets [controller+0x0C]=1 and +0x44=pending descriptor;
    // 0x459476 clears the flag, then +0x14 receives the pending pointer.
    // -1 means unreadable/unknown/not applicable; pending target is
    // considered only if flag=1 AND the unique active outer Theme is
    // already verified as an actual original type-11 descriptor.
    // Diagnostic only: NEVER authorize Pause/Resume from these fields.
    int native_theme_pending_state=-1;
    int native_pending_target_matches_outer=-1;
    int native_pending_target_differs_current=-1;
    // Classify the *alternative* native Theme descriptor by its original
    // loaded bank, never by the untrusted Id halves. Research-only,
    // sampled on the first rejected/accepted ESC after physical callbacks.
    // -1 means not verified / not applicable, not proof of a match.
    int alternative_ref_bank=-1;
    int alternative_ref_index=-1;
    int alternative_ref_same_bank=-1;
    unsigned alternative_ref_complete=0;
    unsigned alternative_ref_candidates=0;
    AudioNativeBankOrigin outer_bank_provenance{};
    AudioNativeBankOrigin inner_bank_provenance{};
};
AudioThemeOwnerContext inspect_audio_theme_owner(
    DWORD argument,bool classify_native_ref=false) {
    AudioThemeOwnerContext out{};
    auto* module=reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if(!module)return out;
    const auto safe_read=[&](const void* address,void* bytes,SIZE_T size) {
        SIZE_T read=0;
        return ReadProcessMemory(GetCurrentProcess(),address,bytes,size,&read)!=0 &&
               read==size;
    };
    constexpr std::uintptr_t kControllerRva=0xB95B8; // 0x4B95B8
    constexpr std::uintptr_t kNestedSlotRva=0xB95E8; // 0x4B95E8
    constexpr std::uintptr_t kSoundTableRva=0xB8C98; // 0x4B8C98
    struct Record { DWORD words[8]; };
    Record table[64]{};
    DWORD active=0,nested_ptr=0;
    if(!safe_read(module+kControllerRva,&active,sizeof(active)) ||
       !safe_read(module+kNestedSlotRva,&nested_ptr,sizeof(nested_ptr)) ||
       !safe_read(module+kSoundTableRva,table,sizeof(table)))return out;
    const DWORD singleton=static_cast<DWORD>(
        reinterpret_cast<std::uintptr_t>(module)+kControllerRva);
    // A matching outer record must be active and point to an actual
    // SND_tdstBlockResourceMem of resource type 11 (Theme).
    std::uintptr_t outer_descriptor_address=0;
    for(unsigned i=0;i<64u;++i) {
        if(table[i].words[0]!=singleton || table[i].words[5]==0u)
            continue;
        const std::uintptr_t descriptor=table[i].words[1];
        DWORD header[2]{};
        if(descriptor<0x10000u ||
           !safe_read(reinterpret_cast<const void*>(descriptor),
                      header,sizeof(header)) || header[1]!=11u)
            continue;
        ++out.outer_candidates;
        if(out.outer_candidates==1u) {
            out.outer_slot=static_cast<int>(i);
            // These are the UNVERIFIED halves of the record's Id field,
            // *not* the original loaded bank ID and table index.
            out.theme_bank=static_cast<int>(header[0]>>16);
            out.theme_resource=static_cast<int>(header[0]&0xFFFFu);
            outer_descriptor_address=descriptor;
        }
    }
    if(out.outer_candidates!=1u) {
        out.outer_slot=-1;
        out.theme_bank=-1;
        out.theme_resource=-1;
        return out; // ambiguous or absent Theme: never claim ownership
    }
    out.outer_bank_provenance=inspect_audio_native_bank_origin(
        outer_descriptor_address);
    if(active==1u &&
       out.outer_bank_provenance.bank_id>=0 &&
       out.outer_bank_provenance.resource_index>=0) {
        constexpr std::uintptr_t kThemePlayerCurrentKeyRva=0xB95CC;
        DWORD current_theme_key=0;
        if(safe_read(module+kThemePlayerCurrentKeyRva,
                     &current_theme_key,sizeof(current_theme_key))) {
            const DWORD expected_key=
                (DWORD(out.outer_bank_provenance.bank_id)<<16) |
                DWORD(out.outer_bank_provenance.resource_index);
            out.native_theme_player_key_matches_outer=
                int(current_theme_key==expected_key);
            // 0x457F21 passes the original Theme resource descriptor to
            // 0x459950; 0x45997B compares that same incoming pointer with
            // [0x4B95CC]. Protect against pointer reuse by validating
            // the active type-11 record and loaded BNM origin each time.
            out.native_theme_player_ref_matches_outer=
                int(current_theme_key==
                    static_cast<DWORD>(outer_descriptor_address));
            if(classify_native_ref) {
                DWORD switch_flag=0,pending_target=0;
                if(safe_read(module+kControllerRva+0x0Cu,
                             &switch_flag,sizeof(switch_flag)) &&
                   safe_read(module+kControllerRva+0x44u,
                             &pending_target,sizeof(pending_target)) &&
                   switch_flag<=1u) {
                    out.native_theme_pending_state=int(switch_flag);
                    if(switch_flag==1u && pending_target>=0x10000u) {
                        out.native_pending_target_matches_outer=int(
                            std::uintptr_t(pending_target)==
                            outer_descriptor_address);
                        out.native_pending_target_differs_current=int(
                            pending_target!=current_theme_key);
                    }
                }
                if(current_theme_key==0u)
                    out.native_theme_player_ref_class=0;
                else if(current_theme_key==outer_descriptor_address)
                    out.native_theme_player_ref_class=1;
                else {
                    // Check if the native current player refers to a
                    // *different active* Theme descriptor in this snapshot.
                    // No call to the native player, no pointer written.
                    int other_active_theme=0;
                    for(const auto& entry:table) {
                        if(entry.words[1]!=current_theme_key ||
                           entry.words[5]==0u)continue;
                        DWORD header[2]{};
                        if(safe_read(reinterpret_cast<const void*>(
                                         std::uintptr_t(current_theme_key)),
                                     header,sizeof(header)) &&
                           header[1]==11u) {
                            other_active_theme=1;
                            break;
                        }
                    }
                    if(other_active_theme)
                        out.native_theme_player_ref_class=2;
                    else {
                        DWORD header[2]{};
                        if(!safe_read(reinterpret_cast<const void*>(
                                          std::uintptr_t(current_theme_key)),
                                      header,sizeof(header)))
                            out.native_theme_player_ref_class=5;
                        else if(header[1]==11u) {
                            out.native_theme_player_ref_class=3;
                            // Read-only provenance; one bounded walk of the
                            // originally loaded BNM list, never a bypass.
                            const auto alternative=inspect_audio_native_bank_origin(
                                std::uintptr_t(current_theme_key));
                            out.alternative_ref_bank=alternative.bank_id;
                            out.alternative_ref_index=alternative.resource_index;
                            out.alternative_ref_complete=alternative.list_complete;
                            out.alternative_ref_candidates=alternative.candidates;
                            if(alternative.list_complete==1u &&
                               alternative.candidates==1u &&
                               alternative.bank_id>=0 &&
                               out.outer_bank_provenance.list_complete==1u &&
                               out.outer_bank_provenance.candidates==1u &&
                               out.outer_bank_provenance.bank_id>=0)
                                out.alternative_ref_same_bank=int(
                                    alternative.bank_id==
                                    out.outer_bank_provenance.bank_id);
                        } else
                            out.native_theme_player_ref_class=4;
                    }
                }
            }
        }
    }
    if(active==0u)return out;
    const auto ref=decode_audio_nested_record_ref(nested_ptr,module);
    out.inner_ref_class=ref.pointer_class;
    if(ref.table_index<0)return out;
    out.inner_slot=ref.table_index;
    const auto& inner=table[ref.table_index];
    out.inner_active=unsigned(inner.words[5]!=0u);
    out.inner_transition=unsigned(inner.words[4]!=0u);
    const DWORD inner_handle=inner.words[0];
    if(inner_handle==0u || inner_handle==0xFFFFFFFFu ||
       !out.inner_active || !out.inner_transition)return out;
    for(const auto& record:table)
        if(record.words[0]==inner_handle)
            ++out.inner_driver_matches;
    const std::uintptr_t inner_desc=inner.words[1];
    DWORD inner_header[2]{};
    if(inner_desc<0x10000u ||
       !safe_read(reinterpret_cast<const void*>(inner_desc),
                  inner_header,sizeof(inner_header)) ||
       inner_header[1]!=1u)return out; // SXD sample, not MIDI
    out.inner_bank=static_cast<int>(inner_header[0]>>16);
    out.inner_resource=static_cast<int>(inner_header[0]&0xFFFFu);
    out.inner_bank_provenance=inspect_audio_native_bank_origin(inner_desc);
    out.theme_owned_driver=unsigned(
        argument!=0u && argument==inner_handle &&
        out.inner_driver_matches==1u);
    return out;
}
struct AudioSoundContext {
    int table_index=-1;
    unsigned match_count=0; // A driver pointer may be shared by sound table entries.
    unsigned transport=0;
    unsigned transition=0;
    unsigned active=0;
    unsigned descriptor_matches_play=0;
    unsigned descriptor_words_readable=0;
    unsigned descriptor_words_equal_mask=0;
    unsigned descriptor_volume_byte=256;
    unsigned play_volume_byte=256;
    // ACP_Ray2 SND_tdstBlockResourceMem: Id/eType/eStorage/ucVolume.
    // The first DWORD is a native resource record Id, never a pointer;
    // its two halves need not equal the owning bank and table index.
    int descriptor_bank_group=-1;
    int descriptor_record_index=-1;
    int play_bank_group=-1;
    int play_record_index=-1;
    unsigned descriptor_resource_id_match=0;
    int pause_depth=-1;
};
AudioSoundContext inspect_audio_sound_context(DWORD argument) {
    AudioSoundContext out{};
    auto* module=reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if(!module)return out;
    // No dereference into a dynamic driver and no raw pointer logging.
    const HANDLE process=GetCurrentProcess();
    const auto safe_read=[&](const void* address,void* bytes,SIZE_T size) {
        SIZE_T got=0;
        return ReadProcessMemory(process,address,bytes,size,&got)!=0 && got==size;
    };
    constexpr std::uintptr_t kPauseDepthRva=0xA3CC8; // 0x4A3CC8
    DWORD depth=0;
    if(safe_read(module+kPauseDepthRva,&depth,sizeof(depth)) && depth<=16u)
        out.pause_depth=static_cast<int>(depth);
    constexpr std::uintptr_t kSoundTableRva=0xB8C98; // 0x4B8C98
    constexpr unsigned kSoundTableSlots=64u;
    struct SoundTableRecord { DWORD words[8]; };
    SoundTableRecord entries[kSoundTableSlots]{};
    if(!argument || !safe_read(module+kSoundTableRva,
       entries,sizeof(entries)))return out;
    const DWORD last_descriptor=g_last_transition_play_descriptor.load(
        std::memory_order_acquire);
    for(unsigned i=0;i<kSoundTableSlots;++i) {
        if(entries[i].words[0]!=argument)continue;
        ++out.match_count;
        // Never claim the first matching index is unique. Shared driver
        // handles can represent several game records and must be treated
        // as ambiguous when identifying music versus sound effects.
        if(out.table_index>=0)continue;
        out.table_index=static_cast<int>(i);
        // These fields are read-only observations of the game's own sound
        // table. Their interpretation is not used to change playback.
        out.transition=unsigned(entries[i].words[4]!=0);
        out.active=unsigned(entries[i].words[5]!=0);
        out.descriptor_matches_play=unsigned(last_descriptor!=0u &&
            entries[i].words[1]==last_descriptor &&
            out.transition!=0u);
        // The original game can reuse a driver handle for another sound
        // descriptor. Compare four bounded DWORDs to the play-time snapshot
        // without treating a matching field as proof of soundtrack identity.
        DWORD current_words[4]{};
        const std::uintptr_t desc_addr=
            std::uintptr_t(entries[i].words[1]);
        if(desc_addr>=0x10000u && g_last_transition_desc_readable.load(
                std::memory_order_acquire)!=0u &&
           safe_read(reinterpret_cast<const void*>(desc_addr),
                     current_words,sizeof(current_words))) {
            out.descriptor_words_readable=1u;
            for(unsigned k=0;k<4u;++k)
                if(current_words[k]==g_last_transition_desc_words[k].load(
                        std::memory_order_acquire))
                    out.descriptor_words_equal_mask|=1u<<k;
            // Word 3 includes the native +12 volume byte. A difference
            // in its other three bytes must not be called a volume change.
            out.descriptor_volume_byte=current_words[3]&0xFFu;
            out.play_volume_byte=g_last_transition_desc_words[3].load(
                std::memory_order_acquire)&0xFFu;
            // The original resource ID is a packed bank/record key,
            // as verified against ACP_Ray2 SND_tdstBlockResourceMem and
            // native 0x453F90. Never dereference that ID as an address.
            const DWORD old_id=g_last_transition_desc_words[0].load(
                std::memory_order_acquire);
            const DWORD now_id=current_words[0];
            out.play_bank_group=int(old_id>>16);
            out.play_record_index=int(old_id&0xFFFFu);
            out.descriptor_bank_group=int(now_id>>16);
            out.descriptor_record_index=int(now_id&0xFFFFu);
            out.descriptor_resource_id_match=unsigned(old_id==now_id);
        }
        DWORD type=0;
        const std::uintptr_t desc=std::uintptr_t(entries[i].words[1]);
        if(desc>=0x10000u && safe_read(
            reinterpret_cast<const void*>(desc+4u),&type,sizeof(type)) &&
            type>=1u && type<=2u)
            out.transport=type;
    }
    // Shared handles cannot identify a unique native source descriptor.
    if(out.match_count!=1u) {
        out.descriptor_matches_play=0u;
        out.descriptor_words_readable=0u;
        out.descriptor_words_equal_mask=0u;
        out.descriptor_volume_byte=256u;
        out.play_volume_byte=256u;
        out.descriptor_bank_group=-1;
        out.descriptor_record_index=-1;
        out.play_bank_group=-1;
        out.play_record_index=-1;
        out.descriptor_resource_id_match=0u;
    }
    return out;
}


// The native sound pause dispatcher can be entered either from an in-game
// script (CD script procedure 426/427) or Windows WM_ACTIVATE handling.
// Determine the *executed call path* from original retail-CD return sites,
// not a heuristic based on the Escape key being held. This is a bounded,
// read-only stack snapshot; "unknown" never authorizes a sound bypass.
__declspec(noinline) const char* inspect_audio_pause_origin(
    char* code_rva_preview,SIZE_T preview_capacity,unsigned* scanned_words,
    unsigned* wrapper_returns,unsigned* confirmed_pairs) {
    if(code_rva_preview && preview_capacity)code_rva_preview[0]='\0';
    if(scanned_words)*scanned_words=0;
    if(wrapper_returns)*wrapper_returns=0;
    if(confirmed_pairs)*confirmed_pairs=0;
    const auto* module=reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if(!module)return "unknown";
    auto* stack=reinterpret_cast<const DWORD*>(_AddressOfReturnAddress());
    MEMORY_BASIC_INFORMATION page{};
    if(VirtualQuery(stack,&page,sizeof(page))!=sizeof(page) ||
       page.State!=MEM_COMMIT || (page.Protect&PAGE_GUARD) ||
       (page.Protect&PAGE_NOACCESS))return "unknown";
    const std::uintptr_t start=reinterpret_cast<std::uintptr_t>(stack);
    const std::uintptr_t region_end=
        reinterpret_cast<std::uintptr_t>(page.BaseAddress)+page.RegionSize;
    if(region_end<=start)return "unknown";
    // A 96-DWORD window found no script/activation return site during
    // three verified ESC cycles. Allow 1,024 DWORDs (4 KiB) but never
    // read past the first committed stack region.
    constexpr SIZE_T kMaxStackWords=1024;
    const SIZE_T bytes=region_end-start<sizeof(DWORD)*kMaxStackWords ?
        static_cast<SIZE_T>(region_end-start) : sizeof(DWORD)*kMaxStackWords;
    const SIZE_T count=bytes/sizeof(DWORD);
    if(count==0)return "unknown";
    DWORD words[kMaxStackWords]{};
    SIZE_T got=0;
    if(!ReadProcessMemory(GetCurrentProcess(),stack,words,
                          count*sizeof(DWORD),&got) ||
       got!=count*sizeof(DWORD))return "unknown";
    if(scanned_words)*scanned_words=unsigned(count);
    const auto base=reinterpret_cast<std::uintptr_t>(module);
    // The approved CD's executable .text spans RVA 0x1000..0x9B1D0.
    // Sample only the first four return-address *candidates* as RVAs,
    // once or twice per channel. These are not proof of valid frames.
    constexpr std::uintptr_t kCodeStartRva=0x1000;
    constexpr std::uintptr_t kCodeEndRva=0x9B1D0;
    unsigned preview_count=0;
    SIZE_T preview_used=0;
    // The original CD wrapper at 0x4536D0 calls the global pause
    // dispatcher at 0x4536ED and leaves 0x4536F2 on the stack;
    // the resume wrapper leaves 0x453722. In both original wrappers
    // these returns are directly adjacent to the *outer* caller's
    // script/activation return address. A standalone 0x471E75 left
    // in recycled stack memory must NEVER be accepted as provenance.
    constexpr std::uintptr_t kWrapperPauseReturnRva=0x536F2;
    constexpr std::uintptr_t kWrapperResumeReturnRva=0x53722;
    constexpr std::uintptr_t kScriptPauseReturnRva=0x71E75;
    constexpr std::uintptr_t kScriptResumeReturnRva=0x71E6C;
    constexpr std::uintptr_t kWindowsPauseReturnRva=0x01CA1;
    constexpr std::uintptr_t kWindowsResumeReturnRva=0x01CEE;
    unsigned kind=0; // 1=script pause, 2=script resume,
                     // 3=Windows pause, 4=Windows resume
    unsigned roots=0,pairs=0;
    for(SIZE_T i=0;i<count;++i) {
        const auto v=std::uintptr_t(words[i]);
        if(code_rva_preview && preview_capacity>preview_used+10 &&
           v>=base+kCodeStartRva && v<base+kCodeEndRva &&
           preview_count<4u) {
            const int n=std::snprintf(code_rva_preview+preview_used,
                preview_capacity-preview_used,"%s%05X",
                preview_count ? "," : "",
                unsigned(v-base));
            if(n>0 && SIZE_T(n)<preview_capacity-preview_used) {
                preview_used+=SIZE_T(n);
                ++preview_count;
            }
        }
        unsigned match=0;
        // The second DWORD must be the caller of the verified wrapper.
        // This adjacent pair avoids false positives from old unrelated
        // return addresses in a stack snapshot.
        if(i+1<count && v==base+kWrapperPauseReturnRva) {
            ++roots;
            const auto caller=std::uintptr_t(words[i+1]);
            if(caller==base+kScriptPauseReturnRva)match=1;
            else if(caller==base+kWindowsPauseReturnRva)match=3;
        } else if(i+1<count && v==base+kWrapperResumeReturnRva) {
            ++roots;
            const auto caller=std::uintptr_t(words[i+1]);
            if(caller==base+kScriptResumeReturnRva)match=2;
            else if(caller==base+kWindowsResumeReturnRva)match=4;
        }
        if(match) {
            ++pairs;
            if(kind && kind!=match)kind=5; // conflicting pairs
            else if(!kind)kind=match;
        }
    }
    if(wrapper_returns)*wrapper_returns=roots;
    if(confirmed_pairs)*confirmed_pairs=pairs;
    if(pairs!=1 || kind==5)return pairs>1 ? "ambiguous" : "unknown";
    switch(kind) {
        case 1:return "game-script-pause";
        case 2:return "game-script-resume";
        case 3:return "windows-activation-pause";
        case 4:return "windows-activation-resume";
        default:return "unknown";
    }
}

DWORD __stdcall audio_play_transition_ex(DWORD a,DWORD b,DWORD c,DWORD d,DWORD e) {
    const auto original=reinterpret_cast<AudioPlayTransitionExFn>(
        g_transition_play_original.load(std::memory_order_acquire));
    // The five native arguments and DWORD result are forwarded exactly.
    // Neither music nor SFX identity is assumed from this API alone.
    const DWORD result=original ? original(a,b,c,d,e) : 0xFFFFFFFFu;
    if(result && result!=0xFFFFFFFFu) {
        // The original CD at 0x4582A4 passes the source descriptor
        // to the driver. Record a 16-byte snapshot, not an asserted
        // song ID: a driver handle can outlive its originating source.
        DWORD words[4]{};
        SIZE_T got=0;
        const bool readable=a>=0x10000u && ReadProcessMemory(
            GetCurrentProcess(),reinterpret_cast<const void*>(
                std::uintptr_t(a)),words,sizeof(words),&got)!=0 &&
                got==sizeof(words);
        g_last_transition_desc_readable.store(0u,std::memory_order_release);
        for(unsigned k=0;k<4u;++k)
            g_last_transition_desc_words[k].store(
                readable ? words[k] : 0u,std::memory_order_relaxed);
        g_last_transition_play_descriptor.store(a,std::memory_order_release);
        g_last_transition_play_handle.store(result,std::memory_order_release);
        g_last_transition_desc_readable.store(
            unsigned(readable),std::memory_order_release);
    }
    const unsigned event=g_transition_play_calls.fetch_add(
        1u,std::memory_order_relaxed);
    if(g_log && event<16u) {
        // No raw pointer or sound payload is logged. On the approved
        // CD executable, descriptor+4 is the transport type (1=SXD,
        // 2=MIDI), and descriptor+12 is the native volume byte.
        // The latter is observational metadata, not a music selector.
        struct NativeDesc { DWORD id; DWORD transport; DWORD extra; BYTE volume; };
        NativeDesc desc{};
        SIZE_T got=0;
        const bool readable=a>=0x10000u && ReadProcessMemory(
            GetCurrentProcess(),reinterpret_cast<const void*>(
                std::uintptr_t(a)),&desc,sizeof(desc),&got)!=0 &&
                got==sizeof(desc);
        char line[255]{};
        std::snprintf(line,sizeof(line),
            "RUNTIME-AUDIO-TRANSITION-PLAY: sample=%u handle_valid=%u "
            "descriptor_readable=%u descriptor_transport=%u "
            "descriptor_volume=%d (five args/result forwarded unchanged; "
            "not music-identified)",
            event+1u,unsigned(result && result!=0xFFFFFFFFu),
            unsigned(readable),
            unsigned(readable && desc.transport<=2u ? desc.transport : 0u),
            readable ? int(desc.volume) : -1);
        log_line(line);
    }
    return result;
}

#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
// Verified, opt-in original Theme/SXD music continuation policy. The game keeps ownership of
// the pause depth and both sound-record marks. Rebalancing the observed
// paired Theme/SXD driver callbacks is deliberately experimental, not a
// confirmed contract for every APM backend.
namespace proto=r2fix::esc_proto;
std::atomic<bool> g_proto_enabled{false};
// Explicit, single-INI experiment. Normal class-1 music compensation does
// not consult these flags. The token is a script ESC attempt, NOT an APMMX
// voice creation epoch; every driver call also rechecks native ownership.
std::atomic<bool> g_early_theme_enabled{false};
std::atomic<unsigned> g_early_theme_approved_generation{0};
std::atomic<bool> g_proto_callsites_installed{false};
// Only an ESC script-attempt/session token, incremented when we begin
// a source-confirmed menu Pause wrapper. NOT the original APMMX ADPCM
// record's creation/reinitialization generation. The owner-verified
// 1999 ADPCM allocator can reuse a handle+record without native Stop.
// Do not treat this token as permission for an early synthetic Resume.
std::atomic<unsigned> g_proto_generation{0};
// Purely diagnostic: every observed native SXD Stop callback advances this
// monotonic counter. Unlike the coordinator's generation, it also covers
// Stops outside ESC. It neither classifies music nor gates driver forwarding.
std::atomic<unsigned> g_proto_native_stop_calls{0};
std::atomic<DWORD> g_proto_pending_at{0};
std::mutex g_proto_mutex;
proto::Coordinator g_proto;
thread_local proto::Origin g_proto_origin=proto::Origin::unknown;
// Source-specific feasibility trace for a possible pre-driver ESC bridge.
// Observational only: gather the ORDER and HANDLE cardinality of the
// original driver's callback sequence *before* forwarding every call.
// Do not add bank scanning, logging or memory writes inside the native
// driver callback. A separate pure-C++ policy models possible deferral.
struct ProtoPreDriverProbe {
    bool active=false;
    unsigned callback_count=0;
    unsigned pause_count=0;
    unsigned unrelated_slots=0;
    unsigned other_handle_count=0;
    DWORD first_handle=0;
    unsigned first_slots[4]{99u,99u,99u,99u};
};
thread_local ProtoPreDriverProbe g_proto_predriver_probe{};
std::atomic<unsigned> g_proto_predriver_probe_budget{0};
struct ProtoPreDriverReport {
    bool ready=false;
    ProtoPreDriverProbe probe{};
    DWORD t_ms=0;
    int depth_before=-1;
    int depth_after=-1;
    // Post-wrapper-only read of the original WAVMWbvr transition object's
    // first DWORD. -1=unreadable/not-applicable, 0=other, 1/2/4=tags
    // established by static analysis of owner's hash-pinned DLL.
    // It is NOT a physical voice ID and never authorizes audio calls.
    int transition_type_post_pause=-1;
    // Source-scoped snapshots, captured outside the native driver callbacks.
    // Play/Stop counts include OTHER sounds: any delta disproves a totally
    // quiet interval, but zero alone does not prove the SXD stream is stable.
    unsigned native_stop_before=0;
    unsigned native_stop_after=0;
    unsigned native_play_before=0;
    unsigned native_play_after=0;
};
// Store only a tiny snapshot after the original wrapper. The main menu
// tick emits disk diagnostics AFTER trying native audio compensation.
// Guarded by g_proto_mutex, never held inside a native driver hook.
ProtoPreDriverReport g_proto_predriver_report{};
// One script-sourced ESC opening is expected before its paired Resume.
// If another Pause occurs before that Resume, report ambiguous lifetime
// rather than a misleading zero event count. Never used by audio forwarding.
struct ProtoEscLifetimeStart {
    bool valid=false;
    bool overlap=false;
    DWORD start_tick=0;
    DWORD thread_id=0;
    unsigned generation=0;
    unsigned play_before=0;
    unsigned stop_before=0;
    // Source-paired, sampled *resource provenance*, NOT a driver epoch or
    // music identity. Filled using snapshots the menu tick and existing
    // Theme watcher already gathered; never queried in an audio callback.
    bool sxd_baseline_valid=false;
    int sxd_first_bank=-1;
    int sxd_first_index=-1;
    int sxd_last_bank=-1;
    int sxd_last_index=-1;
    unsigned sxd_samples=0;
    unsigned sxd_changes=0;
    unsigned sxd_unknown=0;
    // Read-only, source-verified type-4 transition OBJECT ref. This is
    // neither an ADPCM voice generation nor permission to send Resume.
    DWORD transition_ref=0;
};
ProtoEscLifetimeStart g_proto_esc_lifetime_start{}; // g_proto_mutex

// Read-only companion to the Pause probe. Inspect the ORIGINAL script-resume
// callback order and actual native forwarding decisions; never decide them
// using this probe. A separate report survives the transition back to idle.
struct ProtoPreDriverResumeProbe {
    bool active=false;
    unsigned callback_count=0;
    unsigned resume_count=0;
    unsigned unrelated_slots=0;
    unsigned other_handle_count=0;
    unsigned forwarded_count=0;
    unsigned suppressed_count=0;
    DWORD first_handle=0;
    unsigned first_slots[4]{99u,99u,99u,99u};
};
thread_local ProtoPreDriverResumeProbe g_proto_predriver_resume_probe{};
std::atomic<unsigned> g_proto_predriver_resume_budget{0};
struct ProtoPreDriverResumeReport {
    bool ready=false;
    ProtoPreDriverResumeProbe probe{};
    DWORD t_ms=0;
    int depth_before=-1;
    int depth_after=-1;
    unsigned phase_before=0;
    unsigned phase_after=0;
    bool lifetime_paired=false;
    bool lifetime_overlap=false;
    DWORD lifetime_elapsed_ms=0;
    unsigned play_between=0;
    unsigned stop_between=0;
    unsigned play_during_resume=0;
    unsigned stop_during_resume=0;
    bool sxd_baseline_valid=false;
    int sxd_first_bank=-1;
    int sxd_first_index=-1;
    int sxd_last_bank=-1;
    int sxd_last_index=-1;
    unsigned sxd_samples=0;
    unsigned sxd_changes=0;
    unsigned sxd_unknown=0;
};
ProtoPreDriverResumeReport g_proto_predriver_resume_report{};

class ProtoScope {
public:
    explicit ProtoScope(proto::Origin origin) noexcept : old_(g_proto_origin) {
        g_proto_origin=origin;
    }
    ~ProtoScope(){g_proto_origin=old_;}
private:
    proto::Origin old_;
};
void proto_log(const char* action,const char* reason="none") {
    if(!g_proto_enabled.load(std::memory_order_acquire) || !g_log)return;
    char msg[215]{};
    unsigned phase=0;
    {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        phase=unsigned(g_proto.phase());
    }
    std::snprintf(msg,sizeof(msg),
#if RAYMAN2FIX_ESC_MUSIC_PROTO
        "RUNTIME-ESC-PROTOTYPE: event=%s phase=%u detail=%s (experimental; original soundtrack only)",
#else
        "RUNTIME-ESC-MUSIC: event=%s phase=%u detail=%s (native Theme/SXD)",
#endif
        action,phase,reason);
    log_line(msg);
}
bool proto_game_read(std::uintptr_t rva,BYTE& out) {
    const auto* module=static_cast<const BYTE*>(
        reinterpret_cast<const void*>(GetModuleHandleW(nullptr)));
    if(!module)return false;
    SIZE_T read=0;
    return ReadProcessMemory(GetCurrentProcess(),module+rva,&out,1,&read)!=0 &&
           read==1 && out<=1;
}
// Bounded, read-only native Theme callback eligibility *flags*.
// Original approved CD 0x4596E0 first checks [0x4B9618], player+0x00
// and player+0x04 before it can call 0x459460 to promote pending +0x44.
// No native callback is invoked, no instrumented driver writes occur.
// These two successive reads are not an atomic engine-state snapshot.
struct ProtoThemeCallbackGuardSnapshot {
    int sampled=0;
    int controller_active=-1;
    int controller4_nonzero=-1;
    int pending=-1;
    int global_nonzero=-1;
    int eligible_from_flags=-1;
};
ProtoThemeCallbackGuardSnapshot proto_sample_theme_callback_guards() {
    ProtoThemeCallbackGuardSnapshot out{};
    if(!g_proto_enabled.load(std::memory_order_acquire) ||
       !g_proto_callsites_installed.load(std::memory_order_acquire))
        return out;
    const auto* base=reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if(!base)return out;
    const auto read=[&](std::uintptr_t rva,void* dst,SIZE_T size) {
        SIZE_T n=0;
        return ReadProcessMemory(GetCurrentProcess(),base+rva,dst,size,&n)!=0 &&
               n==size;
    };
    DWORD a[4]{},b[4]{};
    DWORD global_a=0,global_b=0;
    if(!read(0xB95B8u,a,sizeof(a)) ||
       !read(0xB9618u,&global_a,sizeof(global_a)) ||
       !read(0xB95B8u,b,sizeof(b)) ||
       !read(0xB9618u,&global_b,sizeof(global_b)) ||
       std::memcmp(a,b,sizeof(a))!=0 || global_a!=global_b)return out;
    out.sampled=1;
    out.controller_active=a[0]==0u ? 0 : (a[0]==1u ? 1 : 2);
    out.controller4_nonzero=a[1]==0u ? 0 : 1;
    out.pending=a[3]==0u ? 0 : (a[3]==1u ? 1 : 2);
    out.global_nonzero=global_a==0u ? 0 : 1;
    out.eligible_from_flags=int(
        a[0]==1u && a[1]==0u && global_a==0u && a[3]==1u);
    return out;
}
bool proto_read_depth(DWORD& out) {
    const auto* module=reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if(!module)return false;
    SIZE_T read=0;
    return ReadProcessMemory(GetCurrentProcess(),module+0xA3CC8,
        &out,sizeof(out),&read)!=0 && read==sizeof(out) && out<=16u;
}
proto::Identity proto_identity(DWORD handle,std::uint64_t generation,
                              bool require_current_theme=true) {
    proto::Identity id{};
    if(!handle || handle==0xffffffffu || !generation)return id;
    const bool early_token=require_current_theme &&
        g_early_theme_enabled.load(std::memory_order_acquire) &&
        g_early_theme_approved_generation.load(std::memory_order_acquire)==
           unsigned(generation);
    const auto owner=inspect_audio_theme_owner(handle,early_token);
    const bool early_pending=early_token &&
        r2fix::esc_early_theme::same_pending_theme_owner(
            true,true,owner.theme_owned_driver,
            owner.native_theme_player_ref_class,
            owner.native_theme_pending_state,
            owner.native_pending_target_matches_outer,
            owner.native_pending_target_differs_current,
            owner.alternative_ref_complete,owner.alternative_ref_candidates,
            owner.alternative_ref_same_bank);
    // The native player reference may briefly disagree with the unique
    // Theme/SXD ownership while script pause callbacks are arriving.
    // Record the *candidate* only from the separately hooked script path,
    // but NEVER resume the physical driver without exact live player
    // pointer equality at the later menu-open transition.
    if(owner.theme_owned_driver!=1u ||
       (require_current_theme &&
        owner.native_theme_player_ref_matches_outer!=1 && !early_pending) ||
       owner.outer_bank_provenance.list_complete!=1u ||
       owner.inner_bank_provenance.list_complete!=1u ||
       owner.outer_bank_provenance.candidates!=1u ||
       owner.inner_bank_provenance.candidates!=1u ||
       owner.outer_bank_provenance.bank_id<0 ||
       owner.inner_bank_provenance.bank_id<0 ||
       owner.outer_bank_provenance.resource_index<0 ||
       owner.inner_bank_provenance.resource_index<0)return id;
    id.handle=handle;
    id.native_theme_key=(DWORD(owner.outer_bank_provenance.bank_id)<<16) |
        DWORD(owner.outer_bank_provenance.resource_index);
    id.native_inner_key=(DWORD(owner.inner_bank_provenance.bank_id)<<16) |
        DWORD(owner.inner_bank_provenance.resource_index);
    id.generation=generation;
    return id;
}
// Called on the original game thread, *outside* a native driver hook.
// Every physical operation rechecks the live generation before contacting
// a reused handle. These stdcall functions return void: no success proof.
void proto_dispatch(proto::Dispatch action) {
    if(!action || !g_proto_enabled.load(std::memory_order_acquire))return;
    if(action.count!=2 || !action.handle || !action.generation ||
       !action.native_theme_key || !action.native_inner_key) {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        g_proto.quarantine();
        return;
    }
    const unsigned slot=action.command==proto::Command::pause ? 2u : 3u;
    const auto fn=reinterpret_cast<AudioPauseFn>(
        g_audio_original[slot].load(std::memory_order_acquire));
    if(!fn) {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        g_proto.quarantine();
        return;
    }
    for(unsigned i=0;i<action.count;++i) {
        {
            const std::lock_guard<std::mutex> lock(g_proto_mutex);
            const bool authorized=g_proto.current(action.generation) ||
                (action.command==proto::Command::pause &&
                 g_proto.safety_current(action.generation));
            if(!authorized || g_proto.current_handle()!=action.handle)return;
        }
        const auto live=proto_identity(action.handle,action.generation);
        // The native player can advance from SXD 9:7 to 9:8 while ESC
        // remains open, even when the driver handle is unchanged. The
        // original implementation only tested live.valid(), which could
        // issue a *synthetic safety Pause* to the new music generation.
        if(!live.same_dispatch(action)) {
            {
                const std::lock_guard<std::mutex> lock(g_proto_mutex);
                g_proto.quarantine();
            }
            if(g_log) {
                static unsigned reports=0;
                if(reports<48u) {
                    ++reports;
                    char msg[300]{};
                    BYTE menu=0;
                    const bool known=proto_game_read(0xB9BC8,menu);
                    std::snprintf(msg,sizeof(msg),"RUNTIME-ESC-STREAM-REJECT: command=%u live_valid=%u same_handle=%u same_theme=%u same_inner=%u menu_known=%u menu=%u fg=%u",
                        unsigned(action.command),unsigned(live.valid()),unsigned(live.handle==action.handle),
                        unsigned(live.native_theme_key==action.native_theme_key),
                        unsigned(live.native_inner_key==action.native_inner_key),
                        unsigned(known),unsigned(menu),unsigned(game_window_is_foreground()));
                    log_line(msg);
                }
            }
            proto_log("driver-command-rejected",
                "theme-or-sxd-stream-changed-native-passthrough");
            return;
        }
        fn(action.handle);
    }
    {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        if(action.command==proto::Command::resume)
            g_proto.complete_focus_recovery(action.generation);
    }
    proto_log(action.command==proto::Command::pause ?
        "driver-pause-batch" : "driver-resume-batch","paired-calls=2");
}
void proto_deferred_safety() {
    proto::Dispatch d{};
    {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        d=g_proto.take_safety_pause();
    }
    proto_dispatch(d);
}
using NativeAudioWrapper=void (__cdecl*)();
void proto_call_original(std::uintptr_t rva) {
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    if(!base)return;
    reinterpret_cast<NativeAudioWrapper>(base+rva)();
}
// The exact uploaded WAVMWbvr.dll (SHA256 cd0a0ad0...) dispatches
// PauseTransitionSxd from the first DWORD of its *object pointer*.
// Sample the tag ONLY after the unchanged original script wrapper has
// returned. Never read game/driver memory inside its audio callbacks,
// and never use this value to authorize/suppress native Pause/Resume.
// This diagnostic is bounded by the existing first-16 ESC-source budget.
int proto_read_transition_type_post_wrapper(DWORD object_ref) {
    if(object_ref<0x10000u || object_ref==0xffffffffu)return -1;
    DWORD type=0;
    SIZE_T read=0;
    const bool ok=ReadProcessMemory(
        GetCurrentProcess(),
        reinterpret_cast<const void*>(std::uintptr_t(object_ref)),
        &type,sizeof(type),&read)!=0 && read==sizeof(type);
    if(!ok)return -1;
    return (type==1u || type==2u || type==4u) ? int(type) : 0;
}
// Read ONLY after the original Pause wrapper and the existing menu audio
// decision, on the render thread. Exact original CD source table:
// 64 records of 0x20 bytes at RVA 0xB8C98. The table's +0 reference is
// the original type-1 source argument, not an APMMX physical voice epoch.
// Duplicate two full reads detect some concurrent edits but are NOT atomic
// with the native callback sequence. No source or driver state is modified.
struct ProtoSourceRouteEvidence {
    r2fix::esc_source_alias::Summary direct{};
    r2fix::esc_source_alias::ThemeRouteSummary theme{};
};
ProtoSourceRouteEvidence proto_sample_source_routes_after_menu_tick(
    DWORD transition_object,DWORD old_game_depth) {
    using namespace r2fix::esc_source_alias;
    ProtoSourceRouteEvidence unknown{};
    if(transition_object<0x10000u || transition_object==0xffffffffu ||
       old_game_depth<1u || old_game_depth>16u)return unknown;
    const auto* base=reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if(!base)return unknown;
    RawTable first{},second{};
    const auto read=[&](RawTable& raw) {
        SIZE_T got=0;
        return ReadProcessMemory(GetCurrentProcess(),base+0xB8C98u,
                raw.data(),raw.size(),&got)!=0 && got==raw.size();
    };
    if(!read(first) || !read(second) || first!=second)return unknown;
    ProtoSourceRouteEvidence result{};
    result.direct=summarize(first,true,transition_object,old_game_depth);
    // 0x458070: generic native source type is [[record+4]+4].
    // Only inspect the already snapshotted, currently eligible generic
    // source rows. Repeated reads detect *some* unstable type fields, not
    // a stable origin or record epoch. This is outside audio callbacks.
    std::array<int,kRows> type_tags{};
    type_tags.fill(-1);
    for(std::size_t i=0;i<kRows;++i) {
        const std::size_t begin=i*kStride;
        if(get32(first,begin+0x14u)==0u ||
           get32(first,begin+0x08u)!=0u ||
           get32(first,begin+0x10u)!=0u)continue;
        const DWORD descriptor=get32(first,begin+4u);
        if(descriptor<0x10000u || descriptor>0xfffffff8u)continue;
        DWORD first_tag=0,second_tag=0;
        SIZE_T got=0;
        const auto* addr=reinterpret_cast<const void*>(
            std::uintptr_t(descriptor)+4u);
        if(ReadProcessMemory(GetCurrentProcess(),addr,&first_tag,
                             sizeof(first_tag),&got)==0 ||
           got!=sizeof(first_tag))continue;
        got=0;
        if(ReadProcessMemory(GetCurrentProcess(),addr,&second_tag,
                             sizeof(second_tag),&got)==0 ||
           got!=sizeof(second_tag) || first_tag!=second_tag ||
           first_tag>32u)continue;
        type_tags[i]=int(first_tag);
    }
    result.theme=summarize_theme_routes(first,type_tags,true,old_game_depth);
    return result;
}
// Actual owner-supplied WAVMWbvr.dll dispatches type 4 by reading
// [transition+4] and passing that ADPCM handle to APMMXbvr.dll. The
// owner-supplied APMMXbvr.dll checks [handle] against its 0xE4-stride
// live record pool and writes [record+0x1C]=1 for Pause. This is a
// bounded *post-compensation* snapshot only, NOT a stream identity
// credential. Never retain raw pointers, guess a different DLL
// version, or let this observation gate audio calls.
struct ProtoAdpcmVoiceSnapshot {
    int sampled=0;
    int voice_index=-1;
    int pause=-1;
    int active=-1;
    int other_gate=-1;
    // Native APMMX mode-0/mode-1 global buffer-output positions.
    // Neither is a per-voice stream epoch or a music-only counter.
    DWORD mode0_output=0;
    DWORD mode1_output=0;
};
ProtoAdpcmVoiceSnapshot proto_sample_adpcm_voice_after_dispatch(DWORD ref) {
    ProtoAdpcmVoiceSnapshot out{};
    if(ref<0x10000u || ref==0xffffffffu)return out;
    const auto* wav=reinterpret_cast<const BYTE*>(
        GetModuleHandleW(L"WAVMWbvr.dll"));
    const auto* apm=reinterpret_cast<const BYTE*>(
        GetModuleHandleW(L"APMMXbvr.dll"));
    if(!wav || !apm)return out;
    const auto original=g_audio_original[2u].load(std::memory_order_acquire);
    if(reinterpret_cast<std::uintptr_t>(original)!=
       reinterpret_cast<std::uintptr_t>(wav)+0xC7E0u)return out;
    const auto read=[&](const void* ptr,void* dest,SIZE_T length) {
        SIZE_T got=0;
        return ReadProcessMemory(GetCurrentProcess(),ptr,dest,length,&got)!=0 &&
            got==length;
    };
    const auto verified_pe=[&](const BYTE* module,DWORD time,DWORD size) {
        IMAGE_DOS_HEADER dos{};
        if(!read(module,&dos,sizeof(dos)) ||
           dos.e_magic!=IMAGE_DOS_SIGNATURE ||
           dos.e_lfanew<=0 || dos.e_lfanew>=0x1000)return false;
        IMAGE_NT_HEADERS32 nt{};
        return read(module+dos.e_lfanew,&nt,sizeof(nt)) &&
            nt.Signature==IMAGE_NT_SIGNATURE &&
            nt.FileHeader.Machine==IMAGE_FILE_MACHINE_I386 &&
            nt.FileHeader.TimeDateStamp==time &&
            nt.OptionalHeader.Magic==IMAGE_NT_OPTIONAL_HDR32_MAGIC &&
            nt.OptionalHeader.SizeOfImage==size;
    };
    if(!verified_pe(wav,0x38076FB4u,0x87000u) ||
       !verified_pe(apm,0x38076F98u,0xEE000u))return out;
    constexpr BYTE wav_prefix[]{0x8B,0x4C,0x24,0x04,0x8B,0x01,0x48};
    constexpr BYTE apm_prefix[]{
        0x8B,0x44,0x24,0x04,0x50,0xE8,0xA6,0xDE,0xFF,0xFF,
        0x83,0xC4,0x04,0xC2,0x04,0x00
    };
    BYTE wav_actual[sizeof(wav_prefix)]{};
    BYTE apm_actual[sizeof(apm_prefix)]{};
    if(!read(wav+0xC7E0u,wav_actual,sizeof(wav_actual)) ||
       std::memcmp(wav_actual,wav_prefix,sizeof(wav_prefix))!=0 ||
       !read(apm+0x54D0u,apm_actual,sizeof(apm_actual)) ||
       std::memcmp(apm_actual,apm_prefix,sizeof(apm_prefix))!=0)return out;
    // Verify that the actual WAVMW type-4 pause pointer is bound to
    // this particular APMMX module, not a substitute loaded by the game.
    DWORD delegate=0;
    if(!read(wav+0x26A9Cu,&delegate,sizeof(delegate)) ||
       std::uintptr_t(delegate)!=
           reinterpret_cast<std::uintptr_t>(apm)+0x54D0u)return out;
    DWORD transition[2]{};
    if(!read(reinterpret_cast<const void*>(std::uintptr_t(ref)),
             transition,sizeof(transition)) ||
       transition[0]!=4u || transition[1]<0x10000u ||
       transition[1]==0xffffffffu)return out;
    const DWORD handle=transition[1]; // never retained outside this call
    DWORD record=0;
    DWORD count=0;
    if(!read(reinterpret_cast<const void*>(std::uintptr_t(handle)),
             &record,sizeof(record)) ||
       !read(apm+0x24EC4u,&count,sizeof(count)) ||
       !count || count>30u)return out;
    constexpr std::uintptr_t pool_rva=0xE67D8u;
    constexpr std::uintptr_t record_stride=0xE4u;
    const std::uintptr_t pool=
        reinterpret_cast<std::uintptr_t>(apm)+pool_rva;
    if(std::uintptr_t(record)<pool ||
       std::uintptr_t(record)>=pool+std::uintptr_t(count)*record_stride ||
       (std::uintptr_t(record)-pool)%record_stride!=0u)return out;
    const auto record_address=std::uintptr_t(record);
    DWORD recorded_handle=0,pause=0,active=0,other=0;
    DWORD record_after=0,count_after=0,pause_after=0,active_after=0;
    DWORD mode0_output=0,mode1_output=0;
    if(!read(apm+0xE82A0u,&mode0_output,sizeof(mode0_output)) ||
       !read(apm+0x24ED0u,&mode1_output,sizeof(mode1_output)) ||
       !read(reinterpret_cast<const void*>(record_address+0xD4u),
             &recorded_handle,sizeof(recorded_handle)) ||
       recorded_handle!=handle ||
       !read(reinterpret_cast<const void*>(record_address+0x1Cu),
             &pause,sizeof(pause)) ||
       !read(reinterpret_cast<const void*>(record_address+0x28u),
             &active,sizeof(active)) ||
       !read(reinterpret_cast<const void*>(record_address+0xDCu),
             &other,sizeof(other)) ||
       !read(reinterpret_cast<const void*>(std::uintptr_t(handle)),
             &record_after,sizeof(record_after)) ||
       !read(apm+0x24EC4u,&count_after,sizeof(count_after)) ||
       !read(reinterpret_cast<const void*>(record_address+0x1Cu),
             &pause_after,sizeof(pause_after)) ||
       !read(reinterpret_cast<const void*>(record_address+0x28u),
             &active_after,sizeof(active_after)) ||
       record_after!=record || count_after!=count ||
       pause_after!=pause || active_after!=active)return out;
    // A coherent *sample* cannot rule out ABA (inactive -> reused
    // -> identical handle and slot between the two reads).
    out.sampled=1;
    out.voice_index=int((record_address-pool)/record_stride);
    out.pause=pause==0u ? 0 : (pause==1u ? 1 : 2);
    out.active=active==0u ? 0 : (active==1u ? 1 : 2);
    out.other_gate=other==0u ? 0 : 1;
    out.mode0_output=mode0_output;
    out.mode1_output=mode1_output;
    return out;
}
#ifdef RAYMAN2FIX_BUNDLED_SDL3
bool consume_sdl_pause_delivery() noexcept;
bool consume_sdl_f1_delivery() noexcept;
#endif
void __cdecl proto_script_pause() {
    bool adopted=false;
    DWORD depth_before=0,depth_after=0;
    bool depth_before_ok=false,depth_after_ok=false;
    unsigned native_stop_before=0,native_stop_after=0;
    unsigned native_play_before=0,native_play_after=0;
    int transition_type_post_pause=-1;
    if(g_proto_enabled.load(std::memory_order_acquire)) {
        BYTE menu=0;
        DWORD depth=0;
        // The engine's native pause depth is cumulative. The first
        // menu entered at depth 1, but a subsequent ESC menu in the same
        // session was entered at depth 2 (Nov 14 Wine evidence).
        // A hard-coded ==1 silently disabled all subsequent attempts.
#ifdef RAYMAN2FIX_BUNDLED_SDL3
        const bool pad_pause=consume_sdl_pause_delivery();
        const bool pad_f1=consume_sdl_f1_delivery();
#else
        constexpr bool pad_pause=false;
        constexpr bool pad_f1=false;
#endif
        // World knowledge uses the same verified native script Pause/Resume
        // wrapper as ESC (Learn_30 owner log, normal 10/reflex 0). F1 only
        // admits a provisional candidate; actor, paired callbacks, Theme
        // identity, focus, native Stop and timeout gates remain mandatory.
        const bool f1_source=(GetAsyncKeyState(VK_F1)&0x8000)!=0 || pad_f1;
        const bool candidate=game_window_is_foreground() &&
            (((GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0 || pad_pause) || f1_source) &&
            proto_game_read(0xB9BC8,menu) && menu==0 &&
            proto_read_depth(depth) && depth>=1u && depth<=8u;
        if(candidate) {
            const std::lock_guard<std::mutex> lock(g_proto_mutex);
            adopted=g_proto.begin_script_pause(true,true,true);
            if(adopted) {
                g_proto_generation.fetch_add(1,std::memory_order_acq_rel);
                g_proto_pending_at.store(GetTickCount(),std::memory_order_release);
            }
        }
    }
    // Production early-Theme authorization must never depend on Debug.Log.
    // Keep the opening native callback evidence on every adopted ESC pause;
    // limit only the optional diagnostics to their historic 16 samples.
    const unsigned predriver_sample=g_proto_predriver_probe_budget.fetch_add(
        adopted && g_log ? 1u : 0u,std::memory_order_relaxed);
    const bool predriver_trace=adopted &&
        (g_early_theme_enabled.load(std::memory_order_acquire) ||
         (g_log && predriver_sample<16u));
    if(predriver_trace) {
        depth_before_ok=proto_read_depth(depth_before);
        native_stop_before=g_proto_native_stop_calls.load(std::memory_order_acquire);
        native_play_before=g_transition_play_calls.load(std::memory_order_acquire);
        g_proto_predriver_probe=ProtoPreDriverProbe{};
        g_proto_predriver_probe.active=true;
    }
    {
        ProtoScope scope(proto::Origin::script_pause);
        proto_call_original(0x536D0); // unchanged verified native wrapper
    }
    if(predriver_trace) {
        g_proto_predriver_probe.active=false;
        // No added work inside audio callbacks or before native pause.
        // Both source-specific original calls must have used one object.
        if(g_proto_predriver_probe.pause_count==2u &&
           g_proto_predriver_probe.other_handle_count==0u)
            transition_type_post_pause=proto_read_transition_type_post_wrapper(
                g_proto_predriver_probe.first_handle);
        depth_after_ok=proto_read_depth(depth_after);
        native_stop_after=g_proto_native_stop_calls.load(std::memory_order_acquire);
        native_play_after=g_transition_play_calls.load(std::memory_order_acquire);
    }
    {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        if(predriver_trace) {
            g_proto_predriver_report.ready=true;
            g_proto_predriver_report.probe=g_proto_predriver_probe;
            g_proto_predriver_report.t_ms=DWORD(GetTickCount()-
                g_audio_origin.load(std::memory_order_acquire));
            g_proto_predriver_report.depth_before=
                depth_before_ok ? int(depth_before) : -1;
            g_proto_predriver_report.depth_after=
                depth_after_ok ? int(depth_after) : -1;
            g_proto_predriver_report.native_stop_before=native_stop_before;
            g_proto_predriver_report.native_stop_after=native_stop_after;
            g_proto_predriver_report.native_play_before=native_play_before;
            g_proto_predriver_report.native_play_after=native_play_after;
            g_proto_predriver_report.transition_type_post_pause=
                transition_type_post_pause;
        }
        if(adopted && predriver_trace) {
            const bool overlap=g_proto_esc_lifetime_start.valid;
            g_proto_esc_lifetime_start={
                true,overlap,GetTickCount(),GetCurrentThreadId(),
                g_proto_generation.load(std::memory_order_relaxed),
                native_play_before,native_stop_before
            };
            // This reference comes from the exact observed pair of
            // original PauseTransitionSxd calls AFTER their wrapper.
            // Never retain or infer the underlying ADPCM record's epoch.
            if(!overlap && transition_type_post_pause==4 &&
               g_proto_predriver_probe.pause_count==2u &&
               g_proto_predriver_probe.other_handle_count==0u &&
               g_proto_predriver_probe.first_handle>=0x10000u &&
               g_proto_predriver_probe.first_handle!=0xffffffffu)
                g_proto_esc_lifetime_start.transition_ref=
                    g_proto_predriver_probe.first_handle;
        } else if(g_proto_esc_lifetime_start.valid && !adopted) {
            // An unexpected script-origin Pause breaks unique pairing.
            g_proto_esc_lifetime_start.overlap=true;
        } else if(adopted && !predriver_trace) {
            // Out-of-budget opening: do not pair it with an older sample.
            g_proto_esc_lifetime_start={};
        }
        if(adopted)g_proto.end_script_pause();
        else if(g_proto.phase()==proto::Phase::audible_menu)
            g_proto.quarantine(); // independent nested script pause
    }
    proto_deferred_safety();
    if(adopted) {
        bool pending=false;
        {
            const std::lock_guard<std::mutex> lock(g_proto_mutex);
            pending=g_proto.phase()==proto::Phase::pending_menu;
        }
        proto_log("script-pause-observed",pending ?
            "paired-theme-candidate-ready" :
            "provisional-owner-rejected-native-audio-unchanged");
    }
}
void __cdecl proto_script_resume() {
    // The game retains its ORIGINAL resume wrapper and native driver calls.
    // Passive counters must never delay or authorize an audio operation.
    const bool enabled=g_proto_enabled.load(std::memory_order_acquire);
    const bool eligible=enabled && g_log &&
        g_proto_callsites_installed.load(std::memory_order_acquire);
    const unsigned sample=g_proto_predriver_resume_budget.fetch_add(
        eligible ? 1u : 0u,std::memory_order_relaxed);
    const bool trace=eligible && sample<16u;
    DWORD depth_before=0,depth_after=0;
    bool depth_before_ok=false,depth_after_ok=false;
    unsigned phase_before=0;
    unsigned play_pre=0,stop_pre=0,play_post=0,stop_post=0;
    ProtoEscLifetimeStart lifetime{};
    if(trace) {
        depth_before_ok=proto_read_depth(depth_before);
        play_pre=g_transition_play_calls.load(std::memory_order_acquire);
        stop_pre=g_proto_native_stop_calls.load(std::memory_order_acquire);
        {
            const std::lock_guard<std::mutex> lock(g_proto_mutex);
            phase_before=unsigned(g_proto.phase());
            lifetime=g_proto_esc_lifetime_start;
            g_proto_esc_lifetime_start={}; // never reuse the opener
        }
        g_proto_predriver_resume_probe=ProtoPreDriverResumeProbe{};
        g_proto_predriver_resume_probe.active=true;
    }
    {
        ProtoScope scope(proto::Origin::script_resume);
        proto_call_original(0x53700); // original, unmodified native script wrapper
    }
    if(trace) {
        g_proto_predriver_resume_probe.active=false;
        depth_after_ok=proto_read_depth(depth_after);
        play_post=g_transition_play_calls.load(std::memory_order_acquire);
        stop_post=g_proto_native_stop_calls.load(std::memory_order_acquire);
    } else if(enabled && g_log) {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        g_proto_esc_lifetime_start={}; // exhausted budget: no stale pairing
    }
    if(enabled) {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        g_proto.end_script_resume();
        if(trace) {
            g_proto_predriver_resume_report.ready=true;
            g_proto_predriver_resume_report.probe=g_proto_predriver_resume_probe;
            g_proto_predriver_resume_report.t_ms=DWORD(GetTickCount()-
                g_audio_origin.load(std::memory_order_acquire));
            g_proto_predriver_resume_report.depth_before=
                depth_before_ok ? int(depth_before) : -1;
            g_proto_predriver_resume_report.depth_after=
                depth_after_ok ? int(depth_after) : -1;
            g_proto_predriver_resume_report.phase_before=phase_before;
            g_proto_predriver_resume_report.phase_after=unsigned(g_proto.phase());
            const bool paired=lifetime.valid && !lifetime.overlap &&
                lifetime.thread_id==GetCurrentThreadId() &&
                lifetime.generation==
                    g_proto_generation.load(std::memory_order_relaxed);
            g_proto_predriver_resume_report.lifetime_paired=paired;
            g_proto_predriver_resume_report.lifetime_overlap=lifetime.overlap;
            if(paired) {
                g_proto_predriver_resume_report.lifetime_elapsed_ms=
                    DWORD(GetTickCount()-lifetime.start_tick);
                g_proto_predriver_resume_report.play_between=
                    play_pre-lifetime.play_before;
                g_proto_predriver_resume_report.stop_between=
                    stop_pre-lifetime.stop_before;
                g_proto_predriver_resume_report.play_during_resume=
                    play_post-play_pre;
                g_proto_predriver_resume_report.stop_during_resume=
                    stop_post-stop_pre;
                g_proto_predriver_resume_report.sxd_baseline_valid=
                    lifetime.sxd_baseline_valid;
                g_proto_predriver_resume_report.sxd_first_bank=
                    lifetime.sxd_first_bank;
                g_proto_predriver_resume_report.sxd_first_index=
                    lifetime.sxd_first_index;
                g_proto_predriver_resume_report.sxd_last_bank=
                    lifetime.sxd_last_bank;
                g_proto_predriver_resume_report.sxd_last_index=
                    lifetime.sxd_last_index;
                g_proto_predriver_resume_report.sxd_samples=
                    lifetime.sxd_samples;
                g_proto_predriver_resume_report.sxd_changes=
                    lifetime.sxd_changes;
                g_proto_predriver_resume_report.sxd_unknown=
                    lifetime.sxd_unknown;
            }
        }
    }
    proto_deferred_safety();
    if(enabled && g_log && trace) {
        const DWORD now=GetTickCount();
        const DWORD camera=g_last_camera_tick.load(std::memory_order_relaxed);
        const DWORD native2d=g_last_native_2d_tick.load(std::memory_order_relaxed);
        g_esc_resume_camera_age.store(
            camera ? DWORD(now-camera) : 0xffffffffu,
            std::memory_order_relaxed);
        g_esc_resume_native2d_age.store(
            native2d ? DWORD(now-native2d) : 0xffffffffu,
            std::memory_order_relaxed);
        g_esc_resume_cadence_ready.store(true,std::memory_order_release);
    }
}
// Called ONLY on the render thread, after native menu audio decisions.
// Unlike proto_menu_tick(), this also flushes when the FSM is already idle.
void proto_flush_predriver_resume_report() {
    if(!g_log)return;
    ProtoPreDriverResumeReport report{};
    {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        if(!g_proto_predriver_resume_report.ready)return;
        report=g_proto_predriver_resume_report;
        g_proto_predriver_resume_report.ready=false;
    }
    const auto& probe=report.probe;
    if(g_esc_resume_cadence_ready.exchange(false,std::memory_order_acq_rel)) {
        const DWORD camera=g_esc_resume_camera_age.load(std::memory_order_relaxed);
        const DWORD native2d=g_esc_resume_native2d_age.load(std::memory_order_relaxed);
        char cadence[230]{};
        std::snprintf(cadence,sizeof(cadence),
            "RUNTIME-ESC-POLL-CADENCE: source=script-resume "
            "camera_age_ms=%ld native2d_age_ms=%ld "
            "(deferred to render thread; diagnostic only)",
            camera==0xffffffffu ? -1L : long(camera),
            native2d==0xffffffffu ? -1L : long(native2d));
        log_line(cadence);
    }
    char line[540]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-ESC-PREDRIVER-RESUME: t_ms=%lu callbacks=%u "
        "transition_resumes=%u other_slots=%u different_handles=%u "
        "slots=%u,%u,%u,%u native_forwarded=%u native_suppressed=%u "
        "depth_before=%d depth_after=%d phase_before=%u phase_after=%u "
        "(script-origin read-only resume order; existing audio policy unchanged)",
        static_cast<unsigned long>(report.t_ms),
        probe.callback_count,probe.resume_count,probe.unrelated_slots,
        probe.other_handle_count,
        probe.first_slots[0],probe.first_slots[1],
        probe.first_slots[2],probe.first_slots[3],
        probe.forwarded_count,probe.suppressed_count,
        report.depth_before,report.depth_after,
        report.phase_before,report.phase_after);
    log_line(line);
    // This interval covers the full native menu lifetime, unlike the
    // first-tick WINDOW trace. No zero counts may be interpreted when
    // paired=0 (nested Pause, changed generation, or different thread).
    char lifetime_line[370]{};
    std::snprintf(lifetime_line,sizeof(lifetime_line),
        "RUNTIME-ESC-PREDRIVER-LIFETIME: t_ms=%lu paired=%u overlap=%u "
        "elapsed_ms=%lu play_between=%u stop_between=%u "
        "play_during_resume=%u stop_during_resume=%u "
        "(global observed calls only; unmatched deltas invalid; no audio changes)",
        static_cast<unsigned long>(report.t_ms),
        unsigned(report.lifetime_paired),unsigned(report.lifetime_overlap),
        static_cast<unsigned long>(report.lifetime_elapsed_ms),
        report.play_between,report.stop_between,
        report.play_during_resume,report.stop_during_resume);
    log_line(lifetime_line);
    char resource_line[430]{};
    std::snprintf(resource_line,sizeof(resource_line),
        "RUNTIME-ESC-SXD-LIFETIME: t_ms=%lu paired=%u sampled=%u "
        "first=%d:%d last=%d:%d samples=%u changes=%u unknown=%u "
        "play_between=%u stop_between=%u "
        "(sampled inner-resource provenance, NOT driver lifetime; no audio changes)",
        static_cast<unsigned long>(report.t_ms),
        unsigned(report.lifetime_paired),
        unsigned(report.lifetime_paired && report.sxd_baseline_valid),
        report.sxd_first_bank,report.sxd_first_index,
        report.sxd_last_bank,report.sxd_last_index,
        report.sxd_samples,report.sxd_changes,report.sxd_unknown,
        report.play_between,report.stop_between);
    log_line(resource_line);
    // Original source-paired Resume completed on the game thread.
    // The controller gate snapshot is diagnostic-only and cannot
    // authorize physical driver operations or interpret a callback tick.
    const ProtoThemeCallbackGuardSnapshot close_cb_guards=
        report.lifetime_paired && !report.lifetime_overlap ?
        proto_sample_theme_callback_guards() :
        ProtoThemeCallbackGuardSnapshot{};
    char close_cb_line[320]{};
    std::snprintf(close_cb_line,sizeof(close_cb_line),
        "RUNTIME-ESC-THEME-CALLBACK-GUARDS: stage=close t_ms=%lu "
        "sampled=%d active=%d ctrl4_nonzero=%d pending=%d "
        "global_nonzero=%d eligible_from_flags=%d "
        "(post-original Resume; read-only; not execution proof)",
        static_cast<unsigned long>(report.t_ms),
        close_cb_guards.sampled,close_cb_guards.controller_active,
        close_cb_guards.controller4_nonzero,close_cb_guards.pending,
        close_cb_guards.global_nonzero,close_cb_guards.eligible_from_flags);
    log_line(close_cb_line);
    // This is an additional *observation*, NEVER an extra native
    // TestIsPlaying call (that query can retire the original ADPCM
    // record). Use the transition object just seen by the unmodified
    // native resume callback, after its wrapper and outside all audio
    // callbacks, on the render thread only. The pointer is never
    // persisted; a new allocation may still alias the same pool slot.
    // The ORIGINAL script-resume wrapper restarts ordinary sound
    // effects as well as exactly two calls to the same music transition.
    // The old unrelated_slots==0 filter rejected *every* real owner
    // close (5-20 ordinary resumes) despite a valid same-handle pair.
    // Ignore unrelated SOUND slots for observation only. Still refuse
    // changed/unknown SXD streams, Play/Stop deltas, mismatched handles,
    // incomplete callbacks and overlapping/non-paired script intervals.
    // This gate never authorizes a native Pause/Resume/Stop command.
    const bool source_pair=report.lifetime_paired &&
        !report.lifetime_overlap && report.sxd_baseline_valid &&
        report.sxd_changes==0u && report.sxd_unknown==0u &&
        probe.resume_count==2u && probe.other_handle_count==0u &&
        probe.callback_count==probe.resume_count+probe.unrelated_slots &&
        probe.forwarded_count+probe.suppressed_count==2u &&
        probe.first_handle>=0x10000u &&
        probe.first_handle!=0xffffffffu &&
        report.play_between==0u && report.stop_between==0u &&
        report.play_during_resume==0u && report.stop_during_resume==0u;
    const int transition_type=source_pair ?
        proto_read_transition_type_post_wrapper(probe.first_handle) : -1;
    const ProtoAdpcmVoiceSnapshot adpcm_voice=
        source_pair && transition_type==4 ?
        proto_sample_adpcm_voice_after_dispatch(probe.first_handle) :
        ProtoAdpcmVoiceSnapshot{};
    char voice_line[480]{};
    std::snprintf(voice_line,sizeof(voice_line),
        "RUNTIME-ESC-ADPCM-RESUME: t_ms=%lu paired=%u gate=%u "
        "sampled=%d voice_index=%d paused=%d active=%d "
        "other_gate=%d transition_type=%d "
        "mode0_output=%lu mode1_output=%lu snapshot=post-native-resume "
        "(render-thread read-only, no native TestIsPlaying; "
        "no raw pointers; ABA not excluded; no audio authorization)",
        static_cast<unsigned long>(report.t_ms),
        unsigned(report.lifetime_paired),unsigned(source_pair),
        adpcm_voice.sampled,
        adpcm_voice.voice_index,adpcm_voice.pause,adpcm_voice.active,
        adpcm_voice.other_gate,transition_type,
        static_cast<unsigned long>(adpcm_voice.mode0_output),
        static_cast<unsigned long>(adpcm_voice.mode1_output));
    log_line(voice_line);
}
// Focus is a Win32/Wine activation event, not necessarily visible to
// GetForegroundWindow() on the game's render thread. The renderer can be
// suspended until the window is already foreground again. Record the
// actual guarded, source-specific activation caller whenever it happens.
// Diagnostics only: never use this sample to authorize physical audio.
void proto_focus_trace(const char* event,proto::Dispatch action) {
    if(!g_proto_enabled.load(std::memory_order_acquire) || !g_log)return;
    BYTE engine=0,menu=0;
    DWORD depth=0;
    const bool engine_known=proto_game_read(0x100640,engine);
    const bool menu_known=proto_game_read(0xB9BC8,menu);
    const bool depth_known=proto_read_depth(depth);
    const char* command=action.command==proto::Command::pause ? "pause" :
        action.command==proto::Command::resume ? "resume" : "none";
    char line[320]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-ESC-FOCUS: t_ms=%lu event=%s win32_foreground_pid_matches=%u win32_thread_active=%u engine_paused=%d in_game_menu=%d pause_depth=%d dispatch=%s (source-hook event; Win32 foreground may miss host Alt+Tab)",
        static_cast<unsigned long>(GetTickCount()-
            g_audio_origin.load(std::memory_order_acquire)),
        event,unsigned(game_window_is_foreground()),
        unsigned(GetActiveWindow()!=nullptr),
        engine_known ? int(engine) : -1,menu_known ? int(menu) : -1,
        depth_known ? int(depth) : -1,command);
    log_line(line);
}
void __cdecl proto_focus_pause() {
    {
        ProtoScope scope(proto::Origin::focus_pause);
        proto_call_original(0x536D0);
    }
    proto::Dispatch d{};
    {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        d=g_proto.focus_pause();
    }
    proto_focus_trace("native-focus-pause",d);
    proto_dispatch(d);
    proto_deferred_safety();
}
void __cdecl proto_focus_resume() {
    {
        ProtoScope scope(proto::Origin::focus_resume);
        proto_call_original(0x53700);
    }
    proto::Dispatch d{};
    {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        d=g_proto.focus_resume();
    }
    proto_focus_trace("native-focus-resume",d);
    proto_dispatch(d);
    proto_deferred_safety();
}
void proto_record_pause(DWORD handle) {
    const unsigned generation=g_proto_generation.load(std::memory_order_acquire);
    // Paired pause callbacks establish a provisional Theme/SXD identity.
    // A strong current native player match is mandatory only before any
    // synthetic driver Resume, never while gathering pause evidence.
    const proto::Identity id=proto_identity(handle,generation,false);
    const std::lock_guard<std::mutex> lock(g_proto_mutex);
    g_proto.observe_native_pause(id,id.valid());
}
bool proto_allow_resume(DWORD handle) {
    const std::lock_guard<std::mutex> lock(g_proto_mutex);
    return g_proto.native_resume(handle,g_proto_origin);
}
void proto_record_stop(DWORD handle) {
    // Observe the native Stop before it reaches the original driver. This
    // counter is never read by the audio coordinator and never suppresses
    // or changes a Stop call.
    g_proto_native_stop_calls.fetch_add(1u,std::memory_order_relaxed);
    const std::lock_guard<std::mutex> lock(g_proto_mutex);
    g_proto.native_stop(handle);
}
// The original CD's four independent E8 callers carry source provenance.
// They must all match exact approved instruction bytes or NO caller is
// patched. This code never modifies the on-disk game executable.
struct ProtoCaller {
    std::uintptr_t rva;
    BYTE expected[5];
    NativeAudioWrapper replacement;
};
const ProtoCaller kProtoCallers[4]={
    {0x1C9C,{0xE8,0x2F,0x1A,0x05,0x00},proto_focus_pause},
    {0x1CE9,{0xE8,0x12,0x1A,0x05,0x00},proto_focus_resume},
    {0x71E70,{0xE8,0x5B,0x18,0xFE,0xFF},proto_script_pause},
    {0x71E67,{0xE8,0x94,0x18,0xFE,0xFF},proto_script_resume}
};
bool proto_write_caller(BYTE* at,const BYTE* bytes) {
    DWORD old=0;
    if(!VirtualProtect(at,5,PAGE_EXECUTE_READWRITE,&old))return false;
    std::memcpy(at,bytes,5);
    FlushInstructionCache(GetCurrentProcess(),at,5);
    DWORD unused=0;
    VirtualProtect(at,5,old,&unused);
    return true;
}
void proto_install_callsites() {
    if(!g_proto_enabled.load(std::memory_order_acquire) ||
       g_proto_callsites_installed.load(std::memory_order_acquire))return;
    // Never route native game events to the research adapter until BOTH
    // transition driver callbacks and the two Stop paths are installed.
    // Otherwise an early script pause could acquire an owner that cannot
    // be resumed or retired safely by our explicit bridge.
    for(const unsigned slot: {2u,3u,10u,11u})
        if(!g_audio_original[slot].load(std::memory_order_acquire))
            return;
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if(!base)return;
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<=0 ||
       dos->e_lfanew>=0x1000)return;
    const auto* pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if(pe->Signature!=IMAGE_NT_SIGNATURE ||
       pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
       pe->FileHeader.TimeDateStamp!=kOriginalTimestamp ||
       pe->OptionalHeader.SizeOfImage<0xB9BC9)return;
    BYTE replacement[4][5]{};
    for(unsigned i=0;i<4;++i) {
        const auto& entry=kProtoCallers[i];
        if(std::memcmp(base+entry.rva,entry.expected,5)!=0) {
            proto_log("caller-guard-rejected","original-code-bytes-mismatch");
            return;
        }
        replacement[i][0]=0xE8;
        const auto at=reinterpret_cast<std::intptr_t>(base+entry.rva+5);
        const auto to=reinterpret_cast<std::intptr_t>(entry.replacement);
        const std::int64_t distance=std::int64_t(to)-std::int64_t(at);
        if(distance<INT32_MIN || distance>INT32_MAX) {
            proto_log("caller-guard-rejected","hook-out-of-rel32-range");
            return;
        }
        const std::int32_t relative=static_cast<std::int32_t>(distance);
        std::memcpy(replacement[i]+1,&relative,sizeof(relative));
    }
    unsigned written=0;
    for(unsigned i=0;i<4;++i) {
        if(!proto_write_caller(base+kProtoCallers[i].rva,replacement[i]))break;
        ++written;
    }
    if(written!=4) {
        while(written) {
            --written;
            proto_write_caller(base+kProtoCallers[written].rva,
                               kProtoCallers[written].expected);
        }
        proto_log("caller-guard-rejected","failed-write-rolled-back");
        return;
    }
    g_proto_callsites_installed.store(true,std::memory_order_release);
    proto_log("source-hooks-installed","script-and-win32-focus-separated");
}
bool proto_esc_menu_actor_open();
// One-time, bounded diagnostic for a rejected first music-owner verdict.
// No raw driver pointers are emitted; this never changes authorization.
void proto_log_owner_rejection(DWORD handle,DWORD elapsed_ms,
                               const char* event="rejected") {
    if(!g_log)return;
    const DWORD before=GetTickCount();
    const auto owner=inspect_audio_theme_owner(handle,true);
    char line[850]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-ESC-OWNER-DIAG: event=%s pending_ms=%lu owner_scan_ms=%lu "
        "outer_candidates=%u inner_active=%u inner_transition=%u "
        "inner_driver_matches=%u theme_owned_driver=%u "
        "native_player_ref_match=%d native_player_ref_class=%d "
        "pending_switch_state=%d pending_target_matches_outer=%d "
        "pending_target_differs_current=%d "
        "alt_ref_bank=%d alt_ref_index=%d alt_ref_same_bank=%d "
        "alt_ref_complete=%u alt_ref_candidates=%u "
        "outer_bank_complete=%u "
        "outer_bank_candidates=%u outer_bank=%d outer_index=%d "
        "inner_bank_complete=%u inner_bank_candidates=%u "
        "inner_bank=%d inner_index=%d (bounded read-only; no raw pointers)",
        event,static_cast<unsigned long>(elapsed_ms),
        static_cast<unsigned long>(GetTickCount()-before),
        owner.outer_candidates,owner.inner_active,owner.inner_transition,
        owner.inner_driver_matches,owner.theme_owned_driver,
        owner.native_theme_player_ref_matches_outer,
        owner.native_theme_player_ref_class,
        owner.native_theme_pending_state,
        owner.native_pending_target_matches_outer,
        owner.native_pending_target_differs_current,
        owner.alternative_ref_bank,
        owner.alternative_ref_index,
        owner.alternative_ref_same_bank,
        owner.alternative_ref_complete,
        owner.alternative_ref_candidates,
        owner.outer_bank_provenance.list_complete,
        owner.outer_bank_provenance.candidates,
        owner.outer_bank_provenance.bank_id,
        owner.outer_bank_provenance.resource_index,
        owner.inner_bank_provenance.list_complete,
        owner.inner_bank_provenance.candidates,
        owner.inner_bank_provenance.bank_id,
        owner.inner_bank_provenance.resource_index);
    log_line(line);
}
// Observe early Theme controller and SXD ownership changes on the game's
// render thread. Every 40ms, sample cheap original controller fields and
// the 64 small native sound records. Track both Theme and SXD DESCRIPTOR
// references: the nested record pointer can remain constant while its
// active resource changes. Ignore menu-only toggles to preserve the
// 24-event budget for actual music transitions in the first 120 seconds.
// Full bank provenance runs *only* on a music-state change.
// No audio driver call, patch or mutable game state.
// Only annotate an already sampled source-specific ESC lifetime. The
// owner provenance was read by other existing diagnostics, outside driver
// callbacks and after the current compensation decisions. No call here
// may authorize or veto a Pause, Resume, or Stop.
void proto_note_sampled_sxd(const AudioThemeOwnerContext& owner,
                           bool menu_visible) {
    if(!menu_visible || !g_log)return;
    const bool known=owner.inner_active==1u &&
        owner.inner_transition==1u &&
        owner.inner_bank_provenance.list_complete==1u &&
        owner.inner_bank_provenance.candidates==1u &&
        owner.inner_bank_provenance.bank_id>=0 &&
        owner.inner_bank_provenance.resource_index>=0;
    const std::lock_guard<std::mutex> lock(g_proto_mutex);
    auto& sample=g_proto_esc_lifetime_start;
    if(!sample.valid || sample.overlap)return;
    if(!known) {
        ++sample.sxd_unknown;
        return;
    }
    const int bank=owner.inner_bank_provenance.bank_id;
    const int index=owner.inner_bank_provenance.resource_index;
    if(!sample.sxd_baseline_valid) {
        sample.sxd_baseline_valid=true;
        sample.sxd_first_bank=bank;
        sample.sxd_first_index=index;
    } else if(sample.sxd_last_bank!=bank || sample.sxd_last_index!=index) {
        ++sample.sxd_changes;
    }
    sample.sxd_last_bank=bank;
    sample.sxd_last_index=index;
    ++sample.sxd_samples;
}
void proto_theme_transition_watch_tick() {
    if(!g_proto_callsites_installed.load(std::memory_order_acquire) ||
       !g_proto_enabled.load(std::memory_order_acquire) || !g_log)return;
    static proto::ThemeRefWatchPolicy watch;
    static DWORD last_sample=0;
    const DWORD now=GetTickCount();
    const DWORD origin=g_audio_origin.load(std::memory_order_acquire);
    if(!origin || DWORD(now-origin)>proto::ThemeRefWatchPolicy::kWindowMs)
        return;
    if(last_sample && DWORD(now-last_sample)<40u)return;
    last_sample=now;
    const auto* module=reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if(!module)return;
    const auto read_native=[&](std::uintptr_t rva,void* data,SIZE_T size) {
        SIZE_T bytes=0;
        return ReadProcessMemory(GetCurrentProcess(),module+rva,
                                 data,size,&bytes)!=0 && bytes==size;
    };
    DWORD controller_words[6]{}; // +0x00 active, +0x0C state, +0x14 Theme ref
    DWORD nested=0;
    BYTE menu=0;
    // One small read of the original 64 x 32 byte sound-record table.
    // A Theme or SXD descriptor may change *within* the same record:
    // controller pointer and nested record pointer alone missed this
    // transition in the owner's 14:30 Wine endurance trace.
    struct NativeSoundRecord { DWORD words[8]; };
    NativeSoundRecord records[64]{};
    if(!read_native(0xB95B8,controller_words,sizeof(controller_words)) ||
       !read_native(0xB95E8,&nested,sizeof(nested)) ||
       !read_native(0xB8C98,records,sizeof(records)) ||
       !proto_game_read(0xB9BC8,menu))return;
    const DWORD singleton=static_cast<DWORD>(
        reinterpret_cast<std::uintptr_t>(module)+0xB95B8);
    DWORD outer_descriptor=0;
    unsigned outer_matches=0;
    for(const auto& record:records) {
        if(record.words[0]!=singleton || record.words[5]==0u)continue;
        ++outer_matches;
        if(outer_matches==1u)outer_descriptor=record.words[1];
    }
    if(outer_matches!=1u)outer_descriptor=0;
    DWORD inner_descriptor=0;
    const auto ref=decode_audio_nested_record_ref(nested,module);
    if(ref.table_index>=0) {
        const auto& record=records[ref.table_index];
        if(record.words[5]!=0u)inner_descriptor=record.words[1];
    }
    const proto::ThemeRefWatchInput snapshot{
        controller_words[0],controller_words[3],controller_words[5],
        nested,outer_descriptor,inner_descriptor,menu
    };
    if(!watch.observe(snapshot,DWORD(now-origin)))return;

    // The native descriptor is only classified in this diagnostic branch.
    // Passing 0 deliberately prevents an unproven driver-owner assertion.
    const auto owner=inspect_audio_theme_owner(0,true);
    // This is a change-triggered sample, not continuous surveillance.
    // A missing transition cannot be taken as proof that the stream stood still.
    proto_note_sampled_sxd(owner,menu!=0u);
    char line[760]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-ESC-THEME-WATCH: seq=%u t_ms=%lu menu=%u active=%lu "
        "controller_field0c=%lu ref_class=%d ref_match=%d "
        "pending_switch_state=%d pending_target_matches_outer=%d "
        "pending_target_differs_current=%d "
        "outer_candidates=%u outer_bank=%d outer_index=%d "
        "inner_active=%u inner_transition=%u inner_bank=%d inner_index=%d "
        "alt_bank=%d alt_index=%d alt_same_bank=%d "
        "outer_complete=%u inner_complete=%u alt_complete=%u "
        "(read-only bounded controller-change sample; no raw pointers)",
        watch.events(),static_cast<unsigned long>(now-origin),
        unsigned(menu),static_cast<unsigned long>(controller_words[0]),
        static_cast<unsigned long>(controller_words[3]),
        owner.native_theme_player_ref_class,
        owner.native_theme_player_ref_matches_outer,
        owner.native_theme_pending_state,
        owner.native_pending_target_matches_outer,
        owner.native_pending_target_differs_current,
        owner.outer_candidates,
        owner.outer_bank_provenance.bank_id,
        owner.outer_bank_provenance.resource_index,
        owner.inner_active,owner.inner_transition,
        owner.inner_bank_provenance.bank_id,
        owner.inner_bank_provenance.resource_index,
        owner.alternative_ref_bank,owner.alternative_ref_index,
        owner.alternative_ref_same_bank,
        owner.outer_bank_provenance.list_complete,
        owner.inner_bank_provenance.list_complete,
        owner.alternative_ref_complete);
    log_line(line);
}
// Diagnostic only. The FIRST ESC menus can be inside a pending Theme
// handoff: the original current descriptor is stale while the +0x44
// target already matches the 9:5 sound table. This observer samples the
// original ADPCM paused/active bits for the source-qualified transition
// object *after* the usual menu compensation decision and without any
// original audio-driver function call. A matching pool ordinal across
// samples is NOT a voice epoch; Stop may retire/compact the pool.
void proto_pending_voice_observe_tick() {
    if(!g_log ||
       !g_proto_enabled.load(std::memory_order_acquire) ||
       !g_proto_callsites_installed.load(std::memory_order_acquire))
        return;
    DWORD object_ref=0;
    unsigned generation=0;
    bool overlapped=false;
    DWORD source_thread=0;
    {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        const auto& lifetime=g_proto_esc_lifetime_start;
        if(!lifetime.valid)return;
        object_ref=lifetime.transition_ref;
        generation=lifetime.generation;
        overlapped=lifetime.overlap;
        source_thread=lifetime.thread_id;
    }
    if(!object_ref || !generation || overlapped ||
       source_thread!=GetCurrentThreadId())return;

    // 750 ms cadence and 8 snapshots per source-qualified ESC opening;
    // never flood disk during multi-minute pauses. This is ALWAYS after
    // proto_menu_tick's time-sensitive original/compensated audio path.
    static unsigned last_generation=0,per_open=0,total=0;
    static DWORD last_tick=0;
    if(total>=40u)return;
    const DWORD now=GetTickCount();
    if(generation!=last_generation) {
        last_generation=generation;
        per_open=0;
        last_tick=0;
    }
    if(per_open>=8u || (last_tick && DWORD(now-last_tick)<750u))
        return;
    BYTE menu=0;
    if(!proto_game_read(0xB9BC8,menu) || menu==0u)return;
    last_tick=now;
    ++per_open;
    ++total;

    const auto owner=inspect_audio_theme_owner(object_ref,true);
    const int transition_type=
        proto_read_transition_type_post_wrapper(object_ref);
    const auto voice=transition_type==4 ?
        proto_sample_adpcm_voice_after_dispatch(object_ref) :
        ProtoAdpcmVoiceSnapshot{};
    const unsigned stopped=g_proto_native_stop_calls.load(
        std::memory_order_acquire);
    const unsigned played=g_transition_play_calls.load(
        std::memory_order_acquire);
    char line[520]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-ESC-PENDING-VOICE: generation=%u sample=%u "
        "t_ms=%lu menu=1 ref_class=%d pending=%d pending_matches_outer=%d "
        "transition_type=%d sampled=%d voice_index=%d paused=%d active=%d "
        "other_gate=%d native_play_count=%u native_stop_count=%u "
        "mode0_output=%lu mode1_output=%lu "
        "(source-paired read-only; pool reuse possible; NOT a voice epoch, "
        "no TestIsPlaying and no audio authorization)",
        generation,per_open,
        static_cast<unsigned long>(DWORD(now-
            g_audio_origin.load(std::memory_order_acquire))),
        owner.native_theme_player_ref_class,
        owner.native_theme_pending_state,
        owner.native_pending_target_matches_outer,
        transition_type,voice.sampled,voice.voice_index,
        voice.pause,voice.active,voice.other_gate,
        played,stopped,
        static_cast<unsigned long>(voice.mode0_output),
        static_cast<unsigned long>(voice.mode1_output));
    log_line(line);
}
void proto_menu_tick() {
    if(!g_proto_callsites_installed.load(std::memory_order_acquire))return;
    // Only the original render-thread camera callback invokes this poll.
    // Log one post-decision sample per pending window so 4:3 Wine tests can
    // distinguish an early native Theme handoff from a missed menu tick.
    static DWORD first_logged_pending_at=0;
    // The full bank/actor scan is bounded but nontrivial; keep the 75ms
    // safety cadence outside pending transitions. During an ESC opening,
    // a cheap menu-byte check removes up to 75ms of avoidable audible
    // silence before the two native ResumeTransitionSxd calls.
    static DWORD last_probe=0;
    const DWORD now=GetTickCount();
    if(last_probe && DWORD(now-last_probe)<75u) {
        bool pending=false;
        {
            const std::lock_guard<std::mutex> lock(g_proto_mutex);
            pending=g_proto.phase()==proto::Phase::pending_menu;
        }
        if(!pending)return;
        BYTE menu_quick=0;
        if(proto_game_read(0xB9BC8,menu_quick) && menu_quick==0u)
            return; // no expensive bank scan while awaiting native UI
    }
    last_probe=now;
    proto::Phase phase=proto::Phase::idle;
    DWORD started=0;
    std::uint32_t handle=0;
    std::uint64_t generation=0;
    {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        phase=g_proto.phase();
        handle=g_proto.current_handle();
        generation=g_proto_generation.load(std::memory_order_relaxed);
        started=g_proto_pending_at.load(std::memory_order_relaxed);
    }
    if(phase==proto::Phase::idle) {
        // A rejected provisional pair clears the coordinator before its
        // first render tick. Preserve the bounded opening report instead
        // of silently losing the evidence. Never authorize compensation.
        ProtoPreDriverReport rejected{};
        {
            const std::lock_guard<std::mutex> lock(g_proto_mutex);
            if(g_proto_predriver_report.ready) {
                rejected=g_proto_predriver_report;
                g_proto_predriver_report.ready=false;
            }
        }
        if(g_log && rejected.ready &&
           g_proto_predriver_probe_budget.load(std::memory_order_relaxed)<=16u) {
            const auto& probe=rejected.probe;
            const auto owner=inspect_audio_theme_owner(probe.first_handle,true);
            char line[520]{};
            std::snprintf(line,sizeof(line),
                "RUNTIME-ESC-REJECTED-OPEN: t_ms=%lu callbacks=%u pauses=%u other_slots=%u other_handles=%u depth=%d->%d transition_type=%d owner_driver=%u outer_candidates=%u ref_class=%d ref_match=%d outer_complete=%u outer_candidates_bank=%u outer_bank=%d outer_index=%d inner_complete=%u inner_candidates_bank=%u inner_bank=%d inner_index=%d (post-wrapper read-only; no audio authorization)",
                static_cast<unsigned long>(rejected.t_ms),
                probe.callback_count,probe.pause_count,probe.unrelated_slots,
                probe.other_handle_count,rejected.depth_before,rejected.depth_after,
                rejected.transition_type_post_pause,owner.theme_owned_driver,
                owner.outer_candidates,owner.native_theme_player_ref_class,
                owner.native_theme_player_ref_matches_outer,
                owner.outer_bank_provenance.list_complete,owner.outer_bank_provenance.candidates,
                owner.outer_bank_provenance.bank_id,owner.outer_bank_provenance.resource_index,
                owner.inner_bank_provenance.list_complete,owner.inner_bank_provenance.candidates,
                owner.inner_bank_provenance.bank_id,owner.inner_bank_provenance.resource_index);
            log_line(line);
        }
        return;
    }
    if(phase==proto::Phase::pending_menu &&
       DWORD(GetTickCount()-started)>1500u) {
        BYTE expired_menu=0;
        const bool expired_known=proto_game_read(0xB9BC8,expired_menu);
        {
            const std::lock_guard<std::mutex> lock(g_proto_mutex);
            if(g_proto.phase()==proto::Phase::pending_menu)g_proto.reset();
        }
        // Timeout is already a native-audio passthrough; never extend the
        // deadline or issue an extra Pause/Resume based on this observation.
        if(g_log) {
            char line[245]{};
            std::snprintf(line,sizeof(line),
                "RUNTIME-ESC-MENU-POLL: stage=pending-timeout elapsed_ms=%lu "
                "menu_known=%u menu=%u (render-thread; no audio changes)",
                static_cast<unsigned long>(DWORD(GetTickCount()-started)),
                unsigned(expired_known),unsigned(expired_menu));
            log_line(line);
        }
        return;
    }
    BYTE menu=0;
    const bool known=proto_game_read(0xB9BC8,menu);
    // The generic menu byte is NOT ESC-specific. This is a second
    // independent observation of the live actor YAM_GenMenuMap_I1
    // whose appearance at ESC was confirmed in the owner's Nov 14 log.
    // Only inspect it once on the pending->menu-open transition.
    const DWORD verify_start=GetTickCount();
    const bool actor_ok=!(phase==proto::Phase::pending_menu &&
                          known && menu!=0) ||
                         proto_esc_menu_actor_open();
    bool early_probe_attempted=false,early_probe_allowed=false;
    int early_ref_class=-1,early_pending_state=-1;
    unsigned early_pause_count=0;
    // This source-proven pending-Theme path never runs in the strict
    // class-1 path. Do not touch the original script Pause wrapper or
    // defer native audio callbacks. A *post-wrapper*, render-thread
    // observation may approve one narrowly sourced Resume decision.
    if(g_early_theme_enabled.load(std::memory_order_acquire) &&
       phase==proto::Phase::pending_menu && started &&
       known && menu!=0 && actor_ok && game_window_is_foreground() &&
       g_early_theme_approved_generation.load(
           std::memory_order_acquire)!=unsigned(generation)) {
        early_probe_attempted=true;
        ProtoPreDriverReport opening{};
        {
            const std::lock_guard<std::mutex> lock(g_proto_mutex);
            if(g_proto_predriver_report.ready)
                opening=g_proto_predriver_report;
        }
        const auto owner=inspect_audio_theme_owner(handle,true);
        early_ref_class=owner.native_theme_player_ref_class;
        early_pending_state=owner.native_theme_pending_state;
        early_pause_count=opening.probe.pause_count;
        r2fix::esc_early_theme::Evidence ev{};
        ev.experimental_enabled=true;
        ev.pending_menu=true;
        ev.foreground=true;
        ev.menu_open=true;
        ev.esc_actor_open=actor_ok;
        ev.pending_age_ms=DWORD(GetTickCount()-started);
        ev.pause_callbacks=opening.probe.pause_count;
        ev.other_callbacks=opening.probe.unrelated_slots;
        ev.different_handles=opening.probe.other_handle_count;
        ev.transition_type=opening.transition_type_post_pause;
        ev.depth_before=opening.depth_before;
        ev.depth_after=opening.depth_after;
        ev.global_play_stop_stable=opening.ready &&
            opening.native_stop_before==opening.native_stop_after &&
            opening.native_play_before==opening.native_play_after &&
            opening.native_stop_after==
              g_proto_native_stop_calls.load(std::memory_order_acquire) &&
            opening.native_play_after==
              g_transition_play_calls.load(std::memory_order_acquire);
        ev.owner_driver=owner.theme_owned_driver;
        ev.native_ref_class=owner.native_theme_player_ref_class;
        ev.native_pending_state=owner.native_theme_pending_state;
        ev.native_target_matches_outer=
            owner.native_pending_target_matches_outer;
        ev.native_target_differs_current=
            owner.native_pending_target_differs_current;
        ev.alternate_complete=owner.alternative_ref_complete;
        ev.alternate_candidates=owner.alternative_ref_candidates;
        ev.alternate_same_bank=owner.alternative_ref_same_bank;
        ev.outer_complete=owner.outer_bank_provenance.list_complete;
        ev.inner_complete=owner.inner_bank_provenance.list_complete;
        ev.outer_candidates=owner.outer_bank_provenance.candidates;
        ev.inner_candidates=owner.inner_bank_provenance.candidates;
        if(opening.ready && opening.probe.pause_count==2 &&
           opening.probe.other_handle_count==0 &&
           opening.probe.first_handle==handle &&
           opening.depth_before>=1 && opening.depth_before<=16) {
            const auto routes=proto_sample_source_routes_after_menu_tick(
                handle,DWORD(opening.depth_before));
            ev.direct_snapshot=routes.direct.sampled;
            ev.direct_refs=routes.direct.same_ref;
            ev.direct_candidates=routes.direct.transition_candidate;
            ev.direct_stamped=routes.direct.stamped_candidate;
            ev.theme_snapshot=routes.theme.sampled;
            ev.type11_sources=routes.theme.theme_type11;
            ev.type11_stamped=routes.theme.theme_stamped;
            ev.unknown_types=routes.theme.unknown_class;
            if(opening.transition_type_post_pause==4) {
                const auto voice=proto_sample_adpcm_voice_after_dispatch(handle);
                ev.original_adpcm_voice_sampled=voice.sampled!=0;
                ev.voice_active=voice.active;
                ev.voice_paused=voice.pause;
                ev.voice_other_gate=voice.other_gate;
            }
        }
        early_probe_allowed=
            r2fix::esc_early_theme::can_try_pending_theme_resume(ev);
        if(early_probe_allowed)
            g_early_theme_approved_generation.store(
                unsigned(generation),std::memory_order_release);
    }
    const proto::Identity live=actor_ok ?
        proto_identity(handle,generation) : proto::Identity{};
    const DWORD verify_ms=DWORD(GetTickCount()-verify_start);
    proto::Dispatch action{};
    bool current=false;
    {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        // Do not confuse "valid live music" with "the SAME music" that
        // owns our two previously observed PauseTransitionSxd calls.
        current=actor_ok && g_proto.owner_same(live);
        action=g_proto.menu_tick(known && actor_ok,menu!=0,
                                 game_window_is_foreground(),current);
    }
    // NEVER synchronously write the menu verdict BEFORE the native audio
    // compensation: CreateFile/WriteFile/CloseHandle on Wine can make the
    // brief original pause audible. The verdict is diagnostic only.
    const DWORD dispatch_start=GetTickCount();
    proto_dispatch(action);
    proto_deferred_safety();
    const DWORD dispatch_ms=DWORD(GetTickCount()-dispatch_start);
    if(early_probe_attempted && g_log) {
        char line[275]{};
        std::snprintf(line,sizeof(line),
            "RUNTIME-ESC-EARLY-THEME: verdict=%s age_ms=%lu "
            "native_ref_class=%d pending_state=%d "
            "native_pauses=%u current_theme=%u compensated=%u "
            "(single music INI; original Pause callbacks unchanged)",
            early_probe_allowed?"eligible":"refused",
            static_cast<unsigned long>(DWORD(GetTickCount()-started)),
            early_ref_class,early_pending_state,early_pause_count,
            unsigned(current),
            unsigned(action.command==proto::Command::resume));
        log_line(line);
    }
    // Never emit this diagnostic before the possible physical compensation:
    // file I/O at this point can otherwise cause audible Wine pauses.
    if(g_log && phase==proto::Phase::pending_menu && started &&
       first_logged_pending_at!=started) {
        first_logged_pending_at=started;
        char line[270]{};
        std::snprintf(line,sizeof(line),
            "RUNTIME-ESC-MENU-POLL: stage=first-render-sample "
            "elapsed_ms=%lu menu_known=%u menu=%u actor_ok=%u "
            "current_theme=%u (post-dispatch; no audio changes)",
            static_cast<unsigned long>(DWORD(GetTickCount()-started)),
            unsigned(known),unsigned(menu),unsigned(actor_ok),
            unsigned(current));
        log_line(line);
    }
    // Consume diagnostics only AFTER the critical audio compensation path.
    // Callback telemetry was gathered before original driver forwarding,
    // but no native audio callback has ever been delayed by its file I/O.
    ProtoPreDriverReport report{};
    {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        if(g_proto_predriver_report.ready) {
            report=g_proto_predriver_report;
            g_proto_predriver_report.ready=false;
        }
    }
    if(report.ready && g_log &&
       g_proto_predriver_probe_budget.load(std::memory_order_relaxed)<=16u) {
        const auto& probe=report.probe;
        // Run the nontrivial read-only check AFTER current native audio
        // compensation, never in the original wrapper's critical path.
        // Early rejected menus have not been compensated; accepted
        // menus may already be resumed at this observation point.
        const auto adpcm_voice=
            report.transition_type_post_pause==4 &&
            probe.pause_count==2u && probe.other_handle_count==0u ?
            proto_sample_adpcm_voice_after_dispatch(probe.first_handle) :
            ProtoAdpcmVoiceSnapshot{};
        const auto owner=inspect_audio_theme_owner(probe.first_handle,true);
        // Use the source-verified opening snapshot as the baseline;
        // watch-only sampling could otherwise miss the first menu interval.
        proto_note_sampled_sxd(owner,known && menu!=0 && actor_ok);
        char line[590]{};
        std::snprintf(line,sizeof(line),
            "RUNTIME-ESC-PREDRIVER-GATE: t_ms=%lu callbacks=%u "
            "transition_pauses=%u other_slots=%u different_handles=%u "
            "slots=%u,%u,%u,%u depth_before=%d depth_after=%d "
            "owner_driver=%u outer_candidates=%u native_ref_class=%d "
            "native_ref_match=%d outer_bank=%d outer_index=%d "
            "inner_bank=%d inner_index=%d "
            "transition_type_post_pause=%d "
            "(script-origin read-only pre-driver order; all native calls forwarded)",
            static_cast<unsigned long>(report.t_ms),
            probe.callback_count,probe.pause_count,probe.unrelated_slots,
            probe.other_handle_count,
            probe.first_slots[0],probe.first_slots[1],
            probe.first_slots[2],probe.first_slots[3],
            report.depth_before,report.depth_after,
            owner.theme_owned_driver,owner.outer_candidates,
            owner.native_theme_player_ref_class,
            owner.native_theme_player_ref_matches_outer,
            owner.outer_bank_provenance.bank_id,
            owner.outer_bank_provenance.resource_index,
            owner.inner_bank_provenance.bank_id,
            owner.inner_bank_provenance.resource_index,
            report.transition_type_post_pause);
        log_line(line);
        // Bounded source-table cross-check: does the original 64-slot
        // table currently contain one or several entries pointing to the
        // driver argument observed in the *already forwarded* native pair?
        // Never interpret a post-wrapper stamp or pointer equality as
        // proof that those source entries actually executed or that an
        // ADPCM record's physical epoch survived the menu.
        const auto route_evidence=
            report.depth_before>=1 && report.transition_type_post_pause==4 &&
            probe.pause_count==2u && probe.other_handle_count==0u ?
            proto_sample_source_routes_after_menu_tick(
                probe.first_handle,DWORD(report.depth_before)) :
            ProtoSourceRouteEvidence{};
        const auto& alias=route_evidence.direct;
        const auto& theme_routes=route_evidence.theme;
        char alias_line[380]{};
        std::snprintf(alias_line,sizeof(alias_line),
            "RUNTIME-ESC-SOURCE-ALIAS: snapshot=%u same_ref=%u "
            "transition_candidates=%u depth_stamped=%u "
            "indices=%d,%d,%d,%d depth_before=%d "
            "(post-wrapper double-read; not callback or physical voice proof)",
            unsigned(alias.sampled),alias.same_ref,
            alias.transition_candidate,alias.stamped_candidate,
            alias.indices[0],alias.indices[1],
            alias.indices[2],alias.indices[3],report.depth_before);
        log_line(alias_line);
        // A matching direct source ref is not the full native callback
        // count: original Theme type 11 has its own generic source and
        // delegates the Pause to the active nested SXD record. This line
        // discriminates those source classes without attributing calls.
        char route_line[340]{};
        std::snprintf(route_line,sizeof(route_line),
            "RUNTIME-ESC-SOURCE-ROUTES: snapshot=%u generic=%u "
            "type11=%u type11_stamped=%u unknown_types=%u "
            "indices=%d,%d,%d,%d "
            "(post-wrapper type tags; no native dispatch or epoch proof)",
            unsigned(theme_routes.sampled),theme_routes.generic_candidate,
            theme_routes.theme_type11,theme_routes.theme_stamped,
            theme_routes.unknown_class,
            theme_routes.indices[0],theme_routes.indices[1],
            theme_routes.indices[2],theme_routes.indices[3]);
        log_line(route_line);
        // Only compare the ORIGINAL controller gate values after
        // the native Pause and all existing synthetic safety decisions.
        // Eligible flags are never permission to issue a music command.
        const ProtoThemeCallbackGuardSnapshot cb_guards=
            owner.theme_owned_driver==1u &&
            report.transition_type_post_pause==4 ?
            proto_sample_theme_callback_guards() :
            ProtoThemeCallbackGuardSnapshot{};
        char cb_guard_line[320]{};
        std::snprintf(cb_guard_line,sizeof(cb_guard_line),
            "RUNTIME-ESC-THEME-CALLBACK-GUARDS: stage=open t_ms=%lu "
            "sampled=%d active=%d ctrl4_nonzero=%d pending=%d "
            "global_nonzero=%d eligible_from_flags=%d "
            "(original CD callback guards; read-only; not execution proof)",
            static_cast<unsigned long>(report.t_ms),
            cb_guards.sampled,cb_guards.controller_active,
            cb_guards.controller4_nonzero,cb_guards.pending,
            cb_guards.global_nonzero,cb_guards.eligible_from_flags);
        log_line(cb_guard_line);
        // The snapshot is from AFTER existing native audio dispatch.
        // Early rejected menus may retain Pause=1, while compensated
        // menus may show Pause=0; this is diagnostic only.
        char adpcm_line[470]{};
        std::snprintf(adpcm_line,sizeof(adpcm_line),
            "RUNTIME-ESC-ADPCM-VOICE: t_ms=%lu sampled=%d voice_index=%d "
            "paused=%d active=%d other_gate=%d transition_type=%d "
            "mode0_output=%lu mode1_output=%lu snapshot=post-dispatch "
            "(original 1999 WAVMW/APMMX only; post-compensation read-only; "
            "no raw pointers; no audio authorization; ABA not excluded)",
            static_cast<unsigned long>(report.t_ms),
            adpcm_voice.sampled,adpcm_voice.voice_index,
            adpcm_voice.pause,adpcm_voice.active,adpcm_voice.other_gate,
            report.transition_type_post_pause,
            static_cast<unsigned long>(adpcm_voice.mode0_output),
            static_cast<unsigned long>(adpcm_voice.mode1_output));
        log_line(adpcm_line);
        // Read-only source-window audit. Snapshot the global native Play
        // and Stop call counts before/after the script wrapper and at the
        // subsequent menu tick, AFTER all existing audio decisions.
        // These are not per-song counters and MUST NOT authorize bypass.
        const unsigned stop_tick=g_proto_native_stop_calls.load(
            std::memory_order_acquire);
        const unsigned play_tick=g_transition_play_calls.load(
            std::memory_order_acquire);
        char window[340]{};
        std::snprintf(window,sizeof(window),
            "RUNTIME-ESC-PREDRIVER-WINDOW: t_ms=%lu "
            "stop_during_wrapper=%u stop_after_wrapper=%u "
            "play_during_wrapper=%u play_after_wrapper=%u "
            "menu_known=%u esc_actor_confirmed=%u "
            "(read-only global events, not a music-owner proof; audio unchanged)",
            static_cast<unsigned long>(report.t_ms),
            report.native_stop_after-report.native_stop_before,
            stop_tick-report.native_stop_after,
            report.native_play_after-report.native_play_before,
            play_tick-report.native_play_after,
            unsigned(known),
            unsigned(known && menu!=0 && actor_ok));
        log_line(window);
        // Compare native delegate provenance at most twice: once with
        // the original pending Theme ref (class 3) and once with the
        // synchronized original ref (class 1). In both cases the source
        // is verified and ALL native menu audio dispatch has completed.
        // These are pointer snapshots, not proof that any query ran.
        static bool adpcm_targets_logged_pending=false;
        static bool adpcm_targets_logged_synced=false; // render thread only
        const int cls=owner.native_theme_player_ref_class;
        const bool can_trace_delegate=
            report.transition_type_post_pause==4 &&
            ((cls==3 && !adpcm_targets_logged_pending) ||
             (cls==1 && !adpcm_targets_logged_synced));
        if(can_trace_delegate) {
            if(cls==3)adpcm_targets_logged_pending=true;
            else adpcm_targets_logged_synced=true;
            char context[250]{};
            std::snprintf(context,sizeof(context),
                "RUNTIME-AUDIO-ADPCM-DELEGATE-CONTEXT: ref_class=%d "
                "stage=%s (source-confirmed post-dispatch, "
                "resolution is NOT invocation)",
                cls,cls==3 ? "pending" : "synchronized");
            log_line(context);
            log_adpcm_delegate_origins_readonly();
        }
    }
    if(phase==proto::Phase::pending_menu && known && menu!=0) {
        proto_log("menu-verdict",
            !actor_ok ? "escape-menu-actor-not-verified" :
            !current ? "live-theme-ref-not-verified" :
            action.command==proto::Command::resume ?
                "paired-native-resume-requested" :
                "candidate-rejected-native-audio-unchanged");
        if(g_log) {
            char timing[190]{};
            std::snprintf(timing,sizeof(timing),
                "RUNTIME-ESC-PERF: t_ms=%lu pending_ms=%lu verify_ms=%lu "
                "dispatch_ms=%lu compensated=%u (timings captured before verdict log)",
                static_cast<unsigned long>(now-
                    g_audio_origin.load(std::memory_order_acquire)),
                static_cast<unsigned long>(now-started),
                static_cast<unsigned long>(verify_ms),
                static_cast<unsigned long>(dispatch_ms),
                unsigned(action.command==proto::Command::resume));
            log_line(timing);
        }
        // The rejection code above covers several different native
        // ownership gates. Inspect ONE rejected owner after all audio
        // dispatch decisions, to establish the first-ESC root cause.
        static bool first_owner_rejection_logged=false;
        static bool first_owner_accepted_logged=false;
        if(g_log && actor_ok && !current &&
           !first_owner_rejection_logged) {
            first_owner_rejection_logged=true;
            proto_log_owner_rejection(handle,DWORD(now-started));
        } else if(g_log && actor_ok && current &&
                  !first_owner_accepted_logged) {
            first_owner_accepted_logged=true;
            proto_log_owner_rejection(handle,DWORD(now-started),"accepted");
        }
    }
}
#endif // RAYMAN2FIX_ESC_MUSIC_ACTIVE

void audio_trace_forward(unsigned slot,DWORD arg) {
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
    // Record the true order BEFORE any native driver operation, on the
    // game-script source thread only. Nothing is suppressed or deferred.
    auto& probe=g_proto_predriver_probe;
    if(probe.active && g_proto_origin==proto::Origin::script_pause) {
        if(probe.callback_count<4u)
            probe.first_slots[probe.callback_count]=slot;
        ++probe.callback_count;
        if(slot==2u) {
            if(!probe.pause_count)probe.first_handle=arg;
            else if(probe.first_handle!=arg)++probe.other_handle_count;
            ++probe.pause_count;
        } else {
            ++probe.unrelated_slots;
        }
    }
    auto& resume_probe=g_proto_predriver_resume_probe;
    if(resume_probe.active && g_proto_origin==proto::Origin::script_resume) {
        if(resume_probe.callback_count<4u)
            resume_probe.first_slots[resume_probe.callback_count]=slot;
        ++resume_probe.callback_count;
        if(slot==3u) {
            if(!resume_probe.resume_count)resume_probe.first_handle=arg;
            else if(resume_probe.first_handle!=arg)++resume_probe.other_handle_count;
            ++resume_probe.resume_count;
        } else {
            ++resume_probe.unrelated_slots;
        }
    }
#endif
    const auto original=reinterpret_cast<AudioPauseFn>(
        g_audio_original[slot].load(std::memory_order_acquire));
#if RAYMAN2FIX_AUDIO_TRACE
    // Count and bound diagnostics BEFORE the native driver call. Crucially,
    // do not scan 64 sound records for every sound event after budget
    // exhaustion: this research tracer must stay cheap during gameplay.
    const unsigned budget=(slot==0u || slot==1u) ? 64u : 16u;
    const auto event=g_audio_event_counts[slot].fetch_add(
        1u,std::memory_order_relaxed);
    const bool sampled=g_log && event<budget;
    // Capture table state BEFORE the original stop/pause might invalidate
    // an audio handle; never alter the arguments or call ordering.
    AudioSoundContext source{};
    AudioSequenceContext sequence{};
    AudioThemeOwnerContext theme{};
    const DWORD last_play=g_last_transition_play_handle.load(
        std::memory_order_acquire);
    const unsigned last_play_match=unsigned(
        arg!=0u && last_play!=0u && arg==last_play);
    const char* audio_origin="not-sampled";
    char code_rva_preview[96]{};
    unsigned scanned_words=0,wrapper_returns=0,confirmed_pairs=0;
    // Supplement the coarse UI poll with a BEFORE-driver-call snapshot.
    // Neither native flag by itself establishes a visible ESC menu.
    int in_game_menu_at_call=-1,engine_paused_at_call=-1;
    if(sampled) {
        auto* game_module=reinterpret_cast<const BYTE*>(
            GetModuleHandleW(nullptr));
        BYTE menu_byte=0,paused_byte=0;
        SIZE_T menu_read=0,pause_read=0;
        if(game_module &&
           ReadProcessMemory(GetCurrentProcess(),game_module+0xB9BC8,
                             &menu_byte,sizeof(menu_byte),&menu_read) &&
           menu_read==sizeof(menu_byte) && menu_byte<=1u)
            in_game_menu_at_call=int(menu_byte);
        if(game_module &&
           ReadProcessMemory(GetCurrentProcess(),game_module+0x100640,
                             &paused_byte,sizeof(paused_byte),&pause_read) &&
           pause_read==sizeof(paused_byte) && paused_byte<=1u)
            engine_paused_at_call=int(paused_byte);
        source=inspect_audio_sound_context(arg);
        sequence=inspect_audio_sequence_context(arg);
        if((slot==2u || slot==3u || slot==11u) && event<8u)
            theme=inspect_audio_theme_owner(arg);
        const bool preview=event<2u && slot<4u;
        audio_origin=inspect_audio_pause_origin(
            preview ? code_rva_preview : nullptr,
            preview ? sizeof(code_rva_preview) : 0u,
            preview ? &scanned_words : nullptr,
            preview ? &wrapper_returns : nullptr,
            preview ? &confirmed_pairs : nullptr);
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
        // The experimental source detours insert a DLL frame, so
        // return-address-based origin parsing can report "unknown".
        // Restore the proven source from the scoped, per-thread wrapper
        // instead of guessing from the Escape key or global menu flag.
        if(g_proto_enabled.load(std::memory_order_acquire) &&
           g_proto_callsites_installed.load(std::memory_order_acquire)) {
            switch(g_proto_origin) {
                case proto::Origin::script_pause:
                    audio_origin="game-script-pause";break;
                case proto::Origin::script_resume:
                    audio_origin="game-script-resume";break;
                case proto::Origin::focus_pause:
                    audio_origin="windows-activation-pause";break;
                case proto::Origin::focus_resume:
                    audio_origin="windows-activation-resume";break;
                default:break;
            }
        }
#endif
    }
#endif // research-only per-call sound diagnostics
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
    bool forwarded=true;
    if(g_proto_enabled.load(std::memory_order_acquire) &&
       g_proto_callsites_installed.load(std::memory_order_acquire)) {
        if(slot==3u)forwarded=proto_allow_resume(arg);
        // A live SXD part may be stopped via either the generic or
        // transition-specific native entry. Stop always takes precedence
        // over experimental menu compensation.
        if(slot==10u || slot==11u)proto_record_stop(arg);
    }
    if(original && forwarded)original(arg);
    if(resume_probe.active && g_proto_origin==proto::Origin::script_resume &&
       slot==3u) {
        if(forwarded)++resume_probe.forwarded_count;
        else ++resume_probe.suppressed_count;
    }
    if(g_proto_enabled.load(std::memory_order_acquire) &&
       g_proto_callsites_installed.load(std::memory_order_acquire) &&
       slot==2u && g_proto_origin==proto::Origin::script_pause)
        proto_record_pause(arg);
    if(!forwarded)proto_log("native-resume-suppressed","verified-theme-only");
#else
    if(original) original(arg);
#endif
#if RAYMAN2FIX_AUDIO_TRACE
    if(!sampled)return;
    const DWORD origin=g_audio_origin.load(std::memory_order_acquire);
    char line[1024]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-AUDIO-TRACE: event=%s sample=%u t_ms=%lu arg_zero=%u sound_slot=%d sound_matches=%u sound_transport=%u sound_transition=%u sound_active=%u sequence_slot=%d sequence_active=%u sequence_state_class=%u sequence_ref_class=%u sequence_same_handle=%u transition_last_play_match=%u transition_desc_match=%u desc_words_readable=%u desc_words_equal_mask=%u desc_volume=%u play_volume=%u desc_resource_group=%d desc_resource_index=%d play_resource_group=%d play_resource_index=%d desc_resource_id_match=%u global_pause_depth=%d audio_origin=%s foreground=%u esc_down=%u ui_in_game_menu_at_call=%d ui_engine_paused_at_call=%d (read-only origin; forwarded unchanged; UI flag alone is not ESC proof)",
        kAudioSlots[slot].name,event+1u,
        static_cast<unsigned long>(GetTickCount()-origin),
        unsigned(arg==0),source.table_index,source.match_count,source.transport,
        source.transition,source.active,sequence.table_index,
        sequence.active,sequence.state_class,sequence.nested_ref_class,
        sequence.same_handle,last_play_match,
        source.descriptor_matches_play,source.descriptor_words_readable,
        source.descriptor_words_equal_mask,source.descriptor_volume_byte,
        source.play_volume_byte,source.descriptor_bank_group,
        source.descriptor_record_index,source.play_bank_group,
        source.play_record_index,source.descriptor_resource_id_match,
        source.pause_depth,audio_origin,
        unsigned(game_window_is_foreground()),
        unsigned((GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0),
        in_game_menu_at_call,engine_paused_at_call);
    log_line(line);
    if((slot==2u || slot==3u || slot==11u) && event<8u) {
        char ownership[768]{};
        std::snprintf(ownership,sizeof(ownership),
            "RUNTIME-AUDIO-THEME-OWNER: channel=%s sample=%u outer_candidates=%u outer_slot=%d theme_bank=%d theme_resource=%d inner_slot=%d inner_ref_class=%u inner_bank=%d inner_resource=%d inner_active=%u inner_transition=%u inner_handle_matches=%u theme_owned_driver=%u outer_native_bank=%d outer_native_index=%d outer_bank_candidates=%u outer_bank_list_complete=%u inner_native_bank=%d inner_native_index=%d inner_bank_candidates=%u inner_bank_list_complete=%u outer_bank_nodes=%u inner_bank_nodes=%u native_theme_player_key_matches_outer=%d native_theme_player_ref_matches_outer=%d (Id halves NOT bank provenance) (read-only; no music bypass)",
            kAudioSlots[slot].name,event+1u,theme.outer_candidates,
            theme.outer_slot,theme.theme_bank,theme.theme_resource,
            theme.inner_slot,theme.inner_ref_class,theme.inner_bank,
            theme.inner_resource,
            theme.inner_active,theme.inner_transition,
            theme.inner_driver_matches,theme.theme_owned_driver,
            theme.outer_bank_provenance.bank_id,
            theme.outer_bank_provenance.resource_index,
            theme.outer_bank_provenance.candidates,
            theme.outer_bank_provenance.list_complete,
            theme.inner_bank_provenance.bank_id,
            theme.inner_bank_provenance.resource_index,
            theme.inner_bank_provenance.candidates,
            theme.inner_bank_provenance.list_complete,
            theme.outer_bank_provenance.nodes_scanned,
            theme.inner_bank_provenance.nodes_scanned,
            theme.native_theme_player_key_matches_outer,
            theme.native_theme_player_ref_matches_outer);
        log_line(ownership);
    }
    if(event<2u && slot<4u) {
        char stack_line[270]{};
        std::snprintf(stack_line,sizeof(stack_line),
            "RUNTIME-AUDIO-CALLSTACK: channel=%s sample=%u inspected_words=%u wrapper_returns=%u paired_callers=%u executable_rva_candidates=%s (read-only; paired returns checked)",
            kAudioSlots[slot].name,event+1u,scanned_words,
            wrapper_returns,confirmed_pairs,
            code_rva_preview[0] ? code_rva_preview : "none");
        log_line(stack_line);
    }
#endif // research-only driver trace
}
void __stdcall audio_pause_sxd(DWORD a){audio_trace_forward(0,a);}
void __stdcall audio_resume_sxd(DWORD a){audio_trace_forward(1,a);}
void __stdcall audio_pause_transition_sxd(DWORD a){audio_trace_forward(2,a);}
void __stdcall audio_resume_transition_sxd(DWORD a){audio_trace_forward(3,a);}
void __stdcall audio_pause_midi(DWORD a){audio_trace_forward(4,a);}
void __stdcall audio_resume_midi(DWORD a){audio_trace_forward(5,a);}
void __stdcall audio_pause_transition_midi(DWORD a){audio_trace_forward(6,a);}
void __stdcall audio_resume_transition_midi(DWORD a){audio_trace_forward(7,a);}
void __stdcall audio_pause_cd(DWORD a){audio_trace_forward(8,a);}
void __stdcall audio_resume_cd(DWORD a){audio_trace_forward(9,a);}
void __stdcall audio_stop_sxd(DWORD a){audio_trace_forward(10,a);}
void __stdcall audio_stop_transition_sxd(DWORD a){audio_trace_forward(11,a);}
void __stdcall audio_set_sound_volume_sxd(DWORD a){audio_trace_forward(12,a);}
void __stdcall audio_stop_cd(DWORD a){audio_trace_forward(13,a);}
using AudioHook=void (__stdcall*)(DWORD);
constexpr AudioHook kAudioHooks[kAudioSlotCount]={
    audio_pause_sxd,audio_resume_sxd,
    audio_pause_transition_sxd,audio_resume_transition_sxd,
    audio_pause_midi,audio_resume_midi,
    audio_pause_transition_midi,audio_resume_transition_midi,
    audio_pause_cd,audio_resume_cd,
    audio_stop_sxd,audio_stop_transition_sxd,
    audio_set_sound_volume_sxd,audio_stop_cd
};
// The published ACP_Ray2 object helper looks up a personal-type name
// via the GAM object-type registry, then searches the direct Actor children
// of the live and inactive dynamic-world roots. Rayman2AP independently
// names YAM_GenMenuMap_I1 as the in-game escape-menu actor candidate.
// This probe faithfully reads *only* original-CD structs, never calls game
// functions, never mutates an actor and never treats presence as ESC proof.
// Unknown (-1) on any malformed or incomplete registry/world traversal.
struct AudioMenuActorSnapshot {
    int type_found=-1;
    int dynamic_actor=-1;
    int inactive_actor=-1;
    unsigned type_nodes=0;
    unsigned dynamic_nodes=0;
    unsigned inactive_nodes=0;
};
AudioMenuActorSnapshot inspect_audio_menu_actor_readonly() {
    AudioMenuActorSnapshot out{};
    auto* module=reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if(!module)return out;
    const auto read=[&](std::uintptr_t address,void* dst,SIZE_T size) {
        SIZE_T n=0;
        return address>=0x10000u &&
            ReadProcessMemory(GetCurrentProcess(),
                reinterpret_cast<const void*>(address),dst,size,&n)!=0 &&
            n==size;
    };
    // GAM_tdstObjectType = three 12-byte dynamic-list anchors.
    // Personal-type anchor is VA 0x5013F8, whose first DWORD is the
    // first element. The original game uses array index as the type ID,
    // and reads element+0x0C for its name (0x407B00..0x407B1C).
    constexpr std::uintptr_t kPersonalTypesRva=0x1013F8;
    constexpr std::uintptr_t kDynamicWorldRva=0x100FD0;
    constexpr std::uintptr_t kInactiveWorldRva=0x100FC4;
    constexpr unsigned kMaxTypeNodes=4096;
    static constexpr unsigned kMaxActorNodes=4096; // static so MSVC treats the lambda array bound as constant
    constexpr char kMenuPersonalType[]="YAM_GenMenuMap_I1";
    const auto base=reinterpret_cast<std::uintptr_t>(module);
    DWORD anchor[3]{};
    if(!read(base+kPersonalTypesRva,anchor,sizeof(anchor)) ||
       anchor[2]==0u || anchor[2]>kMaxTypeNodes ||
       anchor[0]<0x10000u)return out;
    const auto list_va=base+kPersonalTypesRva;
    DWORD type_node=anchor[0],found_index=0;
    unsigned found=0;
    DWORD seen_type[kMaxTypeNodes]{};
    for(DWORD i=0;i<anchor[2];++i) {
        if(type_node<0x10000u)return out;
        for(DWORD j=0;j<i;++j)
            if(seen_type[j]==type_node)return out;
        seen_type[i]=type_node;
        DWORD elem[4]{}; // next,prev,parent,name
        if(!read(type_node,elem,sizeof(elem)) ||
           elem[2]!=list_va)return out;
        ++out.type_nodes;
        if(elem[3]>=0x10000u) {
            char name[sizeof(kMenuPersonalType)]{};
            if(!read(elem[3],name,sizeof(name)))return out;
            if(std::memcmp(name,kMenuPersonalType,sizeof(name))==0) {
                ++found;
                found_index=i;
                if(found>1u)return out; // duplicate types: unknown
            }
        } else return out;
        type_node=elem[0];
    }
    if(type_node!=0u)return out; // incomplete/changed list
    if(found==0u) {
        out.type_found=0; // scanned registry, but no candidate name
        return out;
    }
    out.type_found=1;
    // HIE_tdstSuperObject: type+0, linked actor+4, children-first+8,
    // next-sibling+0x14. HIE_tdstEngineObject standard-game pointer+4.
    // GAM_tdstStandardGame personal type+8. Match by unique type INDEX.
    const auto scan_world=[&](std::uintptr_t root_ptr_rva,
                              unsigned* scanned) -> int {
        DWORD root=0;
        if(!read(base+root_ptr_rva,&root,sizeof(root)) ||
           root<0x10000u)return -1;
        DWORD child=0;
        if(!read(std::uintptr_t(root)+8u,&child,sizeof(child)))return -1;
        DWORD seen[kMaxActorNodes]{};
        DWORD previous=0;
        unsigned matches=0;
        for(unsigned i=0;i<kMaxActorNodes;++i) {
            if(child==0u)return matches ? 1 : 0; // complete traversal
            if(child<0x10000u)return -1;
            for(unsigned j=0;j<i;++j)
                if(seen[j]==child)return -1;
            seen[i]=child;
            DWORD so[8]{}; // type,linked,children[3],next,prev,father
            if(!read(child,so,sizeof(so)) ||
               so[6]!=previous || so[7]!=root)return -1;
            ++*scanned;
            if(so[0]==2u) { // HIE_C_Type_Actor
                if(so[1]<0x10000u)return -1;
                DWORD std_game=0,personal=0;
                if(!read(std::uintptr_t(so[1])+4u,&std_game,sizeof(std_game)) ||
                   std_game<0x10000u ||
                   !read(std::uintptr_t(std_game)+8u,
                         &personal,sizeof(personal)))return -1;
                if(personal==found_index)++matches;
            }
            previous=child;
            child=so[5];
        }
        return -1; // traversal cap reached
    };
    out.dynamic_actor=scan_world(kDynamicWorldRva,&out.dynamic_nodes);
    out.inactive_actor=scan_world(kInactiveWorldRva,&out.inactive_nodes);
    // A partial world scan is never enough to prove actor presence
    // or absence. Keep both unknown if either hierarchy fails.
    if(out.dynamic_actor<0 || out.inactive_actor<0) {
        out.dynamic_actor=-1;
        out.inactive_actor=-1;
    }
    return out;
}
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
bool proto_esc_menu_actor_open() {
    const auto snapshot=inspect_audio_menu_actor_readonly();
    return snapshot.type_found==1 &&
           snapshot.dynamic_actor==1 &&
           snapshot.inactive_actor==0;
}
#endif

void poll_audio_pause_trace() {
    // Normal runtime installs no audio hooks at all when the feature
    // is disabled. Research tracing remains an explicit build-only mode.
#if RAYMAN2FIX_AUDIO_TRACE
    if(!g_log)return;
#else
    if(!g_proto_enabled.load(std::memory_order_acquire))return;
#endif
    if(InterlockedCompareExchange(&g_audio_poll_guard,1,0)!=0)
        return;
    const DWORD now=GetTickCount();
    const DWORD last=g_audio_last_poll.load(std::memory_order_relaxed);
    if(last && DWORD(now-last)<
#if RAYMAN2FIX_AUDIO_TRACE
       500u
#else
       125u
#endif
       ) {
        InterlockedExchange(&g_audio_poll_guard,0);
        return;
    }
    g_audio_last_poll.store(now,std::memory_order_relaxed);
    auto* module=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if(!module) {InterlockedExchange(&g_audio_poll_guard,0);return;}
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<=0 ||
       dos->e_lfanew>=0x1000) {
        InterlockedExchange(&g_audio_poll_guard,0);return;
    }
    const auto* pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(
        module+dos->e_lfanew);
    if(pe->Signature!=IMAGE_NT_SIGNATURE ||
       pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
       pe->FileHeader.TimeDateStamp!=kOriginalTimestamp ||
       pe->OptionalHeader.SizeOfImage<0xB8840) {
        InterlockedExchange(&g_audio_poll_guard,0);return;
    }
#if RAYMAN2FIX_AUDIO_TRACE
    // Independently inspect the original game's MENU flag and ENGINE pause
    // flag. 0x4B9BC8 is ACP_Ray2 AI_g_bInGameMenu, set by VM opcode 0x1F8.
    // 0x500640 belongs to GAM engine timer pause/unpause, not the ESC menu.
    // These original-CD xrefs were verified offline and are not written here.
    // Read-only, research-build-only, sample-capped. Neither flag alone
    // determines whether the ESC menu is currently visible.
    if(pe->OptionalHeader.SizeOfImage>0x100641u) {
        BYTE in_game_menu=0, engine_paused=0;
        SIZE_T menu_read=0, engine_read=0;
        const bool menu_ok=ReadProcessMemory(GetCurrentProcess(),
            module+0xB9BC8,&in_game_menu,sizeof(in_game_menu),&menu_read)!=0 &&
            menu_read==sizeof(in_game_menu);
        const bool engine_ok=ReadProcessMemory(GetCurrentProcess(),
            module+0x100640,&engine_paused,sizeof(engine_paused),
            &engine_read)!=0 && engine_read==sizeof(engine_paused);
        if(menu_ok && engine_ok && in_game_menu<=1u && engine_paused<=1u) {
            const int old_menu=g_audio_last_ingame_menu.exchange(
                static_cast<int>(in_game_menu),std::memory_order_relaxed);
            const int old_engine=g_audio_last_engine_pause.exchange(
                static_cast<int>(engine_paused),std::memory_order_relaxed);
            if(old_menu!=static_cast<int>(in_game_menu) ||
               old_engine!=static_cast<int>(engine_paused)) {
                char msg[236]{};
                std::snprintf(msg,sizeof(msg),
                    "RUNTIME-AUDIO-UI-STATE: t_ms=%lu in_game_menu=%u engine_paused=%u prior_menu=%d prior_engine_paused=%d foreground=%u (read-only; generic menu flag, not ESC visibility proof)",
                    static_cast<unsigned long>(now-g_audio_origin.load(
                        std::memory_order_acquire)),
                    unsigned(in_game_menu),unsigned(engine_paused),
                    old_menu,old_engine,unsigned(game_window_is_foreground()));
                log_line(msg);
                // Companion actor probe: the 1999 CD registry/world
                // structures are observed read-only, with strict bounds.
                // Research the ESC menu actor on native UI state changes.
                const auto actor=inspect_audio_menu_actor_readonly();
                char actor_line[350]{};
                std::snprintf(actor_line,sizeof(actor_line),
                    "RUNTIME-AUDIO-MENU-ACTOR: t_ms=%lu in_game_menu=%u engine_paused=%u esc_down=%u personal_type_found=%d dynamic_actor=%d inactive_actor=%d type_nodes=%u dynamic_nodes=%u inactive_nodes=%u (read-only; actor candidate not proof of visible ESC menu)",
                    static_cast<unsigned long>(now-g_audio_origin.load(
                        std::memory_order_acquire)),
                    unsigned(in_game_menu),unsigned(engine_paused),
                    unsigned((GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0),
                    actor.type_found,actor.dynamic_actor,
                    actor.inactive_actor,actor.type_nodes,
                    actor.dynamic_nodes,actor.inactive_nodes);
                log_line(actor_line);
            }
        }
    }
    // Sample the game's *global* nested audio-pause depth every ~500ms.
    // This does not rely on Escape being held during the pause and thus
    // shows whether the original menu ever reaches its matching resume.
    DWORD depth=0;
    SIZE_T got=0;
    if(ReadProcessMemory(GetCurrentProcess(),module+0xA3CC8,&depth,
                         sizeof(depth),&got) && got==sizeof(depth) &&
       depth<=16u) {
        const int previous=g_audio_last_depth.exchange(
            static_cast<int>(depth),std::memory_order_relaxed);
        if(previous!=static_cast<int>(depth)) {
            char msg[180]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-AUDIO-STATE: t_ms=%lu global_pause_depth=%lu prior_depth=%d foreground=%u esc_down=%u (read-only; key is not a menu-state detector)",
                static_cast<unsigned long>(now-g_audio_origin.load(
                    std::memory_order_acquire)),
                static_cast<unsigned long>(depth),previous,
                unsigned(game_window_is_foreground()),
                unsigned((GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0));
            log_line(msg);
        }
    }
#endif // researcher-only UI and nested pause samples
    const auto begin=reinterpret_cast<std::uintptr_t>(module);
    const auto end=begin+pe->OptionalHeader.SizeOfImage;
    for(unsigned i=0;i<kAudioSlotCount;++i) {
#if !RAYMAN2FIX_AUDIO_TRACE
        // No MIDI/CD/volume hooks in the production game.
        if(i!=2u && i!=3u && i!=10u && i!=11u)continue;
#endif
        auto* ptr=reinterpret_cast<PVOID volatile*>(module+kAudioSlots[i].rva);
        if(!writable_audio_slot(const_cast<const void*>(
              reinterpret_cast<volatile void*>(ptr))))continue;
        const PVOID current=*ptr;
        const PVOID hook=reinterpret_cast<PVOID>(kAudioHooks[i]);
        if(!current || current==hook)continue;
        const auto address=reinterpret_cast<std::uintptr_t>(current);
        // Ignore uninitialized internal fallback stubs (e.g. 0x455CE0).
        if((address>=begin && address<end) ||
           !executable_page(current))continue;
        g_audio_original[i].store(current,std::memory_order_release);
        if(InterlockedCompareExchangePointer(ptr,hook,current)==current) {
            const unsigned n=g_audio_hooks_installed.fetch_add(
                1u,std::memory_order_relaxed)+1u;
            if(n<=kAudioSlotCount && g_log) {
#if RAYMAN2FIX_AUDIO_TRACE
                char line[140]{};
                std::snprintf(line,sizeof(line),
                    "RUNTIME-AUDIO-TRACE: installed=%s slot_rva=0x%06X (calls forwarded; research-only)",
                    kAudioSlots[i].name,unsigned(kAudioSlots[i].rva));
                log_line(line);
                log_audio_driver_module(i,current);
#else
                // The original thunk's owning module is stronger evidence
                // than the Snd_Cpa.ini default: the CPA loader can choose a
                // tested fallback. Reuse the research-only FROM_ADDRESS probe
                // solely at installation, never in an audio callback. It
                // reports basename+RVA, never a user's filesystem path,
                // and changes no native call/ABI or driver configuration.
                proto_log("driver-hook-installed",kAudioSlots[i].name);
                log_audio_driver_module(i,current);
#endif
            }
        }
    }
#if RAYMAN2FIX_AUDIO_TRACE
    // Hook the five-argument transition playback API independently from
    // the one-argument pause/stop table: mixing their signatures would
    // corrupt the x86 stdcall stack.
    auto* play_slot=reinterpret_cast<PVOID volatile*>(
        module+kTransitionPlayExRva);
    if(writable_audio_slot(const_cast<const void*>(
          reinterpret_cast<volatile void*>(play_slot)))) {
        const PVOID current=*play_slot;
        const PVOID hook=reinterpret_cast<PVOID>(audio_play_transition_ex);
        const auto address=reinterpret_cast<std::uintptr_t>(current);
        if(current && current!=hook &&
           !(address>=begin && address<end) && executable_page(current)) {
            g_transition_play_original.store(current,std::memory_order_release);
            if(InterlockedCompareExchangePointer(play_slot,hook,current)==current)
                log_line("RUNTIME-AUDIO-TRANSITION-PLAY: "
                         "installed=PlayTransitionExSxd rva=0x0B86F0 "
                         "(five args/result forwarded unchanged; research-only)");
        }
    }
#endif // research-only PlayTransitionExSxd hook
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
    proto_install_callsites();
#endif
    InterlockedExchange(&g_audio_poll_guard,0);
}
#endif // RAYMAN2FIX_AUDIO_HOOKS



// Safe memory reads for recognized live game actors. No actor
// pointer is trusted without a checked memory access.
bool read_u32(std::uintptr_t address, std::uint32_t& value) {
    SIZE_T copied = 0;
    return address >= 0x10000 &&
           ReadProcessMemory(GetCurrentProcess(),
                             reinterpret_cast<const void*>(address),
                             &value, sizeof(value), &copied) &&
           copied == sizeof(value);
}
bool read_u8(std::uintptr_t address, std::uint8_t& value) {
    SIZE_T copied = 0;
    return address >= 0x10000 &&
           ReadProcessMemory(GetCurrentProcess(),
                             reinterpret_cast<const void*>(address),
                             &value, sizeof(value), &copied) &&
           copied == sizeof(value);
}
std::uintptr_t find_story_words() {
    const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    if (!base) return 0;
    return r2fix::locate_story_words(
        base + kFixActorListRva,
        [](std::uintptr_t p, std::uint32_t& v) { return read_u32(p, v); },
        [](std::uintptr_t p, std::uint8_t& v) { return read_u8(p, v); });
}
bool game_story_bit(std::uintptr_t words, unsigned bit, bool& value) {
    std::uint32_t word = 0;
    if (!words || !read_u32(words + r2fix::story_word_index(bit) * 4, word))
        return false;
    value = (word & r2fix::story_word_mask(bit)) != 0;
    return true;
}

#if RAYMAN2FIX_LEARN10_F248_FEATURE
bool learn10_f248_writable_slot(std::uintptr_t address) {
    if (!address || (address & (alignof(LONG)-1u)) != 0u)
        return false;
    MEMORY_BASIC_INFORMATION mem{};
    if (!VirtualQuery(reinterpret_cast<const void*>(address),&mem,sizeof(mem)) ||
        mem.State!=MEM_COMMIT || (mem.Protect&(PAGE_GUARD|PAGE_NOACCESS)))
        return false;
    const DWORD protection=mem.Protect&0xffu;
    if (protection!=PAGE_READWRITE && protection!=PAGE_WRITECOPY &&
        protection!=PAGE_EXECUTE_READWRITE &&
        protection!=PAGE_EXECUTE_WRITECOPY) return false;
    const auto first=reinterpret_cast<std::uintptr_t>(mem.BaseAddress);
    const auto length=static_cast<std::uintptr_t>(mem.RegionSize);
    return address>=first && length>=sizeof(LONG) &&
           (address-first)<=length-sizeof(LONG);
}
bool learn10_f248_original_scripts_match(std::uintptr_t behaviour_table) {
    if (!behaviour_table || behaviour_table<0x10000u ||
        behaviour_table>0xFFFFFFFFu-5u*12u) return false;
    const auto b3=behaviour_table+3u*12u;
    std::uint32_t rules=0;
    std::uint8_t count=0;
    if (!read_u32(b3,rules) || !rules ||
        !read_u8(b3+8u,count) || count!=6) return false;
    const auto reader32=[](std::uintptr_t addr,std::uint32_t& value){
        return read_u32(addr,value);
    };
    const auto reader8=[](std::uintptr_t addr,std::uint8_t& value){
        return read_u8(addr,value);
    };
    const auto input_rule=r2fix::observe_scene_script(
        std::uintptr_t(rules)+4u,reader32,reader8,1024u,100u,265u);
    const auto button=r2fix::inspect_learn10_nomovies_buttons(input_rule);
    if (!r2fix::inspect_learn10_nomovies_gate(input_rule).matched() ||
        !r2fix::inspect_learn10_nomovies_alternative(input_rule).matched() ||
        !button.known() || !button.same_operand ||
        !button.first_opaque || !button.second_opaque)
        return false;
    const auto exit_rule=r2fix::observe_scene_script(
        std::uintptr_t(rules)+8u,reader32,reader8,8192u,870u,1100u);
    if (exit_rule.phase104_predicates!=1u ||
        exit_rule.phase104_first_node!=158u ||
        exit_rule.phase110_predicates!=1u ||
        exit_rule.phase110_first_node!=317u ||
        !r2fix::inspect_learn10_native_exit(
            exit_rule,behaviour_table,6u).matched())
        return false;
    const auto early_rule=r2fix::observe_scene_script(
        std::uintptr_t(rules)+8u,reader32,reader8,8192u,156u,249u);
    return r2fix::inspect_learn10_early_exit(early_rule).matched();
}
#endif

// Read-only samples of the genuine game handover. The previous experimental
// behaviour-3->1 shortcut corrupted graphics despite story bit 1091 changing.
// No native scene function is called and no game state is changed here.
bool read_superobject_position(std::uintptr_t so, float (&xyz)[3]) {
    std::uint32_t matrix = 0;
    if (!so || !read_u32(so + 0x24, matrix) || !matrix) return false;
    for (unsigned i = 0; i < 3; ++i) {
        std::uint32_t bits = 0;
        if (!read_u32(std::uintptr_t(matrix) + 4 + 4 * i, bits)) return false;
        std::memcpy(&xyz[i], &bits, sizeof(bits));
        if (!std::isfinite(xyz[i]) || std::fabs(xyz[i]) > 100000.0f)
            return false;
    }
    return true;
}
// A read-only scan of the actual scene, formerly used to locate the
// director. It now observes the native animation without changing it.
struct NaturalDirectorSample {
    unsigned matches=0,visited=0;
    r2fix::IntroDirectorScanStats counters{};
    std::uintptr_t standin=0;
    std::uintptr_t superobject=0;
    std::uintptr_t intelligence=0;
    std::uintptr_t behaviours=0;
};
NaturalDirectorSample sample_natural_director(std::uintptr_t ray_so) {
    NaturalDirectorSample sample{};
    if (!ray_so) return sample;
    std::uintptr_t root=ray_so;
    std::unordered_set<std::uintptr_t> parents;
    for (unsigned i=0;i<16;++i) {
        if (!parents.insert(root).second) return {};
        std::uint32_t up=0;
        if (!read_u32(root+0x1c,up) || !up) break;
        root=up;
    }
    std::vector<std::uintptr_t> pending{root};
    std::unordered_set<std::uintptr_t> seen;
    while (!pending.empty() && seen.size()<4096) {
        const auto so=pending.back();
        pending.pop_back();
        if (!so || !seen.insert(so).second) continue;
        ++sample.visited;
        std::uint32_t child=0,next=0;
        if (read_u32(so+0x08,child) && child) pending.push_back(child);
        if (read_u32(so+0x14,next) && next) pending.push_back(next);
        auto director=r2fix::recognize_intro_director(
            so,ray_so,
            [](std::uintptr_t p,std::uint32_t& v){return read_u32(p,v);},
            [](std::uintptr_t p,std::uint8_t& v){return read_u8(p,v);},
            &sample.counters);
        if (director.valid()) {
            ++sample.matches;
            sample.standin=director.standin_superobject;
            sample.superobject=director.superobject;
            sample.intelligence=director.intelligence;
            // ending_behaviour is index 1 in the validated model array.
            sample.behaviours=director.ending_behaviour-12;
        }
    }
    if (sample.matches!=1) {
        sample.standin=0;
        sample.superobject=0;
        sample.intelligence=0;
        sample.behaviours=0;
    }
    return sample;
}
// Observe the compiled director's *own* behaviour scripts. This is not
// an interpreter and NEVER invokes procedures, changes behaviour or
// reads any node parameter that points to an actor or game resource.
// Opcode ID/indent and local-model behaviour index only are logged.
void log_compiled_director_script(unsigned behaviour, const char* kind,
                                  unsigned rule, std::uintptr_t script_slot,
                                  std::uintptr_t list, unsigned list_count,
                                  unsigned& line_budget) {
    if (!line_budget || !g_log) return;
    const bool long_rule=(behaviour==3 && std::strcmp(kind,"rule")==0 &&
                          rule==2);
    const bool nomovies_rule=(behaviour==3 &&
                             std::strcmp(kind,"rule")==0 && rule==1);
    const DWORD started=GetTickCount();
    const auto p=r2fix::observe_scene_script(
        script_slot,
        [](std::uintptr_t a,std::uint32_t& v){return read_u32(a,v);},
        [](std::uintptr_t a,std::uint8_t& v){return read_u8(a,v);},
        long_rule ? 8192u : 1024u,
        long_rule ? 870u : (nomovies_rule ? 100u : 0u),
        long_rule ? 1100u : (nomovies_rule ? 265u : 0u));
    const DWORD probe_ms=DWORD(GetTickCount()-started);
    char message[300]{};
    std::snprintf(message,sizeof(message),
        "RUNTIME-INTRO: compiled-script b=%u %s=%u nodes=%u complete=%u malformed=%u selected=%u total=%u critical=%u truncated=%u scan_ms=%u (read-only)",
        behaviour,kind,rule,p.visited,unsigned(p.complete),
        unsigned(p.malformed),p.selected,p.total_selected,p.critical_total,
        unsigned(p.truncated),unsigned(probe_ms));
    log_line(message);
    --line_budget;
    if (!p.complete && !long_rule) return;
    // The cheat lives inside the game's progress array, which may be
    // saved. Verify the script gate without ever modifying it.
    if (nomovies_rule && line_budget) {
        const auto nm=r2fix::inspect_learn10_nomovies_gate(p);
        std::snprintf(message,sizeof(message),
            "RUNTIME-INTRO: native-nomovies-gate match=%u ifnot=%u get_bool=%u progress_array=%u bit1188=%u then=%u (read-only)",
            unsigned(nm.matched()),unsigned(nm.ifnot),
            unsigned(nm.get_boolean),unsigned(nm.progress_array),
            unsigned(nm.cheat_bit),unsigned(nm.then_branch));
        log_line(message);
        --line_budget;
        // The game does not merely check the cheat; it has a separate
        // top-level ELSE arm. Probe its structure before considering
        // any emulation of the native NOMOVIES feature.
        const auto other=r2fix::inspect_learn10_nomovies_alternative(p);
        if (line_budget) {
            std::snprintf(message,sizeof(message),
                "RUNTIME-INTRO: native-nomovies-alternative match=%u else=%u mode119=%u then=%u behaviour_change=%u (read-only; not auto-skip)",
                unsigned(other.matched()),unsigned(other.top_level_else),
                unsigned(other.mode_condition),unsigned(other.continuation),
                unsigned(other.native_behaviour_change));
            log_line(message);
            --line_budget;
        }
        if (line_budget) {
            const auto pair=r2fix::inspect_learn10_nomovies_buttons(p);
            std::snprintf(message,sizeof(message),
                "RUNTIME-INTRO: native-nomovies-buttons known=%u first_gate=%u second_gate=%u same_operand=%u first_opaque=%u second_opaque=%u (pointer values never logged, no key mapping inferred)",
                unsigned(pair.known()),unsigned(pair.first_gate),
                unsigned(pair.second_gate),unsigned(pair.same_operand),
                unsigned(pair.first_opaque),unsigned(pair.second_opaque));
            log_line(message);
            --line_budget;
        }
    }
    // The signature is a read-only diagnostic, never an enablement gate
    // for a shortcut. The actual engine's cleanup must still run.
    if (long_rule && line_budget) {
        const auto shape=r2fix::inspect_learn10_native_exit(p,list,list_count);
        std::snprintf(message,sizeof(message),
            "RUNTIME-INTRO: native-exit-shape match=%u exit_gate=%u counter=%u terminal=%u actor=%u rayman=%u retire=%u (read-only; NOT a skip)",
            unsigned(shape.matched()),unsigned(shape.exit_gate),
            unsigned(shape.counter_branch),unsigned(shape.terminal_signal),
            unsigned(shape.actor_reactivation),unsigned(shape.rayman_restoration),
            unsigned(shape.native_retirement));
        log_line(message);
        --line_budget;
    }
    if (long_rule && line_budget) {
        std::snprintf(message,sizeof(message),
            "RUNTIME-INTRO: phase110-predicates count=%u first_node=%u first_condition=%u (script-only, no state writes)",
            p.phase110_predicates,p.phase110_first_node,
            p.phase110_first_condition);
        log_line(message);
        --line_budget;
    }

    char tokens[260]{};
    unsigned used=0;
    for (unsigned i=0;i<p.selected && line_budget;++i) {
        const auto& e=p.events[i];
        char token[54]{};
        const char* prefix="?";
        bool has_number=true;
        std::int32_t value=std::int32_t(e.param);
        switch (e.type) {
            case 0:prefix="K";break; // keyword
            case 1:prefix="C";break; // condition
            case 2:prefix="O";break; // operator
            case 3:prefix="F";break; // function
            case 4:prefix="P";break; // procedure
            case 5:prefix="A";break; // frame-spanning meta-action
            case 9:prefix="H";break; // actor field
            case 11:prefix="V";break; // designer variable
            case 12:prefix="I";break; // integer literal
            case 14:prefix="button";has_number=(e.param<=255u);break;
            case 17:prefix="M";break; // mask
            case 23:prefix="actor";has_number=false;break;
            case 39:prefix="macro";has_number=false;break;
            case 28: // Map pointer only if it targets this exact model.
                prefix="B";has_number=false;
                if (e.param>=list && e.param<list+list_count*12u &&
                    (e.param-list)%12u==0u) {
                    value=std::int32_t((e.param-list)/12u);
                    has_number=true;
                }
                break;
        }
        if (has_number)
            std::snprintf(token,sizeof(token)," %u.%u:%s%d",e.node,e.indent,prefix,int(value));
        else
            std::snprintf(token,sizeof(token)," %u.%u:%s",e.node,e.indent,prefix);
        const unsigned n=unsigned(std::strlen(token));
        if (used && used+n>=sizeof(tokens)-1) {
            std::snprintf(message,sizeof(message),
                "RUNTIME-INTRO: compiled-script b=%u %s=%u %s",
                behaviour,kind,rule,tokens);
            log_line(message);
            --line_budget;
            tokens[0]=0;
            used=0;
        }
        if (!line_budget) break;
        if (n<sizeof(tokens)-used) {
            std::memcpy(tokens+used,token,n+1);
            used+=n;
        }
    }
    if (used && line_budget) {
        std::snprintf(message,sizeof(message),
            "RUNTIME-INTRO: compiled-script b=%u %s=%u %s",
            behaviour,kind,rule,tokens);
        log_line(message);
        --line_budget;
    }
    // The original rule has an EARLIER exit branch (v96==104)
    // independent of the six v96==110 stage pulses. Verify exact
    // opcode nesting and native cleanup, without writing v96 or
    // calling AI functions. A positive shape is a fact about the
    // compiled script, NOT proof that forcing the branch is safe.
    if (long_rule && line_budget) {
        const auto early=r2fix::observe_scene_script(
            script_slot,
            [](std::uintptr_t a,std::uint32_t& v){return read_u32(a,v);},
            [](std::uintptr_t a,std::uint8_t& v){return read_u8(a,v);},
            8192u,156u,249u);
        const auto shape=r2fix::inspect_learn10_early_exit(early);
        std::snprintf(message,sizeof(message),
            "RUNTIME-INTRO: native-early-exit-shape match=%u phase104=%u signal=%u actors=%u rayman=%u control=%u (read-only; NOT a skip)",
            unsigned(shape.matched()),unsigned(shape.phase104_branch),
            unsigned(shape.exit_signal),unsigned(shape.actor_reactivation),
            unsigned(shape.rayman_restoration),
            unsigned(shape.control_restoration));
        log_line(message);
        --line_budget;
    }
    // Only the previously capped long rule needs the extra output.
    // Ring-order chronology is reconstructed using total counters,
    // while pointer-typed operands are replaced by labels.
    if ((!long_rule && !nomovies_rule) || !line_budget) return;
    const auto emit_excerpt=[&](const char* label,
                                const r2fix::SceneScriptEvent* events,
                                unsigned total,unsigned count,
                                unsigned capacity) {
        if (!count || !line_budget) return;
        char payload[260]{};
        unsigned used=0;
        const unsigned first=(total-count)%capacity;
        for (unsigned i=0;i<count && line_budget;++i) {
            const auto& e=events[(first+i)%capacity];
            const char* opcode="?";
            bool show_number=true;
            int val=int(e.param);
            switch(e.type) {
                case 0:opcode="K";break;
                case 1:opcode="C";break;
                case 2:opcode="O";break;
                case 3:opcode="F";break;
                case 4:opcode="P";break;
                case 5:opcode="A";break;
                case 9:opcode="H";break;
                case 11:opcode="V";break;
                case 12:opcode="I";break;
                case 14:opcode="button";show_number=(e.param<=255u);break;
                case 17:opcode="M";break;
                case 23:opcode="actor";show_number=false;break;
                case 39:opcode="macro";show_number=false;break;
                case 28:
                    opcode="B";show_number=false;
                    if (e.param>=list && e.param<list+list_count*12u &&
                        (e.param-list)%12u==0u) {
                        val=int((e.param-list)/12u);
                        show_number=true;
                    }
                    break;
                default:show_number=false;break;
            }
            char token[52]{};
            if (show_number)
                std::snprintf(token,sizeof(token),
                              " %u.%u:%s%d",e.node,e.indent,opcode,val);
            else
                std::snprintf(token,sizeof(token),
                              " %u.%u:%s",e.node,e.indent,opcode);
            const unsigned len=unsigned(std::strlen(token));
            if (used && used+len>=sizeof(payload)-1) {
                std::snprintf(message,sizeof(message),
                    "RUNTIME-INTRO: compiled-script b=%u rule=%u %s %s",
                    behaviour,rule,label,payload);
                log_line(message);
                --line_budget;
                used=0;
                payload[0]=0;
            }
            if (!line_budget) break;
            if (len<sizeof(payload)-used) {
                std::memcpy(payload+used,token,len+1);
                used+=len;
            }
        }
        if (used && line_budget) {
            std::snprintf(message,sizeof(message),
                "RUNTIME-INTRO: compiled-script b=%u rule=%u %s %s",
                behaviour,rule,label,payload);
            log_line(message);
            --line_budget;
        }
    };
    // The first NOMOVIES rule was previously truncated after the
    // first 128 selected nodes; report its later instructions read-only.
    if (nomovies_rule) {
        if (p.complete && !p.malformed)
            emit_excerpt("nomovies-rule-tail",p.context.data(),
                         p.context_selected,p.context_selected,
                         unsigned(p.context.size()));
        return;
    }
    // A second bounded, read-only excerpt is produced ONLY if the
    // script actually contains a condition comparing V96 against 110.
    // It targets the missing middle of the large original rule rather
    // than dumping a second copy of its 1000+ nodes.
    if (p.phase110_predicates && line_budget) {
        const unsigned first=p.phase110_first_node;
        const unsigned begin=first>22 ? first-22 : 1;
        const unsigned end=first+38;
        const auto around=r2fix::observe_scene_script(
            script_slot,
            [](std::uintptr_t a,std::uint32_t& v){return read_u32(a,v);},
            [](std::uintptr_t a,std::uint8_t& v){return read_u8(a,v);},
            8192u,begin,end);
        if (around.complete && !around.malformed)
            emit_excerpt("phase110-context",around.context.data(),
                         around.context_selected,
                         around.context_selected,
                         unsigned(around.context.size()));
    }
    // The complete stage decision tree was missing between the
    // first-128-node prefix and native exit at node 870. Only for the
    // single approved exact shape, copy sanitized OPCODES from three
    // bounded, non-overlapping windows. This is a one-time read-only
    // diagnostic; it neither changes state nor invokes AI procedures.
    if (p.complete && !p.malformed && p.phase110_predicates==1 &&
        p.phase110_first_node==317 && line_budget) {
        struct Window { unsigned first,last; const char* label; };
        constexpr Window windows[]={
            {134u,383u,"middle-134-383"},
            {384u,639u,"middle-384-639"},
            {640u,869u,"middle-640-869"}
        };
        for (const auto& w : windows) {
            if (!line_budget) break;
            const auto middle=r2fix::observe_scene_script(
                script_slot,
                [](std::uintptr_t a,std::uint32_t& v){return read_u32(a,v);},
                [](std::uintptr_t a,std::uint8_t& v){return read_u8(a,v);},
                8192u,w.first,w.last);
            if (!middle.complete || middle.malformed ||
                middle.context_selected==0) continue;
            emit_excerpt(w.label,middle.context.data(),
                         middle.context_selected,
                         middle.context_selected,
                         unsigned(middle.context.size()));
        }
    }
    emit_excerpt("exit-context",p.context.data(),
                 p.context_selected,p.context_selected,
                 unsigned(p.context.size()));
    emit_excerpt("last",p.tail.data(),p.total_selected,
                 p.tail_selected,unsigned(p.tail.size()));
    emit_excerpt("procedures",p.critical.data(),p.critical_total,
                 p.critical_selected,unsigned(p.critical.size()));
}
void log_compiled_director_model(std::uintptr_t behaviours) {
    if (!g_log || !behaviours) return;
    log_line("RUNTIME-INTRO: compiled-script legend K=keyword C=condition O=operator F=function P=procedure A=meta H=field V=var I=int M=mask B=local-behaviour button=engine-input-id (values >255 and pointer types redacted)");
    // A capped once-per-intro full middle-branch dump adds up to roughly
    // 50 lines. Preserve the other director behaviours in the same log.
    unsigned budget=160;
    for (unsigned behaviour : {1u,3u,5u}) {
        const auto b=behaviours+behaviour*12u;
        std::uint32_t rules=0,schedule=0;
        std::uint8_t count=0;
        if (!read_u32(b,rules) || !read_u32(b+4,schedule) ||
            !read_u8(b+8,count)) {
            log_line("RUNTIME-INTRO: compiled-script behaviour metadata unavailable");
            continue;
        }
        char meta[150]{};
        std::snprintf(meta,sizeof(meta),
            "RUNTIME-INTRO: compiled-script behaviour=%u rules=%u schedule=%u",
            behaviour,unsigned(count),unsigned(schedule!=0));
        log_line(meta);
        if (schedule)
            log_compiled_director_script(behaviour,"schedule",0,
                                         schedule,behaviours,6,budget);
        // Rules are an array of four-byte script headers, not an array
        // of pointers to those headers. Keep the probe size bounded.
        if (rules && count<=16) {
            for (unsigned j=0;j<count && j<8 && budget;++j)
                log_compiled_director_script(behaviour,"rule",j,
                    std::uintptr_t(rules)+j*4u,behaviours,6,budget);
        } else if (count) {
            log_line("RUNTIME-INTRO: compiled-script rules unavailable or count excessive");
        }
    }
}

// Read a single low byte ONLY from known integer-type designer variables;
// no pointer-valued variables are logged. This is passive observation to
// understand whether the original exit branch is triggered by a flag.
bool read_director_integer_low_byte(std::uintptr_t so,unsigned index,
                                    unsigned& kind,unsigned& low,
                                    std::uintptr_t* location=nullptr) {
    std::uint32_t actor=0,brain=0,mind=0,memory=0,decl_ref=0;
    std::uint32_t decl=0,infos=0,buffer=0,offset=0,type=0;
    std::uint8_t count=0,value=0;
    if (!so || index>127 ||
        !read_u32(so+4,actor) || !actor ||
        !read_u32(std::uintptr_t(actor)+0x0c,brain) || !brain ||
        !read_u32(brain,mind) || !mind ||
        !read_u32(std::uintptr_t(mind)+0x0c,memory) || !memory ||
        !read_u32(memory,decl_ref) || !decl_ref ||
        !read_u32(decl_ref,decl) || !decl ||
        !read_u32(std::uintptr_t(decl)+4,infos) || !infos ||
        !read_u8(std::uintptr_t(decl)+0x0c,count) || index>=count ||
        !read_u32(std::uintptr_t(memory)+8,buffer) || !buffer ||
        !read_u32(std::uintptr_t(infos)+index*16u,offset) ||
        !read_u32(std::uintptr_t(infos)+index*16u+4,type) ||
        offset>65536)
        return false;
    // Publish the declared kind even when the contents are non-integer.
    // Never read a pointer/array/float value as an integer.
    kind=unsigned(type);
    if (type>6 || !read_u8(std::uintptr_t(buffer)+offset,value))
        return false;
    low=unsigned(value);
    if (location) *location=std::uintptr_t(buffer)+offset;
    return true;
}
// Exact-width, READ-ONLY values for scalar AI phase variables. Non-integer
// types (arrays, pointers, objects and float data) are deliberately skipped;
// this does not inspect or follow variable contents.
bool read_director_phase_integer(std::uintptr_t so,unsigned index,
                                 unsigned& kind,std::int32_t& value,
                                 std::uintptr_t* location=nullptr) {
    unsigned low=0;
    std::uintptr_t address=0;
    if (!read_director_integer_low_byte(so,index,kind,low,&address))
        return false;
    const bool ok=r2fix::read_intro_integer(address,kind,
        [](std::uintptr_t p,std::uint8_t& v){return read_u8(p,v);},
        [](std::uintptr_t p,std::uint32_t& v){return read_u32(p,v);},
        value);
    if (ok && location) *location=address;
    return ok;
}

bool log_natural_intro_snapshot(const char* stage, DWORD t) {
    if (!g_log) return false;
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    if (!base) return false;
    std::uint32_t ray_so=0,ray_actor=0,standard=0,custom=0;
    std::uint8_t flags=0;
    if (!read_u32(base+kRaymanSuperObjectRva,ray_so) || !ray_so ||
        !read_u32(std::uintptr_t(ray_so)+4,ray_actor) || !ray_actor ||
        !read_u32(std::uintptr_t(ray_actor)+4,standard) || !standard ||
        !read_u32(std::uintptr_t(standard)+0x24,custom) ||
        !read_u8(std::uintptr_t(standard)+0x29,flags)) {
        char missing[120]{};
        std::snprintf(missing,sizeof(missing),
            "RUNTIME-INTRO: natural=%s t=%ums unavailable (Rayman data)",stage,unsigned(t));
        log_line(missing);
        return false;
    }
    float xyz[3]{},camera[3]{},standin[3]{};
    const bool ray_ok=read_superobject_position(ray_so,xyz);
    std::uint32_t cam_actor=0,cam_standard=0,cam_so=0;
    const bool cam_ok=
        read_u32(base+kFixCameraActorRva,cam_actor) && cam_actor &&
        read_u32(std::uintptr_t(cam_actor)+4,cam_standard) && cam_standard &&
        read_u32(std::uintptr_t(cam_standard)+0x0c,cam_so) && cam_so &&
        read_superobject_position(cam_so,camera);
    char msg[320]{};
    std::snprintf(msg,sizeof(msg),
        "RUNTIME-INTRO: natural=%s t=%ums ray_custom=0x%08X ray_flags=0x%02X ray_xyz_valid=%u ray=(%.2f,%.2f,%.2f) camera_xyz_valid=%u camera=(%.2f,%.2f,%.2f)",
        stage,unsigned(t),unsigned(custom),unsigned(flags),unsigned(ray_ok),
        double(xyz[0]),double(xyz[1]),double(xyz[2]),unsigned(cam_ok),
        double(camera[0]),double(camera[1]),double(camera[2]));
    log_line(msg);
    const auto director=sample_natural_director(ray_so);
    if (director.matches==1 && director.intelligence && director.behaviours) {
        g_observed_director_intelligence=director.intelligence;
        g_observed_director_behaviours=director.behaviours;
#if RAYMAN2FIX_LEARN10_F248_FEATURE
        g_observed_director_superobject=director.superobject;
#endif
        g_observed_director_index=director.counters.current_behaviour_index;
        if (director.counters.current_behaviour_index==3 &&
            !g_learn_nomovies_conditions_logged) {
            g_learn_nomovies_conditions_logged=true;
            // The first-visit branch checks progress(V49) && V11.
            // NOMOVIES's ELSE branch additionally checks !V119 and
            // a time guard(V93). Observe only integer scalar values,
            // never follow arbitrary pointer/array designer variables.
            unsigned k11=0,k49=0,k93=0,k119=0;
            std::int32_t v11=0,v49=0,v93=0,v119=0;
            const bool ok11=read_director_phase_integer(
                director.superobject,11,k11,v11);
            const bool ok49=read_director_phase_integer(
                director.superobject,49,k49,v49);
            const bool ok93=read_director_phase_integer(
                director.superobject,93,k93,v93);
            const bool ok119=read_director_phase_integer(
                director.superobject,119,k119,v119);
            char conditions[320]{};
            std::snprintf(conditions,sizeof(conditions),
                "RUNTIME-INTRO: native-nomovies-conditions at-first-b3 V11=%d(valid=%u,type=%u) V49=%d(valid=%u,type=%u) V93=%d(valid=%u,type=%u) V119=%d(valid=%u,type=%u) (read-only)",
                int(v11),unsigned(ok11),k11,int(v49),unsigned(ok49),k49,
                int(v93),unsigned(ok93),k93,int(v119),unsigned(ok119),k119);
            log_line(conditions);
        }
        // Run the one-time script probe only after the normal intro's
        // behaviour 3 is live; diagnostic is skipped if never observed.
        if (!g_learn_script_probe_done &&
            director.counters.current_behaviour_index==3) {
            g_learn_script_probe_done=true;
            log_compiled_director_model(director.behaviours);
        }
    }
    const bool standin_ok=director.standin &&
        read_superobject_position(director.standin,standin);
    unsigned t91=0,v91=0,t47=0,v47=0,t50=0,v50=0,t110=0,v110=0;
    unsigned t83=0,v83=0,t14=0,v14=0;
    std::uintptr_t address50=0,address110=0,address83=0,address14=0;
    const bool has91=director.superobject &&
        read_director_integer_low_byte(director.superobject,91u,t91,v91);
    const bool has47=director.superobject &&
        read_director_integer_low_byte(director.superobject,47u,t47,v47);
    const bool has50=director.superobject &&
        read_director_integer_low_byte(director.superobject,50u,t50,v50,&address50);
    const bool has110=director.superobject &&
        read_director_integer_low_byte(director.superobject,110u,t110,v110,&address110);
    const bool has83=director.superobject &&
        read_director_integer_low_byte(director.superobject,83u,t83,v83,&address83);
    const bool has14=director.superobject &&
        read_director_integer_low_byte(director.superobject,14u,t14,v14,&address14);
    // What changes *before* the counter advances? The failed opt-in
    // var83=0->6 test froze the whole intro without var50/var110 pulses.
    // Sample only scalar integers used near the native phase decision,
    // not pointer- or array-valued variables, and only at existing
    // natural checkpoints / state changes. No extra polling or writes.
    unsigned k16=0,k17=0,k95=0,k96=0;
    std::int32_t n16=0,n17=0,n95=0,n96=0;
    std::uintptr_t address16=0,address95=0,address96=0;
    const bool phase16=director.superobject &&
        read_director_phase_integer(director.superobject,16,k16,n16,&address16);
    const bool phase17=director.superobject &&
        read_director_phase_integer(director.superobject,17,k17,n17);
    const bool phase95=director.superobject &&
        read_director_phase_integer(director.superobject,95,k95,n95,&address95);
    const bool phase96=director.superobject &&
        read_director_phase_integer(director.superobject,96,k96,n96,&address96);
    // Cache only verified integer locations; sample them again solely at
    // the native gate changes. Never dereference variable values as pointers.
    if (phase16 && address16 && g_director_var16.location!=address16)
        g_director_var16={address16,k16,std::uint32_t(n16)};
    if (phase95 && address95 && g_director_var95.location!=address95)
        g_director_var95={address95,k95,std::uint32_t(n95)};
    if (phase96 && address96 && g_director_var96.location!=address96)
        g_director_var96={address96,k96,std::uint32_t(n96)};
    std::snprintf(msg,sizeof(msg),
        "RUNTIME-INTRO: director-phase=%s t=%ums v16_valid=%u v16_type=%u v16=%d v17_valid=%u v17_type=%u v17=%d v95_valid=%u v95_type=%u v95=%d v96_valid=%u v96_type=%u v96=%d (read-only)",
        stage,unsigned(t),unsigned(phase16),k16,int(n16),
        unsigned(phase17),k17,int(n17),
        unsigned(phase95),k95,int(n95),
        unsigned(phase96),k96,int(n96));
    log_line(msg);
    // Only initialize a watched variable when its exact verified address
    // changes; do not overwrite the comparison state during snapshots.
    if (has50 && address50 && g_director_var50.location!=address50)
        g_director_var50={address50,t50,v50};
    // Type 5 in Rayman 2 is a *32-bit integer*. The old low-byte
    // diagnostic saw repeated 0->2 pulses; track the FULL value rather
    // than assuming the low byte describes its entire state.
    std::uint32_t full110=0;
    const bool has_full110=has110 && t110==5 && address110 &&
        read_u32(address110,full110);
    if (has110 && has_full110 &&
        g_director_var110.location!=address110)
        g_director_var110={address110,t110,unsigned(full110)};
    // The native rule compares var83 against (var14-1) and increments
    // var83 while it is below that threshold. Observe both full signed
    // values; never set them or assume a terminal value.
    std::int32_t full83=0,full14=0;
    const auto read_integer=[](std::uintptr_t address,unsigned type,
                               std::int32_t& out) {
        return r2fix::read_intro_integer(address,type,
            [](std::uintptr_t p,std::uint8_t& v){return read_u8(p,v);},
            [](std::uintptr_t p,std::uint32_t& v){return read_u32(p,v);},out);
    };
    const bool has_full83=has83 && address83 &&
        read_integer(address83,t83,full83);
    const bool has_full14=has14 && address14 &&
        read_integer(address14,t14,full14);
    if (has_full83 && g_director_var83.location!=address83)
        g_director_var83={address83,t83,static_cast<unsigned>(full83)};
    if (has_full14 && g_director_var14.location!=address14)
        g_director_var14={address14,t14,static_cast<unsigned>(full14)};
    std::snprintf(msg,sizeof(msg),
        "RUNTIME-INTRO: director-vars=%s t=%ums var91_valid=%u var91_type=%u var91_low8=%u var47_valid=%u var47_type=%u var47_low8=%u (read-only)",
        stage,unsigned(t),unsigned(has91),t91,v91,unsigned(has47),t47,v47);
    log_line(msg);
    std::snprintf(msg,sizeof(msg),
        "RUNTIME-INTRO: director-gates=%s t=%ums var50_valid=%u var50_type=%u var50_low8=%u var110_valid=%u var110_type=%u var110_low8=%u var110_u32_valid=%u var110_u32=%u (read-only)",
        stage,unsigned(t),unsigned(has50),t50,v50,unsigned(has110),t110,v110,
        unsigned(has_full110),unsigned(full110));
    log_line(msg);
    std::snprintf(msg,sizeof(msg),
        "RUNTIME-INTRO: director-counter=%s t=%ums var83_valid=%u var83_type=%u var83=%d var14_valid=%u var14_type=%u var14=%d (read-only)",
        stage,unsigned(t),unsigned(has_full83),t83,int(full83),
        unsigned(has_full14),t14,int(full14));
    log_line(msg);
    std::snprintf(msg,sizeof(msg),
        "RUNTIME-INTRO: director=%s t=%ums visited=%u matches=%u identified=%u armed=%u behaviour=%d suspended=%u standin_valid=%u standin=(%.2f,%.2f,%.2f)",
        stage,unsigned(t),director.visited,director.matches,
        director.counters.identified_directors,
        director.counters.armed_directors,
        director.counters.current_behaviour_index,
        director.counters.rayman_suspended,
        unsigned(standin_ok),double(standin[0]),double(standin[1]),double(standin[2]));
    log_line(msg);
    return true;
}
// Cheap change detector: the camera callback may not run for many
// seconds during an engine-managed sequence, so fixed wall-clock
// checkpoints cannot reconstruct that gap. When frames ARE observed,
// capture state transitions immediately, without writing to any actor.
void trace_natural_intro_changes(DWORD elapsed) {
    if (!g_log || g_learn_change_snapshots >= kMaxLearnChangeSnapshots)
        return;
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    std::uint32_t ray=0,actor=0,standard=0,custom=0;
    std::uint8_t flags=0;
    if (base &&
        read_u32(base+kRaymanSuperObjectRva,ray) && ray &&
        read_u32(std::uintptr_t(ray)+4,actor) && actor &&
        read_u32(std::uintptr_t(actor)+4,standard) && standard &&
        read_u32(std::uintptr_t(standard)+0x24,custom) &&
        read_u8(std::uintptr_t(standard)+0x29,flags)) {
        if (!g_have_ray_state) {
            g_have_ray_state=true;
            g_last_ray_custom=custom;
            g_last_ray_flags=flags;
        } else if (custom!=g_last_ray_custom || flags!=g_last_ray_flags) {
            g_last_ray_custom=custom;
            g_last_ray_flags=flags;
            ++g_learn_change_snapshots;
            log_natural_intro_snapshot("rayman-state-change",elapsed);
        }
    }
    if (g_observed_director_intelligence && g_observed_director_behaviours &&
        g_learn_change_snapshots < kMaxLearnChangeSnapshots) {
        std::uint32_t current=0;
        if (read_u32(g_observed_director_intelligence+8,current)) {
            const auto first=g_observed_director_behaviours;
            const auto active=std::uintptr_t(current);
            if (active>=first && active<first+64u*12u &&
                (active-first)%12u==0u) {
                const int index=int((active-first)/12u);
                if (index!=g_observed_director_index) {
                    g_observed_director_index=index;
                    ++g_learn_change_snapshots;
                    char msg[160]{};
                    std::snprintf(msg,sizeof(msg),
                        "RUNTIME-INTRO: director behaviour transition t=%ums index=%d (observed only)",
                        unsigned(elapsed),index);
                    log_line(msg);
                    log_natural_intro_snapshot("director-state-change",elapsed);
                }
            }
        }
    }
}

// Read-only counter/exit signals. Director var50 type 0 is an 8-bit
// integer, var110 type 5 is a signed 32-bit integer; var83 and var14
// use their own exact type widths. Watch the counter increments and the
// natural exit without modifying any script-owned value.
void trace_native_exit_gates(DWORD elapsed) {
    if (!g_log) return;
    const auto read_cached=[](const ObservedDirectorByte& v,
                              std::int32_t& out) {
        return v.location && r2fix::read_intro_integer(v.location,v.type,
            [](std::uintptr_t p,std::uint8_t& b){return read_u8(p,b);},
            [](std::uintptr_t p,std::uint32_t& w){return read_u32(p,w);},
            out);
    };
    // Read v16/95/96 only on a native change, once per callback. Reuse
    // the existing 48-entry event ring; no additional per-frame tracing.
    bool sampled=false;
    r2fix::IntroPhaseSample phase{};
    const auto capture_phase=[&]() -> const r2fix::IntroPhaseSample& {
        if (!sampled) {
            if (read_cached(g_director_var16,phase.v16)) phase.valid|=1;
            if (read_cached(g_director_var95,phase.v95)) phase.valid|=2;
            if (read_cached(g_director_var96,phase.v96)) phase.valid|=4;
            sampled=true;
        }
        return phase;
    };
    const auto sample=[&](unsigned index,ObservedDirectorByte& v) {
        if (!v.location || (index==50 && v.type!=0) ||
            (index==110 && v.type!=5)) return;
        std::int32_t signed_value=0;
        if (!read_cached(v,signed_value)) return;
        const std::uint32_t value=static_cast<std::uint32_t>(signed_value);
        if (value==v.previous) return;
        g_director_gate_history.record(
            elapsed,std::uint8_t(index),
            std::uint32_t(v.previous),value,capture_phase());
        v.previous=value;
    };
    sample(50,g_director_var50);
    sample(110,g_director_var110);
    sample(83,g_director_var83);
    sample(14,g_director_var14);
}

// Flush at least one second *after* natural handover: printing dozens
// of lines while the renderer is handing Rayman control back would itself
// perturb frame scheduling. No reads from freed director pointers.
#if RAYMAN2FIX_LEARN10_F248_FEATURE
// The verified native F248 function-entry table at VA=0x4A5C20 is
// already writable game .data, unlike the original machine code. Change
// ONLY that pointer using a 32-bit compare/exchange; never touch Fix.V42,
// AIModel scripts, F248 machine code, or native input.
constexpr std::uintptr_t kF248TableSlotRva = 0x0A5C20u;
constexpr std::uintptr_t kF248OriginalRva = 0x07A8E0u;
constexpr BYTE kF248OriginalPrefix[16]={
    0x83,0xEC,0x10,0x8B,0x44,0x24,0x18,0x53,
    0x55,0x56,0x8B,0x48,0xF8,0x57,0x89,0x4C
};
thread_local bool g_f248_reentrant=false;

// The replay exception is never inferred from bit 1091. Require the
// accepted Jail20 replay token and the same exact live suspended director.
bool learn10_replay_ray_flags(std::uint32_t& ray_so,std::uint32_t& custom) {
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    std::uint32_t type=0,actor=0,standard=0,back=0;
    return base && read_u32(base+kRaymanSuperObjectRva,ray_so) && ray_so &&
        read_u32(ray_so,type) && type==2u &&
        read_u32(std::uintptr_t(ray_so)+4u,actor) && actor &&
        read_u32(std::uintptr_t(actor)+4u,standard) && standard &&
        read_u32(std::uintptr_t(standard)+12u,back) && back==ray_so &&
        read_u32(std::uintptr_t(standard)+0x24u,custom);
}
constexpr std::uint32_t kLearnRaySuspension=(1u<<13)|(1u<<16);
bool learn10_live_replay_director(std::uintptr_t actor,std::uintptr_t intel,
                                  std::uintptr_t b3) {
    if(!g_learn_replay_visit.active() || g_learn_handover ||
       !g_current_level || !r2fix::is_first_playable_level(g_current_level) ||
       g_game_camera_thread_id.load(std::memory_order_acquire)!=GetCurrentThreadId())
        return false;
    std::uint32_t ray=0,custom=0;
    if(!learn10_replay_ray_flags(ray,custom) ||
       (custom&kLearnRaySuspension)!=kLearnRaySuspension)return false;
    r2fix::IntroDirectorScanStats stats{};
    const auto live=r2fix::recognize_intro_director(actor,ray,
        [](std::uintptr_t p,std::uint32_t& v){return read_u32(p,v);},
        [](std::uintptr_t p,std::uint8_t& v){return read_u8(p,v);},&stats);
    return live.valid() && live.superobject==actor && live.intelligence==intel &&
        live.ending_behaviour+24u==b3 && stats.current_behaviour_index==3;
}

// As in the approved native Fn table, this has three cdecl parameters,
// returning the pointer to the next script node. All nonmatching calls
// invoke the unchanged original function and pass the result verbatim.
void* __cdecl learn10_f248_hook(void* superobject,void* first_child,void* output) {
    const auto original=g_f248_original.load(std::memory_order_acquire);
    if (!original) return nullptr; // impossible after a successful slot CAS
    if (g_f248_reentrant) return original(superobject,first_child,output);
    g_f248_reentrant=true;
    void* next=original(superobject,first_child,output);
    if (!g_f248_armed.load(std::memory_order_acquire)) {
        g_f248_reentrant=false;
        return next;
    }
    g_f248_calls.fetch_add(1u,std::memory_order_relaxed);
    const DWORD camera_thread=g_game_camera_thread_id.load(std::memory_order_acquire);
    if (!camera_thread || camera_thread!=GetCurrentThreadId()) {
        g_f248_foreign_thread.fetch_add(1u,std::memory_order_relaxed);
        g_f248_reentrant=false;
        return next;
    }
    const auto node=reinterpret_cast<std::uintptr_t>(first_child);
    const auto root=g_f248_root.load(std::memory_order_acquire);
    const auto actor=g_f248_so.load(std::memory_order_acquire);
    const auto intel=g_f248_intel.load(std::memory_order_acquire);
    const auto b3=g_f248_b3.load(std::memory_order_acquire);
    const auto rules=g_f248_rules.load(std::memory_order_acquire);
    const auto words=g_f248_words.load(std::memory_order_acquire);
    if (!node || node<0x10020u || node!=root+16u ||
        reinterpret_cast<std::uintptr_t>(superobject)!=actor ||
        !root || !actor || !intel || !b3 || !rules || !words || !output) {
        g_f248_reentrant=false;
        return next;
    }
    // All ordinary F248 calls have ALREADY forwarded to the native
    // handler. Only inspect the exact function child of the approved
    // director's b3/rule1 K1 root. No general keyword interception.
    std::uint32_t root_keyword=0,func_id=0,active_b=0,live_rules=0,live_root=0;
    std::uint32_t result_value=0,result_type=0;
    std::uint8_t root_depth=0,root_type=0,func_type=0;
    bool nomovies=false,handed_over=false;
    const bool valid =
        read_u32(root,root_keyword) && root_keyword==1u &&
        read_u8(root+6u,root_depth) && root_depth==1u &&
        read_u8(root+7u,root_type) && root_type==0u &&
        read_u32(root+8u,func_id) && func_id==248u &&
        read_u8(root+15u,func_type) && func_type==3u &&
        read_u32(intel+8u,active_b) && std::uintptr_t(active_b)==b3 &&
        read_u32(b3,live_rules) && std::uintptr_t(live_rules)==rules &&
        read_u32(rules+4u,live_root) && std::uintptr_t(live_root)==root &&
        game_story_bit(words,kNoMoviesCheatBit,nomovies) && !nomovies &&
        game_story_bit(words,kLearnHandoverBit,handed_over) &&
        (!handed_over || learn10_live_replay_director(actor,intel,b3)) &&
        read_u32(reinterpret_cast<std::uintptr_t>(output),result_value) &&
        read_u32(reinterpret_cast<std::uintptr_t>(output)+12u,result_type);
    if (!valid) {
        g_f248_reentrant=false;
        return next;
    }
    r2fix::Learn10F248Sample sample{};
    sample.actor_so=reinterpret_cast<std::uintptr_t>(superobject);
    sample.expected_director_so=actor;
    sample.intelligence=intel;
    sample.expected_intelligence=intel;
    sample.behaviour=std::uintptr_t(active_b);
    sample.expected_behaviour_b3=b3;
    sample.root_node=root;
    sample.function_node=node-8u;
    sample.function_id=func_id;
    sample.output_type=result_type;
    sample.output_value=result_value;
    sample.elapsed_ms=DWORD(GetTickCount()-g_f248_armed_at.load(std::memory_order_acquire));
    sample.approved_cd=true; // code/table checked exactly before installing
    sample.skip_cinematics_enabled=g_f248_enabled.load(std::memory_order_acquire);
    sample.exact_script=true; // fingerprinted on this exact b3/rule1 during arm
    sample.live_learn10=g_f248_armed.load(std::memory_order_acquire) &&
        g_current_level && r2fix::is_first_playable_level(g_current_level);
    sample.first_visit=!handed_over;
    sample.verified_replay_director=handed_over; // exact replay director checked above
    sample.nomovies_bit_known_off=true; // story1188 read as false above
    sample.handover_incomplete=true;
    sample.root_is_ifnot=true; // K1 root just checked above
    sample.function_node_is_type3=true;
    sample.function_result_known=true; // original F248 result, not a guess
    if (g_f248_enabled.load(std::memory_order_acquire) &&
        r2fix::learn10_f248_scope_matches(sample)) {
        g_f248_matches.fetch_add(1u,std::memory_order_relaxed);
        // Writable ephemeral AI_tdstGetSetParam value produced by the
        // original handler. Never modify a game progress/story word.
        const LONG prior=InterlockedCompareExchange(
            reinterpret_cast<volatile LONG*>(output),LONG(1),LONG(0));
        if (prior==0)
            g_f248_overrides.fetch_add(1u,std::memory_order_relaxed);
    }
    g_f248_reentrant=false;
    return next;
}

bool learn10_f248_install_slot() {
    if (!g_f248_enabled.load(std::memory_order_acquire) ||
        g_f248_slot_installed.load(std::memory_order_acquire)) return false;
    const auto base=g_approved_exe_base.load(std::memory_order_acquire);
    if (!base || base!=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)))
        return false;
    auto* slot=reinterpret_cast<PVOID volatile*>(base+kF248TableSlotRva);
    const auto native=reinterpret_cast<PVOID>(base+kF248OriginalRva);
    if (!learn10_f248_writable_slot(
            reinterpret_cast<std::uintptr_t>(slot)) ||
        std::memcmp(reinterpret_cast<const void*>(native),
                    kF248OriginalPrefix,sizeof(kF248OriginalPrefix))!=0)
        return false;
    std::uint32_t current=0;
    if (!read_u32(reinterpret_cast<std::uintptr_t>(slot),current) ||
        std::uintptr_t(current)!=reinterpret_cast<std::uintptr_t>(native))
        return false;
    g_f248_original.store(
        reinterpret_cast<F248Function>(native),std::memory_order_release);
    if (InterlockedCompareExchangePointer(
            slot,reinterpret_cast<PVOID>(&learn10_f248_hook),native)!=native)
        return false;
    g_f248_slot_installed.store(true,std::memory_order_release);
    log_line("RUNTIME-LEARN10-F248: phase=hook-installed table_slot_rva=0x0A5C20 native_original_rva=0x07A8E0 story_bit1188_readonly=1 script_bytes_untouched=1");
    return true;
}

void learn10_f248_disarm(const char* reason) {
    if (!g_f248_slot_installed.load(std::memory_order_acquire)) return;
    g_f248_armed.store(false,std::memory_order_release);
    const auto base=g_approved_exe_base.load(std::memory_order_acquire);
    auto* slot=reinterpret_cast<PVOID volatile*>(base+kF248TableSlotRva);
    const auto native=reinterpret_cast<PVOID>(base+kF248OriginalRva);
    const auto hook=reinterpret_cast<PVOID>(&learn10_f248_hook);
    const bool safe=base && learn10_f248_writable_slot(
        reinterpret_cast<std::uintptr_t>(slot));
    const bool restored=safe &&
        InterlockedCompareExchangePointer(slot,native,hook)==hook;
    if(restored)
        g_f248_slot_installed.store(false,std::memory_order_release);
    char line[256]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-LEARN10-F248: phase=disarmed reason=%s slot_restored=%u calls=%u matches=%u overrides=%u foreign_thread=%u enter_edges=%u active_ms=%lu story_bit1188_never_written=1",
        reason,unsigned(restored),
        g_f248_calls.load(std::memory_order_relaxed),
        g_f248_matches.load(std::memory_order_relaxed),
        g_f248_overrides.load(std::memory_order_relaxed),
        g_f248_foreign_thread.load(std::memory_order_relaxed),
        g_f248_enter_edges,
        static_cast<unsigned long>(DWORD(GetTickCount()-g_f248_armed_at.load(std::memory_order_acquire))));
    log_line(line);
    if(!restored)
        log_line("RUNTIME-LEARN10-F248: WARNING callback slot restoration failed; overrides disabled");
}

void learn10_f248_try_arm(bool handed_over,DWORD elapsed) {
    if (!g_f248_enabled.load(std::memory_order_acquire) ||
        g_f248_attempted || !g_learn_intro_seen ||
        (handed_over && !g_learn_replay_visit.active()) ||
        elapsed>3000u || !g_learn_script_probe_done ||
        !g_progress_words || !g_observed_director_superobject ||
        !g_observed_director_behaviours || !g_observed_director_intelligence ||
        g_observed_director_index!=3)
        return;
    g_f248_attempted=true; // fail closed; no retry after unknown script
    bool original_nomovies=false,first_visit_handover=false;
    std::uint32_t active_b=0,rules=0,root=0,keyword=0,fn=0;
    std::uint8_t depth=0,type=0,fn_type=0;
    const auto b3=g_observed_director_behaviours+3u*12u;
    const bool ready=
        g_game_camera_thread_id.load(std::memory_order_acquire)==GetCurrentThreadId() &&
        game_story_bit(g_progress_words,kNoMoviesCheatBit,original_nomovies) &&
        !original_nomovies &&
        game_story_bit(g_progress_words,kLearnHandoverBit,first_visit_handover) &&
        (!first_visit_handover ||
         learn10_live_replay_director(g_observed_director_superobject,
                                      g_observed_director_intelligence,b3)) &&
        read_u32(g_observed_director_intelligence+8u,active_b) &&
        std::uintptr_t(active_b)==b3 &&
        learn10_f248_original_scripts_match(g_observed_director_behaviours) &&
        read_u32(b3,rules) && rules &&
        read_u32(std::uintptr_t(rules)+4u,root) && root &&
        read_u32(root,keyword) && keyword==1u &&
        read_u8(std::uintptr_t(root)+6u,depth) && depth==1u &&
        read_u8(std::uintptr_t(root)+7u,type) && type==0u &&
        read_u32(std::uintptr_t(root)+8u,fn) && fn==248u &&
        read_u8(std::uintptr_t(root)+15u,fn_type) && fn_type==3u;
    if (!ready) {
        log_line("RUNTIME-LEARN10-F248: phase=refused reason=not-first-visit-b3-or-approved-original-script");
        return;
    }
    // Publish all exact per-actor pointers before hooking the global
    // native function table; other calls are always forwarded unchanged.
    g_f248_so.store(g_observed_director_superobject,std::memory_order_release);
    g_f248_intel.store(g_observed_director_intelligence,std::memory_order_release);
    g_f248_b3.store(b3,std::memory_order_release);
    g_f248_rules.store(rules,std::memory_order_release);
    g_f248_root.store(root,std::memory_order_release);
    g_f248_words.store(g_progress_words,std::memory_order_release);
    g_f248_armed_at.store(GetTickCount(),std::memory_order_release);
    g_f248_calls.store(0,std::memory_order_release);
    g_f248_matches.store(0,std::memory_order_release);
    g_f248_overrides.store(0,std::memory_order_release);
    g_f248_foreign_thread.store(0,std::memory_order_release);
    g_f248_enter_was_down=(GetAsyncKeyState(VK_RETURN)&0x8000)!=0;
    g_f248_enter_edges=0;
    if (!learn10_f248_install_slot()) {
        log_line("RUNTIME-LEARN10-F248: phase=refused reason=unapproved-or-unwritable-native-F248-slot");
        return;
    }
    g_f248_armed.store(true,std::memory_order_release);
    g_f248_ever_armed.store(true,std::memory_order_release);
    char line[220]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-LEARN10-F248: phase=armed t=%ums director=3 native=F248 temporary_output_0_to_1=1 story_bit1188_readonly=1 lifetime=verified-director-context",
        unsigned(DWORD(GetTickCount()-g_learn_intro_start)));
    log_line(line);
    if(g_learn_replay_visit.active())
        log_line("RUNTIME-LEARN10-F248: scope=verified-replay; exact suspended director, story bit1091 not a completion proof");
}

void learn10_f248_poll() {
    if (!g_f248_slot_installed.load(std::memory_order_acquire)) return;
    if (!g_f248_armed.load(std::memory_order_acquire)) {
        learn10_f248_disarm("not-armed");
        return;
    }

    // Maintain the exact original native input branch throughout the
    // verified cinematic, including an input after five seconds. The
    // callback also checks its exact actor/rule/story on every call.
    r2fix::Learn10F248Lifetime lifetime{};
    lifetime.enabled=g_f248_enabled.load(std::memory_order_acquire);
    lifetime.live_learn10=g_current_level &&
        r2fix::is_first_playable_level(g_current_level);
    if (lifetime.enabled && lifetime.live_learn10) {
        const auto words=g_f248_words.load(std::memory_order_acquire);
        lifetime.story_readable=words &&
            game_story_bit(words,kNoMoviesCheatBit,lifetime.nomovies) &&
            game_story_bit(words,kLearnHandoverBit,lifetime.handed_over);
        const auto intel=g_f248_intel.load(std::memory_order_acquire);
        const auto b3=g_f248_b3.load(std::memory_order_acquire);
        const auto rules=g_f248_rules.load(std::memory_order_acquire);
        const auto root=g_f248_root.load(std::memory_order_acquire);
        std::uint32_t behaviour=0,live_rules=0,live_root=0,keyword=0,fn=0;
        std::uint8_t depth=0,type=0,fn_type=0;
        lifetime.director_readable=intel && b3 &&
            read_u32(intel+8u,behaviour);
        lifetime.same_behaviour=lifetime.director_readable &&
            std::uintptr_t(behaviour)==b3;
        lifetime.verified_replay_director=lifetime.handed_over &&
            learn10_live_replay_director(g_f248_so.load(std::memory_order_acquire),intel,b3);
        lifetime.same_rule_root=lifetime.same_behaviour && rules && root &&
            read_u32(b3,live_rules) && std::uintptr_t(live_rules)==rules &&
            read_u32(rules+4u,live_root) && std::uintptr_t(live_root)==root &&
            read_u32(root,keyword) && keyword==1u &&
            read_u8(root+6u,depth) && depth==1u &&
            read_u8(root+7u,type) && type==0u &&
            read_u32(root+8u,fn) && fn==248u &&
            read_u8(root+15u,fn_type) && fn_type==3u;
    }
    const char* reason=r2fix::learn10_f248_disarm_reason(lifetime);
    if(reason) {
        learn10_f248_disarm(reason);
        return;
    }
    const bool down=(GetAsyncKeyState(VK_RETURN)&0x8000)!=0;
    if(down && !g_f248_enter_was_down) ++g_f248_enter_edges;
    g_f248_enter_was_down=down;
}

void learn10_f248_handover() {
    if (!g_f248_ever_armed.load(std::memory_order_acquire))return;
    bool nomovies=false;
    const bool known=game_story_bit(g_progress_words,kNoMoviesCheatBit,nomovies);
    char msg[220]{};
    std::snprintf(msg,sizeof(msg),
        "RUNTIME-LEARN10-F248: phase=handover-verification status=%s known=%u bit1188=%u overrides=%u slot_restored=%u (temporary-output-only)",
        (known&&!nomovies&&!g_f248_slot_installed.load(std::memory_order_acquire)&&
         g_f248_overrides.load(std::memory_order_acquire)>0)?"pass":"INCONCLUSIVE",
        unsigned(known),unsigned(nomovies),
        g_f248_overrides.load(std::memory_order_acquire),
        unsigned(!g_f248_slot_installed.load(std::memory_order_acquire)));
    log_line(msg);
}
#endif // RAYMAN2FIX_LEARN10_F248_FEATURE

void log_native_gate_history(DWORD elapsed) {
    if (!g_log || g_director_gate_history_reported) return;
    g_director_gate_history_reported=true;
    const auto& trace=g_director_gate_history;
    char message[320]{};
    std::snprintf(message,sizeof(message),
        "RUNTIME-INTRO: director-gate-history t=%ums total=%u retained=%u dropped=%u var110_eq1=%u var83_last=%d var14_last=%d (read-only, last changes)",
        unsigned(elapsed),unsigned(trace.total),
        unsigned(trace.retained()),unsigned(trace.dropped()),
        unsigned(trace.var110_equal_one),
        int(static_cast<std::int32_t>(g_director_var83.previous)),
        int(static_cast<std::int32_t>(g_director_var14.previous)));
    log_line(message);
    for(std::size_t i=0;i<trace.retained();++i) {
        const auto& e=trace.chronological(i);
        std::snprintf(message,sizeof(message),
            "RUNTIME-INTRO: director-gate-event t=%ums var%u old=%u new=%u phase_valid=0x%02X v16=%d v95=%d v96=%d (observed, not written)",
            unsigned(e.elapsed_ms),unsigned(e.variable),
            unsigned(e.previous),unsigned(e.current),
            unsigned(e.phase.valid),int(e.phase.v16),
            int(e.phase.v95),int(e.phase.v96));
        log_line(message);
    }
}

// Director identification must not depend on Debug.Log or research traces.
// Standard builds use the bounded read-only scene recognizer to obtain
// the strictly checked F248 director pointers without dumping frame data.
// No actor/script memory changes occur here.
#if RAYMAN2FIX_LEARN10_F248_FEATURE
void observe_learn10_f248_director_without_log(DWORD elapsed) {
    if ((kResearchProbes && g_log) || !g_f248_enabled.load(std::memory_order_acquire) ||
        !g_learn_intro_seen || g_f248_attempted || g_learn_script_probe_done ||
        elapsed>3000u || !g_current_level ||
        !r2fix::is_first_playable_level(g_current_level) ||
        g_game_camera_thread_id.load(std::memory_order_acquire)!=GetCurrentThreadId())
        return;
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    std::uint32_t ray_so=0;
    if (!base || !read_u32(base+kRaymanSuperObjectRva,ray_so) || !ray_so)
        return;
    const auto director=sample_natural_director(ray_so);
    if (director.matches!=1 || !director.superobject ||
        !director.intelligence || !director.behaviours ||
        director.counters.current_behaviour_index!=3)
        return;
    g_observed_director_superobject=director.superobject;
    g_observed_director_intelligence=director.intelligence;
    g_observed_director_behaviours=director.behaviours;
    g_observed_director_index=director.counters.current_behaviour_index;
    g_learn_script_probe_done=true;
}
#endif

#if RAYMAN2FIX_LEARN10_F248_FEATURE
#ifdef RAYMAN2FIX_BUNDLED_SDL3
std::uint32_t sdl_fresh_actions(r2fix::PadContext expected) noexcept;
#endif
// Read-only input trace, independent of whether the F248 slot is armed.
// A refused or completed intro must not look like a lost button press.
void trace_learn10_skip_input() {
    static unsigned previous=0,reports=0;
    if(!g_current_level || !r2fix::is_first_playable_level(g_current_level)) {
        previous=reports=0;
        return;
    }
    if(!g_log || !g_f248_enabled.load(std::memory_order_acquire) ||
       !game_window_is_foreground()) {
        previous=0;
        return;
    }
    unsigned mask=0;
    if(GetAsyncKeyState(VK_RETURN)&0x8000)mask|=1u;
    if(GetAsyncKeyState(VK_SPACE)&0x8000)mask|=2u;
    if(GetAsyncKeyState(VK_ESCAPE)&0x8000)mask|=4u;
#ifdef RAYMAN2FIX_BUNDLED_SDL3
    if(sdl_fresh_actions(r2fix::PadContext::learn_cinematic)&
       r2fix::pad_action_bit(r2fix::PadAction::skip))mask|=8u;
#endif
    const auto edges=mask&~previous;
    previous=mask;
    // Once the first handover is complete, gameplay Space is not an
    // intro request. Still report the initial already-playable refusal
    // in the existing entry diagnostic.
    if(!edges || !g_learn_intro_seen || g_learn_handover || reports>=32u)return;
    ++reports;
    bool handover=false;
    const bool known=game_story_bit(g_progress_words,kLearnHandoverBit,handover);
    char line[280]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-LEARN10-INPUT: elapsed_ms=%lu edges=0x%x (1=Enter,2=Space,4=Esc,8=pad) armed=%u slot=%u story1091_known=%u story1091=%u director=%d overrides=%u",
        static_cast<unsigned long>(DWORD(GetTickCount()-g_learn_intro_start)),
        edges,unsigned(g_f248_armed.load(std::memory_order_acquire)),
        unsigned(g_f248_slot_installed.load(std::memory_order_acquire)),
        unsigned(known),unsigned(handover),g_observed_director_index,
        g_f248_overrides.load(std::memory_order_relaxed));
    log_line(line);
}
#endif

void poll_learn_intro_skip() {
#if RAYMAN2FIX_LEARN10_F248_FEATURE
    const bool was_replay=g_learn_replay_visit.active();
    g_learn_replay_visit.observe(
        r2fix::is_second_intro(g_current_level),
        r2fix::is_first_playable_level(g_current_level),
        !g_current_level || !*g_current_level,GetTickCount());
    if(!was_replay && g_learn_replay_visit.active()) {
        g_learn_replay_saw_suspended=false;
        g_learn_replay_sample_logged=false;
        g_learn_replay_last_ray=g_learn_replay_last_story=-2;
        log_line("RUNTIME-LEARN10-REPLAY: accepted native Jail20 replay arrival");
    }
    if(kResearchProbes)trace_learn10_skip_input();
    learn10_f248_poll();
#endif
    if (!g_current_level) {
#if RAYMAN2FIX_LEARN10_F248_FEATURE
        learn10_f248_disarm("no-active-level");
#endif
        return;
    }
    if (!r2fix::is_first_playable_level(g_current_level)) {
#if RAYMAN2FIX_LEARN10_F248_FEATURE
        learn10_f248_disarm("level-left");
        g_f248_attempted=false;
        g_f248_ever_armed.store(false,std::memory_order_release);
#endif
        g_progress_words = 0;
        g_learn_logged = false;
        g_learn_intro_seen = false;
        g_learn_handover = false;
        g_learn_handover_start = 0;
        g_learn_intro_start = 0;
        g_learn_trace_index = 0;
        g_learn_first_valid_seen = false;
        g_learn_script_probe_done = false;
        g_learn_nomovies_conditions_logged = false;
        g_observed_director_intelligence = 0;
        g_observed_director_behaviours = 0;
#if RAYMAN2FIX_LEARN10_F248_FEATURE
        g_observed_director_superobject = 0;
#endif
        g_observed_director_index = -1;
        g_have_ray_state = false;
        g_last_ray_custom = 0;
        g_last_ray_flags = 0;
        g_learn_change_snapshots = 0;
        g_director_var50={};
        g_director_var110={};
        g_director_var83={};
        g_director_var14={};
        g_director_var16={};
        g_director_var95={};
        g_director_var96={};
        g_director_gate_history={};
        g_director_gate_history_reported=false;
        return;
    }
    if (!g_progress_words) {
        g_progress_words = find_story_words();
        if (g_progress_words)
            log_line("RUNTIME-INTRO: learn_10 progress array located via Fix actor variable 42");
    }
    if (!g_progress_words) {
        if (!g_learn_logged) {
            g_learn_logged = true;
            log_line("RUNTIME-INTRO: learn_10 progress unavailable; skip disabled");
        }
        return;
    }
    bool handed_over = false;
    if (!game_story_bit(g_progress_words, kLearnHandoverBit, handed_over))
        return;
    if (!g_learn_logged) {
        bool nomovies=false;
        const bool known=game_story_bit(g_progress_words,
                                        kNoMoviesCheatBit,nomovies);
        char flag[180]{};
        std::snprintf(flag,sizeof(flag),
            "RUNTIME-INTRO: nomovies-flag at-entry known=%u enabled=%u bit=1188 (read-only; never modified)",
            unsigned(known),unsigned(nomovies));
        log_line(flag);
        g_learn_logged = true;
        g_learn_intro_seen = !handed_over;
#if RAYMAN2FIX_LEARN10_F248_FEATURE
        if(g_learn_replay_visit.active())g_learn_intro_seen=true;
#endif
        g_learn_intro_start = GetTickCount();
#if RAYMAN2FIX_LEARN10_F248_FEATURE
        if (g_learn_intro_seen && g_f248_enabled.load(std::memory_order_acquire))
            log_line("RUNTIME-INTRO: learn_10 F248 native skip enabled; progress bit1188 read-only");
        else
#endif
        log_line(handed_over
            ? "RUNTIME-INTRO: learn_10 already playable; skip disabled"
            : "RUNTIME-INTRO: learn_10 skip disabled by configuration; natural scene unchanged");
        if (kResearchProbes && g_learn_intro_seen)
            g_learn_first_valid_seen=log_natural_intro_snapshot("opening",0);
    }
    // Sample state changes whenever the callback actually runs; no timer
    // or secondary thread is created. A handover may take 25-40+ seconds.
    const DWORD elapsed=DWORD(GetTickCount()-g_learn_intro_start);
#if RAYMAN2FIX_LEARN10_F248_FEATURE
    bool completed=handed_over;
    if(g_learn_replay_visit.active() && !g_learn_handover) {
        const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        std::uint8_t mode=0xff;
        const bool playing=base && read_u8(base+kIntroEngineModeRva,mode) &&
                           mode==kIntroEnginePlaying;
        std::uint32_t ray=0,custom=0;
        const bool ray_known=learn10_replay_ray_flags(ray,custom);
        const auto suspension=custom&kLearnRaySuspension;
        if(playing && ray_known && suspension==kLearnRaySuspension)
            g_learn_replay_saw_suspended=true;
        const int ray_state=ray_known ? (suspension==0?0:
            suspension==kLearnRaySuspension?2:1):-1;
        completed=r2fix::learn10_replay_handover(true,handed_over,playing,
            ray_known,suspension==0,g_learn_replay_saw_suspended,elapsed);
        if(g_log && (!g_learn_replay_sample_logged ||
           ray_state!=g_learn_replay_last_ray || int(handed_over)!=g_learn_replay_last_story ||
           completed)) {
            char line[240]{};
            std::snprintf(line,sizeof(line),
                "RUNTIME-LEARN10-REPLAY: t=%ums story1091=%u playing=%u ray-suspension=%d saw-suspended=%u complete=%u (read-only)",
                unsigned(elapsed),unsigned(handed_over),unsigned(playing),ray_state,
                unsigned(g_learn_replay_saw_suspended),unsigned(completed));
            log_line(line);
            g_learn_replay_sample_logged=true;
            g_learn_replay_last_ray=ray_state;
            g_learn_replay_last_story=int(handed_over);
        }
    }
    if (!completed)
        observe_learn10_f248_director_without_log(elapsed);
#else
    const bool completed=handed_over;
#endif
    if (kResearchProbes && g_learn_intro_seen && !g_learn_handover && g_log) {
        trace_natural_intro_changes(elapsed);
        // The native exit can remove the director between frames. Stop
        // reading its cached bytes at the FIRST observed exit state.
        if (!handed_over && g_observed_director_index!=1)
            trace_native_exit_gates(elapsed);
    }

    // Consume overdue checkpoints in ONE pass. An earlier build replayed
    // every missed deadline at 32s, creating nine near-duplicate snapshots.
    if (kResearchProbes && !handed_over && g_learn_intro_seen && g_log &&
        g_learn_trace_index<sizeof(kNaturalTraceTimes)/sizeof(kNaturalTraceTimes[0])) {
        const unsigned before=g_learn_trace_index;
        while (g_learn_trace_index <
                   sizeof(kNaturalTraceTimes)/sizeof(kNaturalTraceTimes[0]) &&
               elapsed>=kNaturalTraceTimes[g_learn_trace_index])
            ++g_learn_trace_index;
        if (g_learn_trace_index!=before) {
            if (g_learn_trace_index-before>1) {
                char gap[176]{};
                std::snprintf(gap,sizeof(gap),
                    "RUNTIME-INTRO: %u missed time checkpoints skipped at t=%ums (no retrospective samples)",
                    g_learn_trace_index-before-1,unsigned(elapsed));
                log_line(gap);
            }
            if (log_natural_intro_snapshot("during",elapsed) &&
                !g_learn_first_valid_seen) {
                g_learn_first_valid_seen=true;
                log_line("RUNTIME-INTRO: first valid natural state sampled");
            }
        }
    }
#if RAYMAN2FIX_LEARN10_F248_FEATURE
    if (completed)
        learn10_f248_disarm("verified-handover");
    else
        learn10_f248_try_arm(handed_over,elapsed);
#endif
    if (completed && g_learn_intro_seen && !g_learn_handover) {
        g_learn_handover = true;
#if RAYMAN2FIX_LEARN10_F248_FEATURE
        if(g_learn_replay_visit.active()) {
            g_learn_replay_visit.clear();
            log_line("RUNTIME-LEARN10-REPLAY: handover confirmed by native progress and Rayman release");
        }
#endif
        g_replay_intro_route.note_handover();
        g_learn_handover_start = GetTickCount();
#if RAYMAN2FIX_LEARN10_F248_FEATURE
        if(g_f248_ever_armed.load(std::memory_order_acquire))
            log_line("RUNTIME-INTRO: learn_10 F248 native handover observed (story bit1091; temporary-result route)");
        else
            log_line("RUNTIME-INTRO: learn_10 natural handover observed (story bit1091; F248 not armed)");
        learn10_f248_handover();
#else
        log_line("RUNTIME-INTRO: learn_10 natural handover observed (story bit 1091), no skip requested");
#endif
        bool nomovies=false;
        const bool known=game_story_bit(g_progress_words,
                                       kNoMoviesCheatBit,nomovies);
        char flag[180]{};
        std::snprintf(flag,sizeof(flag),
            "RUNTIME-INTRO: nomovies-flag at-handover known=%u enabled=%u bit=1188 (read-only; never modified)",
            unsigned(known),unsigned(nomovies));
        log_line(flag);
        if(kResearchProbes)
            log_natural_intro_snapshot("handover",DWORD(GetTickCount()-g_learn_intro_start));
    }
    if (handed_over && g_learn_handover_start &&
        DWORD(GetTickCount() - g_learn_handover_start) >= kNaturalHandoverFollowupMillis) {
        g_learn_handover_start = 0;
        if(kResearchProbes) {
            log_natural_intro_snapshot("handover-plus-1s",DWORD(GetTickCount()-g_learn_intro_start));
            log_native_gate_history(DWORD(GetTickCount()-g_learn_intro_start));
        }
    }
}

// Only read native engine state; no writes to GAM_tdstEngineStructure.
// Unknown/unreadable mode must fail closed rather than issuing an early
// level-change request during native level initialization.
std::uintptr_t intro_game_base() {
    return reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
}
int intro_native_engine_mode(std::uintptr_t base) {
    std::uint8_t mode=0xff;
    if(!base || !read_u8(base+kIntroEngineModeRva,mode) ||
       mode>kIntroEnginePlaying)return -1;
    return int(mode);
}
// Small bounded diagnostic; never log arbitrary native game strings.
int intro_next_level_status(std::uintptr_t base) {
    if(!base)return -1;
    char name[30]{};
    SIZE_T got=0;
    if(!ReadProcessMemory(GetCurrentProcess(),
         reinterpret_cast<const void*>(base+kIntroNextLevelRva),
         name,sizeof(name),&got) || got!=sizeof(name) ||
       !std::memchr(name,0,sizeof(name)))return -1;
    if(name[0]==0)return 0; // none
    return std::strcmp(name,kAfterIntroLevel)==0 ? 1 : 2; // expected / other
}
#ifdef RAYMAN2FIX_BUNDLED_SDL3
std::uint32_t sdl_fresh_actions(r2fix::PadContext expected) noexcept;
#endif
void direct_level_prepare_powers(std::uintptr_t base,std::string_view target) noexcept;
// Explicit one-shot test route. RequestLevel is the same deferred
// engine API used by the existing intro transition. No direct writes to
// the engine transition structure or save files, no retry on failed arrival.
// Once the requested map is live, grant its verified progression powers
// in the current native story array only.
bool poll_direct_level_launch() noexcept {
    static const std::string_view target=[]() noexcept -> std::string_view {
        wchar_t raw[30]{};
        const auto n=GetEnvironmentVariableW(L"RAYMAN2FIX_DIRECT_LEVEL",raw,30);
        if(!n || n>=30)return {};
        char ascii[30]{};
        for(DWORD i=0;i<n;++i) {
            if(raw[i]>127)return {};
            ascii[i]=char(raw[i]);
        }
        return r2fix::direct_level_name(std::string_view(ascii,n));
    }();
    if(target.empty())return false;
    static r2fix::DirectLevelGate gate{};
    static bool sent=false,finished=false,reported=false;
    static DWORD sent_at=0;
    if(finished)return false;
    const auto now=GetTickCount();
    const auto base=intro_game_base();
    if(!base || g_game_camera_thread_id.load(std::memory_order_acquire)!=GetCurrentThreadId())return false;
    const auto mode=intro_native_engine_mode(base);
    char current[30]{};
    SIZE_T got=0;
    const bool current_ok=ReadProcessMemory(GetCurrentProcess(),
        reinterpret_cast<const void*>(base+kLevelNameRva),current,sizeof(current),&got) &&
        got==sizeof(current) && std::memchr(current,0,sizeof(current));
    if(sent) {
        if(current_ok && r2fix::pad_scene_equal(current,target) && mode==int(kIntroEnginePlaying) &&
           game_window_is_foreground()) {
            finished=true;
            log_line("RUNTIME-DIRECT-LEVEL: reached requested map in native Playing");
            direct_level_prepare_powers(base,target);
        } else if(DWORD(now-sent_at)>=20000u) {
            finished=true;
            log_line("RUNTIME-DIRECT-LEVEL: arrival not confirmed; no retry");
        }
        return false;
    }
    if(!reported) {
        reported=true;
        char msg[100]{};
        std::snprintf(msg,sizeof(msg),"RUNTIME-DIRECT-LEVEL: armed target=%s",target.data());
        log_line(msg);
    }
    bool menu_ready=false;
#if defined(RAYMAN2FIX_GRAPHICS_MENU_TRACE) && RAYMAN2FIX_GRAPHICS_MENU_TRACE
    if(current_ok && _stricmp(current,"menu")==0 &&
       mode==int(kIntroEnginePlaying) && game_window_is_foreground() &&
       intro_next_level_status(base)==0) {
        r2fix::MenuAiModel model{};
        r2fix::MenuAiState state{};
        menu_ready=r2fix::get_verified_menu_controller(model,state) && state.normal==6 && state.reflex>=0;
    }
#endif
    if(!gate.update(menu_ready,now))return false;
    // Verify the exact x86 request function through its native mode-6
    // branch and return. Independently measured from the owner's CD EXE:
    // RVA 54D0..557C inclusive (173 bytes), FNV-1a DBEA3CAD.
    BYTE code[173]{};
    SIZE_T count=0;
    std::uint32_t hash=2166136261u;
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<=0 || dos->e_lfanew>=0x1000) {
        finished=true;log_line("RUNTIME-DIRECT-LEVEL: refused PE layout");return false;
    }
    const auto* pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if(pe->Signature!=IMAGE_NT_SIGNATURE || pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
       pe->FileHeader.TimeDateStamp!=kOriginalTimestamp ||
       pe->OptionalHeader.SizeOfImage<kIntroNextLevelRva+30u ||
       !ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(base+kRequestLevelRva),code,sizeof(code),&count) ||
       count!=sizeof(code)) {
        finished=true;log_line("RUNTIME-DIRECT-LEVEL: refused executable layout");return false;
    }
    for(auto byte:code)hash=(hash^byte)*16777619u;
    if(hash!=0xDBEA3CADu) {
        finished=true;log_line("RUNTIME-DIRECT-LEVEL: refused native function fingerprint");return false;
    }
    if(intro_native_engine_mode(base)!=int(kIntroEnginePlaying) ||
       intro_next_level_status(base)!=0) {
        finished=true;log_line("RUNTIME-DIRECT-LEVEL: refused concurrent transition");return false;
    }
    sent=true;sent_at=now;
    reinterpret_cast<RequestLevel>(base+kRequestLevelRva)(target.data(),0);
    char msg[180]{};
    std::snprintf(msg,sizeof(msg),"RUNTIME-DIRECT-LEVEL: dispatched target=%s mode_after=%d; await native arrival",
        target.data(),intro_native_engine_mode(base));
    log_line(msg);
    return true;
}
// Read-only Jail_20 command-chain diagnostic. GOG data fingerprints,
// never an input override, scene function call, or write to game memory.
// Pointers are only cached while the same level is in native Playing.
struct Jail20TraceActor {
    std::uint32_t so=0, standard=0, mind=0, model=0, table=0, count=0;
};
bool jail20_field(std::uint32_t base,unsigned offset,std::uint32_t& v) {
    return base>=0x10000u && base<=0xffffffffu-offset &&
           read_u32(std::uintptr_t(base)+offset,v);
}
bool jail20_actor(std::uint32_t so,Jail20TraceActor& a) {
    std::uint32_t type=0,actor=0,back=0,brain=0,desc=0;
    a={};
    a.so=so;
    return jail20_field(so,0,type) && type==2 &&
           jail20_field(so,4,actor) && jail20_field(actor,4,a.standard) &&
           jail20_field(a.standard,12,back) && back==so &&
           jail20_field(actor,12,brain) && jail20_field(brain,0,a.mind) &&
           jail20_field(a.mind,0,a.model) && jail20_field(a.model,0,desc) &&
           jail20_field(desc,0,a.table) && a.table>=0x10000u &&
           jail20_field(desc,4,a.count) && a.count>0 && a.count<=100;
}
bool jail20_ids(const Jail20TraceActor& a,unsigned family,unsigned model,unsigned personal) {
    std::uint32_t f=0,m=0,p=0;
    return jail20_field(a.standard,0,f) && jail20_field(a.standard,4,m) &&
           jail20_field(a.standard,8,p) && f==family && m==model && p==personal;
}
bool jail20_node(std::uint32_t nodes,unsigned i,unsigned param,
                 unsigned depth,unsigned type) {
    std::uint32_t p=0;
    std::uint8_t d=0,t=0;
    return i<8192 && jail20_field(nodes,8*i,p) && p==param &&
           nodes<=0xffffffffu-(8*i+7) &&
           read_u8(std::uintptr_t(nodes)+8*i+6,d) && d==depth &&
           read_u8(std::uintptr_t(nodes)+8*i+7,t) && t==type;
}
bool jail20_rule(const Jail20TraceActor& a,unsigned b,unsigned r,std::uint32_t& nodes) {
    std::uint32_t rules=0;
    std::uint8_t count=0;
    return b<a.count && r<64 && jail20_field(a.table,12*b,rules) &&
           a.table<=0xffffffffu-(12*b+8) &&
           read_u8(std::uintptr_t(a.table)+12*b+8,count) && r<count &&
           jail20_field(rules,4*r,nodes) && nodes>=0x10000u;
}
bool jail20_owner_shape(const Jail20TraceActor& a) {
    std::uint32_t n=0;
    return a.count==3 && jail20_ids(a,2,12,12) &&
           jail20_rule(a,1,0,n) &&
           jail20_node(n,2,46,2,3) && jail20_node(n,9,6,2,4) &&
           jail20_node(n,31,2,5,12) && jail20_node(n,33,86,4,4) &&
           jail20_node(n,39,99,6,12) && jail20_node(n,41,86,5,4) &&
           jail20_node(n,43,0,0,8);
}
bool jail20_var(const Jail20TraceActor& a,unsigned index,unsigned kind,
                unsigned expected_offset,unsigned size,std::uint32_t& at) {
    std::uint32_t mem=0,ref=0,decl=0,infos=0,buffer=0,bytes=0,off=0,t=0;
    std::uint8_t count=0;
    if(index>=120 || !jail20_field(a.mind,12,mem) ||
       !jail20_field(mem,0,ref) || !jail20_field(ref,0,decl) ||
       !jail20_field(decl,4,infos) || !jail20_field(decl,8,bytes) ||
       bytes!=4147u || decl>0xffffffffu-12u ||
       !read_u8(std::uintptr_t(decl)+12,count) || count!=120u ||
       !jail20_field(mem,8,buffer) || !jail20_field(infos,16*index,off) ||
       !jail20_field(infos,16*index+4,t) || t!=kind ||
       off!=expected_offset || off>bytes || size>bytes-off ||
       buffer<0x10000u || buffer>0xffffffffu-off-size)return false;
    at=buffer+off;
    return true;
}
bool jail20_producer_shape(const Jail20TraceActor& a,unsigned personal,
                           unsigned slot,std::uint32_t owner) {
    std::uint32_t arr=0,element=0,target=0;
    std::uint8_t count=0;
    return a.count==9 && jail20_ids(a,13,14,personal) &&
           jail20_var(a,0,18,0,88,arr) &&
           jail20_field(arr,0,element) && element==9 &&
           read_u8(std::uintptr_t(arr)+4,count) && count==20 &&
           slot<count && jail20_field(arr,8+4*slot,target) && target==owner;
}
int jail20_behaviour(const Jail20TraceActor& a) {
    std::uint32_t intelligence=0,current=0;
    if(!jail20_field(a.mind,4,intelligence) ||
       !jail20_field(intelligence,8,current) || current<a.table)return -1;
    const auto delta=current-a.table;
    return delta%12==0 && delta/12<a.count ? int(delta/12) : -1;
}
#ifdef RAYMAN2FIX_BUNDLED_SDL3
const r2fix::RumbleModeSelection& gamepad_rumble_selection() {
    // The absent override selects the validated gameplay feedback candidate.
    // Explicit values preserve the old diagnostic modes (0 disables rumble).
    static const auto selection=[] {
        wchar_t value[4]{};
        SetLastError(ERROR_SUCCESS);
        const auto length=GetEnvironmentVariableW(L"RAYMAN2FIX_RUMBLE_PROBE",value,4);
        const bool present=length!=0 || GetLastError()!=ERROR_ENVVAR_NOT_FOUND;
        const auto selected=r2fix::select_rumble_mode(g_gamepad_vibration,present,
            length<4u?std::wstring_view(value,length):std::wstring_view{});
        if(g_log) {
            char msg[320]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-CONFIG: mode=%u source=%s GamepadVibration=%u shell_scan=%u crush=%u rocket=%u checkpoint_death=%u seat=%u trampoline=%u plank=%u net=%u pontoon=%u climbing_wall=%u remaining_support=%u flying_shell=%u rhop=%u",
                selected.mode,!g_gamepad_vibration?"ini-disabled":selected.explicit_probe?"override":"default",
                unsigned(g_gamepad_vibration),
                unsigned(selected.shell_scan()),unsigned(selected.crush_enabled()),unsigned(selected.rocket_enabled()),
                unsigned(selected.checkpoint_death_enabled()),unsigned(selected.seat_enabled()),unsigned(selected.trampoline_enabled()),unsigned(selected.plank_enabled()),unsigned(selected.net_enabled()),unsigned(selected.pontoon_enabled()),unsigned(selected.climbing_wall_enabled()),unsigned(selected.remaining_support_enabled()),unsigned(selected.flying_shell_enabled()),unsigned(selected.rhop_enabled()));
            log_line(msg);
        }
        return selected;
    }();
    return selection;
}
#endif

// First-visit landing feedback. Optional mode 1 observes without motors;
// mode 2 retains verbose diagnostics. No native state writes.
// Use the actual verified director->stand-in relationship; do not assume
// that the gameplay Rayman actor performs the scripted fall.
unsigned intro_impact_probe_mode() {
    static const unsigned mode=[] {
        wchar_t value[2]{};
        if(GetEnvironmentVariableW(L"RAYMAN2FIX_INTRO_IMPACT_PROBE",value,2)!=1u)return 0u;
        return value[0]==L'1'?1u:value[0]==L'2'?2u:0u;
    }();
    return mode;
}
r2fix::IntroLandingPolicy intro_landing_policy() {
    // All callers run after launcher settings are initialized.
    static const auto policy=[] {
        bool standard_motors=false;
#ifdef RAYMAN2FIX_BUNDLED_SDL3
        const auto& rumble=gamepad_rumble_selection();
        standard_motors=!rumble.explicit_probe && rumble.mode==22u;
#endif
        return r2fix::select_intro_landing_policy(standard_motors,g_log,intro_impact_probe_mode());
    }();
    return policy;
}
r2fix::IntroLandingGate g_intro_landing_gate{};
bool g_intro_landing_route=false,g_intro_landing_pending=false;
DWORD g_intro_landing_sample_tick=0,g_intro_landing_pending_tick=0;
void invalidate_intro_landing_route() noexcept {
    g_intro_landing_route=g_intro_landing_pending=false;
    g_intro_landing_gate.invalidate();
}
void poll_intro_landing() {
    const auto policy=intro_landing_policy();
    if(!policy.observe() ||
       g_game_camera_thread_id.load(std::memory_order_acquire)!=GetCurrentThreadId())
        return;
    static bool in_level=false, started=false, sampled=false, scanned=false, finished=false;
    static DWORD entry=0,last_sample=0,last_scan=0;
    static unsigned reports=0,scans=0;
    static std::uintptr_t director_so=0,words=0;
    const DWORD now=GetTickCount();
    // Avoid a native level-name read at render frequency when there is
    // no active first-visit observer. Never throttle the actual fall.
    static bool checked_level=false;
    static DWORD last_level_check=0;
    if((!in_level || finished) && checked_level && DWORD(now-last_level_check)<250u)return;
    checked_level=true;last_level_check=now;
    const auto base=intro_game_base();
    char level[30]{};
    SIZE_T copied=0;
    const bool learn=base && ReadProcessMemory(GetCurrentProcess(),
        reinterpret_cast<const void*>(base+kLevelNameRva),level,sizeof(level),&copied) &&
        copied==sizeof(level) && std::memchr(level,0,sizeof(level)) &&
        r2fix::is_first_playable_level(level);
    if(!learn) {
        if(started && !finished)log_line("RUNTIME-INTRO-IMPACT: end=level-left");
        in_level=started=sampled=scanned=finished=false;
        scans=0;director_so=words=0;
        if(!policy.trace)reports=0;
        invalidate_intro_landing_route();
        g_intro_landing_gate={};
        return;
    }
    if(!in_level) {
        in_level=true;entry=now;
        log_line(policy.motor?
            "RUNTIME-INTRO-IMPACT: stage=learn_10-entry motor=1":
            "RUNTIME-INTRO-IMPACT: stage=learn_10-entry read-only=1 motors=unchanged");
    }
    if(finished || reports>=800u) {invalidate_intro_landing_route();return;}
    std::uint8_t pause=1;
    if(intro_native_engine_mode(base)!=int(kIntroEnginePlaying) ||
       !game_window_is_foreground() || !read_u8(base+0xB9BC8u,pause) || pause) {
        director_so=words=0;sampled=scanned=false;
        invalidate_intro_landing_route();return;
    }
    if(sampled && DWORD(now-last_sample)<50u)return;
    sampled=true;last_sample=now;
    if(!words)words=find_story_words();
    bool handed_over=false,nomovies=false;
    if(!game_story_bit(words,kLearnHandoverBit,handed_over) ||
       !game_story_bit(words,kNoMoviesCheatBit,nomovies)) {
        words=0;invalidate_intro_landing_route();return;
    }
    if(handed_over || nomovies) {
        log_line(handed_over?"RUNTIME-INTRO-IMPACT: end=native-handover-or-already-playable":
                             "RUNTIME-INTRO-IMPACT: end=nomovies-active");
        finished=true;director_so=words=0;
        invalidate_intro_landing_route();return;
    }
    std::uint32_t ray=0;
    if(!read_u32(base+kRaymanSuperObjectRva,ray) || !ray) {
        invalidate_intro_landing_route();return;
    }
    if(!director_so) {
        if(scanned && DWORD(now-last_scan)<500u)return;
        if(scans>=24u) {
            log_line("RUNTIME-INTRO-IMPACT: end=director-search-budget");
            finished=true;invalidate_intro_landing_route();return;
        }
        ++scans;scanned=true;last_scan=now;
        const auto candidate=sample_natural_director(ray);
        if(candidate.matches!=1 || !candidate.superobject) {
            invalidate_intro_landing_route();return;
        }
        director_so=candidate.superobject;
    }
    r2fix::IntroDirectorScanStats stats{};
    const auto director=r2fix::recognize_intro_director(director_so,ray,
        [](std::uintptr_t p,std::uint32_t& v){return read_u32(p,v);},
        [](std::uintptr_t p,std::uint8_t& v){return read_u8(p,v);},&stats);
    if(!director.valid()) {
        director_so=0;
        invalidate_intro_landing_route();return;
    }
    if(!started) {
        started=true;
        log_line("RUNTIME-INTRO-IMPACT: stage=verified-director read-only=1");
    }
    // The validated route combines the measured phase edge with the
    // complete fall; a phase change on its own is not a collision event.
    unsigned k16=0,k95=0,k96=0,k110=0;
    std::int32_t v16=0,v95=0,v96=0,v110=0;
    const unsigned valid=
        (read_director_phase_integer(director.superobject,16,k16,v16)?1u:0u) |
        (read_director_phase_integer(director.superobject,95,k95,v95)?2u:0u) |
        (read_director_phase_integer(director.superobject,96,k96,v96)?4u:0u) |
        (read_director_phase_integer(director.superobject,110,k110,v110)?8u:0u);
    float pos[3]{};
    const bool pos_ok=read_superobject_position(director.standin_superobject,pos);
    Jail20TraceActor standin{};
    const bool actor_ok=jail20_actor(std::uint32_t(director.standin_superobject),standin);
    std::uint32_t family=0,model=0,personal=0;
    const bool ids=actor_ok && jail20_field(standin.standard,0,family) &&
        jail20_field(standin.standard,4,model) && jail20_field(standin.standard,8,personal);
    const int standin_b=actor_ok?jail20_behaviour(standin):-1;
    // The observed initial scripted fall has a distinct authenticated
    // director/stand-in and phase edge, not any ordinary gameplay fall.
    const bool landing_scope=ids && family==22u && model==31u && personal==51u &&
        standin.count==2u && standin_b==1 && stats.current_behaviour_index==3 &&
        valid==0xFu && v16==1 && v96==0 && v110==0 && pos_ok;
    if(!landing_scope)invalidate_intro_landing_route();
    else {
        g_intro_landing_route=true;
        g_intro_landing_sample_tick=now;
        if(g_intro_landing_gate.update({std::uint32_t(director.superobject),
            std::uint32_t(director.standin_superobject),std::uint32_t(now),int(v95),
            pos[0],pos[1],pos[2]})) {
            g_intro_landing_pending=policy.motor;
            g_intro_landing_pending_tick=now;
            char mark[200]{};
            std::snprintf(mark,sizeof(mark),
                "RUNTIME-INTRO-IMPACT: candidate=landing t_ms=%u phase=1200-to-2000 z=%.3f motor=%u",
                unsigned(DWORD(now-entry)),double(pos[2]),unsigned(g_intro_landing_pending));
            log_line(mark);
        }
    }
    if(policy.trace) {
        char line[340]{};
        std::snprintf(line,sizeof(line),
            "RUNTIME-INTRO-IMPACT: t_ms=%u director=%d phases=0x%X v16=%d v95=%d v96=%d v110=%d standin_ids=%u family=%u model=%u personal=%u behaviours=%u standin_b=%d pos_valid=%u pos=(%.3f,%.3f,%.3f) read-only=1",
            unsigned(DWORD(now-entry)),stats.current_behaviour_index,valid,int(v16),int(v95),int(v96),int(v110),
            unsigned(ids),unsigned(family),unsigned(model),unsigned(personal),actor_ok?unsigned(standin.count):0u,
            standin_b,unsigned(pos_ok),double(pos[0]),double(pos[1]),double(pos[2]));
        log_line(line);
    }
    if(++reports==800u)log_line("RUNTIME-INTRO-IMPACT: end=sample-budget");
}

struct Jail20TraceValues {
    int hp=-1,owner_b=-1,p1_b=-1,p1_idx=-1,p1_command=0,p1_match=-1,
        p2_b=-1,p2_idx=-1,p2_command=0,p2_match=-1;
    bool p1_valid=false,p2_valid=false;
};
bool jail20_producer_values(const Jail20TraceActor& a,std::uint32_t owner,
                            int& behaviour,int& index,int& command,int& match) {
    std::uint32_t idx=0,cmd=0,selected=0,bits=0,target=0;
    std::uint8_t byte=0;
    if(!jail20_var(a,84,2,4127,1,idx) || !read_u8(idx,byte) ||
       !jail20_var(a,96,5,2520,4,cmd) || !read_u32(cmd,bits) ||
       !jail20_var(a,65,9,2444,4,selected) || !read_u32(selected,target))
        return false;
    std::int32_t signed_bits=0;
    std::memcpy(&signed_bits,&bits,sizeof(bits));
    behaviour=jail20_behaviour(a);
    index=int(byte); command=int(signed_bits);
    match=target==owner ? 1 : (target==0 ? 0 : 2);
    return true;
}
// Use the same direct-child world layout as the existing menu actor probe.
// Require a complete bounded walk and unique candidates across both roots.
bool jail20_find_actors(std::uintptr_t base,std::uint32_t (&found)[3]) {
    found[0]=found[1]=found[2]=0;
    for(const auto rva : {0x100FD0u,0x100FC4u}) {
        std::uint32_t root=0,child=0,prev=0;
        if(!read_u32(base+rva,root) || !jail20_field(root,8,child))return false;
        unsigned n=0;
        for(;child && n<4096u;++n) {
            std::uint32_t type=0,next=0,parent=0,back=0;
            if(!jail20_field(child,0,type) || !jail20_field(child,20,next) ||
               !jail20_field(child,24,back) || back!=prev ||
               !jail20_field(child,28,parent) || parent!=root || next==child)
                return false;
            if(type==2u) {
                Jail20TraceActor a{};
                if(jail20_actor(child,a)) {
                    int slot=-1;
                    if(jail20_owner_shape(a))slot=0;
                    else if(a.count==9 && jail20_ids(a,13,14,14))slot=1;
                    else if(a.count==9 && jail20_ids(a,13,14,17))slot=2;
                    if(slot>=0) {
                        if(found[slot] && found[slot]!=child)return false;
                        found[slot]=child;
                    }
                }
            }
            prev=child; child=next;
        }
        if(child)return false;
    }
    return found[0] && found[1] && found[2];
}
#if RAYMAN2FIX_LEARN10_F248_FEATURE
// Separate scope: never reuse the initial intro's authorization or counters.
// Both paths share the native slot, and only its original owner can be replaced.
struct Learn10ExtraDirector {
    std::uint32_t so=0,root=0,bit=0,personal=0;
};
thread_local Learn10ExtraDirector g_extra_director{};
thread_local bool g_extra_slot=false;
thread_local unsigned g_extra_overrides=0;
bool learn10_extra_scene_ready() {
    bool handover=false,nomovies=false;
    std::uint32_t ray=0,custom=0;
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    std::uint8_t pause=1;
    return g_skip_cinematics && g_f248_enabled.load(std::memory_order_acquire) &&
        g_current_level && r2fix::is_first_playable_level(g_current_level) &&
        !g_learn_replay_visit.active() && !g_f248_slot_installed.load(std::memory_order_acquire) &&
        g_game_camera_thread_id.load(std::memory_order_acquire)==GetCurrentThreadId() &&
        base && intro_native_engine_mode(base)==int(kIntroEnginePlaying) &&
        read_u8(base+0xB9BC8u,pause) && !pause &&
        g_progress_words && game_story_bit(g_progress_words,kLearnHandoverBit,handover) && handover &&
        game_story_bit(g_progress_words,kNoMoviesCheatBit,nomovies) && !nomovies &&
        learn10_replay_ray_flags(ray,custom) &&
        (custom&kLearnRaySuspension)==kLearnRaySuspension;
}
bool learn10_extra_identity(std::uint32_t so,Learn10ExtraDirector& out) {
    Jail20TraceActor a{},recipient{};
    std::uint32_t family=0,model=0,personal=0,bit_at=0,bit=0,arr=0,kind=0,target=0;
    std::uint32_t tf=0,tm=0,tp=0,root=0;
    std::uint8_t count=0;
    if(!jail20_actor(so,a) || a.count!=9 ||
       !jail20_field(a.standard,0,family) || family!=20 ||
       !jail20_field(a.standard,4,model) || model!=29 ||
       !jail20_field(a.standard,8,personal) ||
       (personal!=50 && personal!=56 && personal!=66 && personal!=67 && personal!=68) ||
       jail20_behaviour(a)!=3 ||
       !jail20_var(a,49,5,2384,4,bit_at) || !read_u32(bit_at,bit) ||
       !jail20_var(a,0,18,0,88,arr) || !jail20_field(arr,0,kind) || kind!=9 ||
       !read_u8(std::uintptr_t(arr)+4,count) || count!=20 ||
       !jail20_field(arr,8,target) || !jail20_actor(target,recipient) ||
       !jail20_field(recipient.standard,0,tf) || !jail20_field(recipient.standard,4,tm) ||
       !jail20_field(recipient.standard,8,tp) ||
       !r2fix::learn10_extra_cinematic_identity(family,model,personal,bit,tf,tm,tp) ||
       !jail20_rule(a,3,1,root) ||
       !jail20_node(root,0,1,1,0) || !jail20_node(root,1,248,2,3) ||
       !jail20_node(root,2,12,3,2) || !jail20_node(root,4,42,4,11) ||
       !jail20_node(root,5,1188,3,12))return false;
    out={so,root,bit,personal};
    return true;
}
bool learn10_extra_find(std::uintptr_t base,Learn10ExtraDirector& out) {
    out={};
    for(const auto rva:{0x100FD0u,0x100FC4u}) {
        std::uint32_t root=0,child=0,prev=0;
        if(!read_u32(base+rva,root) || !jail20_field(root,8,child))return false;
        unsigned n=0;
        for(;child && n<4096u;++n) {
            std::uint32_t type=0,next=0,parent=0,back=0;
            if(!jail20_field(child,0,type) || !jail20_field(child,20,next) ||
               !jail20_field(child,24,back) || back!=prev ||
               !jail20_field(child,28,parent) || parent!=root || next==child)return false;
            Learn10ExtraDirector candidate{};
            if(type==2 && learn10_extra_identity(child,candidate)) {
                if(out.so && out.so!=child)return false;
                out=candidate;
            }
            prev=child;child=next;
        }
        if(child)return false;
    }
    if(!out.so)return false;
    Jail20TraceActor actor{};
    return jail20_actor(out.so,actor) && learn10_f248_original_scripts_match(actor.table);
}
void* __cdecl learn10_extra_f248_hook(void* so,void* child,void* output) {
    const auto original=g_f248_original.load(std::memory_order_acquire);
    if(!original)return nullptr;
    if(g_f248_reentrant)return original(so,child,output);
    g_f248_reentrant=true;
    void* next=original(so,child,output);
    if(g_extra_slot && g_extra_director.so &&
       reinterpret_cast<std::uintptr_t>(so)==g_extra_director.so &&
       reinterpret_cast<std::uintptr_t>(child)==std::uintptr_t(g_extra_director.root)+16u &&
       output && learn10_extra_scene_ready()) {
        Learn10ExtraDirector live{};
        std::uint32_t value=0,type=0;
        if(learn10_extra_identity(g_extra_director.so,live) &&
           live.root==g_extra_director.root && live.bit==g_extra_director.bit &&
           live.personal==g_extra_director.personal &&
           read_u32(reinterpret_cast<std::uintptr_t>(output),value) && value==0 &&
           read_u32(reinterpret_cast<std::uintptr_t>(output)+12u,type) &&
           type==r2fix::kLearn10F248IntegerResultType &&
           InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(output),1,0)==0)
            ++g_extra_overrides;
    }
    g_f248_reentrant=false;
    return next;
}
void learn10_extra_disarm() {
    if(!g_extra_slot)return;
    const auto base=g_approved_exe_base.load(std::memory_order_acquire);
    auto* slot=reinterpret_cast<PVOID volatile*>(base+kF248TableSlotRva);
    const bool restored=base && learn10_f248_writable_slot(reinterpret_cast<std::uintptr_t>(slot)) &&
        InterlockedCompareExchangePointer(slot,reinterpret_cast<PVOID>(base+kF248OriginalRva),
            reinterpret_cast<PVOID>(&learn10_extra_f248_hook))==
            reinterpret_cast<PVOID>(&learn10_extra_f248_hook);
    char line[180]{};
    std::snprintf(line,sizeof(line),"RUNTIME-LEARN10-EXTRA: disarmed actor=%u story=%u overrides=%u slot_restored=%u",
        g_extra_director.personal,g_extra_director.bit,g_extra_overrides,unsigned(restored));
    log_line(line);
    g_extra_director={}; // fail closed even if slot restoration fails
    g_extra_slot=!restored;
}
void poll_learn10_extra_cinematics() {
    static DWORD last_scan=0;
    if(g_extra_slot) {
        Learn10ExtraDirector live{};
        if(!learn10_extra_scene_ready() || !g_extra_director.so ||
           !learn10_extra_identity(g_extra_director.so,live) ||
           live.root!=g_extra_director.root || live.bit!=g_extra_director.bit ||
           live.personal!=g_extra_director.personal)learn10_extra_disarm();
        return;
    }
    if(!learn10_extra_scene_ready())return;
    const DWORD now=GetTickCount();
    if(last_scan && DWORD(now-last_scan)<100u)return;
    last_scan=now;
    const auto base=g_approved_exe_base.load(std::memory_order_acquire);
    Learn10ExtraDirector found{};
    if(!base || !learn10_extra_find(base,found))return;
    auto* slot=reinterpret_cast<PVOID volatile*>(base+kF248TableSlotRva);
    auto* native=reinterpret_cast<PVOID>(base+kF248OriginalRva);
    if(!learn10_f248_writable_slot(reinterpret_cast<std::uintptr_t>(slot)) ||
       std::memcmp(native,kF248OriginalPrefix,sizeof(kF248OriginalPrefix))!=0)return;
    g_f248_original.store(reinterpret_cast<F248Function>(native),std::memory_order_release);
    if(InterlockedCompareExchangePointer(slot,reinterpret_cast<PVOID>(&learn10_extra_f248_hook),native)!=native)return;
    g_extra_director=found;g_extra_slot=true;g_extra_overrides=0;
    char line[180]{};
    std::snprintf(line,sizeof(line),"RUNTIME-LEARN10-EXTRA: armed actor=%u story=%u native-F248 temporary-result-only",
        found.personal,found.bit);
    log_line(line);
}
#endif

void poll_jail20_command_trace(bool in_intro,std::uintptr_t base,DWORD elapsed,bool edge) {
    if(!kResearchProbes)return;
    static std::uint32_t found[3]{};
    static DWORD last_scan=0,last_emit=0;
    static unsigned lines=0;
    static char previous[240]{};
    if(!in_intro || !g_log) {
        found[0]=found[1]=found[2]=0;
        last_scan=last_emit=0; lines=0; previous[0]=0;
        return;
    }
    if(lines>=160)return;
    if(intro_native_engine_mode(base)!=int(kIntroEnginePlaying)) {
        found[0]=found[1]=found[2]=0;
        last_scan=0;
        return;
    }
    const DWORD now=GetTickCount();
    if(!found[0] || !found[1] || !found[2]) {
        if(last_scan && DWORD(now-last_scan)<500u)return;
        last_scan=now;
        if(!jail20_find_actors(base,found)) {
            found[0]=found[1]=found[2]=0;
            if(lines<160 && (!last_emit || DWORD(now-last_emit)>=5000u)) {
                log_line("RUNTIME-JAIL20-COMMAND: actors unavailable (read-only; fingerprint or world walk incomplete)");
                last_emit=now; ++lines;
            }
            return;
        }
    }
    Jail20TraceActor owner{},p1{},p2{};
    Jail20TraceValues v{};
    std::uint8_t hp=0;
    if(!jail20_actor(found[0],owner) || !jail20_ids(owner,2,12,12) ||
       owner.count!=3 || !read_u8(std::uintptr_t(owner.standard)+0x22,hp) ||
       !jail20_actor(found[1],p1) || !jail20_producer_shape(p1,14,3,found[0]) ||
       !jail20_actor(found[2],p2) || !jail20_producer_shape(p2,17,2,found[0]) ||
       p1.model!=p2.model) {
        found[0]=found[1]=found[2]=0;
        return;
    }
    v.hp=int(hp); v.owner_b=jail20_behaviour(owner);
    v.p1_valid=jail20_producer_values(p1,found[0],v.p1_b,v.p1_idx,v.p1_command,v.p1_match);
    v.p2_valid=jail20_producer_values(p2,found[0],v.p2_b,v.p2_idx,v.p2_command,v.p2_match);
    char state[240]{};
    std::snprintf(state,sizeof(state),
        "hp=%d owner_b=%d p1_ok=%u b=%d V84=%d V96=%d target=%d p2_ok=%u b=%d V84=%d V96=%d target=%d",
        v.hp,v.owner_b,unsigned(v.p1_valid),v.p1_b,v.p1_idx,v.p1_command,v.p1_match,
        unsigned(v.p2_valid),v.p2_b,v.p2_idx,v.p2_command,v.p2_match);
    if(lines>=160)return;
    if(edge || std::strcmp(state,previous)!=0 || !last_emit || DWORD(now-last_emit)>=5000u) {
        char line[340]{};
        std::snprintf(line,sizeof(line),
            "RUNTIME-JAIL20-COMMAND: elapsed_ms=%lu edge=%u %s (read-only; target 0=null 1=owner 2=other -1=unknown)",
            static_cast<unsigned long>(elapsed),unsigned(edge),state);
        log_line(line);
        std::memcpy(previous,state,sizeof(previous));
        last_emit=now; ++lines;
    }
}

// Validated replay repair: only one bit in the current, verified new-game
// progress buffer, never the default/initial arrays or a save file.
// Read back both initial copies and the same location used by the legacy
// read-only guard. No F248 override or cinematic actor writes.
r2fix::ReplayHandoverWord replay_intro_word(std::uintptr_t base,
                                       r2fix::ReplayHandoverAudit* audit=nullptr) {
    return r2fix::locate_replay_handover_word(base+kFixActorListRva,
        [](std::uintptr_t p,std::uint32_t& v){return read_u32(p,v);},
        [](std::uintptr_t p,std::uint8_t& v){return read_u8(p,v);},audit);
}
void log_replay_intro_audit(const char* phase,std::uintptr_t base,
                           std::uintptr_t legacy_words) {
    if(!kResearchProbes || !g_log)return;
    r2fix::ReplayHandoverAudit d{};
    const auto word=replay_intro_word(base,&d);
    MEMORY_BASIC_INFORMATION region{};
    const bool region_ok=word.address &&
        VirtualQuery(reinterpret_cast<const void*>(word.address),&region,sizeof(region));
    char msg[570]{};
    std::snprintf(msg,sizeof(msg),
        "RUNTIME-REPLAY-INTRO: audit=%s reason=%s actors=%u candidates=%u vars=%u bytes=%u offset=%u kind=%u "
        "current=%u/%u/%d initial=%u/%u/%d default=%u/%u/%d initial_present=%u default_present=%u separate=%u "
        "legacy_match=%u aligned=%u region=%u protection=0x%lx (types/counts/bits only; read-only)",
        phase,d.reason,d.actors,d.candidates,d.variables,d.bytes,d.offset,d.kind,
        d.current_kind,d.current_count,d.current_bit,
        d.initial_kind,d.initial_count,d.initial_bit,
        d.default_kind,d.default_count,d.default_bit,
        unsigned(d.initial_present),unsigned(d.default_present),unsigned(d.separate_buffers),
        unsigned(word.address && legacy_words && word.address==legacy_words+34u*4u),
        unsigned(word.address && !(word.address&3u)),unsigned(region_ok),
        static_cast<unsigned long>(region_ok?region.Protect:0));
    log_line(msg);
}
// The retail engine's verified Fix actor memory is already RWX under
// Wine (live first/replay audits both report protection 0x40). Accept
// that existing writable protection, without calling VirtualProtect or
// widening any permissions. Keep copy-on-write and guard pages refused.
constexpr bool replay_intro_writable_page(DWORD protection) noexcept {
    const auto access=protection&0xffu;
    return !(protection&(PAGE_GUARD|PAGE_NOACCESS)) &&
           (access==PAGE_READWRITE || access==PAGE_EXECUTE_READWRITE);
}
static_assert(replay_intro_writable_page(PAGE_READWRITE));
static_assert(replay_intro_writable_page(PAGE_EXECUTE_READWRITE));
static_assert(!replay_intro_writable_page(PAGE_EXECUTE_READWRITE|PAGE_GUARD));
static_assert(!replay_intro_writable_page(PAGE_READWRITE|PAGE_GUARD));
static_assert(!replay_intro_writable_page(PAGE_NOACCESS));
static_assert(!replay_intro_writable_page(PAGE_READONLY));
static_assert(!replay_intro_writable_page(PAGE_EXECUTE_READ));
static_assert(!replay_intro_writable_page(PAGE_EXECUTE));
static_assert(!replay_intro_writable_page(PAGE_WRITECOPY));
static_assert(!replay_intro_writable_page(PAGE_EXECUTE_WRITECOPY));

bool replay_intro_compare_exchange(std::uintptr_t address,std::uint32_t old_word,
                                   std::uint32_t new_word,
                                   const char** reason=nullptr) {
    const auto refuse=[&](const char* why) {
        if(reason)*reason=why;
        return false;
    };
    if(!address || (address&3u))return refuse("word-alignment");
    MEMORY_BASIC_INFORMATION region{};
    if(!VirtualQuery(reinterpret_cast<const void*>(address),&region,sizeof(region)))
        return refuse("word-region-query");
    if(region.State!=MEM_COMMIT)return refuse("word-region-state");
    if(!replay_intro_writable_page(region.Protect))return refuse("word-region-protection");
    const auto start=reinterpret_cast<std::uintptr_t>(region.BaseAddress);
    if(address<start || region.RegionSize<sizeof(LONG) ||
       address-start>region.RegionSize-sizeof(LONG))return refuse("word-region-bounds");
    if(static_cast<std::uint32_t>(InterlockedCompareExchange(
        reinterpret_cast<volatile LONG*>(address),static_cast<LONG>(new_word),
        static_cast<LONG>(old_word)))!=old_word)
        return refuse("word-changed-before-exchange");
    return true;
}
// The owner retail Fix script associates HANGON with V42 bit 1095
// and GLOWFIST with V42 bit 1143 (native keyboard actions, procedure 351).
// Reuse the previously verified 45-word Fix story layout and atomic
// write guard. Never set other story flags, defaults or initial buffers.
// Called once, only after this explicit --level request reaches Playing.
void direct_level_prepare_powers(std::uintptr_t base,std::string_view target) noexcept {
    const auto plan=r2fix::direct_level_powers(target);
    const auto report=[&](const char* status,const char* reason,int grapple,int charge) {
        char msg[250]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-DIRECT-LEVEL-POWERS: target=%s result=%s reason=%s grapple_required=%u charge_required=%u grapple=%d charge=%d current_memory_only=1",
            target.data(),status,reason,unsigned(plan.grapple),unsigned(plan.charge),grapple,charge);
        log_line(msg);
    };
    if(!plan.grapple && !plan.charge) {
        report("not-needed","first-visit-or-bonus",-1,-1);return;
    }
    if(!game_window_is_foreground() || intro_native_engine_mode(base)!=int(kIntroEnginePlaying) ||
       g_game_camera_thread_id.load(std::memory_order_acquire)!=GetCurrentThreadId()) {
        report("refused","arrival-scope",-1,-1);return;
    }
    r2fix::ReplayHandoverAudit audit{};
    const auto anchor=replay_intro_word(base,&audit);
    const auto words=find_story_words();
    if(!anchor.address || !words || anchor.address!=words+34u*4u) {
        report("refused",anchor.address?"story-address-mismatch":audit.reason,-1,-1);return;
    }
    std::uint32_t old_grapple=0,old_charge=0;
    const auto ga=words+r2fix::direct_power_word(r2fix::kDirectGrappleBit)*4u;
    const auto ca=words+r2fix::direct_power_word(r2fix::kDirectChargeBit)*4u;
    if(!read_u32(ga,old_grapple) || old_grapple!=anchor.value || !read_u32(ca,old_charge)) {
        report("refused","power-words-unreadable-or-changed",-1,-1);return;
    }
    const auto new_grapple=r2fix::direct_power_grant(old_grapple,r2fix::kDirectGrappleBit,plan.grapple);
    const auto new_charge=r2fix::direct_power_grant(old_charge,r2fix::kDirectChargeBit,plan.charge);
    const char* reason="verified";
    bool ok=true,changed=false;
    if(new_grapple!=old_grapple) {
        ok=replay_intro_compare_exchange(ga,old_grapple,new_grapple,&reason);
        changed=ok;
    }
    if(ok && new_charge!=old_charge) {
        ok=replay_intro_compare_exchange(ca,old_charge,new_charge,&reason);
        changed=changed||ok;
    }
    bool grapple=false,charge=false;
    const bool gr=game_story_bit(words,r2fix::kDirectGrappleBit,grapple);
    const bool cr=game_story_bit(words,r2fix::kDirectChargeBit,charge);
    const bool verified=ok && gr && cr && (!plan.grapple||grapple) && (!plan.charge||charge);
    report(verified?(changed?"applied":"already-present"):(changed?"partial":"refused"),
        verified?"verified":(ok?"readback-mismatch":reason),gr?int(grapple):-1,cr?int(charge):-1);
}
r2fix::ReplayHandoverWord try_replay_intro_reset(std::uintptr_t base,
                                                std::uintptr_t legacy_words,int& owner_behavior) {
    owner_behavior=-1;
    const auto refuse=[](const char* reason) {
        char msg[180]{};
        std::snprintf(msg,sizeof(msg),"RUNTIME-REPLAY-INTRO: reset=refused reason=%s",reason);
        log_line(msg);
        return r2fix::ReplayHandoverWord{};
    };
    if(!g_replay_intro_route.ready())return refuse("route");
    if(!g_current_level || !r2fix::is_second_intro(g_current_level))
        return refuse("level");
    if(!game_window_is_foreground())return refuse("foreground");
    if(intro_native_engine_mode(base)!=int(kIntroEnginePlaying))return refuse("engine-mode");
    if(g_game_camera_thread_id.load(std::memory_order_acquire)!=GetCurrentThreadId())
        return refuse("camera-thread");
    std::uint32_t actors[3]{};
    Jail20TraceActor owner{},p1{},p2{};
    std::uint8_t hp=0;
    if(!jail20_find_actors(base,actors))return refuse("actor-search");
    if(!jail20_actor(actors[0],owner) || !jail20_owner_shape(owner))
        return refuse("owner-shape");
    owner_behavior=jail20_behaviour(owner);
    if(owner_behavior!=1) {
        char msg[150]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-REPLAY-INTRO: owner-behaviour=%d required=1",owner_behavior);
        log_line(msg);
        return refuse("owner-behaviour");
    }
    if(!read_u8(std::uintptr_t(owner.standard)+0x22,hp) || hp!=0)
        return refuse("owner-hp");
    if(!jail20_actor(actors[1],p1) || !jail20_producer_shape(p1,14,3,actors[0]))
        return refuse("producer-1");
    if(!jail20_actor(actors[2],p2) || !jail20_producer_shape(p2,17,2,actors[0]))
        return refuse("producer-2");
    if(p1.model!=p2.model)return refuse("producer-model");
    r2fix::ReplayHandoverAudit d{};
    const auto word=replay_intro_word(base,&d);
    if(!word.address)return refuse(d.reason);
    if(!legacy_words || word.address!=legacy_words+34u*4u)
        return refuse("legacy-address-mismatch");
    if(!(word.value&r2fix::replay_handover_mask))return refuse("handover-already-clear");
    const auto reset=r2fix::replay_handover_reset_word(word.value);
    const char* write_refusal="word-exchange";
    if(!replay_intro_compare_exchange(word.address,word.value,reset,&write_refusal))
        return refuse(write_refusal);
    g_replay_intro_route.consume();
    log_line("RUNTIME-REPLAY-INTRO: reset=applied bit=1091 route=handover-menu-or-pause-jail10-jail20 initial_and_default_clear=1 other_bits_preserved=1 current_memory_only=1");
    return word;
}

void poll_second_intro_skip() {
#ifdef RAYMAN2FIX_BUNDLED_SDL3
    const bool pad_skip_down=(sdl_fresh_actions(r2fix::PadContext::cinematic) &
        r2fix::pad_action_bit(r2fix::PadAction::skip)) != 0;
#else
    constexpr bool pad_skip_down=false;
#endif
    if(!g_skip_cinematics)return;
    const auto native_change = g_request_intro_level.load(std::memory_order_acquire);
    if (!native_change) return;
    // The original Pause menu can restart directly in Jail_10 without
    // loading MENU. Authenticate its B13/R0 state with the existing live
    // controller observer. The shared Fix B13 rule requests Jail_10
    // (or Mapmonde according to story bit 1133); an unrelated destination
    // cannot earn the replay route.
    bool pause_restart=false,loading_jail10=false,loading_jail20=false;
    if(g_replay_intro_route.completed) {
#ifdef RAYMAN2FIX_BUNDLED_SDL3
        int normal=-1,reflex=-1;
        if(r2fix::is_first_playable_level(g_current_level))
            pause_restart=r2fix::pause_menu_live_state(normal,reflex) &&
                          normal==13 && reflex==0;
#endif
        const auto replay_base=intro_game_base();
        if(replay_base && intro_native_engine_mode(replay_base)!=int(kIntroEnginePlaying)) {
            char next[30]{};
            SIZE_T got=0;
            if(ReadProcessMemory(GetCurrentProcess(),
                reinterpret_cast<const void*>(replay_base+kIntroNextLevelRva),
                next,sizeof(next),&got) && got==sizeof(next) &&
                std::memchr(next,0,sizeof(next))) {
                loading_jail10=r2fix::ReplayIntroRoute::equal(next,"jail_10");
                loading_jail20=r2fix::ReplayIntroRoute::equal(next,"jail_20");
            }
        }
    }
    const auto prior_stage=g_replay_intro_route.stage;
    g_replay_intro_route.observe(g_current_level,pause_restart,loading_jail10,loading_jail20);
    if(kResearchProbes && prior_stage!=g_replay_intro_route.stage) {
        char msg[210]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-REPLAY-INTRO: route-stage=%u previous=%u pause_restart=%u queued_jail10=%u queued_jail20=%u",
            unsigned(g_replay_intro_route.stage),unsigned(prior_stage),
            unsigned(pause_restart),unsigned(loading_jail10),unsigned(loading_jail20));
        log_line(msg);
    }
    if(!g_current_level) {
        if(g_replay_owner_wait.active) {
            g_replay_owner_wait.clear();
            g_intro_guard.refuse_pre_dispatch();
        }
        return;
    }
    // These counters measure the sampling cadence of the EXISTING camera
    // callback; they do not add a key hook, change the input guard or skip.
    static DWORD entered_at=0,requested_at=0,last_input_diag=0;
    static unsigned input_polls=0,down_polls=0,down_edges=0;
    static bool last_down=false;
    static int last_engine_mode=-2,last_next_level=-2;
    static DWORD last_engine_probe_at=0;
    const bool in_intro = r2fix::is_second_intro(g_current_level);
    if(!in_intro)g_replay_owner_wait.clear();
    if (in_intro && !g_intro_level_logged) {
        entered_at=GetTickCount();
        requested_at=last_input_diag=0;
        input_polls=down_polls=down_edges=0;
        last_down=false;
        last_engine_mode=last_next_level=-2;
        last_engine_probe_at=0;
        log_line("RUNTIME-INTRO: jail_20 detected; Space/Enter/Esc can skip to learn_10");
        if(g_log) {
            const auto base=intro_game_base();
            char line[180]{};
            std::snprintf(line,sizeof(line),
                "RUNTIME-INTRO-ENGINE: stage=entry mode=%d next=%d "
                "(0=empty,1=learn_10,2=other,-1=unavailable; read-only)",
                intro_native_engine_mode(base),intro_next_level_status(base));
            log_line(line);
        }
        g_intro_level_logged = true;
    } else if (!in_intro && g_intro_level_logged) {
        if(g_log && requested_at) {
            char line[180]{};
            std::snprintf(line,sizeof(line),
                "RUNTIME-INTRO: jail_20 exit observed %lu ms after request "
                "(render-thread detection; no scene rewrite)",
                static_cast<unsigned long>(
                    DWORD(GetTickCount()-requested_at)));
            log_line(line);
        }
        g_intro_level_logged = false;
        entered_at=requested_at=last_input_diag=0;
        input_polls=down_polls=down_edges=0;
        last_down=false;
        last_engine_mode=last_next_level=-2;
        last_engine_probe_at=0;
    }
    // Never read keyboard state unless the game owns the foreground.
    // Being unfocused or holding a key while entering the scene is not a
    // skip request. A fresh press is required after one key-free frame.
    const bool foreground = game_window_is_foreground();
    const bool down = foreground &&
        ((GetAsyncKeyState(VK_SPACE) & 0x8000) != 0 ||
         (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0 ||
         (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0 || pad_skip_down);
    if(in_intro) {
        ++input_polls;
        if(down)++down_polls;
        if(down && !last_down)++down_edges;
    }
    // Queue an early fresh press without calling the native level-change
    // routine until the ORIGINAL GAM engine reports E_EM_ModePlaying=9.
    // No guessed readiness delay: one native dispatch per level, with
    // a bounded recheck of the authenticated replay owner's initialization.
    const bool need_mode=in_intro &&
        (g_intro_guard.pending ||
         (g_intro_guard.released && down && !g_intro_guard.requested));
    const auto game_base=intro_game_base();
    poll_jail20_command_trace(in_intro,game_base,DWORD(GetTickCount()-entered_at),
                              in_intro && down && !last_down);
    const int mode=need_mode ? intro_native_engine_mode(game_base) : -1;
    // A queued press must survive Alt-Tab; dispatch only in foreground.
    const DWORD retry_now=GetTickCount();
    if(in_intro && g_replay_owner_wait.expired(retry_now)) {
        g_replay_owner_wait.clear();
        g_intro_guard.refuse_pre_dispatch();
        log_line("RUNTIME-REPLAY-INTRO: owner-wait=expired; fresh press required");
        return;
    }
    const bool ready=foreground && mode==int(kIntroEnginePlaying) &&
        g_replay_owner_wait.due(retry_now);
    const bool was_pending=g_intro_guard.pending;
    const bool was_requested=g_intro_guard.requested;
    const bool requested=g_intro_guard.update(g_current_level,down,ready);
    if(in_intro && pad_skip_down && !was_requested && g_intro_guard.requested)
        log_line("RUNTIME-SDL3: native-route=jail_20 source=South accepted-by-original-guard=1");
    if(in_intro && g_log && !was_pending && g_intro_guard.pending) {
        char line[185]{};
        std::snprintf(line,sizeof(line),
            "RUNTIME-INTRO-ENGINE: stage=queued mode=%d "
            "elapsed_ms=%lu (one key press retained; no game writes)",
            mode,static_cast<unsigned long>(DWORD(GetTickCount()-entered_at)));
        log_line(line);
    }
    if(in_intro && g_log) {
        const DWORD now=GetTickCount();
        const bool edge=down && !last_down;
        if(!last_input_diag || DWORD(now-last_input_diag)>=5000u ||
           (edge && down_edges<=12u) || requested) {
            last_input_diag=now;
            char input[370]{};
            std::snprintf(input,sizeof(input),
                "RUNTIME-INTRO-INPUT: elapsed_ms=%lu input_polls=%u "
                "down_polls=%u key_down_edges=%u foreground=%u key_down=%u "
                "released_latch=%u request_latch=%u pending=%u engine_mode=%d "
                "(camera-thread sampled; no key hook; dispatch gated by Playing)",
                static_cast<unsigned long>(DWORD(now-entered_at)),
                input_polls,down_polls,down_edges,
                unsigned(foreground),unsigned(down),
                unsigned(g_intro_guard.released),
                unsigned(g_intro_guard.requested),
                unsigned(g_intro_guard.pending),mode);
            log_line(input);
        }
        last_down=down;
    }
    // For diagnostics, watch native mode/target for up to ten seconds after
    // the ONE request. Emit only on changes or every two seconds; no polling
    // of player state and no new native game calls.
    if(in_intro && g_log && requested_at) {
        const DWORD now=GetTickCount();
        const DWORD after=DWORD(now-requested_at);
        if(after<=10000u) {
            const int observed_mode=intro_native_engine_mode(game_base);
            const int observed_next=intro_next_level_status(game_base);
            if(observed_mode!=last_engine_mode ||
               observed_next!=last_next_level ||
               !last_engine_probe_at ||
               DWORD(now-last_engine_probe_at)>=2000u) {
                last_engine_mode=observed_mode;
                last_next_level=observed_next;
                last_engine_probe_at=now;
                char line[230]{};
                std::snprintf(line,sizeof(line),
                    "RUNTIME-INTRO-ENGINE: stage=after-request age_ms=%lu "
                    "mode=%d next=%d (read-only; no retry)",
                    static_cast<unsigned long>(after),
                    observed_mode,observed_next);
                log_line(line);
            }
        }
    }
    if (!requested || !foreground) return;

    // Keep the original refusal for a stale handover unless the exact
    // new-game route and the verified original clear state both match.
    const auto intro_words=find_story_words();
    bool previous_handover=false;
    const bool story_known=game_story_bit(intro_words,kLearnHandoverBit,previous_handover);
    const bool replay_route=g_replay_intro_route.ready();
    if(g_replay_owner_wait.active &&
       (!replay_route || !story_known || !previous_handover)) {
        g_replay_owner_wait.clear();
        g_intro_guard.refuse_pre_dispatch();
        log_line("RUNTIME-REPLAY-INTRO: owner-wait=cancelled; replay authorization changed");
        return;
    }
    log_replay_intro_audit(replay_route?"replay-request":"first-request",game_base,intro_words);
    r2fix::ReplayHandoverWord replay_reset{};
    int owner_behavior=-1;
    if(story_known && previous_handover && replay_route)
        replay_reset=try_replay_intro_reset(game_base,intro_words,owner_behavior);
    const bool allowed=replay_reset.address ||
        ((!replay_route || story_known) &&
         r2fix::intro_direct_transition_allowed(story_known,previous_handover));
    {
        char msg[240]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-INTRO: jail_20 pre-transition story1091_known=%u story1091=%u replay_route=%u action=%s",
            unsigned(story_known),unsigned(previous_handover),unsigned(replay_route),
            replay_reset.address?"verified-replay-reset":allowed?"guarded-level-request":"native-transition-only");
        log_line(msg);
    }
    if(!allowed) {
        // No write or native call occurred on this path. B2 is the
        // authenticated controller's observed initialization behavior.
        // Re-run the entire original preflight, not just its behavior test.
        if(story_known && previous_handover && replay_route &&
           g_replay_owner_wait.defer(owner_behavior,GetTickCount())) {
            g_intro_guard.defer_pre_dispatch();
            log_line("RUNTIME-REPLAY-INTRO: owner-wait=pending B2->B1; request retained");
        } else {
            g_replay_owner_wait.clear();
            g_intro_guard.refuse_pre_dispatch();
            log_line("RUNTIME-REPLAY-INTRO: pre-dispatch refused; fresh press required");
        }
        return;
    }
    g_replay_owner_wait.clear();

    // The game itself queues the level change for its next engine tick.
    // Do not force a renderer switch, destroy a video window or write
    // save data. This is the same native API used by script transitions.
    requested_at=GetTickCount();
    char line[250]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-INTRO: skip requested for jail_20 -> learn_10 "
        "elapsed_ms=%lu input_polls=%u key_down_polls=%u "
        "(native level change, no save)",
        static_cast<unsigned long>(DWORD(requested_at-entered_at)),
        input_polls,down_polls);
    log_line(line);
    native_change(kAfterIntroLevel, 0);
    // If the original call did not queue a change and the same live
    // word is still present in Playing, undo only our own exact write.
    // Never use an old address across a level load or overwrite a word
    // modified by the game. Accepted transitions keep native ownership.
    if(replay_reset.address) {
        const auto mode_after=intro_native_engine_mode(game_base);
        const auto next_after=intro_next_level_status(game_base);
        if(mode_after==int(kIntroEnginePlaying) && next_after!=1 &&
           r2fix::is_second_intro(g_current_level)) {
            const auto still=replay_intro_word(game_base);
            const auto reset=r2fix::replay_handover_reset_word(replay_reset.value);
            const bool undone=still.address==replay_reset.address &&
                still.value==reset &&
                replay_intro_compare_exchange(still.address,reset,replay_reset.value);
            log_line(undone?"RUNTIME-REPLAY-INTRO: transition-not-queued rollback=restored":
                            "RUNTIME-REPLAY-INTRO: transition-not-queued rollback=refused-changed-state");
        } else {
            log_line("RUNTIME-REPLAY-INTRO: native-transition-dispatched; await Learn_10 handover");
#if RAYMAN2FIX_LEARN10_F248_FEATURE
            if(mode_after>=0 && mode_after!=int(kIntroEnginePlaying) && next_after==1) {
                g_learn_replay_visit.queue(GetTickCount());
                log_line("RUNTIME-LEARN10-REPLAY: queued authorization from verified replay reset and native target");
            }
#endif
        }
    }
    if(g_log) {
        const int mode_after=intro_native_engine_mode(game_base);
        const int next_after=intro_next_level_status(game_base);
        last_engine_mode=mode_after;
        last_next_level=next_after;
        last_engine_probe_at=GetTickCount();
        char state[235]{};
        std::snprintf(state,sizeof(state),
            "RUNTIME-INTRO-ENGINE: stage=post-ask "
            "mode_before=%d mode_after=%d next=%d "
            "(read-only acknowledgement snapshot, not execution proof)",
            mode,mode_after,next_after);
        log_line(state);
    }
}

#ifdef RAYMAN2FIX_BUNDLED_SDL3
// Cache is owned exclusively by the authenticated original game thread.
std::atomic<DWORD> g_sdl_input_owner{0};
// Read-only identity of the already selected SDL gamepad for GameFrame's
// loading renderer. No cross-thread access to the owner-thread input cache.
std::atomic<std::uint32_t> g_sdl_loading_device{0};
// Device selection readback for tutorial text and known glyph art.
std::atomic<unsigned> g_murfy_prompt_device{0};
unsigned murfy_runtime_mode() noexcept {
    static const unsigned mode=[] {
        wchar_t value[4]{};
        SetLastError(ERROR_SUCCESS);
        const auto n=GetEnvironmentVariableW(L"RAYMAN2FIX_MURFY_GLYPH_PROBE",value,4);
        const bool present=n!=0 || GetLastError()!=ERROR_ENVVAR_NOT_FOUND;
        return r2fix::murfy_session_mode(present,n,value[0]);
    }();
    return mode;
}
void update_murfy_prompt_probe(const r2fix::PadSample& sample,
    const r2fix::PadTransitions& transitions,r2fix::PadLabelFamily family) noexcept {
    if(!r2fix::murfy_device_selection(murfy_runtime_mode()))return;
    using D=r2fix::MurfyPromptDevice;
    static r2fix::MurfyPromptSelection selection;
    const bool scope=r2fix::murfy_prompt_scope(sample.foreground,sample.context);
    bool keyboard=false;
    // Only the game's foreground, gameplay controls; no key values logged.
    // These are a limited diagnostic set, not a production binding inventory.
    if(scope)for(int key:{VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,VK_SPACE,VK_CONTROL,
                         int('A'),int('Q'),int('Z'),int('W')})
        if(GetAsyncKeyState(key)&0x8000){keyboard=true;break;}
    // Confirm/cancel/navigation in the verified menus also establish the
    // prompt family before the first tutorial on direct map entry.
    if(scope && (sample.context==r2fix::PadContext::menu || sample.context==r2fix::PadContext::pause_menu ||
                 (sample.context==r2fix::PadContext::gameplay && r2fix::pad_bonus_race_scene(sample.scene_id))))
        keyboard=keyboard || (GetAsyncKeyState(VK_RETURN)&0x8000) || (GetAsyncKeyState(VK_ESCAPE)&0x8000);
    const bool active=transitions.held!=0 ||
        transitions.movement.x!=0 || transitions.movement.y!=0;
    const D type=family==r2fix::PadLabelFamily::playstation?D::playstation:
        family==r2fix::PadLabelFamily::xbox?D::xbox:D::generic;
    const auto current=static_cast<unsigned>(selection.update(scope,sample.connected,
        sample.device_id,type,active,keyboard));
    const auto old=g_murfy_prompt_device.exchange(current,std::memory_order_acq_rel);
    if(old!=current) {
        char line[160]{};
        std::snprintf(line,sizeof(line),"RUNTIME-MURFY-DEVICE: from=%u to=%u context=%u diagnostic-only=%u",old,current,unsigned(sample.context),unsigned(murfy_runtime_mode()!=8u));
        log_line(line);
    }
}
r2fix::PadContext g_sdl_input_context = r2fix::PadContext::inactive;
std::uint32_t g_sdl_input_scene = 0;
std::uint32_t g_sdl_input_actions = 0;
r2fix::PadMovement g_sdl_input_movement{};
DWORD g_sdl_input_tick = 0;
std::uint32_t g_bonus_keyboard_refresh_serial = 0;
thread_local r2fix::TargetedPadTrace g_targeted_pad_trace;
const char* targeted_pad_name(r2fix::PadAction action) noexcept {
    using r2fix::PadAction;
    switch(action) {
        case PadAction::jump:return "jump-surface";
        case PadAction::target:return "target-dive";
        case PadAction::world_knowledge:return "world-knowledge";
        case PadAction::murphy:return "murfy";
        default:return "other";
    }
}
void targeted_pad_route(r2fix::PadAction action,r2fix::PadTraceRoute route,
                        const char* native) noexcept {
    if(!g_log || !g_targeted_pad_trace.note_route(action,route))return;
    char line[180]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-SDL3-TARGET: action=%s route=%s scene=%u delivery=observed (not gameplay-effect proof)",
        targeted_pad_name(action),native,unsigned(g_sdl_input_scene));
    log_line(line);
}
thread_local DWORD g_sdl_pause_delivery_tick=0;
thread_local bool g_sdl_pause_delivery_pending=false;
thread_local DWORD g_sdl_f1_delivery_tick=0;
thread_local bool g_sdl_f1_delivery_pending=false;
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE
thread_local int g_controller_drawn_scope=0;
// Diagnostic epochs are independent of MENU/PAUSE and reset after each
// displayed page. A previous PAUSE visit must never consume MENU evidence.
struct ControllerCompanionTrace {
    unsigned frames=0,accepted=0,rejected=0,scope_mismatch=0;
};
thread_local ControllerCompanionTrace g_controller_companion_trace[2]{};
thread_local bool g_controller_connected=false;
thread_local r2fix::PadInfoActivity g_controller_activity{};
thread_local DWORD g_controller_activity_tick=0;
thread_local r2fix::PadLabelFamily g_controller_family=r2fix::PadLabelFamily::generic;
int controller_info_scope(bool* prewarm=nullptr) noexcept {
    if(prewarm)*prewarm=false;
    if(g_game_camera_thread_id.load(std::memory_order_acquire)!=GetCurrentThreadId())return 0;
    int n=-1,f=-1;
    if(r2fix::pause_menu_live_state(n,f)) {
        if(prewarm)*prewarm=n==6 && f==2;
        return n==17 && f==2 ? 2:0;
    }
#if defined(RAYMAN2FIX_GRAPHICS_MENU_TRACE) && RAYMAN2FIX_GRAPHICS_MENU_TRACE
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    char level[30]{};
    SIZE_T copied=0;
    if(!base || !ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(base+kLevelNameRva),
       level,sizeof(level),&copied) || copied!=sizeof(level) || !std::memchr(level,0,sizeof(level)) ||
       _stricmp(level,"menu")!=0)return 0;
    r2fix::MenuAiModel model{};r2fix::MenuAiState state{};
    if(r2fix::get_verified_menu_controller(model,state)) {
        if(prewarm)*prewarm=(state.normal==11 && state.reflex==0) ||
                            (state.normal==8 && state.reflex==2);
        if(state.normal==21 && state.reflex==0)return 1;
    }
#endif
    return 0;
}
bool controller_info_owns_page() noexcept {
    return g_controller_drawn_scope!=0 && controller_info_scope()==g_controller_drawn_scope;
}
r2fix::PadInfoLocale controller_info_locale() noexcept {
    // Recognize the original LANGUAGE label via the authenticated game
    // text directory, not a guessed numeric ordering of the five languages.
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    const auto read=[](std::uintptr_t p,void* out,SIZE_T size){
        SIZE_T copied=0;
        return p>=0x10000u && p<=0xffffffffu-size &&
           ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(p),out,size,&copied)!=0 && copied==size;
    };
    std::uint32_t directory=0,index=0,table=0,label=0;
    char text[32]{};
    if(base && read(base+0x10026Cu,&directory,4) && read(base+0x100FA8u,&index,4) &&
       directory>=0x10000u && directory<=0xffffffc0u && (index&255u)<8u &&
       read(directory+(index&255u)*8u,&table,4) && table>=0x10000u && table<=0xfffff000u &&
       read(table+370u*4u,&label,4) && read(label,text,sizeof(text)) &&
       std::memchr(text,0,sizeof(text))) {
        auto locale=r2fix::pad_info_locale_from_label(text);
        // Polish GOG can encode accented LANGUAGE differently. Check
        // only the active menu's bounded native text-handle range.
        // Cache the result briefly to avoid scanning every frame.
        static std::uint32_t cached_table=0,cached_index=0;
        static DWORD checked_at=0;
        static unsigned markers=0;
        if(locale==r2fix::PadInfoLocale::en) {
            const DWORD now=GetTickCount();
            if(cached_table!=table || cached_index!=index ||
               !checked_at || DWORD(now-checked_at)>=500u) {
                cached_table=table;cached_index=index;checked_at=now;markers=0;
                for(unsigned handle=350;handle<=385;++handle) {
                    std::uint32_t pointer=0;
                    char caption[48]{};
                    if(read(table+handle*4u,&pointer,4) &&
                       read(pointer,caption,sizeof(caption)) &&
                       std::memchr(caption,0,sizeof(caption)))
                        markers|=r2fix::pad_polish_caption_marker(caption);
                }
            }
            if(r2fix::pad_polish_caption_set(markers))
                locale=r2fix::PadInfoLocale::pl;
        }
        // Report only the bounded native language label (not arbitrary
        // game memory), once per change, to identify unusual glyph encodings.
        static char previous[32]{};
        static unsigned previous_locale=999u;
        if(g_log && (std::strcmp(previous,text)!=0 || previous_locale!=unsigned(locale))) {
            previous_locale=unsigned(locale);
            std::memcpy(previous,text,sizeof(previous));
            char hex[65]{};
            const auto length=std::strlen(text);
            for(std::size_t n=0;n<length;++n)
                std::snprintf(hex+n*2,3,"%02X",unsigned(static_cast<unsigned char>(text[n])));
            char line[150]{};
            std::snprintf(line,sizeof(line),"RUNTIME-CONTROLLER-MENU: locale=%u native-label-hex=%s polish-markers=0x%x",
                unsigned(locale),hex,markers);
            log_line(line);
        }
        return locale;
    }
    return r2fix::PadInfoLocale::en;
}
#endif

r2fix::PadContext sdl_native_context(std::uint32_t* scene_out=nullptr) noexcept {
    using r2fix::PadContext;
    if(scene_out) *scene_out=0;
    if (g_game_camera_thread_id.load(std::memory_order_acquire) != GetCurrentThreadId())
        return PadContext::inactive;
    char level[30]{};
    SIZE_T copied = 0;
    const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    if (!base || !ReadProcessMemory(GetCurrentProcess(),
        reinterpret_cast<const void*>(base + kLevelNameRva), level, sizeof(level), &copied) ||
        copied != sizeof(level) || !std::memchr(level, 0, sizeof(level)))
        return PadContext::inactive;
    const auto scene=r2fix::pad_playable_scene_id(level);
    if(scene_out) *scene_out=scene;
    if (g_skip_cinematics && r2fix::is_second_intro(level))
        return PadContext::cinematic;
    if(g_skip_cinematics && _stricmp(level,"jail_10")==0 &&
       intro_native_engine_mode(base)==int(kIntroEnginePlaying))
        return PadContext::first_cinematic;
#if RAYMAN2FIX_LEARN10_F248_FEATURE
    bool intro_handed_over=false;
    if(g_skip_cinematics && g_f248_enabled.load(std::memory_order_acquire) &&
       r2fix::is_first_playable_level(level) &&
       intro_native_engine_mode(base)==int(kIntroEnginePlaying) &&
       g_progress_words &&
       game_story_bit(g_progress_words,kLearnHandoverBit,intro_handed_over) &&
       (!intro_handed_over || (g_learn_replay_visit.active() && !g_learn_handover)))
        return PadContext::learn_cinematic;
    if(g_extra_slot && g_extra_director.so && learn10_extra_scene_ready())
        return PadContext::learn_cinematic;
#endif
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE
    bool main_video = false, pause_video = false;
    const bool video = r2fix::standalone_video_page_owns_navigation(main_video, pause_video);
    if (video && pause_video) return PadContext::video;
    if(controller_info_owns_page())return PadContext::controller_info;
    int pause_normal=-1,pause_reflex=-1;
    if(r2fix::pause_menu_live_state(pause_normal,pause_reflex)) {
        // Do not send navigation into a transitional VIDEO page.
        return pause_normal==9 ? PadContext::inactive : PadContext::pause_menu;
    }
#endif
#if defined(RAYMAN2FIX_GRAPHICS_MENU_TRACE) && RAYMAN2FIX_GRAPHICS_MENU_TRACE
    if (_stricmp(level, "menu") == 0) {
        r2fix::MenuAiModel model{};
        r2fix::MenuAiState state{};
        if (r2fix::get_verified_menu_controller(model, state) &&
            state.normal >= 0 && state.reflex >= 0) {
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE
            if (video && main_video) return PadContext::video;
            if (state.normal == 5) return PadContext::inactive;
#endif
            return PadContext::menu;
        }
    }
#endif
    // Exact world-map level observed in the owner's retail session.
    // Keep native arrows/confirm/back, plus the authenticated native
    // jump predicate. Do not assume the world map uses Rayman's axes.
    std::uint8_t pause_flag=0;
    if(_stricmp(level,"mapmonde")==0 &&
       intro_native_engine_mode(base)==int(kIntroEnginePlaying) &&
       read_u8(base+0xB9BC8u,pause_flag) && !pause_flag)
        return PadContext::world_map;
    // The first level alone has the special story handover requirement.
    // Never classify unknown maps or dedicated cinematic scenes as gameplay.
    if(scene) {
        const bool playing=intro_native_engine_mode(base)==int(kIntroEnginePlaying);
        const bool pause_clear=read_u8(base+0xB9BC8u,pause_flag) && !pause_flag;
        bool handover=false;
        const bool handover_known=scene==1 && g_progress_words &&
            game_story_bit(g_progress_words,kLearnHandoverBit,handover);
        if(r2fix::pad_gameplay_scene_ready(scene,playing,pause_clear,handover_known && handover))
            return PadContext::gameplay;
    }
    return PadContext::inactive;
}
bool sdl_context_matches(r2fix::PadContext expected) noexcept {
    std::uint32_t scene=0;
    const auto context=sdl_native_context(&scene);
    return context==expected && scene==g_sdl_input_scene;
}
std::uint32_t sdl_fresh_actions(r2fix::PadContext expected) noexcept {
    if (g_sdl_input_owner.load(std::memory_order_acquire) != GetCurrentThreadId() ||
        !game_window_is_foreground() || g_sdl_input_context != expected ||
        DWORD(GetTickCount() - g_sdl_input_tick) > 100u ||
        !sdl_context_matches(expected))
        return 0;
    return g_sdl_input_actions;
}
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
// One-shot proof of delivery at the approved keyboard-buffer route.
// Retain the original script-only source, native menu/depth guards and
// audio pairing; do not treat a merely held unrelated button as ESC.
bool consume_sdl_pause_delivery() noexcept {
    const bool pending=g_sdl_pause_delivery_pending;
    g_sdl_pause_delivery_pending=false;
    return pending && game_window_is_foreground() &&
        g_sdl_input_owner.load(std::memory_order_acquire)==GetCurrentThreadId() &&
        DWORD(GetTickCount()-g_sdl_pause_delivery_tick)<=100u &&
        sdl_fresh_actions(r2fix::PadContext::gameplay) &
            r2fix::pad_action_bit(r2fix::PadAction::pause);
}
bool consume_sdl_f1_delivery() noexcept {
    const bool pending=g_sdl_f1_delivery_pending;
    g_sdl_f1_delivery_pending=false;
    return pending && game_window_is_foreground() &&
        g_sdl_input_owner.load(std::memory_order_acquire)==GetCurrentThreadId() &&
        DWORD(GetTickCount()-g_sdl_f1_delivery_tick)<=100u &&
        (sdl_fresh_actions(r2fix::PadContext::gameplay) &
            (r2fix::pad_action_bit(r2fix::PadAction::world_knowledge) |
             r2fix::pad_action_bit(r2fix::PadAction::murphy)))!=0;
}
#endif

// Candidate IPT layout from RayTools' documented PC reference.
// No writes, hooks, native function calls or raw pointers in diagnostics.
// Only the authenticated camera thread, only when Log=1. Read the
// descriptor again after the array; refuse unstable or implausible data.
void observe_native_ipt_readonly(r2fix::PadContext context) noexcept {
    if(!g_log || !game_window_is_foreground()) return;
    using namespace r2fix;
    static DWORD last=0;
    static unsigned attempts=0;
    static unsigned reports[3][kIptObservedActions]{};
    static bool exhausted=false;
    static unsigned layouts=0;
    static IptTableHeader prior_header{};
    static IptReadbacks prior{};
    static IptNames names{};
    static unsigned prior_scope=3u;
    static bool have_names=false;
    const DWORD now=GetTickCount();
    if(last && DWORD(now-last)<125u)return;
    last=now;
    if(exhausted)return;
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    const auto read=[](std::uintptr_t addr,void* out,SIZE_T size) {
        SIZE_T got=0;
        return addr>=0x10000u && addr<=0xffffffffu-size &&
            ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(addr),
                              out,size,&got) && got==size;
    };
    IptTableHeader h{},after{};
    IptReadbacks rows{};
    const auto header=base+kIptCandidateRva+kIptTableHeaderOffset;
    // Reserve separate samples for the actual playable scene. Early MENU
    // and loading counters must not exhaust the later movement budget.
    const unsigned scope=(context==PadContext::menu || context==PadContext::video) ? 0u :
        (context==PadContext::gameplay) ? 2u : 1u;
    const auto refuse=[&](const char* reason) {
        have_names=false;
        if(attempts++<3u) {
            char msg[140]{};
            std::snprintf(msg,sizeof(msg),"RUNTIME-IPT-PROBE: candidate-refused=%s read-only=1",reason);
            log_line(msg);
        }
    };
    if(!base || !read(header,&h,sizeof(h)) || !ipt_header_plausible(h)) {
        refuse("header"); return;
    }
    if(!read(h.table,rows.data(),sizeof(rows)) ||
       !read(header,&after,sizeof(after)) ||
       h.count!=after.count || h.table!=after.table) {
        refuse("unstable-table"); return;
    }
    bool identity_changed=!have_names || h.table!=prior_header.table ||
        h.count!=prior_header.count;
    for(unsigned i=0;i<rows.size();++i) {
        if(!ipt_entry_plausible(rows[i])) { refuse("entry-layout"); return; }
        identity_changed=identity_changed || rows[i].name!=prior[i].name;
    }
    if(identity_changed) {
        if(layouts>=4u) { exhausted=true; return; }
        IptNames observed{};
        for(unsigned i=0;i<rows.size();++i) {
            auto& n=observed[i];
            if(!rows[i].name) continue; // unused slots are legal (42E0E2)
            if(!read(rows[i].name,n.data(),n.size())) {
                refuse("entry-name-unreadable"); return;
            }
            if(!ipt_name_plausible(n)) { refuse("entry-name-format"); return; }
        }
        names=observed;
        have_names=true;
        ++layouts;
        const unsigned anchors=ipt_reference_anchors(names);
        char msg[160]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-IPT-PROBE: table-candidate count=%u anchors=0x%X expected=0xF read-only=1",
            unsigned(h.count),anchors);
        log_line(msg);
        for(unsigned i=0;i<rows.size();++i) {
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-IPT-PROBE: entry=%u name=%s active=%u keyword-count=%u",
                i,names[i][0]?names[i].data():"(unnamed)",unsigned(rows[i].active),unsigned(rows[i].keyword_count));
            log_line(msg);
        }
        // Require all four independent reference names before recording
        // any changing native values. Names alone never authorize writes.
        if(anchors!=15u && !ipt_retail_structure(h,rows)) {
            have_names=false;
            log_line("RUNTIME-IPT-PROBE: reference-anchors-and-retail-fingerprint-unconfirmed");
            return;
        }
        if(anchors!=15u)
            log_line("RUNTIME-IPT-PROBE: retail-fingerprint=matched entries=138 names=stripped read-only=1");
    }
    const bool scope_changed=prior_scope!=scope;
    for(unsigned i=0;i<rows.size();++i) {
        const unsigned limit=scope==2u ? 8u : 2u;
        if(reports[scope][i]>=limit)continue;
        if(!identity_changed && !scope_changed && !ipt_entry_changed(rows[i],prior[i]))continue;
        // Raw bits deliberately avoid assuming float or integer representation.
        char msg[200]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-IPT-STATE: scope=%u context=%u entry=%u name=%s state=%ld analog-bits=0x%08X active=%u",
            scope,unsigned(context),i,names[i].data(),long(rows[i].state),
            unsigned(rows[i].analog_bits),unsigned(rows[i].active));
        log_line(msg);
        ++reports[scope][i];
    }
    prior_header=h;
    prior=rows;
    prior_scope=scope;
}

// Exact input-action evaluator callsite and two analog consumer calls
// verified against uploaded retail PE SHA256 9bae484b...a72713.
// The engine itself keeps all counters; only merge the predicate return.
// Never write to the candidate action table.
using IptPredicate=unsigned char (__cdecl*)(void*);
using IptAnalogGetter=float (__cdecl*)(void*);
bool g_ipt_hooks_installed=false;
bool ipt_read(std::uintptr_t at,void* out,SIZE_T bytes) noexcept {
    SIZE_T got=0;
    return at>=0x10000u && at<=0xffffffffu-bytes &&
        ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(at),
                          out,bytes,&got) && got==bytes;
}
bool ipt_live_entry(void* entry,r2fix::IptActionReadback& row,
                    unsigned& index,std::array<char,64>& name) noexcept {
    using namespace r2fix;
    const auto base=intro_game_base();
    IptTableHeader h{},after{};
    const auto at=reinterpret_cast<std::uintptr_t>(entry);
    const auto hdr=base+kIptCandidateRva+kIptTableHeaderOffset;
    IptReadbacks rows{};
    if(!base || !ipt_read(hdr,&h,sizeof(h)) || !ipt_header_plausible(h) ||
       at<h.table || (at-h.table)%sizeof(row) ||
       (at-h.table)/sizeof(row)>=h.count ||
       !ipt_read(h.table,rows.data(),sizeof(rows)) ||
       !ipt_retail_structure(h,rows) ||
       !ipt_read(at,&row,sizeof(row)) || !ipt_entry_plausible(row) ||
       !(row.active == 1u) || !ipt_read(hdr,&after,sizeof(after)) ||
       h.count!=after.count || h.table!=after.table) return false;
    index=unsigned((at-h.table)/sizeof(row));
    if(row.name && (!ipt_read(row.name,name.data(),name.size()) ||
                    !ipt_name_plausible(name)))return false;
    return true;
}
#if RAYMAN2FIX_LEARN10_F248_FEATURE
// Read-only correlation: the two authenticated C45 button nodes in
// the director rule may reference an IPT entry other than the two
// currently forwarded cinematic actions. Never dereference an opaque
// operand unless ipt_live_entry proves it belongs to the live table.
void trace_learn10_native_button() noexcept {
    static DWORD observed_arm=0;
    if(!g_log || !g_f248_armed.load(std::memory_order_acquire)) {
        observed_arm=0;
        return;
    }
    const auto arm=g_f248_armed_at.load(std::memory_order_acquire);
    if(observed_arm==arm)return;
    const auto root=g_f248_root.load(std::memory_order_acquire);
    std::uint32_t a=0,b=0,c1=0,c2=0;
    std::uint8_t t1=0,t2=0,d1=0,d2=0;
    if(!root || !read_u32(root+8u*8u,c1) || c1!=45u ||
       !read_u32(root+106u*8u,c2) || c2!=45u ||
       !read_u32(root+9u*8u,a) || !read_u32(root+107u*8u,b) ||
       a!=b || !read_u8(root+9u*8u+7u,t1) || t1!=14u ||
       !read_u8(root+107u*8u+7u,t2) || t2!=14u ||
       !read_u8(root+9u*8u+6u,d1) || d1!=4u ||
       !read_u8(root+107u*8u+6u,d2) || d2!=6u)return;
    observed_arm=arm;
    r2fix::IptActionReadback row{};
    std::array<char,64> name{};
    unsigned index=0;
    const bool match=ipt_live_entry(reinterpret_cast<void*>(std::uintptr_t(a)),row,index,name);
    char msg[180]{};
    std::snprintf(msg,sizeof(msg),
        "RUNTIME-LEARN10-INPUT: script-C45-operand live-IPT-match=%u index=%d existing-route=%u read-only=1",
        unsigned(match),match?int(index):-1,unsigned(match&&(index==20u||index==21u)));
    log_line(msg);
}
#endif
bool ipt_current_gameplay() noexcept {
    return g_sdl_input_owner.load(std::memory_order_acquire)==GetCurrentThreadId() &&
        game_window_is_foreground() &&
        g_sdl_input_context==r2fix::PadContext::gameplay &&
        DWORD(GetTickCount()-g_sdl_input_tick)<=100u &&
        sdl_context_matches(r2fix::PadContext::gameplay);
}
unsigned char __cdecl ipt_gameplay_predicate(void* entry) {
    const auto original=reinterpret_cast<IptPredicate>(intro_game_base()+0x2EAC0u);
    const unsigned char native=original(entry);
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE
    // Legacy native gamepad validation can bypass the keyboard bridge.
    // Only suppress the existing authenticated predicate's confirm action,
    // while the replacement page owns the live state; do not write counters.
    if(native && g_controller_drawn_scope && controller_info_owns_page() &&
       game_window_is_foreground()) {
        r2fix::IptActionReadback row{};
        std::array<char,64> name{};
        unsigned index=0;
        if(ipt_live_entry(entry,row,index,name) &&
           r2fix::suppress_controller_info_ipt(true,true,true,index,name.data())) {
            static bool reported=false;
            if(!reported) {
                reported=true;
                log_line("RUNTIME-CONTROLLER-MENU: native-IPT-confirm-blocked=1 index=9 source=retail-fingerprint back=untouched");
            }
            return 0;
        }
    }
#endif
    if(native || !g_sdl_input_actions ||
       g_sdl_input_owner.load(std::memory_order_acquire)!=GetCurrentThreadId())return native;
    using r2fix::PadContext;
    using r2fix::PadAction;
    const auto context=g_sdl_input_context;
    const bool gameplay=ipt_current_gameplay();
    const bool native_cinematic=(context==PadContext::first_cinematic ||
        context==PadContext::learn_cinematic) &&
        (sdl_fresh_actions(context)&r2fix::pad_action_bit(PadAction::skip));
    const bool map_jump=context==PadContext::world_map &&
        (sdl_fresh_actions(PadContext::world_map)&r2fix::pad_action_bit(PadAction::jump));
    if(!gameplay && !native_cinematic && !map_jump)return native;
    r2fix::IptActionReadback row{};
    std::array<char,64> name{};
    unsigned index=0;
    if(!ipt_live_entry(entry,row,index,name)) return native;
    // The approved CD has stripped names. Match the entire observed
    // 28-entry structural fingerprint and exact table membership first.
    // Reference action indices remain subject to hardware confirmation.

    // Native action 20 = CouperCinematique, 21 = TexteSuivant in the
    // reference enumeration. Leave Jail_20 to its existing guarded
    // level request, avoiding a simultaneous native skip and level change.
    const auto* binding=map_jump ?
        r2fix::pad_world_map_ipt_binding(index,g_sdl_input_actions) :
        gameplay ? r2fix::pad_gameplay_ipt_binding(index,g_sdl_input_actions) : nullptr;
    const std::string_view entry_name(name.data());
    const bool requested=native_cinematic ? (index==20u || index==21u) :
        (binding && (entry_name.empty() ||
         r2fix::ipt_name_contains(entry_name,binding->name_fragment)));
    if(requested) {
        if(g_log && gameplay) {
            using r2fix::PadTraceRoute;
            switch(index) {
                case 10:targeted_pad_route(PadAction::jump,PadTraceRoute::jump,"IPT10");break;
                case 13:targeted_pad_route(PadAction::target,PadTraceRoute::strafe,"IPT13");break;
                case 14:targeted_pad_route(PadAction::target,PadTraceRoute::dive,"IPT14");break;
                case 15:targeted_pad_route(PadAction::jump,PadTraceRoute::surface,"IPT15");break;
                case 21:targeted_pad_route(PadAction::jump,PadTraceRoute::dialogue,"IPT21");break;
            }
        }
        if(g_log && context==PadContext::learn_cinematic) {
            static DWORD last_report=0;
            const DWORD now=GetTickCount();
            if(!last_report || DWORD(now-last_report)>=250u) {
                last_report=now;
                char msg[160]{};
                std::snprintf(msg,sizeof(msg),
                    "RUNTIME-LEARN10-INPUT: native-IPT-index=%u pad-skip-forwarded=1",index);
                log_line(msg);
            }
        }
        static bool map_jump_reported=false,map_dialogue_reported=false;
        if(map_jump && index==10u && !map_jump_reported) {
            map_jump_reported=true;
            log_line("RUNTIME-SDL3: native-route=MAP-jump IPT-index=10 source=retail-fingerprint");
        }
        if(map_jump && index==21u && !map_dialogue_reported) {
            map_dialogue_reported=true;
            log_line("RUNTIME-SDL3: native-route=MAP-next-dialogue IPT-index=21 source=retail-fingerprint");
        }
        static std::uint32_t seen=0;
        if(index<32u && !(seen&(1u<<index))) {
            seen|=1u<<index;
            char msg[160]{};
            std::snprintf(msg,sizeof(msg),"RUNTIME-SDL3: native-route=IPT-action index=%u source=retail-fingerprint",index);
            log_line(msg);
        }
        return 1;
    }
    return native;
}
float ipt_gameplay_axis(void* entry,bool vertical) noexcept {
    const auto base=intro_game_base();
    const auto original=reinterpret_cast<IptAnalogGetter>(base+0x2E8D0u);
    const float native=original(entry);
    if(!ipt_current_gameplay() ||
       (g_sdl_input_movement.x==0.f && g_sdl_input_movement.y==0.f)) return native;
    r2fix::IptActionReadback row{};
    unsigned index=0;
    std::array<char,64> name{};
    std::uint32_t slot=0;
    const auto slot_rva=vertical?0xB9B58u:0xB9B54u;
    if(!ipt_read(base+slot_rva,&slot,4) ||
       slot!=reinterpret_cast<std::uintptr_t>(entry) ||
       !ipt_live_entry(entry,row,index,name))return native;
    // This consumer's script-owned pointer is the axis identity, not
    // a reference enum index (the script can select a different entry).
    if(name[0] && !r2fix::ipt_name_contains(name.data(),vertical?"axey":"axex"))return native;
    std::int8_t lo=0,center=0,hi=0;
    if(!ipt_read(base+(vertical?0xA40ACu:0xA40A4u),&lo,1) ||
       !ipt_read(base+(vertical?0xB9B60u:0xB9B5Cu),&center,1) ||
       !ipt_read(base+(vertical?0xA40B0u:0xA40A8u),&hi,1) ||
       lo>=center || hi<=center)return native;
    const float unit=vertical?g_sdl_input_movement.y:g_sdl_input_movement.x;
    const float value=r2fix::ipt_calibrated_axis(unit,lo,center,hi);
    static bool reported[2]{};
    if(!reported[vertical]) {
        reported[vertical]=true;
        char msg[180]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-SDL3: native-route=IPT-axis axis=%c index=%u calibration=%d,%d,%d",
            vertical?'Y':'X',index,int(lo),int(center),int(hi));
        log_line(msg);
    }
    return value;
}
float __cdecl ipt_gameplay_x(void* entry) { return ipt_gameplay_axis(entry,false); }
float __cdecl ipt_gameplay_y(void* entry) { return ipt_gameplay_axis(entry,true); }
// The retail CD PE SHA256 9bae484b...a72713 has a separate joystick
// poll, VA 496DE0, called at VA 496ACA. Its successful output contains
// a button mask and six center-relative axes. The caller subsequently
// calculates directional bits (497050) and history (4970C0).
// Neutralize that normalized output only; keep COM acquisition, status,
// keyboard GetDeviceState(256), and the native direction/history logic.
// The approved original engine can store mutable state in existing RWX
// regions under Wine (also observed by the intro replay audit). Accept
// already writable RW/RWX pages only; never change page permissions.
constexpr bool native_joystick_writable_page(DWORD protection) noexcept {
    const auto access=protection&0xffu;
    return !(protection&(PAGE_GUARD|PAGE_NOACCESS)) &&
           (access==PAGE_READWRITE || access==PAGE_EXECUTE_READWRITE);
}
static_assert(native_joystick_writable_page(PAGE_READWRITE));
static_assert(native_joystick_writable_page(PAGE_EXECUTE_READWRITE));
static_assert(!native_joystick_writable_page(PAGE_READWRITE|PAGE_GUARD));
static_assert(!native_joystick_writable_page(PAGE_EXECUTE_READWRITE|PAGE_GUARD));
static_assert(!native_joystick_writable_page(PAGE_NOACCESS));
static_assert(!native_joystick_writable_page(PAGE_READONLY));
static_assert(!native_joystick_writable_page(PAGE_EXECUTE_READ));
static_assert(!native_joystick_writable_page(PAGE_EXECUTE));
static_assert(!native_joystick_writable_page(PAGE_WRITECOPY));
static_assert(!native_joystick_writable_page(PAGE_EXECUTE_WRITECOPY));
using NativeJoystickPoll=unsigned short (__cdecl*)(void*);
unsigned short __cdecl exclusive_sdl3_joystick_poll(void* device) noexcept {
    const auto original=reinterpret_cast<NativeJoystickPoll>(intro_game_base()+0x96DE0u);
    const auto result=original(device);
    // Disable native joystick output regardless of SDL3 connection,
    // foreground, initialization or semantic context. SDL3 alone owns
    // controller commands; its existing delivery/focus gate is separate.
    static std::atomic<bool> entered{false}, failed_poll{false},
        unreadable{false}, unwritable{false}, reported{false};
    if(!entered.exchange(true))
        log_line("RUNTIME-SDL3: native-joystick-poll=entered policy=exclusive-sdl3");
    if(result!=1u) {
        if(!failed_poll.exchange(true)) {
            char msg[128]{};
            std::snprintf(msg,sizeof(msg),"RUNTIME-SDL3: native-joystick-poll=non-success result=%u",unsigned(result));
            log_line(msg);
        }
        return result;
    }
    std::uint32_t state=0;
    std::uint32_t words[9]{};
    const auto ptr=reinterpret_cast<std::uintptr_t>(device);
    if(!ipt_read(ptr+8u,&state,4) || !state ||
       !ipt_read(state,words,sizeof(words))) {
        if(!unreadable.exchange(true))
            log_line("RUNTIME-SDL3: native-joystick-neutralization=refused reason=unreadable-state");
        return result;
    }
    if(!r2fix::neutralize_native_joystick(true,words,9))return result;
    // Write only the two verified ranges, never flags/direction bits.
    // Direction/history are recomputed by the original caller.
    MEMORY_BASIC_INFORMATION page{};
    const bool queried=VirtualQuery(reinterpret_cast<void*>(state),&page,sizeof(page))==sizeof(page);
    const auto base=reinterpret_cast<std::uintptr_t>(page.BaseAddress);
    const bool bounded=queried && std::uintptr_t(state)>=base &&
        page.RegionSize>=sizeof(words) &&
        std::uintptr_t(state)-base<=page.RegionSize-sizeof(words);
    if(!queried || page.State!=MEM_COMMIT ||
       !native_joystick_writable_page(page.Protect) || !bounded) {
        if(!unwritable.exchange(true)) {
            char msg[224]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3: native-joystick-neutralization=refused reason=unwritable-state queried=%u committed=%u protect=0x%lX bounds=%u",
                unsigned(queried),unsigned(page.State==MEM_COMMIT),
                static_cast<unsigned long>(page.Protect),unsigned(bounded));
            log_line(msg);
        }
        return result;
    }
    std::memcpy(reinterpret_cast<void*>(state+4u),words+1,4u);
    std::memcpy(reinterpret_cast<void*>(state+12u),words+3,24u);
    if(!reported.exchange(true)) {
        char msg[200]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-SDL3: native-joystick-neutralized=1 source=retail-DirectInput-poll96DE0 policy=exclusive-sdl3 keyboard=preserved protect=0x%lX",
            static_cast<unsigned long>(page.Protect));
        log_line(msg);
    }
    return result;
}
void install_ipt_gameplay_hooks() {
    if(g_ipt_hooks_installed)return;
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if(!base)return;
    const auto* mz=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(mz->e_magic!=IMAGE_DOS_SIGNATURE || mz->e_lfanew<=0 || mz->e_lfanew>=0x1000)return;
    const auto* pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(base+mz->e_lfanew);
    if(pe->Signature!=IMAGE_NT_SIGNATURE || pe->FileHeader.TimeDateStamp!=kOriginalTimestamp ||
       pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
       pe->OptionalHeader.SizeOfImage!=0x1D7000u)return;
    struct Site { std::uintptr_t rva; BYTE expected[5]; std::uintptr_t dest; };
    const Site sites[]={
        {0x2E7ADu,{0xE8,0x0E,0x03,0x00,0x00},reinterpret_cast<std::uintptr_t>(&ipt_gameplay_predicate)},
        {0x6E755u,{0xE8,0x76,0x01,0xFC,0xFF},reinterpret_cast<std::uintptr_t>(&ipt_gameplay_x)},
        {0x6E774u,{0xE8,0x57,0x01,0xFC,0xFF},reinterpret_cast<std::uintptr_t>(&ipt_gameplay_y)},
        {0x96ACAu,{0xE8,0x11,0x03,0x00,0x00},reinterpret_cast<std::uintptr_t>(&exclusive_sdl3_joystick_poll)}
    };
    // Verify all sites before changing any, then acquire all protections.
    for(const auto& s:sites)if(std::memcmp(base+s.rva,s.expected,5)!=0) {
        log_line("RUNTIME-SDL3: IPT-hooks-refused=signature");return;
    }
    constexpr unsigned site_count=sizeof(sites)/sizeof(sites[0]);
    DWORD prot[site_count]{};
    unsigned writable=0;
    for(;writable<site_count;++writable)
        if(!VirtualProtect(base+sites[writable].rva,5,PAGE_EXECUTE_READWRITE,&prot[writable]))break;
    if(writable!=site_count) {
        while(writable) { --writable; DWORD ignored=0; VirtualProtect(base+sites[writable].rva,5,prot[writable],&ignored); }
        log_line("RUNTIME-SDL3: IPT-hooks-refused=protection");return;
    }
    for(unsigned i=0;i<site_count;++i) {
        auto* at=base+sites[i].rva;
        BYTE patch[5]{0xE8};
        const auto delta=std::uint32_t(sites[i].dest-reinterpret_cast<std::uintptr_t>(at+5));
        std::memcpy(patch+1,&delta,4);
        std::memcpy(at,patch,5);
        FlushInstructionCache(GetCurrentProcess(),at,5);
    }
    // Sites can occupy the same page. Restore in reverse order.
    for(unsigned i=site_count;i>0;--i) { DWORD ignored=0; VirtualProtect(base+sites[i-1].rva,5,prot[i-1],&ignored); }
    g_ipt_hooks_installed=true;
    log_line("RUNTIME-SDL3: IPT-hooks-installed=1 predicate+two-analog-consumers+native-joystick-poll scope=verified-playable-levels");
}

// Opt-in read-only observation. The documented PC StandardGame layout
// distinguishes current/max/max-max health (0x21/22/23). The live
// Rayman root and actor backlink are checked on each observation.
// Behaviour 14 is a research candidate, not an authorized effect site.
struct RumbleImpactRequest {
    bool requested=false, death=false;
    std::uint32_t device=0,scene=0;
    unsigned hp=0;
    int behaviour=-1;
    unsigned duration() const noexcept {
        return death?r2fix::SdlGamepads::death_rumble_ms:250u;
    }
};
bool emit_rumble_impact(const RumbleImpactRequest& r,r2fix::SdlGamepads& pads) noexcept {
    if(!r.requested)return false;
    static unsigned reports=0;
    const std::uint16_t low=r.death?65535u:49152u, high=r.death?32768u:49152u;
    const bool ok=pads.rumble(low,high,r.duration(),r.death);
    if(g_log && reports<240u) {
        char msg[240]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-SDL3-RUMBLE-%s: result=%s device=%u scene=%u hp=%u behaviour=%d duration_ms=%u low=%u high=%u pilot=1",
            r.death?"DEATH":"DAMAGE",ok?"accepted":"unavailable",unsigned(r.device),unsigned(r.scene),
            r.hp,r.behaviour,r.duration(),unsigned(low),unsigned(high));
        log_line(msg); ++reports;
    }
    return ok;
}
void observe_rumble_gameplay(bool foreground,r2fix::PadContext context,
                              std::uint32_t scene,const r2fix::PadSample& sample,
                              r2fix::SdlGamepads& pads,bool pilot,bool include_death=false,
                              RumbleImpactRequest* deferred=nullptr,
                              bool include_checkpoint_death=false,
                              bool include_state_death=false,
                              bool boundary_death=false) noexcept {
    struct Observation {
        std::uint32_t scene=0,so=0,model=0;
        int hp=-1,max=-1,cap=-1,behaviour=-1;
    };
    static Observation previous{};
    static unsigned reports=0;
    static r2fix::RumbleDamageGate damage_gate;
    if(deferred)*deferred={};
    if(!pilot && (!g_log || reports>=240u)) return;
    if(!foreground || context!=r2fix::PadContext::gameplay || !scene) {
        previous={};
        damage_gate.update({});
        return;
    }
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    std::uint32_t ray=0,family=0,model=0,personal=0;
    Jail20TraceActor actor{};
    std::uint8_t hp=0,max_hp=0,cap=0;
    if(!base || !read_u32(base+kRaymanSuperObjectRva,ray) ||
       !jail20_actor(ray,actor) ||
       !jail20_field(actor.standard,0,family) ||
       !jail20_field(actor.standard,4,model) ||
       !jail20_field(actor.standard,8,personal) ||
       actor.standard>0xffffffffu-0x23u ||
       !read_u8(std::uintptr_t(actor.standard)+0x21u,hp) ||
       !read_u8(std::uintptr_t(actor.standard)+0x22u,max_hp) ||
       !read_u8(std::uintptr_t(actor.standard)+0x23u,cap)) {
        previous={};
        damage_gate.update({});
        return;
    }
    const int behaviour=jail20_behaviour(actor);
    if(behaviour<0) { previous={}; damage_gate.update({}); return; }
    bool damage_requested=false,death_requested=false;
    if(pilot) {
        // This live identity and behaviour count were confirmed in the
        // owner's retail log. Other models/unknown layouts fail closed.
        r2fix::RumbleHealthSample health{};
        if(family==0 && model==0 && personal==0 && actor.count==46 &&
           sample.connected && sample.device_id)
            health={scene,ray,actor.model,sample.device_id,int(hp),int(max_hp),int(cap),behaviour};
        const bool requested=damage_gate.update(health,include_death,include_checkpoint_death,include_state_death,boundary_death);
        death_requested=requested && (hp==0 || ((include_checkpoint_death || include_state_death) && behaviour==21) ||
            (include_state_death && behaviour==10 && boundary_death));
        damage_requested=requested && !death_requested;
        if(requested) {
            // Previous HP-edge pilot amplitudes, not exact Dreamcast effects.
            const RumbleImpactRequest impact{true,death_requested,sample.device_id,scene,unsigned(hp),behaviour};
            if(deferred)*deferred=impact;
            else emit_rumble_impact(impact,pads);
        }
    }
    const bool baseline=previous.scene!=scene || previous.so!=ray ||
                        previous.model!=actor.model || previous.hp<0;
    const bool health_changed=hp!=previous.hp || max_hp!=previous.max || cap!=previous.cap;
    const bool hit_candidate_edge=(behaviour==14)!=(previous.behaviour==14);
    const bool death_candidate_edge=(behaviour==21)!=(previous.behaviour==21);
    const auto death_route=[](int b) {return b==10 || b==21 || b==43 || b==44 || b==0 || b==45;};
    const bool native_edge=include_state_death && behaviour!=previous.behaviour &&
        (death_route(behaviour) || death_route(previous.behaviour));
    if(g_log && reports<240u && (baseline || health_changed || hit_candidate_edge || death_candidate_edge ||
                                 native_edge || death_requested)) {
        char msg[420]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-SDL3-RUMBLE-EVENT: t_ms=%lu scene=%u family=%u model=%u personal=%u behaviours=%u hp=%u max=%u cap=%u behaviour=%d previous_hp=%d previous_behaviour=%d baseline=%u pilot=%u damage_requested=%u death_requested=%u boundary_death=%u diagnostic-only=1",
            static_cast<unsigned long>(GetTickCount()),unsigned(scene),
            unsigned(family),unsigned(model),unsigned(personal),unsigned(actor.count),
            unsigned(hp),unsigned(max_hp),unsigned(cap),behaviour,
            baseline?-1:previous.hp,baseline?-1:previous.behaviour,unsigned(baseline),unsigned(pilot),unsigned(damage_requested),unsigned(death_requested),unsigned(boundary_death));
        log_line(msg);
        ++reports;
    }
    previous={scene,ray,actor.model,int(hp),int(max_hp),int(cap),behaviour};
}

// Mode 7: authenticate the loaded helicopter rule without changing the
// native interpreter or issuing any motor request. Behaviour edges are
// observations only: they are not proof that any of its four branches ran.
void observe_rumble_helicopter_rule(bool foreground,r2fix::PadContext context,
                                   std::uint32_t scene,const r2fix::PadSample& sample) noexcept {
    static std::uint32_t last_scene=0,last_model=0,last_device=0;
    static int previous=-1;
    static bool matched=false;
    static unsigned reports=0;
    if(!g_log || reports>=120u) return;
    if(!foreground || context!=r2fix::PadContext::gameplay || !scene ||
       !sample.connected || !sample.device_id) {
        last_scene=last_model=last_device=0; previous=-1; matched=false;
        return;
    }
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    std::uint32_t ray=0;
    Jail20TraceActor actor{};
    if(!base || !read_u32(base+kRaymanSuperObjectRva,ray) ||
       !jail20_actor(ray,actor) || actor.count!=46 || !jail20_ids(actor,0,0,0)) {
        last_scene=last_model=last_device=0; previous=-1; matched=false;
        return;
    }
    if(scene!=last_scene || actor.model!=last_model || sample.device_id!=last_device) {
        last_scene=scene; last_model=actor.model; last_device=sample.device_id;
        previous=-1;
        r2fix::HelicopterRuleFingerprint fp{};
        std::uint32_t nodes=0;
        if(jail20_rule(actor,4,0,nodes) && nodes<=0xffffffffu-254u*8u) {
            for(unsigned i=0;i<254u;++i) {
                std::uint32_t v=0;
                std::uint8_t d=0,t=0;
                const auto at=std::uintptr_t(nodes)+8u*i;
                if(!read_u32(at,v) || !read_u8(at+6,d) || !read_u8(at+7,t) ||
                   !fp.add(v,d,t) || fp.complete) break;
            }
        }
        matched=fp.matched();
        char msg[220]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-SDL3-RUMBLE-HELICO: scene=%u nodes=%u complete=%u shape=%08X scalar=%08X matched=%u diagnostic-only=1",
            unsigned(scene),fp.nodes,unsigned(fp.complete),unsigned(fp.shape),
            unsigned(fp.scalar),unsigned(matched));
        log_line(msg); ++reports;
    }
    const int current=jail20_behaviour(actor);
    if(matched && current>=0 && current!=previous &&
       (current==4 || previous==4) && reports<120u) {
        char msg[160]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-SDL3-RUMBLE-HELICO: scene=%u previous=%d behaviour=%d diagnostic-only=1",
            unsigned(scene),previous,current);
        log_line(msg); ++reports;
    }
    previous=current;
}

// Modes 10/11: read-only behaviour reference. Never install the private
// script or change the native interpreter. Use the same SDL delivery path
// and original low/strong amplitudes to isolate branch selection from
// actuator repeatability. Do not enable by default.
// Mode 16: read-only discovery in the owner-supplied rodeo_10 scene.
// A matching Perso variable is a correlation, not yet rider ownership.
// Do not modify the shell or issue any shell motor command.
template<std::size_t N>
bool read_shell_rule(std::uint32_t nodes,std::array<r2fix::DcPcScriptNode,N>& out) noexcept {
    SIZE_T got=0;
    return nodes>=0x10000u && nodes<=0xffffffffu-sizeof(out) &&
        ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(std::uintptr_t(nodes)),
                          out.data(),sizeof(out),&got) && got==sizeof(out);
}
bool authenticate_shell_model(const Jail20TraceActor& a,int& ride,int& destroy) noexcept {
    ride=destroy=-1;
    if(a.count!=21u)return false;
    for(unsigned b=0;b<a.count;++b) {
        std::uint32_t n=0;
        if(!jail20_rule(a,b,0,n))continue;
        if(n<=0xffffffffu-179u*8u &&
           jail20_node(n,178,0,0,8)) {
            r2fix::DcShellRideOriginal source{};
            if(read_shell_rule(n,source) && r2fix::authenticate_dc_shell_ride(source)) {
                if(ride>=0)return false;
                ride=int(b);
            }
        }
        if(n<=0xffffffffu-108u*8u &&
           jail20_node(n,0,11,1,2) && jail20_node(n,107,0,0,8)) {
            r2fix::DcShellDestroyOriginal source{};
            if(read_shell_rule(n,source) && r2fix::authenticate_dc_shell_destroy(source)) {
                if(destroy>=0)return false;
                destroy=int(b);
            }
        }
    }
    return ride>=0 && destroy>=0 && ride!=destroy;
}
struct ShellLinkSummary {
    int first=-1,count=-1;
};
ShellLinkSummary shell_perso_links(const Jail20TraceActor& a,std::uint32_t target) noexcept {
    std::uint32_t mem=0,ref=0,decl=0,infos=0,bytes=0,buffer=0;
    std::uint8_t count=0;
    if(!target || !jail20_field(a.mind,12,mem) ||
       !jail20_field(mem,0,ref) || !jail20_field(ref,0,decl) ||
       !jail20_field(decl,4,infos) || !jail20_field(decl,8,bytes) ||
       decl>0xffffffffu-12u || !read_u8(std::uintptr_t(decl)+12,count) ||
       !count || count>160u || !bytes || bytes>65536u ||
       !jail20_field(mem,8,buffer) || buffer<0x10000u || buffer>0xffffffffu-bytes)
        return {};
    ShellLinkSummary result{-1,0};
    for(unsigned i=0;i<count;++i) {
        std::uint32_t kind=0,off=0,value=0;
        if(!jail20_field(infos,i*16u+4u,kind))return {};
        if(kind!=9u)continue;
        if(!jail20_field(infos,i*16u,off) || off>bytes || bytes-off<4u ||
           !read_u32(std::uintptr_t(buffer)+off,value))return {};
        if(value==target) {
            if(result.first<0)result.first=int(i);
            ++result.count;
        }
    }
    return result;
}
struct ShellTraceCandidate {
    Jail20TraceActor actor{};
    int ride=-1,destroy=-1,behaviour=-2,ray_behaviour=-2;
    ShellLinkSummary to_ray{},to_shell{};
    std::uint32_t flags=0,ray_flags=0;
    bool seen=false;
};
bool find_shell_trace_candidates(std::uintptr_t base,
                                  std::array<ShellTraceCandidate,8>& out,
                                  unsigned& count) noexcept {
    count=0;
    for(const auto rva:{0x100FD0u,0x100FC4u}) {
        std::uint32_t root=0,child=0,prev=0;
        if(!read_u32(base+rva,root) || !jail20_field(root,8,child))return false;
        unsigned n=0;
        for(;child && n<4096u;++n) {
            std::uint32_t type=0,next=0,parent=0,back=0;
            if(!jail20_field(child,0,type) || !jail20_field(child,20,next) ||
               !jail20_field(child,24,back) || back!=prev ||
               !jail20_field(child,28,parent) || parent!=root || next==child)return false;
            if(type==2u) {
                Jail20TraceActor a{};
                int ride=-1,destroy=-1;
                if(jail20_actor(child,a) && authenticate_shell_model(a,ride,destroy)) {
                    if(count>=out.size())return false;
                    out[count++]={a,ride,destroy};
                }
            }
            prev=child;child=next;
        }
        if(child)return false;
    }
    return true;
}
void observe_shell_reference(bool foreground,r2fix::PadContext context,
                              std::uint32_t scene,const r2fix::PadSample& sample) noexcept {
    static std::array<ShellTraceCandidate,8> candidates{};
    static std::uint32_t scene_before=0,device_before=0,last_scan=0,last_sample=0;
    static unsigned count=0,reports=0,scan_reports=0,edge_reports=0,owner_reports=0;
    static std::uint32_t last_owner=0;
    static int last_owner_behaviour=-2;
    static bool last_owner_shell=false;
    static bool scanned=false;
    const bool live=g_log && foreground && context==r2fix::PadContext::gameplay &&
        (scene==r2fix::pad_playable_scene_id("rodeo_10") ||
         scene==r2fix::pad_playable_scene_id("rodeo_40") ||
         scene==r2fix::pad_playable_scene_id("rodeo_60")) && sample.connected && sample.device_id;
    if(!live || scene!=scene_before || sample.device_id!=device_before) {
        count=0;scanned=false;last_sample=0;
        last_owner=0;last_owner_behaviour=-2;last_owner_shell=false;
    }
    scene_before=live?scene:0;device_before=live?sample.device_id:0;
    if(!live || (reports>=300u && edge_reports>=120u && owner_reports>=120u))return;
    const auto now=std::uint32_t(GetTickCount());
    if(last_sample && std::uint32_t(now-last_sample)<20u)return;
    last_sample=now;
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    std::uint32_t ray=0,ray_flags=0;
    Jail20TraceActor player{};
    if(!base || !read_u32(base+kRaymanSuperObjectRva,ray) || !jail20_actor(ray,player) ||
       !jail20_field(player.standard,0x24u,ray_flags))return;
    const bool player_is_rayman=player.count==46u && jail20_ids(player,0,0,0);
    // The global actor slot is transiently occupied by shell-model actors.
    // Observe those samples before the old Rayman-only guard drops them.
    const int owner_b=jail20_behaviour(player);
    if(owner_b<0)return;
    const bool owner_changed=ray!=last_owner;
    int owner_ride=-1,owner_destroy=-1;
    const bool owner_shell=player.count==21u && authenticate_shell_model(player,owner_ride,owner_destroy);
    if((owner_changed || owner_shell!=last_owner_shell ||
        (owner_shell && owner_b!=last_owner_behaviour)) && owner_reports<120u) {
        ++owner_reports;
        std::uint32_t family=0,model=0,personal=0;
        if(jail20_field(player.standard,0,family) && jail20_field(player.standard,4,model) &&
           jail20_field(player.standard,8,personal)) {
            char msg[350]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-SHELL-OWNER: t_ms=%u scene=%u device=%u changed=%u rayman=%u shell_matched=%u family=%u model=%u personal=%u behaviours=%u behaviour=%d ride=%d destroy=%d flags=0x%08X south=%u east=%u read-only=1",
                unsigned(now),unsigned(scene),unsigned(sample.device_id),unsigned(owner_changed),
                unsigned(player_is_rayman),unsigned(owner_shell),unsigned(family),unsigned(model),unsigned(personal),
                unsigned(player.count),owner_b,owner_ride,owner_destroy,unsigned(ray_flags),unsigned(sample.south),unsigned(sample.east));
            log_line(msg);
        }
    }
    last_owner=ray;last_owner_behaviour=owner_b;last_owner_shell=owner_shell;
    if(!player_is_rayman)return;
    if(!scanned || std::uint32_t(now-last_scan)>=1000u) {
        scanned=true;last_scan=now;
        std::array<ShellTraceCandidate,8> fresh{};
        unsigned found=0;
        const bool ok=find_shell_trace_candidates(base,fresh,found);
        if(ok) {
            for(unsigned i=0;i<found;++i)
                for(unsigned j=0;j<count;++j)
                    if(fresh[i].actor.so==candidates[j].actor.so &&
                       fresh[i].actor.model==candidates[j].actor.model &&
                       fresh[i].actor.mind==candidates[j].actor.mind &&
                       fresh[i].actor.table==candidates[j].actor.table)
                        fresh[i]=candidates[j];
            candidates=fresh;count=found;
        } else count=0;
        if(scan_reports<12u) {
            ++scan_reports;
            char msg[180]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-SHELL-SCAN: t_ms=%u scene=%u complete=%u matched=%u mode=16 read-only=1",
                unsigned(now),unsigned(scene),unsigned(ok),count);
            log_line(msg);
        }
    }
    const int rb=jail20_behaviour(player);
    if(rb<0)return;
    for(unsigned i=0;i<count;++i) {
        auto& e=candidates[i];
        Jail20TraceActor a{};
        std::uint32_t family=0,model=0,personal=0,flags=0;
        if(!jail20_actor(e.actor.so,a) || a.model!=e.actor.model ||
           a.mind!=e.actor.mind || a.table!=e.actor.table || a.count!=21u ||
           !jail20_field(a.standard,0,family) || !jail20_field(a.standard,4,model) ||
           !jail20_field(a.standard,8,personal) || !jail20_field(a.standard,0x24u,flags)) {
            e.seen=false;continue;
        }
        const int b=jail20_behaviour(a);
        if(b<0)continue;
        const auto to_ray=shell_perso_links(a,ray),to_shell=shell_perso_links(player,a.so);
        if(e.seen && e.behaviour==b && e.ray_behaviour==rb && e.flags==flags &&
           e.ray_flags==ray_flags && e.to_ray.first==to_ray.first && e.to_ray.count==to_ray.count &&
           e.to_shell.first==to_shell.first && e.to_shell.count==to_shell.count)continue;
        // Reserve a separate budget for entry/exit of the authenticated
        // ride/destroy states and the candidate player ride behaviour.
        // Ordinary flag/animation noise must never consume this budget.
        const bool ride_now=b==e.ride, destroy_now=b==e.destroy, rider_now=rb==9;
        const bool critical=e.seen?
            (ride_now!=(e.behaviour==e.ride) ||
             destroy_now!=(e.behaviour==e.destroy) ||
             rider_now!=(e.ray_behaviour==9)):
            (ride_now || destroy_now || rider_now);
        if(critical && edge_reports<120u) {
            ++edge_reports;
            char edge[330]{};
            std::snprintf(edge,sizeof(edge),
                "RUNTIME-SDL3-RUMBLE-SHELL-EDGE: t_ms=%u scene=%u device=%u previous=%d behaviour=%d ride=%d destroy=%d ray_previous=%d ray_behaviour=%d flags=0x%08X ray_flags=0x%08X south=%u east=%u matched_actors=%u read-only=1",
                unsigned(now),unsigned(scene),unsigned(sample.device_id),e.seen?e.behaviour:-1,b,e.ride,e.destroy,
                e.seen?e.ray_behaviour:-1,rb,unsigned(flags),unsigned(ray_flags),unsigned(sample.south),unsigned(sample.east),count);
            log_line(edge);
        }
        if(reports<300u) {
        ++reports;
        char msg[420]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-SDL3-RUMBLE-SHELL-STATE: t_ms=%u scene=%u device=%u family=%u model=%u personal=%u behaviour=%d ride=%d destroy=%d ray_behaviour=%d flags=0x%08X ray_flags=0x%08X shell_to_ray_first=%d shell_to_ray_count=%d ray_to_shell_first=%d ray_to_shell_count=%d mode=16 read-only=1",
            unsigned(now),unsigned(scene),unsigned(sample.device_id),unsigned(family),unsigned(model),
            unsigned(personal),b,e.ride,e.destroy,rb,unsigned(flags),unsigned(ray_flags),
            to_ray.first,to_ray.count,to_shell.first,to_shell.count);
        log_line(msg);
        }
        e.seen=true;e.behaviour=b;e.ray_behaviour=rb;e.flags=flags;e.ray_flags=ray_flags;
        e.to_ray=to_ray;e.to_shell=to_shell;
    }
}
// Independent opt-in observation: no motor requests, native state writes,
// or changes to the historical ground-shell probe and standard mode.
bool flight_trace_requested() noexcept {
    static const bool enabled=[] {
        wchar_t value[2]{};
        const bool requested=GetEnvironmentVariableW(L"RAYMAN2FIX_FLIGHT_TRACE",value,2)==1u && value[0]==L'1';
        if(requested && g_log)log_line("RUNTIME-FLIGHT-CONFIG: enabled=1 read-only=1 motors=unchanged");
        return requested;
    }();
    return enabled;
}
template<std::size_t N>
bool flight_rule_counts(const Jail20TraceActor& a,const std::array<unsigned,N>& expected) noexcept {
    if(a.count!=N || a.table>0xffffffffu-12u*N)return false;
    std::array<unsigned,N> counts{};
    for(unsigned b=0;b<N;++b) {
        std::uint8_t n=0;
        if(!read_u8(std::uintptr_t(a.table)+12u*b+8u,n))return false;
        counts[b]=n;
    }
    return r2fix::flight_rule_counts_match(expected,counts);
}
template<std::size_t N>
bool flight_read_rule(const Jail20TraceActor& a,unsigned b,unsigned r,
                      std::uint32_t shape,std::uint32_t scalar) noexcept {
    std::uint32_t at=0;
    std::array<r2fix::DcPcScriptNode,N> nodes{};
    return jail20_rule(a,b,r,at) && read_shell_rule(at,nodes) &&
           r2fix::authenticate_shell_rule(nodes,shape,scalar);
}
bool authenticate_flight_shell(const Jail20TraceActor& a) noexcept {
    std::uint32_t n=0;
    r2fix::DcShellPlaneOriginal source{};
    return flight_rule_counts(a,r2fix::flight_shell_rule_counts) &&
           flight_read_rule<179>(a,5,0,0x186381a7u,0x7d015becu) &&
           flight_read_rule<108>(a,11,0,0xc0317072u,0xe819fb56u) &&
           jail20_rule(a,12,0,n) && read_shell_rule(n,source) &&
           r2fix::authenticate_dc_shell_plane(source);
}
bool flight_reflex_table(const Jail20TraceActor& a,Jail20TraceActor& reflex) noexcept {
    reflex=a;
    std::uint32_t desc=0;
    return jail20_field(a.model,4,desc) && jail20_field(desc,0,reflex.table) &&
           reflex.table>=0x10000u && jail20_field(desc,4,reflex.count) &&
           reflex.count>0 && reflex.count<=100;
}
int flight_reflex_behaviour(const Jail20TraceActor& a,const Jail20TraceActor& reflex) noexcept {
    std::uint32_t memory=0,current=0;
    if(!jail20_field(a.mind,8,memory) || !jail20_field(memory,8,current) || current<reflex.table)return -1;
    const auto offset=current-reflex.table;
    return offset%12u==0 && offset/12u<reflex.count?int(offset/12u):-1;
}
bool authenticate_rhop_shake(const Jail20TraceActor& a,Jail20TraceActor& reflex) noexcept {
    // All four reflex counts and every nonempty reflex rule, plus a
    // normal-model anchor. Rhop's 43-node rule 2/0 is the DC site.
    return flight_rule_counts(a,r2fix::rhop_normal_rule_counts) &&
           flight_reflex_table(a,reflex) &&
           flight_rule_counts(reflex,r2fix::rhop_reflex_rule_counts) &&
           flight_read_rule<18>(a,0,0,0xb05fb50cu,0x04b3f34du) &&
           flight_read_rule<78>(reflex,0,0,0x346ceefeu,0xda50c649u) &&
           flight_read_rule<27>(reflex,0,1,0x775143a7u,0x2566422au) &&
           flight_read_rule<125>(reflex,0,2,0xa10acfe1u,0x346a2dcbu) &&
           flight_read_rule<43>(reflex,2,0,0xef33b30du,0x9682b948u) &&
           flight_read_rule<68>(reflex,2,1,0x7536736u,0x7808bdf5u) &&
           flight_read_rule<122>(reflex,3,0,0xbad38122u,0x2063a4cbu);
}
bool same_flight_actor(const Jail20TraceActor& a,const Jail20TraceActor& b) noexcept {
    return a.so==b.so && a.standard==b.standard && a.mind==b.mind &&
           a.model==b.model && a.table==b.table && a.count==b.count;
}
struct FlightTraceActor {
    Jail20TraceActor actor{},reflex{};
    r2fix::FlightTraceState state{};
    bool boss=false,seen=false;
};
using FlightTraceActors=std::array<FlightTraceActor,12>;
bool discover_flight_actors(std::uintptr_t base,bool rhop,FlightTraceActors& out,unsigned& count,bool include_shells=true) noexcept {
    count=0;out={};
    for(const auto rva:{0x100FD0u,0x100FC4u}) {
        std::uint32_t root=0,child=0,prev=0;
        if(!read_u32(base+rva,root) || !jail20_field(root,8,child))return false;
        unsigned n=0;
        for(;child && n<4096u;++n) {
            std::uint32_t so[8]{};
            SIZE_T got=0;
            if(child<0x10000u || child>0xffffffffu-sizeof(so) ||
               !ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(std::uintptr_t(child)),
                                  so,sizeof(so),&got) || got!=sizeof(so) ||
               so[6]!=prev || so[7]!=root || so[5]==child)return false;
            if(so[0]==2u) {
                Jail20TraceActor a{},reflex{};
                if(jail20_actor(child,a)) {
                    const bool shell=include_shells && a.count==21u && authenticate_flight_shell(a);
                    const bool boss=rhop && a.count==25u && authenticate_rhop_shake(a,reflex);
                    if(shell || boss) {
                        if(count>=out.size())return false;
                        for(unsigned i=0;i<count;++i)if(out[i].actor.so==child)return false;
                        out[count++]={a,reflex,{},boss,false};
                    }
                }
            }
            prev=child;child=so[5];
        }
        if(child)return false;
    }
    return true;
}
// Separate from the bounded diagnostic, so neither Log nor the trace
// sample budget is required for delivery. Discover a unique candidate
// from both native world roots, then revalidate live identity each poll.
r2fix::RhopMotorObservation observe_rhop_shake(bool eligible,std::uintptr_t base,
                                             std::uint32_t device) noexcept {
    static FlightTraceActor cached{};
    static std::uint32_t last_device=0,last_dynamic=0,last_inactive=0,last_scan=0;
    static bool scanned=false;
    static unsigned reports=0;
    std::uint32_t dynamic=0,inactive=0;
    if(!eligible || !base || !read_u32(base+0x100FD0u,dynamic) ||
       !read_u32(base+0x100FC4u,inactive) || dynamic<0x10000u || inactive<0x10000u) {
        cached={};last_device=last_dynamic=last_inactive=0;scanned=false;
        return {};
    }
    if(device!=last_device || dynamic!=last_dynamic || inactive!=last_inactive) {
        cached={};scanned=false;
        last_device=device;last_dynamic=dynamic;last_inactive=inactive;
    }
    const auto now=std::uint32_t(GetTickCount());
    if(!scanned || std::uint32_t(now-last_scan)>=1000u) {
        FlightTraceActors fresh{};
        unsigned found=0;
        const bool complete=discover_flight_actors(base,true,fresh,found,false);
        cached=complete && found==1u && fresh[0].boss?fresh[0]:FlightTraceActor{};
        scanned=true;last_scan=now;
        if(g_log && reports<120u) {
            ++reports;
            char msg[210]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-RHOP-MOTOR-SCAN: t_ms=%u complete=%u candidates=%u verified=%u read-only=1",
                unsigned(now),unsigned(complete),found,unsigned(cached.boss));
            log_line(msg);
        }
    }
    if(!cached.boss)return {};
    Jail20TraceActor actor{},reflex{};
    std::uint32_t parent=0,personal=0;
    if(!jail20_actor(cached.actor.so,actor) || !same_flight_actor(actor,cached.actor) ||
       !flight_reflex_table(actor,reflex) || !same_flight_actor(reflex,cached.reflex) ||
       !jail20_field(actor.so,28,parent) || (parent!=dynamic && parent!=inactive) ||
       !jail20_field(actor.standard,8,personal)) {
        cached={};return {};
    }
    const int state=flight_reflex_behaviour(actor,reflex);
    if(state<0)return {};
    // Re-authenticate the exact currently active rule, not just a stale
    // model/table address, before requesting a motor.
    const bool verified=state==2 && flight_read_rule<43>(reflex,2,0,0xef33b30du,0x9682b948u);
    return {verified,state,personal};
}
void observe_flight_trace(bool foreground,r2fix::PadContext context,std::uint32_t scene,
                          const r2fix::PadSample& sample) noexcept {
    static FlightTraceActors actors{};
    static std::uint32_t last_scene=0,last_device=0,last_scan=0,last_sample=0;
    static Jail20TraceActor last_owner{};
    static int last_owner_b=-2;
    static bool last_owner_shell=false,scanned=false;
    static unsigned count=0,owner_reports=0,shell_reports=0,boss_reports=0,scan_reports=0;
    const bool live=r2fix::flight_trace_scope(flight_trace_requested(),g_log,foreground,context,
                                            scene,sample.connected,sample.device_id);
    if(!live || scene!=last_scene || sample.device_id!=last_device) {
        actors={};count=0;scanned=false;last_sample=0;last_owner={};
        last_owner_b=-2;last_owner_shell=false;
    }
    last_scene=live?scene:0;last_device=live?sample.device_id:0;
    if(!live || (owner_reports>=200u && shell_reports>=400u && boss_reports>=400u))return;
    const auto now=std::uint32_t(GetTickCount());
    if(last_sample && std::uint32_t(now-last_sample)<20u)return;
    last_sample=now;
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    if(!base)return;
    std::uint32_t owner=0;
    Jail20TraceActor player{};
    const bool owner_valid=read_u32(base+kRaymanSuperObjectRva,owner) && jail20_actor(owner,player);
    if(!owner_valid)player={};
    const int owner_b=owner_valid?jail20_behaviour(player):-1;
    const bool rayman=owner_valid && player.count==46u && jail20_ids(player,0,0,0);
    const bool owned_shell=owner_valid && player.count==21u && authenticate_flight_shell(player);
    // Ordinary Rayman animation churn must not exhaust the owner budget
    // before acquiring a shell. Record changes of owner or shell state.
    if((!same_flight_actor(player,last_owner) ||
        (owned_shell && owner_b!=last_owner_b) || owned_shell!=last_owner_shell) && owner_reports<200u) {
        ++owner_reports;
        std::uint32_t family=0,model=0,personal=0;
        if(owner_valid) {
            jail20_field(player.standard,0,family);
            jail20_field(player.standard,4,model);
            jail20_field(player.standard,8,personal);
        }
        char msg[330]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-FLIGHT-OWNER: t_ms=%u scene=%u device=%u valid=%u rayman=%u shell=%u family=%u model=%u personal=%u normal=%d previous=%d south=%u east=%u read-only=1",
            unsigned(now),unsigned(scene),unsigned(sample.device_id),unsigned(owner_valid),unsigned(rayman),
            unsigned(owned_shell),unsigned(family),unsigned(model),unsigned(personal),owner_b,last_owner_b,
            unsigned(sample.south),unsigned(sample.east));
        log_line(msg);
    }
    last_owner=player;last_owner_b=owner_b;last_owner_shell=owned_shell;
    // The global slot can switch to a player-controlled shell; independently
    // inventory non-owner shell instances and the boss reflex to distinguish
    // autonomous actors from the local player's vehicle.
    if(!scanned || std::uint32_t(now-last_scan)>=1000u) {
        FlightTraceActors fresh{};
        unsigned found=0;
        const bool ok=discover_flight_actors(base,scene==r2fix::pad_playable_scene_id("rhop_10"),fresh,found);
        scanned=true;last_scan=now;
        if(ok) {
            for(unsigned i=0;i<found;++i)for(unsigned j=0;j<count;++j)
                if(same_flight_actor(fresh[i].actor,actors[j].actor) &&
                   fresh[i].boss==actors[j].boss && same_flight_actor(fresh[i].reflex,actors[j].reflex)) {
                    fresh[i].seen=actors[j].seen;fresh[i].state=actors[j].state;
                }
            actors=fresh;count=found;
        } else {actors={};count=0;}
        if(scan_reports<24u) {
            ++scan_reports;
            unsigned shells=0,bosses=0;
            for(unsigned i=0;i<count;++i)if(actors[i].boss)++bosses;else ++shells;
            char msg[180]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-FLIGHT-SCAN: t_ms=%u scene=%u complete=%u shells=%u bosses=%u read-only=1",
                unsigned(now),unsigned(scene),unsigned(ok),shells,bosses);
            log_line(msg);
        }
    }
    for(unsigned i=0;i<count;++i) {
        auto& e=actors[i];
        Jail20TraceActor a{},reflex{};
        if(!jail20_actor(e.actor.so,a) || !same_flight_actor(a,e.actor) ||
           (e.boss && (!flight_reflex_table(a,reflex) || !same_flight_actor(reflex,e.reflex)))) {
            e.seen=false;continue;
        }
        const r2fix::FlightTraceState state{jail20_behaviour(a),e.boss?flight_reflex_behaviour(a,reflex):-1,
                                          owner_valid && same_flight_actor(a,player)};
        if(state.normal<0 || (e.boss && state.reflex<0)) {e.seen=false;continue;}
        if(e.seen && state==e.state)continue;
        auto& reports=e.boss?boss_reports:shell_reports;
        if(reports<400u) {
            std::uint32_t family=0,model=0,personal=0;
            if(jail20_field(a.standard,0,family) && jail20_field(a.standard,4,model) && jail20_field(a.standard,8,personal)) {
                ++reports;
                char msg[350]{};
                std::snprintf(msg,sizeof(msg),
                    "RUNTIME-FLIGHT-%s: t_ms=%u scene=%u family=%u model=%u personal=%u normal=%d previous=%d reflex=%d reflex_previous=%d owned=%u player_normal=%d read-only=1",
                    e.boss?"RHOP":"SHELL",unsigned(now),unsigned(scene),unsigned(family),unsigned(model),unsigned(personal),
                    state.normal,e.seen?e.state.normal:-1,state.reflex,e.seen?e.state.reflex:-1,
                    unsigned(state.owned),owner_b);
                log_line(msg);
            }
        }
        e.seen=true;e.state=state;
    }
}
// Owner ly_10.sna: the seven trampoline actors share a single verified
// 70-node normal rule. Its DC counterpart is reported in the independent
// vibration inventory, but there is no owner DC level-local data yet.
// Trace and validated contact feedback: sample live positions and the declared
// vector; never intercept the interpreter or write native game data.
bool trampoline_trace_requested() noexcept {
    static const bool enabled=[] {
        wchar_t value[2]{};
        const bool requested=GetEnvironmentVariableW(L"RAYMAN2FIX_TRAMPOLINE_TRACE",value,2)==1u && value[0]==L'1';
        if(requested && g_log)log_line("RUNTIME-TRAMPOLINE-CONFIG: enabled=1 scope=playable-scenes read-only=1 motors=unchanged");
        return requested;
    }();
    return enabled;
}
struct TrampolineTraceActor {
    Jail20TraceActor actor{};
    std::uint32_t family=0,model_id=0,personal=0,nodes=0;
};
using TrampolineActors=std::array<TrampolineTraceActor,r2fix::trampoline_max_candidates>;
bool trampoline_vector_address(const Jail20TraceActor& a,std::uint32_t& address) noexcept {
    // Exact read-only DSG declaration from the verified rule: three variables,
    // a 20-byte buffer, vector kind 11 at byte 8. No pointer-valued reads.
    std::uint32_t mem=0,ref=0,decl=0,infos=0,bytes=0,buffer=0,off=0,kind=0;
    std::uint8_t count=0;
    if(!jail20_field(a.mind,12,mem) || !jail20_field(mem,0,ref) ||
       !jail20_field(ref,0,decl) || !jail20_field(decl,4,infos) ||
       !jail20_field(decl,8,bytes) || decl>0xffffffffu-12u ||
       !read_u8(std::uintptr_t(decl)+12,count) ||
       !jail20_field(infos,32u,off) || !jail20_field(infos,36u,kind) ||
       !r2fix::trampoline_vector_layout(bytes,count,off,kind) ||
       !jail20_field(mem,8,buffer) || buffer<0x10000u || buffer>0xffffffffu-bytes)return false;
    address=buffer+off;return true;
}
bool read_trampoline_trace_vector(const Jail20TraceActor& a,float (&v)[3]) noexcept {
    std::uint32_t address=0;
    if(!trampoline_vector_address(a,address))return false;
    SIZE_T got=0;
    if(!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(std::uintptr_t(address)),
                          v,sizeof(v),&got) || got!=sizeof(v))return false;
    for(float value:v)if(!std::isfinite(value) || std::fabs(value)>100000.f)return false;
    return true;
}
bool authenticate_trampoline_actor(const Jail20TraceActor& a,TrampolineTraceActor& out) noexcept {
    // Local numbering can change between levels. An exact native rule and
    // declaration layout are the only authorization for a candidate.
    std::uint8_t rules=0;
    std::uint32_t nodes=0,address=0,family=0,model_id=0,personal=0;
    if(a.count!=1u || a.table>0xffffffffu-8u ||
       !read_u8(std::uintptr_t(a.table)+8u,rules) ||
       !r2fix::trampoline_model_shape(a.count,rules) ||
       !jail20_rule(a,0,0,nodes) || !jail20_node(nodes,69,0,0,8))return false;
    r2fix::DcTrampolineOriginal source{};
    if(!read_shell_rule(nodes,source) || !r2fix::authenticate_dc_trampoline(source) ||
       !trampoline_vector_address(a,address) ||
       !jail20_field(a.standard,0,family) || !jail20_field(a.standard,4,model_id) ||
       !jail20_field(a.standard,8,personal))return false;
    out={a,family,model_id,personal,nodes};return true;
}
// A second native event class uses exactly the same world inventory. No
// local family/model/personal numbers authorize the checkpoint death.
struct BoundaryDeathActor {
    Jail20TraceActor actor{};
    std::uint32_t family=0,model_id=0,personal=0,deactivate=0,respawn=0;
};
using BoundaryDeathActors=std::array<BoundaryDeathActor,r2fix::trampoline_max_candidates>;
bool boundary_flag_address(const Jail20TraceActor& a,std::uint32_t& address) noexcept {
    std::uint32_t mem=0,ref=0,decl=0,infos=0,bytes=0,buffer=0,off=0,kind=0;
    std::uint8_t count=0;
    if(!jail20_field(a.mind,12,mem) || !jail20_field(mem,0,ref) ||
       !jail20_field(ref,0,decl) || !jail20_field(decl,4,infos) ||
       !jail20_field(decl,8,bytes) || decl>0xffffffffu-12u ||
       !read_u8(std::uintptr_t(decl)+12,count) ||
       !jail20_field(infos,96u,off) || !jail20_field(infos,100u,kind) ||
       !r2fix::boundary_flag_layout(bytes,count,off,kind) ||
       !jail20_field(mem,8,buffer) || buffer<0x10000u || buffer>0xffffffffu-bytes)return false;
    address=buffer+off;return true;
}
bool boundary_player_targets(const Jail20TraceActor& player,std::uint32_t deactivate,
                             std::uint32_t respawn) noexcept {
    // Relocated pointers must resolve to the live common player's normal
    // behaviour table, not a local model. Both rules target the same actor.
    std::uint32_t target=0,other=0;
    return player.count==46u && player.table<=0xffffffffu-120u &&
        jail20_field(deactivate,30u*8u,target) && target>=0x10000u &&
        jail20_field(respawn,43u*8u,other) && other==target &&
        jail20_node(deactivate,31,player.table+120u,4,28) &&
        jail20_node(respawn,44,player.table,3,28);
}
bool authenticate_boundary_actor(const Jail20TraceActor& a,const Jail20TraceActor& player,
                                 BoundaryDeathActor& out) noexcept {
    std::uint8_t rules3=0,rules4=0;
    std::uint32_t n3=0,n4=0,address=0,family=0,model_id=0,personal=0;
    if(a.count!=6u || a.table>0xffffffffu-56u ||
       !read_u8(std::uintptr_t(a.table)+44u,rules3) ||
       !read_u8(std::uintptr_t(a.table)+56u,rules4) ||
       !r2fix::boundary_model_shape(a.count,rules3,rules4) ||
       !jail20_rule(a,3,0,n3) || !jail20_rule(a,4,0,n4) ||
       !jail20_node(n3,78,0,0,8) || !jail20_node(n4,74,0,0,8))return false;
    r2fix::BoundaryDeactivateRule deactivate{};
    r2fix::BoundaryRespawnRule respawn{};
    if(!read_shell_rule(n3,deactivate) || !read_shell_rule(n4,respawn) ||
       !r2fix::authenticate_boundary_rules(deactivate,respawn) ||
       !boundary_player_targets(player,n3,n4) || !boundary_flag_address(a,address) ||
       !jail20_field(a.standard,0,family) || !jail20_field(a.standard,4,model_id) ||
       !jail20_field(a.standard,8,personal))return false;
    out={a,family,model_id,personal,n3,n4};return true;
}
bool read_boundary_death(const BoundaryDeathActors& candidates,unsigned count,
                         const Jail20TraceActor& player) noexcept {
    if(jail20_behaviour(player)!=10)return false;
    for(unsigned i=0;i<count;++i) {
        const auto& e=candidates[i];
        Jail20TraceActor a{};
        std::uint32_t n3=0,n4=0,address=0;
        std::uint8_t flag=0;
        if(!jail20_actor(e.actor.so,a) || a.standard!=e.actor.standard ||
           a.model!=e.actor.model || a.mind!=e.actor.mind || a.table!=e.actor.table ||
           a.count!=6u || !jail20_ids(a,e.family,e.model_id,e.personal) ||
           jail20_behaviour(a)!=4 || !jail20_rule(a,3,0,n3) || n3!=e.deactivate ||
           !jail20_rule(a,4,0,n4) || n4!=e.respawn ||
           !boundary_player_targets(player,n3,n4) || !boundary_flag_address(a,address) ||
           !read_u8(address,flag))continue;
        if(r2fix::boundary_death_active(10,4,flag))return true;
    }
    return false;
}
// Diagnostic-only observation of the original physical report and plank
// state transitions. No trigger or amplitude is inferred from proximity.
bool plank_trace_requested() noexcept {
    static const bool enabled=[] {
        wchar_t value[2]{};
        const bool requested=GetEnvironmentVariableW(L"RAYMAN2FIX_PLANK_TRACE",value,2)==1u && value[0]==L'1';
        if(requested && g_log)log_line("RUNTIME-PLANK-CONFIG: enabled=1 read-only=1 motors=unchanged");
        return requested;
    }();
    return enabled;
}
bool net_trace_requested() noexcept {
    static const bool enabled=[] {
        wchar_t value[2]{};
        const bool requested=GetEnvironmentVariableW(L"RAYMAN2FIX_NET_TRACE",value,2)==1u && value[0]==L'1';
        if(requested && g_log)log_line("RUNTIME-NET-CONFIG: enabled=1 read-only=1 motors=unchanged");
        return requested;
    }();
    return enabled;
}
bool pontoon_trace_requested() noexcept {
    static const bool enabled=[] {
        wchar_t value[2]{};
        const bool requested=GetEnvironmentVariableW(L"RAYMAN2FIX_PONTOON_TRACE",value,2)==1u && value[0]==L'1';
        if(requested && g_log)log_line("RUNTIME-PONTOON-CONFIG: enabled=1 read-only=1 motors=unchanged");
        return requested;
    }();
    return enabled;
}
bool remaining_contact_trace_requested() noexcept {
    static const bool enabled=[] {
        wchar_t value[2]{};
        const bool requested=GetEnvironmentVariableW(L"RAYMAN2FIX_REMAINING_CONTACT_TRACE",value,2)==1u && value[0]==L'1';
        if(requested && g_log)log_line("RUNTIME-REMAINING-CONTACT-CONFIG: enabled=1 read-only=1");
        return requested;
    }();
    return enabled;
}
struct PlankTraceActor {
    Jail20TraceActor actor{};
    std::uint32_t family=0,model_id=0,personal=0,start_nodes=0,rupture_nodes=0,activate_nodes=0;
    r2fix::PlankTraceGate gate{};
    std::uint32_t inactive_nodes=0,aux_nodes=0;
    std::array<std::uint32_t,10> remaining_rules{};
};
struct PlankTraceInventory {
    std::array<PlankTraceActor,128> actors{};
    r2fix::PlankMotorGate motor_gate{};
    unsigned count=0;
    bool complete=true,contact_seen=false,previous_report=false,previous_grounded=false;
    int previous_ground=-1,previous_obstacle=-1,previous_wall=-1,previous_character=-1;
    std::uint32_t previous_surface=0;
    int previous_ray_b=-1;
};
bool authenticate_plank_actor(const Jail20TraceActor& a,PlankTraceActor& out) noexcept {
    std::uint8_t r1=0,r3=0,r6=0,count=0;
    std::uint32_t n1=0,n3=0,n6=0,family=0,model_id=0,personal=0;
    std::uint32_t mem=0,ref=0,decl=0,infos=0,bytes=0,off2=0,kind2=0,off3=0,kind3=0;
    if(a.count!=9u || a.table>0xffffffffu-108u ||
       !read_u8(std::uintptr_t(a.table)+20,r1) ||
       !read_u8(std::uintptr_t(a.table)+44,r3) ||
       !read_u8(std::uintptr_t(a.table)+80,r6) ||
       !r2fix::plank_model_shape(a.count,r1,r3,r6) ||
       !jail20_rule(a,1,0,n1) || !jail20_rule(a,3,0,n3) || !jail20_rule(a,6,0,n6) ||
       !jail20_node(n1,8,0,0,8) || !jail20_node(n3,18,0,0,8) || !jail20_node(n6,14,0,0,8) ||
       !jail20_node(n1,7,a.table+72u,3,28) || !jail20_node(n3,17,a.table+48u,2,28) ||
       !jail20_node(n6,13,a.table+60u,2,28) ||
       !jail20_field(a.mind,12,mem) || !jail20_field(mem,0,ref) ||
       !jail20_field(ref,0,decl) || !jail20_field(decl,4,infos) ||
       !jail20_field(decl,8,bytes) || decl>0xffffffffu-12u ||
       !read_u8(std::uintptr_t(decl)+12,count) ||
       !jail20_field(infos,32u,off2) || !jail20_field(infos,36u,kind2) ||
       !jail20_field(infos,48u,off3) || !jail20_field(infos,52u,kind3) ||
       !r2fix::plank_dsg_layout(bytes,count,off2,kind2,off3,kind3))return false;
    r2fix::PlankStartRule start{};
    r2fix::PlankBreakRule rupture{};
    r2fix::PlankActivationRule activate{};
    if(!read_shell_rule(n1,start) || !read_shell_rule(n3,rupture) || !read_shell_rule(n6,activate) ||
       !r2fix::authenticate_plank_rules(start,rupture,activate) ||
       !jail20_field(a.standard,0,family) || !jail20_field(a.standard,4,model_id) ||
       !jail20_field(a.standard,8,personal))return false;
    out={a,family,model_id,personal,n1,n3,n6,{}};return true;
}
// Authenticate the net model independently from the plank motor.
// The two inventories share the bounded discovery walk.
bool authenticate_net_actor(const Jail20TraceActor& a,PlankTraceActor& out) noexcept {
    if(a.count!=4u || a.table>0xffffffffu-48u)return false;
    std::array<unsigned,4> counts{};
    for(unsigned i=0;i<counts.size();++i) {
        std::uint8_t n=0;
        if(!read_u8(std::uintptr_t(a.table)+12u*i+8u,n))return false;
        counts[i]=n;
    }
    if(!r2fix::net_model_shape(a.count,counts))return false;
    std::uint32_t n0=0,n1=0,n2=0,n3=0,n4=0,family=0,model_id=0,personal=0;
    std::uint32_t mem=0,ref=0,decl=0,infos=0,bytes=0;
    std::uint8_t count=0;
    if(!jail20_rule(a,0,0,n0) || !jail20_rule(a,1,0,n1) || !jail20_rule(a,2,0,n2) ||
       !jail20_rule(a,3,0,n3) || !jail20_rule(a,3,1,n4) ||
       !jail20_node(n0,33,0,0,8) || !jail20_node(n1,18,0,0,8) ||
       !jail20_node(n2,6,0,0,8) || !jail20_node(n3,88,0,0,8) || !jail20_node(n4,15,0,0,8) ||
       !jail20_node(n0,32,a.table+12u,2,28) || !jail20_node(n1,17,a.table+36u,3,28) ||
       !jail20_node(n3,87,a.table+24u,3,28) ||
       !jail20_field(a.mind,12,mem) || !jail20_field(mem,0,ref) ||
       !jail20_field(ref,0,decl) || !jail20_field(decl,4,infos) ||
       !jail20_field(decl,8,bytes) || decl>0xffffffffu-12u ||
       !read_u8(std::uintptr_t(decl)+12,count))return false;
    std::array<std::uint32_t,8> layout{};
    for(unsigned i=0;i<4u;++i)
        if(!jail20_field(infos,i*16u,layout[i*2u]) ||
           !jail20_field(infos,i*16u+4u,layout[i*2u+1u]))return false;
    if(!r2fix::net_dsg_layout(bytes,count,layout))return false;
    r2fix::NetIdleRule idle{};
    r2fix::NetActivationRule activation{};
    r2fix::NetInactiveRule inactive{};
    r2fix::NetMovingRule moving{};
    r2fix::NetAuxiliaryRule auxiliary{};
    if(!read_shell_rule(n0,idle) || !read_shell_rule(n1,activation) ||
       !read_shell_rule(n2,inactive) || !read_shell_rule(n3,moving) ||
       !read_shell_rule(n4,auxiliary) ||
       !r2fix::authenticate_net_rules(idle,activation,inactive,moving,auxiliary) ||
       !jail20_field(a.standard,0,family) || !jail20_field(a.standard,4,model_id) ||
       !jail20_field(a.standard,8,personal))return false;
    out={a,family,model_id,personal,n1,n3,n0,{},n2,n4};return true;
}
// Diagnostic only. Do not select any physical motor based on these states.
bool authenticate_pontoon_actor(const Jail20TraceActor& a,PlankTraceActor& out) noexcept {
    if(a.count!=3u || a.table>0xffffffffu-36u)return false;
    std::array<unsigned,3> counts{};
    for(unsigned i=0;i<counts.size();++i) {
        std::uint8_t n=0;
        if(!read_u8(std::uintptr_t(a.table)+12u*i+8u,n))return false;
        counts[i]=n;
    }
    if(!r2fix::pontoon_model_shape(a.count,counts))return false;
    std::uint32_t n0=0,n0b=0,n1=0,n2=0,family=0,model_id=0,personal=0;
    std::uint32_t mem=0,ref=0,decl=0,infos=0,bytes=0,offset=0,kind=0;
    std::uint8_t count=0;
    if(!jail20_rule(a,0,0,n0) || !jail20_rule(a,0,1,n0b) ||
       !jail20_rule(a,1,0,n1) || !jail20_rule(a,2,0,n2) ||
       !jail20_node(n0,35,0,0,8) || !jail20_node(n0b,6,0,0,8) ||
       !jail20_node(n1,59,0,0,8) || !jail20_node(n2,19,0,0,8) ||
       !jail20_node(n0b,5,a.table+12u,2,28) ||
       !jail20_node(n1,58,a.table+24u,6,28) ||
       !jail20_node(n2,18,a.table,3,28) ||
       !jail20_field(a.mind,12,mem) || !jail20_field(mem,0,ref) ||
       !jail20_field(ref,0,decl) || !jail20_field(decl,4,infos) ||
       !jail20_field(decl,8,bytes) || decl>0xffffffffu-12u ||
       !read_u8(std::uintptr_t(decl)+12,count) ||
       !jail20_field(infos,0u,offset) || !jail20_field(infos,4u,kind) ||
       !r2fix::pontoon_dsg_layout(bytes,count,offset,kind))return false;
    r2fix::PontoonIdleRule idle{};
    r2fix::PontoonActivationRule activation{};
    r2fix::PontoonMotionRule motion{};
    r2fix::PontoonResetRule reset{};
    if(!read_shell_rule(n0,idle) || !read_shell_rule(n0b,activation) ||
       !read_shell_rule(n1,motion) || !read_shell_rule(n2,reset) ||
       !r2fix::authenticate_pontoon_rules(idle,activation,motion,reset) ||
       !jail20_field(a.standard,0,family) || !jail20_field(a.standard,4,model_id) ||
       !jail20_field(a.standard,8,personal))return false;
    out={a,family,model_id,personal,n1,n2,n0,{},n0b,0u};return true;
}
using RemainingContactInventories=std::array<PlankTraceInventory,r2fix::remaining_contact_kinds>;
// Bounded signature check of all native normal rules and declaration.
// Shared by the optional read-only diagnostic and contact motor policies.
bool authenticate_remaining_contact_actor(const Jail20TraceActor& a,unsigned kind,PlankTraceActor& out) noexcept {
    if(kind>=r2fix::remaining_contact_models.size())return false;
    const auto& spec=r2fix::remaining_contact_models[kind];
    if(a.count!=spec.behaviours || a.table>0xffffffffu-12u*a.count)return false;
    std::array<unsigned,9> counts{};
    for(unsigned i=0;i<a.count;++i) {
        std::uint8_t n=0;
        if(!read_u8(std::uintptr_t(a.table)+12u*i+8u,n))return false;
        counts[i]=n;
    }
    if(!r2fix::remaining_model_shape(spec,a.count,counts))return false;
    std::uint32_t mem=0,ref=0,decl=0,infos=0,bytes=0;
    std::uint8_t count=0;
    if(!jail20_field(a.mind,12,mem) || !jail20_field(mem,0,ref) ||
       !jail20_field(ref,0,decl) || !jail20_field(decl,4,infos) ||
       !jail20_field(decl,8,bytes) || decl>0xffffffffu-12u ||
       !read_u8(std::uintptr_t(decl)+12,count) || count!=spec.dsg_count ||
       bytes!=spec.dsg_bytes)return false;
    std::uint32_t hash=2166136261u;
    for(unsigned i=0;i<count;++i) {
        std::uint32_t offset=0,type=0;
        if(!jail20_field(infos,i*16u,offset) || !jail20_field(infos,i*16u+4u,type))return false;
        hash=r2fix::contact_hash_word(r2fix::contact_hash_word(hash,offset),type);
    }
    if(!r2fix::remaining_dsg_layout(spec,bytes,count,hash))return false;
    unsigned index=0;
    std::array<std::uint32_t,10> rule_addresses{};
    for(unsigned b=0;b<a.count;++b)for(unsigned r=0;r<counts[b];++r) {
        if(index>=spec.rules.size())return false;
        const auto& signature=spec.rules[index++];
        std::array<r2fix::DcPcScriptNode,115> nodes{};
        std::uint32_t n=0;
        const auto size=signature.nodes*sizeof(nodes[0]);
        SIZE_T got=0;
        if(!signature.nodes || signature.nodes>nodes.size() || !jail20_rule(a,b,r,n) ||
           n>0xffffffffu-size ||
           !ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(std::uintptr_t(n)),
                              nodes.data(),size,&got) || got!=size ||
           !r2fix::remaining_rule_matches(signature,nodes.data(),signature.nodes,a.table,a.count))return false;
        rule_addresses[index-1u]=n;
    }
    std::uint32_t family=0,model_id=0,personal=0;
    if(!jail20_field(a.standard,0,family) || !jail20_field(a.standard,4,model_id) ||
       !jail20_field(a.standard,8,personal))return false;
    out={};out.actor=a;out.family=family;out.model_id=model_id;out.personal=personal;
    out.remaining_rules=rule_addresses;
    return true;
}
bool plank_actor_current(const PlankTraceActor& e,Jail20TraceActor& a) noexcept {
    return jail20_actor(e.actor.so,a) && a.standard==e.actor.standard && a.mind==e.actor.mind &&
           a.model==e.actor.model && a.table==e.actor.table && a.count==e.actor.count &&
           (a.count==9u || a.count==4u || a.count==3u || a.count==6u || a.count==7u) &&
           jail20_ids(a,e.family,e.model_id,e.personal);
}
r2fix::PlankContactReport read_plank_contact_report(const Jail20TraceActor& player) noexcept {
    // The owner Fix.sna's common player has the PC dynamics report at
    // dynamics+0x150, with the collision-report bit in end flags at +12.
    // Read the contiguous header and four obstacle records (0xa8 bytes).
    std::uint32_t p=0,dyn_handle=0,dynamics=0,flags=0,report=0;
    if(!jail20_field(player.so,4,p) || !jail20_field(p,8,dyn_handle) ||
       !jail20_field(dyn_handle,0,dynamics) || !jail20_field(dynamics,12,flags) ||
       !r2fix::plank_report_flags(flags) || !jail20_field(dynamics,0x150u,report))return {};
    std::array<std::uint32_t,r2fix::plank_report_word_count> words{};
    SIZE_T got=0;
    if(report<0x10000u || report>0xffffffffu-sizeof(words) ||
       !ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(std::uintptr_t(report)),
                          words.data(),sizeof(words),&got) || got!=sizeof(words))return {};
    return r2fix::decode_plank_contact_report(words);
}
// A collision may name a physical child of the actor. Resolve only the
// bounded native parent chain and recheck the authenticated actor identity.
int plank_contact_index(const PlankTraceInventory& inventory,std::uint32_t so) noexcept {
    for(unsigned depth=0;so>=0x10000u && depth<4u;++depth) {
        for(unsigned i=0;i<inventory.count;++i)if(inventory.actors[i].actor.so==so) {
            Jail20TraceActor a{};
            return plank_actor_current(inventory.actors[i],a)?int(i):-1;
        }
        std::uint32_t parent=0;
        if(!jail20_field(so,28u,parent) || parent==so)return -1;
        so=parent;
    }
    return -1;
}
r2fix::PlankMotorObservation observe_plank_motor(PlankTraceInventory& inventory,
        const Jail20TraceActor& player,std::uint32_t now,const r2fix::PlankContactReport& contact,
        int ground) noexcept {
    const auto reset=[&] {inventory.motor_gate={};return r2fix::PlankMotorObservation{};};
    if(!inventory.complete || ground<0 || !contact.grounded())return reset();
    const auto& e=inventory.actors[unsigned(ground)];
    Jail20TraceActor a{};
    std::uint32_t n1=0,n3=0,n6=0;
    // The current support is an authenticated level actor. Recheck that
    // its original rules are still the ones verified at discovery.
    if(!plank_actor_current(e,a) || a.count!=9u || !jail20_rule(a,1,0,n1) || n1!=e.start_nodes ||
       !jail20_rule(a,3,0,n3) || n3!=e.rupture_nodes ||
       !jail20_rule(a,6,0,n6) || n6!=e.activate_nodes)return reset();
    return inventory.motor_gate.update(true,a.so,e.personal,jail20_behaviour(a),
                                       jail20_behaviour(player),now);
}
r2fix::NetMotorObservation observe_net_motor(const PlankTraceInventory& inventory,
        const Jail20TraceActor& player,const r2fix::PlankContactReport& contact) noexcept {
    if(!inventory.complete || !inventory.count ||
       !contact.valid || (contact.surface&0x80000011u)!=0x10u)return {};
    const int rb=jail20_behaviour(player);
    if(rb!=31)return {};
    const int obstacle=plank_contact_index(inventory,contact.obstacle);
    const int character=contact.character==contact.obstacle?obstacle:
        plank_contact_index(inventory,contact.character);
    if(!r2fix::net_attachment_contact(contact.valid,contact.surface,rb,obstacle,character))return {};
    const auto& e=inventory.actors[unsigned(obstacle)];
    Jail20TraceActor a{};
    std::uint32_t n0=0,n1=0,n2=0,n3=0,n4=0;
    if(!plank_actor_current(e,a) || a.count!=4u ||
       !jail20_rule(a,0,0,n0) || n0!=e.activate_nodes ||
       !jail20_rule(a,1,0,n1) || n1!=e.start_nodes ||
       !jail20_rule(a,2,0,n2) || n2!=e.inactive_nodes ||
       !jail20_rule(a,3,0,n3) || n3!=e.rupture_nodes ||
       !jail20_rule(a,3,1,n4) || n4!=e.aux_nodes)return {};
    return r2fix::select_net_contact(true,true,e.personal,jail20_behaviour(a));
}
r2fix::PontoonMotorObservation observe_pontoon_motor(const PlankTraceInventory& inventory,
        const Jail20TraceActor& player,const r2fix::PlankContactReport& contact,int ground) noexcept {
    if(!inventory.complete || ground<0 || !contact.grounded())return {};
    const int obstacle=plank_contact_index(inventory,contact.obstacle);
    const int character=contact.character==contact.obstacle?obstacle:
        plank_contact_index(inventory,contact.character);
    if(!r2fix::pontoon_support_contact(contact.grounded(),contact.surface,
                                     jail20_behaviour(player),ground,obstacle,character))return {};
    const auto& e=inventory.actors[unsigned(ground)];
    Jail20TraceActor a{};
    std::uint32_t n0=0,n0b=0,n1=0,n2=0;
    if(!plank_actor_current(e,a) || a.count!=3u ||
       !jail20_rule(a,0,0,n0) || n0!=e.activate_nodes ||
       !jail20_rule(a,0,1,n0b) || n0b!=e.inactive_nodes ||
       !jail20_rule(a,1,0,n1) || n1!=e.start_nodes ||
       !jail20_rule(a,2,0,n2) || n2!=e.rupture_nodes)return {};
    return r2fix::select_pontoon_contact(true,true,e.personal,jail20_behaviour(a));
}
bool remaining_actor_rules_current(const PlankTraceActor& e,const Jail20TraceActor& a,
                                   unsigned kind) noexcept {
    if(kind>=r2fix::remaining_contact_models.size() ||
       a.count!=r2fix::remaining_contact_models[kind].behaviours)return false;
    const auto& spec=r2fix::remaining_contact_models[kind];
    unsigned index=0;
    for(unsigned b=0;b<a.count;++b) {
        std::uint8_t count=0;
        if(!read_u8(std::uintptr_t(a.table)+12u*b+8u,count) || count!=spec.counts[b])return false;
        for(unsigned r=0;r<count;++r) {
            std::uint32_t n=0;
            if(index>=e.remaining_rules.size() || !jail20_rule(a,b,r,n) ||
               !n || n!=e.remaining_rules[index++])return false;
        }
    }
    return true;
}
r2fix::ClimbingWallMotorObservation observe_climbing_wall_motor(const PlankTraceInventory& inventory,
        const Jail20TraceActor& player,const r2fix::PlankContactReport& contact) noexcept {
    if(!inventory.complete || !inventory.count ||
       !contact.valid || (contact.surface&0x80010015u)!=0x00010004u)return {};
    const int rb=jail20_behaviour(player);
    if(rb!=27)return {};
    const int obstacle=plank_contact_index(inventory,contact.obstacle);
    const int wall=contact.wall==contact.obstacle?obstacle:plank_contact_index(inventory,contact.wall);
    const int character=contact.character==contact.obstacle?obstacle:
        (contact.character==contact.wall?wall:plank_contact_index(inventory,contact.character));
    if(!r2fix::climbing_wall_attachment_contact(contact.valid,contact.surface,rb,obstacle,wall,character))return {};
    const auto& e=inventory.actors[unsigned(obstacle)];
    Jail20TraceActor a{};
    if(!plank_actor_current(e,a) || a.count!=6u || jail20_behaviour(a)!=5)return {};
    if(!remaining_actor_rules_current(e,a,0u))return {};
    return r2fix::select_climbing_wall_contact(true,true,e.personal,5);
}
r2fix::RemainingSupportMotorObservation observe_remaining_support_motor(
        const RemainingContactInventories& inventories,const Jail20TraceActor& player,
        const r2fix::PlankContactReport& contact) noexcept {
    if(!contact.grounded() || (contact.surface&0x80010011u)!=0x00010001u)return {};
    const int rb=jail20_behaviour(player);
    if(rb!=1 && rb!=2 && rb!=36)return {};
    for(unsigned kind=1;kind<inventories.size();++kind) {
        const auto& inv=inventories[kind];
        if(!inv.complete || !inv.count)continue;
        const int ground=plank_contact_index(inv,contact.ground);
        if(ground<0)continue;
        const int obstacle=contact.obstacle==contact.ground?ground:plank_contact_index(inv,contact.obstacle);
        const int character=contact.character==contact.ground?ground:
            (contact.character==contact.obstacle?obstacle:plank_contact_index(inv,contact.character));
        const auto model=static_cast<r2fix::RemainingSupportModel>(kind);
        if(!r2fix::remaining_support_contact(model,contact.grounded(),contact.surface,rb,ground,obstacle,character))continue;
        const auto& e=inv.actors[unsigned(ground)];
        Jail20TraceActor a{};
        if(!plank_actor_current(e,a))continue;
        const int behaviour=jail20_behaviour(a);
        if(!r2fix::remaining_support_active(model,behaviour) || !remaining_actor_rules_current(e,a,kind))continue;
        return r2fix::select_remaining_support(model,true,true,e.personal,behaviour);
    }
    return {};
}
enum class ContactTraceKind : unsigned { plank,net,pontoon,climbing_wall,bastion,bridge };
void observe_plank_contacts(PlankTraceInventory& inventory,const Jail20TraceActor& player,
                           std::uint32_t now,std::uint32_t scene,
                           const r2fix::PlankContactReport& contact,int ground,ContactTraceKind kind=ContactTraceKind::plank) noexcept {
    static unsigned state_reports[6]{},collision_reports[6]{};
    auto& reports=state_reports[unsigned(kind)];
    auto& contact_reports=collision_reports[unsigned(kind)];
    const char* const tags[]={"PLANK","NET","PONTOON","CLIMBING-WALL","BASTION","BRIDGE"};
    const char* tag=tags[unsigned(kind)];
    const bool remaining=unsigned(kind)>=unsigned(ContactTraceKind::climbing_wall);
    if(!inventory.complete || !inventory.count || (reports>=900u && contact_reports>=350u))return;
    const int obstacle=contact.valid?plank_contact_index(inventory,contact.obstacle):-1;
    const int wall=contact.valid && (contact.surface&4u)?plank_contact_index(inventory,contact.wall):-1;
    const int character=contact.valid?plank_contact_index(inventory,contact.character):-1;
    const auto personal=[&](int i) {return i>=0?int(inventory.actors[unsigned(i)].personal):-1;};
    const int rb=jail20_behaviour(player);
    // Standing is not the only possible contact: log changed collision
    // bits and Rayman behaviour on a matching wall/character/obstacle.
    const bool related=ground>=0 || obstacle>=0 || wall>=0 || character>=0;
    const bool related_change=remaining && related &&
        (contact.surface!=inventory.previous_surface || rb!=inventory.previous_ray_b);
    if(contact_reports<350u && (!inventory.contact_seen || contact.valid!=inventory.previous_report ||
       contact.grounded()!=inventory.previous_grounded || ground!=inventory.previous_ground ||
       obstacle!=inventory.previous_obstacle || wall!=inventory.previous_wall ||
       character!=inventory.previous_character || related_change)) {
        std::uint32_t ground_type=0;
        if(contact.grounded())jail20_field(contact.ground,0,ground_type);
        char msg[320]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-%s-CONTACT: t_ms=%u scene=%u ray_b=%d report=%u surface=0x%08X previous_surface=0x%08X grounded=%u ground=%d ground_type=%u obstacle=%d wall=%d character=%d read-only=1",
            tag,unsigned(now),unsigned(scene),rb,unsigned(contact.valid),unsigned(contact.surface),
            unsigned(contact.previous_surface),unsigned(contact.grounded()),personal(ground),
            unsigned(ground_type),personal(obstacle),personal(wall),personal(character));
        ++contact_reports;log_line(msg);
        if(contact_reports==350u) {
            std::snprintf(msg,sizeof(msg),"RUNTIME-%s-CONTACT: end=report-budget",tag);
            log_line(msg);
        }
    }
    inventory.contact_seen=true;inventory.previous_report=contact.valid;
    inventory.previous_grounded=contact.grounded();inventory.previous_ground=ground;
    inventory.previous_obstacle=obstacle;inventory.previous_wall=wall;inventory.previous_character=character;
    inventory.previous_surface=contact.surface;inventory.previous_ray_b=rb;
    float raypos[3]{};
    const bool rp=read_superobject_position(player.so,raypos);
    for(unsigned i=0;i<inventory.count && reports<900u;++i) {
        auto& e=inventory.actors[i];
        // Two native reads per quiet actor, with full identity check on
        // every logged edge. No position or rule reads on distant idle actors.
        const int behaviour=jail20_behaviour(e.actor);
        const auto old=e.gate.previous();
        const r2fix::PlankTraceSample next{behaviour,int(i)==ground};
        if(!e.gate.update(next))continue;
        Jail20TraceActor a{};
        if(!plank_actor_current(e,a)){e.gate={};continue;}
        float pos[3]{};
        const bool pp=rp && read_superobject_position(a.so,pos);
        float dx=0.f,dy=0.f,dz=0.f;
        if(pp){dx=raypos[0]-pos[0];dy=raypos[1]-pos[1];dz=raypos[2]-pos[2];}
        char msg[420]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-%s-EDGE: t_ms=%u scene=%u personal=%u previous=%d behaviour=%d ray_b=%d report=%u surface=0x%08X ground=%d obstacle=%d wall=%d character=%d standing=%u previous_standing=%u pos_valid=%u xy_dist=%.3f rel_z=%.3f read-only=1",
            tag,unsigned(now),unsigned(scene),unsigned(e.personal),old.behaviour,behaviour,rb,
            unsigned(contact.valid),unsigned(contact.surface),personal(ground),personal(obstacle),
            personal(wall),personal(character),unsigned(next.ground_contact),unsigned(old.ground_contact),
            unsigned(pp),double(std::sqrt(dx*dx+dy*dy)),double(dz));
        ++reports;log_line(msg);
        if(kind==ContactTraceKind::pontoon || remaining) {
            std::uint32_t flags=0;
            const bool flags_ok=jail20_field(a.standard,0x24u,flags);
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-%s-FLAGS: t_ms=%u scene=%u personal=%u behaviour=%d standing=%u valid=%u custom=0x%08X read-only=1",
                tag,unsigned(now),unsigned(scene),unsigned(e.personal),behaviour,unsigned(next.ground_contact),
                unsigned(flags_ok),unsigned(flags));
            log_line(msg);
        }
        if(reports==900u) {
            std::snprintf(msg,sizeof(msg),"RUNTIME-%s-EDGE: end=report-budget",tag);
            log_line(msg);
        }
    }
}
bool find_native_rumble_actors(const r2fix::TrampolineWorldKey& key,const Jail20TraceActor& player,
    TrampolineActors& out,unsigned& count,BoundaryDeathActors& boundaries,unsigned& boundary_count,
    unsigned& visited,PlankTraceInventory* planks=nullptr,PlankTraceInventory* nets=nullptr,
    PlankTraceInventory* pontoons=nullptr,RemainingContactInventories* remaining=nullptr,
    unsigned remaining_kinds=r2fix::remaining_contact_kinds) noexcept {
    out={};boundaries={};count=boundary_count=visited=0;
    if(planks)*planks={};
    if(nets)*nets={};
    if(pontoons)*pontoons={};
    if(remaining)*remaining={};
    if(!key.valid())return false;
    for(const auto root:{key.dynamic,key.inactive}) {
        std::uint32_t child=0,prev=0;
        if(!jail20_field(root,8,child))return false;
        unsigned n=0;
        for(;child && n<4096u;++n) {
            // One bounded contiguous read rather than four process-memory
            // calls per sibling. Require complete, consistent hierarchies.
            std::uint32_t so[8]{};
            SIZE_T got=0;
            if(child<0x10000u || child>0xffffffffu-sizeof(so) ||
               !ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(std::uintptr_t(child)),
                                  so,sizeof(so),&got) || got!=sizeof(so) ||
               so[6]!=prev || so[7]!=root || so[5]==child)return false;
            ++visited;
            if(so[0]==2u) {
                Jail20TraceActor a{};
                TrampolineTraceActor candidate{};
                if(!jail20_actor(child,a)) {prev=child;child=so[5];continue;}
                if(planks && planks->complete) {
                    PlankTraceActor plank{};
                    if(authenticate_plank_actor(a,plank)) {
                        if(planks->count>=planks->actors.size()) {
                            planks->complete=false;planks->count=0;
                        } else {
                            for(unsigned i=0;i<planks->count;++i)
                                if(planks->actors[i].actor.so==child)planks->complete=false;
                            if(planks->complete)planks->actors[planks->count++]=plank;
                            else planks->count=0;
                        }
                    }
                }
                if(nets && nets->complete) {
                    PlankTraceActor net{};
                    if(authenticate_net_actor(a,net)) {
                        if(nets->count>=nets->actors.size()) {
                            nets->complete=false;nets->count=0;
                        } else {
                            for(unsigned i=0;i<nets->count;++i)
                                if(nets->actors[i].actor.so==child)nets->complete=false;
                            if(nets->complete)nets->actors[nets->count++]=net;
                            else nets->count=0;
                        }
                    }
                }
                if(pontoons && pontoons->complete) {
                    PlankTraceActor pontoon{};
                    if(authenticate_pontoon_actor(a,pontoon)) {
                        if(pontoons->count>=pontoons->actors.size()) {
                            pontoons->complete=false;pontoons->count=0;
                        } else {
                            for(unsigned i=0;i<pontoons->count;++i)
                                if(pontoons->actors[i].actor.so==child)pontoons->complete=false;
                            if(pontoons->complete)pontoons->actors[pontoons->count++]=pontoon;
                            else pontoons->count=0;
                        }
                    }
                }
                if(remaining)for(unsigned k=0;k<remaining->size() && k<remaining_kinds;++k) {
                    auto& inv=(*remaining)[k];
                    PlankTraceActor actor{};
                    if(!inv.complete || !authenticate_remaining_contact_actor(a,k,actor))continue;
                    if(inv.count>=inv.actors.size()) {
                        inv.complete=false;inv.count=0;
                    } else {
                        for(unsigned i=0;i<inv.count;++i)
                            if(inv.actors[i].actor.so==child)inv.complete=false;
                        if(inv.complete)inv.actors[inv.count++]=actor;
                        else inv.count=0;
                    }
                }
                if(authenticate_trampoline_actor(a,candidate)) {
                    if(count>=out.size())return false;
                    for(unsigned i=0;i<count;++i)if(out[i].actor.so==child)return false;
                    out[count++]=candidate;
                } else {
                    BoundaryDeathActor boundary{};
                    if(authenticate_boundary_actor(a,player,boundary)) {
                        if(boundary_count>=boundaries.size())return false;
                        for(unsigned i=0;i<boundary_count;++i)if(boundaries[i].actor.so==child)return false;
                        boundaries[boundary_count++]=boundary;
                    }
                }
            }
            prev=child;child=so[5];
        }
        if(child)return false;
    }
    return visited!=0u; // empty, not-yet-populated roots are not a completed inventory
}
r2fix::TrampolineBounceObservation observe_trampoline_trace(bool foreground,r2fix::PadContext context,
                              std::uint32_t scene,const r2fix::PadSample& sample,bool motor,
                              bool& boundary_death,bool plank_motor,
                              r2fix::PlankMotorObservation& plank_effect,bool net_motor,
                              r2fix::NetMotorObservation& net_effect,bool pontoon_motor,
                              r2fix::PontoonMotorObservation& pontoon_effect,bool wall_motor,
                              r2fix::ClimbingWallMotorObservation& wall_effect,bool support_motor,
                              r2fix::RemainingSupportMotorObservation& support_effect) noexcept {
    boundary_death=false;plank_effect={};net_effect={};pontoon_effect={};wall_effect={};support_effect={};
    static TrampolineActors candidates{};
    static BoundaryDeathActors boundaries{};
    static PlankTraceInventory planks{},nets{},pontoons{};
    static RemainingContactInventories remaining{};
    static std::array<r2fix::TrampolineBounceGate,r2fix::trampoline_max_candidates> gates{};
    static r2fix::TrampolineDiscoveryGate discovery{};
    static unsigned count=0,boundary_count=0,scan_reports=0,reports=0;
    static std::uint32_t last_sample=0,sample_scene=0,sample_device=0,last_web=0,last_plank_trace=0,last_net_trace=0,last_pontoon_trace=0,last_remaining_trace=0;
    static bool sampled=false,web_sampled=false,plank_trace_sampled=false,net_trace_sampled=false,pontoon_trace_sampled=false,remaining_trace_sampled=false;
    const bool trace=trampoline_trace_requested() && g_log;
    const bool plank_trace=plank_trace_requested() && g_log;
    const bool net_trace=net_trace_requested() && g_log;
    const bool pontoon_trace=pontoon_trace_requested() && g_log;
    const bool remaining_trace=remaining_contact_trace_requested() && g_log;
    const bool live=r2fix::trampoline_live_scope(trace || motor || plank_trace || plank_motor || net_trace || net_motor || pontoon_trace || pontoon_motor || remaining_trace || wall_motor || support_motor,
        foreground,context,scene,sample.connected,sample.device_id);
    const auto reset=[&] {candidates={};boundaries={};planks={};nets={};pontoons={};remaining={};gates={};count=boundary_count=0;web_sampled=plank_trace_sampled=net_trace_sampled=pontoon_trace_sampled=remaining_trace_sampled=false;};
    if(!live) {
        if(discovery.bind({}))reset();
        sampled=false;sample_scene=sample_device=0;return {};
    }
    if(!motor && !plank_trace && !plank_motor && !net_trace && !net_motor && !pontoon_trace && !pontoon_motor && !remaining_trace && !wall_motor && !support_motor && reports>=700u)return {};
    const auto now=std::uint32_t(GetTickCount());
    // Fast sampling with candidates; no expensive polling in normal
    // levels whose complete scan found no matching trampolines.
    // When standard rumble has live plank candidates, read the current support
    // each owner poll; never reuse yesterday's or even the prior poll's
    // ground pointer to keep a continuous motor active.
    const auto remaining_matches=[&] {
        for(const auto& inv:remaining)if(inv.complete && inv.count)return true;
        return false;
    };
    if(!(plank_motor && planks.count) && !(net_motor && nets.count) && !(pontoon_motor && pontoons.count) && !(wall_motor && remaining[0].count) && !(support_motor && (remaining[1].count || remaining[2].count)) && sampled && sample_scene==scene && sample_device==sample.device_id &&
       std::uint32_t(now-last_sample)<((plank_trace && planks.count)||(net_trace && nets.count)||(pontoon_trace && pontoons.count)||(remaining_trace && remaining_matches())?16u:count?40u:250u))return {};
    sampled=true;last_sample=now;sample_scene=scene;sample_device=sample.device_id;
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    r2fix::TrampolineWorldKey key{scene,sample.device_id};
    Jail20TraceActor player{};
    if(!base || !read_u32(base+0x100FD0u,key.dynamic) ||
       !read_u32(base+0x100FC4u,key.inactive) ||
       !read_u32(base+kRaymanSuperObjectRva,key.ray) ||
       !jail20_actor(key.ray,player) || player.count!=46u || !jail20_ids(player,0,0,0)) {
        if(discovery.bind({}))reset();
        return {};
    }
    key.model=player.model;
    if(discovery.bind(key))reset();
    if(!key.valid())return {};
    if(discovery.due(now)) {
        unsigned visited=0;
        const auto started=GetTickCount();
        const bool ok=find_native_rumble_actors(key,player,candidates,count,boundaries,boundary_count,visited,
                                               (plank_trace || plank_motor)?&planks:nullptr,(net_trace || net_motor)?&nets:nullptr,
                                               (pontoon_trace || pontoon_motor)?&pontoons:nullptr,(remaining_trace || wall_motor || support_motor)?&remaining:nullptr,(remaining_trace || support_motor)?r2fix::remaining_contact_kinds:1u);
        discovery.attempted(now,ok);
        gates={};
        if(!ok){reset();}
        if(g_log && scan_reports<120u) {
            ++scan_reports;
            char msg[256]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-TRAMPOLINE-SCAN: t_ms=%u scene=%u complete=%u matched=%u boundaries=%u visited=%u scan_ms=%u generic=1 read-only=1",
                unsigned(now),unsigned(scene),unsigned(ok),count,boundary_count,visited,
                unsigned(GetTickCount()-started));
            log_line(msg);
            if(plank_trace || plank_motor) {
                std::snprintf(msg,sizeof(msg),
                    "RUNTIME-PLANK-SCAN: t_ms=%u scene=%u complete=%u matched=%u visited=%u motor=%u read-only=1",
                    unsigned(now),unsigned(scene),unsigned(ok && planks.complete),planks.count,visited,unsigned(plank_motor));
                log_line(msg);
            }
            if(net_trace || net_motor) {
                std::snprintf(msg,sizeof(msg),
                    "RUNTIME-NET-SCAN: t_ms=%u scene=%u complete=%u matched=%u visited=%u motor=%u read-only=1",
                    unsigned(now),unsigned(scene),unsigned(ok && nets.complete),nets.count,visited,unsigned(net_motor));
                log_line(msg);
            }
            if(pontoon_trace || pontoon_motor) {
                std::snprintf(msg,sizeof(msg),
                    "RUNTIME-PONTOON-SCAN: t_ms=%u scene=%u complete=%u matched=%u visited=%u motor=%u read-only=1",
                    unsigned(now),unsigned(scene),unsigned(ok && pontoons.complete),pontoons.count,visited,unsigned(pontoon_motor));
                log_line(msg);
            }
            if(remaining_trace || wall_motor || support_motor) {
                std::snprintf(msg,sizeof(msg),
                    "RUNTIME-REMAINING-CONTACT-SCAN: t_ms=%u scene=%u complete=%u climbing_wall=%u bastion=%u bridge=%u visited=%u read-only=1 full_trace=%u wall_motor=%u support_motor=%u",
                    unsigned(now),unsigned(scene),unsigned(ok && remaining[0].complete &&
                        remaining[1].complete && remaining[2].complete),
                    remaining[0].count,remaining[1].count,remaining[2].count,visited,unsigned(remaining_trace),unsigned(wall_motor),unsigned(support_motor));
                log_line(msg);
            }
        }
    }
    const bool plank_observe=(plank_trace || plank_motor) && planks.complete && planks.count;
    const bool net_live=(net_trace || net_motor) && nets.complete && nets.count;
    const bool net_observe=net_trace && net_live &&
        (!net_trace_sampled || std::uint32_t(now-last_net_trace)>=16u);
    const bool pontoon_live=(pontoon_trace || pontoon_motor) && pontoons.complete && pontoons.count;
    const bool pontoon_observe=pontoon_trace && pontoon_live &&
        (!pontoon_trace_sampled || std::uint32_t(now-last_pontoon_trace)>=16u);
    const bool remaining_observe=remaining_trace && remaining_matches() &&
        (!remaining_trace_sampled || std::uint32_t(now-last_remaining_trace)>=16u);
    const bool wall_live=wall_motor && remaining[0].complete && remaining[0].count;
    const bool support_live=support_motor && ((remaining[1].complete && remaining[1].count) ||
                                              (remaining[2].complete && remaining[2].count));
    const auto contact=(plank_observe || net_observe || (net_live && net_motor) || pontoon_observe || (pontoon_motor && pontoon_live) || remaining_observe || wall_live || support_live)?read_plank_contact_report(player):r2fix::PlankContactReport{};
    if(plank_observe) {
        const int ground=contact.grounded()?plank_contact_index(planks,contact.ground):-1;
        if(plank_motor)plank_effect=observe_plank_motor(planks,player,now,contact,ground);
        if(plank_trace && (!plank_trace_sampled || std::uint32_t(now-last_plank_trace)>=16u)) {
            plank_trace_sampled=true;last_plank_trace=now;
            observe_plank_contacts(planks,player,now,scene,contact,ground);
        }
    }
    if(net_motor && net_live)net_effect=observe_net_motor(nets,player,contact);
    if(net_observe) {
        net_trace_sampled=true;last_net_trace=now;
        const int ground=contact.grounded()?plank_contact_index(nets,contact.ground):-1;
        observe_plank_contacts(nets,player,now,scene,contact,ground,ContactTraceKind::net);
    }
    if(pontoon_live) {
        const int ground=contact.grounded()?plank_contact_index(pontoons,contact.ground):-1;
        if(pontoon_motor)pontoon_effect=observe_pontoon_motor(pontoons,player,contact,ground);
        if(pontoon_observe) {
            pontoon_trace_sampled=true;last_pontoon_trace=now;
            observe_plank_contacts(pontoons,player,now,scene,contact,ground,ContactTraceKind::pontoon);
        }
    }
    if(wall_live)wall_effect=observe_climbing_wall_motor(remaining[0],player,contact);
    if(support_live)support_effect=observe_remaining_support_motor(remaining,player,contact);
    if(remaining_observe) {
        remaining_trace_sampled=true;last_remaining_trace=now;
        for(unsigned k=0;k<remaining.size();++k) {
            auto& inv=remaining[k];
            if(!inv.complete || !inv.count)continue;
            const int ground=contact.grounded()?plank_contact_index(inv,contact.ground):-1;
            observe_plank_contacts(inv,player,now,scene,contact,ground,
                static_cast<ContactTraceKind>(unsigned(ContactTraceKind::climbing_wall)+k));
        }
    }
    if(motor && boundary_count)boundary_death=read_boundary_death(boundaries,boundary_count,player);
    if(!count)return {};
    if(web_sampled && std::uint32_t(now-last_web)<40u)return {};
    web_sampled=true;last_web=now;
    float raypos[3]{};
    const int rb=jail20_behaviour(player);
    if(rb<0 || !read_superobject_position(key.ray,raypos)){gates={};return {};}
    // Track each authenticated nearby web; keep the trace limited to
    // the nearest and emit at most one candidate per observation.
    int nearest=-1;
    float distance=1600.1f,relative_z=0,webvec[3]{};
    bool vector_valid=false;
    unsigned personal=0;
    r2fix::TrampolineBounceObservation bounce{};
    float bounce_distance=1600.1f;
    for(unsigned i=0;i<count;++i) {
        const auto& e=candidates[i];
        Jail20TraceActor a{};
        float pos[3]{};
        if(!jail20_actor(e.actor.so,a) || a.standard!=e.actor.standard ||
           a.model!=e.actor.model || a.mind!=e.actor.mind || a.table!=e.actor.table ||
           a.count!=1u || !jail20_ids(a,e.family,e.model_id,e.personal) ||
           !read_superobject_position(a.so,pos)) {
            reset();discovery.stale(now);return {};
        }
        const float dx=raypos[0]-pos[0],dy=raypos[1]-pos[1],dz=raypos[2]-pos[2];
        const float d=dx*dx+dy*dy;
        if(!r2fix::trampoline_trace_near(d,dz)){gates[i].update({});continue;}
        std::uint32_t nodes=0;
        if(!jail20_rule(a,0,0,nodes) || nodes!=e.nodes) {
            reset();discovery.stale(now);return {};
        }
        float v[3]{};
        const bool valid=read_trampoline_trace_vector(a,v);
        if(motor && gates[i].update({valid,now,rb,raypos[2],{v[0],v[1],v[2]}}) &&
           d<bounce_distance) {bounce={true,e.personal};bounce_distance=d;}
        if(d>=distance)continue;
        distance=d;relative_z=dz;nearest=int(i);personal=e.personal;
        vector_valid=valid;
        for(unsigned j=0;j<3u;++j)webvec[j]=valid?v[j]:0.f;
    }
    if(nearest<0 || !trace || reports>=700u)return bounce;
    ++reports;
    char msg[330]{};
    std::snprintf(msg,sizeof(msg),
        "RUNTIME-TRAMPOLINE-SAMPLE: t_ms=%u scene=%u device=%u personal=%u ray_b=%d ray_z=%.3f xy_dist=%.3f rel_z=%.3f vector_valid=%u vector=(%.3f,%.3f,%.3f) south=%u read-only=1",
        unsigned(now),unsigned(scene),unsigned(sample.device_id),personal,rb,
        double(raypos[2]),double(std::sqrt(distance)),double(relative_z),unsigned(vector_valid),
        double(webvec[0]),double(webvec[1]),double(webvec[2]),unsigned(sample.south));
    log_line(msg);
    if(reports==700u)log_line("RUNTIME-TRAMPOLINE-SAMPLE: end=sample-budget");
    return bounce;
}

void observe_helicopter_reference(bool foreground,r2fix::PadContext context,
                                  std::uint32_t scene,const r2fix::PadSample& sample,
                                  r2fix::SdlGamepads& pads,bool strong,bool suppress=false,bool electric_enabled=false,bool crush_enabled=false,bool rocket_enabled=false,bool softer_helicopter=false,bool shell_enabled=false,r2fix::DcShellExitImpact* shell_exit=nullptr,bool shell_accel_enabled=false,bool shell_death_enabled=false,bool shell_refresh_enabled=false,unsigned seat_mode=0u,r2fix::PlankMotorObservation plank={},r2fix::NetMotorObservation net={},r2fix::PontoonMotorObservation pontoon={},r2fix::ClimbingWallMotorObservation wall={},r2fix::RemainingSupportMotorObservation support={},bool flying_shell_enabled=false,bool rhop_enabled=false) noexcept {
    const bool seat_enabled=seat_mode!=0u;
    static r2fix::DcHelicopterReference reference{};
    static std::uint32_t last_scene=0,last_ray=0,last_model=0,last_nodes=0,last_electric_nodes=0,last_crush_nodes=0,last_rocket_nodes=0,last_seat_nodes=0;
    static bool matched=false,electric_matched=false,crush_matched=false,rocket_matched=false,seat_matched=false;
    static int previous_effect=-1;
    static unsigned reports=0,electric_reports=0,crush_reports=0,rocket_reports=0,shell_reports=0,seat_reports=0,seat_stop_reports=0,plank_reports=0,plank_stop_reports=0,net_reports=0,net_stop_reports=0,pontoon_reports=0,pontoon_stop_reports=0,wall_reports=0,wall_stop_reports=0;
    static unsigned support_reports[2]{},support_stop_reports[2]{},previous_support_personal=0;
    static unsigned flying_reports=0,flying_stop_reports=0,rhop_reports=0,rhop_stop_reports=0,previous_rhop_personal=0;
    static unsigned previous_plank_personal=0,previous_net_personal=0,previous_pontoon_personal=0,previous_wall_personal=0;
    constexpr int plank_effect_tag=100,net_effect_tag=101,pontoon_effect_tag=102,wall_effect_tag=103,bastion_effect_tag=104,bridge_effect_tag=105,rhop_effect_tag=106; // delivery tag, not a native behaviour
    static r2fix::DcShellExitGate shell_exit_gate{};
    if(shell_exit)*shell_exit={};
    static Jail20TraceActor shell_cached{};
    static std::uint32_t shell_scene=0,shell_device=0;
    static bool shell_matched=false;
    static int shell_ride=-1,shell_destroy=-1;
    std::uint32_t ray=0,nodes=0,electric_nodes=0,crush_nodes=0,rocket_nodes=0,seat_nodes=0;
    Jail20TraceActor actor{};
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    const bool actor_live=foreground && context==r2fix::PadContext::gameplay &&
        scene && sample.connected && sample.device_id &&
        base && read_u32(base+kRaymanSuperObjectRva,ray) && jail20_actor(ray,actor);
    const bool live=actor_live && actor.count==46 && jail20_ids(actor,0,0,0) &&
        jail20_rule(actor,4,0,nodes) && nodes && nodes<=0xffffffffu-254u*8u;
    const bool flight_scene=flying_shell_enabled && r2fix::flight_trace_map(scene);
    const bool ground_shell_scene=scene==r2fix::pad_playable_scene_id("rodeo_10") ||
         scene==r2fix::pad_playable_scene_id("rodeo_40") ||
         scene==r2fix::pad_playable_scene_id("rodeo_60");
    const bool shell_live=actor_live && shell_enabled && actor.count==21u &&
        (ground_shell_scene || flight_scene);
    if(!shell_live) {
        shell_cached={};shell_scene=shell_device=0;shell_matched=false;
        shell_ride=shell_destroy=-1;
    } else if(shell_scene!=scene || shell_device!=sample.device_id ||
              shell_cached.so!=actor.so || shell_cached.model!=actor.model ||
              shell_cached.mind!=actor.mind || shell_cached.table!=actor.table) {
        shell_cached=actor;shell_scene=scene;shell_device=sample.device_id;
        shell_matched=flight_scene?authenticate_flight_shell(actor):
            (authenticate_shell_model(actor,shell_ride,shell_destroy) &&
             shell_ride==5 && shell_destroy==11);
    }
    const bool electric_live=live && electric_enabled &&
        jail20_rule(actor,39,0,electric_nodes) && electric_nodes &&
        electric_nodes<=0xffffffffu-112u*8u;
    const bool crush_live=live && crush_enabled &&
        jail20_rule(actor,17,0,crush_nodes) && crush_nodes &&
        crush_nodes<=0xffffffffu-30u*8u;
    const bool rocket_live=live && rocket_enabled &&
        jail20_rule(actor,19,0,rocket_nodes) && rocket_nodes &&
        rocket_nodes<=0xffffffffu-87u*8u;
    const bool seat_live=live && seat_enabled &&
        jail20_rule(actor,25,0,seat_nodes) && seat_nodes &&
        seat_nodes<=0xffffffffu-50u*8u;
    if(!live) {
        last_scene=last_ray=last_model=last_nodes=last_electric_nodes=last_crush_nodes=last_rocket_nodes=last_seat_nodes=0;
        matched=electric_matched=crush_matched=rocket_matched=seat_matched=false;
    } else if(scene!=last_scene || ray!=last_ray || actor.model!=last_model || nodes!=last_nodes ||
              electric_nodes!=last_electric_nodes || crush_nodes!=last_crush_nodes || rocket_nodes!=last_rocket_nodes || seat_nodes!=last_seat_nodes) {
        last_scene=scene;last_ray=ray;last_model=actor.model;last_nodes=nodes;
        last_electric_nodes=electric_nodes;last_crush_nodes=crush_nodes;last_rocket_nodes=rocket_nodes;last_seat_nodes=seat_nodes;
        seat_matched=false;
        if(seat_live) {
            r2fix::DcSeatOriginal seat{};
            SIZE_T got_seat=0;
            seat_matched=ReadProcessMemory(GetCurrentProcess(),
                reinterpret_cast<const void*>(std::uintptr_t(seat_nodes)),seat.data(),sizeof(seat),&got_seat) &&
                got_seat==sizeof(seat) && r2fix::authenticate_dc_seat(seat);
        }
        if(seat_enabled && g_log && seat_reports<120u) {
            ++seat_reports;
            char msg[200]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-SEAT-REFERENCE: matched=%u scene=%u device=%u nodes=%u mode=%u diagnostic-only=%u",
                unsigned(seat_matched),unsigned(scene),unsigned(sample.device_id),seat_live?50u:0u,
                seat_mode,unsigned(seat_mode==24u));
            log_line(msg);
        }
        rocket_matched=false;
        if(rocket_live) {
            r2fix::DcRocketOriginal rocket{};
            SIZE_T got_rocket=0;
            rocket_matched=ReadProcessMemory(GetCurrentProcess(),
                reinterpret_cast<const void*>(std::uintptr_t(rocket_nodes)),rocket.data(),sizeof(rocket),&got_rocket) &&
                got_rocket==sizeof(rocket) && r2fix::authenticate_dc_rocket(rocket);
        }
        if(rocket_enabled && g_log && rocket_reports<120u) {
            ++rocket_reports;
            char msg[200]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-ROCKET-REFERENCE: matched=%u scene=%u device=%u nodes=%u mode=15 diagnostic-only=1",
                unsigned(rocket_matched),unsigned(scene),unsigned(sample.device_id),rocket_live?87u:0u);
            log_line(msg);
        }
        crush_matched=false;
        if(crush_live) {
            r2fix::DcCrushOriginal crush{};
            SIZE_T got_crush=0;
            crush_matched=ReadProcessMemory(GetCurrentProcess(),
                reinterpret_cast<const void*>(std::uintptr_t(crush_nodes)),crush.data(),sizeof(crush),&got_crush) &&
                got_crush==sizeof(crush) && r2fix::authenticate_dc_crush(crush);
        }
        if(crush_enabled && g_log && crush_reports<120u) {
            ++crush_reports;
            char msg[200]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-CRUSH-REFERENCE: matched=%u scene=%u device=%u nodes=%u mode=14 diagnostic-only=1",
                unsigned(crush_matched),unsigned(scene),unsigned(sample.device_id),crush_live?30u:0u);
            log_line(msg);
        }
        electric_matched=false;
        if(electric_live) {
            r2fix::DcElectricOriginal electric{};
            SIZE_T got_electric=0;
            electric_matched=ReadProcessMemory(GetCurrentProcess(),
                reinterpret_cast<const void*>(std::uintptr_t(electric_nodes)),electric.data(),sizeof(electric),&got_electric) &&
                got_electric==sizeof(electric) && r2fix::authenticate_dc_electric(electric);
        }
        if(electric_enabled && g_log && electric_reports<120u) {
            ++electric_reports;
            char msg[200]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-ELECTRIC-REFERENCE: matched=%u scene=%u device=%u nodes=%u mode=13 diagnostic-only=1",
                unsigned(electric_matched),unsigned(scene),unsigned(sample.device_id),electric_live?112u:0u);
            log_line(msg);
        }
        r2fix::DcHelicopterOriginal source{};
        SIZE_T got=0;
        matched=ReadProcessMemory(GetCurrentProcess(),
            reinterpret_cast<const void*>(std::uintptr_t(nodes)),source.data(),sizeof(source),&got) &&
            got==sizeof(source) && r2fix::authenticate_dc_helicopter(source);
        if(g_log && reports<240u) {
            ++reports;
            char msg[180]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-HELICO-REFERENCE: matched=%u scene=%u device=%u mode=%u diagnostic-only=1",
                unsigned(matched),unsigned(scene),unsigned(sample.device_id),strong?11u:10u);
            log_line(msg);
        }
    }
    const int behaviour=(live || shell_live)?jail20_behaviour(actor):-1;
    if(seat_mode==24u && g_log) {
        // Bounded mode-24 state evidence even when authentication or
        // delivery fails. Distinguish the seated Rayman from a possible
        // active-actor slot switch, without widening the motor route.
        static int previous_seat_behaviour=-1;
        static std::uint32_t previous_seat_scene=0,previous_seat_actor=0;
        static bool previous_seat_match=false;
        static unsigned seat_edges=0;
        const bool seat_scene=scene==r2fix::pad_playable_scene_id("seat_10") ||
                              scene==r2fix::pad_playable_scene_id("seat_11");
        if(seat_scene && seat_edges<120u) {
            const int observed=actor_live?jail20_behaviour(actor):-1;
            const bool verified=seat_live && seat_matched;
            if(scene!=previous_seat_scene || ray!=previous_seat_actor ||
               observed!=previous_seat_behaviour || verified!=previous_seat_match) {
                std::uint32_t family=0,model=0,personal=0;
                const bool ids=actor_live && jail20_field(actor.standard,0,family) &&
                    jail20_field(actor.standard,4,model) && jail20_field(actor.standard,8,personal);
                char line[270]{};
                std::snprintf(line,sizeof(line),
                    "RUNTIME-SDL3-RUMBLE-SEAT-EDGE: t_ms=%u scene=%u device=%u previous=%d behaviour=%d matched=%u ids=%u family=%u model=%u personal=%u behaviours=%u",
                    unsigned(GetTickCount()),unsigned(scene),unsigned(sample.device_id),previous_seat_behaviour,
                    observed,unsigned(verified),unsigned(ids),unsigned(family),unsigned(model),unsigned(personal),
                    actor_live?unsigned(actor.count):0u);
                log_line(line);++seat_edges;
            }
            previous_seat_scene=scene;previous_seat_actor=ray;
            previous_seat_behaviour=observed;previous_seat_match=verified;
        } else {
            previous_seat_scene=previous_seat_actor=0;
            previous_seat_behaviour=-1;previous_seat_match=false;
        }
    }
    if(shell_exit) {
        std::uint8_t hp=0,max_hp=0;
        const bool valid=actor_live && (live || (shell_live && shell_matched)) &&
            actor.standard<=0xffffffffu-0x22u &&
            read_u8(std::uintptr_t(actor.standard)+0x21u,hp) &&
            read_u8(std::uintptr_t(actor.standard)+0x22u,max_hp);
        *shell_exit=shell_exit_gate.update(valid,scene,sample.device_id,ray,
            shell_live && shell_matched,live,behaviour,int(hp),int(max_hp),std::uint32_t(GetTickCount()),shell_death_enabled,flight_scene);
        suppress=suppress || shell_exit->requested();
    }
    const bool shell_accelerating=shell_accel_enabled && shell_live && shell_matched && behaviour==5 && sample.east;
    auto selection=shell_live?(flight_scene?
        r2fix::select_dc_flying_shell(behaviour,shell_matched,suppress):
        r2fix::select_dc_shell_reference(behaviour,shell_matched,suppress,shell_accelerating)):
        r2fix::select_dc_reference(behaviour,live && matched,
        electric_live && electric_matched,strong,suppress,crush_live && crush_matched,rocket_live && rocket_matched,softer_helicopter,seat_live && seat_matched);
    // The boss shake is perceptually stronger than any weak continuous
    // player/vehicle feedback, but never overrides finite damage/death.
    std::uint8_t rhop_hp=0;
    const bool rhop_player_alive=rhop_enabled && scene==r2fix::pad_playable_scene_id("rhop_10") &&
        (live || (shell_live && shell_matched)) &&
        actor.standard<=0xffffffffu-0x21u &&
        read_u8(std::uintptr_t(actor.standard)+0x21u,rhop_hp) && rhop_hp>0u;
    const auto rhop=observe_rhop_shake(r2fix::rhop_motor_scope(rhop_enabled,foreground,context,
        scene,sample.connected,sample.device_id,rhop_player_alive),base,sample.device_id);
    const auto rhop_output=r2fix::select_dc_rhop_shake(rhop.reflex,rhop.verified,suppress);
    const bool is_rhop=rhop_output.valid;
    if(is_rhop)selection={rhop_effect_tag,rhop_output};
    // The shared continuous route owns the motors. Non-player plank
    // contact is a fallback behind authenticated vehicle/player effects.
    const bool is_plank=live && plank.continuous && !suppress && !selection.output.valid;
    if(is_plank)selection={plank_effect_tag,r2fix::plank_contact_output};
    const bool is_net=live && net.continuous && !suppress && !selection.output.valid;
    if(is_net)selection={net_effect_tag,r2fix::net_contact_output};
    const bool is_pontoon=live && pontoon.continuous && !suppress && !selection.output.valid;
    if(is_pontoon)selection={pontoon_effect_tag,r2fix::pontoon_contact_output};
    const bool is_wall=live && wall.continuous && !suppress && !selection.output.valid;
    if(is_wall)selection={wall_effect_tag,r2fix::climbing_wall_contact_output};
    const bool is_support=live && support.continuous && !suppress && !selection.output.valid &&
        (support.model==r2fix::RemainingSupportModel::bastion || support.model==r2fix::RemainingSupportModel::bridge);
    if(is_support)selection={support.model==r2fix::RemainingSupportModel::bastion?bastion_effect_tag:bridge_effect_tag,
                             r2fix::remaining_support_output};
    const auto output=selection.output;
    const auto now=std::uint32_t(GetTickCount());
    const bool verified=(shell_live && shell_matched) || (live && (matched || (electric_live && electric_matched) || (crush_live && crush_matched) || (rocket_live && rocket_matched) || (seat_live && seat_matched)));
    const auto action=(is_rhop || is_plank || is_net || is_pontoon || is_wall || is_support)?reference.update_active(true,scene,sample.device_id,true,output,now):
        reference.update(verified,scene,sample.device_id,behaviour,output,now,selection.behaviour);
    const bool was_rhop=previous_effect==rhop_effect_tag;
    const bool was_plank=previous_effect==plank_effect_tag;
    const bool was_net=previous_effect==net_effect_tag;
    const bool was_pontoon=previous_effect==pontoon_effect_tag;
    const bool was_wall=previous_effect==wall_effect_tag;
    const bool was_support=previous_effect==bastion_effect_tag || previous_effect==bridge_effect_tag;
    const unsigned last_support_kind=previous_effect==bridge_effect_tag?1u:0u;
    const bool was_electric=previous_effect==39;
    const bool is_electric=selection.behaviour==39;
    const bool was_crush=previous_effect==17;
    const bool is_crush=selection.behaviour==17;
    const bool was_rocket=previous_effect==19;
    const bool is_rocket=selection.behaviour==19;
    const bool was_seat=previous_effect==25;
    const bool is_seat=selection.behaviour==25;
    const bool was_shell=previous_effect==5;
    const bool is_shell=selection.behaviour==5;
    const bool was_flying=previous_effect==12;
    const bool is_flying=selection.behaviour==12;
    const unsigned mode=seat_enabled?seat_mode:shell_refresh_enabled?22u:shell_death_enabled?21u:shell_accel_enabled?20u:shell_exit?19u:shell_enabled?18u:softer_helicopter?17u:rocket_enabled?15u:crush_enabled?14u:electric_enabled?13u:strong?11u:10u;
    previous_effect=selection.behaviour;
    const unsigned last_rhop_personal=previous_rhop_personal;
    previous_rhop_personal=is_rhop?rhop.personal:0u;
    const unsigned last_plank_personal=previous_plank_personal;
    previous_plank_personal=is_plank?plank.personal:0u;
    const unsigned last_net_personal=previous_net_personal;
    previous_net_personal=is_net?net.personal:0u;
    const unsigned last_pontoon_personal=previous_pontoon_personal;
    previous_pontoon_personal=is_pontoon?pontoon.personal:0u;
    const unsigned last_wall_personal=previous_wall_personal;
    previous_wall_personal=is_wall?wall.personal:0u;
    const unsigned last_support_personal=previous_support_personal;
    previous_support_personal=is_support?support.personal:0u;
    if(action.stop) {
        pads.cancel_rumble();
        if(was_rhop && g_log && rhop_stop_reports<120u) {
            ++rhop_stop_reports;
            char msg[240]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-RHOP-REFERENCE: action=stop t_ms=%u scene=%u device=%u personal=%u reflex=%d",
                unsigned(now),unsigned(scene),unsigned(sample.device_id),last_rhop_personal,rhop.reflex);
            log_line(msg);
        }
        if(was_plank && g_log && plank_stop_reports<120u) {
            ++plank_stop_reports;
            char msg[210]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-PLANK-REFERENCE: action=stop t_ms=%u scene=%u device=%u personal=%u",
                unsigned(now),unsigned(scene),unsigned(sample.device_id),last_plank_personal);
            log_line(msg);
        }
        if(was_net && g_log && net_stop_reports<120u) {
            ++net_stop_reports;
            char msg[210]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-NET-REFERENCE: action=stop t_ms=%u scene=%u device=%u personal=%u",
                unsigned(now),unsigned(scene),unsigned(sample.device_id),last_net_personal);
            log_line(msg);
        }
        if(was_pontoon && g_log && pontoon_stop_reports<120u) {
            ++pontoon_stop_reports;
            char msg[210]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-PONTOON-REFERENCE: action=stop t_ms=%u scene=%u device=%u personal=%u",
                unsigned(now),unsigned(scene),unsigned(sample.device_id),last_pontoon_personal);
            log_line(msg);
        }
        if(was_wall && g_log && wall_stop_reports<120u) {
            ++wall_stop_reports;
            char msg[210]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-CLIMBING-WALL-REFERENCE: action=stop t_ms=%u scene=%u device=%u personal=%u",
                unsigned(now),unsigned(scene),unsigned(sample.device_id),last_wall_personal);
            log_line(msg);
        }
        if(was_support && g_log && support_stop_reports[last_support_kind]<120u) {
            ++support_stop_reports[last_support_kind];
            char msg[210]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-%s-REFERENCE: action=stop t_ms=%u scene=%u device=%u personal=%u",
                last_support_kind?"BRIDGE":"BASTION",unsigned(now),unsigned(scene),
                unsigned(sample.device_id),last_support_personal);
            log_line(msg);
        }
        auto& budget=was_flying?flying_stop_reports:was_seat?seat_stop_reports:was_shell?shell_reports:was_rocket?rocket_reports:was_crush?crush_reports:was_electric?electric_reports:reports;
        if(!was_rhop && !was_plank && !was_net && !was_pontoon && !was_wall && !was_support && g_log && budget<((was_flying || was_seat || was_shell || was_electric || was_crush || was_rocket)?120u:240u)) {
            ++budget;
            char msg[220]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-%s-REFERENCE: action=stop t_ms=%u scene=%u device=%u behaviour=%d mode=%u",
                was_flying?"FLYING-SHELL":was_seat?"SEAT":was_shell?"SHELL":was_rocket?"ROCKET":was_crush?"CRUSH":was_electric?"ELECTRIC":"HELICO",unsigned(now),unsigned(scene),unsigned(sample.device_id),
                behaviour,mode);
            log_line(msg);
        }
    }
    if(!action.start)return;
    const bool ok=pads.rumble_dc(output.low,output.high,(shell_refresh_enabled && (is_shell || is_flying)) || is_seat || is_plank || is_net || is_pontoon || is_wall || is_support || is_rhop);
    reference.attempted(output,now,ok);
    if(is_rhop) {
        if(g_log && rhop_reports<240u) {
            ++rhop_reports;
            char msg[300]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-RHOP-REFERENCE: action=start result=%s t_ms=%u scene=%u device=%u personal=%u reflex=%d low=%u high=%u duration_ms=750",
                ok?"accepted":"unavailable",unsigned(now),unsigned(scene),unsigned(sample.device_id),
                rhop.personal,rhop.reflex,unsigned(output.low),unsigned(output.high));
            log_line(msg);
        }
        return;
    }
    if(is_plank) {
        if(g_log && plank_reports<240u) {
            ++plank_reports;
            char msg[270]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-PLANK-REFERENCE: action=start result=%s t_ms=%u scene=%u device=%u personal=%u behaviour=%d low=%u high=%u duration_ms=750",
                ok?"accepted":"unavailable",unsigned(now),unsigned(scene),unsigned(sample.device_id),
                plank.personal,plank.behaviour,unsigned(output.low),unsigned(output.high));
            log_line(msg);
        }
        return;
    }
    if(is_net) {
        if(g_log && net_reports<240u) {
            ++net_reports;
            char msg[280]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-NET-REFERENCE: action=start result=%s t_ms=%u scene=%u device=%u personal=%u behaviour=%d low=%u high=%u duration_ms=750",
                ok?"accepted":"unavailable",unsigned(now),unsigned(scene),unsigned(sample.device_id),
                net.personal,net.behaviour,unsigned(output.low),unsigned(output.high));
            log_line(msg);
        }
        return;
    }
    if(is_pontoon) {
        if(g_log && pontoon_reports<240u) {
            ++pontoon_reports;
            char msg[280]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-PONTOON-REFERENCE: action=start result=%s t_ms=%u scene=%u device=%u personal=%u behaviour=%d low=%u high=%u duration_ms=750",
                ok?"accepted":"unavailable",unsigned(now),unsigned(scene),unsigned(sample.device_id),
                pontoon.personal,pontoon.behaviour,unsigned(output.low),unsigned(output.high));
            log_line(msg);
        }
        return;
    }
    if(is_wall) {
        if(g_log && wall_reports<240u) {
            ++wall_reports;
            char msg[280]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-CLIMBING-WALL-REFERENCE: action=start result=%s t_ms=%u scene=%u device=%u personal=%u behaviour=%d low=%u high=%u duration_ms=750",
                ok?"accepted":"unavailable",unsigned(now),unsigned(scene),unsigned(sample.device_id),
                wall.personal,wall.behaviour,unsigned(output.low),unsigned(output.high));
            log_line(msg);
        }
        return;
    }
    if(is_support) {
        const unsigned k=support.model==r2fix::RemainingSupportModel::bridge?1u:0u;
        if(g_log && support_reports[k]<240u) {
            ++support_reports[k];
            char msg[280]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-%s-REFERENCE: action=start result=%s t_ms=%u scene=%u device=%u personal=%u behaviour=%d low=%u high=%u duration_ms=750",
                k?"BRIDGE":"BASTION",ok?"accepted":"unavailable",unsigned(now),unsigned(scene),
                unsigned(sample.device_id),support.personal,support.behaviour,unsigned(output.low),unsigned(output.high));
            log_line(msg);
        }
        return;
    }
    auto& budget=is_flying?flying_reports:is_seat?seat_reports:is_shell?shell_reports:is_rocket?rocket_reports:is_crush?crush_reports:is_electric?electric_reports:reports;
    if(g_log && budget<((is_flying || is_seat || is_shell || is_electric || is_crush || is_rocket)?120u:240u)) {
        ++budget;
        char msg[280]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-SDL3-RUMBLE-%s-REFERENCE: action=start result=%s t_ms=%u scene=%u device=%u behaviour=%d mode=%u low=%u high=%u duration_ms=750",
            is_flying?"FLYING-SHELL":is_seat?"SEAT":is_shell?"SHELL":is_rocket?"ROCKET":is_crush?"CRUSH":is_electric?"ELECTRIC":"HELICO",ok?"accepted":"unavailable",unsigned(now),unsigned(scene),unsigned(sample.device_id),
            behaviour,mode,unsigned(output.low),unsigned(output.high));
        log_line(msg);
    }
}

// Mode 8: one authenticated private helicopter rule per process, trace only.
// The original type-4 wrapper is forwarded for every non-private node.
// The private buffer is never reused/freed while native references may exist.
// No original asset file, executable code, or SDL motor state is changed.
using DcTraceProc=void* (__cdecl*)(void*,void*,void*);
using DcTraceStatus=void (__cdecl*)(unsigned);
struct DcHelicoTrace {
    r2fix::DcHelicopterCopy copy{};
    std::atomic<DcTraceProc> original{nullptr};
    DcTraceStatus reset_status=nullptr;
    std::atomic<bool> ready{false};
    DWORD owner=0;
    std::uint32_t actor=0,model=0,slot=0,scene=0;
    bool attempted=false;
    bool motor_mode=false;
    r2fix::DcRumbleRoute motor_route{};
    unsigned route_reports=0;
    r2fix::DcRumbleBatch pending{};
    r2fix::DcRumbleRenewal renewal{};
    unsigned motor_reports=0;
    unsigned episode_reports=0, starts_accepted=0, starts_failed=0, stops_delivered=0;
    int previous_behaviour=-1;
    unsigned last_site=270;
    std::array<unsigned,4> count{};
};
DcHelicoTrace g_dc_helico_trace;

bool dc_trace_writable(std::uintptr_t at) noexcept {
    if(!at || (at&3u)) return false;
    MEMORY_BASIC_INFORMATION m{};
    if(!VirtualQuery(reinterpret_cast<const void*>(at),&m,sizeof(m)) ||
       m.State!=MEM_COMMIT || (m.Protect&(PAGE_GUARD|PAGE_NOACCESS)))return false;
    const DWORD p=m.Protect&0xffu;
    if(p!=PAGE_READWRITE && p!=PAGE_WRITECOPY &&
       p!=PAGE_EXECUTE_READWRITE && p!=PAGE_EXECUTE_WRITECOPY)return false;
    const auto b=reinterpret_cast<std::uintptr_t>(m.BaseAddress);
    return at>=b && m.RegionSize>=4u && at-b<=m.RegionSize-4u;
}

void* __cdecl dc_trace_type4(void* actor,void* tree,void* output) {
    auto& t=g_dc_helico_trace;
    const auto original=t.original.load(std::memory_order_acquire);
    const auto a=reinterpret_cast<std::uintptr_t>(tree);
    const auto b=reinterpret_cast<std::uintptr_t>(t.copy.data());
    if(!t.ready.load(std::memory_order_acquire) || a<b ||
       a-b>=sizeof(t.copy) || ((a-b)%sizeof(r2fix::DcPcScriptNode))!=0)
        return original(actor,tree,output);
    const unsigned i=unsigned((a-b)/sizeof(r2fix::DcPcScriptNode));
    unsigned s=0;
    while(s<r2fix::dc_helicopter_sites.size() && r2fix::dc_helicopter_sites[s].dc_node!=i)++s;
    if(s==r2fix::dc_helicopter_sites.size())
        return original(actor,tree,output);
    const auto cmd=r2fix::decode_dc_helicopter_command(t.copy,i);
    // The verified native wrapper resets the status byte then publishes
    // (status & 0xFB, type 20). Our trace command has no native side effects.
    // Even on a foreign actor/thread or invalid context, consume only this
    // owned four-node subtree, never send ID 527 to the unchecked lookup.
    t.reset_status(0);
    if(output) {
        const std::uint32_t zero=0,type=20;
        std::memcpy(output,&zero,4);
        std::memcpy(static_cast<BYTE*>(output)+12,&type,4);
    }
    if(GetCurrentThreadId()==t.owner && g_log) {
        const bool same_actor=reinterpret_cast<std::uintptr_t>(actor)==t.actor;
        if(!cmd.output.valid || !same_actor || !output) {
            if(t.last_site!=271u)
                log_line("RUNTIME-SDL3-RUMBLE-DC: private-command-refused diagnostic-only=1");
            t.last_site=271u;
        } else {
            if(t.motor_mode && t.motor_route.armed) t.pending.push(cmd.output,GetTickCount());
            const auto n=++t.count[s];
            if(t.last_site!=i || n<=2 || n%128==0) {
                const auto& req=r2fix::dc_helicopter_sites[s].request;
                // Bound repetitive log volume even for oscillating branches.
                if(n<=64 || n%128==0) {
                    char msg[256]{};
                    std::snprintf(msg,sizeof(msg),
                        "RUNTIME-SDL3-RUMBLE-DC: site=%u pc_node=%u frequency=%d power=%d stop=%d count=%u next=%u diagnostic-only=%u",
                        i,r2fix::dc_helicopter_sites[s].pc_node,req.frequency,req.power,req.stop,n,cmd.next,unsigned(!t.motor_mode));
                    log_line(msg);
                }
            }
            t.last_site=i;
        }
    }
    return t.copy.data()+i+4u;
}

void install_dc_helicopter_trace(bool foreground,r2fix::PadContext context,
                                 std::uint32_t scene,const r2fix::PadSample& sample,bool motor_mode) noexcept {
    auto& t=g_dc_helico_trace;
    if(t.attempted || !g_log || !foreground || !scene || !sample.connected ||
       context!=r2fix::PadContext::gameplay)return;
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    // The supplied retail executable uses absolute table/status addresses.
    // Refuse rebased or non-retail binaries rather than guessing.
    if(base!=0x400000u)return;
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<=0 || dos->e_lfanew>=0x1000)return;
    const auto* pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if(pe->Signature!=IMAGE_NT_SIGNATURE || pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
       pe->FileHeader.TimeDateStamp!=kOriginalTimestamp || pe->OptionalHeader.SizeOfImage<0x10057cu)return;
    std::uint32_t ray=0,rules=0,nodes=0;
    Jail20TraceActor actor{};
    if(!read_u32(base+kRaymanSuperObjectRva,ray) || !jail20_actor(ray,actor) ||
       actor.count!=46 || !jail20_ids(actor,0,0,0) ||
       !jail20_rule(actor,4,0,nodes) || !jail20_field(actor.table,48,rules))return;
    // Do not publish a rule while Rayman is already executing it.
    const int behaviour=jail20_behaviour(actor);
    if(behaviour<0 || behaviour==4)return;
    t.attempted=true;
    constexpr BYTE wrapper[]={
        0x56,0x8B,0x74,0x24,0x0C,0x57,0x8B,0x06,0x50,0xE8,0x82,0x1D,0,0,
        0x83,0xC4,0x04,0x8B,0xF8,0x6A,0,0xE8,0xC6,0xFF,0xFF,0xFF,
        0x8B,0x4C,0x24,0x10,0x83,0xC4,0x04,0x83,0xC6,0x08,0x56,0x51,
        0xFF,0xD7,0x83,0xC4,0x08,0x8B,0xF0,0xE8,0xBE,0xFF,0xFF,0xFF,
        0x8A,0xD0,0x8B,0x44,0x24,0x14,0x81,0xE2,0xFF,0,0,0,0x5F,0x83,
        0xE2,0xFB,0xC7,0x40,0x0C,0x14,0,0,0,0x89,0x10,0x8B,0xC6,0x5E,0xC3};
    constexpr BYTE reset[]={0x8A,0x44,0x24,0x04,0xA2,0x24,0x9C,0x4B,0,0xC3};
    constexpr std::uintptr_t slot=0x4A4190u,native=0x480900u,status=0x4808E0u;
    BYTE actual_wrapper[sizeof(wrapper)]{},actual_reset[sizeof(reset)]{};
    SIZE_T got=0;
    r2fix::DcHelicopterOriginal source{};
    std::uint32_t live=0;
    if(!dc_trace_writable(slot) || !dc_trace_writable(rules) ||
       !read_u32(slot,live) || live!=native ||
       !ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(native),actual_wrapper,sizeof(wrapper),&got) ||
       got!=sizeof(wrapper) || std::memcmp(actual_wrapper,wrapper,sizeof(wrapper)) ||
       !ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(status),actual_reset,sizeof(reset),&got) ||
       got!=sizeof(reset) || std::memcmp(actual_reset,reset,sizeof(reset)) ||
       !ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(nodes),source.data(),sizeof(source),&got) ||
       got!=sizeof(source) || !r2fix::build_dc_helicopter_copy(source,t.copy)) {
        log_line("RUNTIME-SDL3-RUMBLE-DC: install-refused=preflight diagnostic-only=1");
        return;
    }
    t.owner=GetCurrentThreadId(); t.actor=ray; t.model=actor.model; t.slot=rules; t.scene=scene;
    t.motor_mode=motor_mode;
    t.reset_status=reinterpret_cast<DcTraceStatus>(status);
    t.original.store(reinterpret_cast<DcTraceProc>(native),std::memory_order_release);
    auto* dispatch=reinterpret_cast<PVOID volatile*>(slot);
    auto* rule=reinterpret_cast<PVOID volatile*>(std::uintptr_t(rules));
    auto* hook=reinterpret_cast<PVOID>(&dc_trace_type4);
    auto* native_ptr=reinterpret_cast<PVOID>(native);
    if(InterlockedCompareExchangePointer(dispatch,hook,native_ptr)!=native_ptr) {
        log_line("RUNTIME-SDL3-RUMBLE-DC: install-refused=dispatch-changed diagnostic-only=1");
        return;
    }
    t.ready.store(true,std::memory_order_release);
    if(InterlockedCompareExchangePointer(rule,t.copy.data(),reinterpret_cast<PVOID>(std::uintptr_t(nodes)))!=
       reinterpret_cast<PVOID>(std::uintptr_t(nodes))) {
        t.ready.store(false,std::memory_order_release);
        InterlockedCompareExchangePointer(dispatch,native_ptr,hook);
        log_line("RUNTIME-SDL3-RUMBLE-DC: install-refused=rule-changed diagnostic-only=1");
        return;
    }
    log_line(motor_mode?
        "RUNTIME-SDL3-RUMBLE-DC: installed=1 original_nodes=254 private_nodes=270 sites=4 lifetime=process diagnostic-only=0":
        "RUNTIME-SDL3-RUMBLE-DC: installed=1 original_nodes=254 private_nodes=270 sites=4 lifetime=process diagnostic-only=1");
}

// Consume commands only on the already established SDL owner, after
// polling has validated the current device and foreground context.
// A pending batch never survives a device, focus, scene or actor boundary.
void deliver_dc_helicopter(bool foreground,r2fix::PadContext context,
                           std::uint32_t scene,const r2fix::PadSample& sample,
                           r2fix::SdlGamepads& pads) noexcept {
    auto& t=g_dc_helico_trace;
    if(!t.ready.load(std::memory_order_acquire) || !t.motor_mode ||
       t.owner!=GetCurrentThreadId())return;
    std::uint32_t ray=0,nodes=0;
    Jail20TraceActor actor{};
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    const bool eligible=foreground && context==r2fix::PadContext::gameplay &&
        scene && sample.connected && sample.device_id;
    const bool actor_ok=eligible && base &&
        read_u32(base+kRaymanSuperObjectRva,ray) && ray==t.actor &&
        jail20_actor(ray,actor);
    const bool model_ok=actor_ok && actor.model==t.model &&
        actor.count==46 && jail20_ids(actor,0,0,0);
    const bool rule_ok=model_ok && jail20_rule(actor,4,0,nodes) &&
        nodes==reinterpret_cast<std::uintptr_t>(t.copy.data());
    // The global Rayman rule may remain loaded across a level transition.
    // Authenticate the current live references, not the installation scene.
    // No new private copy is built, and a replaced actor/model/rule is refused.
    const auto previous=t.motor_route;
    if(t.motor_route.update(rule_ok,scene,sample.device_id)) {
        pads.cancel_rumble();
        t.pending={}; t.renewal.reset();
        t.previous_behaviour=-1;
        if(t.route_reports<80u && (previous.armed || t.motor_route.armed)) {
            ++t.route_reports;
            char msg[256]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-DC-ROUTE: armed=%u scene=%u previous_scene=%u device=%u actor=%u model=%u rule=%u",
                unsigned(t.motor_route.armed),unsigned(scene),unsigned(previous.scene),
                unsigned(sample.device_id),unsigned(actor_ok),unsigned(model_ok),unsigned(rule_ok));
            log_line(msg);
        }
        return;
    }
    const auto pending=t.pending;
    t.pending={};
    const auto now=std::uint32_t(GetTickCount());
    const int behaviour=jail20_behaviour(actor);
    // Cumulative counters at native behaviour boundaries. The script may
    // have already executed before polling; these are sampled boundaries,
    // not exact per-flight attribution. Do not synthesize motor requests.
    if(behaviour>=0 && behaviour!=t.previous_behaviour &&
       (behaviour==4 || t.previous_behaviour==4) && t.episode_reports<240u) {
        ++t.episode_reports;
        char msg[340]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-SDL3-RUMBLE-DC-FLIGHT: t_ms=%u scene=%u device=%u previous=%d behaviour=%d site35=%u site77=%u site112=%u site133=%u starts_accepted=%u starts_failed=%u stops=%u pending_start=%u pending_stop=%u",
            unsigned(now),unsigned(scene),unsigned(sample.device_id),t.previous_behaviour,behaviour,
            t.count[0],t.count[1],t.count[2],t.count[3],t.starts_accepted,t.starts_failed,
            t.stops_delivered,unsigned(pending.fresh(now)),unsigned(pending.should_stop(now)));
        log_line(msg);
    }
    t.previous_behaviour=behaviour;
    // Deliver the final fresh command of the poll interval. A stop
    // followed by a fresh start must not interrupt an identical pulse.
    // A terminal stop (or stop followed by a stale start) still cancels.
    if(pending.should_stop(now)) {
        pads.cancel_rumble();
        t.renewal.reset();
        ++t.stops_delivered;
        if(t.motor_reports<240u) {
            ++t.motor_reports;
            char msg[180]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-RUMBLE-DC-OUTPUT: action=stop t_ms=%u scene=%u device=%u behaviour=%d",
                unsigned(now),unsigned(scene),unsigned(sample.device_id),behaviour);
            log_line(msg);
        }
    }
    if(!pending.fresh(now) || !t.renewal.due(pending.start,now))return;
    const auto& v=pending.start;
    const bool ok=pads.rumble_dc(v.low,v.high);
    t.renewal.attempted(v,now,ok);
    if(ok)++t.starts_accepted;else ++t.starts_failed;
    if(t.motor_reports<240u) {
        ++t.motor_reports;
        char msg[260]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-SDL3-RUMBLE-DC-OUTPUT: action=start result=%s device=%u low=%u high=%u duration_ms=750 t_ms=%u scene=%u behaviour=%d",
            ok?"accepted":"unavailable",unsigned(sample.device_id),unsigned(v.low),unsigned(v.high),
            unsigned(now),unsigned(scene),behaviour);
        log_line(msg);
    }
}

// Scoped native routes: authenticated MENU/VIDEO, Pause, Mapmonde and playable levels.
void poll_sdl3_native(bool keyboard_refresh=false) noexcept {
    static r2fix::SdlGamepads pads;
    static r2fix::PadTransitionGate gate;
    static bool attempted = false;
    static bool initialized = false;
    static DWORD owner = 0;
    static DWORD last_report = 0;
    static DWORD last_poll = 0;
    static DWORD last_bonus_keyboard_poll = 0;
    static bool bonus_keyboard_seen = false;
    static bool polling = false;
    static unsigned reports = 0;
    // Context/focus transitions have a separate budget from busy gameplay.
    static unsigned boundary_reports = 0;
    static bool boundary_seen = false;
    static std::uint32_t boundary_device = 0, boundary_scene = 0;
    static bool boundary_focus = false;
    static r2fix::PadContext boundary_context = r2fix::PadContext::inactive;
    static std::uint32_t last_buttons = 0;
    static bool last_motion = false;
    static bool last_focus = false;
    static std::uint32_t last_device = 0;
    static std::uint32_t last_native_actions = 0;
    static std::uint32_t last_scene = 0;
    static r2fix::PadContext last_context = r2fix::PadContext::inactive;
    const DWORD tid = GetCurrentThreadId();
    const DWORD camera_tid = g_game_camera_thread_id.load(std::memory_order_acquire);
    if (camera_tid != tid || (owner && owner != tid) || polling) return;
    // The native camera callback proves the game thread. Wine or a
    // graphics wrapper may own its foreground HWND on a different thread.
    // Require the SAME PROCESS, not the HWND's creating thread.
    static bool reported_entry = false;
    if (!reported_entry) {
        reported_entry = true;
        DWORD pid = 0;
        const DWORD window_tid = GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        char msg[220]{};
        std::snprintf(msg, sizeof(msg),
            "RUNTIME-SDL3: poll-entered=1 camera-thread=%lu window-thread=%lu same-process=%u",
            static_cast<unsigned long>(camera_tid), static_cast<unsigned long>(window_tid),
            unsigned(pid == GetCurrentProcessId()));
        log_line(msg);
    }
    const DWORD poll_now = GetTickCount();
    if (!keyboard_refresh && last_poll && DWORD(poll_now-last_poll) < 12u) return;
    // Do not bootstrap SDL from the keyboard hook. The camera-thread
    // acquisition and its normal initialization remain authoritative.
    if(keyboard_refresh && !initialized)return;
    polling = true;
    struct ClearPolling { bool& busy; ~ClearPolling() { busy = false; } } clear{polling};
    const bool foreground = game_window_is_foreground();
    if (!attempted) {
        if (!foreground) {
            static bool reported_wait = false;
            if (!reported_wait) {
                reported_wait = true;
                log_line("RUNTIME-SDL3: init-deferred=foreground-not-game-process");
            }
            return;
        }
        attempted = true;
        log_line("RUNTIME-SDL3: init-attempt=1 source=native-camera-thread foreground-process-verified=1");
        owner = tid;
        try {
            std::wstring exe(32768, L'\0');
            const DWORD n = GetModuleFileNameW(nullptr, exe.data(), DWORD(exe.size()));
            if (!n || n >= exe.size()) {
                log_line("RUNTIME-SDL3: init-refused=game-path-unavailable");
                return;
            }
            exe.resize(n);
            initialized = pads.initialize(std::filesystem::path(exe).parent_path() / L"SDL3.dll", &log_line);
        } catch (...) {
            log_line("RUNTIME-SDL3: init-refused=game-path-exception");
        }
    }
    if (!initialized || owner != tid) {
        last_poll=poll_now;
        return;
    }
    std::uint32_t scene=0;
    const auto context = sdl_native_context(&scene);
    const bool bonus=r2fix::pad_bonus_keyboard_scope(context,scene,foreground);
    if(keyboard_refresh && !bonus)return;
    if(!bonus)bonus_keyboard_seen=false;
    // Sample immediately before the engine consumes its keyboard state,
    // not from an earlier camera/render snapshot. The successful native
    // read is the clock; do not impose the unrelated 12 ms render guard.
    // Once that route is active, avoid extra render-side SDL updates.
    if(!keyboard_refresh && bonus &&
       r2fix::pad_bonus_keyboard_recent(bonus_keyboard_seen,poll_now,last_bonus_keyboard_poll))return;
    last_poll=poll_now;
    if(keyboard_refresh) {
        bonus_keyboard_seen=true;
        last_bonus_keyboard_poll=poll_now;
    }
    const auto& rumble_selection=gamepad_rumble_selection();
    const auto rumble_probe=rumble_selection.mode;
    // Do not give the generic gameplay rumble methods cinematic access.
    // Grant only the dedicated finite landing route, while its fresh
    // authenticated sample and current native state still agree.
    const bool intro_motor=intro_landing_policy().motor;
    const auto intro_base=intro_motor && (g_intro_landing_route || pads.has_intro_rumble())?
        intro_game_base():0u;
    std::uint8_t intro_pause=1;
    const bool intro_same_scene=intro_motor && !rumble_selection.explicit_probe &&
        rumble_probe==22u && scene==1u && intro_base &&
        intro_native_engine_mode(intro_base)==int(kIntroEnginePlaying) &&
        read_u8(intro_base+0xB9BC8u,intro_pause) && !intro_pause;
    const bool intro_scope=foreground && r2fix::pad_intro_impact_context(context) &&
        intro_same_scene && g_intro_landing_route &&
        DWORD(poll_now-g_intro_landing_sample_tick)<=120u;
    const bool intro_hold=pads.has_intro_rumble() &&
        r2fix::pad_intro_impact_hold(foreground,context,intro_same_scene);
    auto sample = pads.poll(foreground, context,intro_scope,intro_hold);
    sample.scene_id=scene;
    if(flight_trace_requested())observe_flight_trace(foreground,context,scene,sample);
    const bool trampoline_motor=rumble_selection.trampoline_enabled();
    const bool plank_motor=rumble_selection.plank_enabled();
    const bool net_motor=rumble_selection.net_enabled();
    const bool pontoon_motor=rumble_selection.pontoon_enabled();
    const bool wall_motor=rumble_selection.climbing_wall_enabled();
    const bool support_motor=rumble_selection.remaining_support_enabled();
    r2fix::TrampolineBounceObservation trampoline_bounce{};
    r2fix::PlankMotorObservation plank_effect{};
    r2fix::NetMotorObservation net_effect{};
    r2fix::PontoonMotorObservation pontoon_effect{};
    r2fix::ClimbingWallMotorObservation wall_effect{};
    r2fix::RemainingSupportMotorObservation support_effect{};
    bool boundary_death=false;
    if(trampoline_trace_requested() || plank_trace_requested() || net_trace_requested() || pontoon_trace_requested() || remaining_contact_trace_requested() || trampoline_motor || plank_motor || net_motor || pontoon_motor || wall_motor || support_motor)
        trampoline_bounce=observe_trampoline_trace(foreground,context,scene,sample,trampoline_motor,
                                                 boundary_death,plank_motor,plank_effect,net_motor,net_effect,pontoon_motor,pontoon_effect,wall_motor,wall_effect,support_motor,support_effect);
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE
    g_controller_connected=sample.connected;
    g_controller_family=pads.family();
    g_controller_activity=r2fix::pad_info_activity(sample);
    g_controller_activity_tick=GetTickCount();
#endif
    static bool first_sample = true;
    if (first_sample) {
        first_sample = false;
        char msg[140]{};
        std::snprintf(msg, sizeof(msg), "RUNTIME-SDL3: first-sample=1 connected=%u context=%u foreground=%u",
            unsigned(sample.connected), unsigned(context), unsigned(foreground));
        log_line(msg);
    }
    const auto transitions = gate.update(sample);
    update_murfy_prompt_probe(sample,transitions,pads.family());
    if(rumble_probe==2u || rumble_probe==3u || rumble_probe==6u)
        observe_rumble_gameplay(foreground,context,scene,sample,pads,
                                rumble_probe==3u || rumble_probe==6u,rumble_probe==6u);
    if(rumble_probe==7u)
        observe_rumble_helicopter_rule(foreground,context,scene,sample);
    if(rumble_probe==8u || rumble_probe==9u)
        install_dc_helicopter_trace(foreground,context,scene,sample,rumble_probe==9u);
    if(rumble_probe==9u)
        deliver_dc_helicopter(foreground,context,scene,sample,pads);
    if(rumble_probe==10u || rumble_probe==11u)
        observe_helicopter_reference(foreground,context,scene,sample,pads,rumble_probe==11u);
    if(rumble_probe>=12u && rumble_probe<=24u) {
        static r2fix::RumbleImpactPriority priority{};
        RumbleImpactRequest impact{};
        observe_rumble_gameplay(foreground,context,scene,sample,pads,true,true,&impact,
            rumble_selection.checkpoint_death_enabled(),
            !rumble_selection.explicit_probe,boundary_death);
        const auto now=std::uint32_t(GetTickCount());
        const bool eligible=foreground && context==r2fix::PadContext::gameplay && sample.connected;
        const bool blocked=priority.blocks(eligible,scene,sample.device_id,now);
        // Stop an active helicopter effect BEFORE emitting an impact.
        // Do not renew the continuous effect while the finite pulse owns
        // the motors. The original modes keep their independent paths.
        r2fix::DcShellExitImpact shell_exit{};
        observe_helicopter_reference(foreground,context,scene,sample,pads,true,
            blocked || impact.requested || trampoline_bounce.requested || plank_effect.rupture,rumble_probe>=13u,rumble_selection.crush_enabled(),rumble_selection.rocket_enabled(),rumble_probe>=17u,rumble_probe>=18u,
            rumble_probe>=19u?&shell_exit:nullptr,rumble_probe>=20u,rumble_probe>=21u,rumble_probe>=22u,rumble_selection.seat_enabled()?rumble_probe:0u,plank_effect,net_effect,pontoon_effect,wall_effect,support_effect,
            rumble_selection.flying_shell_enabled(),rumble_selection.rhop_enabled());
        if(rumble_selection.shell_scan())observe_shell_reference(foreground,context,scene,sample);
        // A confirmed fatal shell exit supersedes a nonfatal impact;
        // reuse the existing death pulse, including its delivery policy.
        if(shell_exit.death() && !impact.death) {
            impact={true,true,sample.device_id,scene,0u,21};
            if(g_log)log_line("RUNTIME-SDL3-RUMBLE-SHELL-DEATH: source=verified-fatal-exit mode=21");
        }
        if(impact.requested && emit_rumble_impact(impact,pads))
            priority.begin(scene,sample.device_id,now,impact.duration());
        else if(!impact.requested && !blocked && shell_exit.requested() && !shell_exit.death()) {
            // Damage on ejection, not an authenticated DC Destruction
            // invocation. Borrow its original amplitude for a finite pilot.
            constexpr auto output=r2fix::translate_dc_rumble({40,5,0});
            constexpr unsigned duration=250u;
            const bool ok=pads.rumble(output.low,output.high,duration);
            if(ok)priority.begin(scene,sample.device_id,now,duration);
            static unsigned shell_impact_reports=0;
            if(g_log && shell_impact_reports<120u) {
                ++shell_impact_reports;
                char msg[280]{};
                std::snprintf(msg,sizeof(msg),
                    "RUNTIME-SDL3-RUMBLE-SHELL-IMPACT: result=%s t_ms=%u scene=%u device=%u hp_before=%d hp_after=%d low=%u high=%u duration_ms=%u mode=%u",
                    ok?"accepted":"unavailable",unsigned(now),unsigned(scene),unsigned(sample.device_id),
                    shell_exit.before,shell_exit.after,unsigned(output.low),unsigned(output.high),duration,rumble_probe);
                log_line(msg);
            }
        } else if(!impact.requested && !blocked && plank_effect.rupture) {
            // Contact must still belong to the same authenticated plank
            // on the native 3->4 edge. Finite pulse wins over its weak
            // continuous feedback; death/damage keep their higher priority.
            constexpr auto output=r2fix::plank_rupture_output;
            constexpr unsigned duration=r2fix::plank_rupture_ms;
            const bool ok=pads.rumble(output.low,output.high,duration);
            if(ok)priority.begin(scene,sample.device_id,now,duration);
            static unsigned rupture_reports=0;
            if(g_log && rupture_reports<120u) {
                ++rupture_reports;
                char msg[270]{};
                std::snprintf(msg,sizeof(msg),
                    "RUNTIME-SDL3-RUMBLE-PLANK-RUPTURE: result=%s t_ms=%u scene=%u device=%u personal=%u low=%u high=%u duration_ms=%u validated=1",
                    ok?"accepted":"unavailable",unsigned(now),unsigned(scene),unsigned(sample.device_id),
                    plank_effect.personal,unsigned(output.low),unsigned(output.high),duration);
                log_line(msg);
            }
        } else if(!impact.requested && !blocked && trampoline_bounce.requested) {
            // Owner-validated short contact feedback; not a measured DC profile.
            constexpr std::uint16_t low=16000u,high=20000u;
            constexpr unsigned duration=160u;
            const bool ok=pads.rumble(low,high,duration);
            if(ok)priority.begin(scene,sample.device_id,now,duration);
            static unsigned reports=0;
            if(g_log && reports<120u) {
                ++reports;
                char msg[250]{};
                std::snprintf(msg,sizeof(msg),
                    "RUNTIME-SDL3-RUMBLE-TRAMPOLINE: result=%s t_ms=%u scene=%u device=%u personal=%u low=%u high=%u duration_ms=%u validated=1",
                    ok?"accepted":"unavailable",unsigned(now),unsigned(scene),
                    unsigned(sample.device_id),trampoline_bounce.personal,unsigned(low),unsigned(high),duration);
                log_line(msg);
            }
        }
    }
    if(g_intro_landing_pending) {
        g_intro_landing_pending=false; // consume once, never replay after a boundary
        const bool current=intro_scope &&
            DWORD(poll_now-g_intro_landing_pending_tick)<=100u &&
            sample.connected && !sample.fresh_owner_activity;
        const bool ok=current && pads.rumble_intro_impact();
        if(g_log) {
            char line[250]{};
            std::snprintf(line,sizeof(line),
                "RUNTIME-SDL3-RUMBLE-INTRO-IMPACT: result=%s device=%u scene=%u low=%u high=%u duration_ms=%u",
                ok?"accepted":current?"unavailable":"suppressed",unsigned(sample.device_id),unsigned(scene),
                unsigned(r2fix::SdlGamepads::intro_impact_low),unsigned(r2fix::SdlGamepads::intro_impact_high),
                unsigned(r2fix::SdlGamepads::intro_impact_ms));
            log_line(line);
        }
    }
    static bool rumble_tested=false;
    if(rumble_probe==1u && !rumble_tested && foreground && sample.connected &&
       context==r2fix::PadContext::gameplay && transitions.eligible &&
       (transitions.pressed & r2fix::pad_action_bit(r2fix::PadAction::jump))) {
        rumble_tested=true;
        const bool ok=pads.rumble(16384u,24576u,150u);
        log_line(ok?"RUNTIME-SDL3-RUMBLE: probe=accepted duration_ms=150 diagnostic-only=1":
                    "RUNTIME-SDL3-RUMBLE: probe=unavailable diagnostic-only=1");
    }
    // Mode 4 is an isolated repeatability test using the identical
    // motor parameters as the damage pilot, not game HP/AI state.
    // Six manual requests maximum; no background or automatic pulses.
    static unsigned repeat_count=0;
    static DWORD repeat_last=0;
    if((rumble_probe==4u || rumble_probe==5u) && repeat_count<6u && foreground && sample.connected &&
       context==r2fix::PadContext::gameplay && transitions.eligible &&
       (transitions.pressed & r2fix::pad_action_bit(r2fix::PadAction::jump)) &&
       (!repeat_count || DWORD(poll_now-repeat_last)>=1000u)) {
        repeat_last=poll_now;
        ++repeat_count;
        // Mode 5 isolates each motor: first three high-frequency only,
        // last three low-frequency only. Keep the same duration/strength
        // and all existing focus, owner and finite-pulse guards.
        const std::uint16_t low=rumble_probe==5u && repeat_count<=3u?0u:49152u;
        const std::uint16_t high=rumble_probe==5u && repeat_count>3u?0u:49152u;
        const bool ok=pads.rumble(low,high,250u);
        char msg[240]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-SDL3-RUMBLE-REPEAT: n=%u device=%u scene=%u t_ms=%lu result=%s duration_ms=250 low=%u high=%u diagnostic-only=1 mode=%u",
            repeat_count,unsigned(sample.device_id),unsigned(scene),
            static_cast<unsigned long>(poll_now),ok?"accepted":"unavailable",
            unsigned(low),unsigned(high),rumble_probe);
        log_line(msg);
    }
    if(g_log)g_targeted_pad_trace.observe(sample,transitions,
        [&](r2fix::PadAction action,const r2fix::PadTraceState& state,bool exhausted) {
            char line[220]{};
            std::snprintf(line,sizeof(line),
                "RUNTIME-SDL3-TARGET: action=%s device=%u scene=%u physical=%u accepted=%u context=%u foreground=%u budget_end=%u",
                targeted_pad_name(action),unsigned(state.device),unsigned(state.scene),
                unsigned(state.physical),unsigned(state.accepted),unsigned(context),
                unsigned(foreground),unsigned(exhausted));
            log_line(line);
        });
    if(g_log && (!boundary_seen || boundary_device!=sample.device_id ||
       boundary_scene!=scene || boundary_focus!=foreground || boundary_context!=context)) {
        if(boundary_reports<256u) {
            char msg[220]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-SDL3-CONTEXT: t_ms=%lu id=%u foreground=%u context=%u scene=%u released=0x%04x",
                static_cast<unsigned long>(GetTickCount()),unsigned(sample.device_id),
                unsigned(foreground),unsigned(context),unsigned(scene),unsigned(transitions.released));
            log_line(msg);
            ++boundary_reports;
            if(boundary_reports==256u)
                log_line("RUNTIME-SDL3: context-log-budget-exhausted=1");
        }
        boundary_seen=true;
        boundary_device=sample.device_id;
        boundary_scene=scene;
        boundary_focus=foreground;
        boundary_context=context;
    }
    // Independent per-device edge budget. The original 128 motion/menu
    // samples were exhausted before the EasyMSX gameplay report.
    static std::uint32_t button_device=0,button_mask=0;
    static unsigned button_reports=0;
    if(button_device!=sample.device_id){button_device=sample.device_id;button_mask=0;button_reports=0;}
    const std::uint32_t raw_buttons=(sample.south?1u:0u)|(sample.east?2u:0u)|
        (sample.start?4u:0u)|(sample.west?8u:0u)|(sample.north?16u:0u);
    if(g_log && sample.device_id && raw_buttons!=button_mask && button_reports<256u) {
        char msg[200]{};
        std::snprintf(msg,sizeof(msg),"RUNTIME-SDL3-BUTTONS: id=%u context=%u scene=%u south=%u east=%u start=%u west=%u north=%u native-actions=0x%04x",
            unsigned(sample.device_id),unsigned(context),unsigned(scene),unsigned(sample.south),
            unsigned(sample.east),unsigned(sample.start),unsigned(sample.west),unsigned(sample.north),unsigned(transitions.held));
        log_line(msg);++button_reports;
    }
    button_mask=raw_buttons;
#if RAYMAN2FIX_LEARN10_F248_FEATURE
    if(kResearchProbes)trace_learn10_native_button();
    // Independent per-cinematic physical edge trace. The global button
    // budget must not hide a late South press, and a gated-out press
    // must not be mistaken for an input that never reached SDL.
    static bool learn_trace_active=false,learn_south=false;
    static unsigned learn_edges=0,learn_polls=0,learn_gap=0;
    static DWORD learn_last=0;
    const bool learn_trace=context==r2fix::PadContext::learn_cinematic;
    if(learn_trace) {
        if(!learn_trace_active) {
            learn_south=false;learn_edges=learn_polls=learn_gap=0;learn_last=0;
        }
        ++learn_polls;
        if(learn_last)learn_gap=std::max(learn_gap,unsigned(DWORD(poll_now-learn_last)));
        learn_last=poll_now;
        if(g_log && sample.south!=learn_south && learn_edges<64u) {
            ++learn_edges;
            char msg[220]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-LEARN10-INPUT: SDL-physical south=%u held-skip=%u pressed-skip=%u device=%u fg=%u",
                unsigned(sample.south),unsigned(!!(transitions.held&r2fix::pad_action_bit(r2fix::PadAction::skip))),
                unsigned(!!(transitions.pressed&r2fix::pad_action_bit(r2fix::PadAction::skip))),
                unsigned(sample.device_id),unsigned(foreground));
            log_line(msg);
        }
        learn_south=sample.south;
    } else if(learn_trace_active && g_log) {
        char msg[180]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-LEARN10-INPUT: SDL-context-exit polls=%u physical-edges=%u max-poll-gap-ms=%u",
            learn_polls,learn_edges,learn_gap);
        log_line(msg);
    }
    learn_trace_active=learn_trace;
#endif
    observe_native_ipt_readonly(context);
    g_sdl_loading_device.store(sample.connected ? sample.device_id : 0u,
                               std::memory_order_release);
    g_sdl_input_context = context;
    g_sdl_input_scene = scene;
    g_sdl_input_actions = transitions.held;
    g_sdl_input_movement = transitions.movement;
    g_sdl_input_tick = GetTickCount();
    g_sdl_input_owner.store(tid, std::memory_order_release);
    if(keyboard_refresh)++g_bonus_keyboard_refresh_serial;
    // Abstract gameplay diagnostics only; native output stays scoped.
    auto diagnostic = sample;
    diagnostic.context = r2fix::PadContext::gameplay;
    const auto buttons = r2fix::pad_actions(diagnostic);
    const auto motion = r2fix::pad_movement(diagnostic);
    const bool moving = motion.x != 0 || motion.y != 0;
    const DWORD now = GetTickCount();
    const bool changed = sample.device_id != last_device || foreground != last_focus ||
        buttons != last_buttons || moving != last_motion ||
        context != last_context || scene != last_scene || transitions.held != last_native_actions;
    // Diagnostics only, bounded to avoid flooding the original render thread.
    // Bonux has its own aggregate keyboard-read timing trace; do not
    // perform synchronous per-direction disk logging in the fast route.
    if (g_log && !bonus && changed && reports < 128 && (!reports || DWORD(now-last_report)>=50)) {
        char msg[256]{};
        std::snprintf(msg, sizeof(msg),
            "RUNTIME-SDL3-SAMPLE: id=%u foreground=%u actions=0x%04x lx=%d ly=%d rx=%d lt=%d rt=%d context=%u native-actions=0x%04x scene=%u",
            unsigned(sample.device_id), unsigned(foreground), unsigned(buttons),
            sample.left_x, sample.left_y, sample.right_x, sample.left_trigger, sample.right_trigger,
            unsigned(context), unsigned(transitions.held), unsigned(scene));
        log_line(msg);
        last_device = sample.device_id;
        last_context = context;
        last_scene = scene;
        last_native_actions = transitions.held;
        last_focus = foreground;
        last_buttons = buttons;
        last_motion = moving;
        last_report = now;
        ++reports;
        if(reports==128u)
            log_line("RUNTIME-SDL3: sample-log-budget-exhausted=1 context-log-independent=1");
    }
}
#endif

// Service the existing skip and ESC music decision machines exclusively
// on the original GLI/game thread. Cinematic 4:3 rendering may not call
// the 3D camera for 20+ seconds, while its 2D/viewport callbacks run.
// The 12ms minimum interval de-duplicates these overlapping native paths;
// the fallback only activates when the last camera frame is >=48ms old.
void poll_magnet_gate_probe();
void poll_resolution_probe();
void poll_game_render_events(r2fix::RenderPollSource source) {
    const DWORD tid=GetCurrentThreadId();
    const DWORD camera_tid=g_game_camera_thread_id.load(
        std::memory_order_acquire);
    const DWORD now=GetTickCount();
    const DWORD camera_at=g_last_camera_tick.load(
        std::memory_order_acquire);
    if(source!=r2fix::RenderPollSource::Camera &&
       camera_tid && camera_tid!=tid &&
       camera_at && DWORD(now-camera_at)>=48u &&
       !g_render_poll_foreign_thread_reported.exchange(
           true,std::memory_order_relaxed)) {
        log_line("RUNTIME-RENDER-POLL: fallback-rejected-different-thread "
                 "(no cross-thread native level change or ESC compensation)");
    }
    if(g_render_poll_busy.test_and_set(std::memory_order_acquire))
        return; // nested/cross-thread GLI calls cannot double-dispatch
    struct ClearBusy {
        ~ClearBusy() {
            g_render_poll_busy.clear(std::memory_order_release);
        }
    } clear_busy;
    if(!g_render_poll_gate.take(source,now,tid,camera_tid,camera_at))
        return;
    // Audio compensation must run BEFORE any diagnostic disk output.
    // Even one WriteFile here can make the brief original Wine pause
    // audible when this is the first rendered ESC-menu frame.
    const unsigned fallback_bit=
        source==r2fix::RenderPollSource::Native2D ? 1u :
        source==r2fix::RenderPollSource::Viewport ? 2u :
        source==r2fix::RenderPollSource::FrameFlip ? 4u : 0u;
    const bool first_fallback=fallback_bit &&
        !(g_render_poll_fallback_reported.fetch_or(
              fallback_bit,std::memory_order_relaxed)&fallback_bit);
    poll_second_intro_skip();
#if RAYMAN2FIX_AUDIO_HOOKS
    poll_audio_pause_trace();
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
    proto_menu_tick();
    // Never defer native ESC compensation behind diagnostic disk I/O.
    proto_theme_transition_watch_tick();
    proto_flush_predriver_resume_report();
    // Existing physical audio decisions are final before the read-only
    // early-handoff ADPCM voice sampler can touch memory or disk.
    proto_pending_voice_observe_tick();
#endif
#endif
#if RAYMAN2FIX_LEARN10_F248_FEATURE || RAYMAN2FIX_RESEARCH_PROBES
    // Standard F248 uses the same camera-thread render scheduler as
    // the validated research build. Either opt-out prevents F248 armament.
    // Diagnostics remain gated by Debug.Log, not feature activation.
    poll_learn_intro_skip();
#endif
#if RAYMAN2FIX_LEARN10_F248_FEATURE
    poll_learn10_extra_cinematics();
#endif
    poll_intro_landing();
    if(poll_direct_level_launch())return;
#ifdef RAYMAN2FIX_BUNDLED_SDL3
    poll_sdl3_native();
#endif
    poll_magnet_gate_probe();
    poll_resolution_probe();
    if(first_fallback && g_log) {
        char msg[220]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-RENDER-POLL: fallback-active source=%s "
            "camera_age_ms=%lu same_camera_thread=1 "
            "(existing input/audio guards unchanged)",
            fallback_bit==1u?"native-2d":
            (fallback_bit==2u?"native-viewport":"native-frame-flip"),
            static_cast<unsigned long>(DWORD(now-camera_at)));
        log_line(msg);
    }
}

// The cave is rendered once on the verified engine thread. Do not rely
// on g_current_level, which is intentionally unset with SkipCinematics=0.
void draw_learn10_butterflies() {
    namespace bf=r2fix::butterflies;
    static thread_local bf::Swarm swarm{};
    static thread_local bf::Glide glide{};
    static thread_local unsigned reports=0;
    static thread_local bool entered=false,drawn=false,textured=false;
    static thread_local bool located=false,waiting=false;
    const auto base=intro_game_base();
    if(!base || GetCurrentThreadId()!=g_game_camera_thread_id.load(std::memory_order_acquire))return;
    // GOG world-map loads retain the requested name at 0x50039F even
    // after returning to Playing. Only the live scene controls rendering.
    static_assert(bf::SceneSnapshot::playing==kIntroEnginePlaying);
    static_assert(sizeof(bf::SceneSnapshot)==kIntroNextLevelRva-kIntroEngineModeRva);
    bf::SceneSnapshot scene{};
    SIZE_T got=0;
    if(!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(base+kIntroEngineModeRva),
           &scene,sizeof(scene),&got) || got!=sizeof(scene) || !scene.active()) {
        swarm={};entered=false;drawn=false;textured=false;located=false;waiting=false;
        return;
    }
    std::uint8_t pause=1;
    if(!read_u8(base+0xB9BC8u,pause) || pause || !game_window_is_foreground()) {
        swarm.suspend();return;
    }
    // Decode the local bank once, outside the take-off path. No asset
    // addresses are retained between levels.
    static bf::ButterflyAnimation animation{};
    static const bool loaded=bf::load_animation(animation);
    if(!loaded) {
        if(g_log && !waiting && reports<32) {
            log_line("RUNTIME-BUTTERFLIES: skipped, incompatible or missing learn_10.gpt");
            ++reports;waiting=true;
        }
        return;
    }
    std::uint32_t ray=0;
    float pos[3]{};
    if(!read_u32(base+kRaymanSuperObjectRva,ray) || !read_superobject_position(ray,pos)) {
        if(g_log && !waiting && reports<32) {
            log_line("RUNTIME-BUTTERFLIES: learn_10 waiting for player position");
            ++reports;waiting=true;
        }
        swarm.suspend();return;
    }
    const bf::Vec player{pos[0],pos[1],pos[2]};
    if(g_log && !located && reports<32) {
        char msg[180]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-BUTTERFLIES: learn_10 playing=1 bank=gog pairs=7+3 next_slot=%d ray=(%.2f,%.2f,%.2f)",
            intro_next_level_status(base),double(player.x),double(player.y),double(player.z));
        log_line(msg);++reports;located=true;
    }
    const unsigned triggered=swarm.step(player,GetTickCount());
    if(!bf::nearby(player)) {
        entered=false;drawn=false;
        return;
    }
    bf::Camera camera{};
    const bool ready=bf::read_camera(base,camera);
    const bool bound=ready && glide.bind();
    if(!bound) {
        if(g_log && !entered && reports<32) {
            log_line(!ready ? "RUNTIME-BUTTERFLIES: waiting for world camera" :
                              "RUNTIME-BUTTERFLIES: waiting for GameFrame");
            ++reports;entered=true;
        }
        swarm.suspend();return;
    }
    bf::PcWings wings{};
    bf::Batch batch(glide,camera);
    const bool native=bf::read_pc_wings(base,wings,bf::copy_game) && batch.bind_wings(wings);
    const auto emit=[&](bf::Point a,bf::Point b,bf::Point c){batch.emit(a,b,c);};
    for(const auto& butterfly:bf::ordered(camera,animation,swarm)) {
        if(native) {
            batch.palette(butterfly.blue);
            bf::textured_mesh(butterfly,wings,emit);
        } else {
            bf::untextured_mesh(butterfly,emit);
        }
    }
    if(g_log && reports<32 && (!entered || triggered || (!drawn && batch.count) || native!=textured)) {
        char msg[280]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-BUTTERFLIES: learn_10 ray=(%.2f,%.2f,%.2f) trigger_mask=0x%03X triangles=%u wings=%s depth=%u camera=(%.1f,%.1f,%.1f,%.1f)",
            double(player.x),double(player.y),double(player.z),triggered,batch.count,native?"gog":"vector",
            unsigned(batch.state[16]),double(camera.cx),double(camera.cy),
            double(camera.scale_x),double(camera.scale_y));
        log_line(msg);++reports;
    }
    entered=true;textured=native;drawn=drawn || batch.count>0;
}

// Keep the original two-argument return/ABI and 1999 GLI flip order.
// Poll only after the original frame flip returned, and ONLY when the
// original camera previously identified this exact engine thread.
// NativeFrameFlip's already-validated game callsites include 0x45EEA3,
// 0x45EF87, 0x40AE81 and 0x40106C. Same source for Auto and 4:3;
// no per-resolution logic or synthetic keyboard event.
int __cdecl native_frame_flip_for_intro(int first,int second) {
    const auto original=g_original_native_frame_flip;
    if(!original)return 0;
    if(g_dreamcast_butterflies)draw_learn10_butterflies();
    const int result=original(first,second);
    // This hook was originally limited to jail_20. On the owner's
    // 17 November 4:3 test, two later source-scoped ESC Pauses
    // happened while native camera/2D/viewport polls went missing.
    // A native frame flip on the ORIGINAL, camera-proven game thread
    // can safely service the existing *pending* menu FSM as well.
    const bool intro=g_skip_cinematics && g_current_level &&
        r2fix::is_second_intro(g_current_level);
    bool audio_pending=false;
    DWORD pending_at=0;
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
    if(g_proto_enabled.load(std::memory_order_acquire) &&
       g_proto_callsites_installed.load(std::memory_order_acquire)) {
        const std::lock_guard<std::mutex> lock(g_proto_mutex);
        audio_pending=g_proto.phase()==proto::Phase::pending_menu;
        if(audio_pending)
            pending_at=g_proto_pending_at.load(std::memory_order_relaxed);
    }
#endif
    if(!intro && !audio_pending) {
        poll_intro_landing();
#ifdef RAYMAN2FIX_BUNDLED_SDL3
        // Independent read/merge snapshot refresh; does not run audio or
        // native level changes outside the pre-existing fallback scopes.
        poll_sdl3_native();
#endif
        return result;
    }
    const DWORD current_tid=GetCurrentThreadId();
    const DWORD camera_tid=g_game_camera_thread_id.load(
        std::memory_order_acquire);
    const bool same_thread=camera_tid!=0u && current_tid==camera_tid;
    const bool permitted=r2fix::should_poll_game_frame_flip(
        intro,audio_pending,camera_tid!=0u,same_thread);
    if(permitted)
        poll_game_render_events(r2fix::RenderPollSource::FrameFlip);
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
    // Log at most once per pending ESC generation, AFTER the possible
    // native music resume. Never forward a synthetic audio command
    // or allow a foreign thread to bypass RenderPollGate.
    if(audio_pending && pending_at && g_log &&
       g_last_esc_flip_reported_pending_at.exchange(
           pending_at,std::memory_order_acq_rel)!=pending_at) {
        char line[255]{};
        std::snprintf(line,sizeof(line),
            "RUNTIME-ESC-FLIP: stage=pending-frame-flip "
            "same_camera_thread=%u camera_seen=%u "
            "requested_poll=%u (post-original game flip; "
            "audio identity and thread guards unchanged)",
            unsigned(same_thread),unsigned(camera_tid!=0u),
            unsigned(permitted));
        log_line(line);
    }
#endif
    return result;
}

struct PollAfterNativeDraw {
    r2fix::RenderPollSource source;
    ~PollAfterNativeDraw() { poll_game_render_events(source); }
};

void __cdecl camera_hor_plus(void* device, void* viewport, void* camera) {
    const DWORD now=GetTickCount();
    g_game_camera_thread_id.store(GetCurrentThreadId(),
                                   std::memory_order_release);
    g_last_camera_tick.store(now,std::memory_order_release);
    // The engine has a separate screen-world 3D camera for overlay
    // actors, including dialogue glyph geometry. Preserve its NATIVE
    // 4:3 projection. Hor+ is exclusively for other 3D world cameras.
    void* screen_camera=nullptr;
    if (g_screen_camera_slot)
        std::memcpy(&screen_camera,
            reinterpret_cast<const void*>(g_screen_camera_slot),
            sizeof(screen_camera));
    const auto observed_role=r2fix::classify_render_camera(
        camera,screen_camera);
    g_last_adjusted_camera_role=observed_role;
    g_camera_adjust_calls[static_cast<unsigned>(observed_role)]
        .fetch_add(1,std::memory_order_relaxed);
    const bool native_ui=observed_role==
        r2fix::RenderCameraRole::ScreenWorld;
    if (camera && native_ui) {
        if (!g_native_ui_camera_seen.exchange(true,
                                  std::memory_order_relaxed)) {
            const auto* bytes=static_cast<const unsigned char*>(camera);
            float ax=0.0f,ay=0.0f;
            std::memcpy(&ax,bytes+kAlphaXOffset,sizeof(ax));
            std::memcpy(&ay,bytes+kAlphaYOffset,sizeof(ay));
            char line[180]{};
            std::snprintf(line,sizeof(line),
                "RUNTIME-FOV: native 4:3 screen-world camera preserved alphaX=%.3f alphaY=%.3f (Hor+ bypass)",
                double(ax),double(ay));
            log_line(line);
        }
    } else if (camera && g_aspect > 1.334f) {
        auto* bytes=static_cast<unsigned char*>(camera);
        float ay=0.0f,ax=0.0f;
        std::memcpy(&ay,bytes+kAlphaYOffset,sizeof(ay));
        std::memcpy(&ax,bytes+kAlphaXOffset,sizeof(ax));
        const float wide=r2fix::projection_alpha_x(
            ax,ay,g_aspect,false);
        if (valid_angle(wide) && wide!=ax) {
            std::memcpy(bytes+kAlphaXOffset,&wide,sizeof(wide));
            if (!g_world_camera_seen.exchange(true,
                                   std::memory_order_relaxed))
                log_line("RUNTIME-FOV: Hor+ enabled for world cameras; UI screen camera excluded");
        }
    }
    // Screen-world objects, including dialogue letters and the blue
    // continuation arrow, are projected through a separate viewport.
    // The original GLI viewport spans the entire output even when the
    // special camera itself retains its native FOV. Use the same
    // centered 4:3 horizontal transform as the 2D HUD renderer.
    // 0x4228D0 hands 0x422AB0 a 0x70-byte STACK-LOCAL copy of the
    // native viewport. Modify ONLY an extra local shadow here, and
    // let the untouched original routine produce the projection.
    // Native offsets: height +0x08, width +0x0C, X +0x58, Y +0x5C.
    void* projection_viewport=viewport;
    alignas(4) std::uint8_t ui_projection[0x70]{};
    // When the four original source conversions and the native actor
    // extents are corrected at their OWNER, keeping the screen-world
    // viewport native avoids an inverse-projection double transform.
    // Preserve the previous viewport path as a fallback if the guarded
    // source patch is unavailable for any reason.
    if(native_ui && viewport && g_hud_scale<0.9999f &&
       !g_overlay_source_patch_enabled.load(std::memory_order_acquire)) {
        const auto rect=r2fix::read_native_screen_viewport(viewport);
        r2fix::ScreenWorldViewport centered{};
        if(r2fix::center_screen_world_viewport(
              rect,g_hud_scale,centered)) {
            std::memcpy(ui_projection,viewport,sizeof(ui_projection));
            r2fix::write_centered_native_viewport(ui_projection,centered);
            projection_viewport=ui_projection;
            if(!g_ui_viewport_adjusted.exchange(
                    true,std::memory_order_relaxed)) {
                char message[224]{};
                std::snprintf(message,sizeof(message),
                    "RUNTIME-VIEWPORT: screen-world 4:3 centered native_width=%d native_x=%d projected_width=%d projected_x=%d height=%d (stack-only projection)",
                    int(rect.width),int(rect.left),int(centered.width),
                    int(centered.left),int(rect.height));
                log_line(message);
            }
        } else if(!g_ui_viewport_rejected.exchange(
                    true,std::memory_order_relaxed)) {
            char message[200]{};
            std::snprintf(message,sizeof(message),
                "RUNTIME-VIEWPORT: screen-world geometry rejected width=%d height=%d x=%d y=%d (native projection retained)",
                int(rect.width),int(rect.height),int(rect.left),
                int(rect.top));
            log_line(message);
        }
    }
    g_original(device, projection_viewport, camera);
    // The camera remains the preferred event source. In 4:3 native
    // 2D/viewport callbacks take over only if this camera stops firing.
    poll_game_render_events(r2fix::RenderPollSource::Camera);
}
Native2DProducer classify_native_2d_producer(const void* retaddr) {
    // Literal *return* addresses after the verified game callsites:
    // 0x4664D4: JFFTXT_vDrawString -> 0x4664D9 (font glyphs);
    // 0x460653: primary image renderer -> 0x460658.
    // 0x4606DF/0x460743/0x46076D: CLIPPED screen-image fragments
    // -> 0x4606E4/0x460748/0x460772. All belong to UI images.
    // 0x429876: GLI_vDisplayFrame -> 0x42987B (frames).
    const auto* module=reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    const auto addr=reinterpret_cast<std::uintptr_t>(retaddr);
    const auto base=reinterpret_cast<std::uintptr_t>(module);
    if (module && addr>=base) {
        switch (addr-base) {
            case 0x664D9: return Native2DProducer::Glyph;
            case 0x60658:
            case 0x606E4:
            case 0x60748:
            case 0x60772:
                return Native2DProducer::ScreenImage;
            case 0x2987B: return Native2DProducer::Frame;
            default: break;
        }
    }
    return Native2DProducer::Other;
}

void record_bottom_2d_geometry(unsigned route,
                                float xmin,float ymin,
                                float xmax,float ymax) {
    if (!kResearchProbes) return;
    // We need actual caption/continue-arrow inputs, not the first
    // unrelated top-of-screen HUD glyph or image. Geometry only.
    // These diagnostic screen bands NEVER control rendering behavior.
    if(route>=4 || !std::isfinite(xmin) || !std::isfinite(xmax) ||
       !std::isfinite(ymin) || !std::isfinite(ymax) ||
       xmin < -100.0f || xmax > 200.0f ||
       ymin < 72.0f || ymax > 105.0f ||
       ymin > ymax || xmin > xmax)
        return;
    if(route==2 &&
       !g_first_lower_frame_tick.load(std::memory_order_acquire)) {
        // Single synchronous render producer; publish all geometry
        // BEFORE the release-stored frame timestamp.
        g_first_lower_frame_xmin100.store(
            int(std::lround(xmin*100.0f)),std::memory_order_relaxed);
        g_first_lower_frame_xmax100.store(
            int(std::lround(xmax*100.0f)),std::memory_order_relaxed);
        g_first_lower_frame_ymin100.store(
            int(std::lround(ymin*100.0f)),std::memory_order_relaxed);
        g_first_lower_frame_ymax100.store(
            int(std::lround(ymax*100.0f)),std::memory_order_relaxed);
        g_first_lower_frame_tick.store(
            GetTickCount()|1u,std::memory_order_release);
        char event[220]{};
        std::snprintf(event,sizeof(event),
            "RUNTIME-HUD-PANEL-LINK: first_lower_frame x=%.2f..%.2f y=%.2f..%.2f (original native percent; read-only, not verified dialogue identity)",
            double(xmin),double(xmax),double(ymin),double(ymax));
        log_line(event);
    }
    auto& stats=g_native_bottom_2d[route];
    stats.calls.fetch_add(1,std::memory_order_relaxed);
    const int left=static_cast<int>(std::lround(xmin*100.0f));
    const int right=static_cast<int>(std::lround(xmax*100.0f));
    int low=stats.left_min.load(std::memory_order_relaxed);
    while(left<low && !stats.left_min.compare_exchange_weak(
                     low,left,std::memory_order_relaxed)) {}
    int high=stats.right_max.load(std::memory_order_relaxed);
    while(right>high && !stats.right_max.compare_exchange_weak(
                     high,right,std::memory_order_relaxed)) {}
    const unsigned example=stats.examples.fetch_add(
        1,std::memory_order_relaxed);
    if(example<4) {
        const char* source[4]={"glyph","screen-image","frame","other"};
        char log[240]{};
        std::snprintf(log,sizeof(log),
            "RUNTIME-HUD-BOTTOM: sample=%u source=%s x=%.2f..%.2f y=%.2f..%.2f (original percent geometry, read-only)",
            example+1,source[route],double(xmin),double(xmax),
            double(ymin),double(ymax));
        log_line(log);
    }
}
void probe_native_glyph_after_frame(float xmin,float ymin,
                                    float xmax,float ymax) {
    if (!kResearchProbes) return;
    if(g_native_bottom_2d[2].calls.load(
           std::memory_order_relaxed)==0) return;
    const unsigned band=r2fix::native_glyph_y_band(ymin,ymax);
    if(band>=4) return;
    // Compare to the FIRST native lower frame. The shared 4:3 map
    // preserves inclusion relations; if a glyph is already outside
    // in original percent space, shrinking both will not fix it.
    const DWORD first=g_first_lower_frame_tick.load(
        std::memory_order_acquire);
    if(first) {
        const float fx0=float(g_first_lower_frame_xmin100.load(
            std::memory_order_relaxed))/100.0f;
        const float fx1=float(g_first_lower_frame_xmax100.load(
            std::memory_order_relaxed))/100.0f;
        const float fy0=float(g_first_lower_frame_ymin100.load(
            std::memory_order_relaxed))/100.0f;
        const float fy1=float(g_first_lower_frame_ymax100.load(
            std::memory_order_relaxed))/100.0f;
        if(r2fix::native_glyph_overlaps_frame_y(
             ymin,ymax,fy0,fy1)) {
            const unsigned overlap_index=g_frame_overlap_glyphs
                .fetch_add(1,std::memory_order_relaxed);
            if(overlap_index==0) {
                g_first_frame_overlap_glyph_tick.store(
                    GetTickCount()|1u,std::memory_order_release);
                log_line("RUNTIME-HUD-PANEL-LINK: first overlapping native glyph reached; monitor restarts glyph-relative clock (read-only)");
            }
            const bool outside=r2fix::native_glyph_outside_frame_x(
                xmin,xmax,fx0,fx1);
            if(outside) {
                g_frame_overlap_outside_x.fetch_add(
                    1,std::memory_order_relaxed);
                const unsigned outside_sample=
                    g_frame_overlap_outside_examples.fetch_add(
                    1,std::memory_order_relaxed);
                if(outside_sample<4 && g_log) {
                    char geometry[255]{};
                    std::snprintf(geometry,sizeof(geometry),
                        "RUNTIME-HUD-PANEL-LINK: outside_frame sample=%u side=%s glyph_x=%.2f..%.2f frame_x=%.2f..%.2f glyph_y=%.2f..%.2f (original percent; read-only)",
                        outside_sample+1,
                        xmin<fx0 && xmax>fx1 ? "both" :
                        xmin<fx0 ? "left" : "right",
                        double(xmin),double(xmax),double(fx0),
                        double(fx1),double(ymin),double(ymax));
                    log_line(geometry);
                }
            }
            const int left=int(std::lround(xmin*100.0f));
            const int right=int(std::lround(xmax*100.0f));
            int old=g_frame_overlap_min_x100.load(
                std::memory_order_relaxed);
            while(left<old && !g_frame_overlap_min_x100.compare_exchange_weak(
                  old,left,std::memory_order_relaxed)) {}
            old=g_frame_overlap_max_x100.load(std::memory_order_relaxed);
            while(right>old && !g_frame_overlap_max_x100.compare_exchange_weak(
                  old,right,std::memory_order_relaxed)) {}
            const unsigned sample=g_frame_overlap_examples.fetch_add(
                1,std::memory_order_relaxed);
            // Capture whole text runs even when the user quits before
            // a wall-clock checkpoint. These are cumulative call counts,
            // not characters, strings, words, or identified dialogue.
            const unsigned nth=sample+1;
            if(g_log && (nth==16 || nth==64 || nth==256 ||
                         nth==1024 || nth==4096)) {
                char progress[248]{};
                std::snprintf(progress,sizeof(progress),
                    "RUNTIME-HUD-PANEL-LINK: glyph_milestone=%u x_min=%.2f x_max=%.2f frame_x=%.2f..%.2f outside_count=%u (native percent; read-only)",
                    nth,
                    double(g_frame_overlap_min_x100.load(
                        std::memory_order_relaxed))/100.0,
                    double(g_frame_overlap_max_x100.load(
                        std::memory_order_relaxed))/100.0,
                    double(fx0),double(fx1),
                    g_frame_overlap_outside_x.load(
                        std::memory_order_relaxed));
                log_line(progress);
            }
            if(sample<4 && g_log) {
                char line[220]{};
                std::snprintf(line,sizeof(line),
                    "RUNTIME-HUD-PANEL-LINK: overlapping_glyph sample=%u original_x=%.2f..%.2f original_y=%.2f..%.2f outside_frame_x=%u (read-only)",
                    sample+1,double(xmin),double(xmax),
                    double(ymin),double(ymax),unsigned(outside));
                log_line(line);
            }
        }
    }
    g_postframe_glyph_y_counts[band].fetch_add(
        1,std::memory_order_relaxed);
    const unsigned sample=g_postframe_glyph_y_examples[band]
        .fetch_add(1,std::memory_order_relaxed);
    if(sample>=2 || !g_log) return;
    char message[220]{};
    std::snprintf(message,sizeof(message),
        "RUNTIME-HUD-GLYPH-BANDS: sample=%u y_band=%u original_x=%.2f..%.2f original_y=%.2f..%.2f (native percent; after first bottom frame; read-only)",
        sample+1,band,double(xmin),double(xmax),
        double(ymin),double(ymax));
    log_line(message);
}

void __cdecl native_2d_percent_sprite(void* viewport,
           float xmin,float ymin,float xmax,float ymax,void* material) {
    g_last_native_2d_tick.store(GetTickCount(),std::memory_order_relaxed);
    // The old 4:3 menu logs show 2D drawing still arrives every ~17ms
    // when the camera has been absent for 20+ seconds. Poll AFTER the
    // original draw/early return, not while the game has its GLI state.
    PollAfterNativeDraw poll_after{
        r2fix::RenderPollSource::Native2D};
    // This exact native entry is reached by:
    // - JFFTXT_vDrawString's per-character quads (VA 0x4664D4),
    // - the screen-image pass (VA 0x460653), and
    // - GLI_vDisplayFrame's panel rectangles (VA 0x429876).
    // The arguments are in PERCENT, 0..100 (multiplied by 0.01
    // inside GLI), not in the 1000-unit text descriptor system.
    // Transform X once *before* these routes diverge into different
    // driver callbacks. No Y/font/text/asset changes and no 3D.
    const auto original=g_original_2d_sprite;
    if(!original)return;
    // The original six-argument x86 ABI was checked with objdump.
    // Record separately which native producer actually reaches this
    // detour, and its ORIGINAL screen-space percent/viewport values.
    // Do not ever log glyph text, texture names or raw memory pointers.
    const auto producer=classify_native_2d_producer(
            _ReturnAddress());
    const unsigned route=static_cast<unsigned>(producer);
    struct MurfyDrawScope {
        bool previous;
        explicit MurfyDrawScope(bool value) noexcept:previous(g_murfy_native_glyph_draw) {
            g_murfy_native_glyph_draw=value;
        }
        ~MurfyDrawScope(){g_murfy_native_glyph_draw=previous;}
    };
    static const bool murfy_draw_probe=[] {
        wchar_t value[4]{};
        return GetEnvironmentVariableW(L"RAYMAN2FIX_MURFY_GLYPH_PROBE",value,4)==1 && value[0]==L'7';
    }();
    bool murfy_draw=false;
#ifdef RAYMAN2FIX_BUNDLED_SDL3
    if(murfy_draw_probe && producer==Native2DProducer::Glyph) {
        const auto device=g_murfy_prompt_device.load(std::memory_order_acquire);
        murfy_draw=device==1u || device==2u;
    }
#endif
    const MurfyDrawScope murfy_scope(murfy_draw);
    g_native_2d_producers[route].fetch_add(
        1,std::memory_order_relaxed);
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE
    // Exact source identity: return RVA 0x664D9 belongs only to
    // JFFTXT_vDrawString glyphs. Keep the native VIDEO heading in its
    // known top title band, preserving its animated original artwork.
    // The position exception applies only to an authenticated VIDEO
    // page after the owned LFB panel rendered, never normal-3/Options.
    // Our own page text is rasterized into Glide's LFB and never
    // passes through this native glyph producer.
#ifdef RAYMAN2FIX_BUNDLED_SDL3
    if(producer==Native2DProducer::Glyph && controller_info_owns_page()) {
        // Reuse the verified native title band; never affect other pages.
        const float original_ymin=ymin,original_ymax=ymax;
        const bool title=r2fix::pad_info_native_title(g_controller_drawn_scope==2,xmin,ymin,xmax,ymax);
        static unsigned accepted[2]{},rejected[2]{};
        auto& count=title?accepted[g_controller_drawn_scope-1]:rejected[g_controller_drawn_scope-1];
        if(g_log&&count<12u) {
            ++count;
            char msg[200]{};
            std::snprintf(msg,sizeof(msg),"RUNTIME-CONTROLLER-MENU: native-glyph scope=%d title=%u x=%.2f..%.2f y=%.2f..%.2f",
                g_controller_drawn_scope,unsigned(title),double(xmin),double(xmax),double(original_ymin),double(original_ymax));
            log_line(msg);
        }
        if(!title)return;
    }
#endif
    if(producer==Native2DProducer::Glyph &&
       r2fix::standalone_video_page_filter_native_glyphs(
           xmin,ymin,xmax,ymax)) {
        static std::atomic<bool> reported{false};
        if(!reported.exchange(true,std::memory_order_relaxed))
            log_line("RUNTIME-STANDALONE-VIDEO: source-glyph-suppressed=1 source=JFFTXT-vDrawString verified-return-rva=0x664D9 scope=own-page-only butterfly=untouched");
        return;
    }
#endif
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE
    // Exact two source-identified ScreenImage halves of the native
    // retired brightness gauge. This filter already works in MENU;
    // additionally apply its verified 60..90 x 85..90 source geometry
    // while the authenticated in-game Pause VIDEO page is drawn.
    // No rounded region masks or 3D actor filtering.
    // The owner observed the two source-authenticated ScreenImage halves
    // surviving ESC -> resume. The HUD renderer still submits them after
    // normal9/reflex2 has gone away. The latch is armed only by an actual
    // verified Pause VIDEO frame (not by mere menu entry), and the match
    // stays exact; unrelated textures, glyphs and world sprites pass.
    if(producer==Native2DProducer::ScreenImage &&
       r2fix::readonly_video_brightness_meter_quad(
           r2fix::standalone_video_page_pause_render_ready() ||
           r2fix::standalone_video_page_suppress_leaked_gauge(),
           route,{xmin,ymin,xmax,ymax})) {
        const bool returned_to_game=
            !r2fix::standalone_video_page_pause_render_ready();
        static std::atomic<bool> once_in_menu{false};
        static std::atomic<bool> once_after_menu{false};
        auto& marker=returned_to_game?once_after_menu:once_in_menu;
        if(!marker.exchange(true,std::memory_order_relaxed))
            log_line(returned_to_game?
                "RUNTIME-PAUSE-VIDEO-PAGE: leaked-brightness-gauge-suppressed=1 source=ScreenImage exact-halves=60..90/85..90 state=after-verified-pause-video gameplay-HUD=untouched":
                "RUNTIME-PAUSE-VIDEO-PAGE: native-brightness-gauge-suppressed=1 source=ScreenImage exact-halves=60..90/85..90 scene=verified-normal9/reflex2");
        return;
    }
#endif
#if defined(RAYMAN2FIX_GRAPHICS_INFO_PROTO) && RAYMAN2FIX_GRAPHICS_INFO_PROTO
    // SOURCE-SCOPED only: the original two screen-image rectangles
    // of the obsolete brightness meter. Never filter generic quads
    // by screen position, or the original animated 3D butterfly.
    if(r2fix::suppress_readonly_video_brightness_meter(
           route,xmin,ymin,xmax,ymax))return;
#endif
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE
    // The owner observed a horizontal gold/magenta bar that persists
    // in gameplay AFTER exiting the Pause VIDEO page. The legacy exact
    // brightness-gauge filter does not see it. Identify its native
    // producer and actual percentages before changing any cleanup.
    // Never suppress unknown sound/health/camera UI by geometry.
    if(r2fix::post_pause_ui_bar_probe(
        r2fix::standalone_video_page_suppress_leaked_gauge(),
        r2fix::standalone_video_page_pause_is_drawn(),
        unsigned(producer),route,xmin,ymin,xmax,ymax)) {
        static std::atomic<unsigned> samples{0};
        static std::atomic<DWORD> previous{0};
        const DWORD now=GetTickCount();
        DWORD last=previous.load(std::memory_order_relaxed);
        if(DWORD(now-last)>=350u &&
           samples.load(std::memory_order_relaxed)<16u &&
           previous.compare_exchange_strong(
               last,now,
               std::memory_order_relaxed)) {
            const unsigned sample=samples.fetch_add(
                1u,std::memory_order_relaxed)+1u;
            if(sample<=16u) {
                char msg[280]{};
                std::snprintf(msg,sizeof(msg),
                    "RUNTIME-PAUSE-UI-BAR-PROBE: sample=%u producer=%u route=%u x=%.2f..%.2f y=%.2f..%.2f screen-bar-candidate=1 passive=1",
                    sample,unsigned(producer),route,
                    double(xmin),double(xmax),double(ymin),double(ymax));
                log_line(msg);
            }
        }
    }
#endif
    record_bottom_2d_geometry(route,xmin,ymin,xmax,ymax);
    if(route==0u)
        probe_native_glyph_after_frame(xmin,ymin,xmax,ymax);
    // Observe GLI edge shapes from all non-glyph producers, not only the
    // Frame source that the opt-in suppression actually authorizes.
    // Geometry is NOT proof of a black material or a cutscene.
    if(g_remove_cinematic_bars &&
       producer!=Native2DProducer::Glyph) {
        const auto edge=r2fix::cinematic_edge_candidate(xmin,ymin,xmax,ymax);
        const auto known=r2fix::black_frame_kind(xmin,ymin,xmax,ymax);
        if(edge!=r2fix::CinematicEdgeCandidate::None &&
           known!=r2fix::BlackFrameKind::DialogueBackdrop) {
            const unsigned band=edge==r2fix::CinematicEdgeCandidate::Upper ? 0u : 1u;
            g_cinematic_edge_counts[route][band].fetch_add(
                1,std::memory_order_relaxed);
            const DWORD started=g_native_2d_probe_start_ms.load(
                std::memory_order_relaxed);
            const bool later=started && GetTickCount()-started>=25000;
            const unsigned index=route*2u+band+(later ? 8u:0u);
            const unsigned sample=g_cinematic_edge_examples[index].fetch_add(
                1,std::memory_order_relaxed);
            if(sample<2u) {
                const char* names[4]={"glyph","screen-image","frame","other"};
                char message[280]{};
                std::snprintf(message,sizeof(message),
                    "RUNTIME-CINEMATIC-SOURCE: phase=%s route=%s edge=%s sample=%u x=%.2f..%.2f y=%.2f..%.2f kind=%u (read-only; material and cinematic ownership unknown)",
                    later?"after25s":"before25s",names[route],
                    band==0u?"upper":"lower",sample+1u,
                    double(xmin),double(xmax),double(ymin),double(ymax),
                    unsigned(known));
                log_line(message);
            }
        }
    }
    // Opt-in only. The EXACT approved native return site distinguishes
    // GLI_vDisplayFrame from font glyphs, UI images and world sprites.
    // Discard the selected source quad BEFORE the downstream draw; leave
    // glyphs and other layers in their original order and geometry.
    if((g_remove_dialogue_backgrounds || g_remove_cinematic_bars) &&
       producer==Native2DProducer::Frame) {
        const auto kind=r2fix::black_frame_kind(xmin,ymin,xmax,ymax);
        const bool map_single=r2fix::map_single_line_dialogue(
            g_current_level && _stricmp(g_current_level,"mapmonde")==0,
            true,xmin,ymin,xmax,ymax);
        if((kind==r2fix::BlackFrameKind::DialogueBackdrop || map_single) &&
           g_remove_dialogue_backgrounds) {
            if(map_single) {
                static bool reported=false;
                if(!reported) {
                    reported=true;
                    log_line("RUNTIME-FRAMES: suppressing Mapmonde single-line dialogue backdrop x=14..94 y=64.3..70.7");
                }
            }
            if(g_hidden_dialogue_frames.fetch_add(1,std::memory_order_relaxed)==0)
                log_line("RUNTIME-FRAMES: suppressing verified GLI dialogue backdrop quads (opt-in; source-frame geometry)");
            return;
        }
        if(kind==r2fix::BlackFrameKind::CinematicLetterbox &&
           g_remove_cinematic_bars) {
            if(g_hidden_cinematic_bars.fetch_add(1,std::memory_order_relaxed)==0)
                log_line("RUNTIME-FRAMES: suppressing verified GLI screen-edge letterbox quads (opt-in; source-frame geometry)");
            return;
        }
    }
    const DWORD started=g_native_2d_probe_start_ms.load(
        std::memory_order_acquire);
    const DWORD elapsed=started ? GetTickCount()-started : 0;
    // Record the first call of each source early and after the 25s
    // Learn_10 natural cinematic. At most eight geometry-only lines.
    const unsigned sample_bit=1u<<(route+(elapsed>=25000 ? 4u:0u));
    if(!(g_native_2d_geometry_samples_mask.fetch_or(
                sample_bit,std::memory_order_relaxed)&sample_bit) &&
       viewport) {
        const char* names[4]={"glyph","screen-image","frame","other"};
        // The original GLI_vDraw2DSpriteWithPercent reads the native
        // viewport width at +0x0C and height at +0x08 itself.
        std::int32_t width=0,height=0;
        const auto* bytes=static_cast<const BYTE*>(viewport);
        std::memcpy(&height,bytes+0x08,sizeof(height));
        std::memcpy(&width,bytes+0x0C,sizeof(width));
        char sample[286]{};
        std::snprintf(sample,sizeof(sample),
            "RUNTIME-HUD-ROUTE: source=%s period=%s viewport_width=%d viewport_height=%d x_min=%.2f x_max=%.2f y_min=%.2f y_max=%.2f (input percents; no memory addresses)",
            names[route],elapsed>=25000 ? "after25s":"early",
            int(width),int(height),double(xmin),double(xmax),
            double(ymin),double(ymax));
        log_line(sample);
    }
#if defined(RAYMAN2FIX_GRAPHICS_INFO_PROTO) && RAYMAN2FIX_GRAPHICS_INFO_PROTO
    // Experimental Resolution page only: position existing native font
    // glyph quads into a regular 4:3-safe information grid. Non-glyph
    // producers (including the brightness bar) remain untouched.
    bool information_glyph=false;
    unsigned information_source_row=0u;
    if(producer==Native2DProducer::Glyph) {
        // The parent Options page shares the normal-3 controller phase
        // with the VIDEO transition, so its glyph bands overlap the
        // old resolution choice bands. Never discard font glyphs here
        // based on coordinates: owner screenshot 11:18 showed only
        // fragments of SOUND, CONTROLS and LANGUAGE. The video-only
        // read-only renderer is activated later, in verified normal-5.
        // The game may keep glyphs built with VIDEO information strings
        // after localization pointers are restored. Only in the verified
        // native brightness behavior, drop those stale VIDEO choice glyphs
        // before forwarding to GLI. The butterfly is not a font producer.
        if(r2fix::suppress_cached_native_graphics_info_glyph(
                xmin,ymin,xmax,ymax))return;
        const auto source_quad=r2fix::GraphicsInfoQuad{
            xmin,ymin,xmax,ymax};
        information_source_row=r2fix::graphics_info_source_row(source_quad);
        information_glyph=
            r2fix::remap_native_graphics_info_glyph(xmin,ymin,xmax,ymax);
        if(!information_glyph)information_source_row=0u;
    } else {
        r2fix::observe_native_graphics_info_non_glyph(
            static_cast<unsigned>(producer),xmin,ymin,xmax,ymax);
    }
#endif
    float left=0.0f,right=0.0f;
    if(g_hud_scale>=0.9999f ||
       !r2fix::center_native_2d_percent(
           xmin,xmax,g_hud_scale,left,right)) {
        if(g_hud_scale<0.9999f &&
           !g_native_2d_invalid_logged.exchange(
               true,std::memory_order_relaxed))
            log_line("RUNTIME-HUD: native 2D input geometry invalid; original percent coordinates retained");
#if defined(RAYMAN2FIX_GRAPHICS_INFO_PROTO) && RAYMAN2FIX_GRAPHICS_INFO_PROTO
        const bool previous_info=g_native_info_remapped_glyph;
        const unsigned previous_source_row=g_native_info_source_row;
        g_native_info_remapped_glyph=information_glyph;
        g_native_info_source_row=information_source_row;
#endif
        original(viewport,xmin,ymin,xmax,ymax,material);
#if defined(RAYMAN2FIX_GRAPHICS_INFO_PROTO) && RAYMAN2FIX_GRAPHICS_INFO_PROTO
        g_native_info_remapped_glyph=previous_info;
        g_native_info_source_row=previous_source_row;
#endif
        return;
    }
    if(r2fix::map_transition_full_width(g_current_level && _stricmp(g_current_level,"mapmonde")==0,
            producer==Native2DProducer::Frame,xmin,ymin,xmax,ymax)) {
        left=xmin;right=xmax; // same source and downstream double-squeeze guard
        static bool reported=false;
        if(!reported){reported=true;log_line("RUNTIME-MAP-TRANSITION: full-width=1 source=GLI-Frame original-material-preserved=1");}
    }
#ifdef RAYMAN2FIX_BUNDLED_SDL3
    // Exact 0..100 screen-space GLI Frames in a verified playable
    // scene include live cinematic fades (seat_10 behavior 0),
    // checkpoint transitions, and death/retry fades. Keep every other
    // native 2D producer on the same centered 4:3 HUD canvas.
    if(r2fix::world_transition_full_width(true,producer==Native2DProducer::Frame,
                                        xmin,ymin,xmax,ymax)) {
        std::uint32_t scene=0;
        const auto context=sdl_native_context(&scene);
        if(scene && context==r2fix::PadContext::gameplay) {
            left=xmin; right=xmax;
            // Report distinct full-screen frame episodes, not each
            // fade-animation draw. No material/actor reads or edits.
            if(g_log) {
                static unsigned reports=0;
                static std::uint32_t prev_scene=0;
                static DWORD last_frame_tick=0;
                const DWORD now=GetTickCount();
                if(reports<32u && (prev_scene!=scene ||
                                   DWORD(now-last_frame_tick)>250u)) {
                    ++reports;
                    char msg[220]{};
                    std::snprintf(msg,sizeof(msg),
                        "RUNTIME-WORLD-TRANSITION: scene=%u full-width=1 source=GLI-Frame original-material-preserved=1 x=%.2f..%.2f y=%.2f..%.2f",
                        unsigned(scene),double(xmin),double(xmax),double(ymin),double(ymax));
                    log_line(msg);
                }
                prev_scene=scene;
                last_frame_tick=now;
            }
        }
    }
#endif
    g_native_2d_calls.fetch_add(1,std::memory_order_relaxed);
    if(!g_native_2d_logged.exchange(true,
                                     std::memory_order_relaxed))
        log_line("RUNTIME-HUD: native 2D percent canvas centered 4:3 (shared font/image/frame entry; downstream double-scaling bypassed)");
    const unsigned previous_route=g_current_native_route;
    const float prev_input_l=g_native_input_left;
    const float prev_input_r=g_native_input_right;
    const float prev_mapped_l=g_native_mapped_left;
    const float prev_mapped_r=g_native_mapped_right;
    g_current_native_route=route;
    g_native_input_left=xmin;
    g_native_input_right=xmax;
    g_native_mapped_left=left;
    g_native_mapped_right=right;
    ++g_native_2d_call_depth;
#if defined(RAYMAN2FIX_GRAPHICS_INFO_PROTO) && RAYMAN2FIX_GRAPHICS_INFO_PROTO
    const bool previous_info=g_native_info_remapped_glyph;
    const unsigned previous_source_row=g_native_info_source_row;
    g_native_info_remapped_glyph=information_glyph;
    g_native_info_source_row=information_source_row;
#endif
    original(viewport,left,ymin,right,ymax,material);
#if defined(RAYMAN2FIX_GRAPHICS_INFO_PROTO) && RAYMAN2FIX_GRAPHICS_INFO_PROTO
    g_native_info_remapped_glyph=previous_info;
    g_native_info_source_row=previous_source_row;
#endif
    --g_native_2d_call_depth;
    g_current_native_route=previous_route;
    g_native_input_left=prev_input_l;
    g_native_input_right=prev_input_r;
    g_native_mapped_left=prev_mapped_l;
    g_native_mapped_right=prev_mapped_r;
}

void write_jump(BYTE* at, const void* destination) {
    at[0] = 0xE9;  // JMP rel32
    const uintptr_t after = reinterpret_cast<uintptr_t>(at + 5);
    const uintptr_t dest = reinterpret_cast<uintptr_t>(destination);
    const std::uint32_t relative = static_cast<std::uint32_t>(dest - after);
    std::memcpy(at + 1, &relative, sizeof(relative));
}
// Common, edition-verified native inverse 2D->3D screen-position
// conversion. All four original CD xrefs pass the secondary viewport:
// 0x4711F6 (script 409), 0x47189B (other actor setup),
// 0x475C53 and 0x475C8E (TextSuperImposed-native text).
// This changes only normalized screen X, not world 3D geometry.
void __cdecl centered_native_screen_to_vertex(
        void* viewport,void* out_vertex,float x,float y,float depth) {
    const auto original=g_original_screen_to_vertex;
    if(!original)return;
    g_overlay_source_entry_calls.fetch_add(1u,std::memory_order_relaxed);
    if(g_overlay_source_patch_enabled.load(std::memory_order_acquire) &&
       viewport==g_approved_overlay_viewport) {
        g_overlay_source_ui_calls.fetch_add(1u,std::memory_order_relaxed);
        float centered=0.0f;
        if(r2fix::center_normalized_superimposed_x(
                    x,g_hud_scale,centered)) {
            const float before=x;
            x=centered;
            g_overlay_source_corrected_calls.fetch_add(
                1u,std::memory_order_relaxed);
            const std::uintptr_t original_base=
                reinterpret_cast<std::uintptr_t>(
                    g_approved_overlay_viewport)-kNativeUiViewportRva;
            const std::uintptr_t ret=
                reinterpret_cast<std::uintptr_t>(_ReturnAddress());
            const std::uint32_t return_rva=ret>=original_base &&
                ret-original_base<=0xFFFFFFFFu ?
                static_cast<std::uint32_t>(ret-original_base) : 0u;
            unsigned route=4u;
            switch(return_rva) {
                case 0x711FBu: route=0u;break; // procedure 409
                case 0x718A0u: route=1u;break; // independent actor
                case 0x75C58u: route=2u;break; // text path A
                case 0x75C93u: route=3u;break; // text path B
                default:break;
            }
            g_overlay_source_routes[route].fetch_add(
                1u,std::memory_order_relaxed);
            const bool after_frame=g_first_lower_frame_tick.load(
                std::memory_order_acquire)!=0;
            if(after_frame) {
                g_overlay_source_routes_after_frame[route].fetch_add(
                    1u,std::memory_order_relaxed);
                g_overlay_source_after_frame.fetch_add(
                    1u,std::memory_order_relaxed);
                if(g_first_frame_overlap_glyph_tick.load(
                        std::memory_order_acquire)!=0) {
                    g_overlay_source_after_glyph.fetch_add(
                        1u,std::memory_order_relaxed);
                }
            }
            // One or two first examples per phase, not per frame or actor.
            // Only normalized numbers, never raw pointers or game text.
            auto& samples=after_frame ? g_overlay_source_samples_after :
                                        g_overlay_source_samples_before;
            if(g_log && samples.fetch_add(
                         1u,std::memory_order_relaxed)<2u) {
                char msg[248]{};
                const char* owners[]={
                    "script409","other-actor","native-text-a",
                    "native-text-b","unknown"
                };
                std::snprintf(msg,sizeof(msg),
                    "RUNTIME-OVERLAY-SOURCE: sample phase=%s route=%s caller_rva=0x%06X x_original=%.5f x_centered=%.5f y=%.5f depth=%.5f (approved UI viewport, no object identity)",
                    after_frame?"after-panel":"before-panel",
                    owners[route],unsigned(return_rva),
                    double(before),double(centered),
                    double(y),double(depth));
                log_line(msg);
            }
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE
            // This is the engine's approved native 2D->3D conversion
            // for Menu.sna/Fix.sna superimposed actors, not a global
            // vertex or world camera hook. Adjust the lower native
            // ESC companion only while normal9/reflex2 has drawn the
            // owned informational VIDEO panel. Other menus and all
            // world rendering retain their original source geometry.
            const float original_y=y;
#ifdef RAYMAN2FIX_BUNDLED_SDL3
            const int controller_scope=controller_info_scope();
            // Both CONTROL pages use their authenticated native script
            // destinations. Never alter companion geometry here.
            constexpr bool companion_aligned=false;
            if(g_log && route<=1u) {
                // Use the previously displayed page only for tracing a scope
                // mismatch, never as permission to alter native geometry.
                const int trace_scope=controller_scope?controller_scope:g_controller_drawn_scope;
                if(trace_scope==1 || trace_scope==2) {
                    auto& trace=g_controller_companion_trace[trace_scope-1];
                    auto& count=companion_aligned?trace.accepted:trace.rejected;
                    ++count;
                    if(controller_scope!=trace_scope)++trace.scope_mismatch;
                    if(count<=12u) {
                        char msg[280]{};
                        std::snprintf(msg,sizeof(msg),
                            "RUNTIME-CONTROLLER-COMPANION: scope=%s live_scope=%d drawn_scope=%d applied=%u route=%u x=%.5f y=%.5f->%.5f depth=%.5f caller_rva=0x%06X",
                            trace_scope==1?"MENU":"PAUSE",controller_scope,g_controller_drawn_scope,
                            unsigned(companion_aligned),route,double(before),double(original_y),double(y),double(depth),unsigned(return_rva));
                        log_line(msg);
                    }
                }
            }
#endif
            if(r2fix::lift_pause_video_companion(
                r2fix::standalone_video_page_pause_render_ready(),
                viewport==g_approved_overlay_viewport,
                route,before,y,depth)) {
                static std::atomic<bool> reported{false};
                if(!reported.exchange(true,std::memory_order_relaxed)) {
                    char msg[248]{};
                    std::snprintf(msg,sizeof(msg),
                        "RUNTIME-PAUSE-VIDEO-PAGE: native-companion-lift=active source=approved-3d-superimposed-route%u original-y=%.4f aligned-y=%.4f native-gameplay=untouched",
                        route,double(original_y),double(y));
                    log_line(msg);
                }
            }
            // Original pause UI text is a 3D TextSuperImposed object,
            // not the JFFTXT 2D glyph path. The latter was already
            // suppressed but still left SON/CONTROLES behind the panel.
            // Use ONLY approved native callers 0x75C58/0x75C93,
            // approved UI viewport and verified drawn Pause VIDEO state.
            // Preserve the VIDEO title row and animated 3D butterfly.
            if(r2fix::pause_video_hide_obsolete_native_text(
                r2fix::standalone_video_page_pause_render_ready(),
                viewport==g_approved_overlay_viewport,route,y)) {
                x+=8.0f; // shift original 3D text well outside viewport
                static std::atomic<bool> reported{false};
                if(!reported.exchange(true,std::memory_order_relaxed))
                    log_line("RUNTIME-PAUSE-VIDEO-PAGE: native-3d-text-filter=active source=approved-TextSuperImposed-path-A-or-B only-body-band=1 native-title=preserved game-actors=untouched");
            }
#endif
        }
    }
    original(viewport,out_vertex,x,y,depth);
}

// A startup-only alternative to the earlier viewport adjustment.
// Preflight EVERY original instruction and establish writable pages
// before modifying ANY original engine bytes. The 4 coefficient
// patches relocate only the float operand of a six-byte FLD/FMUL;
// no native code is transplanted and no global original constant
// is changed. The function entry trampoline replays one whole
// six-byte x86 instruction before returning to the original.
void install_approved_overlay_source_patch() {
    if(g_overlay_source_patch_enabled.load(std::memory_order_acquire) ||
       g_hud_scale>1.0f)return;
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if(!base)return;
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<=0 ||
       dos->e_lfanew>=0x1000)return;
    const auto* pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(
        base+dos->e_lfanew);
    if(pe->Signature!=IMAGE_NT_SIGNATURE ||
       pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
       pe->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR32_MAGIC ||
       pe->FileHeader.TimeDateStamp!=kOriginalTimestamp)return;
    if(pe->OptionalHeader.SizeOfImage<kNativeUiViewportRva+0x70u)
        return;
    struct FactorSite {
        std::uint32_t rva;
        BYTE expected[6];
        const float* value;
    };
    const FactorSite factors[]={
        // proc 409 sets actor X and Z uniform matrix extent.
        {0x7122Au,{0xD8,0x0D,0x58,0xCC,0x49,0x00},
            &g_superimposed_actor_extent_coefficient},
        // Independent native superimposed object setup.
        {0x718CFu,{0xD8,0x0D,0x58,0xCC,0x49,0x00},
            &g_superimposed_actor_extent_coefficient},
        // Native text X/Z matrix extents; different input bases.
        {0x75BEFu,{0xD8,0x0D,0xA4,0xCC,0x49,0x00},
            &g_superimposed_text_x_coefficient},
        {0x75BF7u,{0xD8,0x0D,0xA8,0xCC,0x49,0x00},
            &g_superimposed_text_z_coefficient},
    };
    constexpr unsigned kFactorCount=sizeof(factors)/sizeof(factors[0]);
    // Original retail CD x86: FST [edi/esi+0x34], FSTP [edi/esi+0x54].
    // These are the only approved actor-matrix writes modified here.
    struct ActorStoreSite {
        std::uint32_t rva;
        BYTE expected[6];
        bool uses_edi;
    };
    constexpr ActorStoreSite actor_stores[]={
        {0x71230u,{0xD9,0x57,0x34,0xD9,0x5F,0x54},true},
        {0x718D6u,{0xD9,0x56,0x34,0xD9,0x5E,0x54},false}
    };
    constexpr unsigned kActorStoreCount=
        sizeof(actor_stores)/sizeof(actor_stores[0]);
    auto* target=base+kNativeScreenToVertexRva;
    if(pe->OptionalHeader.SizeOfImage<kNativeScreenToVertexRva+
            sizeof(kNativeScreenToVertexExpected) ||
       std::memcmp(target,kNativeScreenToVertexExpected,
                   sizeof(kNativeScreenToVertexExpected))!=0) {
        log_line("RUNTIME-OVERLAY-SOURCE: native GLI screen-position entry unrecognized; original viewport retained");
        return;
    }
    for(const auto& site:factors) {
        if(pe->OptionalHeader.SizeOfImage<site.rva+sizeof(site.expected) ||
           std::memcmp(base+site.rva,site.expected,
                       sizeof(site.expected))!=0) {
            log_line("RUNTIME-OVERLAY-SOURCE: native actor/text extent signature mismatch; original viewport retained");
            return;
        }
    }
    for(const auto& site:actor_stores) {
        if(pe->OptionalHeader.SizeOfImage<site.rva+sizeof(site.expected) ||
           std::memcmp(base+site.rva,site.expected,
                       sizeof(site.expected))!=0) {
            log_line("RUNTIME-OVERLAY-ACTOR: approved matrix stores mismatch; no source hooks installed");
            return;
        }
    }
    if(!r2fix::superimposed_actor_extent_coefficients(
        g_hud_scale,g_superimposed_actor_extent_coefficient,
        g_superimposed_actor_vertical_restoration))return;
    // The screen-X correction remains 4:3-centered; restore the
    // native vertical text size, independently of the monitor aspect.
    if(!r2fix::superimposed_text_extent_coefficients(
        g_hud_scale,g_superimposed_text_x_coefficient,
        g_superimposed_text_z_coefficient))return;

    constexpr std::size_t kEntryBytes=
        sizeof(kNativeScreenToVertexExpected);
    auto* gateway=static_cast<BYTE*>(VirtualAlloc(nullptr,64,
        MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!gateway)return;
    std::memcpy(gateway,target,kEntryBytes);
    write_jump(gateway+kEntryBytes,target+kEntryBytes);
    DWORD ignored=0;
    if(!VirtualProtect(gateway,64,PAGE_EXECUTE_READ,&ignored)) {
        VirtualFree(gateway,0,MEM_RELEASE);
        return;
    }

    // Build the 2 narrowly scoped x86 gateways before patching any
    // original game bytes, and make each executable but not writable.
    // Their entry FPU stack state is exactly the original FST state.
    BYTE* actor_gateways[kActorStoreCount]{};
    auto free_actor_gateways=[&]() {
        for(auto* code:actor_gateways)
            if(code)VirtualFree(code,0,MEM_RELEASE);
    };
    for(unsigned i=0;i<kActorStoreCount;++i) {
        auto* code=static_cast<BYTE*>(VirtualAlloc(
            nullptr,64,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
        if(!code) {
            free_actor_gateways();
            VirtualFree(gateway,0,MEM_RELEASE);
            return;
        }
        actor_gateways[i]=code;
        r2fix::SuperimposedActorStoreGateway instructions{};
        if(!r2fix::make_superimposed_actor_store_gateway(
            actor_stores[i].uses_edi,
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                &g_superimposed_actor_vertical_restoration)),
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(code)),
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                base+actor_stores[i].rva+sizeof(actor_stores[i].expected))),
            instructions)) {
            free_actor_gateways();
            VirtualFree(gateway,0,MEM_RELEASE);
            return;
        }
        std::memcpy(code,instructions.bytes.data(),
                    instructions.bytes.size());
        if(!VirtualProtect(code,64,PAGE_EXECUTE_READ,&ignored)) {
            free_actor_gateways();
            VirtualFree(gateway,0,MEM_RELEASE);
            return;
        }
        FlushInstructionCache(GetCurrentProcess(),code,
                              instructions.bytes.size());
    }
    // All seven original code sites must be writable before *any*
    // original bytes change; refuse partial installation.
    constexpr unsigned kPatchCount=kFactorCount+kActorStoreCount+1;
    BYTE* sites[kPatchCount]{};
    DWORD old_protection[kPatchCount]{};
    for(unsigned i=0;i<kFactorCount;++i)
        sites[i]=base+factors[i].rva;
    for(unsigned i=0;i<kActorStoreCount;++i)
        sites[kFactorCount+i]=base+actor_stores[i].rva;
    sites[kPatchCount-1]=target;
    unsigned writable=0;
    for(;writable<kPatchCount;++writable) {
        if(!VirtualProtect(sites[writable],6,
              PAGE_EXECUTE_READWRITE,&old_protection[writable]))break;
    }
    if(writable<kPatchCount) {
        while(writable>0) {
            --writable;
            VirtualProtect(sites[writable],6,
                old_protection[writable],&ignored);
        }
        free_actor_gateways();
        VirtualFree(gateway,0,MEM_RELEASE);
        log_line("RUNTIME-OVERLAY-SOURCE: cannot prepare all native code sites; no source hooks installed");
        return;
    }
    for(unsigned i=0;i<kFactorCount;++i) {
        const std::uint32_t operand=static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(factors[i].value));
        // x86 FMUL m32real absolute: opcode D8 0D + disp32
        std::memcpy(sites[i]+2,&operand,sizeof(operand));
        FlushInstructionCache(GetCurrentProcess(),sites[i],6);
    }
    for(unsigned i=0;i<kActorStoreCount;++i) {
        write_jump(sites[kFactorCount+i],actor_gateways[i]);
        sites[kFactorCount+i][5]=0x90; // original 6-byte x87 stores
        FlushInstructionCache(GetCurrentProcess(),
            sites[kFactorCount+i],6);
    }
    g_original_screen_to_vertex=
        reinterpret_cast<NativeScreenToVertex>(gateway);
    g_approved_overlay_viewport=base+kNativeUiViewportRva;
    write_jump(target,
        reinterpret_cast<const void*>(&centered_native_screen_to_vertex));
    target[5]=0x90;
    FlushInstructionCache(GetCurrentProcess(),target,6);
    // Reprotect in reverse order, including overlapping code pages.
    for(unsigned i=kPatchCount;i>0;--i) {
        const unsigned idx=i-1;
        VirtualProtect(sites[idx],6,old_protection[idx],&ignored);
    }
    g_overlay_source_patch_enabled.store(true,std::memory_order_release);
    char line[242]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-OVERLAY-SOURCE: CD native source conversion; actor horizontal extents centered 4:3 at scale=%.6f; TextSuperImposed X extent centered, vertical size preserved (no per-level hacks)",
        double(g_hud_scale));
    log_line(line);
    char text_line[230]{};
    std::snprintf(text_line,sizeof(text_line),
        "RUNTIME-CINEMATIC-TEXT: native TextSuperImposed coefficients width=%.8f height=%.8f horiz_scale=%.4f vert_scale=1.0000 (approved 640x480 reference)",
        double(g_superimposed_text_x_coefficient),
        double(g_superimposed_text_z_coefficient),
        double(g_hud_scale));
    log_line(text_line);
    char actor_line[230]{};
    std::snprintf(actor_line,sizeof(actor_line),
        "RUNTIME-OVERLAY-ACTOR: source matrix X scale=%.4f Z vertical restoration=%.4f; 2 approved x86 matrix store gateways installed (no cinematic-specific logic)",
        double(g_hud_scale),
        double(g_superimposed_actor_vertical_restoration));
    log_line(actor_line);
}
// The public GOG Ray2Fix source suggests three superimposed-actor
// code locations. They are NOT approved offsets for this CD executable.
// Inspect only a few bytes from executable PE sections; never hook,
// overwrite or call any candidate. The launcher has already approved
// the exact CD hashes; this runtime verifies its own PE timestamp.
void probe_superimposed_cd_candidates(const BYTE* image,
                                      const IMAGE_NT_HEADERS32* pe) {
    if(!image || !pe || pe->Signature!=IMAGE_NT_SIGNATURE ||
       pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
       pe->FileHeader.TimeDateStamp!=kOriginalTimestamp ||
       pe->FileHeader.NumberOfSections==0 ||
       pe->FileHeader.NumberOfSections>32) return;
    struct Candidate {
        const char* role;
        std::uint32_t rva;
        unsigned bytes;
    };
    constexpr Candidate candidates[]={
        {"gog-superimposed-procedure",0x710C0u,96u},
        {"gog-screen-position",0x75C7Fu,32u},
        {"gog-actor-size",0x75C96u,32u},
        // 5 absolute VA branch destinations for case IDs 409..413.
        {"cd-superimposed-jump-table",0x7135Cu,20u}
    };
    const auto* sections=IMAGE_FIRST_SECTION(pe);
    const std::uint32_t image_bytes=pe->OptionalHeader.SizeOfImage;
    const auto headers_bytes=pe->OptionalHeader.SizeOfHeaders;
    const auto section_offset=reinterpret_cast<std::uintptr_t>(sections)-
        reinterpret_cast<std::uintptr_t>(image);
    const std::uint64_t section_end=
        std::uint64_t(section_offset)+
        std::uint64_t(pe->FileHeader.NumberOfSections)*
        sizeof(IMAGE_SECTION_HEADER);
    if(section_end>headers_bytes || section_end>image_bytes) return;
    for(const auto& c:candidates) {
        bool executable=false;
        if(c.bytes<=96u && c.rva<=image_bytes &&
           c.bytes<=image_bytes-c.rva) {
            for(unsigned i=0;i<pe->FileHeader.NumberOfSections;++i) {
                const auto& sec=sections[i];
                const std::uint64_t start=sec.VirtualAddress;
                const std::uint64_t size=sec.Misc.VirtualSize>
                    sec.SizeOfRawData ? sec.Misc.VirtualSize :
                                       sec.SizeOfRawData;
                const std::uint64_t end=start+size;
                if((sec.Characteristics&IMAGE_SCN_MEM_EXECUTE) &&
                   c.rva>=start && std::uint64_t(c.rva)+c.bytes<=end) {
                    executable=true;
                    break;
                }
            }
        }
        if(!executable) {
            char msg[200]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-OVERLAY-CODE: candidate=%s rva=0x%08X status=not-in-executable-section (GOG reference only; no hook)",
                c.role,unsigned(c.rva));
            log_line(msg);
            continue;
        }
        BYTE sample[96]{};
        SIZE_T read=0;
        if(!ReadProcessMemory(GetCurrentProcess(),image+c.rva,
                              sample,c.bytes,&read) || read!=c.bytes) {
            char msg[180]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-OVERLAY-CODE: candidate=%s rva=0x%08X status=unreadable (no hook)",
                c.role,unsigned(c.rva));
            log_line(msg);
            continue;
        }
        char hex[96u*2u+1u]{};
        constexpr char digits[]="0123456789ABCDEF";
        for(unsigned i=0;i<c.bytes;++i) {
            hex[i*2u]=digits[sample[i]>>4];
            hex[i*2u+1u]=digits[sample[i]&15u];
        }
        char msg[380]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-OVERLAY-CODE: candidate=%s rva=0x%08X bytes=%u hex=%s (GOG reference, CD code read-only; not validated for hooking)",
            c.role,unsigned(c.rva),c.bytes,hex);
        log_line(msg);
        if(c.rva==0x7135Cu) {
            // Decode each CD-native dispatcher branch, but never call
            // it or patch it. The PE must be loaded at its verified
            // preferred image base (all table entries are absolute VAs).
            const std::uintptr_t preferred=
                static_cast<std::uintptr_t>(pe->OptionalHeader.ImageBase);
            for(unsigned i=0;i<5u;++i) {
                std::uint32_t target_va=0;
                std::memcpy(&target_va,sample+4u*i,sizeof(target_va));
                const std::uintptr_t va=target_va;
                if(va<preferred || va-preferred>image_bytes ||
                   image_bytes-(va-preferred)<64u) continue;
                const auto branch_rva=static_cast<std::uint32_t>(
                    va-preferred);
                bool branch_executable=false;
                for(unsigned j=0;j<pe->FileHeader.NumberOfSections;++j) {
                    const auto& sec=sections[j];
                    const std::uint64_t start=sec.VirtualAddress;
                    const std::uint64_t size=sec.Misc.VirtualSize>
                        sec.SizeOfRawData ? sec.Misc.VirtualSize :
                                          sec.SizeOfRawData;
                    if((sec.Characteristics&IMAGE_SCN_MEM_EXECUTE) &&
                       branch_rva>=start &&
                       std::uint64_t(branch_rva)+64u<=start+size) {
                        branch_executable=true;
                        break;
                    }
                }
                if(!branch_executable) continue;
                BYTE opcodes[64]{};
                SIZE_T read_branch=0;
                if(!ReadProcessMemory(GetCurrentProcess(),
                                      image+branch_rva,opcodes,
                                      sizeof(opcodes),&read_branch) ||
                   read_branch!=sizeof(opcodes)) continue;
                char branch_hex[129]{};
                for(unsigned j=0;j<sizeof(opcodes);++j) {
                    branch_hex[j*2u]=digits[opcodes[j]>>4];
                    branch_hex[j*2u+1u]=digits[opcodes[j]&15u];
                }
                char branch_line[265]{};
                std::snprintf(branch_line,sizeof(branch_line),
                    "RUNTIME-OVERLAY-BRANCH: procedure=%u rva=0x%08X bytes=64 hex=%s (approved CD executable; read-only)",
                    409u+i,branch_rva,branch_hex);
                log_line(branch_line);
            }
        }
    }
}

// Runtime-only evidence: the original engine reads procedure id from
// p_stTree[-1].uParam.ulValue, verified by CD disassembly at 0x4710D3
// (mov edi,[ebx-8]). No user-level identifiers or raw pointers logged.
// This captures whether the actor procedure is invoked when the lower
// dialogue panel is visible, without touching scene structures.
void* __cdecl observe_superimposed_proc(void* superobject,void* tree) {
    const auto original=g_original_superimposed_proc;
    if(!original)return nullptr;
    const std::uintptr_t address=reinterpret_cast<std::uintptr_t>(tree);
    std::uint32_t procedure=0;
    if(address>=0x10008u && read_u32(address-8u,procedure)) {
        const unsigned bucket=(procedure>=409u && procedure<=413u) ?
                              procedure-409u : 5u;
        const unsigned seen=g_superimposed_proc_calls[bucket].fetch_add(
                              1,std::memory_order_relaxed);
        const bool after_panel=g_first_lower_frame_tick.load(
                                  std::memory_order_acquire)!=0;
        if(after_panel)g_superimposed_proc_after_frame[bucket].fetch_add(
                           1,std::memory_order_relaxed);
        if(seen<2u && g_log) {
            const unsigned sample=g_superimposed_proc_samples[bucket]
                .fetch_add(1,std::memory_order_relaxed);
            if(sample<2u) {
                char message[230]{};
                std::snprintf(message,sizeof(message),
                    "RUNTIME-OVERLAY-ACTOR: sample=%u procedure=%u bucket=%u after_first_lower_frame=%u (script dispatch; read-only, not arrow identity)",
                    sample+1u,unsigned(procedure),bucket,
                    unsigned(after_panel));
                log_line(message);
            }
        }
    }
    return original(superobject,tree);
}
void install_superimposed_proc_probe() {
    // Called only after validated approved EXE camera detour. The two
    // intercepted instructions are position independent: sub esp,28h;
    // lea eax,[esp+30h]. The trampoline keeps the original ABI.
    auto* module=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if(!module || g_original_superimposed_proc)return;
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<=0 ||
       dos->e_lfanew>=0x1000)return;
    const auto* pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(
        module+dos->e_lfanew);
    if(pe->Signature!=IMAGE_NT_SIGNATURE ||
       pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
       pe->FileHeader.TimeDateStamp!=kOriginalTimestamp ||
       pe->OptionalHeader.SizeOfImage<kSuperimposedProcRva+64)
        return;
    auto* target=module+kSuperimposedProcRva;
    if(std::memcmp(target,kSuperimposedProcExpected,
                   sizeof(kSuperimposedProcExpected))!=0) {
        log_line("RUNTIME-OVERLAY-ACTOR: CD procedure entry pattern unrecognized; probe disabled");
        return;
    }
    auto* gateway=static_cast<BYTE*>(VirtualAlloc(nullptr,64,
        MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!gateway)return;
    std::memcpy(gateway,target,sizeof(kSuperimposedProcExpected));
    write_jump(gateway+sizeof(kSuperimposedProcExpected),
               target+sizeof(kSuperimposedProcExpected));
    DWORD old=0;
    if(!VirtualProtect(gateway,64,PAGE_EXECUTE_READ,&old)) {
        VirtualFree(gateway,0,MEM_RELEASE);return;
    }
    DWORD previous=0;
    if(!VirtualProtect(target,sizeof(kSuperimposedProcExpected),
                       PAGE_EXECUTE_READWRITE,&previous)) {
        VirtualFree(gateway,0,MEM_RELEASE);return;
    }
    g_original_superimposed_proc=
        reinterpret_cast<SuperimposedProc>(gateway);
    write_jump(target,reinterpret_cast<void*>(&observe_superimposed_proc));
    target[5]=target[6]=0x90;
    FlushInstructionCache(GetCurrentProcess(),target,
                          sizeof(kSuperimposedProcExpected));
    DWORD unused=0;
    VirtualProtect(target,sizeof(kSuperimposedProcExpected),previous,&unused);
    log_line("RUNTIME-OVERLAY-ACTOR: approved CD superimposed script dispatcher monitored (procedures 409..413; read-only, no actor or geometry changes)");
}
// Native retail input-options reader. All FILE operations stay in the
// game's own MSVCRT, and name matching stays in its own IPT lookup.
using OptionsFread=std::size_t (__cdecl*)(void*,std::size_t,std::size_t,void*);
using OptionsLookup=void* (__cdecl*)(const char*);
OptionsFread g_options_fread=nullptr;
OptionsLookup g_options_lookup=nullptr;
std::atomic<bool> g_options_first_reported{false};
std::atomic<bool> g_options_error_reported{false};

template<class Find>
r2fix::OptionsReadResult read_options_stream(void* stream,Find find) {
    return r2fix::read_native_options(
        [&](void* dest,std::size_t bytes) {
            return stream && g_options_fread(dest,1,bytes,stream)==bytes;
        },find);
}
r2fix::OptionsBinding find_native_option(const char* name) {
    const auto* entry=static_cast<const BYTE*>(g_options_lookup(name));
    if(!entry)return {};
    BYTE* keywords=nullptr;
    std::memcpy(&keywords,entry+4,sizeof(keywords));
    return {keywords,true};
}

// One-shot opt-in integration diagnostic, not part of ordinary play.
// Same parser and native CRT, private synthetic binding records; one
// separate live lookup checks an unknown name, without exposing native
// storage. Only temporary streams; no game options/save files are opened.
void run_options_stream_selftest() {
    wchar_t enabled[4]{};
    if(!g_log || GetEnvironmentVariableW(L"RAYMAN2FIX_OPTIONS_SELFTEST",enabled,4)!=1 ||
       enabled[0]!=L'1')return;
    const auto crt=GetModuleHandleA("msvcrt.dll");
    if(!crt) {log_line("RUNTIME-OPTIONS-SELFTEST: skipped=crt");return;}
    using Open=void* (__cdecl*)(const wchar_t*,const wchar_t*);
    using Write=std::size_t (__cdecl*)(const void*,std::size_t,std::size_t,void*);
    using Seek=int (__cdecl*)(void*,long,int);
    using Close=int (__cdecl*)(void*);
    const auto open=reinterpret_cast<Open>(GetProcAddress(crt,"_wfopen"));
    const auto write=reinterpret_cast<Write>(GetProcAddress(crt,"fwrite"));
    const auto seek=reinterpret_cast<Seek>(GetProcAddress(crt,"fseek"));
    const auto close=reinterpret_cast<Close>(GetProcAddress(crt,"fclose"));
    if(!open || !write || !seek || !close) {
        log_line("RUNTIME-OPTIONS-SELFTEST: skipped=native-crt-exports");return;
    }
    wchar_t temp_dir[MAX_PATH]{}, temp_file[MAX_PATH]{};
    const DWORD n=GetTempPathW(MAX_PATH,temp_dir);
    if(!n || n>=MAX_PATH || !GetTempFileNameW(temp_dir,L"r2o",0,temp_file)) {
        log_line("RUNTIME-OPTIONS-SELFTEST: skipped=temporary-file");return;
    }
    using S=r2fix::OptionsReadStatus;
    struct Case {
        const char* label;
        BYTE bytes[32];
        unsigned count;
        S expected;
        unsigned applied,key;
        bool native_lookup;
    };
    const Case cases[]={
        {"empty",{255},1,S::complete,0,77,false},
        {"valid",{5,74,117,109,112,0,32,0,255},9,S::complete,1,32,false},
        {"unknown",{8,85,110,107,110,111,119,110,0,255},10,S::unknown_name,0,77,false},
        {"missing-end",{5,74,117,109,112,0,32,0},8,S::short_read,1,32,false},
        {"key-256",{5,74,117,109,112,0,0,1,255},9,S::invalid_key,0,77,false},
        {"truncated-name",{8,85,110,107},4,S::short_read,0,77,false},
        {"truncated-value",{5,74,117,109,112,0,32},7,S::short_read,0,77,false},
        {"native-unknown",{18,82,50,70,73,88,95,78,79,95,83,85,67,72,95,75,69,89,0,255},20,S::unknown_name,0,77,true}
    };
    unsigned passed=0;
    for(const auto& test:cases) {
        BYTE keywords[24]{};
        keywords[0]=6;keywords[1]=0xf0;keywords[8]=77;
        auto* stream=open(temp_file,L"w+b");
        if(!stream) {log_line("RUNTIME-OPTIONS-SELFTEST: blocked=open");break;}
        if(write(test.bytes,1,test.count,stream)!=test.count || seek(stream,0,SEEK_SET)!=0) {
            close(stream);log_line("RUNTIME-OPTIONS-SELFTEST: blocked=write-or-seek");break;
        }
        const auto result=read_options_stream(stream,[&](const char* name)->r2fix::OptionsBinding {
            if(test.native_lookup)return {nullptr,g_options_lookup(name)!=nullptr};
            if(std::strcmp(name,"Jump")==0)return {keywords,true};
            return {};
        });
        const int closed=close(stream);
        const unsigned key=unsigned(keywords[8])|(unsigned(keywords[9])<<8);
        const bool ok=closed==0 && result.status==test.expected &&
            result.applied==test.applied && key==test.key;
        if(ok)++passed;
        char line[256]{};
        std::snprintf(line,sizeof(line),
            "RUNTIME-OPTIONS-SELFTEST: case=%s status=%u applied=%u key=%u ok=%u native_lookup=%u",
            test.label,unsigned(result.status),result.applied,key,unsigned(ok),unsigned(test.native_lookup));
        log_line(line);
    }
    const BOOL deleted=DeleteFileW(temp_file);
    char summary[160]{};
    std::snprintf(summary,sizeof(summary),
        "RUNTIME-OPTIONS-SELFTEST: passed=%u total=%u temporary_deleted=%u game_bindings_untouched=1",
        passed,unsigned(sizeof(cases)/sizeof(cases[0])),unsigned(deleted!=FALSE));
    log_line(summary);
}

unsigned char __cdecl guarded_native_options(void* stream) {
    const auto result=read_options_stream(stream,find_native_option);
    if(!g_options_first_reported.exchange(true)) {
        char msg[160]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-OPTIONS: native-reader-called=1 applied=%u status=%u",
            result.applied,unsigned(result.status));
        log_line(msg);
        // Run only on the game thread, after its first genuine read.
        run_options_stream_selftest();
    }
    if(result.status!=r2fix::OptionsReadStatus::complete &&
       !g_options_error_reported.exchange(true)) {
        char msg[180]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-OPTIONS: invalid-input-list stopped=1 reason=%u retained=%u",
            unsigned(result.status),result.applied);
        log_line(msg);
    }
    // The verified original routine always returns AL=1, and its caller
    // closes the file and validates options. Keep that contract unchanged.
    return 1;
}

void install_native_options_guard() {
    static bool installed=false;
    if(installed)return;
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    // The authenticated CD executable uses absolute x86 operands in the
    // original lookup and parser. Never reuse these RVAs on another image.
    if(reinterpret_cast<std::uintptr_t>(base)!=0x400000u)return;
    const auto* mz=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(mz->e_magic!=IMAGE_DOS_SIGNATURE || mz->e_lfanew<=0 || mz->e_lfanew>=0x1000)return;
    const auto* pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(base+mz->e_lfanew);
    if(pe->Signature!=IMAGE_NT_SIGNATURE || pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
       pe->FileHeader.TimeDateStamp!=kOriginalTimestamp ||
       pe->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR32_MAGIC ||
       pe->OptionalHeader.SizeOfImage!=0x1D7000u) {
        log_line("RUNTIME-OPTIONS: refused=image");return;
    }
    constexpr unsigned parser=0x2EA10u,lookup=0x2E0C0u;
    constexpr BYTE caller[]{0xE8,0x75,0x68,0x02,0x00};
    try {
        r2fix::Sha256 a,b;
        a.update(base+parser,175);b.update(base+lookup,80);
        if(a.finish()!="71693dfdb03461368e1b4943056b75d5647d82a2168ab28227f725fc2ef55c10" ||
           b.finish()!="b9baf69dbedd499c0e0123d703e88d75f8daed1cc47ee0d89c2a36c63179c145" ||
           std::memcmp(base+0x8196u,caller,sizeof(caller))!=0) {
            log_line("RUNTIME-OPTIONS: refused=signature");return;
        }
    } catch(...) {log_line("RUNTIME-OPTIONS: refused=fingerprint");return;}
    // Verify the live import slots; never pass a retail FILE* to fix.dll's CRT.
    const auto crt=GetModuleHandleA("msvcrt.dll");
    FARPROC read=nullptr,compare=nullptr;
    std::memcpy(&read,base+0x9C194u,sizeof(read));
    std::memcpy(&compare,base+0x9C134u,sizeof(compare));
    if(!crt || !read || !compare || read!=GetProcAddress(crt,"fread") ||
       compare!=GetProcAddress(crt,"_stricmp")) {
        log_line("RUNTIME-OPTIONS: refused=native-crt");return;
    }
    auto* site=base+parser;
    DWORD old=0;
    if(!VirtualProtect(site,5,PAGE_EXECUTE_READWRITE,&old)) {
        log_line("RUNTIME-OPTIONS: refused=protection");return;
    }
    g_options_fread=reinterpret_cast<OptionsFread>(read);
    g_options_lookup=reinterpret_cast<OptionsLookup>(base+lookup);
    BYTE patch[5]{0xE9};
    const auto delta=std::uint32_t(reinterpret_cast<std::uintptr_t>(&guarded_native_options)-
                                    reinterpret_cast<std::uintptr_t>(site+5));
    std::memcpy(patch+1,&delta,4);
    std::memcpy(site,patch,5);
    FlushInstructionCache(GetCurrentProcess(),site,5);
    DWORD ignored=0;
    VirtualProtect(site,5,old,&ignored);
    installed=true;
    log_line("RUNTIME-OPTIONS: installed=1 original-parser+lookup+caller-sha-guarded native-crt=1 no-file-patch=1");
}

// Diagnostic only: the original magnet branch at 0x40ADFF must still
// see the original EAX and TEST flags. The x86 gateway below uses no
// CALL, PUSH or stack writes, so it cannot initialize the suspect slot.
alignas(4) volatile LONG g_magnet_zero=0;
alignas(4) volatile LONG g_magnet_one=0;
alignas(4) volatile LONG g_magnet_other=0;
alignas(4) volatile LONG g_magnet_work_run=0;
alignas(4) volatile LONG g_magnet_work_skip=0;
std::uintptr_t g_magnet_resume=0;
bool g_magnet_probe_installed=false;

void poll_magnet_gate_probe() {
    if(!g_magnet_probe_installed || !g_log)return;
    static DWORD last_report=0;
    static unsigned reports=0;
    const DWORD now=GetTickCount();
    if(reports>=120 || (reports && DWORD(now-last_report)<5000u))return;
    const auto count=[](volatile LONG* p) {
        return static_cast<unsigned long>(InterlockedCompareExchange(p,0,0));
    };
    const auto zero=count(&g_magnet_zero);
    const auto one=count(&g_magnet_one);
    const auto other=count(&g_magnet_other);
    if(zero==0 && one==0 && other==0)return;
    const auto run=count(&g_magnet_work_run);
    const auto skip=count(&g_magnet_work_skip);
    char line[256]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-MAGNET-PROBE: gate_zero=%lu gate_one=%lu gate_other=%lu work_run=%lu work_skip=%lu cumulative=1 branch_unchanged=1",
        zero,one,other,run,skip);
    log_line(line);
    last_report=now;
    ++reports;
}

void install_magnet_gate_probe() {
    wchar_t enabled[4]{};
    if(g_magnet_probe_installed || !g_log ||
       GetEnvironmentVariableW(L"RAYMAN2FIX_MAGNET_PROBE",enabled,4)!=1 ||
       enabled[0]!=L'1')return;
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if(reinterpret_cast<std::uintptr_t>(base)!=0x400000u) {
        log_line("RUNTIME-MAGNET-PROBE: refused=image-base");return;
    }
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<=0 || dos->e_lfanew>=0x1000)return;
    const auto* pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if(pe->Signature!=IMAGE_NT_SIGNATURE || pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
       pe->FileHeader.TimeDateStamp!=kOriginalTimestamp ||
       pe->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR32_MAGIC ||
       pe->OptionalHeader.SizeOfImage!=0x1D7000u) {
        log_line("RUNTIME-MAGNET-PROBE: refused=image");return;
    }
    constexpr unsigned site_rva=0xADF9u;
    constexpr BYTE expected[]={0x8B,0x44,0x24,0x08,0x85,0xC0,0x74,0x05,0xE8,0x7A,0x5F,0x03,0x00};
    constexpr BYTE writer_call[]={0x8D,0x44,0x24,0x08,0x50,0x68,0x58,0x04,0x50,0x00,0x51,0x57,0xE8,0xBE,0x5B,0x01,0x00};
    const auto fingerprint=[&](unsigned rva,std::size_t n,const char* expected_sha) {
        r2fix::Sha256 h;h.update(base+rva,n);return h.finish()==expected_sha;
    };
    try {
        if(std::memcmp(base+site_rva,expected,sizeof(expected))!=0 ||
           std::memcmp(base+0xAF51u,writer_call,sizeof(writer_call))!=0 ||
           !fingerprint(0xADA0u,358,"18aa85a3b517d1fe45b1e764edeff0cd58cbcf56fea13d317a9644d1f00b15b5") ||
           !fingerprint(0x40D80u,50,"375bfe184976733975a72c7c0a3135469434221d217e411d920cf3d82ec42cc0") ||
           !fingerprint(0x20B20u,129,"88107464940aaf3b1dbe5e6f5b0450c126b96622389c96807b1831a9921b9260")) {
            log_line("RUNTIME-MAGNET-PROBE: refused=signature");return;
        }
    } catch(...) {log_line("RUNTIME-MAGNET-PROBE: refused=fingerprint");return;}
    // Generated and disassembled as i386 before inclusion. Initial
    // MOV EAX,[ESP+8], TEST; classify 0/1/other with locked counters.
    // The same two signed-word list tests used by MGT_fn_vTreatMagnets:
    // active > 0 at 0x50AC90 or pending != 0 at 0x50AC92.
    // Record work_run/work_skip, restore flags with TEST EAX,EAX,
    // JMP indirectly back to the untouched native JE at 0x40ADFF.
    // No other register, x87/SSE state or game data is written.
    BYTE code[]={
        0x8B,0x44,0x24,0x08,0x85,0xC0,0x75,0x09,
        0xF0,0xFF,0x05,0x11,0x11,0x11,0x11,0xEB,0x15,
        0x83,0xF8,0x01,0x75,0x09,0xF0,0xFF,0x05,0x22,0x22,0x22,0x22,0xEB,0x07,
        0xF0,0xFF,0x05,0x33,0x33,0x33,0x33,
        0x66,0x83,0x3D,0x90,0xAC,0x50,0x00,0x00,0x7F,0x0A,
        0x66,0x83,0x3D,0x92,0xAC,0x50,0x00,0x00,0x74,0x14,
        0x85,0xC0,0x74,0x09,0xF0,0xFF,0x05,0x44,0x44,0x44,0x44,0xEB,0x07,
        0xF0,0xFF,0x05,0x55,0x55,0x55,0x55,
        0x85,0xC0,0xFF,0x25,0x66,0x66,0x66,0x66
    };
    static_assert(sizeof(code)==86 && sizeof(std::uintptr_t)==4,"x86 gateway layout");
    const auto operand=[&](unsigned offset,std::uintptr_t addr) {
        std::memcpy(code+offset,&addr,4);
    };
    operand(11,reinterpret_cast<std::uintptr_t>(&g_magnet_zero));
    operand(25,reinterpret_cast<std::uintptr_t>(&g_magnet_one));
    operand(34,reinterpret_cast<std::uintptr_t>(&g_magnet_other));
    operand(65,reinterpret_cast<std::uintptr_t>(&g_magnet_work_run));
    operand(74,reinterpret_cast<std::uintptr_t>(&g_magnet_work_skip));
    g_magnet_resume=reinterpret_cast<std::uintptr_t>(base+site_rva+6);
    operand(82,reinterpret_cast<std::uintptr_t>(&g_magnet_resume));
    auto* gateway=static_cast<BYTE*>(VirtualAlloc(nullptr,sizeof(code),
        MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    if(!gateway){log_line("RUNTIME-MAGNET-PROBE: refused=allocation");return;}
    std::memcpy(gateway,code,sizeof(code));
    DWORD old=0;
    if(!VirtualProtect(gateway,sizeof(code),PAGE_EXECUTE_READ,&old)) {
        VirtualFree(gateway,0,MEM_RELEASE);
        log_line("RUNTIME-MAGNET-PROBE: refused=gateway-protection");return;
    }
    FlushInstructionCache(GetCurrentProcess(),gateway,sizeof(code));
    auto* site=base+site_rva;
    if(!VirtualProtect(site,6,PAGE_EXECUTE_READWRITE,&old)) {
        VirtualFree(gateway,0,MEM_RELEASE);
        log_line("RUNTIME-MAGNET-PROBE: refused=site-protection");return;
    }
    BYTE patch[6]{0xE9,0,0,0,0,0x90};
    const auto delta=std::uint32_t(reinterpret_cast<std::uintptr_t>(gateway)-
                                  reinterpret_cast<std::uintptr_t>(site+5));
    std::memcpy(patch+1,&delta,4);
    std::memcpy(site,patch,sizeof(patch));
    FlushInstructionCache(GetCurrentProcess(),site,sizeof(patch));
    DWORD ignored=0;
    VirtualProtect(site,6,old,&ignored);
    g_magnet_probe_installed=true;
    log_line("RUNTIME-MAGNET-PROBE: installed=1 stack_writes=0 branch_unchanged=1 counters_only=1");
}

// Diagnostic only. Read authenticated native graphics globals from the
// existing game-thread poll; no new native detour, no changes to settings.
bool g_resolution_probe_modes=false;
bool g_resolution_probe_overlay=false;

void poll_resolution_probe() {
    if((!g_resolution_probe_modes && !g_resolution_probe_overlay) || !g_log)return;
    static DWORD last_tick=0;
    static unsigned reports=0;
    static bool have_last=false,have_attempt=false;
    const DWORD now=GetTickCount();
    if(reports>=64 || (have_attempt && DWORD(now-last_tick)<500u))return;
    last_tick=now;have_attempt=true;
    const auto* base=reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if(reinterpret_cast<std::uintptr_t>(base)!=0x400000u)return;
    const auto read=[&](unsigned rva,void* out,SIZE_T length) {
        SIZE_T actual=0;
        return ReadProcessMemory(GetCurrentProcess(),base+rva,out,length,&actual)!=FALSE &&
            actual==length;
    };
    struct Mode { std::uint32_t id,w,h,bpp; };
    static_assert(sizeof(Mode)==16,"retail display-mode record");
    struct Overlay { std::uint32_t bytes,address,height,width; };
    static_assert(sizeof(Overlay)==16,"retail overlay fields");
    struct Snapshot {
        std::uint32_t count,index,width,height,bpp,max_w,max_h;
        std::uint32_t bytes,overlay_w,overlay_h,buffer_present;
    } next{};
    static Snapshot last{};
    Mode modes[36]{};
    Overlay overlay{};
    if(g_resolution_probe_modes && (!read(0xA7238u,&next.count,4) ||
       !read(0x104318u,&next.index,4)))return;
    if(g_resolution_probe_overlay && !read(0x1165E8u,&overlay,sizeof(overlay)))return;
    // Never inspect records outside the original table's 36 slots.
    // Log the count even if it is out of range; do not try to repair it.
    if(next.count>0 && next.count<=36u) {
        if(!read(0x104320u,modes,next.count*sizeof(Mode)))return;
        if(next.index<next.count) {
            next.width=modes[next.index].w;
            next.height=modes[next.index].h;
            next.bpp=modes[next.index].bpp;
        }
        for(unsigned i=0;i<next.count;++i) {
            if(modes[i].w>next.max_w)next.max_w=modes[i].w;
            if(modes[i].h>next.max_h)next.max_h=modes[i].h;
        }
    }
    std::uint32_t confirm_count=0,confirm_index=0;
    Overlay confirm_overlay{};
    if(g_resolution_probe_modes && (!read(0xA7238u,&confirm_count,4) ||
       !read(0x104318u,&confirm_index,4) ||
       confirm_count!=next.count || confirm_index!=next.index))return;
    if(g_resolution_probe_overlay && (!read(0x1165E8u,&confirm_overlay,sizeof(confirm_overlay)) ||
       std::memcmp(&overlay,&confirm_overlay,sizeof(overlay))!=0))return;
    next.bytes=overlay.bytes;next.overlay_w=overlay.width;
    next.overlay_h=overlay.height;next.buffer_present=overlay.address!=0;
    if(have_last && std::memcmp(&next,&last,sizeof(next))==0)return;
    if(!have_last && next.count==0 && next.bytes==0)return;
    last=next;have_last=true;++reports;
    const auto expected=std::uint64_t(next.overlay_w)*next.overlay_h;
    const bool size_match=expected<=0x7fffffffu &&
        expected*2u==next.bytes;
    char line[448]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-RESOLUTION-PROBE: modes_verified=%u overlay_verified=%u modes=%u capacity=36 over_capacity=%u selected_index=%u selected=%ux%ux%u max_mode_dimensions=%ux%u overlay=%ux%u overlay_bytes=%u buffer_present=%u size_matches=%u read_only=1",
        unsigned(g_resolution_probe_modes),unsigned(g_resolution_probe_overlay),unsigned(next.count),unsigned(next.count>36u),unsigned(next.index),
        unsigned(next.width),unsigned(next.height),unsigned(next.bpp),
        unsigned(next.max_w),unsigned(next.max_h),unsigned(next.overlay_w),
        unsigned(next.overlay_h),unsigned(next.bytes),unsigned(next.buffer_present),
        unsigned(g_resolution_probe_overlay && size_match));
    log_line(line);
}

void install_resolution_probe() {
    wchar_t enabled[4]{};
    if(g_resolution_probe_modes || g_resolution_probe_overlay || !g_log ||
       GetEnvironmentVariableW(L"RAYMAN2FIX_RESOLUTION_PROBE",enabled,4)!=1 ||
       enabled[0]!=L'1')return;
    const auto* base=reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if(reinterpret_cast<std::uintptr_t>(base)!=0x400000u)return;
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<=0 || dos->e_lfanew>=0x1000)return;
    const auto* pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if(pe->Signature!=IMAGE_NT_SIGNATURE || pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
       pe->FileHeader.TimeDateStamp!=kOriginalTimestamp ||
       pe->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR32_MAGIC ||
       pe->OptionalHeader.SizeOfImage!=0x1D7000u) {
        log_line("RUNTIME-RESOLUTION-PROBE: refused=image");return;
    }
    // Authenticate each independent read-only layout. A different blit
    // implementation is not authority to read any native global, and
    // cannot invalidate an independently verified mode or overlay layout.
    // The accessor range contains only the four original table getters.
    const auto match=[&](const char* name,unsigned rva,std::size_t count,const char* sha) {
        BYTE bytes[304]{};
        SIZE_T actual=0;
        if(count>sizeof(bytes) || rva>=pe->OptionalHeader.SizeOfImage ||
           count>pe->OptionalHeader.SizeOfImage-rva ||
           !ReadProcessMemory(GetCurrentProcess(),base+rva,bytes,count,&actual) ||
           actual!=count) {
            char line[192]{};
            std::snprintf(line,sizeof(line),"RUNTIME-RESOLUTION-FINGERPRINT: region=%s readable=0",name);
            log_line(line);return false;
        }
        r2fix::Sha256 h;h.update(bytes,count);
        const auto digest=h.finish();
        const bool ok=digest==sha;
        char line[256]{};
        std::snprintf(line,sizeof(line),
            "RUNTIME-RESOLUTION-FINGERPRINT: region=%s matches_cd=%u sha256=%s",
            name,unsigned(ok),digest.c_str());
        log_line(line);
        return ok;
    };
    try {
        const bool writer=match("mode-writer",0x220A0u,304,"37289a656eaaeb78fc95267f09d9353b153b8621a5e13d439e2ede48cfb8f930");
        const bool accessors=match("mode-getters",0x22060u,64,"299ddd33a8b363831e793984ae66e5fd92ddef506b1b0eae2a3178d8d290f4d2");
        const bool overlay=match("overlay-allocation",0x5EC40u,120,"9df9722b5e7d24225d2ac300585c43b1eb0aaa623d6b93ad1c7a069dce3c2c1a");
        (void)match("stretched-blit",0x2BC20u,250,"0a644597dd147c558faf530b3e8df1cb460703bc12d24480554d1d69af98edf5");
        g_resolution_probe_modes=writer && accessors;
        g_resolution_probe_overlay=overlay;
    } catch(...) {log_line("RUNTIME-RESOLUTION-PROBE: refused=fingerprint");return;}
    if(!g_resolution_probe_modes && !g_resolution_probe_overlay) {
        log_line("RUNTIME-RESOLUTION-PROBE: refused=signature");return;
    }
    char line[192]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-RESOLUTION-PROBE: installed=1 modes_verified=%u overlay_verified=%u native_globals_only=1 detours=0 game_writes=0",
        unsigned(g_resolution_probe_modes),unsigned(g_resolution_probe_overlay));
    log_line(line);
}

DWORD install_camera_hook() {
    if (g_installed) return 1;
    const auto* module = reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if (!module) return 3;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 ||
        dos->e_lfanew >= 0x1000) return 3;
    const auto* pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(
        module + dos->e_lfanew);
    if (pe->Signature != IMAGE_NT_SIGNATURE ||
        pe->FileHeader.Machine != IMAGE_FILE_MACHINE_I386 ||
        pe->FileHeader.TimeDateStamp != kOriginalTimestamp ||
        pe->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC ||
        pe->OptionalHeader.AddressOfEntryPoint == 0 ||
        pe->OptionalHeader.SizeOfImage < kCameraRva + 64 ||
        pe->OptionalHeader.SizeOfImage < kScreenCameraSlotRva + sizeof(void*))
        return 3;

    auto* target = const_cast<BYTE*>(module + kCameraRva);
    if (std::memcmp(target, kExpected, kHookLength) != 0) return 3;

    // Approved PE and camera bytes: collect only code-location evidence
    // for the separate superimposed-actor path. No actor changes.
    probe_superimposed_cd_candidates(module,pe);

    auto* gateway = static_cast<BYTE*>(
        VirtualAlloc(nullptr, 64, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!gateway) return 4;
    std::memcpy(gateway, target, kHookLength);
    write_jump(gateway + kHookLength, target + kHookLength);
    DWORD old_gateway = 0;
    if (!VirtualProtect(gateway, 64, PAGE_EXECUTE_READ, &old_gateway)) {
        VirtualFree(gateway, 0, MEM_RELEASE);
        return 4;
    }
    g_original = reinterpret_cast<CameraAdjust>(gateway);
    g_screen_camera_slot=reinterpret_cast<std::uintptr_t>(
        module+kScreenCameraSlotRva);

    DWORD old_target = 0;
    if (!VirtualProtect(target, kHookLength, PAGE_EXECUTE_READWRITE, &old_target)) {
        g_original = nullptr;
        g_screen_camera_slot=0;
        VirtualFree(gateway, 0, MEM_RELEASE);
        return 4;
    }
    write_jump(target, reinterpret_cast<void*>(&camera_hor_plus));
    target[5] = target[6] = 0x90;
    FlushInstructionCache(GetCurrentProcess(), target, kHookLength);
    DWORD ignored = 0;
    VirtualProtect(target, kHookLength, old_target, &ignored);
    g_installed = true;
    log_line("RUNTIME-FOV: world Hor+ camera detour installed (dedicated screen-world UI camera excluded)");
    return 1;
}


// Source-side alternative to hiding post-render GLI masks.
// The game computes the top/bottom screen limits at VA 0x420660 from
// the source viewport's thousandth coefficients at +0x48/+0x4C.
// The regular 3D and UV sources then consume the derived limits at
// +0x38/+0x3C. Filter only a full-width, moderately inset viewport.
// This must run before the native original recalculates the limits.
// Restore the user's source coefficients immediately afterward, so
// the original animated letterbox state does not get overwritten.
void __cdecl cinematic_viewport_calc(void* dimensions,void* viewport) {
    const auto original=g_original_cinematic_viewport_calc;
    if(!original)return;
    // Native GLI viewport calculation runs in cinematics even when 3D
    // camera adjustment is dormant; unlike a timer/worker thread it
    // preserves the validated game-thread identity. Destructor polls
    // after the original geometry calculation on ALL return paths.
    PollAfterNativeDraw poll_after{
        r2fix::RenderPollSource::Viewport};
    if(!dimensions || !viewport ||
       !r2fix::should_enable_cinematic_viewport_fill(
           g_remove_cinematic_bars,g_hud_scale)) {
        original(dimensions,viewport);
        return;
    }
    const auto* screen=static_cast<const BYTE*>(dimensions);
    auto* view=static_cast<BYTE*>(viewport);
    std::int32_t h=0,w=0,y0=0,y1=0,x0=0,x1=0;
    std::memcpy(&h,screen,sizeof(h));
    std::memcpy(&w,screen+4,sizeof(w));
    std::memcpy(&y0,view+0x48,sizeof(y0));
    std::memcpy(&y1,view+0x4c,sizeof(y1));
    std::memcpy(&x0,view+0x50,sizeof(x0));
    std::memcpy(&x1,view+0x54,sizeof(x1));
    const auto fill=r2fix::calculate_cinematic_viewport_fill(
        w,h,x0,x1,y0,y1);
    // Even rejected input can explain why a movie still has bars.
    // Log at most 4 candidate insets in each time phase; never scan
    // scene state, texture names or raw pointers.
    if(g_log && w==1024 && h==768 &&
       (y0>0 || y1<1000) &&
       y0>=-100 && y1<=1100) {
        const DWORD started=g_native_2d_probe_start_ms.load(
            std::memory_order_acquire);
        const unsigned phase=started &&
            (GetTickCount()-started)>=25000 ? 1u:0u;
        const unsigned sample=g_cinematic_viewport_input_samples[phase]
            .fetch_add(1,std::memory_order_relaxed);
        if(sample<4u) {
            char line[250]{};
            std::snprintf(line,sizeof(line),
                "RUNTIME-CINEMATIC-VIEWPORT-INPUT: phase=%u sample=%u x=%d..%d y=%d..%d permille fill_candidate=%u (source, read-only decision)",
                phase,sample+1u,x0,x1,y0,y1,unsigned(fill.change));
            log_line(line);
        }
    }
    if(!fill.change) {
        original(dimensions,viewport);
        return;
    }
    const std::int32_t full_y0=fill.top, full_y1=fill.bottom;
    std::memcpy(view+0x48,&full_y0,sizeof(full_y0));
    std::memcpy(view+0x4c,&full_y1,sizeof(full_y1));
    original(dimensions,viewport);
    // This source viewport's native render limits (+0x38/+0x3c) were
    // recalculated for the full canvas; preserve them, but restore the
    // state machine's requested margins (+0x48/+0x4c).
    std::int32_t derived_y0=0,derived_y1=0;
    std::memcpy(&derived_y0,view+0x38,sizeof(derived_y0));
    std::memcpy(&derived_y1,view+0x3c,sizeof(derived_y1));
    std::memcpy(view+0x48,&y0,sizeof(y0));
    std::memcpy(view+0x4c,&y1,sizeof(y1));
    g_cinematic_viewport_fill_calls.fetch_add(1,std::memory_order_relaxed);
    if(g_log && g_cinematic_viewport_fill_samples.fetch_add(
        1,std::memory_order_relaxed)<8u) {
        char line[260]{};
        std::snprintf(line,sizeof(line),
            "RUNTIME-CINEMATIC-VIEWPORT: native recalculated original_y=%d..%d permille full_y=0..1000 derived_y=%d..%d dimensions=%dx%d (source-side, opt-in; still needs visual validation)",
            y0,y1,derived_y0,derived_y1,w,h);
        log_line(line);
    }
}

void install_cinematic_viewport_hook() {
    if(g_original_cinematic_viewport_calc)return;
    // An optional viewport-fill modification is NOT required to poll
    // native game input. When either feature is enabled, install the same
    // exact-byte-verified detour but pass viewport geometry unchanged if
    // RemoveCinematicBars=0.
    bool needs_render_events=g_skip_cinematics;
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
    needs_render_events=needs_render_events ||
        g_proto_enabled.load(std::memory_order_acquire);
#endif
    if(!r2fix::should_enable_cinematic_viewport_fill(
           g_remove_cinematic_bars,g_hud_scale) &&
       !needs_render_events)return;
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if(!base)return;
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<=0 ||
       dos->e_lfanew>=0x1000)return;
    const auto* pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(
        base+dos->e_lfanew);
    if(pe->Signature!=IMAGE_NT_SIGNATURE ||
       pe->FileHeader.TimeDateStamp!=kOriginalTimestamp ||
       pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
       pe->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR32_MAGIC ||
       pe->OptionalHeader.SizeOfImage<
           kCinematicViewportCalcRva+sizeof(kCinematicViewportCalcExpected))
        return;
    BYTE* entry=base+kCinematicViewportCalcRva;
    if(std::memcmp(entry,kCinematicViewportCalcExpected,
                   sizeof(kCinematicViewportCalcExpected))!=0) {
        log_line("RUNTIME-CINEMATIC-VIEWPORT: original calc bytes unknown; source hook disabled (black polygons preserved)");
        return;
    }
    BYTE* gateway=static_cast<BYTE*>(VirtualAlloc(nullptr,64,
        MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!gateway)return;
    std::memcpy(gateway,entry,sizeof(kCinematicViewportCalcExpected));
    write_jump(gateway+sizeof(kCinematicViewportCalcExpected),
               entry+sizeof(kCinematicViewportCalcExpected));
    DWORD old=0;
    if(!VirtualProtect(gateway,64,PAGE_EXECUTE_READ,&old)) {
        VirtualFree(gateway,0,MEM_RELEASE);return;
    }
    DWORD original_protect=0;
    if(!VirtualProtect(entry,sizeof(kCinematicViewportCalcExpected),
                       PAGE_EXECUTE_READWRITE,&original_protect)) {
        VirtualFree(gateway,0,MEM_RELEASE);return;
    }
    g_original_cinematic_viewport_calc=
        reinterpret_cast<NativeViewportCalc>(gateway);
    write_jump(entry,reinterpret_cast<void*>(&cinematic_viewport_calc));
    entry[5]=0x90;
    FlushInstructionCache(GetCurrentProcess(),entry,
                          sizeof(kCinematicViewportCalcExpected));
    DWORD ignored=0;
    VirtualProtect(entry,sizeof(kCinematicViewportCalcExpected),
                   original_protect,&ignored);
    g_cinematic_viewport_fill_installed.store(
        true,std::memory_order_release);
    log_line("RUNTIME-CINEMATIC-VIEWPORT: native source-side fill installed (full-width inset viewports only; opt-in)");
}

void install_native_2d_percent_hook() {
    // Only call after the SHA/PE/byte validated camera hook was
    // installed for our exact supported, unprotected executable.
    // Original native 2D function has two complete x86 instructions
    // covering exactly 7 bytes: sub esp,50h; mov eax,[esp+54h].
    auto* module=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if(!module || g_original_2d_sprite)return;
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return;
    const auto* pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(
        module+dos->e_lfanew);
    if(pe->Signature!=IMAGE_NT_SIGNATURE ||
       pe->OptionalHeader.SizeOfImage<kNative2DSpriteRva+64)
        return;
    auto* target=module+kNative2DSpriteRva;
    if(std::memcmp(target,kNative2DExpected,sizeof(kNative2DExpected))!=0) {
        log_line("RUNTIME-HUD: native 2D entry bytes not approved; old sprite callbacks retained");
        return;
    }
    auto* gateway=static_cast<BYTE*>(VirtualAlloc(nullptr,64,
        MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!gateway)return;
    std::memcpy(gateway,target,sizeof(kNative2DExpected));
    write_jump(gateway+sizeof(kNative2DExpected),
               target+sizeof(kNative2DExpected));
    DWORD old=0;
    if(!VirtualProtect(gateway,64,PAGE_EXECUTE_READ,&old)) {
        VirtualFree(gateway,0,MEM_RELEASE);
        return;
    }
    DWORD previous=0;
    if(!VirtualProtect(target,sizeof(kNative2DExpected),
                       PAGE_EXECUTE_READWRITE,&previous)) {
        VirtualFree(gateway,0,MEM_RELEASE);
        return;
    }
    g_original_2d_sprite=reinterpret_cast<Native2DSprite>(gateway);
    g_native_2d_probe_start_ms.store(
        GetTickCount(),std::memory_order_release);
    write_jump(target,reinterpret_cast<void*>(&native_2d_percent_sprite));
    target[5]=target[6]=0x90;
    FlushInstructionCache(GetCurrentProcess(),target,
                          sizeof(kNative2DExpected));
    DWORD unused=0;
    VirtualProtect(target,sizeof(kNative2DExpected),previous,&unused);
    log_line("RUNTIME-HUD: native 2D percent entry hook installed (all levels, shared font/image/frame geometry)");
}

// The game-side flip wrapper is active during full-screen movies where
// neither the world camera nor 2D/viewport draw hooks fire, so 4:3
// may otherwise miss a pressed key for the whole cutscene. Hook this
// exact original entry (6-byte instruction) only after the approved
// camera and GLI hooks are installed. Never patch unknown executables.
void install_native_frame_flip_hook() {
    bool needed=g_dreamcast_butterflies || g_skip_cinematics || intro_landing_policy().observe();
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
    needed=needed || g_proto_enabled.load(std::memory_order_acquire);
#endif
    if(!needed || g_original_native_frame_flip)return;
    auto* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if(!base)return;
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE ||
       dos->e_lfanew<=0 || dos->e_lfanew>=0x1000)return;
    const auto* pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(
        base+dos->e_lfanew);
    if(pe->Signature!=IMAGE_NT_SIGNATURE ||
       pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386 ||
       pe->FileHeader.TimeDateStamp!=kOriginalTimestamp ||
       pe->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR32_MAGIC ||
       pe->OptionalHeader.SizeOfImage<
           kNativeFrameFlipRva+sizeof(kNativeFrameFlipExpected))return;
    auto* entry=base+kNativeFrameFlipRva;
    if(std::memcmp(entry,kNativeFrameFlipExpected,
                   sizeof(kNativeFrameFlipExpected))!=0) {
        log_line("RUNTIME-INTRO: original frame-flip bytes unknown; "
                 "frame-flip fallback disabled");
        return;
    }
    auto* gateway=static_cast<BYTE*>(VirtualAlloc(
        nullptr,64,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!gateway)return;
    constexpr std::size_t kCopied=sizeof(kNativeFrameFlipExpected);
    std::memcpy(gateway,entry,kCopied);
    write_jump(gateway+kCopied,entry+kCopied);
    DWORD unused=0;
    if(!VirtualProtect(gateway,64,PAGE_EXECUTE_READ,&unused)) {
        VirtualFree(gateway,0,MEM_RELEASE);
        return;
    }
    DWORD prior=0;
    if(!VirtualProtect(entry,kCopied,PAGE_EXECUTE_READWRITE,&prior)) {
        VirtualFree(gateway,0,MEM_RELEASE);
        return;
    }
    g_original_native_frame_flip=
        reinterpret_cast<NativeFrameFlip>(gateway);
    write_jump(entry,reinterpret_cast<const void*>(
        &native_frame_flip_for_intro));
    entry[5]=0x90;
    FlushInstructionCache(GetCurrentProcess(),entry,kCopied);
    VirtualProtect(entry,kCopied,prior,&unused);
    if(intro_landing_policy().observe())
        log_line("RUNTIME-INTRO-IMPACT: frame-flip-observer=installed read-only=1");
    if(g_skip_cinematics)
        log_line("RUNTIME-INTRO: original game GLI frame-flip fallback "
                 "armed for jail_20 (same camera thread, 4:3 input gap)");
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
    if(g_proto_enabled.load(std::memory_order_acquire))
        log_line("RUNTIME-ESC-FLIP: pending-menu fallback installed "
                 "(same camera thread only; no altered audio policy)");
#endif
}

void initialize_native_intro_skip() {
    if(!g_skip_cinematics) {
        log_line("RUNTIME-INTRO: jail_20 skip disabled by Features.SkipCinematics=0; Learn_10 remains unskippable");
        return;
    }
    const auto* module = reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if (!module) return;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 ||
        dos->e_lfanew >= 0x1000) return;
    const auto* pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(module + dos->e_lfanew);
    if (pe->Signature != IMAGE_NT_SIGNATURE ||
        pe->FileHeader.TimeDateStamp != kOriginalTimestamp ||
        pe->FileHeader.Machine != IMAGE_FILE_MACHINE_I386 ||
        pe->OptionalHeader.SizeOfImage < kLevelNameRva + 30) {
        log_line("RUNTIME-INTRO: unknown executable layout, skip disabled");
        return;
    }
    const auto* level = reinterpret_cast<const char*>(module + kLevelNameRva);
    auto* request = reinterpret_cast<const void*>(module + kRequestLevelRva);
    MEMORY_BASIC_INFORMATION level_memory{}, code_memory{};
    if (!VirtualQuery(level, &level_memory, sizeof(level_memory)) ||
        !VirtualQuery(request, &code_memory, sizeof(code_memory)) ||
        level_memory.State != MEM_COMMIT ||
        code_memory.State != MEM_COMMIT ||
        (level_memory.Protect & (PAGE_GUARD | PAGE_NOACCESS)) ||
        (code_memory.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
        return;
    const DWORD protection = code_memory.Protect & 0xffu;
    if (protection != PAGE_EXECUTE &&
        protection != PAGE_EXECUTE_READ &&
        protection != PAGE_EXECUTE_READWRITE &&
        protection != PAGE_EXECUTE_WRITECOPY)
        return;
    g_current_level = level;
    g_request_intro_level.store(
        reinterpret_cast<RequestLevel>(const_cast<void*>(request)),
        std::memory_order_release);
    log_line("RUNTIME-INTRO: native Jail_20 skip armed; Learn_10 F248 controlled separately by Features.SkipCinematics and Debug.DisableLearn10Skip");
}

// Three game-side GLI driver callback slots, verified only for the SHA256-locked
// retail executable supported by this project. Unlike a Glide-wide heuristic,
// these callbacks are used for sprites, not every 3D triangle. The additional
// xOoZ=1 check preserves perspective-projected world sprites.
// VA 0x50483C is loaded from "GLI_DRV_vAddBlackPolygon" by the
// game's GetProcAddress table at VA 0x421BC2. The original callsites
// at 0x420827, 0x420841, 0x420858, 0x420872 use cdecl (4 int args).
// Confirmed Wine log: VA 0x420827 -> (0,0,1024,1) = TOP mask;
// VA 0x420841 -> (0,763,1024,768) = BOTTOM mask.
// Earlier prototype wrongly read arguments as (top,left,bottom,right).
constexpr uintptr_t kBlackPolygonSlotRva = 0x10483C;
constexpr uintptr_t kPlainSpriteSlotRva = 0x104530; // VA 0x504530
constexpr uintptr_t kUvSpriteSlotRva = 0x104524;    // VA 0x504524
// The colored variant is used by the GLI font/sprite path in Rayman 2.
constexpr uintptr_t kColorSpriteSlotRva = 0x104838; // VA 0x504838
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE
// GLI_DRV_vFlipDeviceWithSyncro was resolved by the approved game
// into VA 0x504538 (RVA 0x104538). x86 call 0x420F72 has no parameters.
// This is a late native draw endpoint, before the GameFrame swap.
constexpr uintptr_t kStandaloneFlipSlotRva=0x104538;
std::atomic<void*> g_standalone_flip_original{nullptr};
#ifdef RAYMAN2FIX_BUNDLED_SDL3
// Bounded, same-render-thread observation of both native menu models.
// No provisional behavior number is allowed to activate the new page.
void trace_controller_menu_at_flip() noexcept {
    if(!g_log || g_game_camera_thread_id.load(std::memory_order_acquire)!=GetCurrentThreadId())return;
    static DWORD last=0;
    static int previous_scope=-1,previous_normal=-2,previous_reflex=-2,previous_selection=-2;
    static unsigned count=0;
    const DWORD now=GetTickCount();
    if(count>=256u || (last && DWORD(now-last)<50u))return;
    last=now;
    int scope=0,normal=-1,reflex=-1,selection=-1;
    if(r2fix::pause_menu_live_state(normal,reflex))scope=2;
#if defined(RAYMAN2FIX_GRAPHICS_MENU_TRACE) && RAYMAN2FIX_GRAPHICS_MENU_TRACE
    if(!scope && g_current_level && _stricmp(g_current_level,"menu")==0) {
        r2fix::MenuAiModel model{};
        r2fix::MenuAiState state{};
        if(r2fix::get_verified_menu_controller(model,state) && state.normal>=0 && state.reflex>=0) {
            scope=1;normal=state.normal;reflex=state.reflex;
            const auto r32=[](std::uintptr_t p,std::uint32_t& v) {
                SIZE_T copied=0;
                return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(p),&v,4,&copied)!=0 && copied==4;
            };
            const auto r8=[](std::uintptr_t p,std::uint8_t& v){return read_u8(p,v);};
            const auto vars=r2fix::observe_menu_selection(state.mind,r32,r8);
            if(vars.selection_valid && vars.selection>=-1 && vars.selection<=31)
                selection=int(vars.selection);
        }
    }
#endif
    if(scope==previous_scope && normal==previous_normal &&
       reflex==previous_reflex && selection==previous_selection)return;
    previous_scope=scope;previous_normal=normal;previous_reflex=reflex;previous_selection=selection;
    char msg[220]{};
    std::snprintf(msg,sizeof(msg),
        "RUNTIME-CONTROLLER-MENU: t_ms=%lu scope=%s normal=%d reflex=%d selection=%d read-only=1",
        static_cast<unsigned long>(now),scope==1?"MENU":scope==2?"PAUSE":"outside",
        normal,reflex,selection);
    log_line(msg);
    if(++count==256u)log_line("RUNTIME-CONTROLLER-MENU: trace-budget-exhausted=1");
}
#endif
void __cdecl standalone_video_flip() {
#ifdef RAYMAN2FIX_BUNDLED_SDL3
    trace_controller_menu_at_flip();
#endif
    // The original game updates the MENU AI before this native flip.
    // Clamp only the now-invisible VIDEO selection on the SAME game
    // rendering thread, with complete model/mind/DsgMem validation.
    // Never intercept keyboard messages or alter parent Options.
    r2fix::native_graphics_info_stabilize_video_cursor_at_flip();
    r2fix::standalone_video_page_draw_before_flip();
#ifdef RAYMAN2FIX_BUNDLED_SDL3
    bool prewarm=false;
    const int scope=controller_info_scope(&prewarm);
    const DWORD panel_started=GetTickCount();
    const int previous=g_controller_drawn_scope;
    g_controller_drawn_scope=0;
    const auto activity=(game_window_is_foreground() && DWORD(GetTickCount()-g_controller_activity_tick)<=100u)?
        g_controller_activity:r2fix::PadInfoActivity{};
    if(scope && r2fix::draw_controller_info_glide(controller_info_locale(),g_controller_connected,g_controller_family,g_hud_scale,activity)) {
        static unsigned light_reports=0,previous_mask=0;
        if(activity.mask!=previous_mask){
            if(g_log&&light_reports<80u){char msg[120]{};
                std::snprintf(msg,sizeof(msg),"RUNTIME-CONTROLLER-MENU: physical-lights=0x%04x scope=%d",activity.mask,scope);
                log_line(msg);++light_reports;}
            previous_mask=activity.mask;
        }
        g_controller_drawn_scope=scope;
        if(g_log) {
            auto& trace=g_controller_companion_trace[scope-1];
            ++trace.frames;
            if(trace.frames==1u || trace.frames==30u || trace.frames==120u) {
                char msg[320]{};
                std::snprintf(msg,sizeof(msg),
                    "RUNTIME-CONTROLLER-COMPANION: summary scope=%s frames=%u applied=%u refused=%u scope_mismatch=%u",
                    scope==1?"MENU":"PAUSE",trace.frames,trace.accepted,trace.rejected,trace.scope_mismatch);
                log_line(msg);
            }
        }
        if(previous!=scope) {
            log_line(scope==1?"RUNTIME-CONTROLLER-MENU: panel-drawn=1 scope=MENU normal=21 reflex=0":"RUNTIME-CONTROLLER-MENU: panel-drawn=1 scope=PAUSE normal=17 reflex=2");
            if(g_log) {
                char msg[160]{};
                std::snprintf(msg,sizeof(msg),"RUNTIME-CONTROLLER-PERF: stage=first-draw scope=%s t_ms=%lu elapsed_ms=%lu",
                    scope==1?"MENU":"PAUSE",static_cast<unsigned long>(GetTickCount()),
                    static_cast<unsigned long>(DWORD(GetTickCount()-panel_started)));
                log_line(msg);
            }
        }
    }
    if(g_log && previous>=1 && previous<=2 && previous!=g_controller_drawn_scope) {
        auto& trace=g_controller_companion_trace[previous-1];
        char msg[320]{};
        std::snprintf(msg,sizeof(msg),
            "RUNTIME-CONTROLLER-COMPANION: close scope=%s frames=%u applied=%u refused=%u scope_mismatch=%u",
            previous==1?"MENU":"PAUSE",trace.frames,trace.accepted,trace.rejected,trace.scope_mismatch);
        log_line(msg);
        trace={};
    }
#endif
    const auto original=reinterpret_cast<void (__cdecl*)()>(
        g_standalone_flip_original.load(std::memory_order_acquire));
    if(original)original();
#ifdef RAYMAN2FIX_BUNDLED_SDL3
    // Also refresh on the verified VIDEO flip route used in MENU.
    // The acquisition function still requires the original camera thread.
    poll_sdl3_native();
    // Prepare the exact active language/device art in the authenticated
    // parent menu, after presenting its frame. Never prewarm in gameplay.
    static DWORD last_prewarm=0;
    const DWORD now=GetTickCount();
    if(prewarm && !scope && g_controller_activity_tick && game_window_is_foreground() &&
       (!last_prewarm || DWORD(now-last_prewarm)>=1000u)) {
        last_prewarm=now;
        r2fix::warm_controller_info_overlay(controller_info_locale(),g_controller_connected,g_controller_family,g_hud_scale);
    }
#endif
}
#endif
constexpr float kInternalGlideWidth = 1024.0f;
using PlainSpriteFn = void (__cdecl*)(r2fix::HudVertex*, float, void*);
using UvSpriteFn = void (__cdecl*)(r2fix::HudVertex*, float*, float, void*);
using ColorSpriteFn = void (__cdecl*)(r2fix::HudVertex*, void*, float, void*);

void report_first(std::atomic<bool>& flag, const char* line) {
    if (!flag.exchange(true, std::memory_order_relaxed))
        log_line(line);
}

// Diagnostic only. The native GLI entry calls the downstream driver
// synchronously, so the same render thread holds the percent inputs.
// Compare original/mapped percent X to the final DRIVER pixel X.
void probe_native_2d_driver(const r2fix::HudVertex* quad,
                            const char* driver) {
    if (!quad || !g_native_2d_call_depth ||
        g_current_native_route>=4)return;
    float min_x=quad[0].x,max_x=quad[0].x;
    float min_y=quad[0].y,max_y=quad[0].y;
    for(unsigned i=0;i<4;++i) {
        if(!std::isfinite(quad[i].x) || !std::isfinite(quad[i].y) ||
           !std::isfinite(quad[i].reciprocal_z) ||
           std::fabs(quad[i].x)>16384.0f ||
           std::fabs(quad[i].y)>16384.0f)
            return;
        if(quad[i].x<min_x)min_x=quad[i].x;
        if(quad[i].x>max_x)max_x=quad[i].x;
        if(quad[i].y<min_y)min_y=quad[i].y;
        if(quad[i].y>max_y)max_y=quad[i].y;
    }
    // Diagnostic Y range only: no effect on rendering policy.
    if(min_y<550.0f || max_y>850.0f)return;
    const unsigned sample=g_bottom_driver_samples[
        g_current_native_route].fetch_add(1,std::memory_order_relaxed);
    if(sample>=3)return;
    const char* route[4]={"glyph","screen-image","frame","other"};
    char line[290]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-HUD-DRIVER: sample=%u route=%s callback=%s original_x=%.2f..%.2f mapped_x=%.2f..%.2f vertex_x=%.1f..%.1f vertex_y=%.1f..%.1f (read-only)",
        sample+1,route[g_current_native_route],driver,
        double(g_native_input_left),double(g_native_input_right),
        double(g_native_mapped_left),double(g_native_mapped_right),
        double(min_x),double(max_x),double(min_y),double(max_y));
    log_line(line);
}
// Narrow, passive probe of the second renderer path seen in the owner's
// 18:36 Wine trace: x=0..1024, y=34..618, reciprocal_z=0.
// The callback's return RVA is logged to locate its game-side producer;
//// the sprite is never suppressed, stretched or reprojected.
void probe_cinematic_uv_source(const r2fix::HudVertex* quad,
                               const void* caller) {
    if(!g_log || !g_remove_cinematic_bars || !quad)return;
    r2fix::ScreenQuadGeometry b{};
    if(!r2fix::inspect_screen_quad_geometry(quad,b) ||
       !r2fix::is_inset_full_width_uv_probe(b,1024.0f,768.0f))
        return;
    const DWORD started=g_native_2d_probe_start_ms.load(
        std::memory_order_relaxed);
    const DWORD elapsed=started ? GetTickCount()-started : 0;
    const unsigned phase=elapsed<25000 ? 0u : elapsed<75000 ? 1u :
                         elapsed<140000 ? 2u : 3u;
    const unsigned n=g_cinematic_uv_phase_samples[phase].fetch_add(
        1,std::memory_order_relaxed);
    if(n>=4u)return;
    std::uint32_t rva=0;
    const bool game_source=r2fix::executable_callsite_rva(
        reinterpret_cast<std::uintptr_t>(caller),
        g_approved_exe_base.load(std::memory_order_acquire),
        g_approved_exe_size.load(std::memory_order_acquire),rva);
    char msg[320]{};
    std::snprintf(msg,sizeof(msg),
        "RUNTIME-CINEMATIC-UV: phase=%u sample=%u caller_rva=0x%08X game_source=%u x=%.1f..%.1f y=%.1f..%.1f gaps_top=%.1f bottom=%.1f reciprocal_z=%.4f..%.4f (read-only; not identified as a movie)",
        phase,n+1u,game_source ? unsigned(rva) : 0u,
        unsigned(game_source),double(b.left),double(b.right),
        double(b.top),double(b.bottom),
        double(b.top),double(768.0f-b.bottom),
        double(b.min_reciprocal_z),double(b.max_reciprocal_z));
    log_line(msg);
}

// Read-only: sample sprites which bypass GLI_vDraw2DSpriteWithPercent.
// The native 2D font/panel quads are already verified at driver level.
// The unknown UV path may have reciprocal-Z=0; do NOT auto-scale it.
void probe_unrouted_lower_sprite(const r2fix::HudVertex* quad,
                                 unsigned kind,const void* caller) {
    if (!quad || kind>=3) return;
    g_unrouted_sprite_totals[kind].fetch_add(1,std::memory_order_relaxed);
    const DWORD started=g_native_2d_probe_start_ms.load(
        std::memory_order_acquire);
    if (!started || GetTickCount()-started<25000) return;
    r2fix::ScreenQuadGeometry b{};
    const bool valid=r2fix::inspect_screen_quad_geometry(quad,b);
    if(kind==1) {
        // This frame counter is already read-only geometry telemetry.
        // It is NOT proof that the bottom frame belongs to Murfy.
        const unsigned phase=g_native_bottom_2d[2].calls.load(
            std::memory_order_relaxed)>0 ? 1u : 0u;
        g_uv_phase_calls[phase].fetch_add(1,std::memory_order_relaxed);
        if(valid) g_uv_phase_valid[phase].fetch_add(
            1,std::memory_order_relaxed);
        const bool near_canvas=valid &&
            b.left>=-256.0f && b.right<=1280.0f &&
            b.top>=-256.0f && b.bottom<=1024.0f;
        if(near_canvas) g_uv_phase_near_canvas[phase].fetch_add(
            1,std::memory_order_relaxed);
        const unsigned sample=g_uv_phase_samples[phase].fetch_add(
            1,std::memory_order_relaxed);
        if(sample<4 && g_log) {
            char msg[300]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-HUD-UV-GEOMETRY: phase=%s sample=%u valid=%u near_canvas=%u x=%.1f..%.1f y=%.1f..%.1f reciprocal_z=%.4f..%.4f (read-only; sprite identity unknown)",
                phase ? "after-bottom-frame" : "before-bottom-frame",
                sample+1,unsigned(valid),unsigned(near_canvas),
                valid ? double(b.left) : 0.0,
                valid ? double(b.right) : 0.0,
                valid ? double(b.top) : 0.0,
                valid ? double(b.bottom) : 0.0,
                valid ? double(b.min_reciprocal_z) : 0.0,
                valid ? double(b.max_reciprocal_z) : 0.0);
            log_line(msg);
        }
    }
    if(kind==0 &&
       g_native_bottom_2d[2].calls.load(std::memory_order_relaxed)>0) {
        std::uint32_t rva=0;
        const auto base=g_approved_exe_base.load(std::memory_order_acquire);
        const auto size=g_approved_exe_size.load(std::memory_order_acquire);
        if(!r2fix::executable_callsite_rva(
              reinterpret_cast<std::uintptr_t>(caller),base,size,rva) ||
           rva==UINT32_MAX) {
            g_postframe_plain_external.fetch_add(
                1,std::memory_order_relaxed);
        } else {
            const auto key=rva+1u;
            bool found=false;
            for(auto& slot:g_postframe_plain_callers) {
                auto current=slot.code_key.load(std::memory_order_acquire);
                if(!current) {
                    slot.code_key.compare_exchange_strong(
                        current,key,std::memory_order_acq_rel);
                    current=slot.code_key.load(std::memory_order_acquire);
                }
                if(current!=key)continue;
                found=true;
                slot.count.fetch_add(1,std::memory_order_relaxed);
                if(valid && r2fix::is_lower_screen_probe(b)) {
                    slot.lower.fetch_add(1,std::memory_order_relaxed);
                    const unsigned n=slot.samples.fetch_add(
                        1,std::memory_order_relaxed);
                    if(n<2 && g_log) {
                        char message[240]{};
                        std::snprintf(message,sizeof(message),
                            "RUNTIME-HUD-PLAIN-CALLSITE: rva=0x%08X sample=%u x=%.1f..%.1f y=%.1f..%.1f (native game code, read-only; sprite identity unknown)",
                            unsigned(rva),n+1,
                            double(b.left),double(b.right),
                            double(b.top),double(b.bottom));
                        log_line(message);
                    }
                }
                break;
            }
            if(!found)g_postframe_plain_overflow.fetch_add(
                1,std::memory_order_relaxed);
        }
    }
    if(kind==0 && valid &&
       g_native_bottom_2d[2].calls.load(std::memory_order_relaxed)>0) {
        const unsigned role=static_cast<unsigned>(g_last_adjusted_camera_role);
        g_postframe_plain_by_camera[role].fetch_add(
            1,std::memory_order_relaxed);
        if(r2fix::is_lower_screen_probe(b)) {
            const unsigned region=r2fix::screen_quad_probe_sector(
                b,kInternalGlideWidth);
            g_postframe_lower_by_camera[role][region].fetch_add(
                1,std::memory_order_relaxed);
            const unsigned sample=g_postframe_lower_camera_examples[role][region]
                .fetch_add(1,std::memory_order_relaxed);
            if(sample<2 && g_log) {
                const char* labels[3]={"unknown","world","screen-world"};
                const char* regions[3]={"left","center","right"};
                char line[290]{};
                std::snprintf(line,sizeof(line),
                    "RUNTIME-HUD-CAMERA-CORRELATION: last_adjusted=%s region=%s sample=%u x=%.1f..%.1f y=%.1f..%.1f reciprocal_z=%.3f..%.3f (read-only; last-camera hint, not sprite identity)",
                    labels[role],regions[region],sample+1,
                    double(b.left),double(b.right),
                    double(b.top),double(b.bottom),
                    double(b.min_reciprocal_z),
                    double(b.max_reciprocal_z));
                log_line(line);
            }
        }
    }
    if(!valid || !r2fix::is_lower_screen_probe(b)) return;
    const unsigned sector=r2fix::screen_quad_probe_sector(
        b,kInternalGlideWidth);
    g_unrouted_lower_counts[kind][sector].fetch_add(
        1,std::memory_order_relaxed);
    const unsigned index=g_unrouted_lower_examples[kind][sector]
        .fetch_add(1,std::memory_order_relaxed);
    if(index>=2 || !g_log) return;
    const char* types[3]={"plain","uv","colored"};
    const char* regions[3]={"left","center","right"};
    char message[300]{};
    std::snprintf(message,sizeof(message),
        "RUNTIME-HUD-UNROUTED: callback=%s region=%s sample=%u x=%.1f..%.1f y=%.1f..%.1f reciprocal_z=%.4f..%.4f native_2d_screen_quad=%u (read-only; may be world sprite)",
        types[kind],regions[sector],index+1,
        double(b.left),double(b.right),double(b.top),double(b.bottom),
        double(b.min_reciprocal_z),double(b.max_reciprocal_z),
        unsigned(r2fix::is_screen_sprite_quad(quad)));
    log_line(message);
}

using BlackPolygonFn=void (__cdecl*)(int,int,int,int);
void __cdecl cinematic_black_polygon(int x0,int y0,int x1,int y1) {
    const auto original=reinterpret_cast<BlackPolygonFn>(
        g_black_polygon_original.load(std::memory_order_acquire));
    if(!original)return;
    // Intentionally precise: an equivalent-looking rectangle drawn by
    // another game route must not be suppressed.
    std::uint32_t source_rva=0;
    const bool game_source=r2fix::executable_callsite_rva(
        reinterpret_cast<std::uintptr_t>(_ReturnAddress()),
        g_approved_exe_base.load(std::memory_order_acquire),
        g_approved_exe_size.load(std::memory_order_acquire),source_rva);
    const r2fix::CinematicBlackPolygon candidate=game_source ?
        r2fix::classify_cinematic_black_polygon(
            source_rva,x0,y0,x1,y1,1024,768) :
        r2fix::CinematicBlackPolygon::Preserve;
    unsigned site=4;
    switch(source_rva) {
    case 0x2082Du: site=0;break; // native TOP mask
    case 0x20847u: site=1;break; // native BOTTOM mask
    case 0x2085Eu: site=2;break; // native LEFT mask
    case 0x20878u: site=3;break; // native RIGHT mask
    default:break;
    }
    // Blue-background regression was confirmed with direct mask hiding.
    // NEVER suppress these downstream masks now. In source-side mode,
    // native viewport bounds are extended BEFORE the scene is drawn.
    constexpr bool skip=false;
    if(site<4u && g_log) {
        const unsigned n=g_black_polygon_source_samples[site].fetch_add(
            1,std::memory_order_relaxed);
        if(n<3u) {
            char msg[290]{};
            std::snprintf(msg,sizeof(msg),
                "RUNTIME-GLIDRV-BLACK-POLYGON: source_rva=0x%08X sample=%u rect_x0_y0_x1_y1=%d,%d,%d,%d candidate=%u suppressed=%u (native viewport mask; experimental)",
                unsigned(source_rva),n+1,x0,y0,x1,y1,
                unsigned(candidate),unsigned(skip));
            log_line(msg);
        }
    }
    original(x0,y0,x1,y1);
}

void __cdecl hud_plain_sprite(r2fix::HudVertex* quad, float z, void* globals) {
    const auto original = reinterpret_cast<PlainSpriteFn>(
        g_plain_sprite_original.load(std::memory_order_acquire));
    if (!original) return;
    report_first(g_plain_seen, "RUNTIME-HUD: plain sprite callback reached");
    if (g_native_2d_call_depth!=0) {
        probe_native_2d_driver(quad,"plain");
        // The shared native percent entry already transformed X.
        // Never apply the same 4:3 affine transform twice.
        g_native_2d_passthrough_plain.fetch_add(1,std::memory_order_relaxed);
        original(quad,z,globals);
        return;
    }
    probe_unrouted_lower_sprite(quad,0,_ReturnAddress());
    if (g_hud_scale >= 1.0f || !r2fix::is_screen_sprite_quad(quad)) {
        original(quad, z, globals);
        return;
    }
    report_first(g_plain_corrected, "RUNTIME-HUD: plain sprite 4:3 correction applied");
    r2fix::HudVertex centered[4];
    std::memcpy(centered, quad, sizeof(centered));
    r2fix::center_screen_sprite_quad(centered, kInternalGlideWidth, g_hud_scale);
    original(centered, z, globals);
}

void __cdecl hud_uv_sprite(r2fix::HudVertex* quad, float* uv,
                           float z, void* globals) {
    const auto original = reinterpret_cast<UvSpriteFn>(
        g_uv_sprite_original.load(std::memory_order_acquire));
    if (!original) return;
    report_first(g_uv_seen, "RUNTIME-HUD: UV sprite callback reached");
    if (g_native_2d_call_depth!=0) {
        probe_native_2d_driver(quad,"uv");
        g_native_2d_passthrough_uv.fetch_add(1,std::memory_order_relaxed);
        original(quad,uv,z,globals);
        return;
    }
    probe_cinematic_uv_source(quad,_ReturnAddress());
    probe_unrouted_lower_sprite(quad,1,_ReturnAddress());
    if (g_hud_scale >= 1.0f || !r2fix::is_screen_sprite_quad(quad)) {
        original(quad, uv, z, globals);
        return;
    }
    report_first(g_uv_corrected, "RUNTIME-HUD: UV sprite 4:3 correction applied");
    r2fix::HudVertex centered[4];
    std::memcpy(centered, quad, sizeof(centered));
    r2fix::center_screen_sprite_quad(centered, kInternalGlideWidth, g_hud_scale);
    original(centered, uv, z, globals);
}


#if defined(RAYMAN2FIX_GRAPHICS_INFO_PROTO) && RAYMAN2FIX_GRAPHICS_INFO_PROTO
// The approved EXE's colored GLI callback receives a stack-built
// 4×32-bit secondary font palette, independent of the vertex colors.
// Read it via checked process memory. Never modify the game's source
// palette; any read-only information style uses a separate local copy.
bool snapshot_native_glyph_palette(const void* ptr,
                                   std::uint32_t (&words)[4]) noexcept {
    if(!ptr)return false;
    MEMORY_BASIC_INFORMATION m{};
    if(VirtualQuery(ptr,&m,sizeof(m))!=sizeof(m) ||
       m.State!=MEM_COMMIT || (m.Protect&(PAGE_GUARD|PAGE_NOACCESS)))
        return false;
    const DWORD protection=m.Protect&0xffu;
    if(protection!=PAGE_READONLY && protection!=PAGE_READWRITE &&
       protection!=PAGE_WRITECOPY && protection!=PAGE_EXECUTE_READ &&
       protection!=PAGE_EXECUTE_READWRITE &&
       protection!=PAGE_EXECUTE_WRITECOPY)return false;
    const auto address=reinterpret_cast<std::uintptr_t>(ptr);
    const auto begin=reinterpret_cast<std::uintptr_t>(m.BaseAddress);
    if(address<begin || m.RegionSize<sizeof(words) ||
       address-begin>m.RegionSize-sizeof(words))return false;
    SIZE_T bytes_read=0;
    return ReadProcessMemory(GetCurrentProcess(),ptr,words,
                             sizeof(words),&bytes_read)!=0 &&
           bytes_read==sizeof(words);
}
void trace_native_information_glyph_palette(const r2fix::HudVertex* quad,
                                             const void* colors) noexcept {
    // Cap at 4 glyph rows x 4 native focus positions = 16 lines for the
    // entire session, even at 60 FPS. Never log raw process addresses.
    if(!quad || !g_native_info_remapped_glyph ||
       g_native_2d_call_depth==0u)return;
    const unsigned source=g_native_info_source_row;
    const int focus=r2fix::native_graphics_info_focus_row();
    if(source<1u || source>4u || focus<1 || focus>4)return;
    const std::uint32_t bit=
        r2fix::graphics_info_material_sample_bit(source,focus);
    if(!bit)return;
    if(g_native_info_material_pairs_seen.fetch_or(
           bit,std::memory_order_relaxed)&bit)return;
    std::uint32_t words[4]{};
    const bool readable=snapshot_native_glyph_palette(colors,words);
    char line[240]{};
    if(readable)
        std::snprintf(line,sizeof(line),
            "RUNTIME-GRAPHICS-MATERIAL: focus=%d row=%u raw_dwords=%08X,%08X,%08X,%08X vertex0=%08X source=verified-native-glyph no-color-write=1",
            focus,source,unsigned(words[0]),unsigned(words[1]),
            unsigned(words[2]),unsigned(words[3]),
            unsigned(quad[0].packed_color));
    else
        std::snprintf(line,sizeof(line),
            "RUNTIME-GRAPHICS-MATERIAL: focus=%d row=%u readable=0 no-color-write=1",
            focus,source);
    log_line(line);
}
#endif

void __cdecl hud_color_sprite(r2fix::HudVertex* quad, void* colors,
                              float z, void* globals) {
    const auto original = reinterpret_cast<ColorSpriteFn>(
        g_color_sprite_original.load(std::memory_order_acquire));
    if (!original) return;
    report_first(g_color_seen, "RUNTIME-HUD: colored sprite callback reached");
#if defined(RAYMAN2FIX_GRAPHICS_INFO_PROTO) && RAYMAN2FIX_GRAPHICS_INFO_PROTO
    // The owner's screenshot/log proved native focus tint came from
    // the separate colored-GLI palette (not just vertex packed_color):
    // FFFFFF78 for the highlighted item; FF6EBEFF for normal text.
    // Keep the 16 raw diagnostic samples and replace only the four
    // source-verified VIDEO glyph rows with a local, invariant palette.
    trace_native_information_glyph_palette(quad,colors);
    if(g_native_info_remapped_glyph && g_native_2d_call_depth!=0u &&
       g_native_info_source_row>=1u && g_native_info_source_row<=4u &&
       r2fix::native_graphics_info_focus_row()>=1 && quad &&
       r2fix::is_screen_sprite_quad(quad)) {
        std::uint32_t native_colors[4]{},fixed_colors[4]{};
        const bool readable=snapshot_native_glyph_palette(
            colors,native_colors);
        if(readable && r2fix::static_video_information_palette(
                native_colors,fixed_colors,true,
                g_native_info_source_row,
                r2fix::native_graphics_info_focus_row())) {
            r2fix::HudVertex styled[4]{};
            std::memcpy(styled,quad,sizeof(styled));
            if(r2fix::tint_native_information_glyph(styled,true)) {
                probe_native_2d_driver(quad,"colored");
                g_native_2d_passthrough_color.fetch_add(
                    1,std::memory_order_relaxed);
                if(g_native_info_static_palette_quads.fetch_add(
                        1u,std::memory_order_relaxed)==0u)
                    log_line("RUNTIME-GRAPHICS-STYLE: status=static-information-palette-active copy=vertex-and-4colors native-focus-ignored=1 original-material-untouched=1 brightness-and-butterfly=untouched");
                original(styled,fixed_colors,z,globals);
                return;
            }
        }
    }
#endif
    if (g_native_2d_call_depth!=0) {
        probe_native_2d_driver(quad,"colored");
        g_native_2d_passthrough_color.fetch_add(1,std::memory_order_relaxed);
        original(quad,colors,z,globals);
        return;
    }
    probe_unrouted_lower_sprite(quad,2,_ReturnAddress());
    if (g_hud_scale >= 1.0f || !r2fix::is_screen_sprite_quad(quad)) {
        original(quad, colors, z, globals);
        return;
    }
    report_first(g_color_corrected, "RUNTIME-HUD: colored sprite 4:3 correction applied");
    r2fix::HudVertex centered[4];
    std::memcpy(centered, quad, sizeof(centered));
    r2fix::center_screen_sprite_quad(centered, kInternalGlideWidth, g_hud_scale);
    original(centered, colors, z, globals);
}

bool executable_callback(const void* address) {
    MEMORY_BASIC_INFORMATION info{};
    if (!address || !VirtualQuery(address, &info, sizeof(info)) ||
        info.State != MEM_COMMIT || (info.Protect & PAGE_GUARD))
        return false;
    const DWORD protection = info.Protect & 0xff;
    return protection == PAGE_EXECUTE ||
           protection == PAGE_EXECUTE_READ ||
           protection == PAGE_EXECUTE_READWRITE ||
           protection == PAGE_EXECUTE_WRITECOPY;
}

bool writable_callback_slot(std::uintptr_t address) {
    const void* slot = reinterpret_cast<const void*>(address);
    MEMORY_BASIC_INFORMATION info{};
    if (!slot || !VirtualQuery(slot, &info, sizeof(info)) ||
        info.State != MEM_COMMIT || (info.Protect & PAGE_GUARD))
        return false;
    const DWORD protection = info.Protect & 0xff;
    return protection == PAGE_READWRITE ||
           protection == PAGE_WRITECOPY ||
           protection == PAGE_EXECUTE_READWRITE ||
           protection == PAGE_EXECUTE_WRITECOPY;
}

void install_callback(void* volatile* slot, void* replacement,
                      std::atomic<void*>& original, const char* message,
                      bool& logged) {
    if (!writable_callback_slot(reinterpret_cast<std::uintptr_t>(slot))) return;
    void* current = InterlockedCompareExchangePointer(slot, nullptr, nullptr);
    if (!current || current == replacement || !executable_callback(current))
        return;
    original.store(current, std::memory_order_release);
    if (InterlockedCompareExchangePointer(slot, replacement, current) == current &&
        !logged) {
        logged = true;
        log_line(message);
    }
}

void report_overlay_source_counts(const char* when) {
    char status[278]{};
    std::snprintf(status,sizeof(status),
        "RUNTIME-OVERLAY-SOURCE: checkpoint=%s installed=%u total_invocations=%u ui_viewport_invocations=%u corrected=%u after_first_frame=%u after_first_glyph=%u (native source-stage, read-only counters)",
        when,unsigned(g_overlay_source_patch_enabled.load(
                           std::memory_order_acquire)),
        g_overlay_source_entry_calls.load(std::memory_order_relaxed),
        g_overlay_source_ui_calls.load(std::memory_order_relaxed),
        g_overlay_source_corrected_calls.load(std::memory_order_relaxed),
        g_overlay_source_after_frame.load(std::memory_order_relaxed),
        g_overlay_source_after_glyph.load(std::memory_order_relaxed));
    log_line(status);
    char callers[306]{};
    std::snprintf(callers,sizeof(callers),
        "RUNTIME-OVERLAY-SOURCE-ROUTES: checkpoint=%s actor409=%u actor_other=%u text_a=%u text_b=%u other=%u after_frame_actor409=%u actor_other=%u text_a=%u text_b=%u other=%u (approved CD return RVAs)",
        when,
        g_overlay_source_routes[0].load(std::memory_order_relaxed),
        g_overlay_source_routes[1].load(std::memory_order_relaxed),
        g_overlay_source_routes[2].load(std::memory_order_relaxed),
        g_overlay_source_routes[3].load(std::memory_order_relaxed),
        g_overlay_source_routes[4].load(std::memory_order_relaxed),
        g_overlay_source_routes_after_frame[0].load(std::memory_order_relaxed),
        g_overlay_source_routes_after_frame[1].load(std::memory_order_relaxed),
        g_overlay_source_routes_after_frame[2].load(std::memory_order_relaxed),
        g_overlay_source_routes_after_frame[3].load(std::memory_order_relaxed),
        g_overlay_source_routes_after_frame[4].load(std::memory_order_relaxed));
    log_line(callers);
}

void report_superimposed_counts_after_frame(const char* when,
                                          DWORD elapsed_ms) {
    const unsigned counts[6]={
        g_superimposed_proc_calls[0].load(std::memory_order_relaxed),
        g_superimposed_proc_calls[1].load(std::memory_order_relaxed),
        g_superimposed_proc_calls[2].load(std::memory_order_relaxed),
        g_superimposed_proc_calls[3].load(std::memory_order_relaxed),
        g_superimposed_proc_calls[4].load(std::memory_order_relaxed),
        g_superimposed_proc_calls[5].load(std::memory_order_relaxed)
    };
    const unsigned after[6]={
        g_superimposed_proc_after_frame[0].load(std::memory_order_relaxed),
        g_superimposed_proc_after_frame[1].load(std::memory_order_relaxed),
        g_superimposed_proc_after_frame[2].load(std::memory_order_relaxed),
        g_superimposed_proc_after_frame[3].load(std::memory_order_relaxed),
        g_superimposed_proc_after_frame[4].load(std::memory_order_relaxed),
        g_superimposed_proc_after_frame[5].load(std::memory_order_relaxed)
    };
    char line[330]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-OVERLAY-ACTOR: checkpoint=%s after_first_frame_ms=%lu total_409..413=%u,%u,%u,%u,%u other=%u after_frame_409..413=%u,%u,%u,%u,%u other=%u (read-only, not actor identity)",
        when,static_cast<unsigned long>(elapsed_ms),
        counts[0],counts[1],counts[2],counts[3],counts[4],counts[5],
        after[0],after[1],after[2],after[3],after[4],after[5]);
    log_line(line);
}

void report_panel_glyph_geometry(const char* when,
                                 DWORD elapsed_ms) {
    const unsigned glyphs=g_frame_overlap_glyphs.load(
        std::memory_order_relaxed);
    const int min_x=g_frame_overlap_min_x100.load(
        std::memory_order_relaxed);
    const int max_x=g_frame_overlap_max_x100.load(
        std::memory_order_relaxed);
    char event[290]{};
    std::snprintf(event,sizeof(event),
        "RUNTIME-HUD-PANEL-LINK: checkpoint=%s after_first_frame_ms=%lu glyphs_overlap_y=%u glyphs_outside_x=%u glyph_x_min=%.2f glyph_x_max=%.2f (original percent; first lower frame as reference, identity unverified)",
        when,static_cast<unsigned long>(elapsed_ms),glyphs,
        g_frame_overlap_outside_x.load(std::memory_order_relaxed),
        glyphs ? double(min_x)/100.0 : 0.0,
        glyphs ? double(max_x)/100.0 : 0.0);
    log_line(event);
}

DWORD WINAPI monitor_hud_callbacks(void*) {
    auto* module = reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
    if (!module) return 0;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    const auto* pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(module + dos->e_lfanew);
    if (pe->Signature != IMAGE_NT_SIGNATURE ||
        pe->OptionalHeader.SizeOfImage < kColorSpriteSlotRva + sizeof(void*)) {
        log_line("RUNTIME-HUD: callback slots outside approved executable image");
        return 0;
    }
    // Diagnostic callback return RVAs use the PE bounds validated above.
    // No absolute process address is written to the log.
    g_approved_exe_base.store(
        reinterpret_cast<std::uintptr_t>(module),
        std::memory_order_release);
    g_approved_exe_size.store(
        pe->OptionalHeader.SizeOfImage,std::memory_order_release);
    // The renderer initializes these callbacks after the early DLL injection.
    // Keep them patched if the game later recreates its Glide driver.
    auto* plain = reinterpret_cast<void* volatile*>(
        const_cast<BYTE*>(module + kPlainSpriteSlotRva));
    auto* uv = reinterpret_cast<void* volatile*>(
        const_cast<BYTE*>(module + kUvSpriteSlotRva));
    auto* colors = reinterpret_cast<void* volatile*>(
        const_cast<BYTE*>(module + kColorSpriteSlotRva));
    auto* black_polygon = reinterpret_cast<void* volatile*>(
        const_cast<BYTE*>(module + kBlackPolygonSlotRva));
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE
    auto* video_flip = reinterpret_cast<void* volatile*>(
        const_cast<BYTE*>(module + kStandaloneFlipSlotRva));
    bool video_flip_logged=false;
#endif
    bool black_polygon_logged = false;
    bool plain_logged = false;
    bool uv_logged = false;
    bool color_logged = false;
    log_line("RUNTIME-HUD: 4:3 sprite callback monitor started");
    unsigned frame_relative_reports=0;
    unsigned glyph_relative_reports=0;
    constexpr DWORD kAfterFrameProbeMs[]={2000,5000,10000,20000};
    for (unsigned iteration = 0;; ++iteration) {
        const DWORD first=g_first_lower_frame_tick.load(
            std::memory_order_acquire);
        if(kResearchProbes && first && frame_relative_reports<4) {
            const DWORD elapsed=GetTickCount()-first;
            if(elapsed>=kAfterFrameProbeMs[frame_relative_reports]) {
                const char* labels[]={"plus2s","plus5s","plus10s","plus20s"};
                report_panel_glyph_geometry(
                    labels[frame_relative_reports],elapsed);
                report_superimposed_counts_after_frame(
                    labels[frame_relative_reports],elapsed);
                report_overlay_source_counts(
                    labels[frame_relative_reports]);
                ++frame_relative_reports;
            }
        }
        // Independent checkpoint schedule anchored to the first glyph
        // actually overlapping the frame, not to frame creation.
        const DWORD first_glyph=g_first_frame_overlap_glyph_tick.load(
            std::memory_order_acquire);
        if(kResearchProbes && first_glyph && glyph_relative_reports<3) {
            const DWORD elapsed=GetTickCount()-first_glyph;
            if(elapsed>=kAfterFrameProbeMs[glyph_relative_reports]) {
                const DWORD frame_tick=g_first_lower_frame_tick.load(
                    std::memory_order_acquire);
                const char* labels[]={
                    "after-glyph-plus2s","after-glyph-plus5s",
                    "after-glyph-plus10s"
                };
                report_panel_glyph_geometry(
                    labels[glyph_relative_reports],
                    frame_tick ? GetTickCount()-frame_tick : elapsed);
                report_overlay_source_counts(
                    labels[glyph_relative_reports]);
                ++glyph_relative_reports;
            }
        }
        // The game registers its GLI driver exports after DLL injection.
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE
        install_callback(video_flip,
            reinterpret_cast<void*>(&standalone_video_flip),
            g_standalone_flip_original,
            "RUNTIME-STANDALONE-VIDEO: verified-native-flip-hook-installed no-extra-window=1",
            video_flip_logged);
#endif
        // Keep the native black-polygon hook installed across driver reloads.
        // The path is strictly opt-in and never touches 4:3 side masks.
        if(g_remove_cinematic_bars)
            install_callback(black_polygon,
                reinterpret_cast<void*>(&cinematic_black_polygon),
                g_black_polygon_original,
                "RUNTIME-GLIDRV-BLACK-POLYGON: passive callback monitor installed (native source-side fill; no downstream suppression)",
                black_polygon_logged);
        install_callback(plain, reinterpret_cast<void*>(&hud_plain_sprite),
                         g_plain_sprite_original,
                         "RUNTIME-HUD: centered 4:3 screen-space sprites enabled",
                         plain_logged);
        install_callback(uv, reinterpret_cast<void*>(&hud_uv_sprite),
                         g_uv_sprite_original,
                         "RUNTIME-HUD: centered 4:3 UV sprites enabled",
                         uv_logged);
        install_callback(colors, reinterpret_cast<void*>(&hud_color_sprite),
                         g_color_sprite_original,
                         "RUNTIME-HUD: centered 4:3 colored sprites enabled",
                         color_logged);
        if (kResearchProbes &&
            (iteration == 10 || iteration == 80 || iteration == 120 ||
             iteration == 150 || iteration == 170 || iteration == 180)) {
            // No raw addresses or personal data; useful if callbacks never
            // become available, or become available but never execute.
            char status[160]{};
            std::snprintf(status, sizeof(status),
                          "RUNTIME-HUD: callback installed plain=%d uv=%d colors=%d; invoked plain=%d uv=%d colors=%d",
                          plain_logged ? 1 : 0, uv_logged ? 1 : 0, color_logged ? 1 : 0,
                          g_plain_seen.load() ? 1 : 0, g_uv_seen.load() ? 1 : 0,
                          g_color_seen.load() ? 1 : 0);
            log_line(status);
            char native_2d_status[236]{};
            std::snprintf(native_2d_status,sizeof(native_2d_status),
                "RUNTIME-HUD: native2d at=%us total=%u downstream_plain=%u downstream_uv=%u downstream_colored=%u",
                unsigned(iteration/2),
                g_native_2d_calls.load(std::memory_order_relaxed),
                g_native_2d_passthrough_plain.load(std::memory_order_relaxed),
                g_native_2d_passthrough_uv.load(std::memory_order_relaxed),
                g_native_2d_passthrough_color.load(std::memory_order_relaxed));
            log_line(native_2d_status);
            const char* overlay_time_labels[]={
                "at5s","at40s","at60s","at75s","at85s","at90s"
            };
            const unsigned overlay_index=
                iteration==10 ? 0u : iteration==80 ? 1u :
                iteration==120 ? 2u : iteration==150 ? 3u :
                iteration==170 ? 4u : 5u;
            report_overlay_source_counts(overlay_time_labels[overlay_index]);
            char source_counts[235]{};
            std::snprintf(source_counts,sizeof(source_counts),
                "RUNTIME-HUD-ROUTE: at=%us glyph=%u image=%u frame=%u other=%u (native input producers)",
                unsigned(iteration/2),
                g_native_2d_producers[0].load(std::memory_order_relaxed),
                g_native_2d_producers[1].load(std::memory_order_relaxed),
                g_native_2d_producers[2].load(std::memory_order_relaxed),
                g_native_2d_producers[3].load(std::memory_order_relaxed));
            log_line(source_counts);
            if (iteration>=80) {
                char actor_msg[252]{};
                std::snprintf(actor_msg,sizeof(actor_msg),
                    "RUNTIME-OVERLAY-ACTOR: at=%us proc409=%u proc410=%u proc411=%u proc412=%u proc413=%u others=%u after_frame409=%u after_frame410=%u (read-only)",
                    unsigned(iteration/2),
                    g_superimposed_proc_calls[0].load(std::memory_order_relaxed),
                    g_superimposed_proc_calls[1].load(std::memory_order_relaxed),
                    g_superimposed_proc_calls[2].load(std::memory_order_relaxed),
                    g_superimposed_proc_calls[3].load(std::memory_order_relaxed),
                    g_superimposed_proc_calls[4].load(std::memory_order_relaxed),
                    g_superimposed_proc_calls[5].load(std::memory_order_relaxed),
                    g_superimposed_proc_after_frame[0].load(std::memory_order_relaxed),
                    g_superimposed_proc_after_frame[1].load(std::memory_order_relaxed));
                log_line(actor_msg);
                const DWORD first=g_first_lower_frame_tick.load(
                    std::memory_order_acquire);
                if(first)report_panel_glyph_geometry(
                    "wall-time",GetTickCount()-first);
                const char* callback[3]={"plain","uv","colored"};
                for(unsigned k=0;k<3;++k) {
                    char extra[235]{};
                    std::snprintf(extra,sizeof(extra),
                        "RUNTIME-HUD-UNROUTED: at=%us callback=%s total=%u lower_left=%u lower_center=%u lower_right=%u (read-only)",
                        unsigned(iteration/2),callback[k],
                        g_unrouted_sprite_totals[k].load(
                            std::memory_order_relaxed),
                        g_unrouted_lower_counts[k][0].load(
                            std::memory_order_relaxed),
                        g_unrouted_lower_counts[k][1].load(
                            std::memory_order_relaxed),
                        g_unrouted_lower_counts[k][2].load(
                            std::memory_order_relaxed));
                    log_line(extra);
                }
                for(unsigned phase=0;phase<2;++phase) {
                    char uv_status[220]{};
                    std::snprintf(uv_status,sizeof(uv_status),
                        "RUNTIME-HUD-UV-GEOMETRY: at=%us phase=%s calls=%u valid=%u near_canvas=%u (read-only)",
                        unsigned(iteration/2),
                        phase ? "after-bottom-frame" : "before-bottom-frame",
                        g_uv_phase_calls[phase].load(
                            std::memory_order_relaxed),
                        g_uv_phase_valid[phase].load(
                            std::memory_order_relaxed),
                        g_uv_phase_near_canvas[phase].load(
                            std::memory_order_relaxed));
                    log_line(uv_status);
                }
                const char* camera_names[3]={
                    "unknown","world","screen-world"
                };
                for(unsigned role=0;role<3;++role) {
                    char diagnostic[290]{};
                    std::snprintf(diagnostic,sizeof(diagnostic),
                        "RUNTIME-HUD-CAMERA-CORRELATION: at=%us last_adjusted=%s camera_adjust_calls=%u plain_after_frame=%u lower_left=%u lower_center=%u lower_right=%u (read-only; thread-local hint)",
                        unsigned(iteration/2),camera_names[role],
                        g_camera_adjust_calls[role].load(
                            std::memory_order_relaxed),
                        g_postframe_plain_by_camera[role].load(
                            std::memory_order_relaxed),
                        g_postframe_lower_by_camera[role][0].load(
                            std::memory_order_relaxed),
                        g_postframe_lower_by_camera[role][1].load(
                            std::memory_order_relaxed),
                        g_postframe_lower_by_camera[role][2].load(
                            std::memory_order_relaxed));
                    log_line(diagnostic);
                }
                const char* bands[4]={
                    "y<30","30<=y<60","60<=y<72","y>=72"
                };
                for(unsigned k=0;k<4;++k) {
                    char glyphs[210]{};
                    std::snprintf(glyphs,sizeof(glyphs),
                        "RUNTIME-HUD-GLYPH-BANDS: at=%us after_first_bottom_frame band=%s glyphs=%u (read-only; no font ownership implied)",
                        unsigned(iteration/2),bands[k],
                        g_postframe_glyph_y_counts[k].load(
                            std::memory_order_relaxed));
                    log_line(glyphs);
                }
                for(const auto& slot:g_postframe_plain_callers) {
                    const auto key=slot.code_key.load(
                        std::memory_order_acquire);
                    if(!key)continue;
                    char caller[210]{};
                    std::snprintf(caller,sizeof(caller),
                        "RUNTIME-HUD-PLAIN-CALLSITE: at=%us rva=0x%08X count=%u lower=%u (approved game return RVA, read-only)",
                        unsigned(iteration/2),unsigned(key-1),
                        slot.count.load(std::memory_order_relaxed),
                        slot.lower.load(std::memory_order_relaxed));
                    log_line(caller);
                }
                char others[220]{};
                std::snprintf(others,sizeof(others),
                    "RUNTIME-HUD-PLAIN-CALLSITE: at=%us external=%u distinct_rva_overflow=%u (read-only)",
                    unsigned(iteration/2),
                    g_postframe_plain_external.load(std::memory_order_relaxed),
                    g_postframe_plain_overflow.load(std::memory_order_relaxed));
                log_line(others);
                const char* routes[3]={"glyph","screen-image","frame"};
                for(unsigned k=0;k<3;++k) {
                    const auto& stats=g_native_bottom_2d[k];
                    const unsigned n=stats.calls.load(
                        std::memory_order_relaxed);
                    const int low=stats.left_min.load(
                        std::memory_order_relaxed);
                    const int high=stats.right_max.load(
                        std::memory_order_relaxed);
                    char geo[240]{};
                    std::snprintf(geo,sizeof(geo),
                        "RUNTIME-HUD-BOTTOM: at=%us source=%s count=%u raw_min_x=%.2f raw_max_x=%.2f (native percent, before 4:3)",
                        unsigned(iteration/2),routes[k],n,
                        n?double(low)/100.0:0.0,
                        n?double(high)/100.0:0.0);
                    log_line(geo);
                }
            }
        }
        Sleep(500);
    }
}

void start_hud_monitor() {
    if (g_hud_scale >= 1.0f ||
        InterlockedCompareExchange(&g_hud_worker_started, 1, 0) != 0)
        return;
    HANDLE thread = CreateThread(nullptr, 0, monitor_hud_callbacks,
                                 nullptr, 0, nullptr);
    if (!thread) {
        InterlockedExchange(&g_hud_worker_started, 0);
        log_line("RUNTIME-HUD: could not create callback monitor thread");
        return;
    }
    CloseHandle(thread);
}
} // namespace

#ifdef RAYMAN2FIX_BUNDLED_SDL3
bool r2fix_sdl_controller_page() noexcept {
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE
    return controller_info_owns_page();
#else
    return false;
#endif
}
std::uint32_t r2fix_sdl_f1_actions() noexcept {
    return sdl_fresh_actions(r2fix::PadContext::gameplay) &
        (r2fix::pad_action_bit(r2fix::PadAction::world_knowledge) |
         r2fix::pad_action_bit(r2fix::PadAction::murphy));
}
std::uint32_t r2fix_sdl_menu_actions(bool video) noexcept {
    if(r2fix_sdl_controller_page())return sdl_fresh_actions(r2fix::PadContext::controller_info);
    if(video) return sdl_fresh_actions(r2fix::PadContext::video);
    if(sdl_native_context()==r2fix::PadContext::pause_menu)
        return sdl_fresh_actions(r2fix::PadContext::pause_menu) |
            ((sdl_fresh_actions(r2fix::PadContext::pause_menu) &
              r2fix::pad_action_bit(r2fix::PadAction::pause)) ?
                r2fix::pad_action_bit(r2fix::PadAction::cancel):0u);
    if(sdl_native_context()==r2fix::PadContext::gameplay)
        return r2fix::pad_gameplay_keyboard_actions(g_sdl_input_scene,
            sdl_fresh_actions(r2fix::PadContext::gameplay));
    if(sdl_native_context()==r2fix::PadContext::world_map)
        return sdl_fresh_actions(r2fix::PadContext::world_map) &
            ~r2fix::pad_action_bit(r2fix::PadAction::pause);
    return sdl_fresh_actions(r2fix::PadContext::menu);
}
bool r2fix_sdl_refresh_bonus_keyboard() noexcept {
    if(g_sdl_input_owner.load(std::memory_order_acquire)!=GetCurrentThreadId() ||
       !r2fix::pad_bonus_race_scene(g_sdl_input_scene))return false;
    const auto before=g_bonus_keyboard_refresh_serial;
    poll_sdl3_native(true);
    return before!=g_bonus_keyboard_refresh_serial;
}
// Diagnostic only. Confirm the full retail table on a new identity,
// then sample the original composite input's previous-frame state.
int bonux_native_race_input() noexcept {
    using namespace r2fix;
    static std::uint32_t table=0,keywords=0;
    IptTableHeader h{};
    const auto addr=intro_game_base()+kIptCandidateRva+kIptTableHeaderOffset;
    if(!ipt_read(addr,&h,sizeof(h)) || h.count!=138u || !ipt_header_plausible(h)) {
        table=keywords=0;return -1;
    }
    const auto entry=h.table+27u*sizeof(IptActionReadback);
    IptActionReadback row{};
    if(h.table!=table) {
        std::array<char,64> name{};
        unsigned index=0;
        if(!ipt_live_entry(reinterpret_cast<void*>(std::uintptr_t(entry)),row,index,name) ||
           index!=27u || row.keyword_count!=16u)return -1;
        table=h.table;keywords=row.keywords;
    }
    if(!ipt_read(entry,&row,sizeof(row)) || row.keyword_count!=16u ||
       row.keywords!=keywords || row.name || row.active!=1u) {
        table=keywords=0;return -1;
    }
    return row.state>0 ? 1:0;
}
void r2fix_sdl_note_bonus_delivery(std::uint32_t actions,unsigned physical,
                                  bool refreshed) noexcept {
    if(!g_log)return;
    struct Counts {
        DWORD start=0,last=0;
        unsigned reads=0,refreshes=0,max_gap=0,max_age=0;
        unsigned pad_left=0,pad_right=0,key_left=0,key_right=0,both=0,key_both=0;
        unsigned native_observed=0,native_positive=0;
    };
    static Counts counts{};
    static unsigned previous_pad=0,previous_key=0,reports=0;
    if(g_sdl_input_owner.load(std::memory_order_acquire)!=GetCurrentThreadId())return;
    if(!r2fix::pad_bonus_race_scene(g_sdl_input_scene) ||
       !sdl_context_matches(r2fix::PadContext::gameplay) ||
       !game_window_is_foreground()) {
        counts={};previous_pad=previous_key=0;
        return;
    }
    if(reports>=180u)return;
    const auto now=GetTickCount();
    // Left/right bits coincide with the two semantic race-direction bits.
    const unsigned pad=actions&3u;
    physical&=3u;
    const unsigned pad_edges=pad&~previous_pad,key_edges=physical&~previous_key;
    if(!counts.reads)counts.start=now;
    else counts.max_gap=std::max(counts.max_gap,unsigned(DWORD(now-counts.last)));
    counts.last=now;
    ++counts.reads;
    counts.refreshes+=unsigned(refreshed);
    counts.max_age=std::max(counts.max_age,unsigned(DWORD(now-g_sdl_input_tick)));
    counts.pad_left+=unsigned(!!(pad_edges&1u));
    counts.pad_right+=unsigned(!!(pad_edges&2u));
    counts.key_left+=unsigned(!!(key_edges&1u));
    counts.key_right+=unsigned(!!(key_edges&2u));
    counts.both+=unsigned(pad==3u);
    counts.key_both+=unsigned(physical==3u);
    const int native=bonux_native_race_input();
    if(native>=0){++counts.native_observed;counts.native_positive+=unsigned(native);}
    previous_pad=pad;previous_key=physical;
    const auto ms=DWORD(now-counts.start);
    if(ms<2000u)return;
    char line[420]{};
    std::snprintf(line,sizeof(line),
        "RUNTIME-BONUX-TIMING: window-ms=%lu keyboard-reads=%u fresh-sdl=%u max-read-gap-ms=%u max-sample-age-ms=%u pad-left-edges=%u pad-right-edges=%u physical-left-edges=%u physical-right-edges=%u pad-both-reads=%u physical-both-reads=%u native27-observed=%u native27-positive=%u (previous-frame action state, not script-effect proof)",
        static_cast<unsigned long>(ms),counts.reads,counts.refreshes,counts.max_gap,counts.max_age,
        counts.pad_left,counts.pad_right,counts.key_left,counts.key_right,counts.both,counts.key_both,
        counts.native_observed,counts.native_positive);
    log_line(line);
    counts={};
    ++reports;
}
void r2fix_sdl_note_f1_delivery() noexcept {
    const auto actions=r2fix_sdl_f1_actions();
    if(actions) {
        for(auto action:{r2fix::PadAction::world_knowledge,r2fix::PadAction::murphy})
            if(actions&r2fix::pad_action_bit(action))
                targeted_pad_route(action,r2fix::PadTraceRoute::f1,"DIK_F1");
        g_sdl_f1_delivery_tick=GetTickCount();
        g_sdl_f1_delivery_pending=true;
    }
}
void r2fix_sdl_note_pause_delivery() noexcept {
    if(sdl_fresh_actions(r2fix::PadContext::gameplay) &
       r2fix::pad_action_bit(r2fix::PadAction::pause)) {
        // Called only after a successful native keyboard buffer merge.
        g_sdl_pause_delivery_tick=GetTickCount();
        g_sdl_pause_delivery_pending=true;
    }
}
#endif

// Called only by GameFrame during recognized loading presentation. SDL's
// gamepad update/read/joystick lock APIs are thread-safe. Reuse the already
// opened, selected pad; never initialize SDL, open devices, pump game events
// or modify native input on the renderer thread.
extern "C" __declspec(dllexport) unsigned int __cdecl Rayman2Fix_LoadingSkipPadDown() noexcept {
#ifdef RAYMAN2FIX_BUNDLED_SDL3
    if (!game_window_is_foreground()) return 0;
    const auto id=g_sdl_loading_device.load(std::memory_order_acquire);
    if (!id) return 0;
    HMODULE dll=nullptr;
    if (!GetModuleHandleExW(0,L"SDL3.dll",&dll)) return 0;
    struct ModuleRef { HMODULE dll; ~ModuleRef(){FreeLibrary(dll);} } module{dll};
    using VoidFn=void (__cdecl*)();
    using FromIdFn=void* (__cdecl*)(std::uint32_t);
    using ConnectedFn=bool (__cdecl*)(void*);
    using ButtonFn=bool (__cdecl*)(void*,int);
    const auto update=reinterpret_cast<VoidFn>(GetProcAddress(dll,"SDL_UpdateGamepads"));
    const auto lock=reinterpret_cast<VoidFn>(GetProcAddress(dll,"SDL_LockJoysticks"));
    const auto unlock=reinterpret_cast<VoidFn>(GetProcAddress(dll,"SDL_UnlockJoysticks"));
    const auto from_id=reinterpret_cast<FromIdFn>(GetProcAddress(dll,"SDL_GetGamepadFromID"));
    const auto connected=reinterpret_cast<ConnectedFn>(GetProcAddress(dll,"SDL_GamepadConnected"));
    const auto button=reinterpret_cast<ButtonFn>(GetProcAddress(dll,"SDL_GetGamepadButton"));
    if (!update || !lock || !unlock || !from_id || !connected || !button) return 0;
    update();
    lock();
    struct Unlock { VoidFn fn; ~Unlock(){fn();} } guard{unlock};
    const auto pad=from_id(id);
    // SDL_GAMEPAD_BUTTON_SOUTH=0 (PlayStation Cross / Xbox A).
    return pad && connected(pad) && button(pad,0) ? 1u : 0u;
#else
    return 0;
#endif
}

// Read-only bridge; runtime stays loaded for the entire game process.
extern "C" __declspec(dllexport) unsigned int __cdecl Rayman2Fix_MurfyGlyphDraw() noexcept {
    return g_murfy_native_glyph_draw?1u:0u;
}
extern "C" __declspec(dllexport) unsigned int __cdecl Rayman2Fix_MurfyPromptDevice() noexcept {
#ifdef RAYMAN2FIX_BUNDLED_SDL3
    if(!game_window_is_foreground())return 0;
    return g_murfy_prompt_device.load(std::memory_order_acquire);
#else
    return 0;
#endif
}
// The live-text pilot must run only on the game's foreground camera/input
// owner thread, never in the pause menu, loading or another cinematic.
extern "C" unsigned int __cdecl Rayman2Fix_MurfyLiveGameplay() noexcept {
#ifdef RAYMAN2FIX_BUNDLED_SDL3
    return g_sdl_input_owner.load(std::memory_order_acquire)==GetCurrentThreadId() &&
        game_window_is_foreground() && sdl_native_context()==r2fix::PadContext::gameplay;
#else
    return 0u;
#endif
}
extern "C" __declspec(dllexport) unsigned int __cdecl Rayman2Fix_RuntimeApiVersion() {
    return r2fix::kRuntimeApiVersion;
}
extern "C" __declspec(dllexport) const char* __cdecl Rayman2Fix_RuntimeStatus() {
    return "Rayman2Fix x86 Hor+ camera, 4:3 HUD and scoped native introduction skips";
}

// Called on a separate thread after LoadLibrary, NEVER in DllMain.
// Return 1 on installed hook, 3 for an unknown
// executable/bytes, 4 for a memory-protection error and 5 for bad settings.
extern "C" __declspec(dllexport)
DWORD WINAPI Rayman2Fix_Initialize(void* input) {
    if (!input) return 5;
    const auto* settings = static_cast<const r2fix::RuntimeOptions*>(input);
    if (!r2fix::runtime_options_size_supported(settings->size) ||
        settings->magic != r2fix::kRuntimeConfigMagic ||
        !r2fix::runtime_vibration_flag_valid(*settings) ||
        !r2fix::runtime_butterflies_flag_valid(*settings) ||
        settings->output_width < 640 || settings->output_width > 16384 ||
        settings->output_height < 480 || settings->output_height > 8640 ||
        settings->classic_4_3>1u)
        return 5;
    const float aspect = static_cast<float>(settings->output_width) /
                         static_cast<float>(settings->output_height);
    if (!std::isfinite(aspect) || aspect <= 0.1f || aspect > 10.0f) return 5;
    g_aspect = aspect;
    g_hud_scale = r2fix::hud_4_3_scale(settings->output_width,
                                      settings->output_height);
    g_log = settings->logging != 0;
    g_gamepad_vibration=r2fix::runtime_vibration_enabled(*settings);
    g_dreamcast_butterflies=r2fix::runtime_butterflies_enabled(*settings);
    if(g_log && g_dreamcast_butterflies)
        log_line("RUNTIME-BUTTERFLIES: enabled=1 level=learn_10 groups=10");
    const auto landing_policy=intro_landing_policy();
    if(g_log) {
        char line[180]{};
        std::snprintf(line,sizeof(line),
            "RUNTIME-INTRO-IMPACT: motor=%u trace=%u source=%s",
            unsigned(landing_policy.motor),unsigned(landing_policy.trace),
            intro_impact_probe_mode()?"environment":"standard-rumble-policy");
        log_line(line);
    }
#if RAYMAN2FIX_LEARN10_F248_FEATURE
    // A landing observation must reach the natural third cinematic.
    // Preserve the owner's INI and the earlier Jail_20 skip, but suppress
    // this process's F248 skip path while the explicit trace is active.
    const bool landing_probe=landing_policy.force_natural_scene();
    g_f248_enabled.store(
        !landing_probe && r2fix::learn10_f248_enabled_for_ini(settings->skip_cinematics,
                                            settings->skip_learn10),
        std::memory_order_release);
    if(landing_probe)
        log_line("RUNTIME-LEARN10-F248: enabled=0 source=RAYMAN2FIX_INTRO_IMPACT_PROBE (natural Learn_10 scene; earlier skips unchanged)");
    else
        log_line(g_f248_enabled.load(std::memory_order_acquire)?
            "RUNTIME-LEARN10-F248: enabled=1 source=Features.SkipCinematics+Debug.DisableLearn10Skip route=native-F248-temp-result exact-director-only=1 story_bit1188_readonly=1" :
            "RUNTIME-LEARN10-F248: enabled=0 source=Features.SkipCinematics+Debug.DisableLearn10Skip (natural scene unchanged)");
#endif
    if(settings->music_in_pause_menu>1u)return 5;
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
#if RAYMAN2FIX_ESC_MUSIC_PROTO
    wchar_t proto_flag[8]{};
    const DWORD flag_size=GetEnvironmentVariableW(
        L"RAYMAN2FIX_ESC_AUDIO_PROTOTYPE",proto_flag,8);
    const bool explicit_opt_in=flag_size==1 && proto_flag[0]==L'1';
    g_proto_enabled.store(explicit_opt_in && g_log,std::memory_order_release);
    if(g_proto_enabled.load(std::memory_order_acquire))
        log_line("RUNTIME-ESC-PROTOTYPE: enabled=1 experiment=paired-SXD "
                 "ESC+UI-transition+Theme-player; preserve original game files");
#else
    g_proto_enabled.store(settings->music_in_pause_menu==1u,
                          std::memory_order_release);
    if(g_proto_enabled.load(std::memory_order_acquire))
        log_line("RUNTIME-ESC-MUSIC: enabled=1 source=Features.MusicInPauseMenu "
                 "mode=native-Theme-SXD (original game music and native Stop)");
    // One music toggle activates both the strict class-1 path and its
    // separately source-proven pending-Theme continuation, even at Log=0.
    g_early_theme_enabled.store(
        g_proto_enabled.load(std::memory_order_acquire),
        std::memory_order_release);
    if(g_early_theme_enabled.load(std::memory_order_acquire))
        log_line("RUNTIME-ESC-EARLY-THEME: enabled=1 "
                 "source=Features.MusicInPauseMenu "
                 "(guarded pending native Theme target)");
#endif
#endif
#if RAYMAN2FIX_AUDIO_HOOKS
    g_audio_origin.store(GetTickCount(),std::memory_order_release);
    // Capture intended CPA config before the original sound driver is
    // initialized. The actual native callback owners are logged later
    // from the hooked original function pointers, not inferred here.
    log_cpa_sound_configuration();
#if RAYMAN2FIX_AUDIO_TRACE
    if (g_log) {
#if RAYMAN2FIX_ESC_MUSIC_PROTO
        log_line(g_proto_enabled.load(std::memory_order_acquire) ?
            "RUNTIME-AUDIO-TRACE: enabled=1 schema=2 prototype=1 "
            "(original calls normally forwarded; identified music resumes may be suppressed)" :
            "RUNTIME-AUDIO-TRACE: enabled=1 schema=2 prototype=0 "
            "(all native audio calls forwarded unchanged)");
#else
        log_line("RUNTIME-AUDIO-TRACE: enabled=1 schema=2 inner_record_ref=checked-pointer; 14 native channels, 64 events for Sxd pause/resume, 16 per other channel; all forwarded unchanged");
#endif
    }
#endif
#endif // RAYMAN2FIX_AUDIO_HOOKS
    if (g_log) log_line(kResearchProbes ?
        "RUNTIME-CONFIG: research_probes=1 (read-only experimental trace build)" :
        "RUNTIME-CONFIG: research_probes=0 (standard release instrumentation)");
    if(settings->skip_cinematics>1u || settings->skip_learn10>1u ||
       settings->remove_dialogue_backgrounds>1u ||
       settings->remove_cinematic_bars>1u)
        return 5;
    g_skip_cinematics=settings->skip_cinematics!=0;
    g_remove_dialogue_backgrounds=settings->remove_dialogue_backgrounds!=0;
    g_remove_cinematic_bars=settings->remove_cinematic_bars!=0;
    // Always report BOTH effective feature flags, even when disabled.
    // This distinguishes an INI opt-out from an old/wrong executable and
    // makes user runtime logs useful without asking for installer logs.
    if(g_log) {
        char features[224]{};
        std::snprintf(features,sizeof(features),
            "RUNTIME-CONFIG: build=%s RemoveDialogueBackgrounds=%u RemoveCinematicBars=%u GamepadVibration=%u (launcher-supplied options)",
            RAYMAN2FIX_BUILD_COMMIT,
            unsigned(g_remove_dialogue_backgrounds),
            unsigned(g_remove_cinematic_bars),
            unsigned(g_gamepad_vibration));
        log_line(features);
    }
    if(g_remove_dialogue_backgrounds)
        log_line("RUNTIME-FRAMES: RemoveDialogueBackgrounds=1 opt-in; verified GLI dialogue backdrop filter");
    if(g_remove_cinematic_bars)
        log_line("RUNTIME-FRAMES: RemoveCinematicBars=1 opt-in; native GLI viewport source fill (legacy mask hiding disabled after blue-band regression)");
    // This hook is also used for the targeted intro-skip poll on 4:3.
    // For narrow monitors camera_hor_plus leaves the FOV unchanged.
    const DWORD camera_status = install_camera_hook();
    // Unknown/unsupported game versions never receive additional hooks.
    if (camera_status == 1) {
        install_native_options_guard();
        install_magnet_gate_probe();
        install_resolution_probe();
        // The source transform covers all four native inverse-projection
        // callers and four independent extent operations as a single
        // guarded stage; only then bypass the older viewport squeeze.
        // Native companion positioning is also needed at true 4:3.
        install_approved_overlay_source_patch();
#if defined(RAYMAN2FIX_STANDALONE_VIDEO_PAGE) && RAYMAN2FIX_STANDALONE_VIDEO_PAGE && defined(RAYMAN2FIX_BUNDLED_SDL3)
        log_line("RUNTIME-CONTROLLER-RENDER: MENU and PAUSE title/companion source-owned; no CONTROL render translation");
#endif
        // Hook the common native 2D entry before the game draws any
        // UI; the downstream driver callback monitor still handles
        // screen sprites submitted through other engine paths.
        bool needs_native_render_events=g_skip_cinematics;
#if RAYMAN2FIX_ESC_MUSIC_ACTIVE
        needs_native_render_events=needs_native_render_events ||
            g_proto_enabled.load(std::memory_order_acquire);
#endif
#if defined(RAYMAN2FIX_GRAPHICS_INFO_PROTO) && RAYMAN2FIX_GRAPHICS_INFO_PROTO
        constexpr bool needs_graphics_info_glyph_hook=true;
#else
        constexpr bool needs_graphics_info_glyph_hook=false;
#endif
        if(g_hud_scale<0.9999f || g_remove_dialogue_backgrounds ||
           g_remove_cinematic_bars || needs_native_render_events ||
           needs_graphics_info_glyph_hook)
            install_native_2d_percent_hook();
#if RAYMAN2FIX_RESEARCH_PROBES
        // Read-only hook at VA 0x4710C0 is not part of the actual fix.
        if(g_hud_scale<0.9999f)install_superimposed_proc_probe();
#endif
        if(g_remove_cinematic_bars || needs_native_render_events)
            install_cinematic_viewport_hook();
        initialize_native_intro_skip();
        install_native_frame_flip_hook();
#ifdef RAYMAN2FIX_BUNDLED_SDL3
        install_ipt_gameplay_hooks();
        log_line("RUNTIME-SDL3: compiled=1 owner=native-camera-thread init=deferred-to-foreground-game");
#endif
        start_hud_monitor();
#if defined(RAYMAN2FIX_GRAPHICS_MENU_TRACE) && RAYMAN2FIX_GRAPHICS_MENU_TRACE
        // The read-only observer is also the VERIFIED controller source
        // required by the native information page and its exact-script
        // video-mode write guards. Never tie this functionality to Log=1:
        // the normal packaged default is Log=0.
#if defined(RAYMAN2FIX_GRAPHICS_INFO_PROTO) && RAYMAN2FIX_GRAPHICS_INFO_PROTO
        constexpr bool kNativeGraphicsInformationCompiled=true;
#else
        constexpr bool kNativeGraphicsInformationCompiled=false;
#endif
        if(r2fix::menu_controller_worker_required(
                g_log,kNativeGraphicsInformationCompiled))
            r2fix::start_menu_ai_controller_trace(&log_line);
#if defined(RAYMAN2FIX_GRAPHICS_INFO_PROTO) && RAYMAN2FIX_GRAPHICS_INFO_PROTO
        // log_line() is intentionally a no-op at Log=0. The feature,
        // callbacks and text presentation still initialize normally.
        r2fix::start_native_graphics_info_proto(&log_line,
            settings->output_width,settings->output_height,
            settings->classic_4_3!=0);
#endif
#if defined(RAYMAN2FIX_RESEARCH_PROBES) && RAYMAN2FIX_RESEARCH_PROBES
        // The legacy passive resolution trace is research-only. The
        // authenticated controller and the production VIDEO feature
        // above remain independent of this gate and of Debug.Log.
        if(r2fix::menu_passive_diagnostics_required(g_log))
            r2fix::start_graphics_menu_trace(&log_line);
#endif
#endif
        // Apply game EXE icon in its own process, independently of ESC audio.
        r2fix::start_game_window_icon_worker(&log_line);
    }
    return camera_status;
}

BOOL APIENTRY DllMain(HMODULE, DWORD, LPVOID) {
    // DllMain runs under the Windows loader lock. Never patch code, create
    // threads, perform disk I/O or load dependencies here.
    return TRUE;
}
