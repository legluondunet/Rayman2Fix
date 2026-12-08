#!/usr/bin/env python3
"""Experimental guarded texture sampling for the pinned GameFrame checkout."""
import pathlib
import sys
import json

RULES = json.loads(r'''[["lib.rs","#[cfg(windows)]\nmod render;","#[cfg(windows)]\nmod render;\n#[cfg(windows)]\nmod texture_filter_experiment;"],["cmd.rs","    Triangle([Vertex; 3]),","    Triangle([Vertex; 3]),\n    TextureWorldTriangle([Vertex; 3]),"],["api/draw.rs","    push(Cmd::Triangle(t.map(|v| prepare(v, s))));","    let v = t.map(|v| prepare(v, s));\n    push(if crate::texture_filter_experiment::world_candidate() { Cmd::TextureWorldTriangle(v) } else { Cmd::Triangle(v) });"],["render/mod.rs","mod state;","pub(crate) mod state;"],["render/mod.rs","    dirty: bool,","    dirty: bool,\n    texture_world: bool,"],["render/mod.rs","        dirty: true,","        dirty: true,\n        texture_world: false,"],["render/mod.rs","Cmd::Triangle(_) | Cmd::Line(_) | Cmd::Point(_) => 0,","Cmd::Triangle(_) | Cmd::TextureWorldTriangle(_) | Cmd::Line(_) | Cmd::Point(_) => 0,"],["render/mod.rs","    unsafe fn vertices(&mut self, prim: u32, vs: &[Vertex]) {","    unsafe fn vertices(&mut self, prim: u32, vs: &[Vertex], world: bool) {\n        if self.texture_world != world {\n            unsafe { self.change() };\n            self.texture_world = world;\n        }"],["render/mod.rs","state::apply(&g.gl, &g.programs.scene, &self.state, &mut self.textures, f.w, f.h, f.ow, f.oh);","state::apply(&g.gl, &g.programs.scene, &self.state, &mut self.textures, f.w, f.h, f.ow, f.oh, self.texture_world);"],["render/mod.rs","if !matches!(c, Triangle(_) | Line(_) | Point(_)) {","if !matches!(c, Triangle(_) | TextureWorldTriangle(_) | Line(_) | Point(_)) {"],["render/mod.rs","Triangle(v) => unsafe { self.vertices(TRIANGLES, &v) },","Triangle(v) => unsafe { self.vertices(TRIANGLES, &v, false) },\n            TextureWorldTriangle(v) => unsafe { self.vertices(TRIANGLES, &v, true) },"],["render/mod.rs","Line(v) => unsafe { self.vertices(LINES, &v) },","Line(v) => unsafe { self.vertices(LINES, &v, false) },"],["render/mod.rs","Point(v) => unsafe { self.vertices(POINTS, &[v]) },","Point(v) => unsafe { self.vertices(POINTS, &[v], false) },"],["render/mod.rs","                self.frames += 1;","                self.frames += 1;\n                if self.frames % 600 == 0 { crate::texture_filter_experiment::report(); }"],["render/state.rs","pub unsafe fn apply(gl: &Gl, p: &Program, s: &State, tex: &mut Textures, w: u32, h: u32, ow: u32, oh: u32) {","pub unsafe fn apply(gl: &Gl, p: &Program, s: &State, tex: &mut Textures, w: u32, h: u32, ow: u32, oh: u32, world: bool) {"],["render/state.rs","                (gl.TexParameteri)(TEXTURE_2D, TEXTURE_MIN_FILTER, min);","                let effective_min = crate::texture_filter_experiment::select(gl, s, world, min);\n                (gl.TexParameteri)(TEXTURE_2D, TEXTURE_MIN_FILTER, effective_min);"],["gl.rs","    GetString: fn(name: u32) -> *const u8;","    GetString: fn(name: u32) -> *const u8;\n    GetIntegerv: fn(name: u32, value: *mut i32);\n    GetFloatv: fn(name: u32, value: *mut f32);"]]''')
MODULE = r'''//! Opt-in guarded texture filter comparison, not production ownership classification.
use crate::gl::*;
use crate::consts::*;
use crate::render::state::State;
use std::cell::Cell;
use std::sync::OnceLock;
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
enum Mode { Native, Trilinear, Anisotropic16 }
fn parse(s:&str)->Mode {
    match s { "Trilinear"=>Mode::Trilinear, "Anisotropic16"=>Mode::Anisotropic16, _=>Mode::Native }
}
fn mode()->Mode {
    static MODE:OnceLock<Mode>=OnceLock::new();
    *MODE.get_or_init(||parse(&std::env::var("RAYMAN2FIX_TEXTURE_FILTER_PROBE").unwrap_or_default()))
}
fn log(s:&str) { crate::render_probe::texture_filter_message(s); }
pub fn world_candidate()->bool {
    if mode()==Mode::Native {return false;}
    type Probe=unsafe extern "C" fn()->u32;
    static PROBE:OnceLock<Probe>=OnceLock::new();
    if let Some(f)=PROBE.get() {return unsafe{f()!=0};}
    unsafe {
        let m=crate::win32::GetModuleHandleA(c"fix.dll".as_ptr().cast());
        if m.is_null(){return false;}
        let mut p=crate::win32::GetProcAddress(m,c"Rayman2Fix_TextureWorldCandidate".as_ptr().cast());
        if p.is_null(){p=crate::win32::GetProcAddress(m,c"_Rayman2Fix_TextureWorldCandidate".as_ptr().cast());}
        if p.is_null(){return false;}
        let f:Probe=std::mem::transmute(p);
        let _=PROBE.set(f);
        f()!=0
    }
}
// Only the opaque RGB565 mipmapped route observed in the owner's log.
fn eligible(s:&State,world:bool,min:i32)->bool {
    world && min==0x2701 && s.filter==(FILTER_BILINEAR,FILTER_BILINEAR) &&
        s.mipmap.0!=MIPMAP_DISABLE && !s.mipmap.1 &&
        s.depth_mode==DEPTHBUFFER_WBUFFER && s.depth_mask && !s.chroma &&
        s.alpha_test[0]==7 && s.blend==[BLEND_ONE,BLEND_ZERO,BLEND_ONE,BLEND_ZERO] &&
        s.source.is_some_and(|src|src.info.format==0xa &&
             src.info.large_lod<src.info.small_lod && src.info.small_lod<=8)
}
const MAX_ANISO:u32=0x84ff;
const ANISO:u32=0x84fe;
fn aniso_extension(s:&[u8])->bool {
    s==b"GL_EXT_texture_filter_anisotropic" || s==b"GL_ARB_texture_filter_anisotropic"
}
// GameFrame reuses its one GL context when the drawable changes.
unsafe fn detect_anisotropy(gl:&Gl)->Option<f32> {
    let p=unsafe{crate::win32::wglGetProcAddress(c"glGetStringi".as_ptr().cast())};
    let has=if p as usize>=4 && p as isize != -1 {
        let get:unsafe extern "system" fn(u32,u32)->*const u8=unsafe{std::mem::transmute(p)};
        let mut count=0i32;
        unsafe{(gl.GetIntegerv)(0x821d,&mut count)};
        if !(0..=16384).contains(&count){return None;}
        (0..count as u32).any(|i| {
            let name=unsafe{get(0x1f03,i)};
            !name.is_null() && aniso_extension(unsafe{std::ffi::CStr::from_ptr(name.cast())}.to_bytes())
        })
    } else if !crate::window::CORE.load(std::sync::atomic::Ordering::Relaxed) {
        let p=unsafe{(gl.GetString)(0x1f03)};
        !p.is_null() && unsafe{std::ffi::CStr::from_ptr(p.cast())}.to_bytes().split(|b|*b==b' ').any(aniso_extension)
    } else {false};
    if !has{return None;}
    let mut max=0.0f32;
    unsafe{(gl.GetFloatv)(MAX_ANISO,&mut max)};
    (max.is_finite() && max>=1.0).then_some(max.min(16.0))
}
std::thread_local! {
    static CAP:Cell<Option<Option<f32>>>=const{Cell::new(None)};
    static COUNTS:Cell<(u64,u64)>=const{Cell::new((0,0))};
}
unsafe fn capacity(gl:&Gl)->Option<f32>{
    CAP.with(|c|{
        if let Some(v)=c.get(){return v;}
        let v=unsafe{detect_anisotropy(gl)};
        c.set(Some(v));
        log(&format!("TEXTURE-EXPERIMENT: mode=Anisotropic16 supported={} actual_max={}",v.is_some(),v.unwrap_or(1.0)));
        v
    })
}
pub unsafe fn select(gl:&Gl,s:&State,world:bool,native:i32)->i32{
    let m=mode();
    if m==Mode::Native{return native;}
    let apply=eligible(s,world,native);
    let aniso=if m==Mode::Anisotropic16 {unsafe{capacity(gl)}}else{None};
    // Restore 1 on excluded draws: parameters persist on each GL texture.
    if let Some(max)=aniso {
        unsafe{(gl.TexParameterf)(TEXTURE_2D,ANISO,if apply{max}else{1.0})};
    }
    COUNTS.with(|c|{
        let (yes,no)=c.get();
        if yes==0 && apply {
            log(&format!("TEXTURE-EXPERIMENT: first_candidate mode={m:?} native_min=0x{native:04x} effective_min=0x2703 anisotropy={} lod_bias={} ownership=conservative-candidate",aniso.unwrap_or(1.0),s.lod_bias));
        }
        c.set((yes+u64::from(apply),no+u64::from(!apply)));
    });
    if apply{0x2703}else{native}
}
pub fn report(){
    if mode()==Mode::Native{return;}
    COUNTS.with(|c|{let (yes,no)=c.get(); log(&format!("TEXTURE-EXPERIMENT: mode={:?} candidate_state_applies={} excluded_state_applies={}",mode(),yes,no));});
}
#[cfg(test)]
mod tests{
    use super::*;
    #[test] fn mode_defaults_native(){
        assert_eq!(parse(""),Mode::Native);
        assert_eq!(parse("bad"),Mode::Native);
        assert_eq!(parse("Trilinear"),Mode::Trilinear);
        assert_eq!(parse("Anisotropic16"),Mode::Anisotropic16);
    }
    #[test] fn exact_extension(){
        assert!(aniso_extension(b"GL_EXT_texture_filter_anisotropic"));
        assert!(aniso_extension(b"GL_ARB_texture_filter_anisotropic"));
        assert!(!aniso_extension(b"GL_EXT_texture_filter_anisotropic_other"));
    }
}
'''
LOG = r'''
pub fn texture_filter_message(message: &str) { line(message); }
'''
def install(root):
    src = root / "wrappers/glide/src"
    files = {path: (src / path).read_text(encoding="utf-8") for path, _, _ in RULES}
    for path, old, new in RULES:
        if files[path].count(old) != 1:
            raise SystemExit(f"Pinned GameFrame changed: {path}: {old!r}")
        files[path] = files[path].replace(old,new)
    probe = src / "render_probe.rs"
    text = probe.read_text(encoding="utf-8")
    if "fn line(message: &str)" not in text or "fn texture_filter_message(" in text:
        raise SystemExit("Unexpected render probe")
    module = src / "texture_filter_experiment.rs"
    if module.exists():
        raise SystemExit("Already installed")
    for path, content in files.items():
        (src / path).write_text(content,encoding="utf-8")
    probe.write_text(text + LOG, encoding="utf-8")
    module.write_text(MODULE, encoding="utf-8")
if __name__ == "__main__":
    if len(sys.argv)!=2:
        raise SystemExit("Usage: apply_texture_filter_experiment.py <game-frame checkout>")
    install(pathlib.Path(sys.argv[1]))
