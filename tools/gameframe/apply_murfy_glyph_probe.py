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
    source=(Path(__file__).parent/"murfy_glyph_art.rs").read_text(encoding="utf-8")
    lib.write_text(a,encoding="utf-8")
    tex.write_text(b,encoding="utf-8")
    module.write_text(source,encoding="utf-8")

if __name__=="__main__":
    if len(sys.argv)!=2:raise SystemExit("usage: apply_murfy_glyph_probe.py <GameFrame>")
    install(Path(sys.argv[1]))
    print("Installed opt-in, fingerprint-gated Murfy glyph artwork proof")
