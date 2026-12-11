#!/usr/bin/env python3
"""Rayman2Fix loading art correction in pinned GameFrame, without altering 3D.

The game's 1024x768 loading image is an RGB565 CPU framebuffer upload
while Glide reports an ABGR color format. GameFrame currently swaps R/B
for ALL ABGR LFB pixels, making this specific loading artwork blue.
The full-screen 2D image is also expanded from 4:3 to the native wide
window. Fix ONLY this exact 1024x768 RGB565+ABGR full-screen transfer.
Use linear reconstruction for the recognized image and record candidate
presentation intervals. Pace consecutive recognized loading swaps at a
configurable cadence (1.5 s nominal by default), preserving native progress steps and global FPS.
"""
from __future__ import annotations

import pathlib
import sys

MODULE = r'''//! Rayman2Fix-specific, fully qualified CPU loading-art correction.
//! Does not touch 3D vertices, GPU textures, video playback or HUD sprites.

use crate::consts::{COLORFORMAT_ABGR, LFB_565};
use std::cell::Cell;
use std::sync::OnceLock;
use std::time::{Duration, Instant};

// Experimental per-loading-frame cadence, not a game-wide FPS limit.
// 35 native progress swaps span 34 * 44 ms ~= 1.50 seconds by default.
// Normal loading pacing never waits for the first candidate or non-loading swap.
// A separately authenticated startup logo has a one-time visible hold.
const DEFAULT_DURATION_MS: u64 = 1500;
const MAX_DURATION_MS: u64 = 10000;
const NATIVE_PROGRESS_GAPS: u64 = 34;
fn parse_duration(value: Option<&str>) -> u64 {
    value.filter(|v| !v.is_empty() && v.len()<=5 && v.bytes().all(|b| b.is_ascii_digit()))
         .and_then(|v| v.parse::<u64>().ok())
         .filter(|&v| v<=MAX_DURATION_MS)
         .unwrap_or(DEFAULT_DURATION_MS)
}
pub fn loading_duration_ms() -> u64 {
    static MS: OnceLock<u64> = OnceLock::new();
    *MS.get_or_init(|| parse_duration(std::env::var("RAYMAN2FIX_LOADING_TRANSITION_DURATION").ok().as_deref()))
}
fn period_for_duration(ms: u64) -> Duration {
    Duration::from_millis(ms / NATIVE_PROGRESS_GAPS)
}
pub fn loading_period_ms() -> u64 {
    loading_duration_ms() / NATIVE_PROGRESS_GAPS
}

thread_local! {
    static CANDIDATE: Cell<bool> = const { Cell::new(false) };
    static PREVIOUS: Cell<Option<Instant>> = const { Cell::new(None) };
    static SKIP: Cell<SkipLatch> = const { Cell::new(SkipLatch::new()) };
    static STARTUP: Cell<StartupHold> = const { Cell::new(StartupHold::new()) };
    static SWAP_OK: Cell<bool> = const { Cell::new(false) };
}
// A fresh edge within one recognized loading episode cancels only its extra
// pacing. Held menu-confirm keys, focus changes and the next episode cannot
// inherit an old skip. Independent bits allow a new key while another is held.
#[derive(Clone, Copy)]
struct SkipLatch {
    previous: Option<u32>,
    skipped: bool,
}
impl SkipLatch {
    const fn new() -> Self { Self { previous: None, skipped: false } }
    fn observe(&mut self, input: Option<u32>) -> u32 {
        let edges = match (self.previous, input) {
            (Some(old), Some(new)) => new & !old,
            _ => 0,
        };
        self.previous = input;
        if !self.skipped && edges != 0 {
            self.skipped = true;
            return edges;
        }
        0
    }
}

#[cfg(windows)]
fn sample_input() -> Option<u32> {
    use std::ffi::c_void;
    #[link(name = "user32")]
    unsafe extern "system" {
        fn GetForegroundWindow() -> *mut c_void;
        fn GetWindowThreadProcessId(hwnd: *mut c_void, pid: *mut u32) -> u32;
        fn GetAsyncKeyState(key: i32) -> i16;
    }
    #[link(name = "kernel32")]
    unsafe extern "system" {
        fn GetCurrentProcessId() -> u32;
        fn GetModuleHandleW(name: *const u16) -> *mut c_void;
        fn GetProcAddress(module: *mut c_void, name: *const u8) -> *mut c_void;
    }
    unsafe {
        let hwnd = GetForegroundWindow();
        let mut pid = 0;
        if hwnd.is_null() || GetWindowThreadProcessId(hwnd, &mut pid) == 0 ||
            pid != GetCurrentProcessId() { return None; }
        let mut mask = 0u32;
        for (vk, bit) in [(0x0d, 1u32), (0x20, 2), (0x1b, 4)] {
            if GetAsyncKeyState(vk) < 0 { mask |= bit; }
        }
        // The fix runtime stays loaded for the game's lifetime; keyboard
        // skipping also works if SDL or the optional bridge is unavailable.
        let name = [102u16,105,120,46,100,108,108,0]; // fix.dll
        let module = GetModuleHandleW(name.as_ptr());
        if !module.is_null() {
            let mut proc = GetProcAddress(module, b"Rayman2Fix_LoadingSkipPadDown\0".as_ptr());
            if proc.is_null() {
                proc = GetProcAddress(module, b"_Rayman2Fix_LoadingSkipPadDown\0".as_ptr());
            }
            if !proc.is_null() {
                let read: unsafe extern "C" fn() -> u32 = std::mem::transmute(proc);
                if read() != 0 { mask |= 8; }
            }
        }
        Some(mask)
    }
}
#[cfg(not(windows))]
fn sample_input() -> Option<u32> { None }

// Once per process; mode changes clear only the pending candidate.
#[derive(Clone,Copy)]
struct StartupHold { pending: Option<bool>, decided: bool }
impl StartupHold {
    const fn new()->Self { Self {pending:None,decided:false} }
    fn drawn(&mut self, logo:Option<bool>) { self.pending=logo; }
    fn presented(&mut self, success:bool)->bool {
        let pending=self.pending.take();
        if self.decided || !success {return false;}
        if let Some(logo)=pending {self.decided=true; return logo;}
        false
    }
}
pub fn note_swap_result(success:bool) { SWAP_OK.with(|v|v.set(success)); }
fn startup_drawn(logo:Option<bool>) {
    STARTUP.with(|c|{let mut s=c.get();s.drawn(logo);c.set(s);});
}
fn startup_presented(success:bool)->bool {
    STARTUP.with(|c|{let mut s=c.get();let hold=s.presented(success);c.set(s);hold})
}
fn wait_duration(candidate: bool, elapsed: Option<Duration>, period: Duration) -> Duration {
    if !candidate { return Duration::ZERO; }
    elapsed.map(|d| period.saturating_sub(d)).unwrap_or_default()
}
pub fn loading_drawn(logo: Option<bool>) {
    startup_drawn(logo);
    CANDIDATE.with(|c| c.set(true));
}
pub fn cancel_candidate() {
    // A subsequent clear can erase the full-screen upload before presentation.
    startup_drawn(None);
    CANDIDATE.with(|c| c.set(false));
}
pub fn before_present() -> u32 {
    SWAP_OK.with(|v|v.set(false));
    let candidate = CANDIDATE.with(Cell::get);
    let period = period_for_duration(loading_duration_ms());
    if !candidate || period.is_zero() || SKIP.with(|s| s.get().skipped) { return 0; }
    let elapsed = PREVIOUS.with(|p| p.get().map(|t| t.elapsed()));
    let deadline = Instant::now() + wait_duration(candidate, elapsed, period);
    // Check even the first (unpaced) swap to establish the input baseline.
    // Poll in short bounded slices so a fresh press also interrupts a wait.
    loop {
        let edges = SKIP.with(|cell| {
            let mut state = cell.get();
            let edges = state.observe(sample_input());
            cell.set(state);
            edges
        });
        if edges != 0 { return edges; }
        let remaining = deadline.saturating_duration_since(Instant::now());
        if remaining.is_zero() { return 0; }
        std::thread::sleep(remaining.min(Duration::from_millis(8)));
    }
}
pub fn after_present() -> Option<(u64,u64,u32)> {
    let candidate = CANDIDATE.with(|c| c.replace(false));
    let now=Instant::now();
    PREVIOUS.with(|p| p.set(if candidate { Some(now) } else { None }));
    let hold=startup_presented(candidate && SWAP_OK.with(|v|v.replace(false)));
    if !candidate { SKIP.with(|s| s.set(SkipLatch::new())); }
    if !hold {return None;}
    let requested=loading_duration_ms();
    let deadline=now+Duration::from_millis(requested);
    let mut skipped=0;
    // Keep the already presented physical image on screen; never sleep
    // before its first successful swap.
    while !SKIP.with(|s|s.get().skipped) {
        let remaining=deadline.saturating_duration_since(Instant::now());
        if remaining.is_zero(){break;}
        skipped=SKIP.with(|cell| {
            let mut state=cell.get();
            let edges=state.observe(sample_input());
            cell.set(state);
            edges
        });
        if skipped!=0{break;}
        std::thread::sleep(remaining.min(Duration::from_millis(8)));
    }
    let elapsed=now.elapsed().as_millis() as u64;
    SKIP.with(|s|s.set(SkipLatch::new()));
    Some((requested,elapsed,skipped))
}
pub fn reset() {
    startup_drawn(None);
    SWAP_OK.with(|v|v.set(false));
    CANDIDATE.with(|c| c.set(false));
    PREVIOUS.with(|p| p.set(None));
    SKIP.with(|s| s.set(SkipLatch::new()));
}

pub fn is_loading_art(w: u32, h: u32, x0: u32, y0: u32,
                      x1: u32, y1: u32, mode: u32, format: u32) -> bool {
    w == 1024 && h == 768 &&
    x0 == 0 && y0 == 0 && x1 == w && y1 == h &&
    mode == LFB_565 && format == COLORFORMAT_ABGR
}

/// The 2D rectangle is expressed in game-native pixels, and still drawn in
/// the full-size physical FBO. Preserve height; contract X about the center
/// to the 4:3 viewport only for recognized full-screen loading art.
pub fn rect(loading_art: bool, x: u32, y: u32, w: u32, h: u32,
            sw: u32, sh: u32, output_w: u32, output_h: u32) -> [f32; 4] {
    let (mut x0, mut x1) = (x as f32, (x + w) as f32);
    if loading_art && sw > 0 && sh > 0 && output_w > 0 && output_h > 0 {
        let screen_aspect = sw as f32 / sh as f32;
        let output_aspect = output_w as f32 / output_h as f32;
        if output_aspect > screen_aspect {
            let scale = screen_aspect / output_aspect;
            let middle = sw as f32 * 0.5;
            x0 = middle + (x0 - middle) * scale;
            x1 = middle + (x1 - middle) * scale;
        }
    }
    [x0, y as f32, x1, (y + h) as f32]
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn startup_logo_only_after_verified_success_and_once() {
        let mut s=StartupHold::new();
        s.drawn(None);
        assert!(!s.presented(true));
        s.drawn(Some(true));
        assert!(!s.presented(false));
        s.drawn(Some(true));
        assert!(s.presented(true));
        s.drawn(Some(true));
        assert!(!s.presented(true));
        let mut late=StartupHold::new();
        late.drawn(Some(false));
        assert!(!late.presented(true));
        late.drawn(Some(true));
        assert!(!late.presented(true));
        let mut cancelled=StartupHold::new();
        cancelled.drawn(Some(true));
        cancelled.drawn(None);
        assert!(!cancelled.presented(true));
    }
    #[test]
    fn cadence_only_waits_between_consecutive_candidates() {
        let p=period_for_duration(DEFAULT_DURATION_MS);
        assert_eq!(p, Duration::from_millis(44));
        assert_eq!(wait_duration(true, None,p), Duration::ZERO);
        assert_eq!(wait_duration(false, Some(Duration::ZERO),p), Duration::ZERO);
        assert_eq!(wait_duration(true, Some(Duration::from_millis(16)),p), Duration::from_millis(28));
        assert_eq!(wait_duration(true, Some(Duration::from_millis(33)),p), Duration::from_millis(11));
        assert_eq!(wait_duration(true, Some(Duration::from_millis(43)),p), Duration::from_millis(1));
        assert_eq!(wait_duration(true, Some(Duration::from_millis(44)),p), Duration::ZERO);
        assert_eq!(wait_duration(true, Some(Duration::from_millis(60)),p), Duration::ZERO);
        assert_eq!(wait_duration(true, Some(Duration::from_secs(2)),p), Duration::ZERO);
    }
    #[test]
    fn fresh_skip_latches_only_for_current_episode() {
        for bit in [1,2,4,8] {
            let mut state=SkipLatch::new();
            assert_eq!(state.observe(Some(bit)),0); // held on entry
            assert_eq!(state.observe(Some(bit)),0);
            assert!(!state.skipped);
            assert_eq!(state.observe(Some(0)),0);
            assert_eq!(state.observe(Some(bit)),bit);
            assert!(state.skipped);
            assert_eq!(state.observe(Some(0)),0);
            assert_eq!(state.observe(Some(bit)),0); // report only once
            assert!(!SkipLatch::new().skipped);
        }
    }
    #[test]
    fn focus_and_independent_input_edges() {
        let mut state=SkipLatch::new();
        assert_eq!(state.observe(Some(1)),0);
        assert_eq!(state.observe(None),0);
        assert_eq!(state.observe(Some(3)),0); // refocus with held input
        assert!(!state.skipped);
        assert_eq!(state.observe(Some(7)),4); // Esc edge while others held
        assert!(state.skipped);
    }
    #[test]
    fn duration_options_and_disable() {
        assert_eq!(parse_duration(None),1500);
        for bad in ["","-1","10001","999999"," 1","1.5","+1"] {
            assert_eq!(parse_duration(Some(bad)),1500);
        }
        for ms in [0,1200,1500,2400,4000,10000] {
            assert_eq!(parse_duration(Some(&ms.to_string())),ms);
            assert_eq!(period_for_duration(ms),Duration::from_millis(ms/34));
        }
        assert_eq!(wait_duration(true,Some(Duration::ZERO),period_for_duration(0)),Duration::ZERO);
    }
    #[test]
    fn only_cpu_loading_picture_is_selected() {
        assert!(is_loading_art(1024,768,0,0,1024,768,LFB_565,COLORFORMAT_ABGR));
        assert!(!is_loading_art(1024,768,0,0,1024,768,LFB_565,0));
        assert!(!is_loading_art(1024,768,0,0,1023,768,LFB_565,COLORFORMAT_ABGR));
        assert!(!is_loading_art(640,480,0,0,640,480,LFB_565,COLORFORMAT_ABGR));
    }
    #[test]
    fn letterbox_preserves_vertical_size_and_centers() {
        let r = rect(true,0,0,1024,768,1024,768,1920,1080);
        assert!((r[0] - 128.0).abs() < 0.01);
        assert!((r[2] - 896.0).abs() < 0.01);
        assert_eq!(r[1],0.0);
        assert_eq!(r[3],768.0);
        assert_eq!(rect(true,0,0,1024,768,1024,768,1280,960),
                   [0.0,0.0,1024.0,768.0]);
        assert_eq!(rect(false,0,0,1024,768,1024,768,1920,1080),
                   [0.0,0.0,1024.0,768.0]);
    }
}
'''

