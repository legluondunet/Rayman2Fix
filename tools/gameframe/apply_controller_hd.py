#!/usr/bin/env python3
"""Rayman2Fix-only premultiplied RGBA controller overlay for pinned GameFrame.
The private API queues an owned immutable texture and at most 16 light quads.
No OpenGL calls or synchronous framebuffer reads on the game's thread.
"""
import sys
from pathlib import Path

def replace(s, old, new):
    if s.count(old) != 1:
        raise ValueError(f"GameFrame overlay anchor changed: {old[:120]}")
    return s.replace(old, new)

API = r'''
// Rayman2Fix private, versioned by the @40 signature. Not a Glide function.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn r2fixDrawControllerOverlay(
    key: u32, x: u32, y: u32, w: u32, h: u32, tw: u32, th: u32,
    rgba: *const u8, lights: *const f32, count: u32,
) -> u32 {
    use std::sync::{Arc, Mutex, OnceLock};
    use crate::cmd::{Cmd, ControllerOverlay};
    let (sw, sh) = crate::api::sst::screen();
    if key == 0 || w == 0 || h == 0 || tw == 0 || th == 0 ||
        tw > 4096 || th > 4096 || rgba.is_null() || count > 16 ||
        x.checked_add(w).is_none_or(|v| v > sw) ||
        y.checked_add(h).is_none_or(|v| v > sh) ||
        (count != 0 && lights.is_null()) { return 0; }
    let n = (tw as usize) * (th as usize) * 4;
    let mut quads = Vec::with_capacity(count as usize);
    if count != 0 {
        for q in unsafe { std::slice::from_raw_parts(lights, count as usize * 4) }.chunks_exact(4) {
            if !q.iter().all(|v| v.is_finite()) || q[0] < x as f32 || q[1] < y as f32 ||
                q[2] > (x+w) as f32 || q[3] > (y+h) as f32 ||
                q[0] >= q[2] || q[1] >= q[3] { return 0; }
            quads.push([q[0],q[1],q[2],q[3]]);
        }
    }
    type Cached = (u32,u32,u32,Arc<[u8]>);
    static CACHE: OnceLock<Mutex<Option<Cached>>> = OnceLock::new();
    let mut cache = CACHE.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner());
    if !cache.as_ref().is_some_and(|c| (c.0,c.1,c.2)==(key,tw,th)) {
        let bytes = unsafe { std::slice::from_raw_parts(rgba,n) };
        *cache = Some((key,tw,th,Arc::from(bytes)));
    }
    let pixels = Arc::clone(&cache.as_ref().unwrap().3);
    drop(cache);
    crate::api::lfb::finish_write();
    crate::cmd::push(Cmd::ControllerOverlay(ControllerOverlay {
        key, rect: [x as f32,y as f32,(x+w) as f32,(y+h) as f32],
        size: (tw,th), rgba:pixels, lights:quads,
    }));
    1
}
'''

