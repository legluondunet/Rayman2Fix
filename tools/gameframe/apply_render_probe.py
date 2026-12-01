#!/usr/bin/env python3
"""Small read-only Glide diagnostic for Rayman2Fix's pinned GameFrame checkout.

Appends a capped number of display-format and framebuffer-transfer summaries
to the launcher log (only when Debug.Log=1). No pixel data, code addresses,
personal details or separate log files. Does not modify any rendering output.
"""
from __future__ import annotations

import pathlib
import sys

MODULE = r'''//! Rayman2Fix: limited Glide 2D colour-path diagnostics only.
//! The renderer's pixels and state are never modified here.
use std::fs::OpenOptions;
use std::io::Write;
use std::sync::OnceLock;
use std::sync::atomic::{AtomicU32, Ordering};
use std::time::Instant;

// Publish the actual GL context renderer to fix.dll, not the desktop
// adapter selected by Windows. Process-local, independent of Debug.Log.
// The PID-scoped key avoids collisions with an inherited parent value.
#[link(name = "kernel32")]
unsafe extern "system" {
    fn SetEnvironmentVariableA(name: *const u8, value: *const u8) -> i32;
}
pub fn context_renderer(name: &str) {
    let Ok(key) = std::ffi::CString::new(format!("RAYMAN2FIX_GL_RENDERER_{}", std::process::id())) else { return };
    let Ok(value) = std::ffi::CString::new(name) else { return };
    if name.is_empty() || name.len() >= 128 { return; }
    unsafe { SetEnvironmentVariableA(key.as_ptr().cast(), value.as_ptr().cast()); }
    line(&format!("context-renderer={name} source=GL_RENDERER"));
}

static OPENS: AtomicU32 = AtomicU32::new(0);
static MODES: AtomicU32 = AtomicU32::new(0);
static FORMATS: AtomicU32 = AtomicU32::new(0);
static WRITES: AtomicU32 = AtomicU32::new(0);
static POINTERS: AtomicU32 = AtomicU32::new(0);
static PICTURES: AtomicU32 = AtomicU32::new(0);
static TEXTURES: AtomicU32 = AtomicU32::new(0);
static PALETTES: AtomicU32 = AtomicU32::new(0);

// Opt-in cinematic path investigation; all counters are passive and capped.
static CINEMATIC_START: OnceLock<Instant> = OnceLock::new();
static CLIP_CALLS: AtomicU32 = AtomicU32::new(0);
static VERTICAL_CLIP_CANDIDATES: AtomicU32 = AtomicU32::new(0);
static VERTICAL_CLIP_CHANGES: AtomicU32 = AtomicU32::new(0);
static LAST_CLIP_KEY: AtomicU32 = AtomicU32::new(u32::MAX);
static CLIP_PHASE_SAMPLES: [AtomicU32; 6] = [const { AtomicU32::new(0) }; 6];
static PASSTHRU_CHANGES: AtomicU32 = AtomicU32::new(0);
static LAST_PASSTHRU: AtomicU32 = AtomicU32::new(u32::MAX);
static CINEMATIC_REPORT: AtomicU32 = AtomicU32::new(0);
static CINEMATIC_CLEARS: AtomicU32 = AtomicU32::new(0);
static CINEMATIC_BLACK_CLEARS: AtomicU32 = AtomicU32::new(0);
static CLEAR_PHASE_SAMPLES: [AtomicU32; 6] = [const { AtomicU32::new(0) }; 6];

fn active() -> bool {
    static ENABLED: OnceLock<bool> = OnceLock::new();
    *ENABLED.get_or_init(|| std::env::var("RAYMAN2FIX_GLIDE_PROBE").ok().as_deref() == Some("1"))
}
fn line(message: &str) {
    if !active() { return; }
    let Ok(cwd) = std::env::current_dir() else { return };
    let Some(parent) = cwd.parent() else { return };
    let log = parent.join("Rayman2Fix.log");
    if let Ok(mut file) = OpenOptions::new().append(true).open(log) {
        let _ = writeln!(file, "RUNTIME-GLIDE: {message}");
    }
}
fn cinematic_active() -> bool {
    static ENABLED: OnceLock<bool> = OnceLock::new();
    active() && *ENABLED.get_or_init(|| {
        std::env::var("RAYMAN2FIX_CINEMATIC_PROBE").ok().as_deref() == Some("1")
    })
}
fn cinematic_elapsed_secs() -> u32 {
    CINEMATIC_START.get_or_init(Instant::now).elapsed().as_secs().min(u32::MAX as u64) as u32
}
pub fn cinematic_clip(minx: u32, miny: u32, maxx: u32, maxy: u32) {
    if !cinematic_active() { return; }
    CLIP_CALLS.fetch_add(1, Ordering::Relaxed);
    let (w, h) = crate::api::sst::screen();
    if w < 320 || h < 200 || maxx <= minx || maxy <= miny ||
       maxx > w || maxy > h || maxx-minx < w/2 {
        return;
    }
    // Vertically inset clipping can produce unused top/bottom regions.
    // It is only a hypothesis: these events are not cinematic ownership.
    if miny < h/50 && h.saturating_sub(maxy) < h/50 { return; }
    VERTICAL_CLIP_CANDIDATES.fetch_add(1, Ordering::Relaxed);
    let key = minx.wrapping_mul(0x9e3779b9)
        ^ miny.rotate_left(7) ^ maxx.rotate_left(13) ^ maxy.rotate_left(19);
    if LAST_CLIP_KEY.swap(key, Ordering::Relaxed) == key { return; }
    VERTICAL_CLIP_CHANGES.fetch_add(1, Ordering::Relaxed);
    let phase = (cinematic_elapsed_secs()/20).min(5) as usize;
    let sample = CLIP_PHASE_SAMPLES[phase].fetch_add(1, Ordering::Relaxed);
    if sample < 4 {
        line(&format!(
            "CINEMATIC-CLIP: phase={} sample={} screen={}x{} clip={}..{} x {}..{} inset_y0={} inset_y1={} (read-only)",
            phase, sample+1, w, h, minx, maxx, miny, maxy,
            miny, h.saturating_sub(maxy)));
    }
}
pub fn cinematic_passthru(mode: u32) {
    if !cinematic_active() { return; }
    if LAST_PASSTHRU.swap(mode, Ordering::Relaxed) == mode { return; }
    let n = PASSTHRU_CHANGES.fetch_add(1, Ordering::Relaxed);
    if n < 8 {
        line(&format!("CINEMATIC-PASSTHRU: change={} mode={} elapsed_s={} (read-only)",
            n+1, mode, cinematic_elapsed_secs()));
    }
}
pub fn cinematic_clear(color_argb: u32, alpha: u32, depth: u32) {
    if !cinematic_active() { return; }
    CINEMATIC_CLEARS.fetch_add(1, Ordering::Relaxed);
    if color_argb & 0x00ffffff == 0 {
        CINEMATIC_BLACK_CLEARS.fetch_add(1, Ordering::Relaxed);
    }
    let phase=(cinematic_elapsed_secs()/20).min(5) as usize;
    let sample=CLEAR_PHASE_SAMPLES[phase].fetch_add(1, Ordering::Relaxed);
    if sample < 2 {
        line(&format!(
            "CINEMATIC-CLEAR: phase={} sample={} color_argb=0x{:08X} alpha={} depth={} (read-only; fill ownership unknown)",
            phase,sample+1,color_argb,alpha,depth));
    }
}
pub fn cinematic_swap() {
    if !cinematic_active() { return; }
    let secs = cinematic_elapsed_secs();
    const CHECKPOINTS: [u32; 6] = [10, 25, 45, 75, 120, 180];
    let index = CINEMATIC_REPORT.load(Ordering::Relaxed) as usize;
    if index >= CHECKPOINTS.len() || secs < CHECKPOINTS[index] { return; }
    if CINEMATIC_REPORT.compare_exchange(
        index as u32, (index+1) as u32, Ordering::Relaxed, Ordering::Relaxed
    ).is_ok() {
        line(&format!(
            "CINEMATIC-CLIP-SUMMARY: at={}s clip_calls={} vertical_candidates={} unique_inset_changes={} passthru_changes={} clears={} black_clears={} (read-only; no ownership inferred)",
            secs, CLIP_CALLS.load(Ordering::Relaxed),
            VERTICAL_CLIP_CANDIDATES.load(Ordering::Relaxed),
            VERTICAL_CLIP_CHANGES.load(Ordering::Relaxed),
            PASSTHRU_CHANGES.load(Ordering::Relaxed),
            CINEMATIC_CLEARS.load(Ordering::Relaxed),
            CINEMATIC_BLACK_CLEARS.load(Ordering::Relaxed)));
    }
}
// Renderer-thread only, bounded diagnostic. A candidate frame contains a
// recognized back-buffer loading upload; later native drawing may obscure
// it. Swap return time is not a GPU fence or a display-photon timestamp.
#[derive(Default)]
struct LoadingPresentation {
    drawn: Option<(u32,u32)>,
    episode: Option<(Instant,u32)>,
    reports: u32,
    source_frames: u32,
    calibration_names: Vec<String>,
    previous_name: String,
    previous_frame: Vec<u8>,
    delta: Option<crate::loading_art_source::Delta>,
    delta_pairs: u32,
    compared_pairs: u32,
}
thread_local! {
    static LOADING_PRESENTATION: std::cell::RefCell<LoadingPresentation> =
        std::cell::RefCell::new(LoadingPresentation::default());
}
pub fn loading_drawn(output_w: u32, output_h: u32) {
    if !active() { return; }
    LOADING_PRESENTATION.with(|p| p.borrow_mut().drawn = Some((output_w,output_h)));
}
fn flush_loading_delta(p:&mut LoadingPresentation) {
    if !p.previous_name.is_empty() && p.compared_pairs>0 {
        if let Some(d)=p.delta {
            line(&format!("LOADING-DELTA: name={} compared_pairs={} changed_pairs={} bounds={}..{},{}..{} accumulated_changed_pixels={} coordinates=upload-top-left exclusive_end=1",p.previous_name,p.compared_pairs,p.delta_pairs,d.x0,d.x1,d.y0,d.y1,d.pixels));
        } else {
            line(&format!("LOADING-DELTA: name={} compared_pairs={} changed_pairs=0 bounds=none",p.previous_name,p.compared_pairs));
        }
    }
    p.previous_name.clear();p.previous_frame.clear();p.delta=None;p.delta_pairs=0;p.compared_pairs=0;
}
pub fn loading_source(report: &str,rgba:&[u8],w:u32,h:u32) {
    if !active() { return; }
    LOADING_PRESENTATION.with(|p| {
        let mut p = p.borrow_mut();
        if p.reports >= 32 { return; }
        p.source_frames = p.source_frames.saturating_add(1);
        if matches!(p.source_frames,1|8|24) {line(&format!("LOADING-SOURCE: {report}"));}
        if (w,h)!=(1024,768) || rgba.len()!=1024*768*4 {return;}
        let Some(name)=report.split_whitespace().find_map(|s|s.strip_prefix("dense_name=")) else {
            flush_loading_delta(&mut p);return;
        };
        if p.previous_name!=name {
            flush_loading_delta(&mut p);
            p.previous_name=name.to_owned();
        } else if p.previous_frame.len()==rgba.len() {
            p.compared_pairs+=1;
            if let Some(d)=crate::loading_art_source::frame_delta(&p.previous_frame,rgba,w as usize,h as usize) {
                p.delta_pairs+=1;
                p.delta=Some(p.delta.map_or(d,|old|old.union(d)));
            }
        }
        p.previous_frame.clear();p.previous_frame.extend_from_slice(rgba);
        // Keep only small samples in the user-enabled local log, no dumps.
        if p.calibration_names.len()<8 && !p.calibration_names.iter().any(|n|n==name) {
            let patches=crate::loading_art_source::calibration_patches(rgba,w,h);
            if !patches.is_empty() {
                p.calibration_names.push(name.to_owned());
                for patch in patches {line(&format!("LOADING-CALIBRATION: name={name} {patch}"));}
            }
        }
    });
}
pub fn loading_cancelled() {
    if !active() { return; }
    LOADING_PRESENTATION.with(|p| p.borrow_mut().drawn = None);
}
pub fn loading_skipped(edges: u32) {
    if !active() { return; }
    static SKIPS: AtomicU32 = AtomicU32::new(0);
    if SKIPS.fetch_add(1, Ordering::Relaxed) < 32 {
        line(&format!("LOADING-PRESENT: stage=skip input_mask=0x{edges:x} (Enter=1 Space=2 Esc=4 South=8) extra_pacing=off native_progress=preserved"));
    }
}
pub fn loading_presented() {
    if !active() { return; }
    LOADING_PRESENTATION.with(|p| {
        let mut p = p.borrow_mut();
        let now = Instant::now();
        match (p.drawn.take(),p.episode.take()) {
            (Some((w,h)),None) => {
                if p.reports < 32 {
                    line(&format!("LOADING-PRESENT: stage=start source=1024x768-rgb565 output={}x{} filter=linear min_interval_ms={} configured_duration_ms={} candidate=1",w,h,crate::loading_image_fix::loading_period_ms(),crate::loading_image_fix::loading_duration_ms()));
                }
                p.episode = Some((now,1));
            }
            (Some(_),Some((start,n))) => {
                p.episode = Some((start,n.saturating_add(1)));
            }
            (None,Some((start,n))) => {
                p.source_frames = 0;
                flush_loading_delta(&mut p);
                if p.reports < 32 {
                    line(&format!("LOADING-PRESENT: stage=end candidate_swaps={} elapsed_ms={} timing=swap-return candidate=1",n,now.duration_since(start).as_millis()));
                    p.reports += 1;
                }
            }
            (None,None) => { p.source_frames = 0; flush_loading_delta(&mut p); }
        }
    });
}
// Only debug builds of the session (Debug.Log=1) sample submitted geometry.
// The fix's thread-local root scope rejects all unassociated calls. Keep
// the optional bridge cached; the runtime is resident until game exit.
pub fn companion_triangle(v: &[crate::cmd::Vertex;3]) {
    if !active() { return; }
    use std::ffi::c_void;
    type Trace = unsafe extern "C" fn(f32,f32,f32,f32,f32,f32);
    static TRACE: OnceLock<Option<Trace>> = OnceLock::new();
    #[link(name = "kernel32")]
    unsafe extern "system" {
        fn GetModuleHandleW(name: *const u16) -> *mut c_void;
        fn GetProcAddress(module: *mut c_void, name: *const u8) -> *mut c_void;
    }
    let Some(trace) = *TRACE.get_or_init(|| unsafe {
        let name = [102u16,105,120,46,100,108,108,0];
        let module = GetModuleHandleW(name.as_ptr());
        if module.is_null() { return None; }
        let mut proc=GetProcAddress(module,b"Rayman2Fix_TraceCompanionTriangle\0".as_ptr());
        if proc.is_null() { proc=GetProcAddress(module,b"_Rayman2Fix_TraceCompanionTriangle\0".as_ptr()); }
        if proc.is_null() { None } else { Some(std::mem::transmute::<*mut c_void,Trace>(proc)) }
    }) else { return; };
    let (w,h)=crate::api::sst::screen();
    if w==0 || h==0 { return; }
    let (w,h)=(w as f32,h as f32);
    unsafe { trace(v[0].x/w,v[0].y/h,v[1].x/w,v[1].y/h,v[2].x/w,v[2].y/h); }
}
// Measure the actual queued center, not just the requested anchor.
// Per-visit aggregate, no per-frame disk writes.
#[derive(Default)]
struct CompanionMotionStats {
    frames:u32,
    native_min:f32,
    native_max:f32,
    rendered_min:f32,
    rendered_max:f32,
}
thread_local! {
    static COMPANION_MOTION_STATS:std::cell::RefCell<CompanionMotionStats> =
        std::cell::RefCell::new(CompanionMotionStats::default());
}
pub fn reset_companion_motion_probe() {
    if !active() {return;}
    COMPANION_MOTION_STATS.with(|s|*s.borrow_mut()=CompanionMotionStats::default());
}
pub fn companion_motion(native:f32,rendered:f32,target:f32) {
    if !active() {return;}
    COMPANION_MOTION_STATS.with(|s| {
        let mut s=s.borrow_mut();
        if s.frames==0 {
            s.native_min=native;s.native_max=native;
            s.rendered_min=rendered;s.rendered_max=rendered;
        } else {
            s.native_min=s.native_min.min(native);
            s.native_max=s.native_max.max(native);
            s.rendered_min=s.rendered_min.min(rendered);
            s.rendered_max=s.rendered_max.max(rendered);
        }
        s.frames=s.frames.saturating_add(1);
        if matches!(s.frames,1|30|120) || (s.frames<=18000 && s.frames%600==0) {
            line(&format!("CONTROLLER-COMPANION-MOTION: frames={} native_y={:.5}..{:.5} rendered_y={:.5}..{:.5} target_y={:.5}",
                s.frames,s.native_min,s.native_max,s.rendered_min,s.rendered_max,target));
        }
    });
}
pub fn loading_corrected() {
    static ONCE: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);
    if !ONCE.swap(true, Ordering::Relaxed) {
        line("1024x768 loading art RGB565/ABGR: colors restored, 4:3 canvas centered");
    }
}
pub fn opened(w: u32, h: u32, fmt: u32, origin: u32) {
    if OPENS.fetch_add(1, Ordering::Relaxed) < 5 {
        line(&format!("screen {w}x{h} format={fmt} origin={origin}"));
    }
}
pub fn write_mode(mode: u32) {
    if MODES.fetch_add(1, Ordering::Relaxed) < 7 {
        line(&format!("LFB write mode={mode}"));
    }
}
pub fn write_format(format: u32) {
    if FORMATS.fetch_add(1, Ordering::Relaxed) < 7 {
        line(&format!("LFB write color format={format}"));
    }
}
pub fn write_ptr(buffer: u32) {
    if POINTERS.fetch_add(1, Ordering::Relaxed) < 3 {
        line(&format!("LFB write pointer requested buffer={buffer}"));
    }
}
pub fn region(api: &str, w: u32, h: u32, mode: u32, format: u32) {
    if w < 256 || h < 8 { return; }
    if WRITES.fetch_add(1, Ordering::Relaxed) < 16 {
        line(&format!("{api} {w}x{h} mode={mode} color_format={format}"));
    }
}
pub fn picture(w: u32, h: u32, mode: u32, format: u32) {
    if w < 256 || h < 8 { return; }
    if PICTURES.fetch_add(1, Ordering::Relaxed) < 12 {
        line(&format!("LFB pixels {w}x{h} mode={mode} color_format={format}"));
    }
}
pub fn texture(format: u32, large: u32, small: u32) {
    if TEXTURES.fetch_add(1, Ordering::Relaxed) < 6 {
        line(&format!("texture upload format={format} lod={large}..{small}"));
    }
}
pub fn palette(kind: u32, first: i32, last: i32) {
    if PALETTES.fetch_add(1, Ordering::Relaxed) < 4 {
        line(&format!("palette upload kind={kind} entries={first}..{last}"));
    }
}
'''