def replace_exact(text: str, old: str, new: str, expected: int = 1) -> str:
    if text.count(old) != expected:
        raise SystemExit(
            f"Pinned GameFrame changed: expected {expected} occurrences of {old[:85]!r}")
    return text.replace(old, new)

def install(root: pathlib.Path) -> None:
    base = root / "wrappers" / "glide" / "src"
    lib = base / "lib.rs"
    cmd = base / "cmd.rs"
    lfb = base / "api" / "lfb.rs"
    render = base / "render" / "mod.rs"
    module = base / "loading_image_fix.rs"
    art_module = base / "loading_art_source.rs"
    paths = (lib, cmd, lfb, render)
    if not all(p.is_file() for p in paths) or module.exists() or art_module.exists():
        raise SystemExit("Pinned GameFrame files missing or patch already installed")
    art_source = pathlib.Path(__file__).with_name("loading_art_source.rs").read_text(encoding="utf-8")
    a,b,c,d = (p.read_text(encoding="utf-8") for p in paths)
    a = replace_exact(a, "#[cfg(windows)]\nmod render_probe;",
                      "#[cfg(windows)]\nmod render_probe;\n#[cfg(windows)]\nmod loading_image_fix;\n#[cfg(windows)]\nmod loading_art_source;")
    b = replace_exact(b,
                      "    pub rgba: Vec<u8>,\n    /// Through the pixel pipeline",
                      "    pub rgba: Vec<u8>,\n"
                      "    /// True only for the original RGB565/ABGR full-size 1024x768 loading image.\n"
                      "    pub four_three_loading: bool,\n"
                      "    /// Through the pixel pipeline")
    c = replace_exact(c,
                      "    let alpha = if l.bypass { 0xff } else { l.constant_alpha };\n"
                      "    let mut rgba_out = Vec::with_capacity((x1 - x0) * (y1 - y0) * 4);",
                      "    let alpha = if l.bypass { 0xff } else { l.constant_alpha };\n"
                      "    let loading_art = crate::loading_image_fix::is_loading_art(\n"
                      "        w, h, x0 as u32, y0 as u32, x1 as u32, y1 as u32,\n"
                      "        l.mode, l.format);\n"
                      "    if loading_art { crate::render_probe::loading_corrected(); }\n"
                      "    let mut rgba_out = Vec::with_capacity((x1 - x0) * (y1 - y0) * 4);")
    c = replace_exact(c,
                      "                    let mut c = rgba(l.mode, l.format, v, alpha);",
                      "                    // The game's loading DIB supplies RGB565 despite the\n"
                      "                    // ABGR Glide mode: avoid the LFB-only R/B swap.\n"
                      "                    let mut c = if loading_art {\n"
                      "                        rgba_argb(l.mode, v, alpha)\n"
                      "                    } else { rgba(l.mode, l.format, v, alpha) };")
    c = replace_exact(c,
                      "    Some(LfbImage { x: x0 as u32, y: y0 as u32, w: (x1 - x0) as u32, h: (y1 - y0) as u32, rgba: rgba_out, pipeline: !l.bypass })",
                      "    Some(LfbImage { x: x0 as u32, y: y0 as u32, w: (x1 - x0) as u32,\n"
                      "        h: (y1 - y0) as u32, rgba: rgba_out,\n"
                      "        four_three_loading: loading_art, pipeline: !l.bypass })")
    d = replace_exact(d,
                      "        let same = g.lfb_size == (img.w, img.h);",
                      "        let (restored, source_report, upload_size, startup_logo) = if img.four_three_loading && !g.frame.front {\n"
                      "            let output = if u64::from(g.frame.w)*3 == u64::from(g.frame.h)*4 { (g.frame.ow,g.frame.oh) } else { (0,0) };\n"
                      "            crate::loading_art_source::restore(&img.rgba, img.w, img.h, !img.pipeline, output.0, output.1)\n"
                      "        } else { (None, String::new(), (img.w,img.h), None) };\n"
                      "        let upload = restored.as_deref().unwrap_or(&img.rgba);\n"
                      "        let same = g.lfb_size == upload_size;")
    d = replace_exact(d,
                      "img.rgba.as_ptr().cast());",
                      "upload.as_ptr().cast());", 2)
    d = replace_exact(d,"g.lfb_size = (img.w, img.h);","g.lfb_size = upload_size;")
    # TexSubImage2D and TexImage2D have different signatures: the latter
    # has the required border argument between the dimensions and format.
    d = replace_exact(d,"img.w as i32, img.h as i32, RGBA, UNSIGNED_BYTE, upload.as_ptr().cast());",
                      "upload_size.0 as i32, upload_size.1 as i32, RGBA, UNSIGNED_BYTE, upload.as_ptr().cast());")
    d = replace_exact(d,"img.w as i32, img.h as i32, 0, RGBA, UNSIGNED_BYTE, upload.as_ptr().cast());",
                      "upload_size.0 as i32, upload_size.1 as i32, 0, RGBA, UNSIGNED_BYTE, upload.as_ptr().cast());")
    d = replace_exact(d,
                      "let filter = if crate::config::get().lfb_linear { LINEAR } else { NEAREST };",
                      "let filter = if img.four_three_loading || crate::config::get().lfb_linear { LINEAR } else { NEAREST };")
    d = replace_exact(d,
                      "            let (x, y) = (img.x as f32, img.y as f32);\n"
                      '            (gl.Uniform4f)(p.loc("uRect"), x, y, x + img.w as f32, y + img.h as f32);',
                      "            let rect = crate::loading_image_fix::rect(\n"
                      "                img.four_three_loading, img.x, img.y, img.w, img.h,\n"
                      "                g.frame.w, g.frame.h, g.frame.ow, g.frame.oh);\n"
                      '            (gl.Uniform4f)(p.loc("uRect"), rect[0], rect[1], rect[2], rect[3]);')
    d = replace_exact(d,
                      "            (gl.ColorMask)(1, 1, 1, 1);\n"
                      "            (gl.DrawArrays)(0x0005, 0, 4);",
                      "            (gl.ColorMask)(1, 1, 1, 1);\n"
                      "            // Clear the full buffer once per loading picture so that\n"
                      "            // pillarbox margins remain black, never stale 3D pixels.\n"
                      "            // No artificial side quads and no impact on gameplay frames.\n"
                      "            if img.four_three_loading {\n"
                      "                (gl.ClearColor)(0.0, 0.0, 0.0, 1.0);\n"
                      "                (gl.Clear)(COLOR_BUFFER_BIT);\n"
                      "            }\n"
                      "            (gl.DrawArrays)(0x0005, 0, 4);\n"
                      "            if img.four_three_loading && !g.frame.front {\n"
                      "                crate::loading_image_fix::loading_drawn(startup_logo);\n"
                      "                crate::render_probe::loading_drawn(g.frame.ow, g.frame.oh);\n"
                      "                crate::render_probe::loading_source(&source_report, &img.rgba, img.w, img.h);\n"
                      "            }")
    d = replace_exact(d,
                      "                    unsafe { g.frame.present(&g.gl, &g.programs.present, self.state.gamma, cw, ch, g.dc) };",
                      "                    let skipped = crate::loading_image_fix::before_present();\n"
                      "                    if skipped != 0 { crate::render_probe::loading_skipped(skipped); }\n"
                      "                    unsafe { g.frame.present(&g.gl, &g.programs.present, self.state.gamma, cw, ch, g.dc) };\n"
                      "                    crate::render_probe::loading_presented();\n"
                      "                    if let Some((requested,elapsed,skip)) = crate::loading_image_fix::after_present() {\n"
                      "                        crate::render_probe::startup_logo_hold(requested,elapsed,skip);\n"
                      "                    }")
    d = replace_exact(d,
                      "    unsafe fn clear(&mut self, color: u32, alpha: u32, depth: u32) {",
                      "    unsafe fn clear(&mut self, color: u32, alpha: u32, depth: u32) {\n"
                      "        crate::loading_image_fix::cancel_candidate();\n"
                      "        crate::render_probe::loading_cancelled();")
    d = replace_exact(d,
                      "            Open { width, height, out, hwnd } => {",
                      "            Open { width, height, out, hwnd } => {\n"
                      "                crate::loading_image_fix::reset();\n"
                      "                crate::render_probe::loading_cancelled();")
    # Commit changes only after all source anchors have been checked.
    for path,text in zip(paths,(a,b,c,d)):
        path.write_text(text,encoding="utf-8")
    module.write_text(MODULE,encoding="utf-8")
    art_module.write_text(art_source,encoding="utf-8")
    print("Applied Rayman2Fix RGB565 loading image colors and centered 4:3 canvas")

if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: apply_loading_image_fix.py <game-frame checkout>")
    install(pathlib.Path(sys.argv[1]))