RENDER = r'''
    // Draw the private UI in the existing RGBA8 output framebuffer. The
    // normal Glide state and texture cache are not changed; subsequent
    // triangles reapply the game's state through the existing dirty flag.
    unsafe fn controller_overlay(&mut self, img: &crate::cmd::ControllerOverlay) {
        let Some(g) = &mut self.gpu else { return };
        let (gl,p)=(&g.gl,&g.programs.lfb);
        unsafe {
            (gl.UseProgram)(p.id);
            (gl.ActiveTexture)(TEXTURE0);
            let bind = |tex:u32| {
                (gl.BindTexture)(TEXTURE_2D,tex);
                (gl.TexParameteri)(TEXTURE_2D,TEXTURE_MIN_FILTER,LINEAR);
                (gl.TexParameteri)(TEXTURE_2D,TEXTURE_MAG_FILTER,LINEAR);
                (gl.TexParameteri)(TEXTURE_2D,TEXTURE_WRAP_S,CLAMP_TO_EDGE);
                (gl.TexParameteri)(TEXTURE_2D,TEXTURE_WRAP_T,CLAMP_TO_EDGE);
            };
            (gl.PixelStorei)(UNPACK_ALIGNMENT,1);
            bind(g.controller_tex);
            if g.controller_key != img.key {
                (gl.TexImage2D)(TEXTURE_2D,0,RGBA8 as i32,img.size.0 as i32,img.size.1 as i32,
                    0,RGBA,UNSIGNED_BYTE,img.rgba.as_ptr().cast());
                g.controller_key=img.key;
            }
            (gl.Uniform1i)(p.loc("uImg"),0);
            (gl.Uniform2f)(p.loc("uScreen"),g.frame.w as f32,g.frame.h as f32);
            (gl.Uniform1i)(p.loc("uChroma"),0);
            (gl.Enable)(BLEND);
            (gl.BlendFuncSeparate)(1,0x303,1,0x303); // premultiplied source-over
            (gl.Disable)(SCISSOR_TEST);
            (gl.Disable)(DEPTH_TEST);
            (gl.DepthMask)(0);
            (gl.ColorMask)(1,1,1,1);
            let quad=|r:[f32;4]|{
                (gl.Uniform4f)(p.loc("uRect"),r[0],r[1],r[2],r[3]);
                (gl.DrawArrays)(0x0005,0,4);
            };
            quad(img.rect);
            if !img.lights.is_empty() {
                bind(g.controller_light_tex);
                if !g.controller_light_ready {
                    let mut pixels=Vec::with_capacity(64*64*4);
                    for y in 0..64 {
                        for x in 0..64 {
                            let dx=((x as f32+0.5)/32.0-1.0)*1.058300524;
                            let dy=((y as f32+0.5)/32.0-1.0)*1.058300524;
                            let q=dx*dx+dy*dy;
                            let a=if q>1.12 {0} else if q>0.72 {
                                (190.0*((1.12-q)*5.0).clamp(0.0,1.0)) as u32
                            } else {38};
                            for c in [230,255,149] { pixels.push(((c*a+127)/255) as u8); }
                            pixels.push(a as u8);
                        }
                    }
                    (gl.TexImage2D)(TEXTURE_2D,0,RGBA8 as i32,64,64,0,RGBA,UNSIGNED_BYTE,pixels.as_ptr().cast());
                    g.controller_light_ready=true;
                }
                for &r in &img.lights {quad(r);}
            }
        }
        self.dirty=true;
    }
'''

def patch(root):
    base = Path(root) / "wrappers/glide/src"
    lib = base / "lib.rs"
    cmd = base / "cmd.rs"
    render = base / "render/mod.rs"
    a, b, c = (p.read_text(encoding="utf-8") for p in (lib,cmd,render))
    if "fn r2fixDrawControllerOverlay(" in a:
        if "ControllerOverlay(ControllerOverlay)" not in b or "fn controller_overlay(" not in c:
            raise ValueError("partial GameFrame controller overlay patch")
        return
    a += "\n#[cfg(windows)]\n" + API
    b = replace(b, "pub enum Cmd {", """pub struct ControllerOverlay {
    pub key: u32,
    pub rect: [f32;4],
    pub size: (u32,u32),
    pub rgba: std::sync::Arc<[u8]>,
    pub lights: Vec<[f32;4]>,
}

pub enum Cmd {""")
    b = replace(b, "    Lfb(LfbImage),", "    Lfb(LfbImage),\n    ControllerOverlay(ControllerOverlay),")
    c = replace(c, "    lfb_size: (u32, u32),", """    lfb_size: (u32, u32),
    controller_tex: u32,
    controller_key: u32,
    controller_light_tex: u32,
    controller_light_ready: bool,""")
    c = replace(c, "let mut ids = [0u32; 2];", "let mut ids = [0u32; 4];")
    c = replace(c, "(gl.GenTextures)(1, &mut ids[1]);", "(gl.GenTextures)(3, &mut ids[1]);")
    c = replace(c, "lfb_size: (0, 0) });", "lfb_size: (0, 0), controller_tex: ids[2], controller_key: 0, controller_light_tex: ids[3], controller_light_ready: false });")
    c = replace(c, "Cmd::Lfb(_) => 1,", "Cmd::Lfb(_) | Cmd::ControllerOverlay(_) => 1,")
    c = replace(c, "    unsafe fn lfb(&mut self, img: &LfbImage) {", RENDER + "\n    unsafe fn lfb(&mut self, img: &LfbImage) {")
    c = replace(c, "            Lfb(img) => unsafe { self.lfb(&img) },", "            Lfb(img) => unsafe { self.lfb(&img) },\n            ControllerOverlay(img) => unsafe { self.controller_overlay(&img) },")
    for p,s in zip((lib,cmd,render),(a,b,c)):
        p.write_text(s,encoding="utf-8")

if __name__ == "__main__":
    if len(sys.argv)!=2:
        sys.exit("usage: apply_controller_hd.py game-frame")
    patch(sys.argv[1])
    print("Applied Rayman2Fix private RGBA8 controller overlay")