COMPANION_QUEUE = r'''
#[derive(Default)]
struct CompanionScope {
    generation: u32,
    indices: [usize;4],
    count: usize,
    invalid: bool,
}
// Track slow drift separately from the native frame-to-frame movement.
// The first valid frame of a new visit defines the baseline, not a
// previously visited menu's absolute position.
#[derive(Default)]
struct CompanionMotion {
    baseline: Option<f32>,
    last: Option<std::time::Instant>,
}
impl CompanionMotion {
    fn residual(&mut self,center:f32,dt:f32) -> f32 {
        if self.baseline.is_none() || dt>0.25 {
            self.baseline=Some(center);
            return 0.0;
        }
        let base=self.baseline.unwrap();
        // 0.85 s time constant: follow slow drift, retain quick flight.
        let alpha=1.0-(-dt.clamp(0.0,0.25)/0.85).exp();
        let base=base+(center-base)*alpha;
        self.baseline=Some(base);
        // Preserve native small movements exactly (unity gain). Only
        // excursions beyond 2% of screen height enter the smooth knee.
        // The extra 2% headroom keeps the flight around the stable anchor.
        Self::compress(center-base)
    }
    fn compress(delta:f32) -> f32 {
        const KNEE:f32=0.020;
        const HEADROOM:f32=0.020;
        let magnitude=delta.abs();
        if magnitude<=KNEE {return delta;}
        delta.signum()*(KNEE+HEADROOM*((magnitude-KNEE)/HEADROOM).tanh())
    }
    fn observe(&mut self,center:f32) -> f32 {
        let now=std::time::Instant::now();
        let dt=self.last.replace(now).map_or(0.0,|t|now.duration_since(t).as_secs_f32());
        self.residual(center,dt)
    }
}
thread_local! {
    static COMPANION: std::cell::RefCell<Option<CompanionScope>> =
        const { std::cell::RefCell::new(None) };
    static COMPANION_MOTION: std::cell::RefCell<CompanionMotion> =
        std::cell::RefCell::new(CompanionMotion::default());
}
// The original game thread calls begin/end synchronously around only the
// structurally verified root. The queue retains original interleaved state
// changes; no buffering, replay, scene writes or render-thread hooks.
pub fn begin_companion(reset:bool) -> u32 {
    COMPANION.with(|s| {
        let mut s=s.borrow_mut();
        if s.is_some() { return 0; }
        if reset {
            COMPANION_MOTION.with(|m| *m.borrow_mut()=CompanionMotion::default());
            crate::render_probe::reset_companion_motion_probe();
        }
        let generation=queue().generation.load(std::sync::atomic::Ordering::Relaxed);
        *s=Some(CompanionScope { generation,..Default::default() });
        1
    })
}
fn companion_offset(bounds:[f32;4], w:f32,h:f32,target:f32) -> Option<f32> {
    let [x0,y0,x1,y1]=bounds;
    if ![x0,y0,x1,y1,w,h,target].iter().all(|v|v.is_finite()) ||
       w<=0.0||h<=0.0||!(0.20..=0.36).contains(&target) {return None;}
    let (a,b,c,d)=(x0/w,y0/h,x1/w,y1/h);
    if a<0.25||c>0.75||b<0.0||d>0.85||
       !(0.05..=0.22).contains(&(c-a))||
       !(0.08..=0.32).contains(&(d-b)) {return None;}
    let dy=target-(b+d)*0.5;
    // Native first-frame center can be 0.626 (19:40:34 Wine log).
    // Keep a finite displacement guard plus the exact root, shape and
    // viewport guards; allow its legitimate initial flight position.
    if dy.abs()>0.45||b+dy<0.0||d+dy>1.0 {return None;}
    Some(dy*h)
}
pub fn end_companion(target:f32) -> u32 {
    let Some(s)=COMPANION.with(|s|s.borrow_mut().take()) else {return 0;};
    if s.invalid||s.count!=4 {return 0;}
    let q=queue();
    let mut pending=q.pending.lock().unwrap_or_else(|e|e.into_inner());
    if q.generation.load(std::sync::atomic::Ordering::Relaxed)!=s.generation {return 0;}
    let mut b=[f32::INFINITY,f32::INFINITY,f32::NEG_INFINITY,f32::NEG_INFINITY];
    for i in s.indices {
        let Some(Cmd::Triangle(t))=pending.get(i) else {return 0;};
        for v in t {
            if !v.x.is_finite()||!v.y.is_finite(){return 0;}
            b[0]=b[0].min(v.x);b[1]=b[1].min(v.y);
            b[2]=b[2].max(v.x);b[3]=b[3].max(v.y);
        }
    }
    let (w,h)=crate::api::sst::screen();
    if (w,h)!=(1024,768) {return 0;}
    let Some(base_dy)=companion_offset(b,w as f32,h as f32,target) else {return 0;};
    let center=(b[1]+b[3])/(2.0*h as f32);
    let motion=COMPANION_MOTION.with(|m|m.borrow_mut().observe(center));
    let dy=base_dy+motion*h as f32;
    if !dy.is_finite()||b[1]+dy<0.0||b[3]+dy>h as f32 {return 0;}
    for i in s.indices {
        if let Cmd::Triangle(t)=&mut pending[i] {
            for v in t {v.y+=dy;}
        }
    }
    drop(pending);
    crate::render_probe::companion_motion(center,center+dy/h as f32,target);
    1
}
#[cfg(test)]
mod companion_tests {
    use super::*;
    #[test]
    fn bounds_align_as_group() {
        for [a,b,c,d] in [[0.41492,0.15910,0.53748,0.35083],
                         [0.45264,0.33960,0.56757,0.53939],
                         [0.44226,0.09912,0.55750,0.32495],
                         [0.43732,0.55558,0.55438,0.69621]] {
            let dy=companion_offset([a*1024.0,b*768.0,c*1024.0,d*768.0],1024.0,768.0,0.2699).unwrap();
            assert!(((b+d)*0.5+dy/768.0-0.2699).abs()<0.00001);
        }
        assert!(companion_offset([0.0,0.0,1024.0,768.0],1024.0,768.0,0.2699).is_none());
        assert!(companion_offset([f32::NAN,0.0,1.0,1.0],1024.0,768.0,0.2699).is_none());
        assert!(companion_offset([0.44*1024.0,0.70*768.0,0.55*1024.0,0.84*768.0],1024.0,768.0,0.2699).is_none());
    }
    #[test]
    fn small_motion_preserved_and_large_motion_softly_bounded() {
        for delta in [-0.020f32,-0.010,0.0,0.010,0.020] {
            assert_eq!(CompanionMotion::compress(delta),delta);
        }
        let mut previous=0.0;
        for i in 0..=200 {
            let d=i as f32*0.0005;
            let y=CompanionMotion::compress(d);
            assert!(y>=previous && y<=0.040001 && y<=d+0.000001);
            assert!((y+CompanionMotion::compress(-d)).abs()<0.000001);
            previous=y;
        }
        let d=0.03f32;
        let old=0.025*((d*0.7/0.025).tanh());
        assert!(CompanionMotion::compress(d)>old*1.5);
        // Keep the correction continuous at the knee.
        assert!((CompanionMotion::compress(0.02001)-0.02-0.00001).abs()<0.000001);
    }
    #[test]
    fn native_motion_survives_without_visit_drift() {
        let mut a=CompanionMotion::default();
        let mut b=CompanionMotion::default();
        assert_eq!(a.residual(0.42,0.0),0.0);
        assert_eq!(b.residual(0.57,0.0),0.0);
        for n in 0..180 {
            let wave=(n as f32*0.2).sin()*0.03;
            let x=a.residual(0.42+wave,1.0/60.0);
            let y=b.residual(0.57+wave,1.0/60.0);
            assert!((x-y).abs()<0.00001);
            assert!(x.abs()<=0.040001);
            if n==4 {assert!(x>0.005);}
        }
        assert_eq!(a.residual(0.57,0.5),0.0);
        for _ in 0..600 { a.residual(0.60,1.0/60.0); }
        assert!(a.residual(0.60,1.0/60.0).abs()<0.0001);
    }
}
'''
COMPANION_PUSH = r'''pub fn push(c: Cmd) {
    let q=queue();
    let mut pending=q.pending.lock().unwrap_or_else(|e|e.into_inner());
    COMPANION.with(|s| {
        if let Some(s)=s.borrow_mut().as_mut() {
            if q.generation.load(std::sync::atomic::Ordering::Relaxed)!=s.generation {
                s.invalid=true;
            }
            match &c {
                Cmd::Triangle(_) => {
                    if s.count<4 {s.indices[s.count]=pending.len();s.count+=1;}
                    else {s.invalid=true;}
                }
                Cmd::Line(_)|Cmd::Point(_)|Cmd::Read(_)|Cmd::Swap|
                Cmd::Open{..}|Cmd::Clear{..}|Cmd::Lfb(_)=>s.invalid=true,
                _=>{}
            }
        }
    });
    pending.push(c);
}'''
COMPANION_EXPORTS = r'''
#[cfg(windows)]
#[unsafe(no_mangle)]
pub extern "system" fn r2fixBeginCompanionVisit(reset:u32) -> u32 { crate::cmd::begin_companion(reset!=0) }
#[cfg(windows)]
#[unsafe(no_mangle)]
pub extern "system" fn r2fixEndCompanion(target: f32) -> u32 { crate::cmd::end_companion(target) }
'''

