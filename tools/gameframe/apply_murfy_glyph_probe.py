#!/usr/bin/env python3
"""Install the opt-in Murfy art proof after the pinned intro-logo patch."""
from pathlib import Path
import sys

def once(source,old,new):
    if source.count(old)!=1:
        raise SystemExit("Pinned GameFrame glyph anchor changed: "+repr(old))
    return source.replace(old,new)

def install(root):
    base=root/"wrappers/glide/src"
    lib=base/"lib.rs"
    tex=base/"render/textures.rs"
    module=base/"murfy_glyph_art.rs"
    if module.exists():
        raise SystemExit("Glyph patch already installed")
    a,b=lib.read_text(encoding="utf-8"),tex.read_text(encoding="utf-8")
    a=once(a,"#[cfg(windows)]\nmod intro_logo_hd;",
           "#[cfg(windows)]\nmod intro_logo_hd;\n#[cfg(windows)]\nmod murfy_glyph_art;")
    b=once(b,"    stale: bool,", "    stale: bool,\n    murfy_known: bool,\n    murfy_device: u32,")
    b=once(b,"Texture { id, ranges, stale: true }",
           "Texture { id, ranges, stale: true, murfy_known: false, murfy_device: 0 }")
    b=once(b,"        if t.stale {",
           """        // Re-decode only the three previously identified glyph textures
        // when their selected art changes. Original bytes stay in TMU memory.
        let murfy_device=if t.murfy_known || (t.stale && w==32 && h==32 && i.format==12) {
            crate::murfy_glyph_art::active_device()
        } else {0};
        if t.murfy_known && t.murfy_device!=murfy_device {t.stale=true;}
        if t.stale {
            t.murfy_known=false;
            t.murfy_device=murfy_device;""")
    b=once(b,"            let mut hd_tile:Option<Vec<u8>>=None;",
           """            let mut hd_tile:Option<Vec<u8>>=None;
            let glyph_chain_ok=w==32 && h==32 && i.format==12 && levels.clone().all(|lod| {
                size(lod,i.aspect).map_or(false,|(mw,mh)|mw==mh && mw>0 && mw<=32 && mw.is_power_of_two())
            });
            let mut glyph_art=None;""")
    b=once(b,"                            if hd_chain_ok {",
           """                            crate::murfy_glyph_art::observe(lw,lh,i.format,&img.pixels);
                            if glyph_chain_ok {
                                let matched=crate::murfy_glyph_art::replacement(lw,lh,i.format,&img.pixels);
                                if let Some(glyph)=matched {
                                    t.murfy_known=true;
                                    glyph_art=crate::murfy_glyph_art::art_for_device(glyph,murfy_device);
                                    crate::murfy_glyph_art::trace_upload(glyph,murfy_device,glyph_art);
                                }
                            }
                            if hd_chain_ok {""")
    b=once(b,"                        if let Some(ref base)=hd_tile {",
           """                        if let Some(glyph)=glyph_art {
                            let pixels=crate::murfy_glyph_art::render(glyph,lw,lh);
                            (gl.TexImage2D)(TEXTURE_2D,k as i32,RGBA8 as i32,lw as i32,lh as i32,0,RGBA,UNSIGNED_BYTE,pixels.as_ptr().cast());
                        } else if let Some(ref base)=hd_tile {""")
    # Keep the native producer association on the exact queued triangle.
    # No extra command, state change, or batch flush is introduced.
    cmd=base/"cmd.rs"
    draw=base/"api/draw.rs"
    render=base/"render/mod.rs"
    state=base/"render/state.rs"
    c=cmd.read_text(encoding="utf-8")
    dr=draw.read_text(encoding="utf-8")
    rr=render.read_text(encoding="utf-8")
    st=state.read_text(encoding="utf-8")
    c=once(c,"    Triangle([Vertex; 3]),","    Triangle([Vertex; 3]),\n    MurfyTriangle([Vertex; 3], bool),")
    dr=once(dr,"    push(Cmd::Triangle(t.map(|v| prepare(v, s))));",
            """    let vertices=t.map(|v| prepare(v, s));
    // Some original driver draws may be deferred past the native glyph
    // producer scope. Sample small screen-space triangles separately
    // while the controller tutorial probe is active. This is observation
    // only, not a texture replacement criterion.
    let native=crate::murfy_glyph_art::native_glyph_draw();
    let candidate=if !native && crate::murfy_glyph_art::real_tutorial_mode() {
        let (w,h)=super::sst::screen();
        crate::murfy_glyph_art::screen_candidate(vertices.map(|v|[v.x,v.y]),w as f32,h as f32)
    } else {false};
    if native || candidate {
        push(Cmd::MurfyTriangle(vertices,native));
    } else {
        push(Cmd::Triangle(vertices));
    }""")
    rr=once(rr,"Cmd::Triangle(_) | Cmd::Line(_) | Cmd::Point(_) => 0,",
            "Cmd::Triangle(_) | Cmd::MurfyTriangle(..) | Cmd::Line(_) | Cmd::Point(_) => 0,")
    rr=once(rr,"if !matches!(c, Triangle(_) | Line(_) | Point(_)) {",
            "if !matches!(c, Triangle(_) | MurfyTriangle(..) | Line(_) | Point(_)) {")
    rr=once(rr,"            Triangle(v) => unsafe { self.vertices(TRIANGLES, &v) },",
            """            MurfyTriangle(v,native) => {
                if s2.uses_texture() {
                    if let Some(src)=s2.source {
                        let q=v[0];
                        let rgb=[q.r as u8,q.g as u8,q.b as u8];
                        self.textures.trace_murfy_draw(src,s2.constant,rgb,[q.x,q.y],s2.cc,native);
                    }
                }
                unsafe { self.vertices(TRIANGLES, &v) };
            }
            Triangle(v) => unsafe { self.vertices(TRIANGLES, &v) },""")
    st=once(st,"    fn uses_texture(&self) -> bool {","    pub(super) fn uses_texture(&self) -> bool {")
    b=once(b,"    /// Bind the texture `src` to unit 0, decoding it if needed.",
           """    // Observe the exact source at command replay, before drawing. Decode
    // only bounded unique samples from the original TMU bytes; never
    // inspect or mutate the replacement GL texture.
    pub fn trace_murfy_draw(&self,src:Source,constant:u32,rgb:[u8;3],xy:[f32;2],cc:[u32;5],native:bool) {
        let i=src.info;
        let Some(format)=Format::from_u32(i.format) else{return;};
        let Some((w,h))=size(i.large_lod,i.aspect) else{return;};
        if w!=h || !matches!(w,16|32|64){return;}
        let Some(at)=layout::level_address(src.start,src.bases,i.large_lod,i.large_lod,i.aspect,format) else{return;};
        let Some(n)=layout::host_level_bytes(i.large_lod,i.aspect,format) else{return;};
        let Some(end)=at.checked_add(n) else{return;};
        let Some(raw)=self.memory.get(at..end) else{return;};
        if !crate::murfy_glyph_art::claim_draw(w,h,i.format,raw,constant,rgb,native){return;}
        let tables=Tables { palette:Some(&self.palette), ncc:self.ncc[src.ncc as usize & 1].as_ref().map(|t|t as &dyn texel::Yiq) };
        if let Ok(img)=decode(format.texel(),w,h,raw,tables) {
            crate::murfy_glyph_art::trace_native_draw(w,h,i.format,&img.pixels,constant,rgb,xy,cc,native);
        }
    }

    /// Bind the texture `src` to unit 0, decoding it if needed.""")
    cmd.write_text(c,encoding="utf-8")
    draw.write_text(dr,encoding="utf-8")
    render.write_text(rr,encoding="utf-8")
    state.write_text(st,encoding="utf-8")
    source=(Path(__file__).parent/"murfy_glyph_art.rs").read_text(encoding="utf-8")
    lib.write_text(a,encoding="utf-8")
    tex.write_text(b,encoding="utf-8")
    module.write_text(source,encoding="utf-8")

if __name__=="__main__":
    if len(sys.argv)!=2:raise SystemExit("usage: apply_murfy_glyph_probe.py <GameFrame>")
    install(Path(sys.argv[1]))
    print("Installed opt-in, fingerprint-gated Murfy glyph artwork proof")