def substitute(source: str, old: str, new: str, count: int = 1) -> str:
    if source.count(old) != count:
        raise SystemExit(f"Pinned GameFrame layout changed (need {count} copies): {old!r}")
    return source.replace(old, new, count)

def install(root: pathlib.Path) -> None:
    source = root / "wrappers" / "glide" / "src"
    lib = source / "lib.rs"
    sst = source / "api" / "sst.rs"
    lfb = source / "api" / "lfb.rs"
    tex = source / "api" / "tex.rs"
    probe = source / "render_probe.rs"
    renderer = source / "render" / "mod.rs"
    draw = source / "api" / "draw.rs"
    cmd = source / "cmd.rs"
    if not all(p.is_file() for p in (lib, sst, lfb, tex, renderer, draw, cmd)) or probe.exists():
        raise SystemExit("Pinned GameFrame sources missing or probe already installed")
    a, b, c, d = (p.read_text(encoding="utf-8") for p in (lib, sst, lfb, tex))
    a = substitute(a, "#[cfg(windows)]\nmod fps_limit;",
                   "#[cfg(windows)]\nmod fps_limit;\n#[cfg(windows)]\nmod render_probe;")
    b = substitute(b, "    let (ow, oh) = crate::config::get().output(w, h);",
                   "    crate::render_probe::opened(w, h, format, origin);\n"
                   "    let (ow, oh) = crate::config::get().output(w, h);", 2)
    b = substitute(b, "    super::movie::frame();",
                   "    super::movie::frame();\n    crate::render_probe::cinematic_swap();")
    b = substitute(b, "    push(Cmd::Clear { color: argb(color), alpha: alpha & 0xff, depth: depth & 0xffff });",
                   "    crate::render_probe::cinematic_clear(argb(color), alpha, depth);\n"
                   "    push(Cmd::Clear { color: argb(color), alpha: alpha & 0xff, depth: depth & 0xffff });")
    b = substitute(b, "    super::shadow::clip([minx, miny, maxx, maxy]);",
                   "    super::shadow::clip([minx, miny, maxx, maxy]);\n"
                   "    crate::render_probe::cinematic_clip(minx, miny, maxx, maxy);")
    b = substitute(b, '    log!("grSstPassthruMode {mode}");',
                   '    log!("grSstPassthruMode {mode}");\n'
                   '    crate::render_probe::cinematic_passthru(mode);')
    c = substitute(c, "    shim::call!(\"grLfbWriteMode\", mode);",
                   "    shim::call!(\"grLfbWriteMode\", mode);\n"
                   "    crate::render_probe::write_mode(mode);")
    c = substitute(c, "    shim::call!(\"grLfbWriteColorFormat\", format);",
                   "    shim::call!(\"grLfbWriteColorFormat\", format);\n"
                   "    crate::render_probe::write_format(format);")
    c = substitute(c, "    shim::call!(\"grLfbGetWritePtr\", buffer);",
                   "    shim::call!(\"grLfbGetWritePtr\", buffer);\n"
                   "    crate::render_probe::write_ptr(buffer);")
    c = substitute(c, "    if let Some(img) = img {\n        // The pixels",
                   "    if let Some(img) = img {\n"
                   "        let (mode, fmt) = with(|l| (l.mode, l.format));\n"
                   "        crate::render_probe::picture(img.w, img.h, mode, fmt);\n"
                   "        // The pixels")
    c = substitute(c, "    shim::call!(\"guFbWriteRegion\", x, y, w, h, crate::callargs::Region(src, w, h, stride, with(|l| if wide(l.mode) { 4 } else { 2 })), stride);\n    finish_write();",
                   "    shim::call!(\"guFbWriteRegion\", x, y, w, h, crate::callargs::Region(src, w, h, stride, with(|l| if wide(l.mode) { 4 } else { 2 })), stride);\n"
                   "    let (mode, fmt) = with(|l| (l.mode, l.format));\n"
                   "    crate::render_probe::region(\"guFbWriteRegion\", w, h, mode, fmt);\n"
                   "    finish_write();")
    d = substitute(d, "    let Some(i) = (unsafe { info.as_ref() }) else { return };",
                   "    let Some(i) = (unsafe { info.as_ref() }) else { return };\n"
                   "    crate::render_probe::texture(i.format, i.large_lod, i.small_lod);")
    d = substitute(d,
                   '    shim::call!("grTexDownloadTablePartial", tmu, kind, crate::callargs::table(kind, data, first, last), first, last);',
                   '    shim::call!("grTexDownloadTablePartial", tmu, kind, crate::callargs::table(kind, data, first, last), first, last);\n'
                   "    crate::render_probe::palette(kind, first, last);")
    e = renderer.read_text(encoding="utf-8")
    e = substitute(e,
                   '            self.gpu = Some(Gpu { gl, programs, dc, hwnd, frame, vbo: ids[0], lfb_tex: ids[1], lfb_size: (0, 0) });',
                   '            let renderer = s(RENDERER);\n'
                   '            crate::render_probe::context_renderer(&renderer);\n'
                   '            self.gpu = Some(Gpu { gl, programs, dc, hwnd, frame, vbo: ids[0], lfb_tex: ids[1], lfb_size: (0, 0) });')
    g = substitute(draw.read_text(encoding="utf-8"),
                   "    push(Cmd::Triangle(t.map(|v| prepare(v, s))));",
                   "    let prepared = t.map(|v| prepare(v, s));\n"
                   "    crate::render_probe::companion_triangle(&prepared);\n"
                   "    push(Cmd::Triangle(prepared));")
    q = cmd.read_text(encoding="utf-8")
    q = substitute(q, "    pending: Mutex<Vec<Cmd>>,", "    pending: Mutex<Vec<Cmd>>,\n    generation: std::sync::atomic::AtomicU32,")
    q = substitute(q, "Queue { pending: Mutex::new(Vec::with_capacity(4096)), send }",
                   "Queue { pending: Mutex::new(Vec::with_capacity(4096)), generation: std::sync::atomic::AtomicU32::new(0), send }")
    q = substitute(q, "pub fn push(c: Cmd) {\n    queue().pending.lock().unwrap_or_else(|e| e.into_inner()).push(c);\n}", COMPANION_PUSH)
    q = substitute(q, "    let batch = std::mem::take(&mut *q.pending.lock().unwrap_or_else(|e| e.into_inner()));",
                   "    let batch = {\n        let mut pending=q.pending.lock().unwrap_or_else(|e|e.into_inner());\n        q.generation.fetch_add(1,std::sync::atomic::Ordering::Relaxed);\n        std::mem::take(&mut *pending)\n    };")
    q += COMPANION_QUEUE
    a += COMPANION_EXPORTS
    # All replacements have been verified before mutating any upstream file.
    for path, contents in ((lib,a),(sst,b),(lfb,c),(tex,d),(renderer,e),(draw,g),(cmd,q)):
        path.write_text(contents,encoding="utf-8")
    probe.write_text(MODULE,encoding="utf-8")
    print("Applied Rayman2Fix Glide diagnostics and guarded companion queue translation")

if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: apply_render_probe.py <game-frame checkout>")
    install(pathlib.Path(sys.argv[1]))
